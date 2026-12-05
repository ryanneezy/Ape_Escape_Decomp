/* xa_decode.c: XA-ADPCM decoding (T31).
 *
 * Reference: ECMA-130 annex B (Green Book CD-ROM XA audio).
 * Each sector has 18 sound groups. Each group is 128 bytes:
 *   4 bytes of sound parameters (filter/range per unit)
 *   4 bytes copy of sound parameters
 *   112 bytes of ADPCM data (28 samples * 4 bytes)
 *
 * 4-bit mode: 8 sound units per group, 28 nibbles per unit = 28 samples.
 * Total: 18 groups * 8 units * 28 = 4032 samples per sector at 37.8 kHz.
 * At 18.9 kHz: half that rate. Stereo interleaves units (even=L, odd=R). */

#include "xa_decode.h"
#include <string.h>

static const int32_t xa_filter_k0[5] = { 0, 60, 115,  98, 122 };
static const int32_t xa_filter_k1[5] = { 0,  0, -52, -55, -60 };

static int16_t clamp16(int32_t v) {
    if (v < -32768) return -32768;
    if (v >  32767) return  32767;
    return (int16_t)v;
}

void xa_decoder_reset(XaDecoderState *left, XaDecoderState *right) {
    left->prev0 = left->prev1 = 0;
    right->prev0 = right->prev1 = 0;
}

static int decode_4bit_group(
    const uint8_t *group,       /* 128 bytes: 4 param + 4 param_copy + 112 data */
    int16_t *out,
    int stereo,
    XaDecoderState *left,
    XaDecoderState *right)
{
    int total_samples = 0;
    int units = stereo ? 8 : 8;

    for (int unit = 0; unit < units; unit++) {
        uint8_t param = group[unit % 4 + (unit >= 4 ? 4 : 0)];
        int range  = param & 0x0F;
        int filter = (param >> 4) & 0x0F;
        if (filter > 4) filter = 4;

        XaDecoderState *st;
        if (stereo)
            st = (unit & 1) ? right : left;
        else
            st = left;

        for (int s = 0; s < 28; s++) {
            uint8_t byte = group[16 + s * 4 + (unit / 2)];
            int32_t nibble;
            if (unit & 1)
                nibble = (byte >> 4) & 0x0F;
            else
                nibble = byte & 0x0F;

            /* Sign extend 4-bit. */
            if (nibble >= 8) nibble -= 16;

            int32_t sample = nibble << (12 - range);
            sample += (xa_filter_k0[filter] * st->prev0 + xa_filter_k1[filter] * st->prev1 + 32) >> 6;

            int16_t clamped = clamp16(sample);
            st->prev1 = st->prev0;
            st->prev0 = clamped;

            if (stereo) {
                out[total_samples * 2 + (unit & 1)] = clamped;
                if (unit & 1) total_samples++;
            } else {
                out[total_samples++] = clamped;
            }
        }
    }

    return total_samples;
}

int xa_decode_sector(
    const uint8_t *raw_sector,
    int16_t *out,
    XaDecoderState *left,
    XaDecoderState *right,
    int *out_stereo,
    int *out_rate_hz)
{
    uint8_t submode = raw_sector[XA_SUBHEADER_OFS + 2];
    if (!(submode & XA_SUBMODE_AUDIO)) return 0;

    uint8_t coding = raw_sector[XA_SUBHEADER_OFS + 3];
    int stereo = (coding & XA_CODING_STEREO) ? 1 : 0;
    int rate = (coding & XA_CODING_37800HZ) ? 37800 : 18900;

    if (out_stereo) *out_stereo = stereo;
    if (out_rate_hz) *out_rate_hz = rate;

    const uint8_t *data = raw_sector + XA_DATA_OFS;
    int total = 0;

    for (int g = 0; g < 18; g++) {
        const uint8_t *group = data + g * 128;
        int16_t *dst = stereo ? (out + total * 2) : (out + total);
        int n = decode_4bit_group(group, dst, stereo, left, right);
        total += n;
    }

    return total;
}
