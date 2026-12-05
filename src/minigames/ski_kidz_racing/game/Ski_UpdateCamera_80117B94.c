// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_D_801403A8_pad1Held
#define DECLARES_D_801403B0_pad2Held
#define DECLARES_D_80140448_camHeading
#define DECLARES_D_8014050A_countdown
#include "ctx.h"
#include "skiracer.h"
#include "ski.h"
#include "padbuttons.h"
#include "libc.h"
#include "libgte.h"

// Declared as `u16 D_801403A8_pad1Held` (ski.h declares `s32 D_801403A8_pad1Held`): the shipped code in this file needs
// it.
extern u16 D_801403A8_pad1Held;

// Declared as `u16 D_801403B0_pad2Held` (ski.h declares `s32 D_801403B0_pad2Held`): the shipped code in this file needs
// it.
extern u16 D_801403B0_pad2Held;

// Declared as `s32 D_80140448_camHeading` (ski.h declares `s32 D_80140448_camHeading[2]`): the shipped code in this
// file needs it.
extern s32 D_80140448_camHeading;

// Declared as `s16 D_8014050A_countdown __attribute__((section(".data")))` (ski.h declares `s16 D_8014050A_countdown`):
// the shipped code in this file needs it.
extern s16 D_8014050A_countdown __attribute__((section(".data")));

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s16 D_801386D0_camRacerNext[] = { 3, 0, 4, 2, 1, 0 };

// Data other files use too (declared in their headers), defined in the file that owns it.
VECTOR D_80173DA0_crossVec;
VECTOR D_80173DB0_crossNormal;

#define ABS(x) abs(x)

static inline void nrm(s32 ax, s32 az, s32 bx, s32 by, s32 bz, s32 ay) {
    D_80173DA0_crossVec.vx = ay * bz - by * az;
    D_80173DA0_crossVec.vy = az * bx - bz * ax;
    D_80173DA0_crossVec.vz = ax * by - bx * ay;
    while (ABS(D_80173DA0_crossVec.vx) > 0x4000 || ABS(D_80173DA0_crossVec.vy) > 0x4000 || ABS(D_80173DA0_crossVec.vz) > 0x4000) {
        D_80173DA0_crossVec.vx >>= 1;
        D_80173DA0_crossVec.vy >>= 1;
        D_80173DA0_crossVec.vz >>= 1;
    }

    if (D_80173DA0_crossVec.vx | D_80173DA0_crossVec.vy | D_80173DA0_crossVec.vz) {
        VectorNormal(&D_80173DA0_crossVec, &D_80173DB0_crossNormal);
    } else {
        D_80173DB0_crossNormal = D_80173DA0_crossVec;
    }
}

static inline void turn(SkiRacer *obj) {
    s32 tgt;
    s32 cur;
    s32 d;
    s32 a;

    cur = D_80140448_camHeading;
    tgt = obj->heading - ((obj->angle0 + obj->angle1) << 6);
    d = tgt - cur;
    a = d & 0x3FFFF;
    if (a & 0x20000) {
        a = -a & 0x3FFFF;
    }

    a >>= 4;

    if (a < 0x10) {
        a = 0x10;
    }

    if (a >= 0x4000) {
        a = 0x4000;
    }

    if (d & 0x20000) {
        D_80140448_camHeading = cur - a;
        if (!((tgt - D_80140448_camHeading) & 0x20000)) {
            D_80140448_camHeading = tgt;
        }
    } else {
        D_80140448_camHeading = cur + a;
        if ((tgt - D_80140448_camHeading) & 0x20000) {
            D_80140448_camHeading = tgt;
        }
    }
}

