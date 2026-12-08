// pad.c: the controller: libpad setup (main mode, actuator alignment), the state wait, the stick reads,
// the demo input, the per-frame read (buttons, sticks, gestures, demo playback), the stick-to-d-pad
// mapping and vibration, 0x80012CA0-0x80014258, Pad_Setup .. Pad_StopVibrate in address order. One of
// the developers' original files, recovered from the link layout (nop padding on both sides: 2 words
// after Sony's SetPriority, 2 before SetRCnt at 0x80014260, no boundary in between). It builds in two
// parts: from Pad_Update on, the functions need -mhard-float (the loop-invariant hoisting pin) and the
// ones before it the default register count (tools/data/compiler_assignments.json).
// These are declared below as this file's shipped code needs them, not from their headers.

#define DECLARES_ApplyMatrixSV
#define DECLARES_D_800A8B30_demoInput
#include "ctx.h"
#include "pad.h"
#include "player.h"
#include "game.h"
#include "libgte.h"
#include "libc.h"
#include "camera.h"

// Declared as returning void and taking m as void *, v0 as void * and v1 as void * (Sony's declaration in libgte.h:
// SVECTOR *ApplyMatrixSV(MATRIX *m, SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern void ApplyMatrixSV(void *, void *, void *);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
#ifdef APE_NATIVE
#define D_800E53B2_padBufPort2 D_800E5390_padBufs[1]
#else
extern PadRecv D_800E53B2_padBufPort2;
#endif
#ifndef APE_NATIVE
extern s32 D_800E5554_padFlags;
extern u8 D_800E5528_padMotor0;
extern u8 D_800E5529_padMotor1;
#endif
extern u8 D_800E5564_padLeftDir[]; // not used by the code: declared for the name of this address

// Data other files use too (declared in their headers), defined in the file that owns it.
s32 D_800A8B34_demoInputIdx = 0;
PadRecv D_800E5390_padBufs[2];
Pad D_800E53E0_pad;

// A demo input record (D_800A8B30_demoInput).
typedef struct {
    s32 stick;                          // stick sample word written to Pad.samples[head]
    u32 buttons;                        // raw active-low button bytes; 0 ends the demo
} DemoInputRec;

// Declared as `DemoInputRec *D_800A8B30_demoInput` (pad.h declares `void *D_800A8B30_demoInput`): the shipped code in
// this file needs it.
DemoInputRec *D_800A8B30_demoInput = (DemoInputRec *)0x801A0800;

s32 Pad_WaitStable_80012FA4(void);

// ---- Setup and reading ---------------------------------------------------

