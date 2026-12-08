/* xa_stream.c: XA audio streaming from CD image (T31).
 *
 * On PS1, the CD drive hardware reads sectors at 75/sec (single speed)
 * or 150/sec (double), filters by file/channel, decodes XA-ADPCM and
 * feeds the result into the SPU mixer at 37800 or 18900 Hz.
 *
 * We emulate this by reading raw sectors from the disc image, decoding
 * the ADPCM, resampling to 44100 Hz, and writing to a lock-free ring.
 * The audio output callback reads from both the SPU ring and the XA ring. */

#include "xa_stream.h"
#include "xa_decode.h"
#include "hal_cd.h"
#include "cd_image.h"
#include <stdatomic.h>
#include <string.h>

/* Ring buffer for decoded XA PCM (interleaved stereo 16-bit, 44100 Hz).
 * 4 vblanks of buffering at 882 pairs/vblank = ~3528 pairs. */
#define XA_RING_SIZE 8192
static int16_t  xa_ring[XA_RING_SIZE * 2]; /* stereo pairs */
static atomic_uint xa_ring_write;
static atomic_uint xa_ring_read;

static int      xa_active;
static int      xa_muted;
static uint32_t xa_lba;         /* current read position */
static uint8_t  xa_filter_file;
static uint8_t  xa_filter_chan;
static XaDecoderState xa_dec_left, xa_dec_right;

/* Resample state (linear interpolation from 37800/18900 to 44100). */
static int32_t  xa_resample_frac;  /* 16.16 fixed point position */
static int32_t  xa_resample_step;  /* step in 16.16 */
static int16_t  xa_prev_l, xa_prev_r;

/* Temporary decode buffer: max 4032 stereo pairs per sector. */
static int16_t  xa_decode_buf[4032 * 2];

void xa_stream_init(void) {
    xa_active = 0;
    xa_muted = 0;
    atomic_store(&xa_ring_write, 0);
    atomic_store(&xa_ring_read, 0);
    xa_decoder_reset(&xa_dec_left, &xa_dec_right);
    xa_resample_frac = 0;
    xa_prev_l = xa_prev_r = 0;
}

void xa_stream_start(uint32_t start_lba, uint8_t filter_file, uint8_t filter_chan) {
    xa_stream_stop();
    xa_lba = start_lba;
    xa_filter_file = filter_file;
    xa_filter_chan = filter_chan;
    xa_decoder_reset(&xa_dec_left, &xa_dec_right);
    xa_resample_frac = 0;
    xa_prev_l = xa_prev_r = 0;
    atomic_store(&xa_ring_write, 0);
    atomic_store(&xa_ring_read, 0);
    xa_active = 1;
}

void xa_stream_stop(void) {
    xa_active = 0;
}

void xa_stream_set_mute(int mute) {
    xa_muted = mute;
}

int xa_stream_active(void) {
    return xa_active;
}

static uint32_t ring_avail(void) {
    uint32_t w = atomic_load_explicit(&xa_ring_write, memory_order_acquire);
    uint32_t r = atomic_load_explicit(&xa_ring_read, memory_order_relaxed);
    return (w - r) % XA_RING_SIZE;
}

static uint32_t ring_free(void) {
    return XA_RING_SIZE - 1 - ring_avail();
}

static void ring_write_pair(int16_t l, int16_t r) {
    uint32_t w = atomic_load_explicit(&xa_ring_write, memory_order_relaxed);
    uint32_t idx = w % XA_RING_SIZE;
    xa_ring[idx * 2]     = l;
    xa_ring[idx * 2 + 1] = r;
    atomic_store_explicit(&xa_ring_write, w + 1, memory_order_release);
}

static void resample_and_write(const int16_t *decoded, int n_samples, int stereo, int rate) {
    if (rate <= 0) return;

    xa_resample_step = (rate << 16) / 44100;

    for (int i = 0; i < n_samples; ) {
        /* Advance fractional position. */
        while (xa_resample_frac >= (1 << 16) && i < n_samples) {
            xa_resample_frac -= (1 << 16);
            if (stereo) {
                xa_prev_l = decoded[i * 2];
                xa_prev_r = decoded[i * 2 + 1];
            } else {
                xa_prev_l = xa_prev_r = decoded[i];
            }
            i++;
        }

        if (ring_free() == 0) break;

        /* Output resampled sample. */
        int16_t next_l, next_r;
        if (i < n_samples) {
            if (stereo) {
                next_l = decoded[i * 2];
                next_r = decoded[i * 2 + 1];
            } else {
                next_l = next_r = decoded[i];
            }
        } else {
            next_l = xa_prev_l;
            next_r = xa_prev_r;
        }

        int32_t frac = xa_resample_frac;
        int16_t out_l = (int16_t)(((int32_t)xa_prev_l * ((1 << 16) - frac) + (int32_t)next_l * frac) >> 16);
        int16_t out_r = (int16_t)(((int32_t)xa_prev_r * ((1 << 16) - frac) + (int32_t)next_r * frac) >> 16);

        ring_write_pair(out_l, out_r);
        xa_resample_frac += xa_resample_step;
    }
}

void xa_stream_pump(void) {
    if (!xa_active) return;

    CdImage *disc = hal_cd_get_image();
    if (!disc) return;

    /* Read enough sectors to keep the ring ~2 vblanks ahead.
     * At 37800 Hz: ~756 raw samples/vblank -> ~882 at 44100.
     * We read up to 4 sectors per pump to stay ahead. */
    int sectors_to_read = 4;

    for (int s = 0; s < sectors_to_read; s++) {
        if (ring_free() < 1024) break;

        uint8_t raw[2352];
        if (cd_image_read_sector_raw(disc, xa_lba, raw) != 0) {
            xa_active = 0;
            return;
        }

        /* Check subheader file/channel filter. */
        uint8_t file = raw[XA_SUBHEADER_OFS + 0];
        uint8_t chan = raw[XA_SUBHEADER_OFS + 1];
        uint8_t submode = raw[XA_SUBHEADER_OFS + 2];

        xa_lba++;

        if (!(submode & XA_SUBMODE_AUDIO)) continue;
        if (file != xa_filter_file || chan != xa_filter_chan) continue;

        int stereo = 0, rate_hz = 0;
        int n = xa_decode_sector(raw, xa_decode_buf, &xa_dec_left, &xa_dec_right,
                                 &stereo, &rate_hz);
        if (n <= 0) continue;

        resample_and_write(xa_decode_buf, n, stereo, rate_hz);

        if (submode & XA_SUBMODE_EOF) {
            xa_active = 0;
            return;
        }
    }
}

uint32_t xa_stream_read(int16_t *buf, uint32_t max_pairs) {
    if (xa_muted || !xa_active) return 0;

    uint32_t avail = ring_avail();
    if (avail > max_pairs) avail = max_pairs;

    uint32_t r = atomic_load_explicit(&xa_ring_read, memory_order_relaxed);
    for (uint32_t i = 0; i < avail; i++) {
        uint32_t idx = (r + i) % XA_RING_SIZE;
        buf[i * 2]     = xa_ring[idx * 2];
        buf[i * 2 + 1] = xa_ring[idx * 2 + 1];
    }
    atomic_store_explicit(&xa_ring_read, r + avail, memory_order_release);

    return avail;
}

void xa_stream_drain(uint32_t max_pairs) {
    uint32_t avail = ring_avail();
    if (avail > max_pairs) avail = max_pairs;
    uint32_t r = atomic_load_explicit(&xa_ring_read, memory_order_relaxed);
    atomic_store_explicit(&xa_ring_read, r + avail, memory_order_release);
}
