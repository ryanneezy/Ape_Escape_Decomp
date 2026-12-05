/* iso9660.h: minimal ISO9660 reader for CdSearchFile (T15).
 *
 * Reads the primary volume descriptor from sector 16, then walks directories
 * to resolve paths like "\\KKIIDDZZ.HED;1". */
#ifndef ISO9660_H
#define ISO9660_H

#include "cd_image.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Initialise the ISO9660 state from the disc image (reads sector 16).
 * Must be called after cd_image_open. Returns 0 on success. */
int iso_init(const CdImage *img);

/* Search for a file by PS1-style path ("\\DIR\\FILE;1").
 * On success fills out_lba and out_size, returns 0.
 * Returns -1 if not found. */
int iso_search_file(const CdImage *img, const char *path,
                    uint32_t *out_lba, uint32_t *out_size);

#ifdef __cplusplus
}
#endif
#endif /* ISO9660_H */
