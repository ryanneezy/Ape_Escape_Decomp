/* mcard.h: PS1 memory card emulation over .mcr images (T42).
 *
 * Emulates libmcrd by operating on a 128 KB .mcr file (the standard
 * single-card format used by DuckStation, Redux, etc).
 *
 * The game accesses only slot 0 (channel 0). Two card slots are
 * supported for compatibility but only slot 0 is wired. */
#ifndef MCARD_H
#define MCARD_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MCARD_SIZE      131072  /* 128 KB */
#define MCARD_FRAME_SIZE   128
#define MCARD_BLOCK_SIZE  8192  /* 64 frames */
#define MCARD_MAX_FILES     15
#define MCARD_FNAME_LEN     20

/* Set the directory where .mcr files live (app's Documents).
 * Files are named "card1.mcr" and "card2.mcr". */
void mcard_set_dir(const char *dir);

/* Call after mcard_set_dir. Creates the .mcr file if absent. */
int mcard_init(void);

void mcard_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif /* MCARD_H */
