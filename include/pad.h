#ifndef PAD_H
#define PAD_H

// Types other files define, for the prototypes below.
struct PadSampleBytes;

// D_800E53E0_pad: the controller block (0x1D0 bytes; D_800E55B0_nearMonkeys follows).
// Filled once a frame by Pad_Update_80013254 from the two libpad receive buffers
// (D_800E5390_padBufs port 1, D_800E53B2_padBufPort2 port 2; PadInitDirect in Game_InitSystem_8005CD70).
//   0x000-0x143  a 40-frame ring of analog stick samples plus per-sample analysis
//   0x144-0x157  pad ids and the DualShock actuator (vibration) buffers
//   0x158-0x177  buttons: held / changed / repeat for both ports, ring head, init flags
//   0x178-0x1C3  analog stick results read by the player code
// The original code also reaches it through absolute alias symbols
// (D_800E5480_padStick = stick, D_800E5538_padHeld = held, ...); keep those as they are.

#include "padbuttons.h"
#include "libpad.h"

// A libpad receive buffer (PadInitDirect): D_800E5390_padBufs (port 1), D_800E53B2_padBufPort2 (port 2).
// The two are one array, declared `extern PadRecv D_800E5390_padBufs[2];` ([1] is D_800E53B2_padBufPort2):
// Game_InitSystem_8005CD70 and CardMenu_Main_80136AB8 pass &[0] / &[1] to PadInitDirect,
// Boot_Main_80136000 shows the pad notice unless status is 0 and id >> 4 == 7 (an analog pad).
typedef struct PadRecv {
    u8 status;              // 0x00 PADRECV_*
    u8 id;                  // 0x01 terminal type, 0x73 = analog (Pad_ReadSticks_8001300C)
    u8 btn[2];              // 0x02 active-low button bytes
    u8 rx, ry, lx, ly;      // 0x04 analog sticks, 0x80 = centre
    u8 pad08[0x1A];         // 0x08 the rest of libpad's receive buffer: PadInitDirect gets the whole buffer and the pad
                            //      driver fills it
} PadRecv;

// PadRecv.status, from the code. NONE: every reader takes nothing from the buffer: Pad_FixRecv_800130D8 forces the
// button bytes released, the attract demo's abort test skips it, Galaxy Monkey's pad read takes no stick directions
// from it and its stick read skips it; libpad writes
// it after a failed exchange, Pad_Update_80013254 and Galaxy Monkey's pad poll write it for a pad libpad reports as
// PadStateFindCTP1 whose id is not 0x73 (not analog), and Galaxy Monkey's pad read for any id but 0x73. OK: the readers
// that test for it read the buffer: MINI3's pad update takes the buttons and sticks, and the boot screen skips its pad
// notice when it is OK and the id's high nibble is 7 (an analog pad). MINI1 and MINI2 test it in one halfword with the
// id, left as numbers.
#define PADRECV_OK 0
#define PADRECV_NONE 0xFF

// Pad.flags, from the code: how far Pad_Setup_80012CA0 got. MAIN_MODE_SET: written alone (ACT_ALIGNED cleared) once
// libpad accepted PadSetMainMode with lock 3 for id 7 (the current mode's offset when the current id is 7, else the
// id-table entry that is 7; Pad_Setup returns -1 when there is none); while it is set Pad_Setup skips that step.
// ACT_ALIGNED: ORed in once libpad accepted PadSetActAlign (that step itself is gated by actAligned, not by this bit).
// Pad_Setup(0) clears the whole word (through its word pointer into the motor buffer). Pad_Update_80013254 reads it
// through the alias: with libpad's PadStateFindPad it calls Pad_Setup(0) unless MAIN_MODE_SET is set, with
// PadStateStable it calls Pad_Setup(1) unless both bits are set, and with both set Pad_Setup(0) when the current id is
// not 7. Galaxy Monkey keeps the same two steps per player in its own byte (GALAXY_PAD_).
#define PADSETUP_MAIN_MODE_SET 0x1
#define PADSETUP_ACT_ALIGNED 0x2

// One stick sample, written by Pad_ReadSticks_8001300C from the receive buffer:
// b[0] right X, b[1] right Y, b[2] left X, b[3] left Y, signed around 0,
// + = right / up (x = raw - 0x80, y = 0x7F - raw). Demos record whole words.
typedef union PadSample {
    s32 w;
    s8 b[4];
    u8 ub[4];
} PadSample;

// The two stick classes. Player_Update_800607E0 also reads them as one word
// (0 = both sticks idle), and only a union reproduces that load: a
// `*(s32 *)&` cast builds the address in a register first.
typedef union PadStickState {
    s32 any;                // both at once
    struct {
        u16 left;           // 0x178 left stick: PAD_LEFT_IDLE, 2 / 4 / 8 by leftMag
        u16 right;          // 0x17A right stick: PAD_RIGHT_IDLE, 4 / 8 flick, 0x80 held, 0x10 / 0x20 spinning
    } s;
} PadStickState;

