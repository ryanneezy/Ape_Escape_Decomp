/* input.h: input pipeline API (T40, ARCHITECTURE 9.2).
 *
 * Pipeline: device -> mapping -> preset -> virtual pad.
 * Classic preset (identity mapping) is the only one for now.
 * Each tick, the headless runner or app shell calls input_poll()
 * which writes the current InputFrame into the virtual pad
 * (hal_pad_set_buttons / hal_pad_set_sticks in psyq_stubs). */
#ifndef INPUT_H
#define INPUT_H

#include "input_types.h"

#ifdef __cplusplus
extern "C" {
#endif

void input_init(void);

/* Set the live input frame (called by platform device code). */
void input_set_frame(const InputFrame *f);

/* Get the current live frame (for recording). */
void input_get_frame(InputFrame *out);

/* Poll: push the current frame into the virtual pad.
 * Called once per vblank, before hal_pad_write_vpad. */
void input_poll(void);

/* Rumble callback registration. */
void input_set_rumble_cb(input_rumble_cb cb, void *user);

/* Called by the libpad stub when the game writes motor data. */
void input_fire_rumble(uint8_t small_motor, uint8_t big_motor);

/* Recording / replay (input_record.c). */
int  input_rec_start(const char *path);
void input_rec_stop(void);
int  input_replay_load(const char *path);
void input_replay_unload(void);
int  input_replay_active(void);

/* When replay is active, input_poll reads from the replay file
 * instead of the live frame. */

#ifdef __cplusplus
}
#endif

#endif /* INPUT_H */
