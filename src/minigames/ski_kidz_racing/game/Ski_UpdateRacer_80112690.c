// Notes: several D_8014xxxx symbols are declared as small objects with section(".data") because
// the target uses non-split la / lui-load macros for them (D_8014034C_speedKmh and D_801404E8_record2Holders now too);
// abs() is the builtin (abssi2 pattern); empty do/while(0) blocks are scheduler barriers.
// Non-empty do { } while (0) blocks raise reference counts: flow counts every ref inside a loop
// at loop depth 2, which reorders local/global register allocation priorities.
// Every do/while(0) below is needed for the byte match; unwrapping any one changes the output.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Ski_CollideObstacles_80116070
#define DECLARES_D_801403B6_sameCharMode
#define DECLARES_D_80140408_rightStickY
#define DECLARES_D_8014034C_speedKmh
#define DECLARES_D_80140384_lastLapTime
#define DECLARES_D_80140470_gateCount
#define DECLARES_D_80140474_gates
#define DECLARES_D_80140478_startLineX
#define DECLARES_D_8014047A_startLineZ
#define DECLARES_D_80140484_startLineDX
#define DECLARES_D_80140486_startLineDZ
#define DECLARES_D_801404D8_fastestLapHolders
#define DECLARES_D_801404E8_record2Holders
#define DECLARES_D_801404FC_recordTimeHolders
#define DECLARES_D_8014050A_countdown
#define DECLARES_D_8015F240_heightMap
#include "ctx.h"
#include "skiracer.h"
#include "ski.h"
#include "libc.h"

// Declared as returning s32 and taking 7 arguments (the definition returns s16 and takes 6): the shipped code in this
// file needs it.
s32 Ski_CollideObstacles_80116070(s32, s32, s32, s32, s32, s16 *, SkiRacer *);

// Declared as `u16 D_801403B6_sameCharMode` (ski.h declares `s16 D_801403B6_sameCharMode`): the shipped code in this
// file needs it.
u16 D_801403B6_sameCharMode = 0;

// Declared as `u16 D_80140408_rightStickY[2]` (ski.h declares `s16 D_80140408_rightStickY`): the shipped code in this
// file needs it.
extern u16 D_80140408_rightStickY[2];

// Declared as `s16 D_8014034C_speedKmh[4] __attribute__((section(".data")))` (ski.h declares `s16
// D_8014034C_speedKmh`): the shipped code in this file needs it.
extern s16 D_8014034C_speedKmh[4] __attribute__((section(".data"))); // small .data object: la, not hi/lo split

// Declared as `SkiTime D_80140384_lastLapTime __attribute__((section(".data")))` (ski.h declares `SkiTime
// D_80140384_lastLapTime`): the shipped code in this file needs it.
extern SkiTime D_80140384_lastLapTime __attribute__((section(".data")));

// Declared as `s16 D_80140470_gateCount __attribute__((section(".data")))` (ski.h declares `u16 D_80140470_gateCount`):
// the shipped code in this file needs it.
extern s16 D_80140470_gateCount __attribute__((section(".data")));

// Declared as `SkiGate *D_80140474_gates __attribute__((section(".data")))` (ski.h declares `SkiGate
// *D_80140474_gates`): the shipped code in this file needs it.
extern SkiGate *D_80140474_gates __attribute__((section(".data")));

// Declared as `s16 D_80140478_startLineX __attribute__((section(".data")))` (ski.h declares `s16
// D_80140478_startLineX`): the shipped code in this file needs it.
extern s16 D_80140478_startLineX __attribute__((section(".data")));

// Declared as `s16 D_8014047A_startLineZ __attribute__((section(".data")))` (ski.h declares `s16
// D_8014047A_startLineZ`): the shipped code in this file needs it.
extern s16 D_8014047A_startLineZ __attribute__((section(".data")));

// Declared as `s16 D_80140484_startLineDX __attribute__((section(".data")))` (ski.h declares `s16
// D_80140484_startLineDX`): the shipped code in this file needs it.
extern s16 D_80140484_startLineDX __attribute__((section(".data")));

// Declared as `s16 D_80140486_startLineDZ __attribute__((section(".data")))` (ski.h declares `s16
// D_80140486_startLineDZ`): the shipped code in this file needs it.
extern s16 D_80140486_startLineDZ __attribute__((section(".data")));

// Declared as `u16 D_801404D8_fastestLapHolders[]` (ski.h declares `s16 D_801404D8_fastestLapHolders[3]`): the shipped
// code in this file needs it.
extern u16 D_801404D8_fastestLapHolders[];

// Declared as `u16 D_801404E8_record2Holders[1] __attribute__((section(".data")))` (ski.h declares `s16
// D_801404E8_record2Holders[3]`): the shipped code in this file needs it.
// declared size must stay <= 8 bytes (D_801404FC_recordTimeHolders is 20 bytes on): a larger one changes the
// addressing and scheduling at the store below; needed for the byte match
extern u16 D_801404E8_record2Holders[1] __attribute__((section(".data"))); // small .data object: la, not hi/lo split

// Declared as `u16 D_801404FC_recordTimeHolders[]` (ski.h declares `s16 D_801404FC_recordTimeHolders[3]`): the shipped
// code in this file needs it.
extern u16 D_801404FC_recordTimeHolders[];

// Declared as `s16 D_8014050A_countdown __attribute__((section(".data")))` (ski.h declares `s16 D_8014050A_countdown`):
// the shipped code in this file needs it.
extern s16 D_8014050A_countdown __attribute__((section(".data")));

// Declared as `s8 D_8015F240_heightMap[]` (ski.h declares `s8 D_8015F240_heightMap[256][256]`): the shipped code in
// this file needs it.
extern s8 D_8015F240_heightMap[0x100];

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s16 D_80140374_leadLap = 0;
u8 D_801398C8_strWrongWay[] = "\030WRONG WAY";
u8 D_801398D4_strFinalLap[] = "\030\022FINAL LAP";
u8 D_801398E0_strNewRecord[] = "\030\021NEW RECORD";
u8 D_801398F0_strReferenceRecord[] = "\030\021REFERENCE RECORD";

// Data other files use too (declared in their headers), defined in the file that owns it.
u8 *D_80140348_replayOt2Buf = 0;

#define SIN(a) D_8013906C_sinTable[(a) & 0x3FF]
#define COS(a) D_8013906C_sinTable[((a) + 0x100) & 0x3FF]

