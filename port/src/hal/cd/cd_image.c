/* cd_image.c: CUE/BIN disc image reader (T15). */
#include "cd_image.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct CdImage {
    FILE *bin;
    uint32_t sector_count;
    char bin_path[1024];
};

/* Extract the BIN filename from a CUE sheet (first FILE line). */
static int parse_cue_bin_path(const char *cue_path, char *out, size_t out_sz) {
    FILE *f = fopen(cue_path, "r");
    if (!f) return -1;

    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        /* Look for: FILE "name.bin" BINARY */
        const char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (strncasecmp(p, "FILE", 4) != 0) continue;
        p += 4;
        while (*p == ' ' || *p == '\t') p++;

        char delim = '"';
        if (*p == '"') {
            p++;
        } else {
            delim = ' ';
        }
        const char *start = p;
        while (*p && *p != delim && *p != '\n') p++;

        size_t namelen = (size_t)(p - start);
        if (namelen == 0) continue;

        /* Build full path: directory of cue + bin filename */
        const char *last_sep = strrchr(cue_path, '/');
        size_t dir_len = last_sep ? (size_t)(last_sep - cue_path + 1) : 0;
        if (dir_len + namelen + 1 > out_sz) { fclose(f); return -1; }
        memcpy(out, cue_path, dir_len);
        memcpy(out + dir_len, start, namelen);
        out[dir_len + namelen] = '\0';
        fclose(f);
        return 0;
    }
    fclose(f);
    return -1;
}

CdImage *cd_image_open(const char *path) {
    CdImage *img = calloc(1, sizeof(CdImage));
    if (!img) return NULL;

    size_t len = strlen(path);
    int is_bin = (len >= 4 && strcasecmp(path + len - 4, ".bin") == 0);

    if (is_bin) {
        if (len >= sizeof(img->bin_path)) { free(img); return NULL; }
        memcpy(img->bin_path, path, len + 1);
    } else {
        if (parse_cue_bin_path(path, img->bin_path, sizeof(img->bin_path)) != 0) {
            fprintf(stderr, "cd_image: cannot parse BIN path from CUE '%s'\n", path);
            free(img);
            return NULL;
        }
    }

    img->bin = fopen(img->bin_path, "rb");
    if (!img->bin) {
        fprintf(stderr, "cd_image: cannot open '%s'\n", img->bin_path);
        free(img);
        return NULL;
    }

    fseek(img->bin, 0, SEEK_END);
    long file_sz = ftell(img->bin);
    if (file_sz <= 0) {
        fprintf(stderr, "cd_image: empty file '%s'\n", img->bin_path);
        fclose(img->bin);
        free(img);
        return NULL;
    }

    img->sector_count = (uint32_t)(file_sz / CD_SECTOR_RAW);
    return img;
}

void cd_image_close(CdImage *img) {
    if (!img) return;
    if (img->bin) fclose(img->bin);
    free(img);
}

uint32_t cd_image_sector_count(const CdImage *img) {
    return img->sector_count;
}

int cd_image_read_sector_raw(const CdImage *img, uint32_t lba, void *buf) {
    if (lba >= img->sector_count) return -1;
    if (fseek(img->bin, (long)lba * CD_SECTOR_RAW, SEEK_SET) != 0) return -1;
    if (fread(buf, CD_SECTOR_RAW, 1, img->bin) != 1) return -1;
    return 0;
}

int cd_image_read_sector_data(const CdImage *img, uint32_t lba, void *buf) {
    uint8_t raw[CD_SECTOR_RAW];
    if (cd_image_read_sector_raw(img, lba, raw) != 0) return -1;
    /* MODE2/FORM1: 12 sync + 4 header + 8 subheader + 2048 data + 4 EDC + 276 ECC
     * Data starts at offset 24. */
    memcpy(buf, raw + 24, CD_SECTOR_DATA);
    return 0;
}

/* Minimal SHA-1 implementation (FIPS 180-4). */
static void sha1_block(uint32_t state[5], const uint8_t block[64]) {
    uint32_t w[80];
    for (int i = 0; i < 16; i++)
        w[i] = ((uint32_t)block[i*4] << 24) | ((uint32_t)block[i*4+1] << 16) |
               ((uint32_t)block[i*4+2] << 8) | block[i*4+3];
    for (int i = 16; i < 80; i++) {
        uint32_t t = w[i-3] ^ w[i-8] ^ w[i-14] ^ w[i-16];
        w[i] = (t << 1) | (t >> 31);
    }
    uint32_t a = state[0], b = state[1], c = state[2], d = state[3], e = state[4];
    for (int i = 0; i < 80; i++) {
        uint32_t f, k;
        if (i < 20)      { f = (b & c) | (~b & d);         k = 0x5A827999; }
        else if (i < 40) { f = b ^ c ^ d;                   k = 0x6ED9EBA1; }
        else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
        else              { f = b ^ c ^ d;                   k = 0xCA62C1D6; }
        uint32_t temp = ((a << 5) | (a >> 27)) + f + e + k + w[i];
        e = d; d = c; c = (b << 30) | (b >> 2); b = a; a = temp;
    }
    state[0] += a; state[1] += b; state[2] += c; state[3] += d; state[4] += e;
}

int cd_image_sha1(const CdImage *img, uint8_t out[20]) {
    if (fseek(img->bin, 0, SEEK_END) != 0) return -1;
    uint64_t total = (uint64_t)ftell(img->bin);
    if (fseek(img->bin, 0, SEEK_SET) != 0) return -1;

    uint32_t state[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
    uint8_t buf[4096];
    uint8_t partial[64];
    size_t partial_len = 0;
    uint64_t processed = 0;

    for (;;) {
        size_t n = fread(buf, 1, sizeof(buf), img->bin);
        if (n == 0) break;
        size_t off = 0;
        if (partial_len > 0) {
            size_t need = 64 - partial_len;
            if (n < need) { memcpy(partial + partial_len, buf, n); partial_len += n; continue; }
            memcpy(partial + partial_len, buf, need);
            sha1_block(state, partial);
            processed += 64;
            off = need;
            partial_len = 0;
        }
        while (off + 64 <= n) {
            sha1_block(state, buf + off);
            processed += 64;
            off += 64;
        }
        if (off < n) {
            partial_len = n - off;
            memcpy(partial, buf + off, partial_len);
        }
    }

    /* Padding */
    uint8_t pad[128];
    memset(pad, 0, sizeof(pad));
    memcpy(pad, partial, partial_len);
    pad[partial_len] = 0x80;
    size_t pad_len = (partial_len < 56) ? 64 : 128;
    uint64_t bits = (processed + partial_len) * 8;
    for (int i = 0; i < 8; i++)
        pad[pad_len - 1 - i] = (uint8_t)(bits >> (i * 8));
    sha1_block(state, pad);
    if (pad_len == 128) sha1_block(state, pad + 64);

    for (int i = 0; i < 5; i++) {
        out[i*4]   = (uint8_t)(state[i] >> 24);
        out[i*4+1] = (uint8_t)(state[i] >> 16);
        out[i*4+2] = (uint8_t)(state[i] >> 8);
        out[i*4+3] = (uint8_t)(state[i]);
    }
    return 0;
}