s32 Pad_Setup_80012CA0(s32 mode) {
    s32 i, n, t;
    s32 *q;
    Pad *p;

    if (mode == 0) {
        PadSetAct(0, D_800E53E0_pad.motor, 2);
        PadSetAct(0x10, D_800E53E0_pad.act2, 0);
        D_800E53E0_pad.id2 = 0;
        D_800E53E0_pad.id = 0;
        D_800E53E0_pad.actAligned = 0;

        if (D_800A8B38_demoPlaying == 0) {
            D_800E53E0_pad.head = 0;
            D_800E53E0_pad.held2 = 0;
            D_800E53E0_pad.held = 0;

            for (i = 0; i < 40; i++) {
                D_800E53E0_pad.samples[i].w = 0;
                D_800E53E0_pad.rightGesture[i] = 0;
            }

            for (i = 0; i < 6; i++) {
                D_800E53E0_pad.actAlign[i] = 0xFF;
            }
        }

        q = (s32 *)D_800E53E0_pad.motor;
        q[0] = 0;
        q[1] = 0;
        q[11] = 0;
        return 0;
    }

    if (Pad_WaitStable_80012FA4() == -1) {
        return -1;
    }

    p = &D_800E53E0_pad;
    if (!(p->flags & PADSETUP_MAIN_MODE_SET)) {
        if (PadInfoMode(0, InfoModeCurID, 0) != 7) {
            n = PadInfoMode(0, InfoModeIdTable, -1);
            for (i = 0; i < n; i++) {
                if (PadInfoMode(0, InfoModeIdTable, i) == 7) {
                    while (!PadSetMainMode(0, i, 3)) {
                        if (Pad_WaitStable_80012FA4() == -1) {
                            return -1;
                        }
                    }

                    p->flags = PADSETUP_MAIN_MODE_SET;
                    // goto next skips the not-found return; a break plus an i >= n test changes the code; needed for the byte match
                    goto next;
                }
            }

            return -1;
        }
        while (!PadSetMainMode(0, PadInfoMode(0, InfoModeCurExOffs, 0), 3)) {
            if (Pad_WaitStable_80012FA4() == -1) {
                return -1;
            }
        }

        D_800E53E0_pad.flags = PADSETUP_MAIN_MODE_SET;
    }
next:
    if (Pad_WaitStable_80012FA4() == -1) {
        return -1;
    }

    if (D_800E53E0_pad.actAligned == 0) {
        n = PadInfoAct(0, -1, 0);
        for (i = 0; i < n; i++) {
            t = PadInfoAct(0, i, InfoActFunc);
            if (t == 1) {
                switch (PadInfoAct(0, i, InfoActSub)) {
                case 2:
                    D_800E53E0_pad.actAlign[0] = i;
                    break;
                case 1:
                    D_800E53E0_pad.actAlign[1] = i;
                    break;
                }
            }
        }

        for (;;) {
            if (PadSetActAlign(0, D_800E53E0_pad.actAlign)) {
                break;
            }

            if (Pad_WaitStable_80012FA4() == -1) {
                return -1;
            }
        }

        D_800E53E0_pad.flags |= PADSETUP_ACT_ALIGNED;
        D_800E53E0_pad.actAligned = 1;
    }

    Pad_WaitStable_80012FA4();
    return 0;
}

s32 Pad_WaitStable_80012FA4(void) {
    s32 v;

    v = PadGetState(0);
    while (v != PadStateStable) {
        if (v == PadStateDiscon) {
            return -1;
        }

        if (v == PadStateFindCTP1) {
            return -1;
        }

        v = PadGetState(0);
    }

    return 0;
}

void Pad_ReadSticks_8001300C(void) {
    u32 idx;
    u8 *p;

    idx = (D_800E53E0_pad.head + 1) % 40;
    p = D_800E53E0_pad.samples[idx].ub;

    if (D_800A8B38_demoPlaying == 0) {
        if (D_800E5390_padBufs[0].id != 0x73) {
            D_800E5390_padBufs[0].rx = 0x80;
            D_800E5390_padBufs[0].ry = 0x80;
            D_800E5390_padBufs[0].lx = 0x80;
            D_800E5390_padBufs[0].ly = 0x80;
        }

        p[0] = D_800E5390_padBufs[0].rx + 0x80;
        p[1] = 0x7F - D_800E5390_padBufs[0].ry;
        p[2] = D_800E5390_padBufs[0].lx + 0x80;
        p[3] = 0x7F - D_800E5390_padBufs[0].ly;
        D_800E53E0_pad.rightGesture[idx] = 0;
        D_800E53E0_pad.head = idx;
    }
}

void Pad_FixRecv_800130D8(u8 *buf) {
    s32 status;

    status = buf[0];
    if (status == PADRECV_NONE) {
        buf[2] = status;
        buf[3] = status;
    }

    if ((buf[1] & 0xF) < 3U) {
        buf[4] = 0x80;
        buf[5] = 0x80;
        buf[6] = 0x80;
        buf[7] = 0x80;
    }
}

// ---- Demo input ----------------------------------------------------------