static inline void rumble_large(SkiRacer *o, s16 pad, s16 v) {
    if (!(o->flags & SKI_RACER_PUSH_IDLE)) {
        Ski_AddRumbleLarge_80123688(pad, v);
    }
}

static inline void rumble_small(SkiRacer *o, s16 pad, s16 v) {
    if (!(o->flags & SKI_RACER_PUSH_IDLE)) {
        Ski_AddRumbleSmall_801236C8(pad, v);
    }
}

// One racer's update (physics, walls, gates and laps, sounds), run by Ski_UpdateRacers_80115C48 for
// all five racers, or for racerCount racers in grid order in split screen (raceFlags 0x400).
void Ski_UpdateRacer_80112690(SkiRacer *o, s16 id) {
    s16 out[4];
    s16 two;
    s16 sx;
    s16 sy;
    s16 rx;
    s16 ry;
    s16 m;
    s16 ang0;
    s16 ang1;
    s16 d;
    s32 fz;
    s32 gx;
    s32 gz;
    s32 fwd;
    s32 acc;
    s32 q_1;
    s32 r1;
    s32 k;
    s32 k1;
    s32 sn;
    s32 cs;
    s32 h00;
    s32 h01;
    s32 h10;
    s32 h11;
    s32 oldv;
    s16 seg;
    s16 cnt;
    s16 hit;
    SkiRacerRender *r;
    SkiGate *sg;
    s16 px;
    s16 pz;
    s32 cr;
    s16 lap;
    s16 mid;
    s16 th;
    s16 push0;
    s16 push1;
    s32 lat0;
    s32 lat1;
    s32 half;
    s32 ground;
    s32 fx;
    s32 ox;
    s32 oz;
    s16 pl;
    s16 pad;
    s16 a;

    if (!(D_801403F8_raceFlags & SKI_RACE_MATCH_RACE)) {
        pl = 0;

        if (id != D_80140380_player1Char) {
            pl = -1;
        }

        pad = pl;

        if (pl == 0) {
            pad = D_80140364_activePad;
        }

        two = 0;
    } else {
        pl = -1;

        if (id == D_80179D58_gridOrder[0]) {
            pl = 0;
        }

        if (id == D_80179D58_gridOrder[1]) {
            pl = 1;
        }

        two = D_80179D38_rankOrder[0] != id;
        pad = pl;
    }

    half = (o->angle0 + o->angle1) / 2;
    ox = o->x;
    oz = o->z;

    if ((D_801403F8_raceFlags & (SKI_RACE_REPLAY | SKI_RACE_RACING)) && pl >= 0) {
        if (D_801403F8_raceFlags & SKI_RACE_RACING) {
            s16 p;

            if (!(D_801403F8_raceFlags & SKI_RACE_MATCH_RACE)) {
                p = D_80140364_activePad;
            } else {
                p = pl;
            }

            sx = -D_801403F0_leftStickX[p];
            sy = -D_801403F4_leftStickY[p];
            rx = -D_80140404_rightStickX[p];
            ry = -D_80140408_rightStickY[p];

            if (!(D_801403F8_raceFlags & (SKI_RACE_TIME_TRIAL | SKI_RACE_MATCH_RACE)) && D_801403E4_replayFrame < 0x2C00) {
                { s32 i = D_801403E4_replayFrame * 4; D_80140348_replayOt2Buf[i] = sx; }
                D_80140348_replayOt2Buf[D_801403E4_replayFrame * 4 + 1] = sy;
                D_80140348_replayOt2Buf[D_801403E4_replayFrame * 4 + 2] = rx;
                D_80140348_replayOt2Buf[D_801403E4_replayFrame * 4 + 3] = ry;
                D_801403D6_replayLength = ++D_801403E4_replayFrame;
            }
        } else if (D_801403E4_replayFrame < D_801403D6_replayLength) {
            { s32 i = D_801403E4_replayFrame * 4; sx = (s8)D_80140348_replayOt2Buf[i]; }
            sy = (s8)D_80140348_replayOt2Buf[D_801403E4_replayFrame * 4 + 1];
            rx = (s8)D_80140348_replayOt2Buf[D_801403E4_replayFrame * 4 + 2];
            ry = (s8)D_80140348_replayOt2Buf[D_801403E4_replayFrame * 4 + 3];
            D_801403E4_replayFrame++;
        } else {
            sx = sy = rx = ry = 0;
        }

        m = Ski_Dist2D_8011EDE0(sx, sy) - 0x20;
        if (m < 0) {
            m = 0;
        }

        if (m >= 0x40) {
            m = 0x40;
        }

        if (sy < 0) {
            o->push0 = 0;
        } else if (sy < 0x10) {
            o->push0 = (m * sy) >> 4;
        } else {
            o->push0 = m;
        }

        m = Ski_Dist2D_8011EDE0(rx, ry) - 0x20;
        if (m < 0) {
            m = 0;
        }

        if (m >= 0x40) {
            m = 0x40;
        }

        if (ry < 0) {
            o->push1 = 0;
        } else if (ry < 0x10) {
            o->push1 = (m * ry) >> 4;
        } else {
            o->push1 = m;
        }

        m = Ski_Dist2D_8011EDE0(sx, sy);

        if (sy < 0) {
            a = Ski_Atan2_8011DD7C(sx, sy) >> 2;
        } else {
            a = Ski_Atan2_8011DD7C(sx, -sy) >> 2;
        }

        if (a & 0x200) {
            a |= 0xFE00;
        } else {
            a &= 0x1FF;
        }

        if (m < 0x20) {
            m -= 0x10;
            if (m < 0) {
                m = 0;
            }

            a = a * m / 16;
        }

        ang0 = a;
        m = Ski_Dist2D_8011EDE0(rx, ry);

        if (ry < 0) {
            a = Ski_Atan2_8011DD7C(rx, ry) >> 2;
        } else {
            a = Ski_Atan2_8011DD7C(rx, -ry) >> 2;
        }

        if (a & 0x200) {
            a |= 0xFE00;
        } else {
            a &= 0x1FF;
        }

        if (m < 0x20) {
            m -= 0x10;
            if (m < 0) {
                m = 0;
            }

            a = a * m / 16;
        }

        ang1 = a;

        if (ang0 & 0x200) {
            ang0 |= 0xFE00;
        } else {
            ang0 &= 0x1FF;
        }

        if (ang1 & 0x200) {
            ang1 |= 0xFE00;
        } else {
            ang1 &= 0x1FF;
        }

        d = ang1 - ang0;
        if (d >= 0) {
            if (d < 0x41) {
                m = 0x80 - d * 2;
                ang0 = o->angle1 = (ang0 + ang1) / 2;
            } else {
                ang0 += 0x20;
                ang1 -= 0x20;
                m = ang1 - ang0;
                if (m >= 0x180) {
                    m = 0x180;
                }
            }
        } else {
            if (d >= -0x40) {
                s32 negD;

                m = 0x80 - d * 2;
                negD = -d;
                ang0 -= negD / 4;
                ang1 += negD / 4;
            } else {
                ang0 -= 0x10;
                ang1 += 0x10;
                m = (ang0 - ang1 - 0x20) / 2 + 0x100;
                if (m >= 0x180) {
                    m = 0x180;
                }
            }
        }

        if (m < o->skiSpread) {
            { s16 t = o->skiSpread - 8; o->skiSpread = t + (m - o->skiSpread) / 8; }
            if (o->skiSpread < m) {
                o->skiSpread = m;
            }
        } else {
            { s16 t = o->skiSpread + 8; o->skiSpread = t + (m - o->skiSpread) / 8; }
            if (m < o->skiSpread) {
                o->skiSpread = m;
            }
        }

        {
            s32 step0 = (ang0 - o->angle0) / 4;

            if (step0 != 0) {
                o->angle0 += step0;
            } else {
                o->angle0 = ang0;
            }
        }

        {
            s32 step1 = (ang1 - o->angle1) / 4;

            if (step1 != 0) {
                o->angle1 += step1;
            } else {
                o->angle1 = ang1;
            }
        }
    } else {
        Ski_CpuSteer_8010EA44(o, id);
    }

    if (D_8014050A_countdown != 0) {
        o->push1 = 0;
        o->push0 = 0;
    }

    if (o->wallHitTimer >= 0x1F) {
        s16 f_3 = 0x48 - o->wallHitTimer;

        if (f_3 < 0) {
            f_3 = 0;
        }

        if (f_3 >= 0x21) {
            f_3 = 0x20;
        }

        o->push0 = (o->push0 * f_3) >> 5;
        o->push1 = (o->push1 * f_3) >> 5;
    }

    push0 = o->push0;
    push1 = o->push1;

    if (o->pushBoost & 0x8000) {
        push0 += push0 * (o->pushBoost & 0x7FFF) / 512;
        push1 += push1 * (o->pushBoost & 0x7FFF) / 512;

        if (two) {
            push0 += push0 >> 4;
            push1 += push1 >> 4;
        }
    } else if (two) {
        push0 += push0 >> 2;
        push1 += push1 >> 2;
    }

    o->angleSmooth0 += (o->angle0 - o->angleSmooth0) >> 2;
    o->angleSmooth1 += (o->angle1 - o->angleSmooth1) >> 2;
    ang0 = o->angleSmooth0;
    ang1 = o->angleSmooth1;

    if (ang0 & 0x200) {
        ang0 |= 0xFE00;
    } else {
        ang0 &= 0x1FF;
    }

    if (ang1 & 0x200) {
        ang1 |= 0xFE00;
    } else {
        ang1 &= 0x1FF;
    }

    mid = (ang0 + ang1) / 2;

    if (o->push0 + o->push1 >= 0x20 && o->skiSpread < 0x90) {
        o->pushBoostCharge += (0x90 - o->skiSpread) >> 1;
    }

    o->pushBoostCharge -= o->pushBoostCharge >> 6;
    if (o->pushBoostCharge >= 0xC80 && o->push0 >= 0x31 && o->push1 >= 0x31 && o->wallHitTimer == 0) {
        o->pushBoost += 3;
        if ((o->pushBoost & 0x7FFF) >= 0x100) {
            if (!(o->pushBoost & 0x8000)) {
                o->pushBoostPulse = 0x200;

                if ((D_801403F8_raceFlags & SKI_RACE_RACING) && pad >= 0) {
                    rumble_large(o, pad, 0x400);
                    rumble_small(o, pad, 0x200);
                }

                Ski_PlayRacerSE_8010EE00(o, 0x13);
            }

            o->pushBoost = 0x8100;

            if (o->pushBoostPulse < 0x100 && (Ski_Rand_8011EF80() & 0xFF) < 0x40) {
                o->pushBoostPulse = 0x100;
            }
        }
    } else {
        if (o->wallHitTimer != 0) {
            o->pushBoost -= 0xE;
        }

        o->pushBoost -= 2;
        if ((o->pushBoost & 0x7FFF) >= 0x7001) {
            o->pushBoost = 0;
        }
    }

    if (o->pushBoostPulse != 0) {
        o->pushBoostPulse -= 0x10;
        if (o->pushBoostPulse < 0) {
            o->pushBoostPulse = 0;
        }
    }

    if ((D_801403F8_raceFlags & SKI_RACE_RACING) && pad >= 0 && o->pushBoostPulse != 0) {
        rumble_large(o, pad, (o->pushBoostPulse >> 5) + 0x10);
        rumble_small(o, pad, (o->pushBoostPulse >> 3) + 0x30);
    }

    th = o->heading >> 8;
    sn = SIN(th - ang0);
    cs = COS(th - ang0);
    acc = 0;
    fwd = (sn * o->velX + cs * o->velZ) / 0x40000;
    m = (o->skiSpread >> 2) + 0x18;
    if (m < 0x28) {
        m = 0x28;
    }

    if (m >= 0x38) {
        m = 0x38;
    }

    if (push0 != 0) {
        if (fwd >= 0x100) {
            s32 scaled0 = push0 * 0x1C;

            a = scaled0 * m / 512;
        } else {
            a = push0 * ((0x5C - fwd / 4) * m) / 512;
        }

        if (fwd < a) {
            acc += a - fwd;
            fx = sn * (a - fwd) / 2048;
            o->velX += fx;
            fz = cs * (a - fwd) / 2048;
            o->velZ += fz;
        } else {
            fz = 0;
            fx = 0;
        }
    } else {
        fz = 0;
        fx = 0;
    }

    {
        sn = SIN(th - ang1);
        cs = COS(th - ang1);

        if (push1 != 0) {
            if (fwd >= 0x100) {
                s32 scaled1 = push1 * 0x1C;

            a = scaled1 * m / 512;
            } else {
                a = push1 * ((0x5C - fwd / 4) * m) / 512;
            }

            if (fwd < a) {
                acc += a - fwd;
                gx = sn * (a - fwd) / 2048;
                o->velX += gx;
                gz = cs * (a - fwd) / 2048;
                o->velZ += gz;
            } else {
                gz = 0;
                gx = 0;
            }
        } else {
            gz = 0;
            gx = 0;
        }
    }

    if ((D_801403F8_raceFlags & SKI_RACE_RACING) && pad >= 0) {
        if (acc >= 0x1F5 && !(o->pushBoost & 0x8000)) {
            if (!(o->rumbleCounter & 0x8000)) {
                o->rumbleCounter = 0x8000;
            }

            if (o->rumbleCounter < -0x7FA6) {

                o->rumbleCounter++;

                if (acc >= 0x2BD) {
                    acc = 0x2BC;
                }

                rumble_large(o, pad, ((acc - 0x1F4) >> 6) + 8);
                rumble_small(o, pad, ((acc - 0x1F4) >> 5) + 0x20);
            }
        } else if (o->rumbleCounter & 0x8000) {
            o->rumbleCounter = 0;
        }

        o->flags &= ~SKI_RACER_PUSH_IDLE;

        if (push0 + push1 < 0x10) {
            if (o->rumbleCounter & 0x8000) {
                o->rumbleCounter = 0;
            }

            if (o->rumbleCounter < 0xFA) {
                o->rumbleCounter++;
            } else {
                o->flags |= SKI_RACER_PUSH_IDLE;
            }
        } else if (!(o->rumbleCounter & 0x8000)) {
            o->rumbleCounter = 0;
        }
    }

    {
        s32 vx_2 = o->velX;
        s32 vz = o->velZ;
        s32 q0z;
        s32 q0x;
        s32 e0;
        s32 e1;

        // fwd is reused for the projected speed: its long-lived pseudo keeps p0 out of a0
        sn = SIN(th - ang0);
        cs = COS(th - ang0);
        fwd = (sn * vx_2 + cs * vz) / 1024;
        lat0 = (cs * vx_2 - sn * vz) / 1024;
        q0x = sn * fwd / 1024;
        q0z = cs * fwd / 1024;
        sn = SIN(th - ang1);
        cs = COS(th - ang1);
        fwd = (sn * vx_2 + cs * vz) / 1024;
        lat1 = (cs * vx_2 - sn * vz) / 1024;
        e1 = sn * fwd / 1024;
        e0 = cs * fwd / 1024;
        sn = q0x + e1;
        cs = q0z + e0;

        if (o->flags & SKI_RACER_ON_GROUND) {
            s16 lv;

            m = ang0;

            if (ang0 < 0) {
                m = -m;
            }

            m -= 0x40;
            if (m < 0) {
                m = 0;
            }

            a = ang1;

            if (ang1 < 0) {
                a = -ang1;
            }

            a -= 0x40;
            if (a < 0) {
                a = 0;
            }

            m = (m + a) / 18 + 0x48;
            if (m <= 0) {
                m = 1;
            }

            lv = 0x140 - ((o->ySpring - o->y) >> 7);
            o->velX -= sn / ((o->pushBoostCharge >> 1) + 0x64) + (o->velX * 2 - sn) / m;
            o->velZ -= cs / ((o->pushBoostCharge >> 1) + 0x64) + (o->velZ * 2 - cs) / m;

            if (lv < 0x100) {
                if (lv < 0xE0) {
                    lv = 0xE0;
                }

                o->velX = o->velX * lv / 256;
                o->velZ = o->velZ * lv / 256;
            }
        } else {
            lat1 = 0;
            lat0 = 0;
        }
    }

    sn = SIN(th - mid);
    cs = COS(th - mid);
    cr = (sn * o->velX + cs * o->velZ) / 1024;

    if (o->velX >= 0) {
        if (--o->velX < 0) {
            o->velX = 0;
        }
    } else {
        if (++o->velX >= 0) {
            o->velX = 0;
        }
    }

    if (o->velZ >= 0) {
        if (--o->velZ < 0) {
            o->velZ = 0;
        }
    } else {
        if (++o->velZ >= 0) {
            o->velZ = 0;
        }
    }

    if (lat0 >= 0) {
        lat0 -= 0x1000;
        if (lat0 < 0) {
            lat0 = 0;
        }
    } else {
        lat0 += 0x1000;
        if (lat0 > 0) {
            lat0 = 0;
        }
    }

    if (lat1 >= 0) {
        lat1 -= 0x1000;
        if (lat1 < 0) {
            lat1 = 0;
        }
    } else {
        lat1 += 0x1000;
        if (lat1 > 0) {
            lat1 = 0;
        }
    }

    o->lateralVel += ((lat0 + lat1) >> 4) - (o->lateralVel >> 3);
    if (o->lateralVel < -0x2000) {
        o->lateralVel = -0x2000;
    }

    if (o->lateralVel >= 0x2001) {
        o->lateralVel = 0x2000;
    }

    if (cr < 0) {
        cr = -cr;
    }

    if (pl >= 0) {
        if (D_8014050A_countdown == 0) {
            D_8014034C_speedKmh[pl] = (u32)(cr * 0x1B) >> 13;
        } else {
            D_8014034C_speedKmh[pl] = 0;
        }
    }

    {
        a = (lat0 + lat1) / 32;
        if (a < 0) {
            a = -a;
        }

        a = 0x300 - (a - (a >> 3));
        if (a < 0x10) {
            a = 0x10;
        }

        if (a >= 0x200) {
            a = 0x200;
        }

        cr = cr * a / 256;
    }

    {

        m = -Ski_Atan2_8011DD7C(SIN((o->heading >> 8) - 0x100) + (fx - gx), SIN(o->heading >> 8) + (fz - gz)) - (s16)((o->heading >> 6) + 0x400);
        if (m & 0x800) {
            m |= 0xF000;
        } else {
            m &= 0xFFF;
        }

        m = m * Ski_Dist2D_8011EDE0(gx - fx, gz - fz) * (o->skiSpread + 0x100) / 0x4000;
        if (m >= 0x1001) {
            m = 0x1000;
        }

        if (m < -0x1000) {
            m = -0x1000;
        }

        if (o->flags & SKI_RACER_ON_GROUND) {
            s32 old = o->heading - (half << 5);

            if (D_8014050A_countdown == 0) {
                o->heading += -(mid * cr * 6 / 5) / 4096 + m * 6 / 5;
            }

            o->headingVel = o->heading - (o->angle0 + o->angle1) * 16 - old;
        } else {
            o->headingVel += (m - o->headingVel) / 32;
            if (o->headingVel >= 0) {
                o->headingVel -= 2;
                if (o->headingVel < 0) {
                    o->headingVel = 0;
                }
            } else {
                o->headingVel += 2;
                if (o->headingVel >= 0) {
                    o->headingVel = 0;
                }
            }

            if (D_8014050A_countdown == 0) {
                o->heading += o->headingVel * 6 / 5;
            }
        }
    }

    {
        s32 cx = ((o->x / 1024) >> 7) + 0x80;
        s32 cz = ((o->z / 1024) >> 7) + 0x80;

        h00 = D_8015F240_heightMap[((cx) & 0xFF) + (((cz) & 0xFF) << 8)] * 3;
        h01 = D_8015F240_heightMap[((cx + 1) & 0xFF) + (((cz) & 0xFF) << 8)] * 3;
        h10 = D_8015F240_heightMap[((cx) & 0xFF) + (((cz + 1) & 0xFF) << 8)] * 3;
        h11 = D_8015F240_heightMap[((cx + 1) & 0xFF) + (((cz + 1) & 0xFF) << 8)] * 3;

        if (o->flags & SKI_RACER_ON_GROUND) {
            o->velX += (h01 - h00) + (h11 - h10);
            o->velZ += (h10 - h00) + (h11 - h01);
        }

        k = (o->x / 1024) & 0x7F;
        cz = (o->z / 1024) & 0x7F;
        q_1 = h00 * 0x80 + (h01 - h00) * k;
        r1 = h10 * 0x80 + (h11 - h10) * k;
        ground = ((q_1 << 7) + (r1 - q_1) * cz) >> 6;
        oldv = o->ySpringVel;

        if (o->y + o->velY - ground >= -0xBF) {
            if ((D_801403F8_raceFlags & SKI_RACE_RACING) && pad >= 0 && !(o->flags & SKI_RACER_ON_GROUND) && o->velY >= 0x80) {
                rumble_large(o, pad, (o->velY + 0x400) >> 4);
            }

            o->velY = ground - o->y + 0x100;
            if (o->velY < -0x800) {
                o->velY = -0x800;
            }

            o->y = ground;
            o->flags |= SKI_RACER_ON_GROUND;
            o->ySpringVel += -(o->ySpringVel >> 3) + ((o->y - o->ySpring) >> 4);
        } else {
            o->y += o->velY * 6 / 5;
            o->velY += 0xC0;
            if (o->velY >= 0x1333) {
                o->velY = 0x1333;
            }

            oldv = o->ySpringVel += -(o->ySpringVel >> 2) + ((o->y - o->ySpring) >> 3);
            o->flags &= ~SKI_RACER_ON_GROUND;
        }
    }

    o->ySpring += o->ySpringVel;
    if (o->ySpring < o->y - 0x2000) {
        o->ySpring = o->y - 0x2000;
    }

    if (o->y + 0x2000 < o->ySpring) {
        o->ySpring = o->y + 0x2000;
    }

    if ((D_801403F8_raceFlags & SKI_RACE_RACING) && pad >= 0) {
        s16 jolt;

        k1 = o->ySpringVel - oldv;
        if (k1 < 0) {
            k1 = -k1;
        }

        jolt = k1;
        if (jolt >= 0x20) {
            rumble_large(o, pad, (jolt - 0x10) >> 1);
        }
    }

    {
        s32 dv;

        if (o->flags & SKI_RACER_ON_GROUND) {
            s16 rel;
            s32 v;

            rel = (o->heading >> 8) - ang0;
            k = (SIN(rel) >> 4) + 0x80;
            q_1 = h00 * 0x100 + (h01 - h00) * k;
            v = (COS(rel) >> 4) + 0x80;
            r1 = h10 * 0x100 + (h11 - h10) * k;
            o->groundSlope0 += (s16)((h00 + h01 + h10 + h11) * 4 - (((q_1 << 8) + (r1 - q_1) * v) >> 12)) - o->groundSlope0 >> 3;
            rel = (o->heading >> 8) - ang1;
            k = (SIN(rel) >> 4) + 0x80;
            q_1 = h00 * 0x100 + (h01 - h00) * k;
            v = (COS(rel) >> 4) + 0x80;
            r1 = h10 * 0x100 + (h11 - h10) * k;
            o->groundSlope1 += (s16)((h00 + h01 + h10 + h11) * 4 - (((q_1 << 8) + (r1 - q_1) * v) >> 12)) - o->groundSlope1 >> 3;
            rel = (o->heading >> 8) + 0x100;
            k = (SIN(rel) >> 4) + 0x80;
            q_1 = h00 * 0x100 + (h01 - h00) * k;
            v = (COS(rel) >> 4) + 0x80;
            r1 = h10 * 0x100 + (h11 - h10) * k;
            o->groundSlopeAcross += (s16)((h00 + h01 + h10 + h11) * 4 - (((q_1 << 8) + (r1 - q_1) * v) >> 12)) - o->groundSlopeAcross >> 3;
            rel = o->heading >> 8;
            k = (SIN(rel) >> 4) + 0x80;
            q_1 = h00 * 0x100 + (h01 - h00) * k;
            v = (COS(rel) >> 4) + 0x80;
            r1 = h10 * 0x100 + (h11 - h10) * k;
            dv = Ski_Dist2D_8011EDE0((s16)((h00 + h01 + h10 + h11) * 4 - (((q_1 << 8) + (r1 - q_1) * v) >> 12)) >> 1, 0x100);
        } else {
            s32 t;

            t = 0x100; // set before dv so t (not dv) is the CSE-canonical copy
            o->groundSlope0 += (t - o->groundSlope0) >> 4;
            o->groundSlope1 += (t - o->groundSlope1) >> 4;
            dv = t;
            o->groundSlopeAcross -= o->groundSlopeAcross >> 3;
        }

        if (D_8014050A_countdown == 0) {
            dv *= 5;
            o->x += o->velX * 0x600 / dv;
            o->z += o->velZ * 0x600 / dv;

            if (o->x < -0x1000000) {
                o->x = -0x1000000;
            }

            if (o->x > 0x1000000) {
                o->x = 0x1000000;
            }

            if (o->z < -0x1000000) {
                o->z = -0x1000000;
            }

            if (o->z > 0x1000000) {
                o->z = 0x1000000;
            }
        }
    }

    do {
    } while (0); // scheduler barrier

    if (o->wallHitTimer != 0) {
        o->wallHitTimer--;
    }

    if (o->wallHitTimer < 0x3D) {
        hit = 0;

        if (Ski_Dist2D_8011EDE0(o->velX, o->velZ) > 0x7FFF) {
            hit = Ski_CollideObstacles_80116070((o->x >> 10) - (o->velX >> 11), (o->z >> 10) - (o->velZ >> 11), o->velX, o->velZ, ground - o->y, out, o);
        }

        if (hit != 0 || (s16)Ski_CollideObstacles_80116070(o->x >> 10, o->z >> 10, o->velX, o->velZ, ground - o->y, out, o) != 0) {
            s32 n_1 = (o->velX * out[1] - o->velZ * out[0]) >> 12;
            s32 nx = (out[1] * n_1) >> 12;
            s32 nz = (-out[0] * n_1) >> 12;

            o->velX = -nx / 4 + (o->velX - nx) * 6 / 16;
            o->velZ = -nz / 4 + (o->velZ - nz) * 6 / 16;

            if ((o->flags & SKI_RACER_ON_GROUND) && o->velY < 0x100) {
                o->velY = 0x200 - o->velY;
            }

            if (n_1 >= 0) {
                o->velX -= out[1] / 2;
                o->velZ += out[0] / 2;
            } else {
                o->velX += out[1] / 2;
                o->velZ -= out[0] / 2;
            }

            o->x = out[2] << 10;
            o->z = out[3] << 10;

            do {
            } while (0); // scheduler barrier

            if (o->wallHitTimer < 0x30) {
                Ski_PlayRacerSE_8010EE00(o, 0x11);

                if ((D_801403F8_raceFlags & SKI_RACE_RACING) && pad >= 0) {
                    n_1 = abs(n_1);
                    rumble_large(o, pad, (n_1 >> 5) + 0x200);
                    rumble_small(o, pad, (n_1 >> 4) + 0x400);
                }
            }

            o->wallHitTimer = 0x40;
        }
    }

    r = &D_80173980_racerRender[id];
    r->x = o->x;
    r->z = o->z;
    r->y = o->y * 4;
    r->groundY = ground * 4;
    r->ySpringOffset = o->ySpring - o->y;
    r->heading = o->heading / 256;
    r->skiSpread = o->skiSpread + 0x60;
    r->angleSmooth0 = ang0;
    r->angleSmooth1 = ang1;
    r->angleAvg = (o->angle0 + o->angle1) / 2;
    r->push0 = push0;
    r->push1 = push1;
    r->flags = o->flags;
    r->groundSlope0 = o->groundSlope0;
    r->groundSlope1 = o->groundSlope1;
    r->groundSlopeAcross = o->groundSlopeAcross;
    r->lateralVel = o->lateralVel;
    r->unk2C = lat0;
    r->unk2E = lat1;
    {
        if (o->pushBoost < 0) {
            m = ((o->pushBoost & 0x7FFF) / 2) - o->pushBoostPulse + 0x80;
        } else {
            m = o->pushBoost * 2 - o->pushBoostPulse + 0x80;
        }

        if (m >= 0x100) {
            m = 0xFF;
        }

        if (m < 0) {
            m = 0;
        }

        r->unk30 = m;
    }

    seg = o->gate;
    px = o->x >> 10;
    pz = o->z >> 10;
    cnt = seg + 1;
    if (cnt >= D_80140470_gateCount) {
        cnt = 0;
    }

    sg = &D_80140474_gates[cnt];
    if ((px - sg->x) * sg->dz - (pz - sg->z) * sg->dx >= 0) {
        o->gate = cnt;
    }

    sg = &D_80140474_gates[o->gate];
    k = (px - sg->x) * sg->dz - (pz - sg->z) * sg->dx;
    if (k < 0) {
        o->gate--;
        if (o->gate < 0) {
            o->gate = D_80140470_gateCount - 1;
        }

        sg = &D_80140474_gates[o->gate];
        k = (px - sg->x) * sg->dz - (pz - sg->z) * sg->dx;
    }

    o->gateDist = k >> 10;

    if ((D_801403F8_raceFlags & SKI_RACE_RACING) && pl >= 0) {
        if (SIN(o->heading >> 8) * sg->dz - cs * sg->dx < 0) {
            o->wrongWayTimer++;
            if (o->wrongWayTimer >= 0x79) {
                if (!(o->flags & (SKI_RACER_FINISHED | SKI_RACER_CALLED))) {
                    Ski_ShowMessage_80101A6C(pl, D_801398C8_strWrongWay, 0x40, 2);
                }

                o->wrongWayTimer = 0x38;
            }

            if (!(o->flags & (SKI_RACER_FINISHED | SKI_RACER_CALLED))
                && (o->wrongWayTimer == 0x78 || o->wrongWayTimer == 0x68)) {
                Ski_PlayPlayerSE_8011E8FC(pl, 7);
            }
        } else {
            o->wrongWayTimer -= 0xA;
            if (o->wrongWayTimer < 0) {
                o->wrongWayTimer = 0;
            }
        }
    } else {
        o->wrongWayTimer = 0;
    }

    fwd = ((px - sg->x) * sg->dx + (pz - sg->z) * sg->dz) >> 12;
    if (fwd < 0 || sg->len < fwd) {
        if (o->gateSearchOfs == 0) {
            o->gateSearchOfs = 1;
            o->flags |= 0x200;
        }
    } else {
        o->gateSearchOfs = 0;
    }

    if (o->gateSearchOfs != 0) {
        s16 n_2 = o->gate + o->gateSearchOfs;

        if ((u16)n_2 < D_80140470_gateCount) {
            SkiGate *q_2 = &D_80140474_gates[n_2];

            fwd = ((px - q_2->x) * q_2->dx + (pz - q_2->z) * q_2->dz) >> 12;
            if (fwd >= 0 && q_2->len >= fwd) {
                s32 c = (px - q_2->x) * q_2->dz - (pz - q_2->z) * q_2->dx;

                if (c >= 0) {
                    s16 nn = n_2 + 1;

                    if (nn >= D_80140470_gateCount) {
                        nn = 0;
                    }

                    {
                    SkiGate *t;
                    s32 i;

                    do {
                        i = nn;
                    } while (0); // ref weight: index sext outranks the pointer chain
                    t = &D_80140474_gates[i];
                    if ((px - t->x) * t->dz - (pz - t->z) * t->dx < 0) {
                        o->gate = n_2;
                        o->gateDist = c >> 10;
                        o->gateSearchOfs = 0;
                    }
                    }
                }
            }
        }

        if (o->gateSearchOfs != 0) {
            s16 f_2 = (u16)(o->gate + o->gateSearchOfs) >= D_80140470_gateCount;

            if (o->gateSearchOfs >= 0) {
                o->gateSearchOfs = -o->gateSearchOfs;
            } else {
                o->gateSearchOfs = -o->gateSearchOfs + 1;
            }

            if (f_2 && (u16)(o->gate + o->gateSearchOfs) >= D_80140470_gateCount) {
                o->gateSearchOfs = 1;
            }
        }
    }

    lap = 0;

    if ((seg == D_80140470_gateCount - 1 && o->gate == 0) || (seg == 0 && o->gate == D_80140470_gateCount - 1)) {
        if ((px - D_80140478_startLineX) * D_80140484_startLineDX + (pz - D_8014047A_startLineZ) * D_80140486_startLineDZ >= 0 &&
            (px - (D_80140478_startLineX + D_80140484_startLineDX)) * D_80140484_startLineDX + (pz - (D_8014047A_startLineZ + D_80140486_startLineDZ)) * D_80140486_startLineDZ <= 0) {
            s32 fr;

            // the lap-line side products (old and new position) reuse the function-wide fwd and k:
            // their long-lived pseudos give the target allocation (old side a2, new side a1)
            fwd = ((ox >> 10) - D_80140478_startLineX) * D_80140486_startLineDZ - ((oz >> 10) - D_8014047A_startLineZ) * D_80140484_startLineDX;
            k = ((o->x >> 10) - D_80140478_startLineX) * D_80140486_startLineDZ - ((o->z >> 10) - D_8014047A_startLineZ) * D_80140484_startLineDX;

            if (o->gate == 0) {
                o->lapLineNet++;
            } else if (D_8014050A_countdown == 0) {
                o->lapLineNet--;
                if (o->lapLineNet < -0x40) {
                    o->lapLineNet = -0x40;
                }
            }

            if (D_8014050A_countdown == 0 && !(o->flags & (SKI_RACER_FINISHED | SKI_RACER_CALLED))) {
                if (k != fwd) {
                    fr = -fwd * 0x20 / (k - fwd);
                } else {
                    fr = 0x20;
                }

                o->lapTicks += fr;
                if (o->lapTicks >= 0x640) {
                    o->lapTicks -= 0x640;
                    o->lapSeconds++;
                    if (o->lapSeconds >= 0x7D1) {
                        o->lapSeconds = 0x7D0;
                    }
                }

                if (o->lapLineNet > 0) {
                    o->lapLineNet = 0;
                    o->lap++;

                    if (!(D_801403F8_raceFlags & SKI_RACE_TIME_TRIAL)) {
                        if (o->lap == D_8014050C_courseLaps - 1 && pl >= 0) {
                            Ski_ShowMessage_80101A6C(pl, D_801398D4_strFinalLap, 0x100, 0);
                        }

                        if (o->lap >= D_8014050C_courseLaps) {
                            o->flags |= SKI_RACER_FINISHED;
                            o->raceTime[1] += fr;
                            if (o->raceTime[1] >= 0x640) {
                                o->raceTime[1] -= 0x640;
                                o->raceTime[0]++;
                                if (o->raceTime[0] >= 0x7D1) {
                                    o->raceTime[0] = 0x7D0;
                                }
                            }

                            if ((D_801403F8_raceFlags & (SKI_RACE_RACING | SKI_RACE_MATCH_RACE)) == SKI_RACE_RACING && Ski_CompareTime_8011ED9C(&D_80179C38_recordTimes[D_8014043A_course], (SkiTime *)&o->raceTime[0]) > 0) {
                                u16 *q;

                                D_80179C38_recordTimes[D_8014043A_course] = *(SkiTime *)&o->raceTime[0];
                                q = &D_801404FC_recordTimeHolders[D_8014043A_course];
                                *q = id;
                            }

                            if (pl >= 0 && !(o->flags & SKI_RACER_CALLED) && !(D_801403F8_raceFlags & SKI_RACE_TITLE)) {
                                Ski_PlayPlayerSE_8011E8FC(pl + 2, 8);
                            }
                        }
                    }

                    lap = 1;

                    if ((D_801403F8_raceFlags & (SKI_RACE_RACING | SKI_RACE_MATCH_RACE)) == SKI_RACE_RACING) {
                        SkiTime *pp;
                        u16 *q8;

                        if (D_801403F8_raceFlags & SKI_RACE_TIME_TRIAL) {
                            pp = &D_80179BB8_racerTimes[id];
                            if (Ski_CompareTime_8011ED9C(pp, (SkiTime *)&o->lapSeconds) > 0) {
                                *pp = *(SkiTime *)&o->lapSeconds;
                            }
                        }

                        if (o->flags & 0x200) {
                            pp = (SkiTime *)&o->lapSeconds;
                            if (Ski_CompareTime_8011ED9C(&D_80179C18_record2Times[D_8014043A_course], pp) > 0) {
                                D_80179C18_record2Times[D_8014043A_course] = *(SkiTime *)&o->lapSeconds;
                                D_801404E8_record2Holders[D_8014043A_course] = id;

                                if (Ski_CompareTime_8011ED9C(&D_80179D68_fastestLapTimes[D_8014043A_course], pp) > 0) {
                                    if (id == D_80140380_player1Char) {
                                        D_801404E8_record2Holders[D_8014043A_course] |= D_801403B6_sameCharMode * 8;
                                        Ski_ShowBanner_8010A25C(PTOI(s32, D_801398F0_strReferenceRecord), 0x100, 3);
                                    } else {
                                        Ski_ShowBanner_8010A25C(0, 0, 3);
                                    }
                                }
                            }
                        } else if (Ski_CompareTime_8011ED9C(&D_80179D68_fastestLapTimes[D_8014043A_course], (SkiTime *)&o->lapSeconds) > 0) {
                            D_80179D68_fastestLapTimes[D_8014043A_course] = *(SkiTime *)&o->lapSeconds;
                            {
                            s16 f;

                            q8 = &D_801404D8_fastestLapHolders[D_8014043A_course];
                            f = id == D_80140380_player1Char;

                            do {
                            } while (0); // scheduler barrier
                            *q8 = id;

                            if (f) {
                                *q8 = id | (D_801403B6_sameCharMode * 8);
                                Ski_ShowBanner_8010A25C(PTOI(s32, D_801398E0_strNewRecord), 0x100, 3);
                            } else {
                                Ski_ShowBanner_8010A25C(0, 0, 3);
                            }
                            }
                        }
                    }

                    if (D_80140374_leadLap < o->lap) {
                        D_80140374_leadLap = o->lap;
                    }

                    if (pl >= 0 && !(D_801403F8_raceFlags & SKI_RACE_MATCH_RACE)) {
                        D_80140384_lastLapTime = *(SkiTime *)&o->lapSeconds;
                        D_801403F8_raceFlags |= (SKI_RACE_LAP_DONE | SKI_RACE_PLAYER_LAP_DONE);
                    } else {
                        if (pl >= 0 && !(o->flags & (SKI_RACER_FINISHED | SKI_RACER_CALLED))) {
                            Ski_PlayPlayerSE_8011E8FC(pl, 6);
                        }

                        D_801403F8_raceFlags |= SKI_RACE_LAP_DONE;
                    }

                    o->lapTicks = 0;
                    o->lapSeconds = 0;
                    o->flags &= ~0x200;
                }

                o->lapTicks += 0x20 - fr;
                if (o->lapTicks >= 0x640) {
                    o->lapTicks -= 0x640;
                    o->lapSeconds++;
                    if (o->lapSeconds >= 0x7D1) {
                        o->lapSeconds = 0x7D0;
                    }
                }
            } else {
                if (o->lapLineNet > 0) {
                    o->lapLineNet = 0;
                    o->lap++;
                }
            }
        }
    } else if (D_8014050A_countdown == 0 && !(o->flags & (SKI_RACER_FINISHED | SKI_RACER_CALLED))) {
        o->lapTicks += 0x20;
        if (o->lapTicks >= 0x640) {
            o->lapTicks -= 0x640;
            o->lapSeconds++;
            if (o->lapSeconds >= 0x7D1) {
                o->lapSeconds = 0x7D0;
            }
        }
    }

    if (D_8014050A_countdown == 0 && !(o->flags & (SKI_RACER_FINISHED | SKI_RACER_CALLED))) {
        o->raceTime[1] += 0x20;
        if (o->raceTime[1] >= 0x640) {
            o->raceTime[1] -= 0x640;
            o->raceTime[0]++;
            if (o->raceTime[0] >= 0x7D1) {
                o->raceTime[0] = 0x7D0;
            }
        }

        if (id == D_80140380_player1Char && lap == 0) {
            D_80140384_lastLapTime = *(SkiTime *)&o->lapSeconds;
        }
    }

    {
        SkiLoopSound *s;
        s16 bias;
        s32 n_3;
        s16 ka;
        s16 m2;
        

        if (!(D_801403F8_raceFlags & SKI_RACE_MATCH_RACE)) {
            if ((D_801403E2_raceFrame ^ id) & 3) {
                // goto done skips the loop-sound update; nesting it under the tests changes the register allocation; needed for the byte match
                goto done;
            }

            s = o->loopSounds[0];
            bias = s->panAngle;
        } else {
            s16 w = id != D_80179D58_gridOrder[0];
            s16 fr = D_801403E2_raceFrame;

            do {
            } while (0); // scheduler barrier
            w = w * 2 + (fr & 1);
            if ((fr ^ w) & 3) {
                goto done;
            }

            s = o->loopSounds[w & 1];

            if (D_8014040C_options & SKI_OPTION_STEREO) {
                bias = 0x40;

                if ((w & 1) == 0) {
                    bias = -0x40;
                }
            } else {
                bias = 0;
            }
        }

        do {
            n_3 = (s->camDist >> 6) - 8;
            if (n_3 < 0x100) {
                if (n_3 < 0x10) {
                    n_3 = 0x10;
                }

                if (bias <= 0) {
                    ka = 0x10000 / n_3;
                    m2 = 0x10000 / (n_3 - bias);
                } else {
                    ka = 0x10000 / (n_3 + bias);
                    m2 = 0x10000 / n_3;
                }

                if (!(D_8014040C_options & SKI_OPTION_STEREO)) {
                    ka = m2 = (ka + m2) >> 1;
                }

                if ((s->camDist | s->prevCamDist) >= 0) {
                    s16 f_1;

                    s->mixDist = n_3;
                    f_1 = (abs(lat0) + abs(lat1) - 0x3000) >> 5;
                    if (f_1 >= 0x101) {
                        f_1 = 0x100;
                    }

                    if (f_1 < 0) {
                        f_1 = 0;
                    }

                    s->voice0Level += (f_1 - s->voice0Level + 8) >> 2;
                    if ((u16)(s->voice0Level - f_1 + 8) < 0x11) {
                        s->voice0Level = f_1;
                    }

                    f_1 = s->voice0Level;
                    s->voice0VolL = (ka * f_1) >> 7;
                    s->voice0VolR = (m2 * f_1) >> 7;
                    f_1 -= 0xC0;
                    if (f_1 < 0) {
                        f_1 = 0;
                    }

                    s->voice0Pitch = 0x3E00 - (f_1 << 5);
                    s->voice1VolL = (ka * (s16)(push0 + push1)) >> 7;
                    s->voice1VolR = (m2 * (s16)(push0 + push1)) >> 7;
                    f_1 = 0;

                    if (o->pushBoost < 0) {
                        f_1 = (o->pushBoost & 0x7FFF) * 2;
                    }

                    f_1 = (s->prevCamDist - s->camDist) + (s16)(f_1 + 0xE00);
                    if (f_1 >= 0x2000) {
                        f_1 = 0x2000;
                    }

                    s->voice1Pitch = f_1;
                } else {
                    s->mixDist = 0;
                    s->voice0Level = 0;
                }
            } else {
                s->mixDist = 0;
                s->voice0VolR = 0;
                s->voice0VolL = 0;
                s->voice1VolR = 0;
                s->voice1VolL = 0;
                s->voice0Level = 0;
            }
        } while (0); // ref weight: ka's sign-extension outranks m2
    }
done:
    o->loopSounds[0]->prevCamDist = o->loopSounds[0]->camDist;
    o->loopSounds[1]->prevCamDist = o->loopSounds[1]->camDist;
}
