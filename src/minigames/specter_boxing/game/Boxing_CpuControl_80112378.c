// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Boxing_Atan2_80110B90
#include "ctx.h"
#include "boxer.h"
#include "boxing.h"
#include "libgte.h"
#include "libc.h"

// Declared as returning s32 (the definition returns s16): the shipped code in this file needs it.
s32 Boxing_Atan2_80110B90(s16 x, s16 y);

void Boxing_CpuControl_80112378(Boxer *o) {
    SVECTOR v;
    SVECTOR d;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    SVECTOR pad;
    s16 tgt[2];
    SVECTOR a;
    SVECTOR b;
    Boxer *other;
    BoxerCpuParams *cfg;
    s16 (*ang)[2];
    s16 weightSum;
    s16 r;
    s16 aim; // first the signed sum of the other boxer's incoming gloves, then the punch angle
    s16 i;
    s32 *p5;
    s32 *p6;
    s32 *p7;
    s16 t;
    s16 lim;
    s16 ty;
    s32 e;
    s32 eh;
    s32 ea;
    s16 w;
    s16 x0, x1;
    s32 dv;
    s32 q;
    s32 sideOfs;
    s16 h;
    s16 sh;
    s32 tt;

    other = &D_80146380_boxers[(o->slot ^ 1)];
    cfg = o->cpuParams;
    ang = (s16 (*)[2])o->stick;

    if (o->downTimer != 0) {
        r = Boxing_Atan2_80110B90(ang[0][0], ang[0][1]);
        r = (r >> 2) + ((cfg->downSpinBase + (s16)(cfg->downSpinRandMask & Boxing_Rand_80111D38())) * 6) / 5;
        ang[0][0] = D_8012E354_sinTable[r & 0x3FF] >> 4;
        ang[0][1] = D_8012E354_sinTable[(r + 0x100) & 0x3FF] >> 4;
        r = Boxing_Atan2_80110B90(ang[1][0], ang[1][1]);
        r = (r >> 2) + ((cfg->downSpinBase + (s16)(cfg->downSpinRandMask & Boxing_Rand_80111D38())) * 6) / 5;
        ang[1][0] = D_8012E354_sinTable[r & 0x3FF] >> 4;
        ang[1][1] = D_8012E354_sinTable[(r + 0x100) & 0x3FF] >> 4;
        o->cpuTimer = o->cpuParams->timerReload;
        return;
    }

    weightSum = 0;
    aim = 0;

    for (i = 0; i < 2; i++) {
        SVECTOR *p0 = other->glove[i];
        SVECTOR *p1 = p0 + 1;
        d.vx = p0->vx - p1->vx;
        d.vy = p0->vy - p1->vy;
        d.vz = p0->vz - p1->vz;
        v.vx = p0->vx + d.vx * 4 - o->headPoint[0].vx;
        v.vy = p0->vy + d.vy * 4 - o->headPoint[0].vy;
        v.vz = p0->vz + d.vz * 4 - o->headPoint[0].vz;
        ApplyMatrixSV(&o->bodyMatInv, &v, &d);

        if (d.vz < 0x80) {
            e = d.vx - ((o->leftGloveX + o->rightGloveX + (o->leftGloveVelX + o->rightGloveVelX) * 4) / 2 >> 8);
            ea = abs(e);
            w = ea;
            if (w < 0x100) {
                w = 0x100 - (w >> 2);
                t = w;
                weightSum += w;

                if (e >= 0) {
                    t = -w;
                }

                aim += (t * weightSum) / 32;
            }
        }
    }

    if (weightSum > 0x40) {
        t = (weightSum >> 1) + 0x20;
        if (t > 0x40) {
            t = 0x40;
        }

        if (aim < 0) {
            t = -t;
        }

        tgt[0] = tgt[1] = t;

        if (!(o->cpuTimer & 0x2000)) {
            t = (weightSum - 0xD0) >> 1;
            if (t < 0) {
                t = 0;
            }

            lim = 0x40 - cfg->guardStickY;
            if (t >= lim) {
                t = lim;
            }
        } else {
            t = (D_8012E354_sinTable[((o->cpuTimer & 0xFFF) * 6) & 0x3FE] >> 6) - 8;
        }

        ty = -cfg->guardStickY - t;
    } else {
        tgt[0] = -0x10;
        tgt[1] = 0x10;
        ty = -cfg->guardStickY;
    }

    for (i = 0; i < 2; i++) {
        if (o->cpuPunchTimer[i] == 0) {
            u16 k = cfg->guardEaseShift;
            t = (tgt[i] - ang[i][0]) >> cfg->guardEaseShift;
            if (t != 0) {
                ang[i][0] += t;
            } else {
                ang[i][0] = tgt[i];
            }

            t = (ty - ang[i][1]) >> k;
            if (t != 0) {
                ang[i][1] += t;
            } else {
                ang[i][1] = ty;
            }
        }
    }

    i = o->cpuTimer;
    if (i != 0) {
        o->cpuTimer = i - 1;
        if ((o->cpuTimer & 0xFFF) == 0) {
            if (i & 0x8000) {
                o->cpuTimer = o->cpuParams->timerReload;
            } else {
                o->cpuTimer = o->cpuParams->timerReloadAlt;
            }
        }
    }

    for (i = 0; i < 2; i++) {
        if (i == 0) {
            p5 = &o->leftGloveZ;
            p6 = &o->leftGloveVelZ;
            p7 = &o->rightGloveZ;
        } else {
            p5 = &o->rightGloveZ;
            p6 = &o->rightGloveVelZ;
            p7 = &o->leftGloveZ;
        }

        if (o->cpuPunchTimer[i] != 0) {
            sideOfs = 0x1C - (i << 6);
            t = sideOfs;
            o->cpuPunchTimer[i] -= 0x10;
            sh = 0xA;

            if (o->slot != 0) {
                t = -sideOfs;
                sh = -0xA;
            }

            // The zero term preserves sideOfs's reference for register allocation.
            aim = o->facing + Boxing_Atan2_80110B90(
                t + ((u16)sideOfs >> 16) + (other->headPoint[0].vx - o->headPoint[0].vx),
                sh + (other->headPoint[0].vz - o->headPoint[0].vz));

            if (aim & 0x800) {
                aim |= 0xF000;
            } else {
                aim &= 0xFFF;
            }

            if (o->cpuPunchTimer[i] < 0x140) {
                if (*p6 > 0x1000 && *p5 > 0x4000 && o->cpuPunchTimer[i] < 0x30) {
                    o->cpuPunchTimer[i] = 0x30;
                }

                t = (Boxing_Hypot_80111B30(other->headPoint[0].vx - o->glove[i][0].vx, other->headPoint[0].vz - o->glove[i][0].vz) - 0x50) >> 4;
                if (t < 0) {
                    t = 0;
                }

                t = (t * 5) / 6;
                dv = (-(other->leftGloveX + other->rightGloveX) + (o->leftGloveX + o->rightGloveX)) / 32;
                if (dv >= 0) {
                    dv -= 0x200;
                    if (dv < 0) {
                        dv = 0;
                    }
                } else {
                    dv += 0x200;
                    if (dv > 0) {
                        dv = 0;
                    }
                }

                q = (other->leftGloveVelX + other->rightGloveVelX + t * dv) * t / 512;
                aim = (aim * 6 - (s16)q * 8) >> 5;
                x0 = D_8012E354_sinTable[aim & 0x3FF] >> 4;
                x1 = D_8012E354_sinTable[(aim + 0x100) & 0x3FF] >> 4;
            } else {
                if ((s16)(*p5 + *p6 * 4) < -0x2000 || *p5 < -0x3000) {
                    a.vx = other->headPoint[0].vx - other->x;
                    a.vy = other->headPoint[0].vy - other->y;
                    a.vz = other->headPoint[0].vz - other->z;
                    ApplyMatrixSV(&other->bodyMatInv, &a, &a);
                    b.vx = other->headPoint[0].vx - other->headPoint[1].vx;
                    b.vy = other->headPoint[0].vy - other->headPoint[1].vy;
                    b.vz = other->headPoint[0].vz - other->headPoint[1].vz;
                    ApplyMatrixSV(&other->bodyMatInv, &b, &b);
                    //  Keep the full result for multiplication, but compare
                    // its signed low halfword, as the original code does.
                    eh = (a.vz * 6) / 16 - (u16)b.vz;
                    h = eh;
                    if (h < 2) {
                        t = eh * 2;
                        if (t < -0x40) {
                            t = -0x40;
                        }

                        if (t >= 0) {
                            t = 0;
                        }
                    } else {
                        t = eh * 8;
                        if (t > 8) {
                            t = 8;
                        }
                    }

                    if (i == 0) {
                        t >>= 1;
                    }

                    o->cpuPunchTimer[i] += t;
                    if (o->cpuPunchTimer[i] > 0x240) {
                        o->cpuPunchTimer[i] = 0x240;
                    }
                } else {
                    o->cpuPunchTimer[i] += 8;
                    if (o->cpuPunchTimer[i] > 0x240) {
                        o->cpuPunchTimer[i] = 0x240;
                    }
                }

                if (*p5 < -0x3000 && *p6 > 0x1000) {
                    o->cpuPunchTimer[i] = 0x140;
                }

                t = 0x14 - (0x240 - o->cpuPunchTimer[i]) / 32;
                if (t < 8) {
                    t = 8;
                }

                t = (t * 5) / 6;
                dv = (-(other->leftGloveX + other->rightGloveX) + (o->leftGloveX + o->rightGloveX)) / 32;
                if (dv >= 0) {
                    dv -= 0x200;
                    if (dv < 0) {
                        dv = 0;
                    }
                } else {
                    dv += 0x200;
                    if (dv > 0) {
                        dv = 0;
                    }
                }

                q = (other->leftGloveVelX + other->rightGloveVelX + t * dv) * t / 512;
                aim = (aim * 6 - (s16)q * 8) >> 5;

                if (i == 0) {
                    if (aim < 0) {
                        aim >>= 1;
                    }

                    if (aim > 0x80) {
                        aim = (aim + 0x80) >> 1;
                    }
                } else {
                    if (aim > 0) {
                        aim >>= 1;
                    }

                    if (aim < -0x80) {
                        aim = (aim - 0x80) >> 1;
                    }
                }

                x0 = -D_8012E354_sinTable[aim & 0x3FF] >> 4;
                x1 = -D_8012E354_sinTable[(aim + 0x100) & 0x3FF] >> 4;
            }

            sh = cfg->punchEaseShift;
            if (sh != 0) {
                t = (x0 - ang[i][0]) >> cfg->punchEaseShift;
                if (t != 0) {
                    ang[i][0] += t;
                } else {
                    ang[i][0] = x0;
                }

                t = (x1 - ang[i][1]) >> sh;
                if (t != 0) {
                    ang[i][1] += t;
                } else {
                    ang[i][1] = x1;
                }
            } else {
                ang[i][0] = x0;
                ang[i][1] = x1;
            }

            if (o->cpuPunchTimer[i] <= 0) {
                if ((Boxing_Rand_80111D38() & 0x1FF) < cfg->repunchChance) {
                    o->cpuPunchTimer[i] = 0x240;
                } else {
                    o->cpuPunchTimer[i] = 0;
                }
            }

            tt = o->cpuPunchTimer[i];
            if (i != 0 ? tt < 0x61 : tt <= 0) {
                if ((Boxing_Rand_80111D38() & 0x1FF) < cfg->otherGloveChance && o->cpuPunchTimer[i ^ 1] == 0) {
                    o->cpuPunchTimer[i ^ 1] = 0x240;
                }
            }
        } else if (!(o->cpuTimer & 0x4000)) {
            h = *(s16 *)((i << 1) + PTOI(s32, cfg)+ 4); // cfg->punchChance[i]

            if (*p7 > 0x1000) {
                h -= (h * (*p7 - 0x1000)) >> 14;
            }

            if (h > 0x100) {
                h = 0x100;
            }

            if ((Boxing_Rand_80111D38() & 0x1FF) < h) {
                o->cpuPunchTimer[i] = 0x240;
            }
        }
    }
}