// Attract-demo playback, called each frame by Pad_Update_80013254 while
// D_800A8B38_demoPlaying is set (the title's idle timeout starts a demo, mode
// 0x24). Feeds the next recorded pad word from D_800A8B30_demoInput (at most 0xE0F
// frames) into the controller buffer D_800E53E0_pad. Returns an exit reason for
// Game_Transition_8005D130: 0x22 when a real button is pressed, 0x20 when the recording
// ends, else 0.
s32 Demo_NextInput_80013120(void) {
    u32 idx;
    s32 *p;
    u32 b;
    s32 nb;
    s32 n;
    PadRecv *pad;

    idx = (D_800E53E0_pad.head + 1) % 40;
    p = &D_800E53E0_pad.samples[idx].w;
    n = D_800A8B34_demoInputIdx;
    pad = &D_800E5390_padBufs[0];
    if (pad->status != PADRECV_NONE && (~((pad->btn[0] << 8) | pad->btn[1]) & (PAD_FACE | PAD_SELECT | PAD_START))) {
        D_800A8B38_demoPlaying = 0;
        D_800A8B34_demoInputIdx = 0;
        return TRANSITION_DEMO_ABORT;
    }

    if (D_800A8B30_demoInput[n].buttons == 0) {
end:
        D_800A8B38_demoPlaying = 0;
        D_800A8B34_demoInputIdx = 0;
        return TRANSITION_DEMO_END;
    }

    *p = D_800A8B30_demoInput[n].stick;
    *(u16 *)&pad->btn[0] = D_800A8B30_demoInput[n].buttons;
    b = D_800A8B30_demoInput[n].buttons;
    nb = ~(((b & 0xFF) << 8) | (b >> 8));
    D_800E53E0_pad.changed = D_800E53E0_pad.held ^ nb;
    D_800E53E0_pad.held = nb;
    D_800E53E0_pad.rightGesture[idx] = 0;
    D_800E53E0_pad.head = idx;

    if (n >= 0xE0F) {
        // shares the end-of-demo block above; a copy here does not merge. Needed for the byte match
        goto end;
    }

    D_800A8B34_demoInputIdx = n + 1;
    return 0;
}

// ---- Per-frame read and vibration ----------------------------------------
#define ABS(x) ((x) < 0 ? -(x) : (x))

s32 Pad_StickToDpad_800140D8(s32 buttons);
int Math_Quadrant_80014160(int x, int y);
void Pad_StopVibrate_8001422C(s32 motor);
extern s32 Demo_NextInput_80013120(void);

