/* input_gc.h: GameController framework integration (T41).
 *
 * Manages physical controller connections and maps GCExtendedGamepad /
 * GCDualSenseGamepad / GCKeyboard input to InputFrame.
 *
 * Call gc_input_init() once at startup. Each tick before input_poll(),
 * call gc_input_sample() to snapshot the latest controller state into
 * the input pipeline via input_set_frame(). */
#ifndef INPUT_GC_H
#define INPUT_GC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void gc_input_init(void);
void gc_input_shutdown(void);

/* Sample the most-recently-connected controller (or keyboard)
 * and push the result into input_set_frame. */
void gc_input_sample(void);

/* Returns 1 if a physical controller (not keyboard) is connected. */
int  gc_input_has_controller(void);

/* Set rumble output. Called from input_fire_rumble callback. */
void gc_input_set_rumble(uint8_t small_motor, uint8_t big_motor);

#ifdef __cplusplus
}
#endif

#endif /* INPUT_GC_H */
