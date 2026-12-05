// game.c: the dance game object: create and destroy, init, the per-frame update with its demo and play phases, the
// level-up check, picking a pattern, cueing and scoring a step, the pom-pom direction distance, the step check and
// the debug overlay, 0x80105014-0x801065F4, Banana_GameCreate .. Banana_GameDrawDebug in address order. The end of one
// of the developers' original files, recovered from the link layout. MINI3's code is C++ built by a compiler that
// writes a file's string literals and const data first, then the vtables of the classes whose key function the file
// defines, then the functions, each jump table after its function (GCC 2.7.2's cc1plus and PsyQ 4.1's CC1PSX, tested
// on this machine), so inside one object no literal follows a vtable or a jump table and no vtable follows a jump
// table. This file's rodata: Banana_GameDrawDebug's format strings (D_801000DC_elapsedFmt .. D_80100164_sumFmt), then
// the game vtable D_80100174_gameVtable (its key function is Banana_GameDestroy, the class's only virtual function;
// Banana_GameCreate stores it), then Banana_GamePlay's jump table jtbl_80100184. The last function's strings lying
// before the second function's vtable make Banana_GameDestroy .. Banana_GameDrawDebug one object, and
// Banana_GameCreate shares the vtable. The end is proven: the next rodata item, the caption vtable
// D_80100198_captionVtable, follows that jump table, so it starts another object (caption.c), whose constructor
// Banana_CaptionCreate_801065F4 is the next function. Where the file begins is not proven: these strings follow the
// jump table of Banana_DancerArmInput_80103064 (jtbl_801000C8), so another object ends somewhere after that function,
// at one of the 14 function starts from Banana_DancerBounce_80103E5C to Banana_GameCreate, and MINI3's linker leaves
// no padding to show which; those functions keep their own files. The file name is ours, from the Banana_Game prefix;
// no string names it. Banana_GamePlay keeps its own inlined copy of the level-up check (check_level_up), written for
// its codegen. It builds in five parts, because no single setting of this build reproduces the whole file (all of it
// under PsyQ 4.1 -O2 -G8, the closest to the original compiler, does not rebuild: Banana_GamePlay changes size):
// Banana_GameDestroy, Banana_GamePickPattern, Banana_GameScoreStep, Banana_GameArmDirDistance and Banana_GameCheckStep
// use PsyQ 4.1 -O2 -G8, Banana_GameCheckLevelUp and Banana_GamePlay PsyQ 4.1 -O2 -G0, all with maspsx; the others GCC
// 2.8.1 -O2 -G0 with maspsx (the noreorder-epilogue variant; Banana_GameCueStep with sink-restores too), except
// Banana_GameResetPhase with GNU as (tools/data/compiler_assignments.json).
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Banana_DancerStepBounce_80102750
#include "ctx.h"
#include "banana.h"
#include "libc.h"

// Declared as taking 1 argument (the definition takes none): the shipped code in this file needs it.
void Banana_DancerStepBounce_80102750(BananaDancer *);

// The three level thresholds (D_80118CDC_levelThresholds).
typedef struct LevelThresholds {
    s16 v[3];
} LevelThresholds;

void Banana_GameResetPhase_80105268(BananaGame *o);
void Banana_GameDemo_80105378(BananaGame *o, BananaPad *pad, s32 disp);
void Banana_GamePlay_8010572C(BananaGame *obj, BananaPad *pad, s32 disp);
s32 Banana_GameCueStep_80105CDC(BananaGame *o);
void Banana_GameScoreStep_80105DC0(BananaGame *o);
u8 Banana_GameArmDirDistance_80105FE8(BananaGame *o, s32 i, s32 dir);
void Banana_GameCheckStep_80106090(BananaGame *o);
void Banana_GameDrawDebug_80106298(BananaGame *o, s32 disp);