void Pad_Update_80013254(s32 mode) {
    SVECTOR sv;
    s32 r;
    s32 i;
    s32 j;
    s32 k;
    s32 n;
    s32 q;
    s32 cur;
    s32 prev;
    s32 d1;
    s32 sum;
    s32 a;
    s32 a2v;
    s32 t;
    s32 x;
    s32 z;
    s8 *e;
    s8 *p;
    s8 *o;
    s8 *e1;
    s8 *p1;
    s32 fa;
    s32 fb;
    s32 r2;
    s32 pressed2;
    s32 prev8;
    s32 n8;
    s32 k8;
    s8 *o8;
    PadRecv *pb;
    s32 *qw;
    s32 m;
    s32 v;
    s32 db;
    s32 nv;

    switch (PadGetState(0)) {
    case PadStateDiscon:
        Pad_Setup_80012CA0(0);
        break;
    case PadStateFindPad:
        if (!(D_800E5554_padFlags & PADSETUP_MAIN_MODE_SET)) {
            Pad_Setup_80012CA0(0);
        }
        break;
    case PadStateFindCTP1:
        if (D_800E5390_padBufs[0].id != 0x73) {
            D_800E5390_padBufs[0].status = PADRECV_NONE;
            D_800E5390_padBufs[0].id = 0;
        }
        break;
    case PadStateStable:
        if (D_800E5554_padFlags != (PADSETUP_MAIN_MODE_SET | PADSETUP_ACT_ALIGNED)) {
            Pad_Setup_80012CA0(1);
        } else if (PadInfoMode(0, InfoModeCurID, 0) != 7) {
            Pad_Setup_80012CA0(0);
        }
        break;
    }

    if (D_800A8B38_demoPlaying != 0) {
        r = Demo_NextInput_80013120();
        if (r != 0) {
            Game_Transition_8005D130(r, D_800EC410_game.room, D_800EC410_game.entrance);
        }
    }

    pb = &D_800E53B2_padBufPort2;
    D_800E53E0_pad.id2 = (pb->status << 8) | pb->id;
    Pad_FixRecv_800130D8((u8 *)pb);
    a = ~((pb->btn[0] << 8) | pb->btn[1]);
    D_800E53E0_pad.changed2 = D_800E53E0_pad.held2 ^ a;
    D_800E53E0_pad.held2 = a;

    if (D_800A8B38_demoPlaying == 0) {
        pb--;
        D_800E53E0_pad.id = (pb->status << 8) | pb->id;
        Pad_FixRecv_800130D8((u8 *)pb);
        a2v = ~((pb->btn[0] << 8) | pb->btn[1]);

        if (mode & 2) {
            a2v = Pad_StickToDpad_800140D8(a2v);
        }

        D_800E53E0_pad.changed = D_800E53E0_pad.held ^ a2v;
        D_800E53E0_pad.held = a2v;
    }

    if ((t = D_800E53E0_pad.held & D_800E53E0_pad.changed) == 0) {
        if (D_800E53E0_pad.repeatTimer > 16) {
            D_800E53E0_pad.repeat = D_800E53E0_pad.held & PAD_DPAD;
            D_800E53E0_pad.repeatTimer -= 4;
        } else {
            D_800E53E0_pad.repeatTimer++;
            D_800E53E0_pad.repeat = 0;
        }
    } else {
        D_800E53E0_pad.repeatTimer = 0;
        D_800E53E0_pad.repeat = t;
    }

    if ((pressed2 = D_800E53E0_pad.held2 & D_800E53E0_pad.changed2) == 0) {
        if (D_800E53E0_pad.repeatTimer2 > 16) {
            D_800E53E0_pad.repeat2 = D_800E53E0_pad.held2 & PAD_DPAD;
            D_800E53E0_pad.repeatTimer2 -= 4;
        } else {
            D_800E53E0_pad.repeatTimer2++;
            D_800E53E0_pad.repeat2 = 0;
        }
    } else {
        D_800E53E0_pad.repeatTimer2 = 0;
        D_800E53E0_pad.repeat2 = pressed2;
    }

    j = D_800E53E0_pad.head;

    for (i = 40; i > 0; i--) {
        if (D_800E53E0_pad.rightGesture[(j + i) % 40] != 0) {
            break;
        }
    }

    i++;
    D_800E53E0_pad.rightFlick = 0;

    for (; i < 41; i++) {
        cur = (D_800E53E0_pad.head + i) % 40;
        if (D_800E53E0_pad.rightGesture[cur] != 0) {
            break;
        }

        sv.vx = (s8)D_800E53E0_pad.samples[cur].ub[0];
        sv.vz = (s8)D_800E53E0_pad.samples[cur].ub[1];
        sv.vy = 0;
        r2 = VectorNormalSS(&sv, &D_800E53E0_pad.rightDir) / 128;
        D_800E53E0_pad.rightMag = r2;
        if (D_800E53E0_pad.rightMag < 21) {
            D_800E53E0_pad.rightMag = 0;
        } else {
            D_800E53E0_pad.rightMag = r2 - 21;
        }

        D_800E53E0_pad.rightMag = D_800E53E0_pad.rightMag * 127 / 106;
        if (D_800E53E0_pad.rightMag >= 128) {
            D_800E53E0_pad.rightMag = 127;
        }

        D_800E53E0_pad.rightMagHist[cur] = D_800E53E0_pad.rightMag;
        sv.vx = (s8)D_800E53E0_pad.samples[cur].ub[2];
        sv.vz = (s8)D_800E53E0_pad.samples[cur].ub[3];
        sv.vy = 0;
        r2 = VectorNormalSS(&sv, &D_800E53E0_pad.leftDir) / 128;
        D_800E53E0_pad.leftMag = r2;
        if (D_800E53E0_pad.leftMag < 21) {
            D_800E53E0_pad.leftMag = 0;
        } else {
            D_800E53E0_pad.leftMag = r2 - 21;
        }

        D_800E53E0_pad.leftMag = D_800E53E0_pad.leftMag * 127 / 106;
        if (D_800E53E0_pad.leftMag >= 128) {
            D_800E53E0_pad.leftMag = 127;
        }

        D_800E53E0_pad.rightGesture[cur] = 1;
        e1 = D_800E53E0_pad.samples[cur].b;
        e1[0] = D_800E53E0_pad.rightDir.vx * D_800E53E0_pad.rightMag / 4096;
        e1[1] = D_800E53E0_pad.rightDir.vz * D_800E53E0_pad.rightMag / 4096;
        e1[2] = D_800E53E0_pad.leftDir.vx * D_800E53E0_pad.leftMag / 4096;
        e1[3] = D_800E53E0_pad.leftDir.vz * D_800E53E0_pad.leftMag / 4096;
        p1 = D_800E53E0_pad.samples[(cur + 39) % 40].b;
        m = e1[2] * p1[3] - e1[3] * p1[2];
        D_800E53E0_pad.leftTurn = m;

        switch (D_800E53E0_pad.state.s.left) {
        case PAD_LEFT_IDLE:
        case 2:
        case 4:
        case 8:
            if (D_800E53E0_pad.leftMag == 0) {
                D_800E53E0_pad.state.s.left = PAD_LEFT_IDLE;
            } else if (D_800E53E0_pad.leftMag >= 125) {
                D_800E53E0_pad.state.s.left = 8;
            } else if (D_800E53E0_pad.leftMag >= 71) {
                D_800E53E0_pad.state.s.left = 4;
            } else {
                D_800E53E0_pad.state.s.left = 2;
            }
            break;
        default:
            D_800E53E0_pad.state.s.left = PAD_LEFT_IDLE;
            break;
        }

        e = D_800E53E0_pad.samples[cur].b;
        p = D_800E53E0_pad.samples[(cur + 39) % 40].b;
        m = e[0] * p[1] - e[1] * p[0];
        D_800E53E0_pad.rightTurn = m;

        switch (D_800E53E0_pad.state.s.right) {
        case PAD_RIGHT_IDLE:
            if (D_800E53E0_pad.rightMag >= 125) {
                nv = (cur + 38) % 40;
                o = D_800E53E0_pad.samples[nv].b;
                j = e[0] - p[0];
                db = e[1] - p[1];
                d1 = j * j + db * db;
                j = o[0] - p[0];
                db = o[1] - p[1];
                j = j * j + db * db;
                if (j < d1) {
                    j = d1;
                }

                if (j >= 901) {
                    D_800E53E0_pad.state.s.right = 8;
                    D_800E53E0_pad.rightFlick |= 8;
                } else {
                    D_800E53E0_pad.state.s.right = 4;
                    D_800E53E0_pad.rightFlick |= 4;
                }
            }

            D_800E53E0_pad.rightSpin = 0;
            break;
        case 4:
        case 8:
            D_800E53E0_pad.state.s.right = 0x80;
            D_800E53E0_pad.rightSpin = 0;
            break;
        case 0x10:
        case 0x20:
            sum = 0;
            prev = Math_Quadrant_80014160(D_800E53E0_pad.samples[cur].b[0], D_800E53E0_pad.samples[cur].b[1]);

            for (k = 1; k < 30; k++) {
                q = (cur - k + 40) % 40;
                o8 = D_800E53E0_pad.samples[q].b;
                n = Math_Quadrant_80014160(o8[0], o8[1]);
                if (n - prev == 1 || n - prev == -3) {
                    sum += (30 - k) / 4;
                }

                if (n - prev == -1 || n - prev == 3) {
                    sum -= (30 - k) / 4;
                }

                prev = n;
            }

            if (sum > 7) {
                v = 0x10;
            } else if (sum < -7) {
                D_800E53E0_pad.state.s.right = 0x20;
                D_800E53E0_pad.rightSpin = sum;
                break;
            } else {
                v = 0x80;
            }

            D_800E53E0_pad.state.s.right = v;
            D_800E53E0_pad.rightSpin = sum;
            break;
        case 0x80:
            x = e[0];
            z = e[1];
            if (abs(x) + abs(z) < 70) {
                D_800E53E0_pad.state.s.right = PAD_RIGHT_IDLE;
                break;
            }

            sum = 0;
            prev8 = Math_Quadrant_80014160(x, z);

            for (k8 = 1; k8 < 30; k8++) {
                q = (cur - k8 + 40) % 40;
                o8 = D_800E53E0_pad.samples[q].b;
                n8 = Math_Quadrant_80014160(o8[0], o8[1]);
                if (n8 - prev8 == 1 || n8 - prev8 == -3) {
                    sum += (30 - k8) / 4;
                }

                if (n8 - prev8 == -1 || n8 - prev8 == 3) {
                    sum -= (30 - k8) / 4;
                }

                prev8 = n8;
            }

            if (abs(sum) >= 15) {
                if (sum <= 0) {
                    D_800E53E0_pad.state.s.right = 0x20;
                    D_800E53E0_pad.rightSpin = sum;
                    break;
                }

                v = 0x10;
            } else {
                v = 0x80;
            }

            D_800E53E0_pad.state.s.right = v;
            D_800E53E0_pad.rightSpin = sum;
            break;
        default:
            D_800E53E0_pad.state.s.right = PAD_RIGHT_IDLE;
            break;
        }

        if (mode & 1) {
            ApplyMatrixSV(&D_800EC3F0_cameraRot, &D_800E53E0_pad.leftDir, &D_800E53E0_pad.leftWorld);
            ApplyMatrixSV(&D_800EC3F0_cameraRot, &D_800E53E0_pad.rightDir, &D_800E53E0_pad.rightWorld);
            sv.vx = D_800EC2A0_player.dir.vx;
            sv.vy = 0;
            sv.vz = D_800EC2A0_player.dir.vz;
            VectorNormalSS(&sv, &sv);
            D_800E53E0_pad.leftSide = (sv.vx * D_800E53E0_pad.leftWorld.vz - sv.vz * D_800E53E0_pad.leftWorld.vx) / 4096;
            D_800E53E0_pad.leftFwd = (sv.vx * D_800E53E0_pad.leftWorld.vx + sv.vz * D_800E53E0_pad.leftWorld.vz) / 4096;
            // gotos: the dirN stores sit between the two rightSide/rightFwd branches and the test chain
            // jumps back to them; a structured if/else chain lays the blocks out differently. Needed for the byte match
            if (D_800E53E0_pad.actionStickMode != PAD_ACTION_STICK_OBJECTIVE) {
                goto other;
            }

            D_800E53E0_pad.rightSide = (sv.vx * D_800E53E0_pad.rightWorld.vz - sv.vz * D_800E53E0_pad.rightWorld.vx) / 4096;
            D_800E53E0_pad.rightFwd = (sv.vx * D_800E53E0_pad.rightWorld.vx + sv.vz * D_800E53E0_pad.rightWorld.vz) / 4096;
            goto chain;
        dir2:
            D_800E53E0_pad.rightGesture[cur] = 2;
            goto next;
        dir4:
            D_800E53E0_pad.rightGesture[cur] = 4;
            goto next;
        dir8:
            D_800E53E0_pad.rightGesture[cur] = 8;
            goto next;
        dir40:
            D_800E53E0_pad.rightGesture[cur] = 0x40;
            goto next;
        dir10:
            D_800E53E0_pad.rightGesture[cur] = 0x10;
            goto next;
        dir20:
            D_800E53E0_pad.rightGesture[cur] = 0x20;
            goto next;
        other:
            D_800E53E0_pad.rightSide = -D_800E53E0_pad.rightDir.vx;
            D_800E53E0_pad.rightFwd = D_800E53E0_pad.rightDir.vz;
        chain:
            // do/while(0): keeps each dirN store computing its own cur * 2 (no shared CSE); needed for the byte match
            do {
            if (D_800E53E0_pad.rightFwd > 2896 && (D_800E53E0_pad.state.s.right & 0xC)) goto dir2;

            if (D_800E53E0_pad.rightSide < -2896 && (D_800E53E0_pad.state.s.right & 0xC)) goto dir4;

            if (D_800E53E0_pad.rightSide > 2896 && (D_800E53E0_pad.state.s.right & 0xC)) goto dir8;

            if (D_800E53E0_pad.rightFwd < -2896 && (D_800E53E0_pad.state.s.right & 0xC)) goto dir40;

            if (D_800E53E0_pad.rightTurn > 2845) goto dir10;

            if (D_800E53E0_pad.rightTurn < -2845) goto dir20;
            D_800E53E0_pad.rightGesture[cur] = 1;
            } while (0);
        }

    next:
        D_800E53E0_pad.rightStateHist[cur] = D_800E53E0_pad.state.s.right;
    }

    fb = fa = 0;

    for (i = 0; i < 39; i++) {
        s8 *e2, *p2;
        u32 w;
        s32 nw, nw2;
        w = D_800E53E0_pad.head + i;
        nw = w % 40;
        e2 = D_800E53E0_pad.samples[nw].b;
        nw2 = (D_800E53E0_pad.head + i + 1) % 40;
        p2 = D_800E53E0_pad.samples[nw2].b;
        fa += abs(e2[0] - p2[0]);
        fa += abs(e2[1] - p2[1]);
        fb += abs(e2[2] - p2[2]);
        fb += abs(e2[3] - p2[3]);
    }

    D_800E53E0_pad.rightTravel = fa;
    D_800E53E0_pad.leftTravel = fb;

    if (D_800E53E0_pad.motorTime[0] == 0 || --D_800E53E0_pad.motorTime[0] == 0) {
        Pad_StopVibrate_8001422C(PAD_MOTOR_ON_OFF);
    }

    if (D_800E53E0_pad.motorTime[1] == 0 || --D_800E53E0_pad.motorTime[1] == 0) {
        Pad_StopVibrate_8001422C(PAD_MOTOR_LEVEL);
    }

    qw = &D_800E53E0_pad.stick.w;
    *qw = D_800E53E0_pad.samples[D_800E53E0_pad.head].w;
}

