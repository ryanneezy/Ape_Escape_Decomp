/* iso9660.c: minimal ISO9660 directory reader (T15). */
#include "iso9660.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static uint32_t root_lba;
static uint32_t root_size;

static uint32_t read_u32_lsb(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

int iso_init(const CdImage *img) {
    uint8_t pvd[CD_SECTOR_DATA];
    /* Primary Volume Descriptor is at sector 16. */
    if (cd_image_read_sector_data(img, 16, pvd) != 0) {
        fprintf(stderr, "iso9660: cannot read PVD (sector 16)\n");
        return -1;
    }

    /* Check standard identifier "CD001" at offset 1. */
    if (memcmp(pvd + 1, "CD001", 5) != 0) {
        fprintf(stderr, "iso9660: bad PVD signature\n");
        return -1;
    }

    /* Root directory record is at PVD offset 156, 34 bytes.
     * LBA of extent (LSB) at offset 2 within the record.
     * Data length (LSB) at offset 10 within the record. */
    const uint8_t *root_rec = pvd + 156;
    root_lba = read_u32_lsb(root_rec + 2);
    root_size = read_u32_lsb(root_rec + 10);
    return 0;
}

/* Case-insensitive match of a filename component against a directory entry name. */
static int name_match(const char *want, size_t want_len,
                      const char *entry_name, size_t entry_len) {
    if (want_len != entry_len) return 0;
    for (size_t i = 0; i < want_len; i++) {
        if (toupper((unsigned char)want[i]) != toupper((unsigned char)entry_name[i]))
            return 0;
    }
    return 1;
}

/* Search a directory extent for `name`. Fills out_lba, out_size, out_is_dir. */
static int dir_search(const CdImage *img, uint32_t dir_lba, uint32_t dir_size,
                      const char *name, size_t name_len,
                      uint32_t *out_lba, uint32_t *out_size, int *out_is_dir) {
    uint8_t sector[CD_SECTOR_DATA];
    uint32_t remaining = dir_size;
    uint32_t lba = dir_lba;

    while (remaining > 0) {
        if (cd_image_read_sector_data(img, lba, sector) != 0) return -1;

        uint32_t off = 0;
        uint32_t chunk = remaining < CD_SECTOR_DATA ? remaining : CD_SECTOR_DATA;
        while (off < chunk) {
            uint8_t rec_len = sector[off];
            if (rec_len == 0) break;

            uint8_t name_len_entry = sector[off + 32];
            const char *entry_name = (const char *)&sector[off + 33];

            /* Skip . (0x00) and .. (0x01) entries */
            if (name_len_entry == 1 && (entry_name[0] == 0 || entry_name[0] == 1)) {
                off += rec_len;
                continue;
            }

            if (name_match(name, name_len, entry_name, name_len_entry)) {
                *out_lba = read_u32_lsb(&sector[off + 2]);
                *out_size = read_u32_lsb(&sector[off + 10]);
                *out_is_dir = (sector[off + 25] & 0x02) ? 1 : 0;
                return 0;
            }

            off += rec_len;
        }

        lba++;
        remaining -= chunk;
    }
    return -1;
}

int iso_search_file(const CdImage *img, const char *path,
                    uint32_t *out_lba, uint32_t *out_size) {
    if (!path || !path[0]) return -1;

    /* Skip leading backslash(es) — PS1 paths use \ */
    const char *p = path;
    while (*p == '\\' || *p == '/') p++;

    uint32_t cur_lba = root_lba;
    uint32_t cur_size = root_size;

    while (*p) {
        /* Find the next path separator */
        const char *sep = p;
        while (*sep && *sep != '\\' && *sep != '/') sep++;
        size_t component_len = (size_t)(sep - p);
        if (component_len == 0) { p = sep + 1; continue; }

        int is_dir = 0;
        uint32_t found_lba, found_size;
        if (dir_search(img, cur_lba, cur_size, p, component_len,
                       &found_lba, &found_size, &is_dir) != 0) {
            return -1;
        }

        cur_lba = found_lba;
        cur_size = found_size;

        p = sep;
        while (*p == '\\' || *p == '/') p++;
    }

    *out_lba = cur_lba;
    *out_size = cur_size;
    return 0;
}
