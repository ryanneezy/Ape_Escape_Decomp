// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Ski_GetTerrainHeight_80117324
#define DECLARES_D_80140472_courseNodeCount
#define DECLARES_D_801404DE_hasReplay
#include "ctx.h"
#include "skiracer.h"
#include "ski.h"

// Declared as taking px and pz as s32 (the definition takes them as s16): the shipped code in this file needs it.
s32 Ski_GetTerrainHeight_80117324(s32 px, s32 pz);

// Declared as `s16 D_80140472_courseNodeCount __attribute__((section(".data")))` (ski.h declares `u16
// D_80140472_courseNodeCount`): the shipped code in this file needs it.
extern s16 D_80140472_courseNodeCount __attribute__((section(".data")));

// Declared as `s16 D_801404DE_hasReplay __attribute__((section(".data")))` (ski.h declares `s16 D_801404DE_hasReplay`):
// the shipped code in this file needs it.
extern s16 D_801404DE_hasReplay __attribute__((section(".data")));

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u8 D_8016F7C8_racerPoseBufs[5][0x58];

// Data other files use too (declared in their headers), defined in the file that owns it.
s16 D_801403D6_replayLength = 0;
s16 D_801403E4_replayFrame = 0;

void Ski_InitRacers_80111CC4(void) {
    s16 last;
    s16 i;
    s16 r;
    s16 j;
    s16 nx;
    SkiRacer *p;
    SkiCourseNode *n;

    last = 0;
    {
        s32 next;
        next = D_801404A8_courseNodes[0].next;
        i = next;

        while (next != 0) {
            s32 t = D_801404A8_courseNodes[i].next;
            last = i;
            i = t;
            next = t;
        }
    }

    Ski_AssignLoopSounds_80112214();
    Ski_InitModels_8010F10C();

    for (i = 0; i < 5; i++) {
        p = &D_80141E30_racers[i];
        Ski_ResetRacer_80111B78(p, i);

        if (!(D_801403F8_raceFlags & SKI_RACE_MATCH_RACE)) {
            #ifdef APE_NATIVE
            D_80173D88_racerPoses[i] = (void *)(uintptr_t)psx_scratchpad;
            #else
            D_80173D88_racerPoses[i] = (void *)0x1F800000;
            #endif

            if (D_801403B6_sameCharMode == 0) {
                if (i) p->character = i; else p->character = i;
            } else {
                p->character = D_80140380_player1Char;
            }
        } else {
            D_80173D88_racerPoses[i] = D_8016F7C8_racerPoseBufs[i];
            p->character = i;

            if (i == D_80179D58_gridOrder[0]) {
                p->character = D_80140380_player1Char;
            }

            if (i == D_80179D58_gridOrder[1]) {
                p->character = D_801403A0_player2Char;
            }
        }

        if ((D_801403F8_raceFlags & (SKI_RACE_TIME_TRIAL | SKI_RACE_MATCH_RACE)) != SKI_RACE_TIME_TRIAL || D_80140380_player1Char == i) {
            j = 0;

            if (!(D_801403F8_raceFlags & SKI_RACE_TIME_TRIAL)) {
                for (j = 0; j < 5; j++) {
                    if (D_80179D58_gridOrder[j] == i) {
                        break;
                    }
                }
            }

            if (j < 5) {
                p->x = D_80173DD0_gridX[j] << 10;
                p->z = D_80173DF0_gridZ[j] << 10;
                p->ySpring = p->y = D_80173DE0_gridY[j] << 8;
                p->heading = D_80173DC0_gridAngle[j] << 6;
                p->cpuNode = last;
            }
        } else {
            do {
                r = (Ski_Rand_8011EF80() & 0xFFF) % D_80140472_courseNodeCount;

                for (j = 0; j < i; j++) {
                    if (D_80141E30_racers[j].cpuNode == D_801404A8_courseNodes[r].next) {
                        break;
                    }
                }
            } while ((D_801404A8_courseNodes[r].flags & SKI_NODE_KIND_MASK) == SKI_NODE_LINK || j != i || r == 0);

            n = &D_801404A8_courseNodes[r];
            nx = n->next;
            p->x = (n->x + n->w / 2) << 10;
            p->z = (n->z + n->d / 2) << 10;
            p->y = Ski_GetTerrainHeight_80117324(p->x >> 10, p->z >> 10) >> 2;
            p->ySpring = p->y;
            p->heading = (0x800 - Ski_Atan2_8011DD7C((D_801404A8_courseNodes[nx].x + D_801404A8_courseNodes[nx].w / 2) - (D_801404A8_courseNodes[r].x + D_801404A8_courseNodes[r].w / 2), (D_801404A8_courseNodes[nx].z + D_801404A8_courseNodes[nx].d / 2) - (D_801404A8_courseNodes[r].z + D_801404A8_courseNodes[r].d / 2))) << 6;
            p->cpuNode = nx;
        }
    }

    for (i = D_80140378_racerCount; i < 5; i++) {
        D_80141E30_racers[D_80179D58_gridOrder[i]].lap = -2;
    }

    D_801403E4_replayFrame = 0;

    if (D_801404DE_hasReplay == 0) {
        D_801403D6_replayLength = 0;
    }

    Ski_InitCpuThinkOrder_8010E91C();
}
