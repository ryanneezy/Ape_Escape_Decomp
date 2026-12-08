/* tex_replace.c: Texture dump and HD replacement pack system (T83).
 *
 * Dump: writes each unique texture as a TGA file (no libpng dependency).
 * Pack: loads TGA files from a named pack directory, matched by filename. */

#include "tex_replace.h"
#include "native/port_settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>

/* Hash table for dump deduplication and pack lookups. */
#define TEX_HASH_SIZE 4096
#define TEX_HASH_MASK (TEX_HASH_SIZE - 1)

typedef struct TexEntry {
    TexIdentity     id;
    TexReplacement  repl;      /* only for pack entries */
    int             occupied;
    int             has_repl;  /* 1 if repl is valid */
} TexEntry;

static TexEntry s_dump_seen[TEX_HASH_SIZE];
static TexEntry s_pack[TEX_HASH_SIZE];
static int s_pack_count;
static int s_inited;

static uint32_t tex_hash(const TexIdentity *id) {
    uint32_t h = 2166136261u;
    h ^= id->tpage; h *= 16777619u;
    h ^= id->clut;  h *= 16777619u;
    h ^= id->w;     h *= 16777619u;
    h ^= id->h;     h *= 16777619u;
    return h;
}

static int tex_id_eq(const TexIdentity *a, const TexIdentity *b) {
    return a->tpage == b->tpage && a->clut == b->clut &&
           a->w == b->w && a->h == b->h;
}

static char s_app_support[512];

static void ensure_app_support_path(void) {
    if (s_app_support[0]) return;
    const char *home = getenv("HOME");
    if (!home) home = "/tmp";
#if TARGET_OS_IPHONE
    snprintf(s_app_support, sizeof(s_app_support),
             "%s/Documents/ApeEscape", home);
#else
    snprintf(s_app_support, sizeof(s_app_support),
             "%s/Library/Application Support/ApeEscape", home);
#endif
}

static void mkdirp(const char *path) {
    char tmp[1024];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
    mkdir(tmp, 0755);
}

void tex_replace_init(void) {
    if (s_inited) return;
    memset(s_dump_seen, 0, sizeof(s_dump_seen));
    memset(s_pack, 0, sizeof(s_pack));
    s_pack_count = 0;
    s_inited = 1;
    ensure_app_support_path();
}

void tex_replace_shutdown(void) {
    tex_replace_unload_pack();
    memset(s_dump_seen, 0, sizeof(s_dump_seen));
    s_inited = 0;
}

void tex_replace_unload_pack(void) {
    for (int i = 0; i < TEX_HASH_SIZE; i++) {
        if (s_pack[i].occupied && s_pack[i].has_repl && s_pack[i].repl.rgba) {
            free(s_pack[i].repl.rgba);
        }
    }
    memset(s_pack, 0, sizeof(s_pack));
    s_pack_count = 0;
}

static void tex_filename(const TexIdentity *id, char *buf, size_t bufsz) {
    snprintf(buf, bufsz, "tpage_%02X_clut_%04X_%ux%u.tga",
             id->tpage, id->clut, id->w, id->h);
}

/* Write a TGA file (uncompressed RGBA). */
static int write_tga(const char *path, uint32_t w, uint32_t h, const uint8_t *rgba) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    uint8_t hdr[18] = {0};
    hdr[2] = 2;  /* uncompressed true-color */
    hdr[12] = w & 0xFF; hdr[13] = (w >> 8) & 0xFF;
    hdr[14] = h & 0xFF; hdr[15] = (h >> 8) & 0xFF;
    hdr[16] = 32; /* bits per pixel */
    hdr[17] = 0x20; /* top-left origin */
    fwrite(hdr, 1, 18, f);
    for (uint32_t y = 0; y < h; y++) {
        for (uint32_t x = 0; x < w; x++) {
            const uint8_t *p = &rgba[(y * w + x) * 4];
            uint8_t bgra[4] = {p[2], p[1], p[0], p[3]}; /* TGA is BGRA */
            fwrite(bgra, 1, 4, f);
        }
    }
    fclose(f);
    return 0;
}

/* Read a TGA file (uncompressed RGBA). Returns malloc'd RGBA, sets w/h. */
static uint8_t *read_tga(const char *path, uint32_t *out_w, uint32_t *out_h) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    uint8_t hdr[18];
    if (fread(hdr, 1, 18, f) != 18) { fclose(f); return NULL; }
    if (hdr[2] != 2) { fclose(f); return NULL; } /* only uncompressed */
    uint32_t w = hdr[12] | (hdr[13] << 8);
    uint32_t h = hdr[14] | (hdr[15] << 8);
    int bpp = hdr[16];
    if (bpp != 24 && bpp != 32) { fclose(f); return NULL; }
    int skip = hdr[0]; /* id length */
    if (skip) fseek(f, skip, SEEK_CUR);

    int top_origin = (hdr[17] & 0x20) != 0;
    int bytes_pp = bpp / 8;
    uint8_t *rgba = malloc(w * h * 4);
    if (!rgba) { fclose(f); return NULL; }

    for (uint32_t row = 0; row < h; row++) {
        uint32_t y = top_origin ? row : (h - 1 - row);
        for (uint32_t x = 0; x < w; x++) {
            uint8_t pixel[4] = {0, 0, 0, 255};
            if (fread(pixel, 1, bytes_pp, f) != (size_t)bytes_pp) {
                free(rgba);
                fclose(f);
                return NULL;
            }
            uint8_t *dst = &rgba[(y * w + x) * 4];
            dst[0] = pixel[2]; /* B -> R */
            dst[1] = pixel[1]; /* G -> G */
            dst[2] = pixel[0]; /* R -> B */
            dst[3] = (bpp == 32) ? pixel[3] : 255;
        }
    }
    fclose(f);
    *out_w = w;
    *out_h = h;
    return rgba;
}

