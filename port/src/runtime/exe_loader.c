/* exe_loader.c: PS-EXE and overlay loader (T11).
 *
 * Loads the main executable and overlay segments into the PSX arena exactly as the PS1 BIOS
 * and the game's CD loader do: text+data bytes go to their load address, BSS is zeroed. */
#include "exe_loader.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int validate_header(const PsExeHeader *hdr) {
    if (memcmp(hdr->magic, "PS-X EXE", 8) != 0) {
        fprintf(stderr, "exe_loader: bad magic (not a PS-EXE)\n");
        return -1;
    }
    psx_addr_t base = hdr->t_addr & 0x1FFFFFFFu;
    if (base + hdr->t_size > PSX_RAM_SIZE) {
        fprintf(stderr, "exe_loader: text 0x%08X + 0x%X overflows 2 MB RAM\n",
                hdr->t_addr, hdr->t_size);
        return -1;
    }
    return 0;
}

int exe_load_mem(const void *data, size_t len, psx_addr_t *out_pc, psx_addr_t *out_gp) {
    if (!psx_arena) {
        fprintf(stderr, "exe_loader: arena not initialised\n");
        return -1;
    }
    if (len < sizeof(PsExeHeader)) {
        fprintf(stderr, "exe_loader: buffer too small for PS-EXE header\n");
        return -1;
    }

    PsExeHeader hdr;
    memcpy(&hdr, data, sizeof(hdr));
    if (validate_header(&hdr) != 0) return -1;

    size_t text_avail = len - sizeof(PsExeHeader);
    size_t text_copy = hdr.t_size;
    if (text_copy > text_avail) {
        fprintf(stderr, "exe_loader: text section truncated (need %u, have %zu)\n",
                hdr.t_size, text_avail);
        return -1;
    }

    void *dest = psx_to_host(hdr.t_addr);
    if (!dest) return -1;
    memcpy(dest, (const uint8_t *)data + sizeof(PsExeHeader), text_copy);

    if (hdr.b_size > 0 && hdr.b_addr != 0) {
        void *bss = psx_to_host(hdr.b_addr);
        if (bss) {
            psx_addr_t bss_off = hdr.b_addr & 0x1FFFFFFFu;
            size_t bss_len = hdr.b_size;
            if (bss_off + bss_len > PSX_RAM_SIZE)
                bss_len = PSX_RAM_SIZE - bss_off;
            memset(bss, 0, bss_len);
        }
    }

    if (out_pc) *out_pc = hdr.pc0;
    if (out_gp) *out_gp = hdr.gp0;
    return 0;
}

int exe_load_file(const char *path, psx_addr_t *out_pc, psx_addr_t *out_gp) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "exe_loader: cannot open '%s'\n", path);
        return -1;
    }

    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    if (sz < 0 || sz > 16 * 1024 * 1024) {
        fprintf(stderr, "exe_loader: bad file size %ld\n", sz);
        fclose(f);
        return -1;
    }
    fseek(f, 0, SEEK_SET);

    void *buf = malloc((size_t)sz);
    if (!buf) { fclose(f); return -1; }

    if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        fprintf(stderr, "exe_loader: read error\n");
        free(buf);
        fclose(f);
        return -1;
    }
    fclose(f);

    int ret = exe_load_mem(buf, (size_t)sz, out_pc, out_gp);
    free(buf);
    return ret;
}

int overlay_load_mem(const void *data, size_t len, psx_addr_t dest) {
    if (!psx_arena) {
        fprintf(stderr, "overlay_load: arena not initialised\n");
        return -1;
    }
    psx_addr_t off = dest & 0x1FFFFFFFu;
    if (off + len > PSX_RAM_SIZE) {
        fprintf(stderr, "overlay_load: 0x%08X + %zu overflows RAM\n", dest, len);
        return -1;
    }
    void *host = psx_to_host(dest);
    if (!host) return -1;
    memcpy(host, data, len);
    return 0;
}
