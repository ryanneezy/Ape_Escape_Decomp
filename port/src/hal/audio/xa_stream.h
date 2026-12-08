/* xa_stream.h: XA audio streaming from CD image (T31).
 *
 * Called from hal_cd when CdlReadS is issued in XA mode.
 * Reads raw sectors, decodes XA-ADPCM, resamples to 44100 Hz,
 * and writes to a ring buffer that the audio output mixes in. */
#ifndef XA_STREAM_H
#define XA_STREAM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void xa_stream_init(void);

/* Start streaming from the given LBA with the given filter. */
void xa_stream_start(uint32_t start_lba, uint8_t filter_file, uint8_t filter_chan);

/* Stop streaming. */
void xa_stream_stop(void);

/* Mute/unmute the XA output. */
void xa_stream_set_mute(int mute);

/* Called once per vblank from the CD pump.
 * Reads and decodes enough sectors to fill the ring for one vblank. */
void xa_stream_pump(void);

/* Read decoded and resampled XA PCM (interleaved L/R, 16-bit signed).
 * Returns sample pairs written. Called from audio_out render callback. */
uint32_t xa_stream_read(int16_t *buf, uint32_t max_pairs);

/* Discard up to max_pairs from the XA ring without copying (fast-forward mute). */
void xa_stream_drain(uint32_t max_pairs);

/* Returns 1 if XA streaming is active. */
int xa_stream_active(void);

#ifdef __cplusplus
}
#endif

#endif /* XA_STREAM_H */