// The idle stick classes, from the code. Pad_Update_80013254 writes left 0 while leftMag is 0 (inside the dead
// zone), and right 0 until the stick reaches full deflection (rightMag 125) and again once a held stick drops under
// |x| + |y| 70; both also for a class it does not know. Every reader takes 0 as no input from that stick: the
// PlayerCond tests (the player's scratchpad copies, which Player_Update_800607E0 also sets to 0 while the pad is
// masked), the player's own state code, and the gadget and Radar tests of the right stick. 2 / 4 / 8 and the right
// stick's 4 / 8 / 0x10 / 0x20 / 0x80 stay numbers.
#define PAD_LEFT_IDLE 0
#define PAD_RIGHT_IDLE 0

typedef struct Pad {
    PadSample samples[40];  // 0x000 ring of stick samples, newest at [head]
    PadSample stick;        // 0x0A0 copy of samples[head] (alias D_800E5480_padStick; D_800E5483_padStickLeftY = left Y)
    u16 rightGesture[40];   // 0x0A4 per sample: 0 = not analysed yet, 1 = none; a flick 2 forward / 0x40 back / 4, 8 sideways
                            //       (rightFwd / rightSide past +-2896), 0x10 / 0x20 turning clockwise / counter-clockwise (rightTurn past +-2845)
    u8 rightMagHist[40];    // 0x0F4 per sample: rightMag
    u8 rightStateHist[40];  // 0x11C per sample: state.s.right
    u16 id;                 // 0x144 port 1 (status << 8) | terminal type (s16 in Pad_Setup_80012CA0)
    u16 id2;                // 0x146 port 2
    u8 motor[2];            // 0x148 PadSetAct buffer, port 1: [0] small motor, [1] large motor power (D_800E5528_padMotor0 / D_800E5529_padMotor1)
    u8 motorTime[2];        // 0x14A frames left per motor; Pad_StopVibrate_8001422C(n) clears motor[n] at 0
    u8 act2[4];             // 0x14C PadSetAct buffer, port 2 (length 0)
    u8 actAlign[6];         // 0x150 PadSetActAlign table (Pad_Setup_80012CA0)
    u8 actAligned;          // 0x156 PadSetActAlign done
    s32 held;               // 0x158 port 1 buttons down, PAD_* bits (alias D_800E5538_padHeld)
    s32 held2;              // 0x15C port 2
    s32 changed;            // 0x160 held ^ last frame's held; (changed & held) = newly pressed
    s32 changed2;           // 0x164 port 2
    s32 repeat;             // 0x168 newly pressed, plus d-pad auto-repeat after 16 frames (alias D_800E5548_padRepeat)
    s32 repeat2;            // 0x16C port 2
    u32 head;               // 0x170 index of the newest sample (0-39); unsigned: `(head + i) % 40`
    s32 flags;              // 0x174 PADSETUP_* (alias D_800E5554_padFlags)
    PadStickState state;    // 0x178 stick classes (alias D_800E5558_padLeftState)
    u16 unk17C;             // 0x17C only copied to the scratchpad by Player_Update
    u16 rightFlick;         // 0x17E bits raised this frame when the stick reaches full deflection: 8 after a fast jump, 4 otherwise (alias D_800E555E_padRightFlick)
    u16 leftMag;            // 0x180 left stick deflection 0-127 after a dead zone of 21 (alias D_800E5560_padLeftMag)
    u16 rightMag;           // 0x182 right stick deflection 0-127 (alias D_800E5562_padRightMag)
    SVECTOR leftDir;        // 0x184 left stick unit direction (VectorNormalSS)
    SVECTOR rightDir;       // 0x18C right stick unit direction
    SVECTOR leftWorld;      // 0x194 leftDir rotated by the camera matrix D_800EC3F0_cameraRot
    SVECTOR rightWorld;     // 0x19C rightDir rotated by the camera matrix
    s32 rightTurn;          // 0x1A4 cross product of the last two right samples (alias D_800E5584_padRightTurn)
    s32 leftTurn;           // 0x1A8 same for the left stick (alias D_800E5588_padLeftTurn)
    s16 rightFwd;           // 0x1AC right stick along the player's facing (the unrotated rightDir.vz in the subjective mode)
    s16 rightSide;          // 0x1AE right stick across the player's facing
    s16 leftFwd;            // 0x1B0 left stick along the player's facing
    s16 leftSide;           // 0x1B2 left stick across the player's facing
    u16 rightSpin;          // 0x1B4 spin score over 30 samples, signed: >7 = 0x10 (clockwise), <-7 = 0x20 (counter-clockwise), seen in game (alias D_800E5594_padRightSpin; s16 in Pad_Update_80013254)
    u16 unk1B6;             // 0x1B6 only copied to the scratchpad by Player_Update
    s16 repeatTimer;        // 0x1B8 frames without a new press; past 16, repeat = held & 0xF000 every 4th frame
    s16 repeatTimer2;       // 0x1BA port 2
    s16 rightTravel;        // 0x1BC sum of |change| of the right stick over the ring (shaking)
    s16 leftTravel;         // 0x1BE same for the left stick
    s32 actionStickMode;    // 0x1C0 PAD_ACTION_STICK_* (alias D_800E55A0_padActionStickMode)
    u8 pad1C4[0xC];         // 0x1C4 no access in retail or the prototype
} Pad;

