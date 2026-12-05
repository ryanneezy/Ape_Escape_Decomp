/* cd_image.h: CUE/BIN disc image reader for the CD HAL (T15).
 *
 * Reads MODE2/2352 raw sector images as dumped by ImgBurn, cdrdao, etc.
 * Supports a single data track (track 1, MODE2/2352) which is what Ape Escape uses. */
#ifndef CD_IMAGE_H
#define CD_IMAGE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CD_SECTOR_RAW     2352
#define CD_SECTOR_DATA    2048
#define CD_SECTOR_MODE2   2336
#define CD_PREGAP_SECTORS 150   /* 2-second pregap = 150 sectors at 75 sectors/sec */

typedef struct CdImage CdImage;

/* Open a disc image. `cue_path` is the path to the .cue file; the .bin is found from it.
 * If cue_path ends with .bin, it is used directly (single-track assumed).
 * Returns NULL on failure (message to stderr). */
CdImage *cd_image_open(const char *path);

/* Close and free. */
void cd_image_close(CdImage *img);

/* Total number of sectors on the disc. */
uint32_t cd_image_sector_count(const CdImage *img);

/* Read one raw 2352-byte sector by absolute sector number (LBA, 0-based, pregap-adjusted).
 * Returns 0 on success, -1 on error. */
int cd_image_read_sector_raw(const CdImage *img, uint32_t lba, void *buf);

/* Read the 2048-byte data portion of a MODE2/FORM1 sector. */
int cd_image_read_sector_data(const CdImage *img, uint32_t lba, void *buf);

/* SHA-1 of the entire .bin file (20 bytes). Returns 0 on success. */
int cd_image_sha1(const CdImage *img, uint8_t out[20]);

#ifdef __cplusplus
}
#endif
#endif /* CD_IMAGE_H */
