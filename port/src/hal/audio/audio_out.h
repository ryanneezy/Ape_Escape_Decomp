/* audio_out.h: platform audio output API (T32).
 *
 * Thin wrapper around the system audio API (AudioUnit on Apple,
 * AAudio/OpenSL on Android, etc.). Pulls from the SPU output ring
 * on a real-time callback thread.
 *
 * Call audio_out_start() after spu_init(). The audio callback
 * will call spu_read_output() to fetch mixed samples. */
#ifndef AUDIO_OUT_H
#define AUDIO_OUT_H

#ifdef __cplusplus
extern "C" {
#endif

/* Start/stop the audio output device.
 * sample_rate: 44100. channels: 2 (stereo). */
int  audio_out_start(void);
void audio_out_stop(void);

/* Mute control (for pause). */
void audio_out_set_mute(int mute);

/* Signal that fast-forward is active. Behavior depends on ae_audio_ff_mode():
 * AE_AUDIO_FF_MUTE  — silence while active (no pitched-up audio).
 * AE_AUDIO_FF_PITCH — let the ring buffer overflow, audio plays pitched up. */
void audio_out_set_fast_forward(int active);

/* Returns 1 if audio is currently playing. */
int  audio_out_is_running(void);

#ifdef __cplusplus
}
#endif

#endif /* AUDIO_OUT_H */