void Ski_UpdateCamera_80117B94(s32 active) {
    SVECTOR r;
    VECTOR v;
    VECTOR xa;
    VECTOR ya;
    SkiCamPoint tmp;
    VECTOR fullDelta; // later the unit direction scaled by 512
    VECTOR vn;
    SkiCamPoint *p;
    SkiRacer *obj;
    s16 mode;
    s16 h;
    s32 x;
    s32 y;
    s32 z;
    s32 ex;
    s32 ey;
    s32 ez;
    s32 ex7;
    s32 ez7;
    s16 i;
    s16 hh;
    s16 cmp;
    SkiGate *tbl;

    if ((D_801403F8_raceFlags & SKI_RACE_REPLAY) && (D_80140434_padPressed & PAD_L2)) {
        D_80140490_camRacer = (D_80140490_camRacer + 1) % 5;
    }

    obj = &D_80141E30_racers[D_80140490_camRacer];

    switch (D_801403F8_raceFlags & (SKI_RACE_REPLAY | SKI_RACE_TITLE | SKI_RACE_RACING)) {
    default:
        p = &tmp;
        p->dx = D_8013906C_sinTable[(obj->heading >> 8) & 0x3FF];
        mode = SKI_CAM_CHASE;
        p->dz = D_8013906C_sinTable[((obj->heading >> 8) + 0x100) & 0x3FF];
        break;
    case SKI_RACE_TITLE:
        tbl = D_80140474_gates;
        p = &D_801404A0_camPoints[(u8)tbl[obj->gate].camIdx];
        mode = p->flags & SKI_CAMPOINT_MODE_MASK;
        cmp = D_8014048C_camMode;
        if (cmp != mode) {
            D_8014049E_camCutCount++;
            if (D_8014049E_camCutCount - D_8014043A_course >= 6) {
                i = 0;
                {
                    s16 lc = cmp;
                    s16 *ln = D_801386D0_camRacerNext;
                    SkiRacer *lb = D_80141E30_racers;
                    SkiGate *lt = tbl;

                for (; i < 5; i++) {
                    D_80140490_camRacer = ln[D_80140490_camRacer];
                    obj = (SkiRacer *)((D_80140490_camRacer << 7) + PTOI(s32, lb));
                    // volatile: forces D_801404A0_camPoints to be reloaded inside the loop (without it 4 insns go); needed for the byte match
                    p = &(*(SkiCamPoint * volatile *)&D_801404A0_camPoints)[(u8)lt[obj->gate].camIdx];
                    mode = p->flags & SKI_CAMPOINT_MODE_MASK;
                    if (lc != mode) {
                        break;
                    }
                }
                }

                if (i < 4) {
                    D_8014049E_camCutCount = 0;
                }
            }
        }
        break;
    case SKI_RACE_REPLAY:
        p = &D_801404A0_camPoints[(u8)D_80140474_gates[obj->gate].camIdx];
        mode = p->flags & SKI_CAMPOINT_MODE_MASK;
        break;
    }

    if (D_80140364_activePad == 0) {
        i = D_801403A8_pad1Held;
    } else {
        i = D_801403B0_pad2Held;
    }

    if ((i & (PAD_L1 | PAD_R1)) == (PAD_L1 | PAD_R1) && (D_801403F8_raceFlags & SKI_RACE_RACING)) {
        {
            s32 ox;
            s32 oz;
            s16 d;
            p = &tmp;
            oz = obj->z;
            ox = obj->x;
            p->z = oz >> 10;
            mode = SKI_CAM_CHASE_FRONT;
            p->dx = D_8013906C_sinTable[(obj->heading >> 8) & 0x3FF];
            d = D_8013906C_sinTable[((obj->heading >> 8) + 0x100) & 0x3FF];
            tmp.x = (ox >> 10) + 0x400;
            p->dz = d;
        }
    }

    if ((D_801403F8_raceFlags & 0xC70) == 0x810) {
        mode = SKI_CAM_OVERHEAD;
    }

    switch (mode) {
    default:
    case 5:
    case SKI_CAM_CHASE:
    case SKI_CAM_CHASE_FRONT:
        h = D_8014050A_countdown - 0x78;
        if (h < 0) {
            h = 0;
        }

        if (h > 0x80) {
            h = 0x80;
        }

        if (mode != D_8014048C_camMode) {
            // do/while (0): keeps the camPitch store ahead of the p->dx/p->dz loads; needed for the byte match
            do { D_80140368_camPitch = 0x3000; } while (0);
            D_80140448_camHeading = (0x800 - Ski_Atan2_8011DD7C(p->dx, p->dz)) << 6;
        }

        D_8014039E_geomScreen = 0x1C0;
        D_801403C8_camHeight = 0x40;
        x = obj->x;
        y = obj->y * 4;
        z = obj->z;

        if (mode == SKI_CAM_CHASE) {
            D_801403CC_camDist = (h << 5) + 0x200;
        } else {
            D_801403CC_camDist = (Ski_Dist2D_8011EDE0(p->dx, p->dz) >> 1) + (Ski_Dist2D_8011EDE0((x >> 10) - p->x, (z >> 10) - p->z) >> 3) - 0x80;
        }

        if (active << 16) {
            s32 t;
            s32 want;
            s32 k;

            turn(obj);
            r.vz = 0;
            r.vx = D_80140368_camPitch >> 8;
            r.vy = (D_80140448_camHeading >> 6) & 0xFFF;
            // ten nested do/while (0): loop depth weights mode/r for register allocation (fewer levels do not match); needed for the byte match
            do { do { do { do { do { do { do { do { do { do { 
            if (mode & SKI_CAM_FRONT_BIT) {
                r.vy ^= 0x800;
            }
            } while (0); } while (0); } while (0); } while (0); } while (0); } while (0); } while (0); } while (0); } while (0); } while (0); 

            RotMatrix(&r, &D_80142C08_viewMatrix);
            r.vx = 0;
            r.vy = 0;
            r.vz = D_801403CC_camDist;
            ApplyMatrix(&D_80142C08_viewMatrix, &r, &v);
            // do/while (0): keeps this group as its own scheduling block; needed for the byte match
            do { t = Ski_GetTerrainHeight_80117324((x / 1024 - v.vx), (z / 1024 - v.vz)); want = y - 0x1000; t = want - t; } while (0);
            if (t < 0) {
                t = 0;
            }

            if (t > 0x2FFFF) {
                t = 0x30000;
            }

            t = (t >> 1) + 0x3000;
            k = D_80140368_camPitch;
            want = t - k;
            if (want >= 0) {
                D_80140368_camPitch = k + 0x20;
                D_80140368_camPitch += want >> 4;
                if (t - D_80140368_camPitch < 0) {
                    D_80140368_camPitch = t;
                }
            } else {
                D_80140368_camPitch = k - 0x10;
                D_80140368_camPitch += want >> 5;
                if (t - D_80140368_camPitch >= 0) {
                    D_80140368_camPitch = t;
                }
            }
        }

        { s32 a = D_80140368_camPitch >> 8; s32 b = D_80140448_camHeading >> 6;
        r.vz = 0;
        r.vx = a + (h << 3);
        r.vy = (h << 4) - b; }

        if (mode & SKI_CAM_FRONT_BIT) {
            r.vy ^= 0x800;
        }

        RotMatrix(&r, &D_80142C08_viewMatrix);
        break;
    case SKI_CAM_FIXED:
    case SKI_CAM_HALFWAY:
    case SKI_CAM_PULLED_BACK:
    case SKI_CAM_FIXED_ZOOM:
    case SKI_CAM_FIXED_AIM:
    case SKI_CAM_FIXED_NARROW:
        ex = p->x << 10;
        ez = p->z << 10;
        ey = Ski_GetTerrainHeight_80117324(p->x, p->z) - ((p->heights & 0xFF) << 12);

        switch (mode) {
        default:
            x = obj->x;
            y = obj->y * 4 - 0x8000;
            z = obj->z;
            break;
        case SKI_CAM_HALFWAY:
            x = obj->x;
            y = obj->y * 4 - 0x8000;
            z = obj->z;
            // do/while (0) wrappers (nested for ey): loop depth shifts register allocation for ex/ey/ez; needed for the byte match
            do { ex += (x - ex) / 2; } while (0);

            do { do { do { ey += (y - ey) / 2; } while (0); } while (0); } while (0);
            do { ez += (z - ez) / 2; } while (0);
            {
                s32 t = Ski_GetTerrainHeight_80117324((ex >> 10), (ez >> 10)) - 0x10000;
                if (t < ey) {
                    ey = t;
                }
            }
            break;
        case SKI_CAM_PULLED_BACK:
            x = obj->x;
            y = obj->y * 4 - 0x8000;
            z = obj->z;
            ex -= (x - ex) / 2;
            // do/while (0): loop depth shifts register allocation for ey; needed for the byte match
            do { ey -= (y - ey) / 2; } while (0);
            ez -= (z - ez) / 2;
            {
                s32 t = Ski_GetTerrainHeight_80117324((ex >> 10), (ez >> 10)) - 0x10000;
                if (t < ey) {
                    ey = t;
                }
            }
            break;
        case SKI_CAM_FIXED_AIM:
            x = ex + (p->dx << 10);
            z = ez + (p->dz << 10);
            y = Ski_GetTerrainHeight_80117324((x >> 10), (z >> 10)) - ((p->heights & 0xFF00) << 4);
            break;
        }

        v.vx = x - ex;
        v.vy = y - ey;
        v.vz = z - ez;
        fullDelta = v;

        while (ABS(v.vx) > 0x4000 || ABS(v.vy) > 0x4000 || ABS(v.vz) > 0x4000) {
            v.vx >>= 1;
            v.vy >>= 1;
            v.vz >>= 1;
        }

        if (v.vx | v.vy | v.vz) {
            VectorNormal(&v, &v);
        }

        vn = v;
        nrm(0, 0, v.vx, v.vy, v.vz, 0x400);
        xa = D_80173DB0_crossNormal;
        nrm(-xa.vx, -xa.vz, v.vx, v.vy, v.vz, xa.vy);
        ya = D_80173DB0_crossNormal;
        D_80142C08_viewMatrix.m[0][0] = xa.vx;
        D_80142C08_viewMatrix.m[0][1] = xa.vy;
        D_80142C08_viewMatrix.m[0][2] = xa.vz;
        D_80142C08_viewMatrix.m[1][0] = ya.vx;
        D_80142C08_viewMatrix.m[1][1] = ya.vy;
        D_80142C08_viewMatrix.m[1][2] = ya.vz;
        D_80142C08_viewMatrix.m[2][0] = v.vx;
        D_80142C08_viewMatrix.m[2][1] = v.vy;
        D_80142C08_viewMatrix.m[2][2] = v.vz;

        switch (mode) {
        case SKI_CAM_FIXED:
        case SKI_CAM_HALFWAY:
        case SKI_CAM_PULLED_BACK:
            ApplyMatrixLV(&D_80142C08_viewMatrix, &fullDelta, &v);
            D_801403C8_camHeight = v.vy / 1024;
            D_801403CC_camDist = v.vz / 1024;
            D_8014039E_geomScreen = 0x1C0;
            break;
        case SKI_CAM_FIXED_NARROW:
            fullDelta.vx = vn.vx << 9;
            fullDelta.vy = vn.vy << 9;
            fullDelta.vz = vn.vz << 9;
            ApplyMatrixLV(&D_80142C08_viewMatrix, &fullDelta, &v);
            D_801403C8_camHeight = v.vy / 1024;
            D_801403CC_camDist = v.vz / 1024;
            D_8014039E_geomScreen = 0x800;
            break;
        case SKI_CAM_FIXED_ZOOM:
            ApplyMatrixLV(&D_80142C08_viewMatrix, &fullDelta, &v);
            D_801403C8_camHeight = v.vy / 1024;
            D_801403CC_camDist = v.vz / 1024;
            hh = v.vz / 1024 - 0x340;
            D_8014039E_geomScreen = hh;

            if (hh < 0x1C0) {
                D_8014039E_geomScreen = 0x1C0;
            }

            if (D_8014039E_geomScreen >= 0x1000) {
                D_8014039E_geomScreen = 0x1000;
            }
            break;
        case SKI_CAM_FIXED_AIM: {
            s32 t;
            s32 k;

            t = Ski_Dist2D_8011EDE0(p->dx, p->dz);
            if (t == 0) {
                t = 1;
            }

            k = ((obj->x - ex) >> 10) * (s16)((p->dx << 10) / t) + ((obj->z - ez) >> 10) * (s16)((p->dz << 10) / t);
            ApplyMatrixLV(&D_80142C08_viewMatrix, &fullDelta, &v);
            D_801403C8_camHeight = v.vy / 1024;
            D_801403CC_camDist = v.vz / 1024;
            hh = (k >> 11) - 0x40;
        }

            D_8014039E_geomScreen = hh;

            if (hh < 0x1C0) {
                D_8014039E_geomScreen = 0x1C0;
            }

            if (D_8014039E_geomScreen >= 0x1000) {
                D_8014039E_geomScreen = 0x1000;
            }
            break;
        }
        break;
    case SKI_CAM_OVERHEAD:
        if (mode != D_8014048C_camMode) {
            // do/while (0): keeps the camPitch store ahead of the p->dx/p->dz loads; needed for the byte match
            do { D_80140368_camPitch = 0x3000; } while (0);
            D_80140448_camHeading = (0x800 - Ski_Atan2_8011DD7C(p->dx, p->dz)) << 6;
        }

        if (active << 16) {
            turn(obj);
        }

        x = obj->x;
        z = obj->z;
        y = obj->y * 4;
        D_8014039E_geomScreen = 0x140;
        ex7 = x;
        ey = y - 0x240000;
        ez7 = z;
        v.vx = x - ex7;
        v.vy = y - ey;
        v.vz = z - ez7;
        while (ABS(v.vx) > 0x4000 || ABS(v.vy) > 0x4000 || ABS(v.vz) > 0x4000) {
            v.vx >>= 1;
            v.vy >>= 1;
            v.vz >>= 1;
        }

        if (v.vx | v.vy | v.vz) {
            VectorNormal(&v, &v);
        }

        nrm(0, -0x400, v.vx, v.vy, v.vz, 0);
        xa = D_80173DB0_crossNormal;
        nrm(-xa.vx, -xa.vz, v.vx, v.vy, v.vz, xa.vy);
        ya = D_80173DB0_crossNormal;
        D_80142C08_viewMatrix.m[0][0] = xa.vx;
        D_80142C08_viewMatrix.m[0][1] = xa.vy;
        D_80142C08_viewMatrix.m[0][2] = xa.vz;
        D_80142C08_viewMatrix.m[1][0] = ya.vx;
        D_80142C08_viewMatrix.m[1][1] = ya.vy;
        D_80142C08_viewMatrix.m[1][2] = ya.vz;
        D_80142C08_viewMatrix.m[2][0] = v.vx;
        D_80142C08_viewMatrix.m[2][1] = v.vy;
        D_80142C08_viewMatrix.m[2][2] = v.vz;
        v.vx = x - ex7;
        v.vy = y - ey;
        v.vz = z - ez7;
        ApplyMatrixLV(&D_80142C08_viewMatrix, &v, &v);
        D_801403C8_camHeight = v.vy / 1024;
        D_801403CC_camDist = v.vz / 1024;
        break;
    }

    xa.vz = 0x2000;
    xa.vy = 0x2000;
    xa.vx = 0x2000;
    ScaleMatrix(&D_80142C08_viewMatrix, &xa);
    v.vx = x;
    v.vy = y;
    v.vz = z;
    ApplyMatrixLV(&D_80142C08_viewMatrix, &v, &xa);
    D_80142C08_viewMatrix.t[0] = -xa.vx / 1024;
    D_80142C08_viewMatrix.t[1] = -xa.vy / 1024 + D_801403C8_camHeight * 2;
    D_80142C08_viewMatrix.t[2] = -xa.vz / 1024 + D_801403CC_camDist * 2;
    D_80144E40_modelViewTrans.t[0] = -xa.vx / 512;
    D_80144E40_modelViewTrans.t[1] = -xa.vy / 512 + D_801403C8_camHeight * 4;
    D_80144E40_modelViewTrans.t[2] = -xa.vz / 512 + D_801403CC_camDist * 4;
    {
    s32 k2 = D_8014039E_geomScreen + 0xC00;
    s32 k = k2 - D_801403CC_camDist;
    D_80140358_camX = x + D_80142C08_viewMatrix.m[2][0] * k / 8;
    D_8014035C_camY = y + D_80142C08_viewMatrix.m[2][1] * k / 8;
    D_80140360_camZ = z + D_80142C08_viewMatrix.m[2][2] * k / 8;
    }

    if (mode != D_8014048C_camMode) {
        D_801403F8_raceFlags |= SKI_RACE_CAMERA_MODE_CHANGED;
    }

    D_8014048C_camMode = mode;
}