// Pad.actionStickMode, named from the debug OPTION MENU's text (bns.009800 Title_DebugOptionMenu_80136F6C): its
// "%c Action Stick" row toggles the word between 0 and 1 and prints "Objective" for 0 and "Subjective" for any other
// value. Game_InitSystem_8005CD70 and the memory card screen's two pad set-ups write OBJECTIVE. From the code, its one
// other reader, Pad_Update_80013254 (when its mode argument has bit 0 set), takes the right stick's side / forward
// values from the stick turned by the camera and measured against Spike's facing for OBJECTIVE, and from the stick as
// it is (side = -x, forward = z) otherwise.
// The menu is never opened in the game (its sub-state is never set), so SUBJECTIVE was not seen at work.
#define PAD_ACTION_STICK_OBJECTIVE 0
#define PAD_ACTION_STICK_SUBJECTIVE 1

// Pad_Vibrate_8001418C / Pad_StopVibrate_8001422C motor numbers, Pad.motor[0] and [1]: motor 0 is only switched on
// or off (every Pad_Vibrate call for it passes power 1), motor 1 takes a power level (0x3C-0xB4 in the calls). Which
// physical DualShock motor each one drives was not checked on hardware.
#define PAD_MOTOR_ON_OFF 0
#define PAD_MOTOR_LEVEL 1

extern Pad D_800E53E0_pad;
extern void Pad_Update_80013254(s32);
#ifndef DECLARES_Pad_Vibrate_8001418C
extern void Pad_Vibrate_8001418C(s32 motor, s32 power, s32 frames);
#endif

// src/game/system/pad.c
extern void Pad_ReadSticks_8001300C(void);
extern s32 Pad_Setup_80012CA0(s32 mode);

// Globals other files use too. One defined in C is defined in the file that owns it; the rest live in the image's disassembly.
#ifndef DECLARES_D_800A8B30_demoInput
extern void *D_800A8B30_demoInput;
#endif
extern s32 D_800A8B34_demoInputIdx;
extern s32 D_800A8B38_demoPlaying;
extern PadRecv D_800E5390_padBufs[2];
#ifdef APE_NATIVE
#define D_800E5480_padStick      D_800E53E0_pad.stick.w
#define D_800E5483_padStickLeftY D_800E53E0_pad.stick.b[3]
#define D_800E5528_padMotor0     D_800E53E0_pad.motor[0]
#define D_800E5529_padMotor1     D_800E53E0_pad.motor[1]
#define D_800E5538_padHeld       D_800E53E0_pad.held
#define D_800E5548_padRepeat     D_800E53E0_pad.repeat
#define D_800E5554_padFlags      D_800E53E0_pad.flags
#define D_800E5558_padLeftState  D_800E53E0_pad.state.s.left
#define D_800E555A_padRightState D_800E53E0_pad.state.s.right
#define D_800E555E_padRightFlick D_800E53E0_pad.rightFlick
#define D_800E5560_padLeftMag    D_800E53E0_pad.leftMag
#define D_800E5562_padRightMag   D_800E53E0_pad.rightMag
#define D_800E5584_padRightTurn  D_800E53E0_pad.rightTurn
#define D_800E5588_padLeftTurn   D_800E53E0_pad.leftTurn
#define D_800E5594_padRightSpin  D_800E53E0_pad.rightSpin
#define D_800E55A0_padActionStickMode D_800E53E0_pad.actionStickMode
#else
#ifndef DECLARES_D_800E5480_padStick
extern struct PadSampleBytes D_800E5480_padStick;
#endif
extern s8 D_800E5483_padStickLeftY;
#ifndef DECLARES_D_800E5538_padHeld
extern s32 D_800E5538_padHeld;
#endif
extern u32 D_800E5548_padRepeat;
extern u16 D_800E5562_padRightMag;
extern s32 D_800E5584_padRightTurn;
extern s32 D_800E5588_padLeftTurn;
extern s32 D_800E55A0_padActionStickMode;
#endif

#endif
