/* input_types.h: virtual pad and input pipeline types (T40, ARCHITECTURE 9). */
#ifndef INPUT_TYPES_H
#define INPUT_TYPES_H

#include <stdint.h>

/* A single frame of virtual DualShock state.
 * Buttons are active-low (0 = pressed), matching the PS1 PadRecv format.
 * Sticks are 0x00-0xFF, centre at 0x80. */
typedef struct InputFrame {
    uint16_t buttons;
    uint8_t  lx, ly;
    uint8_t  rx, ry;
    uint8_t  _pad[2];
} InputFrame;

/* Rumble output from the game (Pad_Vibrate_8001418C). */
typedef struct InputRumble {
    uint8_t small_motor; /* 0 or 1 */
    uint8_t big_motor;   /* 0-255 */
} InputRumble;

/* Callback the platform registers to receive rumble events. */
typedef void (*input_rumble_cb)(const InputRumble *rumble, void *user);

/* Input recording file header. Little-endian on disk. */
#define INPUT_REC_MAGIC 0x41504549 /* "APEI" */
#define INPUT_REC_VERSION 1

typedef struct InputRecHeader {
    uint32_t magic;
    uint32_t version;
    uint32_t frame_count;
    uint32_t reserved;
} InputRecHeader;

#endif /* INPUT_TYPES_H */
