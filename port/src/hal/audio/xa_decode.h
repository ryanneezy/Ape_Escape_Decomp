/* xa_decode.h: XA-ADPCM decoding (T31).
 *
 * Decodes CD-ROM XA Mode 2 Form 2 audio sectors.
 * Each sector has 18 sound groups of 128 bytes.
 * 4-bit or 8-bit ADPCM, mono or stereo, at 18.9 or 37.8 kHz. */
#ifndef XA_DECODE_H
#define XA_DECODE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define XA_SUBHEADER_OFS  16  /* subheader offset in raw 2352-byte sector */
#define XA_DATA_OFS       24  /* audio data starts here */
#define XA_DATA_SIZE    2304  /* 18 sound groups * 128 bytes */

/* Subheader submode bits. */
#define XA_SUBMODE_EOF    (1 << 7)
#define XA_SUBMODE_RT     (1 << 6)
#define XA_SUBMODE_FORM2  (1 << 5)
#define XA_SUBMODE_TRIG   (1 << 4)
#define XA_SUBMODE_DATA   (1 << 3)
#define XA_SUBMODE_AUDIO  (1 << 2)
#define XA_SUBMODE_VIDEO  (1 << 1)
#define XA_SUBMODE_EOR    (1 << 0)

/* Coding info bits (subheader byte 3). */
#define XA_CODING_STEREO   (1 << 0)
#define XA_CODING_18900HZ  (0 << 2)
#define XA_CODING_37800HZ  (1 << 2)
#define XA_CODING_4BIT     (0 << 4)
#define XA_CODING_8BIT     (1 << 4)

/* Persistent decoder state (one per channel, or per mono stream). */
typedef struct XaDecoderState {
    int32_t prev0, prev1; /* previous two samples per channel */
} XaDecoderState;

/* Reset decoder state. */
void xa_decoder_reset(XaDecoderState *left, XaDecoderState *right);

/* Decode one XA-ADPCM sector.
 * raw_sector: 2352-byte raw CD sector.
 * out: output buffer; must hold enough for one sector of decoded PCM.
 *   4-bit mono 37.8 kHz:  4032 samples (1 channel)
 *   4-bit stereo 37.8 kHz: 4032 samples (2 channels interleaved)
 *   4-bit mono 18.9 kHz:  2016 samples
 *   etc.
 * Returns number of SAMPLE PAIRS (stereo) or SAMPLES (mono) written.
 * Returns 0 if the sector is not an audio sector. */
int xa_decode_sector(
    const uint8_t *raw_sector,
    int16_t *out,
    XaDecoderState *left,
    XaDecoderState *right,
    int *out_stereo,
    int *out_rate_hz);

#ifdef __cplusplus
}
#endif

#endif /* XA_DECODE_H */
