/* exe_loader.h: PS-EXE / overlay loader for the native build (T11). */
#ifndef EXE_LOADER_H
#define EXE_LOADER_H

#include "native/psx_mem.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* PS-EXE header (2048 bytes, little-endian). Only the fields the loader uses are named. */
typedef struct {
    char     magic[8];       /* "PS-X EXE" */
    uint32_t pad08[2];
    uint32_t pc0;            /* initial PC */
    uint32_t gp0;            /* initial GP */
    uint32_t t_addr;         /* text load address (PS1 KSEG0) */
    uint32_t t_size;         /* text section size (bytes, multiple of 2048) */
    uint32_t d_addr;         /* unused in practice (data follows text) */
    uint32_t d_size;         /* unused */
    uint32_t b_addr;         /* BSS start address */
    uint32_t b_size;         /* BSS size */
    uint32_t sp_addr;        /* initial SP (PS1) */
    uint32_t sp_size;        /* SP offset (usually 0) */
    uint8_t  reserved[0x7C8];/* pad to 2048 */
} PsExeHeader;

_Static_assert(sizeof(PsExeHeader) == 2048, "PS-EXE header must be 2048 bytes");

/* Load a PS-EXE file into the arena. Returns 0 on success, -1 on error (message to stderr).
 * Sets *out_pc and *out_gp if non-NULL. */
int exe_load_file(const char *path, psx_addr_t *out_pc, psx_addr_t *out_gp);

/* Load a PS-EXE from a memory buffer (header + text). */
int exe_load_mem(const void *data, size_t len, psx_addr_t *out_pc, psx_addr_t *out_gp);

/* Load raw overlay data (no PS-EXE header) into the arena at the given address.
 * Used for BNS overlay segments. */
int overlay_load_mem(const void *data, size_t len, psx_addr_t dest);


#ifdef __cplusplus
}
#endif
#endif /* EXE_LOADER_H */
