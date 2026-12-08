/* tex_replace.h: Texture dump and HD replacement pack system (T83). */
#ifndef TEX_REPLACE_H
#define TEX_REPLACE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A texture identity: VRAM position + CLUT + dimensions. */
typedef struct {
    uint16_t tpage;
    uint16_t clut;
    uint16_t w, h;
} TexIdentity;

/* A replacement texture loaded from a pack. */
typedef struct {
    uint32_t width;
    uint32_t height;
    uint8_t *rgba;   /* RGBA8888, width*height*4 bytes, owned by the pack */
} TexReplacement;

/* Initialize the system. Call once at startup. */
void tex_replace_init(void);

/* Shut down and free all loaded pack data. */
void tex_replace_shutdown(void);

/* Load a texture pack by name. Scans the pack directory for PNGs matching
 * the dump naming convention. Returns 0 on success, -1 if not found. */
int tex_replace_load_pack(const char *pack_name);

/* Unload the current pack. */
void tex_replace_unload_pack(void);

/* Look up a replacement for the given texture identity. Returns non-NULL
 * if a replacement exists, with width/height/rgba filled in. The rgba
 * pointer is valid until the pack is unloaded. */
const TexReplacement *tex_replace_lookup(const TexIdentity *id);

/* Dump a texture to disk (when ae_tex_dump() is enabled). The raw pixels
 * are R5G5B5 from VRAM. Only dumps each unique identity once per session. */
void tex_replace_dump(const TexIdentity *id, const uint16_t *pixels);

/* Get the number of textures currently loaded in the pack. */
int tex_replace_pack_count(void);

#ifdef __cplusplus
}
#endif

#endif /* TEX_REPLACE_H */