s32 Pad_StickToDpad_800140D8(s32 buttons) {
    s8 *p;
    s8 stickX;
    s8 stickY;

    p = (s8 *) &D_800E53E0_pad + (D_800E53E0_pad.head * 4);
    stickX = p[2];
    if (stickX >= 0x61) {
        buttons |= PAD_RIGHT;
    }

    if (stickX < -0x60) {
        buttons |= PAD_LEFT;
    }

    stickY = p[3];
    if (stickY >= 0x61) {
        buttons |= PAD_UP;
    }

    if (stickY < -0x60) {
        buttons |= PAD_DOWN;
    }

    return buttons;
}

// Returns (value < -limit) + 2 * (value < limit); no callers.
int Unused_CompareToPlusMinus_80014140(int limit, int value) {
    int result = (value < -limit);
    if (value < limit) result += 2;
    return result;
}

int Math_Quadrant_80014160(int x, int y)
{
    int result;

    if (x <= 0) {
        result = 1;

        if (y <= 0) {
            result = 2;
        }
    } else {
        result = 0;

        if (y < 0) {
            result = 3;
        }
    }

    return result;
}

// Controller vibration: (motor, power, frames). The title's debug OPTION MENU
// "Vibration TEST" calls it with motor 1 and the power it prints as "VibPow";
// every caller gives motor 0 power 1 (on/off), motor 1 a variable power.
void Pad_Vibrate_8001418C(s32 motor, s32 power, s32 frames) {
    if (D_800EC410_game.vibration != 0) {
        if (PadGetState(0) == PadStateStable) {
            switch (motor) {
            case PAD_MOTOR_ON_OFF:
                D_800E53E0_pad.motor[0] = power;
                D_800E53E0_pad.motorTime[0] = frames;
                break;
            case PAD_MOTOR_LEVEL:
                D_800E53E0_pad.motor[1] = power;
                D_800E53E0_pad.motorTime[1] = frames;
                break;
            }
        }
    }
}

void Pad_StopVibrate_8001422C(s32 motor) {
    switch (motor) {
    case PAD_MOTOR_ON_OFF:
        D_800E5528_padMotor0 = 0;
        break;
    case PAD_MOTOR_LEVEL:
        D_800E5529_padMotor1 = 0;
        break;
    }
}