int tex_replace_load_pack(const char *pack_name) {
    if (!pack_name || !pack_name[0]) return -1;
    tex_replace_unload_pack();

    char dir[1024];
    snprintf(dir, sizeof(dir), "%s/tex_packs/%s", s_app_support, pack_name);

    DIR *d = opendir(dir);
    if (!d) return -1;

    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (ent->d_type != DT_REG && ent->d_type != DT_UNKNOWN) continue;
        const char *name = ent->d_name;
        size_t nlen = strlen(name);
        if (nlen < 5 || strcmp(name + nlen - 4, ".tga") != 0) continue;

        /* Parse: tpage_XX_clut_XXXX_WxH.tga */
        TexIdentity id = {0};
        unsigned tp, cl, tw, th;
        if (sscanf(name, "tpage_%02X_clut_%04X_%ux%u.tga", &tp, &cl, &tw, &th) != 4)
            continue;
        id.tpage = (uint16_t)tp;
        id.clut = (uint16_t)cl;
        id.w = (uint16_t)tw;
        id.h = (uint16_t)th;

        char filepath[1280];
        snprintf(filepath, sizeof(filepath), "%s/%s", dir, name);

        uint32_t rw, rh;
        uint8_t *rgba = read_tga(filepath, &rw, &rh);
        if (!rgba) continue;

        uint32_t slot = tex_hash(&id) & TEX_HASH_MASK;
        for (uint32_t i = 0; i < TEX_HASH_SIZE; i++) {
            uint32_t idx = (slot + i) & TEX_HASH_MASK;
            if (!s_pack[idx].occupied) {
                s_pack[idx].id = id;
                s_pack[idx].repl.width = rw;
                s_pack[idx].repl.height = rh;
                s_pack[idx].repl.rgba = rgba;
                s_pack[idx].occupied = 1;
                s_pack[idx].has_repl = 1;
                s_pack_count++;
                break;
            }
            if (tex_id_eq(&s_pack[idx].id, &id)) {
                /* Duplicate — replace. */
                free(s_pack[idx].repl.rgba);
                s_pack[idx].repl.width = rw;
                s_pack[idx].repl.height = rh;
                s_pack[idx].repl.rgba = rgba;
                break;
            }
        }
    }
    closedir(d);
    return 0;
}

const TexReplacement *tex_replace_lookup(const TexIdentity *id) {
    if (!id || s_pack_count == 0) return NULL;
    uint32_t slot = tex_hash(id) & TEX_HASH_MASK;
    for (uint32_t i = 0; i < TEX_HASH_SIZE; i++) {
        uint32_t idx = (slot + i) & TEX_HASH_MASK;
        if (!s_pack[idx].occupied) return NULL;
        if (tex_id_eq(&s_pack[idx].id, id) && s_pack[idx].has_repl)
            return &s_pack[idx].repl;
    }
    return NULL;
}

void tex_replace_dump(const TexIdentity *id, const uint16_t *pixels) {
    if (!id || !pixels || !ae_tex_dump()) return;

    /* Deduplicate: only dump each unique identity once. */
    uint32_t slot = tex_hash(id) & TEX_HASH_MASK;
    for (uint32_t i = 0; i < TEX_HASH_SIZE; i++) {
        uint32_t idx = (slot + i) & TEX_HASH_MASK;
        if (!s_dump_seen[idx].occupied) {
            s_dump_seen[idx].id = *id;
            s_dump_seen[idx].occupied = 1;
            break;
        }
        if (tex_id_eq(&s_dump_seen[idx].id, id))
            return; /* already dumped */
    }

    /* Convert R5G5B5 to RGBA8. */
    uint32_t w = id->w, h = id->h;
    uint8_t *rgba = malloc(w * h * 4);
    if (!rgba) return;
    for (uint32_t i = 0; i < w * h; i++) {
        uint16_t raw = pixels[i];
        uint8_t r5 = raw & 0x1F;
        uint8_t g5 = (raw >> 5) & 0x1F;
        uint8_t b5 = (raw >> 10) & 0x1F;
        rgba[i * 4 + 0] = (r5 << 3) | (r5 >> 2);
        rgba[i * 4 + 1] = (g5 << 3) | (g5 >> 2);
        rgba[i * 4 + 2] = (b5 << 3) | (b5 >> 2);
        rgba[i * 4 + 3] = (raw == 0) ? 0 : 255;
    }

    char dumpdir[1024];
    snprintf(dumpdir, sizeof(dumpdir), "%s/tex_dump", s_app_support);
    mkdirp(dumpdir);

    char fname[256];
    tex_filename(id, fname, sizeof(fname));
    char fullpath[1280];
    snprintf(fullpath, sizeof(fullpath), "%s/%s", dumpdir, fname);

    write_tga(fullpath, w, h, rgba);
    free(rgba);
}

int tex_replace_pack_count(void) {
    return s_pack_count;
}
