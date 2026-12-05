/* test_xa_adpcm.c: XA-ADPCM decoder unit tests (T31). */
#include "xa_decode.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Build a minimal XA audio sector for testing. */
static void make_test_sector(uint8_t *raw, uint8_t file, uint8_t chan,
                             uint8_t coding, int silence) {
    memset(raw, 0, 2352);

    /* Subheader at offset 16 (duplicated at 20). */
    raw[XA_SUBHEADER_OFS + 0] = file;
    raw[XA_SUBHEADER_OFS + 1] = chan;
    raw[XA_SUBHEADER_OFS + 2] = XA_SUBMODE_AUDIO | XA_SUBMODE_RT | XA_SUBMODE_FORM2;
    raw[XA_SUBHEADER_OFS + 3] = coding;
    /* Copy of subheader. */
    raw[XA_SUBHEADER_OFS + 4] = file;
    raw[XA_SUBHEADER_OFS + 5] = chan;
    raw[XA_SUBHEADER_OFS + 6] = raw[XA_SUBHEADER_OFS + 2];
    raw[XA_SUBHEADER_OFS + 7] = coding;

    if (silence) {
        /* All-zero ADPCM data with filter 0 and range 0 produces silence. */
        return;
    }

    /* Put some non-zero nibbles to exercise the decoder. */
    uint8_t *data = raw + XA_DATA_OFS;
    for (int g = 0; g < 18; g++) {
        uint8_t *group = data + g * 128;
        /* Sound params: range=4, filter=1 for all 8 units. */
        for (int u = 0; u < 4; u++) {
            group[u] = 0x14; /* filter=1, range=4 */
        }
        for (int u = 0; u < 4; u++) {
            group[4 + u] = 0x14;
        }
        /* Fill sample bytes with alternating nibbles. */
        for (int s = 0; s < 28; s++) {
            for (int b = 0; b < 4; b++) {
                group[16 + s * 4 + b] = 0x37; /* nibbles: 7 and 3 */
            }
        }
    }
}

static void test_decode_silence(void) {
    uint8_t raw[2352];
    int16_t out[4032 * 2];
    XaDecoderState left, right;

    xa_decoder_reset(&left, &right);
    make_test_sector(raw, 1, 0, XA_CODING_37800HZ | XA_CODING_4BIT, 1);

    int stereo = -1, rate = -1;
    int n = xa_decode_sector(raw, out, &left, &right, &stereo, &rate);

    assert(n > 0);
    assert(stereo == 0); /* mono */
    assert(rate == 37800);

    /* All samples should be zero (silence). */
    for (int i = 0; i < n; i++) {
        assert(out[i] == 0);
    }
    printf("  silence decode: %d samples OK\n", n);
}

static void test_decode_nonzero(void) {
    uint8_t raw[2352];
    int16_t out[4032 * 2];
    XaDecoderState left, right;

    xa_decoder_reset(&left, &right);
    make_test_sector(raw, 1, 0, XA_CODING_37800HZ | XA_CODING_4BIT, 0);

    int stereo = -1, rate = -1;
    int n = xa_decode_sector(raw, out, &left, &right, &stereo, &rate);

    assert(n > 0);
    assert(stereo == 0);
    assert(rate == 37800);

    /* At least some samples should be non-zero. */
    int nonzero = 0;
    for (int i = 0; i < n; i++) {
        if (out[i] != 0) nonzero++;
    }
    assert(nonzero > 0);
    printf("  nonzero decode: %d samples, %d nonzero OK\n", n, nonzero);
}

static void test_decode_stereo(void) {
    uint8_t raw[2352];
    int16_t out[4032 * 2];
    XaDecoderState left, right;

    xa_decoder_reset(&left, &right);
    make_test_sector(raw, 1, 0, XA_CODING_37800HZ | XA_CODING_4BIT | XA_CODING_STEREO, 0);

    int stereo = -1, rate = -1;
    int n = xa_decode_sector(raw, out, &left, &right, &stereo, &rate);

    assert(n > 0);
    assert(stereo == 1);
    assert(rate == 37800);
    printf("  stereo decode: %d sample pairs OK\n", n);
}

static void test_non_audio_sector(void) {
    uint8_t raw[2352];
    int16_t out[4032 * 2];
    XaDecoderState left, right;

    xa_decoder_reset(&left, &right);
    memset(raw, 0, 2352);
    /* Submode = data, not audio. */
    raw[XA_SUBHEADER_OFS + 2] = XA_SUBMODE_DATA;

    int n = xa_decode_sector(raw, out, &left, &right, NULL, NULL);
    assert(n == 0);
    printf("  non-audio sector: correctly skipped\n");
}

int main(void) {
    printf("xa_adpcm tests:\n");
    test_decode_silence();
    test_decode_nonzero();
    test_decode_stereo();
    test_non_audio_sector();
    printf("xa_adpcm: all tests passed\n");
    return 0;
}