// ---- Create, destroy and init --------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
LevelThresholds D_80118CDC_levelThresholds = { { 1550, 3100, 4650 } };
// The class's vtable, beside its key function (the destructor, the class's only virtual function).
BananaVtableSlot D_80100174_gameVtable[] = {
    { 0 }, { 0, 0, (void (*)(void *, s32))Banana_GameDestroy_801050A4 },
};
char D_801000DC_elapsedFmt[] = "ELAPSED:%3d";
char D_801000E8_loopFmt[] = "LOOP: %2d";
char D_801000F4_levelFmt[] = "LEVEL: %2d";
char D_80100100_phaseFmt[] = "PHASE: %2d";
char D_8010010C_spanFmt[] = "SPAN: %2d";
char D_80100118_timingFmt[] = "TIMING: %2d";
char D_80100124_leftMoveFmt[] = " LEFT MOVE: %2s";
char D_80100134_posFmt[] = "POS: %2s";
char D_80100140_rightMoveFmt[] = "RIGHT MOVE: %2s";
char D_80100150_pointLastFmt[] = "POINT LAST:  %3d";
char D_80100164_sumFmt[] = "SUM: %4d";
char D_80118CE4_okStr[] = "OK";
char D_80118CE8_ngStr[] = "NG";
u8 D_80116388_levelPatterns[][10] = {
    { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1 }, { 0, 0, 1, 1, 1, 2, 2, 2, 2, 2 }, { 0, 1, 1, 2, 2, 2, 3, 3, 3, 3 },
    { 1, 2, 2, 3, 3, 3, 3, 3, 3, 3 },
};
BananaDanceStep D_80115E68_patternSet0[][8] = {
    {
        { 2, 0, { { 0, 0, 10 }, { 0, 0, 10 } } }, { 2, 1, { { 0, 0, 10 }, { 0, 0, 10 } } },
        { 2, 2, { { 0, 0, 10 }, { 0, 0, 10 } } }, { 2, 3, { { 0, 0, 10 }, { 0, 0, 10 } } }, { 0 }, { 0 }, { 0 },
        { 0 },
    },
    {
        { 2, 0, { { 1, 1, 10 }, { 1, 1, 10 } } }, { 2, 0, { { 0, 1, 10 }, { 0, 1, 10 } } },
        { 2, 0, { { 7, 1, 10 }, { 3, 1, 10 } } }, { 2, 0, { { 0, 1, 10 }, { 0, 1, 10 } } }, { 0 }, { 0 }, { 0 },
        { 0 },
    },
    {
        { 2, 0, { { 1, 1, 10 }, { 5, 1, 10 } } }, { 2, 0, { { 5, 1, 10 }, { 1, 1, 10 } } },
        { 2, 0, { { 1, 1, 10 }, { 5, 1, 10 } } }, { 2, 0, { { 0, 1, 10 }, { 0, 1, 10 } } }, { 0 }, { 0 }, { 0 },
        { 0 },
    },
    {
        { 2, 0, { { 7, 1, 10 }, { 7, 1, 10 } } }, { 2, 0, { { 3, 1, 10 }, { 3, 1, 10 } } },
        { 2, 0, { { 7, 1, 10 }, { 7, 1, 10 } } }, { 2, 0, { { 0, 1, 10 }, { 0, 1, 10 } } }, { 0 }, { 0 }, { 0 },
        { 0 },
    },
    { { 0, 99, { 0 } }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 } },
};
BananaDanceStep D_80115FA8_patternSet1[][8] = {
    {
        { 2, 0, { { 8, 1, 10 }, { 4, 1, 10 } } }, { 2, 0, { { 4, 1, 10 }, { 8, 1, 10 } } },
        { 2, 0, { { 8, 1, 10 }, { 4, 1, 10 } } }, { 2, 0, { { 0, 1, 10 }, { 0, 1, 10 } } }, { 0 }, { 0 }, { 0 },
        { 0 },
    },
    {
        { 2, 0, { { 1, 1, 10 }, { 1, 1, 10 } } }, { 2, 0, { { 1, 0, 10 }, { 1, 3, 30 } } },
        { 2, 0, { { 1, 2, 30 }, { 1, 0, 10 } } }, { 2, 0, { { 0, 1, 10 }, { 0, 1, 10 } } }, { 0 }, { 0 }, { 0 },
        { 0 },
    },
    {
        { 2, 0, { { 6, 1, 10 }, { 4, 1, 10 } } }, { 2, 0, { { 0, 1, 10 }, { 0, 1, 10 } } },
        { 2, 0, { { 8, 1, 10 }, { 2, 1, 10 } } }, { 2, 0, { { 0, 1, 10 }, { 0, 1, 10 } } }, { 0 }, { 0 }, { 0 },
        { 0 },
    },
    {
        { 2, 0, { { 1, 1, 10 }, { 5, 1, 10 } } }, { 2, 0, { { 5, 2, 30 }, { 5, 0, 10 } } },
        { 2, 0, { { 5, 0, 10 }, { 1, 2, 30 } } }, { 2, 0, { { 0, 1, 10 }, { 0, 1, 10 } } }, { 0 }, { 0 }, { 0 },
        { 0 },
    },
    { { 0, 99, { 0 } }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 } },
};
BananaDanceStep D_801160E8_patternSet2[][8] = {
    {
        { 2, 0, { { 1, 1, 10 }, { 1, 1, 10 } } }, { 2, 0, { { 1, 3, 30 }, { 1, 2, 30 } } },
        { 2, 0, { { 1, 2, 30 }, { 1, 3, 30 } } }, { 2, 0, { { 0, 1, 10 }, { 0, 1, 10 } } }, { 0 }, { 0 }, { 0 },
        { 0 },
    },
    {
        { 2, 0, { { 7, 1, 10 }, { 3, 1, 10 } } }, { 2, 0, { { 5, 2, 30 }, { 1, 2, 30 } } },
        { 2, 0, { { 1, 3, 30 }, { 5, 3, 30 } } }, { 2, 3, { { 0, 1, 10 }, { 0, 1, 10 } } }, { 0 }, { 0 }, { 0 },
        { 0 },
    },
    {
        { 2, 0, { { 7, 1, 10 }, { 3, 1, 10 } } }, { 2, 0, { { 3, 2, 30 }, { 7, 3, 30 } } },
        { 2, 0, { { 1, 3, 30 }, { 1, 2, 30 } } }, { 2, 3, { { 0, 1, 10 }, { 0, 1, 10 } } }, { 0 }, { 0 }, { 0 },
        { 0 },
    },
    {
        { 2, 0, { { 1, 1, 10 }, { 1, 1, 10 } } }, { 2, 0, { { 1, 3, 30 }, { 1, 3, 30 } } },
        { 2, 0, { { 1, 2, 30 }, { 1, 2, 30 } } }, { 2, 3, { { 0, 1, 10 }, { 0, 1, 10 } } }, { 0 }, { 0 }, { 0 },
        { 0 },
    },
    { { 0, 99, { 0 } }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 } },
};
// Ends here: the 0x30 bytes after it hold 4, 4, 4, 4, 0xFF, 0, 0, 0 and Shift-JIS text (0x8260 ...); no name, pointer or relocation in any image reaches them.
BananaDanceStep D_80116228_patternSet3[][8] = {
    {
        { 1, 0, { { 1, 1, 10 }, { 5, 1, 10 } } }, { 1, 0, { { 5, 1, 10 }, { 1, 1, 10 } } },
        { 1, 0, { { 1, 1, 10 }, { 5, 1, 10 } } }, { 1, 0, { { 5, 1, 10 }, { 1, 1, 10 } } },
        { 1, 0, { { 1, 1, 10 }, { 5, 1, 10 } } }, { 1, 0, { { 5, 1, 10 }, { 1, 1, 10 } } },
        { 1, 0, { { 1, 1, 10 }, { 5, 1, 10 } } }, { 1, 0, { { 0, 1, 10 }, { 0, 1, 10 } } },
    },
    {
        { 2, 3, { { 8, 1, 10 }, { 2, 1, 10 } } }, { 2, 3, { { 8, 0, 10 }, { 2, 0, 10 } } },
        { 2, 3, { { 8, 0, 10 }, { 2, 0, 10 } } }, { 2, 3, { { 0, 1, 10 }, { 0, 1, 10 } } }, { 0 }, { 0 }, { 0 },
        { 0 },
    },
    {
        { 2, 0, { { 7, 1, 10 }, { 3, 1, 10 } } }, { 1, 0, { { 6, 2, 10 }, { 2, 2, 10 } } },
        { 1, 0, { { 8, 3, 10 }, { 4, 3, 10 } } }, { 1, 0, { { 6, 2, 10 }, { 2, 2, 10 } } },
        { 1, 0, { { 8, 3, 10 }, { 4, 3, 10 } } }, { 1, 0, { { 7, 2, 10 }, { 3, 2, 10 } } },
        { 1, 0, { { 0, 1, 10 }, { 0, 1, 10 } } }, { 0 },
    },
    { { 0, 99, { 0 } }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 } },
};
u8 D_80116358_captionText[] = {
    2, 3, 4, 5, 255, 0, 0, 0, 0, 130, 80, 129, 64, 130, 81, 130, 81, 129, 64, 130, 82, 130, 82, 130, 82, 129, 64,
    130, 83, 130, 83, 130, 83, 130, 83, 129, 64, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
s8 D_801163B0_posePenalty[] = { 0, 1, 10, 20, 30, 20, 10, 1, 0, 0, 0, 0 };
s8 D_801163BC_turnPenalty[] = { 0, 1, 10, 20, 30, 30, 50, 50, 0, 0, 0, 0 };

BananaGame *Banana_GameCreate_80105014(BananaGame *obj) {
    BananaDancer *p;
    s32 i;
    obj->hi.vtable = D_80100174_gameVtable;
    Banana_BgCreate_80101E34(&obj->bg);
    p = obj->dancers;

    for (i = 1; i != -1; i--) {
        Banana_DancerCreate_801022EC(p);
        p++;
    }

    Banana_DancerCreate_801022EC(&obj->dancers[2]);
    Banana_DebugTextCreate_8010709C(&obj->debugText);
    Banana_CaptionCreate_801065F4((BananaCaption *)obj->caption);
    return obj;
}

void Banana_GameDestroy_801050A4(BananaGame *obj, s32 flags) {
    BananaDancer *p;
    BananaDancer *base;

    obj->hi.vtable = D_80100174_gameVtable;
    Banana_CaptionDestroy_80106610((BananaCaption *)obj->caption, 2);
    Banana_DebugTextDestroy_801070B0(&obj->debugText, 2);
    Banana_DancerDestroy_80102300(&obj->dancers[2], 2);
    base = obj->dancers;
    if (base != 0) {
        p = base + 2;
        if (base != p) {
            BananaDancer *b = base;
            do {
                p--;
                p->vtable[1].fn((u8 *)p + p->vtable[1].delta, 2);
            } while (b != p);
        }
    }

    Banana_BgDestroy_80101E48(&obj->bg, 2);

    if (flags & 1) {
        __builtin_delete(obj);
    }
}

void Banana_GameInit_80105184(BananaGame *obj) {
    BananaGameHi *h = &obj->hi;
    h->debugOn = 1;
    h->elapsed = 0;
    h->loop.s = 0;
    h->beatTimer = 0;
    h->span = 0;
    h->stepIndex = 0;
    h->span = 0;
    h->sum = 0;
    h->pointLast = 0;
    h->pattern = 0;
    h->level = 0;
    Banana_GameResetPhase_80105268(obj);
    Banana_BgInit_80101E7C(&obj->bg);
    Banana_DancerInit_80102334(&obj->dancers[0], 0x14, 0x54);
    Banana_DancerInit_80102334(&obj->dancers[1], 0xF0, 0x54);
    Banana_DancerInit_80102334(&obj->dancers[2], 0x84, 0x5E);
    Banana_DebugTextInit_801070E4(&obj->debugText, 0x280, 0, 0x300, 0x1F0);
    Banana_CaptionInit_80106648((BananaCaption *)obj->caption, 0xA, 0xD2, 0x2C0, 0);
    h->state = BANANA_GAME_PLAY;
    h->subState = 0;
}

void Banana_GameResetPhase_80105268(BananaGame *o) {
    o->hi.phase = 4;
}

// ---- The update: demo and play -------------------------------------------

void Banana_GameUpdate_8010527C(BananaGame *o, BananaPad *pad, s32 disp) {
    switch (o->hi.state) {
    case BANANA_GAME_DEMO:
        Banana_GameDemo_80105378(o, pad, disp);
        break;
    case BANANA_GAME_PLAY:
        Banana_GamePlay_8010572C(o, pad, disp);
        break;
    case 2:
        break;
    }
}

void Banana_DancersSetRandomMove_801052D4(BananaGame *o) {
    Banana_DancerSetMove_80104234(&o->dancers[0], rand() % 4);
    Banana_DancerSetMove_80104234(&o->dancers[1], rand() % 4);
    Banana_DancerSetMove_80104234(&o->dancers[2], rand() % 4);
}

void Banana_GameDemo_80105378(BananaGame *o, BananaPad *pad, s32 disp) {
    if (pad->held[0] & PAD_START) {
        o->hi.state = BANANA_GAME_PLAY;
        o->hi.subState = 0;
        Banana_DancerReset_801026C0(&o->dancers[0]);
        Banana_DancerReset_801026C0(&o->dancers[1]);
        Banana_DancerReset_801026C0(&o->dancers[2]);
    }

    if (--o->hi.beatTimer < 0) {
        o->hi.beatTimer = 0x30;
        Banana_DancerSetMove_80104234(&o->dancers[0], rand() % 4);
        Banana_DancerSetMove_80104234(&o->dancers[1], rand() % 4);
        Banana_DancerSetMove_80104234(&o->dancers[2], rand() % 4);
    }

    Banana_DancerStepBounce_80102750(&o->dancers[0]);
    Banana_DancerAnimate_801042A8(&o->dancers[0]);
    Banana_DancerAnimate_801042A8(&o->dancers[1]);
    Banana_DancerAnimate_801042A8(&o->dancers[2]);
    Banana_DancerDraw_80102BCC(&o->dancers[0], (BananaDisp *)disp);
    Banana_DancerDraw_80102BCC(&o->dancers[1], (BananaDisp *)disp);
    Banana_DancerDraw_80102BCC(&o->dancers[2], (BananaDisp *)disp);
    Banana_BgDraw_80102268(&o->bg, (BananaDisp *)disp);
}

void Banana_GameCheckLevelUp_80105504(BananaGame *o) {
    BananaGameHi *h = &o->hi;
    LevelThresholds t = D_80118CDC_levelThresholds;
    s16 (*v)[3] = &t.v;

    if (h->level >= 3) { h->loop.u++; h->level = 0; h->sum = 0; }
    else if ((*v)[h->level] < h->sum) { h->level++; }
}

void Banana_GamePickPattern_80105590(BananaGame *o) {
    s32 r;
    s32 k;
    BananaGameHi *h;

    r = rand() % 10;
    h = &o->hi;
    switch ((D_80116388_levelPatterns[h->level])[r]) {
    case 0:
        r = rand();
        k = r % 4;
        h->pattern = D_80115E68_patternSet0[k];
        break;
    case 1:
        r = rand();
        k = r % 4;
        h->pattern = D_80115FA8_patternSet1[k];
        break;
    case 2:
        r = rand();
        k = r % 4;
        h->pattern = D_801160E8_patternSet2[k];
        break;
    case 3:
        k = rand() % 3;
        h->pattern = D_80116228_patternSet3[k];
        break;
    }
}

// Banana_GameCheckLevelUp_80105504 as Banana_GamePlay inlines it.
static inline void check_level_up(BananaGame *o) {
    LevelThresholds t;
    BananaGameHi *h;
    t = D_80118CDC_levelThresholds;
    h = &o->hi;
    if (h->level >= 3) {
        h->loop.s++;
        h->level = 0;
        h->sum = 0;
    } else if (t.v[h->level] < h->sum) {
        h->level++;
    }
}

#define H (&obj->hi)

void Banana_GamePlay_8010572C(BananaGame *obj, BananaPad *pad, s32 disp) {

    if (pad->held[0] & PAD_SELECT) {
        H->state = BANANA_GAME_DEMO;
        Banana_DancerReset_801026C0(&obj->dancers[0]);
        Banana_DancerReset_801026C0(&obj->dancers[1]);
        Banana_DancerReset_801026C0(&obj->dancers[2]);
    }

    if (pad->held[0] & PAD_TRIANGLE) {
        H->debugOn = H->debugOn == 0;
    }

    switch (H->subState) {
    case 0:
    case BANANA_PLAY_PICK_PATTERN:
        if (--H->phase <= 0) {
            check_level_up(obj);
            H->phase = 4;
        }

        Banana_GamePickPattern_80105590(obj);
        Banana_CaptionSetText_801069D8((BananaCaption *)obj->caption, (s8 *)D_80116358_captionText);
        H->stepIndex = 0;
        H->span = 0;
        H->beatTimer = 0x30;
        H->timing = Banana_GameCueStep_80105CDC(obj);
        {
        s32 k = H->pattern[H->stepIndex].move;
        Banana_DancerSetMove_80104234(&obj->dancers[0], k);
        Banana_DancerSetMove_80104234(&obj->dancers[1], k);
        }

        Banana_DancerAnimate_801042A8(&obj->dancers[0]);
        Banana_DancerAnimate_801042A8(&obj->dancers[1]);
        Banana_DancerControl_80102C50(&obj->dancers[2], pad);
        H->subState = BANANA_PLAY_SHOW_STEPS;
        H->elapsed++;
        break;
    case BANANA_PLAY_SHOW_STEPS:
        if (--H->beatTimer <= 0) {
            H->beatTimer = 0x30;
        }

        if (--H->timing <= 0) {
            H->span += H->pattern[H->stepIndex].len;
            if (H->span >= 8) {
                Banana_DancerSetMove_80104234(&obj->dancers[0], 0);
                Banana_DancerSetMove_80104234(&obj->dancers[1], 0);
                Banana_DancerClearArmStates_8010269C(&obj->dancers[2]);
                H->subState = BANANA_PLAY_START_TURN;
            } else {
                H->stepIndex++;
                H->timing = Banana_GameCueStep_80105CDC(obj);
                {
                s32 k2 = H->pattern[H->stepIndex].move;
                Banana_DancerSetMove_80104234(&obj->dancers[0], k2);
                Banana_DancerSetMove_80104234(&obj->dancers[1], k2);
                }
            }
        }

        Banana_DancerSetBounce_8010278C(PTOI(s32, &obj->dancers[0]), 0x30 - H->beatTimer);
        Banana_DancerAnimate_801042A8(&obj->dancers[0]);
        Banana_DancerAnimate_801042A8(&obj->dancers[1]);
        Banana_DancerControl_80102C50(&obj->dancers[2], pad);
        Banana_CaptionUpdate_80106BC8((BananaCaption *)obj->caption);
        break;
    case BANANA_PLAY_START_TURN:
        Banana_CaptionSetMode_80106BA0((BananaCaption *)obj->caption, 1);
        H->stepIndex = 0;
        H->beatTimer = 0x30;
        H->match[1] = 0;
        H->match[0] = 0;
        H->matchDone[1] = 0;
        H->matchDone[0] = 0;
        H->moveDone = 0;
        H->span = 0;
        H->timing = H->pattern[H->stepIndex].len * 24;
        H->subState = BANANA_PLAY_PLAYER_TURN;
        Banana_DancerAnimate_801042A8(&obj->dancers[0]);
        Banana_DancerAnimate_801042A8(&obj->dancers[1]);
        Banana_DancerControl_80102C50(&obj->dancers[2], pad);
        break;
    case BANANA_PLAY_PLAYER_TURN:
        if (--H->beatTimer <= 0) {
            H->beatTimer = 0x30;
        }

        if (--H->timing <= 0) {
            Banana_GameScoreStep_80105DC0(obj);
            H->match[1] = 0;
            H->match[0] = 0;
            H->matchDone[1] = 0;
            H->matchDone[0] = 0;
            H->moveDone = 0;
            H->sum += H->pointLast;
            H->span += H->pattern[H->stepIndex].len;
            if (H->span >= 8) {
                Banana_DancerClearArmStates_8010269C(&obj->dancers[2]);
                H->subState = BANANA_PLAY_PICK_PATTERN;
            } else {
                H->stepIndex++;
                H->timing = H->pattern[H->stepIndex].len * 24;
            }
        }

        Banana_DancerSetBounce_8010278C(PTOI(s32, &obj->dancers[0]), 0x30 - H->beatTimer);
        Banana_DancerAnimate_801042A8(&obj->dancers[0]);
        Banana_DancerAnimate_801042A8(&obj->dancers[1]);
        Banana_DancerControl_80102C50(&obj->dancers[2], pad);
        Banana_CaptionUpdate_80106BC8((BananaCaption *)obj->caption);
        Banana_GameCheckStep_80106090(obj);
        break;
    }

    if (H->debugOn) {
        Banana_GameDrawDebug_80106298(obj, disp);
    }

    Banana_DancerDraw_80102BCC(&obj->dancers[0], (BananaDisp *)disp);
    Banana_DancerDraw_80102BCC(&obj->dancers[1], (BananaDisp *)disp);
    Banana_DancerDraw_80102BCC(&obj->dancers[2], (BananaDisp *)disp);

    if (H->debugOn) {
        Banana_DebugTextDraw_8010754C(&obj->debugText, (BananaDisp *)disp);
    }

    Banana_CaptionDraw_80106CC8((BananaCaption *)obj->caption, (BananaDisp *)disp);
    Banana_BgDraw_80102268(&obj->bg, (BananaDisp *)disp);
}

// ---- Steps: cue, score and check -----------------------------------------

s32 Banana_GameCueStep_80105CDC(BananaGame *o) {
    s32 i;

    for (i = 0; i < 2; i++) {
        Banana_DancerSetArms_80104390(&o->dancers[i],
                      o->hi.pattern[o->hi.stepIndex].arm[0].dst, o->hi.pattern[o->hi.stepIndex].arm[0].mode, o->hi.pattern[o->hi.stepIndex].arm[0].dur,
                      o->hi.pattern[o->hi.stepIndex].arm[1].dst, o->hi.pattern[o->hi.stepIndex].arm[1].mode, o->hi.pattern[o->hi.stepIndex].arm[1].dur);
    }

    return o->hi.pattern[o->hi.stepIndex].len * 24;
}

void Banana_GameScoreStep_80105DC0(BananaGame *o) {
    s32 i;

    o->hi.pointLast = 100;

    if (o->hi.pattern[o->hi.stepIndex].move != 0 && o->hi.moveDone == 0) {
        o->hi.pointLast = 80;
    }

    for (i = 0; i < 2; i++) {
        if (o->hi.matchDone[i] != 0) {
            continue;
        }

        switch (o->hi.pattern[o->hi.stepIndex].arm[i].mode) {
        case BANANA_STEP_ARM_HOLD:
            if (o->hi.match[i] & 3) {
                break;
            }

            // goto penalty / c3: cases share the penalty tails; copying them into each case changes the code; needed for the byte match
            goto penalty;
        case BANANA_STEP_ARM_MOVE:
            if (!(o->hi.match[i] & BANANA_MATCH_MOVE) || o->hi.pattern[o->hi.stepIndex].arm[i].dst == 0) {
                goto penalty;
            }

            o->hi.pointLast -= D_801163B0_posePenalty[Banana_GameArmDirDistance_80105FE8(o, i, 1)];
            break;
        case BANANA_STEP_ARM_TURN_CCW:
            if (!(o->hi.match[i] & BANANA_MATCH_MOVE)) {
                goto penalty;
            }

            o->hi.pointLast -= D_801163BC_turnPenalty[Banana_GameArmDirDistance_80105FE8(o, i, -1)];
            break;
        case BANANA_STEP_ARM_TURN_CW:
            if (o->hi.match[i] & BANANA_MATCH_MOVE) {
                goto c3;
            }

        penalty:
            o->hi.pointLast -= 50;
            break;
        c3:
            o->hi.pointLast -= D_801163BC_turnPenalty[Banana_GameArmDirDistance_80105FE8(o, i, 1)];
            break;
        }
    }

    if (o->hi.pointLast < 0) {
        o->hi.pointLast = 0;
    }
}

u8 Banana_GameArmDirDistance_80105FE8(BananaGame *o, s32 i, s32 dir) {
    u8 n = 0;
    s8 target = (s8)o->hi.pattern[o->hi.stepIndex].arm[i].dst; // the bytes read the direction as a signed byte here
    s8 cur = o->dancers[2].input[i].dir;

    while (cur != target) {
        cur += dir;
        n++;

        if (dir < 0) {
            if (cur <= 0) cur = 8;
        } else {
            if (cur >= 9) cur = 1;
        }

        if (n >= 8) break;
    }

    return n;
}

void Banana_GameCheckStep_80106090(BananaGame *o) {
    s32 i;
    BananaArmInput *e;
    BananaArmInput *e2;
    BananaDancer *s;
    u8 y = o->hi.pattern[o->hi.stepIndex].move;

    if (o->hi.moveDone == 0) {
        switch (o->dancers[2].move) {
        case BANANA_MOVE_LIFT_FOOT0:
            if (y == 1) {
                o->hi.moveDone = 1;
            }
            break;
        case BANANA_MOVE_LIFT_FOOT1:
            if (y == o->dancers[2].move) {
                o->hi.moveDone = 1;
            }
            break;
        case BANANA_MOVE_JUMP:
            if (y == o->dancers[2].move) {
                o->hi.moveDone = 1;
            }
            break;
        }
    }

    for (i = 0; ({ s32 t = i; t < 2; }); i++) {
        if (o->hi.matchDone[i] == 1) {
            continue;
        }

        o->hi.match[i] = 0;
        s = &o->dancers[2];
        e = &s->input[i];
        e2 = e;

        if (e->dir == o->hi.pattern[o->hi.stepIndex].arm[i].dst) {
            o->hi.match[i] = BANANA_MATCH_POS;
        }

        if (e->state == BANANA_ARM_INPUT_SHAKE) {
            o->hi.match[i] |= 2;
        }

        switch (e2->prev) {
        case BANANA_ARM_INPUT_SHAKE:
            break;
        case BANANA_ARM_INPUT_TURN_CCW:
            if (o->hi.pattern[o->hi.stepIndex].arm[i].mode == BANANA_STEP_ARM_TURN_CCW) {
                o->hi.match[i] |= BANANA_MATCH_MOVE;
            }
            break;
        case BANANA_ARM_INPUT_TURN_CW:
            if (o->hi.pattern[o->hi.stepIndex].arm[i].mode == BANANA_STEP_ARM_TURN_CW) {
                o->hi.match[i] |= BANANA_MATCH_MOVE;
            }
            break;
        case BANANA_ARM_INPUT_MOVE:
            if (o->hi.pattern[o->hi.stepIndex].arm[i].mode == BANANA_STEP_ARM_MOVE) {
                o->hi.match[i] |= BANANA_MATCH_MOVE;
            }
            break;
        }

        if (o->hi.match[i] == 7) {
            o->hi.matchDone[i] = 1;
        }
    }
}

// ---- Debug overlay -------------------------------------------------------

void Banana_GameDrawDebug_80106298(BananaGame *o, s32 disp) {
    char buf[32];

    sprintf(buf, D_801000DC_elapsedFmt, o->hi.elapsed);
    Banana_DebugTextPrint_80107338(&o->debugText, (BananaDisp *)disp, 8, 2, (u8 *)buf, 0);
    sprintf(buf, D_801000E8_loopFmt, o->hi.loop.s + 1);
    Banana_DebugTextPrint_80107338(&o->debugText, (BananaDisp *)disp, 11, 3, (u8 *)buf, 0);
    sprintf(buf, D_801000F4_levelFmt, o->hi.level + 1);
    Banana_DebugTextPrint_80107338(&o->debugText, (BananaDisp *)disp, 10, 4, (u8 *)buf, 0);
    sprintf(buf, D_80100100_phaseFmt, 5 - o->hi.phase);
    Banana_DebugTextPrint_80107338(&o->debugText, (BananaDisp *)disp, 10, 5, (u8 *)buf, 0);
    sprintf(buf, D_8010010C_spanFmt, o->hi.span);
    Banana_DebugTextPrint_80107338(&o->debugText, (BananaDisp *)disp, 11, 6, (u8 *)buf, 0);
    sprintf(buf, D_80100118_timingFmt, o->hi.timing);
    Banana_DebugTextPrint_80107338(&o->debugText, (BananaDisp *)disp, 9, 7, (u8 *)buf, 0);
    sprintf(buf, D_80100124_leftMoveFmt, (o->hi.match[0] & BANANA_MATCH_MOVE) ? D_80118CE4_okStr : D_80118CE8_ngStr);
    Banana_DebugTextPrint_80107338(&o->debugText, (BananaDisp *)disp, 22, 2, (u8 *)buf, 0);
    sprintf(buf, D_80100134_posFmt, (o->hi.match[0] & BANANA_MATCH_POS) ? D_80118CE4_okStr : D_80118CE8_ngStr);
    Banana_DebugTextPrint_80107338(&o->debugText, (BananaDisp *)disp, 29, 3, (u8 *)buf, 0);
    sprintf(buf, D_80100140_rightMoveFmt, (o->hi.match[1] & BANANA_MATCH_MOVE) ? D_80118CE4_okStr : D_80118CE8_ngStr);
    Banana_DebugTextPrint_80107338(&o->debugText, (BananaDisp *)disp, 22, 4, (u8 *)buf, 0);
    sprintf(buf, D_80100134_posFmt, (o->hi.match[1] & BANANA_MATCH_POS) ? D_80118CE4_okStr : D_80118CE8_ngStr);
    Banana_DebugTextPrint_80107338(&o->debugText, (BananaDisp *)disp, 29, 5, (u8 *)buf, 0);
    sprintf(buf, D_80100150_pointLastFmt, o->hi.pointLast);
    Banana_DebugTextPrint_80107338(&o->debugText, (BananaDisp *)disp, 22, 7, (u8 *)buf, 0);
    sprintf(buf, D_80100164_sumFmt, o->hi.sum);
    Banana_DebugTextPrint_80107338(&o->debugText, (BananaDisp *)disp, 29, 8, (u8 *)buf, 0);
}
