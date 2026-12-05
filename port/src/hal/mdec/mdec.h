/* mdec.h: MDEC (Motion Decoder) HLE (T24).
 *
 * Implements the DecDCT* Psy-Q functions for FMV playback.
 * The PS1 MDEC hardware performs IDCT and YCbCr->RGB conversion.
 *
 * Flow:
 *   DecDCTReset  — reset state
 *   DecDCTvlcBuild — build VLC lookup table (not used by this game's player)
 *   DecDCTin     — submit RLE/DCT coefficient data for IDCT
 *   DecDCTout    — start output: IDCT + color convert into output buffer
 *   DecDCToutCallback — register completion callback */
#ifndef MDEC_H
#define MDEC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void mdec_init(void);

#ifdef __cplusplus
}
#endif

#endif /* MDEC_H */
