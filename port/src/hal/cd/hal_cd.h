/* hal_cd.h: CD HAL public interface (T15).
 *
 * Call hal_cd_mount() at boot with the disc image path.
 * The Psy-Q Cd* functions then operate on the mounted image. */
#ifndef HAL_CD_H
#define HAL_CD_H

#ifdef __cplusplus
extern "C" {
#endif

/* Mount a disc image (CUE or BIN path). Returns 0 on success. */
int hal_cd_mount(const char *path);

/* Unmount and free. */
void hal_cd_unmount(void);

/* Whether a disc is mounted. */
int hal_cd_is_mounted(void);

/* Pump deferred CD reads: call from the vblank callback to deliver one sector
 * per vblank through the CdReady callback. */
void hal_cd_pump(void);

/* Get the mounted disc image handle (for XA streaming). */
struct CdImage;
struct CdImage *hal_cd_get_image(void);

#ifdef __cplusplus
}
#endif
#endif /* HAL_CD_H */
