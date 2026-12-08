// monkey.c: the monkeys: state and animation helpers, the voice queue, shots and throws, the vector helpers, the
// route nodes, the action starts, attack picks and decisions, routing, effects, hits and drawing, room setup and
// spawning, goal and node selection, speed and turning, the action handlers (MonkeyAct_*), sight and the goal field,
// node arrival, the per-monkey think and the per-frame driver, 0x80032E50-0x80043074, Monkey_Rand .. Monkeys_Update
// in address order. One of the developers' original files, recovered from the link layout: nop padding closes its
// text on both sides (2 words after room_enter.c's Player_WarpToEntrance_80032D58, 3 before debug_mon.c's
// DebugMenu_SetupMonCount_80043080); its rodata starts on a 16-byte boundary with D_800A49E0_strVoiceFull, after 12
// bytes of padding behind room_enter.c's last string, and its data starts on a 16-byte boundary with
// D_800AEA20_monkeyActionInfo, after 8 bytes of padding. Inside, the rodata, data and small data the functions use
// interleave across every 16-byte-aligned start from Monkey_SpawnEnemyShot on; the 30 functions before it
// (Monkey_Rand .. Monkey_IsHitReacting) read only data that later functions read too, which tests nothing, and nothing
// marks a boundary at any of the 9 aligned starts among them (0x80033020, 0x800331D0, 0x80033240, 0x800335F0, 0x80033960, 0x80033B30, 0x80033C00,
// 0x80033C20, 0x80033CA0). func_80036B98 at 0x80036B98 stays its own file: a frozen legacy source,
// tools/data/legacy_asm.json. It builds in two parts, one per assembler, because no single setting of this build
// reproduces the whole file: Monkey_PlanTurn and Monkey_Think need MASPSX (the ASPSX 2.79 assembler, with its divide
// expansion), every other function GNU as; both parts use GCC 2.8.1 -O2 -G0 -mhard-float, the whole file's setting.
// The file name is ours, from the Monkey_ prefix; no string names it.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Anim_SampleTable_80014E54
#define DECLARES_Collision_GetShape_800721D0
#define DECLARES_Mechanism_GetInfo_8005B7DC
#define DECLARES_Zako_GetStatusBySpawn_80052C6C
#define DECLARES_VectorNormalSS
#define DECLARES_ApplyMatrixSV
#define DECLARES_RotTransPers
#define DECLARES_D_800EC2C4_playerPosX
#define DECLARES_D_800F4810_poseMat1
#include "ctx.h"
#include "monkey.h"
#include "game.h"
#include "gadget.h"
#include "zako.h"
#include "roomobj.h"
#include "player.h"
#include "effect.h"
#include "collision.h"
#include "sound.h"
#include "matrix.h"
#include "roommodel.h"
#include "mem.h"
#include "debug.h"
#include "libc.h"
#include "libgte.h"
#include "libetc.h"
#include "camera.h"
#include "pad.h"
#ifdef APE_NATIVE
#include "ws_cull.h"
#endif

// Declared as taking no arguments (the definition takes 1): the shipped code in this file needs it.
#ifdef APE_NATIVE
void Anim_SampleTable_80014E54(void *);
#else
void Anim_SampleTable_80014E54(void);
#endif

// Declared as taking id as s32 (the definition takes s16): the shipped code in this file needs it.
CollisionShape *Collision_GetShape_800721D0(s32 id);

// Declared as taking idx as s32 (the definition takes s16): the shipped code in this file needs it.
s32 Mechanism_GetInfo_8005B7DC(s32 idx, Mechanism *out);

// Declared as returning s32 (the definition returns u16): the shipped code in this file needs it.
s32 Zako_GetStatusBySpawn_80052C6C(s16 spawn);

// Declared as returning s32 and taking v0 as void * and v1 as void * (Sony's declaration in libgte.h: s32
// VectorNormalSS(SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern s32 VectorNormalSS(void *, void *);

// Declared as returning void and taking m as void *, v0 as void * and v1 as void * (Sony's declaration in libgte.h:
// SVECTOR *ApplyMatrixSV(MATRIX *m, SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern void ApplyMatrixSV(void *, void *, void *);

#ifndef APE_NATIVE
// Declared as `VECTOR D_800EC2C4_playerPosX` (player.h declares `s32 D_800EC2C4_playerPosX`): the shipped code in this
// file needs it.
extern VECTOR D_800EC2C4_playerPosX;
#endif

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) < (b) ? (b) : (a))
#define ABS(x) abs(x)
#define FLAG3(st) ((D_800AEA20_monkeyActionInfo[st].flags >> 3) & 1)

// The room's monkey data header (D_800B4DD4_monkeyHeader = D_800EC410_game.monkeyData); the MON PRM sets start at +0x2A.
typedef struct MonkeyHeader {
    s32 unk0;                           // must be 0x11, otherwise the room gets no monkeys (D_800B4DB4_noMonkeyData = 1)
    s32 routesOfs;                      // offset of the route block (D_800B4DCC_monkeyRoutes) from the data start
    s32 lod0Ofs;                        // offset of the LOD 0 monkey model (Game.monkeyLods[0])
    s32 lod1Ofs;                        // offset of the LOD 1 monkey model (Game.monkeyLods[1])
    s32 lod2Ofs;                        // offset of the LOD 2 monkey model (Game.monkeyLods[2])
    s32 lod3Ofs;                        // offset of the LOD 3 monkey model (Game.monkeyLods[3])
    s32 animTableAOfs;                  // 0x18 offset of the bank-A animTable ({start,end} per anim id; with Game.monkeyAnimA)
    s32 animTableBOfs;                  // 0x1C offset of the bank-B animTable (node animations, actions 0x32-0x34; with Game.monkeyAnimB)
    s32 animAOfs;                       // 0x20 offset of animation bank A (Game.monkeyAnimA)
    s32 animBOfs;                       // 0x24 offset of animation bank B (Game.monkeyAnimB)
    s16 aliveMonkeys;                   // 0x28 seeds D_800AEC46_aliveMonkeys (debug row "alive monkeys :", the near-set size); >= 5 prints "Error!!! Too many monkeys in one area. Max is %d" and 4 is used
    MonParams params[0];                // 0x2A the monkeys' parameters (D_800B4DB0_monParams) follow the header
} MonkeyHeader;

// The room's route block (D_800B4DCC_monkeyRoutes = monkey data + MonkeyHeader.routesOfs).
typedef struct MonkeyRoutes {
    u8 pad0[2];
    s16 linksOfs;                       // offset of the node link lists; the node table runs from +0x488 up to it
    u16 edgeCount;                      // edges in the edge table
    s16 edgesOfs;                       // offset of the edge table (D_800B4DDC_monkeyEdges)
    s16 startNodes[8][8];               // [monkey][8] candidate start nodes, -1 terminated; the number of non-empty rows is the room's monkey count
    s16 goalNodes[8][8][8];             // [monkey][goal group][8] goal-node candidates, -1 terminated
} MonkeyRoutes;

// An entry of the edge table (D_800B4DDC_monkeyEdges, D_800B4DE0_monkeyEdgeCount of them).
typedef struct MonkeyEdge {
    s16 minNode;                        // lower node index of the edge (table sorted by it)
    s16 maxNode;                        // higher node index of the edge
    s32 flags;                          // edge flags (copied to Monkey.edgeFlags; MONKEY_EDGE_* in include/monkey.h)
    s32 param;                          // edge parameter (Monkey_FindEdge out-arg: fly radius, hidden-move length, ...)
} MonkeyEdge;

// What Mechanism_GetInfo_8005B7DC reports about a mechanism.
typedef struct MechanismInfo {
    s16 type;
    s16 value;
} MechanismInfo;

// An entry of the voice queue D_800E6840_monkeyVoiceQueue[16].
typedef struct MonkeyVoice {
    s32 sound;                          // sound id passed to Sound_PlaySEAt
    s16 delay;                          // frames until the sound plays (counts down; < 0 = slot free)
    s16 unk6;
    s32 x;                              // position the sound plays at (the monkey posX when queued)
    s32 y;                              // 0xC position (monkey posY when queued)
    s32 z;                              // 0x10 position (monkey posZ when queued)
} MonkeyVoice;

// The chase target D_800B4DB8_monkeyTarget: the player (D_800EC2A0_player) or the RC car, which share this header.
typedef struct MonkeyTarget {
    u8 pad0[0x24];
    s32 posX;                           // 0x24 target posX (Player/RCCar posX)
    s32 posY;                           // 0x28 target posY (Player/RCCar posY)
    s32 posZ;                           // 0x2C target posZ (Player/RCCar posZ)
    u8 pad30[0x40];
    u32 stateFlags;                     // 0x70 Player.stateFlags when the target is the player (with the RC car as target this reads RCCar.active); the low nibble indexes MonParams.sight[]
} MonkeyTarget;

// The chase target read by the low halves of its position.
typedef struct TargetPosLow {
    u8 pad0[0x24];
    u16 posX;                           // 0x24 target posX (low 16 bits of Player/RCCar posX)
    u16 unk26;
    u16 posY;                           // 0x28 target posY (low 16 bits of Player/RCCar posY)
    u16 unk2A;
    u16 posZ;                           // 0x2C target posZ (low 16 bits of Player/RCCar posZ)
} TargetPosLow;

// The chase target read by the low halves of its position, signed.
typedef struct TargetPosLowSigned {
    u8 pad0[0x24];
    s16 posX;                           // 0x24 target posX (low 16 bits of Player/RCCar posX)
    s16 unk26;
    s16 posY;                           // 0x28 target posY (low 16 bits of Player/RCCar posY)
    s16 unk2A;
    s16 posZ;                           // 0x2C target posZ (low 16 bits of Player/RCCar posZ)
} TargetPosLowSigned;

// A pose matrix (D_800F47F0_poseMats) read by the low halves of its translation.
typedef struct PoseMatLow {
    u8 unk00[0x14];
    s16 tx;                             // MATRIX t[0] (low 16 bits): bone translation
    s16 unk16;
    s16 ty;                             // MATRIX t[1] (low 16 bits): bone translation
    s16 unk1A;
    s16 tz;                             // MATRIX t[2] (low 16 bits): bone translation
    s16 unk1E;
} PoseMatLow;

// What RotTransPers writes: the screen x, y, then the depth and flag words.
typedef struct ScreenOut {
    u16 x;
    s16 y;
    s32 a;
    s32 b;
} ScreenOut;

// Declared as `PoseMatLow D_800F4810_poseMat1[]` (roommodel.h declares `MATRIX D_800F4810_poseMat1`): the shipped code
// in this file needs it.
extern PoseMatLow D_800F4810_poseMat1[];

// Declared as returning s32 and taking v0 as Vec3s *, sxy as ScreenOut *, p as s32 * and flag as s32 * (Sony's
// declaration in libgte.h: s32 RotTransPers(SVECTOR *v0, s32 *sxy, s32 *p, s32 *flag)): the shipped code in this file
// needs it.
extern s32 RotTransPers(Vec3s *, ScreenOut *, s32 *, s32 *);

extern void func_80036B98(void);

void Monkey_RefreshNodeDest_800355FC(void);
void Monkey_SolveJump_800364DC(void);
void Monkey_Hide_80036B44(void);
void Monkey_SetDir8_80036BF0(s16 dir8);
void Monkey_DecideCalm_80037928(void);
void Monkey_SpawnFootEffect_80038F20(void);
void Monkey_Splash_80039268(void);
void Monkey_SpawnPuff_800392BC(void);
void Monkey_Init_8003A434(s16 monId, u8 startState, u8 slot);
void Monkey_ScoreLinks_8003AC74(s16 node);
s32 Monkey_SelectNode_8003B094(s16 force, s16 forceStep);
void Monkey_TargetEdgeDots_8003B554(s16 *dot0, s16 *dot1);
void Monkey_SetEdge_8003B694(s16 from, s16 to);
s32 Monkey_FindEdge_8003B8A0(s16 from, s16 to, s32 *param);
s32 Monkey_DetectTarget_800405E4(u32 sector);
void Monkey_ClearGoalField_80040810(void);
s32 Monkey_EdgeY_80040D1C(s16 fromJump);
s32 Monkey_EnterNode_80040DB0(s16 node);
void Monkeys_SelectNearest_800426E4(void);

// ---- Random numbers, animation and action state --------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u32 D_800B4DD0_monkeyRand = 0;
s16 D_800AEC3A_lastCaughtMonkey = 0;
Monkey *D_800B4DC8_curMonkey = 0;
MonkeyActionInfo D_800AEA20_monkeyActionInfo[67] = {
    { 0, 102 }, { 0, 102 }, { 1, 102 }, { 2, 102 }, { 3, 0 }, { 4, 4 }, { 5, 36 }, { 6, 38 }, { 7, 38 }, { 8, 37 },
    { 9, 102 }, { 10, 102 }, { 11, 37 }, { 12, 102 }, { 13, 102 }, { 14, 102 }, { 15, 102 }, { 16, 102 },
    { 17, 102 }, { 18, 102 }, { 19, 102 }, { 20, 102 }, { 29, 102 }, { 21, 102 }, { 22, 102 }, { 1, 102 },
    { 23, 53 }, { 0, 46 }, { 26, 110 }, { 10, 100 }, { 10, 52 }, { 10, 36 }, { 10, 52 }, { 27, 106 }, { 0, 110 },
    { 7, 110 }, { 11, 37 }, { 28, 32 }, { 30, 102 }, { 29, 102 }, { 30, 102 }, { 22, 38 }, { 31, 38 }, { 32, 36 },
    { 33, 4 }, { 34, 0 }, { 35, 4 }, { 31, 4 }, { 32, 36 }, { 37, 64 }, { 0, 102 }, { 0, 102 }, { 0, 102 },
    { 36, 53 }, { 32, 100 }, { 38, 46 }, { 27, 106 }, { 7, 110 }, { 39, 102 }, { 40, 102 }, { 41, 102 },
    { 42, 32 }, { 42, 32 }, { 42, 38 }, { 43, 4 }, { 4, 4 }, { 44, 102 },
};
MonkeyNode *D_800B4DC0_monkeyNodes = 0;
MonkeyHeader *D_800B4DD4_monkeyHeader = 0;
MonkeyRoutes *D_800B4DCC_monkeyRoutes = 0;
MonkeyEdge *D_800B4DDC_monkeyEdges = 0;
s16 D_800B4DE0_monkeyEdgeCount = 0;
s16 D_800B4DD8_monkeyNodeCount = 0;
Monkey *D_800E55B0_nearMonkeys[4];
MonkeyTarget *D_800B4DB8_monkeyTarget = 0;
u8 D_800B4DC4_monkeyTargetIsRcCar = 0;
MonkeyVoice D_800E6840_monkeyVoiceQueue[16];
u32 D_800AEC40_monkeyClock = 0;
s32 D_800AEC3C_monkeyTick = 0;
s16 D_800AEC48_roomMonkeyCount = 0;
u8 D_800B4DB4_noMonkeyData = 0;
s16 D_800AEC44_initialAliveMonkeys = 0;
u8 D_800AEC39_monkeyGoalDebug = 0;
u8 D_800AEC38_monkeyIdDebug = 0;
s16 D_800AECF0_prevTotalMonkeys = 0;
s16 D_800AECF2_prevAliveMonkeys = 0;
u8 D_800AECD4_missileLaunchIdx = 0;
u16 D_800AEC4C_nodeAnimIds[] = {
    0, 3, 6, 9, 12, 15, 18, 21, 24, 27, 30, 33, 36, 39, 42, 45, 48, 51, 54, 57, 60, 63, 66, 69, 72, 75, 78, 81, 84,
    87, 90, 93, 96, 99, 102, 0,
};
MonkeyAttackSlot D_800AEC94_monkeyAttackSlots[8] = {
    { 3, 33, 5, 5 }, { 1, 34, 7, 5 }, { 1, 35, -1, 2 }, { 1, 27, -1, 0 }, { 1, 28, -1, 1 }, { 1, 56, 6, 5 },
    { 1, 57, -1, 2 }, { 3, 55, -1, 1 },
};
s8 D_800AECE8_flyCircleSign[] = { 1, 1, 1, 1 };
s8 D_800AECEC_flyOrbitDir[] = { 1, 1, 1, 1 };
s16 D_800AECE0_monkeyFlyAttack[] = { 100, 100, 100, 100 };
s16 D_800B8D60_flyMonkeyLastX;
s16 D_800B8D62_flyMonkeyLastZ;
u8 D_800A49E0_strVoiceFull[] = "voice full\n";
u8 D_800A4A10_strTooManyMonkeys[] = "Error!!! Too many monkeys in one area. Max is %d\n";
u8 D_800A4A44_strMonkeyGoal[] = "goal: id=%d; gnode=%d, grp=%d ->";
u8 D_800A4A68_strMonkeyGoalNode[] = " gnode=%d, grp=%d\n";
u8 D_800A4A7C_strSelectNodeFailed[] = "select node failed(%d)\n";
u8 D_800A4C9C_strFmtD[] = "%d";
extern u8 D_800F5B04_rcCarPosX[];
extern GadgetModel D_800F4770_monkeyAttachModel8;

// Data other files use too (declared in their headers), defined in the file that owns it.
s16 D_800AEC46_aliveMonkeys = 0;
u8 D_800AECD8_variantAttachModel[] = { 1, 2, 0, 2, 3, 4, 0, 0 };
MonParams *D_800B4DB0_monParams = 0;
Monkey D_800E55C0_monkeys[8];
GadgetModel D_800F46F0_monkeyAttachModels[16];

u16 Monkey_Rand_80032E50(void) {
    u32 seed;

    seed = ((D_800B4DD0_monkeyRand * 5) + 1) & 0xFFFF;
    D_800B4DD0_monkeyRand = seed;
    return seed >> 8;
}

// Param-set word 0 (D_800B4DB0_monParams[id].variant: 0/0x40/0xC0/0x140: CLUT offset, voice set and attached model, include/monkey.h) of the monkey caught last (D_800AEC3A_lastCaughtMonkey, set by Monkey_Think on a net hit).
u16 Monkey_CaughtVariant_80032E78(void) {
    return D_800B4DB0_monParams[D_800AEC3A_lastCaughtMonkey].variant;
}

s32 Monkey_AnimId_80032EA4(void) {
    Monkey *p;

    p = D_800B4DC8_curMonkey;
    if (((p->action == MONKEY_ACTION_RUN) || (p->action == MONKEY_ACTION_RUN_ATTACK)) && (D_800B4DB0_monParams[p->id].speed2 == 0)) {
        return 0;
    }

    p = D_800B4DC8_curMonkey;
    if ((p->action >= 0x32) && (p->action <= 0x34)) {
        return p->nodeAnim;
    }

    return D_800AEA20_monkeyActionInfo[p->action].anim;
}

// Counts down ignoreTargetCount; true on nodes with flag 0x100000, while ignoreTargetCount > 0, or at random (3%, then ignoreTargetCount = 4). When true, Monkey_StepTowardGoal uses cone rcos(0) and Monkey_CheckTurnBack returns 1 without the direction test.
s32 Monkey_IgnoreTargetDir_80032F44(void) {
    if (D_800B4DC8_curMonkey->ignoreTargetCount > 0) {
        D_800B4DC8_curMonkey->ignoreTargetCount--;
    }

    if ((D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].flags & MONKEY_NODE_IGNORE_TARGET_DIR) ||
        (D_800B4DC8_curMonkey->ignoreTargetCount > 0)) {
        return 1;
    }

    if ((Monkey_Rand_80032E50() % 100) < 3) {
        D_800B4DC8_curMonkey->ignoreTargetCount = 4;
        return 1;
    }

    return 0;
}

// Returns 2: the number of lost-sight checks (flags.b[1]) before an alerted monkey calms down.
int Monkey_LostSightLimit_80033020(void) { return 2; }

s32 Monkey_CollisionOn_80033028(void) {
    Monkey *sp;
    u32 flags;
    s32 ret;

    sp = D_800B4DC8_curMonkey;
    flags = sp->flags2;
    if ((flags >> 1) & 1) {
        ret = 0;
    } else {
        sp->flags2 = flags | 2;
        Collision_Set_80071EA4(COLLISION_NET_TARGET, (CollisionShape *)&sp->posX, (CollisionOwner *)sp);
        Target_Add_8007CDE8(sp->rootTrans);
        ret = 1;
    }

    return ret;
}

s32 Monkey_CollisionOff_80033088(void) {
    Monkey *sp;
    u32 flags;
    s32 ret;

    sp = D_800B4DC8_curMonkey;
    flags = sp->flags2;
    if (((flags >> 1) & 1) == 0) {
        ret = 0;
    } else {
        sp->flags2 = flags & ~2;
        Collision_Remove_80072078((CollisionShape *)&sp->posX);
        Target_Remove_8007CE24(sp->rootTrans);
        ret = 1;
    }

    return ret;
}

void Monkey_StepAnim_800330E8(void) {
    D_800B4DC8_curMonkey->animFrame++;
    D_800B4DC8_curMonkey->animFrame = MIN(D_800B4DC8_curMonkey->animFrame, D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].end + 1);
}

s32 Monkeys_ClearSavedStates_8003319C(void) {
    s32 i;

    for (i = 0; i < 8; i++) {
        D_800EC410_game.savedMonkeyStates[i] = 0;
    }
}

void Monkey_RestartAnim_800331D0(void) {
    Monkey *p;
    int idx;

    idx = Monkey_AnimId_80032EA4();
    p = D_800B4DC8_curMonkey;
    p->animFrame = p->animTable[idx].start;

    if (((D_800AEA20_monkeyActionInfo[p->action].flags >> 2) & 1) == 0) {
        p->actionTime = 0;
    }
}

void Monkey_SetAction_80033240(s32 act) {
    if (D_800B4DC8_curMonkey->action != act) {
        D_800B4DC8_curMonkey->action = act;
        if ((D_800B4DC8_curMonkey->action - 0x32) < 3U) {
            D_800B4DC8_curMonkey->animData = D_800EC410_game.monkeyAnimB;
            D_800B4DC8_curMonkey->animTable = (MonkeyAnim *)(D_800EC410_game.monkeyData + D_800B4DD4_monkeyHeader->animTableBOfs);
        } else if (D_800B4DC8_curMonkey->animData != D_800EC410_game.monkeyAnimA) {
            D_800B4DC8_curMonkey->animData = D_800EC410_game.monkeyAnimA;
            D_800B4DC8_curMonkey->animTable = (MonkeyAnim *)(D_800EC410_game.monkeyData + D_800B4DD4_monkeyHeader->animTableAOfs);
            Monkey_RestartAnim_800331D0();
        }

        Monkey_RestartAnim_800331D0();
    }
}

void Monkeys_RestoreStates_80033318(void) {
    s32 i;

    for (i = 0; i < 8; i++) {
        D_800B4DC8_curMonkey = &D_800E55C0_monkeys[i];

        if (D_800EC410_game.savedMonkeyStates[i] == 4) {
            D_800E55C0_monkeys[i].state = MONKEY_STATE_NOT_YET_NEAR;
        } else {
            D_800E55C0_monkeys[i].state = D_800EC410_game.savedMonkeyStates[i];
        }

        if (D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].flags & MONKEY_NODE_ON_ZAKO) {
            if (D_800B4DC8_curMonkey->state == MONKEY_STATE_GONE) {
                Zako_SignalBySpawn_80052CC0(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].param / 100, ZAKO_SIGNAL_MONKEY_RESTORE);
            } else if (D_800B4DC8_curMonkey->state == 5) {
                Zako_SignalBySpawn_80052CC0(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].param / 100, ZAKO_SIGNAL_MONKEY_RESTORE);
                D_800B4DC8_curMonkey->state = MONKEY_STATE_NOT_YET_NEAR;
                Zako_GetHomeBySpawn_80052D24(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].param / 100, (Vec3i *)&D_800B4DC8_curMonkey->posX);
                Monkey_SetAction_80033240(0x2B);
            }
        }
    }
}

void Monkeys_SaveStates_800334E8(void) {
    s32 i;

    for (i = 0; i < 8; i++) {
        D_800B4DC8_curMonkey = &D_800E55C0_monkeys[i];

        if (D_800AEC48_roomMonkeyCount == 0 || D_800B4DB4_noMonkeyData != 0) {
            D_800EC410_game.savedMonkeyStates[i] = 0;
        } else if (D_800E55C0_monkeys[i].state == MONKEY_STATE_ACTIVE && (D_800B4DC0_monkeyNodes[D_800E55C0_monkeys[i].nodeHistory[1]].flags & MONKEY_NODE_ON_ZAKO) && D_800E55C0_monkeys[i].action == 0x2B) {
            D_800EC410_game.savedMonkeyStates[i] = 5;
        } else if (D_800B4DC8_curMonkey->state == MONKEY_STATE_FAR) {
            D_800EC410_game.savedMonkeyStates[i] = 0;
        } else if (D_800B4DC8_curMonkey->state == MONKEY_STATE_CAUGHT) {
            D_800EC410_game.savedMonkeyStates[i] = MONKEY_STATE_GONE;
        } else {
            D_800EC410_game.savedMonkeyStates[i] = D_800E55C0_monkeys[i].state;
        }
    }
}

// ---- Mechanism gates and the voice queue ---------------------------------

// Spawn-entry state gate for edge flags 0x40/0x80: looks up entry id (Mechanism_GetInfo_8005B7DC) and returns 1 when its {type, value} pair is in the "open" set (type 1: 0/5, 0x65: 0/1/5, 6: 3, 9/0x11/0x18: >0, 0x31: 0, others: 2).
s32 Monkey_LinkMechanismOpen_800335F0(s32 id) {
    MechanismInfo info;

    if (Mechanism_GetInfo_8005B7DC(id, (Mechanism *)&info) != -1) {
        switch (info.type) {
        case 1:
            if ((info.value == 0) || (info.value == 5)) {
                return 1;
            }
            break;
        case 0x65:
            if ((info.value == 0) || (info.value == 1) || (info.value == 5)) {
                return 1;
            }
            break;
        case 6:
            if (info.value == 3) {
                return 1;
            }
            break;
        case 0:
        case 10:
        default:
            if (info.value == 2) {
                return 1;
            }
            break;
        case 9:
        case 0x11:
        case 0x18:
            if (info.value > 0) {
                return 1;
            }
            break;
        case 0x31:
            if (info.value == 0) {
                return 1;
            }
            break;
        }
    }

    return 0;
}

void Monkeys_ClearVoiceQueue_80033728(void) {
    s32 i;

    for (i = 0; i < 16; i++) {
        D_800E6840_monkeyVoiceQueue[i].sound = -1;
        D_800E6840_monkeyVoiceQueue[i].delay = -1;
        D_800E6840_monkeyVoiceQueue[i].z = 0;
        D_800E6840_monkeyVoiceQueue[i].y = 0;
        D_800E6840_monkeyVoiceQueue[i].x = 0;
    }
}

// Queues a positional monkey voice (`sound`, `param`) at the current monkey's
// position in the 16-slot list D_800E6840_monkeyVoiceQueue; overflow prints "voice full".
void Monkey_QueueVoice_80033764(s32 sound, s32 param) {
    Monkey *m;
    s32 i;

    i = 0;
    m = D_800B4DC8_curMonkey;

    while (i < 0x10) {
        if (D_800E6840_monkeyVoiceQueue[i].delay < 0) {
            D_800E6840_monkeyVoiceQueue[i].sound = sound;
            D_800E6840_monkeyVoiceQueue[i].delay = param;
            D_800E6840_monkeyVoiceQueue[i].x = m->posX;
            D_800E6840_monkeyVoiceQueue[i].y = m->posY;
            D_800E6840_monkeyVoiceQueue[i].z = m->posZ;
            return;
        }

        i++;
    }

    printf(D_800A49E0_strVoiceFull);
}

void Monkeys_UpdateVoiceQueue_800337E4(void) {
    SVECTOR pos;
    s32 i;

    for (i = 0; i < 16; i++) {
        if (D_800E6840_monkeyVoiceQueue[i].delay == 0) {
            if (D_800E6840_monkeyVoiceQueue[i].sound > 0) {
                pos.vx = D_800E6840_monkeyVoiceQueue[i].x;
                pos.vy = D_800E6840_monkeyVoiceQueue[i].y;
                pos.vz = D_800E6840_monkeyVoiceQueue[i].z;
                Sound_PlaySEAt_80087AF8(D_800E6840_monkeyVoiceQueue[i].sound, (Vec3u *)&pos);
            }
        }

        if (D_800E6840_monkeyVoiceQueue[i].delay >= 0) {
            D_800E6840_monkeyVoiceQueue[i].delay--;
        }
    }
}

// ---- State queries -------------------------------------------------------

s32 Monkey_NodeLink_8003388C(s16 node, s16 nth) {
    u16 *p;
    s32 i;
    s32 n;
    s32 cnt;
    s32 found;

    if (nth < 0) {
        return -1;
    }
#ifdef APE_NATIVE
    if (node < 0 || node >= D_800B4DD8_monkeyNodeCount)
        return -1;
    if (D_800B4DC0_monkeyNodes[node].links == NULL)
        return -1;
#endif

    found = -1;
    i = 0;
    n = D_800B4DC0_monkeyNodes[node].linkCount;
    if (n != 0) {
        cnt = n;
        p = D_800B4DC0_monkeyNodes[node].links;
        do {
            if (*p & 0x4000) {
                found++;
            }

            if (found == nth) {
                break;
            }

            i++;
            p++;
        } while (i < cnt);
    }

    if (found == nth) {
        return D_800B4DC0_monkeyNodes[node].links[i] & 0x3FFF;
    }

    return -1;
}

s32 Monkeys_NearSlotActive_80033960(s16 slot) {
    s32 ret;
    Monkey *m;

    ret = 0;

    if (slot < 4) {
        m = D_800E55B0_nearMonkeys[slot];
        if (m != 0) {
            ret = m->state == MONKEY_STATE_ACTIVE;
        }
    }

    return ret;
}

// True in rooms 0x29, 0x43 and 0x35. There the callers use Monkey_RoomConeAngle_80037D8C instead of Monkey_AvoidConeAngle,
// go straight to Monkey_DecideAlert instead of Monkey_StartNotice (action 7) on spotting the target, and MonkeyAct_MoveAlert
// calms down after one lost-sight check instead of Monkey_LostSightLimit.
s32 Monkey_InRoom29_35_43_800339AC(void) {
    s32 ret;

    ret = 0;

    if ((D_800EC410_game.room == ROOM_CIVILB2) || (D_800EC410_game.room == ROOM_BUILDC1) || (D_800EC410_game.room == ROOM_MACHIA1)) {
        ret = 1;
    }

    return ret;
}

// True while the current monkey's action is 0x1E, 0x1F or 0x20.
int Monkey_IsFlying_800339EC(void) {
    return (unsigned int)(D_800B4DC8_curMonkey->action - 0x1E) < 3;
}

// True for stage kinds 3, 6, 8 and room 0x46: a special monkey mode (detection always succeeds, Monkeys_Update keeps its own frame counter, simplified routing).
s32 Monkey_StageKind368OrRoom46_80033A0C(void) {
    s32 ret;

    ret = 0;

    if ((D_800EC410_game.stageKind == STAGE_KIND_DSPACE) || (D_800EC410_game.stageKind == 6) || (D_800EC410_game.stageKind == 8) || (D_800EC410_game.room == ROOM_AMUSEB1)) {
        ret = 1;
    }

    return ret;
}

s32 Monkey_ActionRunning_80033A5C(void) {
    Monkey *p;

    p = D_800B4DC8_curMonkey;
    if (((D_800AEA20_monkeyActionInfo[p->action].flags >> 2) & 1) != 0) {
        return D_800B4DC8_curMonkey->animFrame <= D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].end;
    }

    return p->actionTime <= p->actionLen;
}

int Monkey_AnimJustStarted_80033AEC(void) {
    Monkey *base;
    MonkeyAnim *arr;
    int idx;

    idx = Monkey_AnimId_80032EA4();
    base = D_800B4DC8_curMonkey;
    arr = base->animTable;
    return base->animFrame == arr[idx].start + 1;
}

s32 Monkey_IsIdleOrLooking_80033B30(void) {
    s32 result = 0;
    u8 stage = D_800B4DC8_curMonkey->action;

    if (stage == MONKEY_ACTION_IDLE || stage == 0xD || stage == 0x10 || stage == 0x13 || stage == 0x3A ||
        stage == 0xE || stage == 0x11 || stage == 0x14 || stage == 0x3B ||
        stage == 0xF || stage == 0x12 || stage == 0x15 || stage == 0x3C) {
        result = 1;
    }

    return result;
}

int Monkey_IsLookEnd_80033BBC(void)
{
    int result = 0;
    int state = D_800B4DC8_curMonkey->action;

    if (state == 0xF || state == 0x12 || state == 0x15 || state == 0x3C) {
        result = 1;
    }

    return result;
}

// True while the current monkey's action is 0x32, 0x33 or 0x34 (the bank-B node animations, Monkey_SetAction).
int Monkey_InNodeAnim_80033C00(void) {
    return (unsigned int)(D_800B4DC8_curMonkey->action - 0x32) < 3;
}

// True in the swim actions 0xC and 0x24 (edge flag 0x10): Speed1 doubled, interpolated turning, the other bone-orientation routine in Monkey_Draw, splash (effect 0x100 + voice 0x72) on entry/exit and wake effect 0x14 periodically.
s32 Monkey_IsSwimming_80033C20(void) {
    s32 ret;
    u8 act;

    act = D_800B4DC8_curMonkey->action;
    ret = 0;

    if ((act == MONKEY_ACTION_SWIM_TURNING) || (act == MONKEY_ACTION_SWIM)) {
        ret = 1;
    }

    return ret;
}

int Monkey_IsJumping_80033C54(void)
{
    int result = 0;
    int state = D_800B4DC8_curMonkey->action;

    if (state == MONKEY_ACTION_JUMP || state == 0x2C || state == 0x2D ||
        state == 0x2E || state == MONKEY_ACTION_JUMP_UP) {
        result = 1;
    }

    return result;
}

int Monkey_IsHitReacting_80033CA0(void)
{
    int result = 0;
    int state = D_800B4DC8_curMonkey->action;

    if (state == MONKEY_ACTION_HIT_LIGHT || state == MONKEY_ACTION_HIT || state == MONKEY_ACTION_HIT_STRONG ||
        state == MONKEY_ACTION_KNOCKED_DOWN || state == MONKEY_ACTION_GET_UP) {
        result = 1;
    }

    return result;
}

// ---- Shots and throws ----------------------------------------------------

void Monkey_SpawnEnemyShot_80033CEC(s32 kind) {
    SVECTOR pos;
    SVECTOR dir;

    if ((kind - 3) < 2U) {
        pos.vx = D_800B4DC8_curMonkey->posX;
        pos.vy = D_800B4DC8_curMonkey->posY;
        pos.vz = D_800B4DC8_curMonkey->posZ;
    } else {
        pos.vx = D_800B4DC8_curMonkey->posX;
        pos.vy = D_800B4DC8_curMonkey->posY - 0xC8;
        pos.vz = D_800B4DC8_curMonkey->posZ;
    }

    dir.vx = D_800B4DB8_monkeyTarget->posX - D_800B4DC8_curMonkey->posX;
    dir.vy = D_800B4DB8_monkeyTarget->posY - D_800B4DC8_curMonkey->posY;
    dir.vz = D_800B4DB8_monkeyTarget->posZ - D_800B4DC8_curMonkey->posZ;

    if (kind == 6) {
        EnemyShot_Spawn_80059324(&pos, D_800B4DC8_curMonkey, kind, PTOI(s32, ((void *) (u8) (D_800AECD4_missileLaunchIdx++ % 5))));
    } else {
        EnemyShot_Spawn_80059324(&pos, D_800B4DC8_curMonkey, kind, PTOI(s32, &dir));
    }
}

void Monkey_FireMissile_80033E10(void) {
    Monkey *m;

    m = D_800B4DC8_curMonkey;
    m->actionTime = m->actionTime + 1;
    Monkey_SpawnEnemyShot_80033CEC(6);
    Monkey_QueueVoice_80033764(0x4B, 5);
    m = D_800B4DC8_curMonkey;
    m->shotsLeft = m->shotsLeft - 1;
}

void Monkey_FireGun_80033E6C(s16 kind) {
    SVECTOR pos;
    SVECTOR vel;
    s32 vx, vy, vz;
    s32 k;
    s32 j;
    s32 px, py, pz;
    s32 n;
    s32 y;
    s16 t;

    vel.vx = D_800B4DB8_monkeyTarget->posX + rcos((D_800AEC40_monkeyClock << 12) / 100) * 400 / 4096 - D_800B4DC8_curMonkey->posX;
    vel.vz = D_800B4DB8_monkeyTarget->posZ + rsin((D_800AEC40_monkeyClock << 12) / 100) * 400 / 4096 - D_800B4DC8_curMonkey->posZ;

    if (kind == 0) {
        vel.vy = ((TargetPosLow *)D_800B4DB8_monkeyTarget)->posY + 0x7D - D_800B4DC8_curMonkey->posY;
    } else {
        vel.vy = D_800B4DB8_monkeyTarget->posY - D_800B4DC8_curMonkey->posY;
    }

    VectorNormalSS(&vel, &vel);
    // do/while(0) here and below: they steer register allocation (vx/vy in t1/t0); needed for the byte match
    do {
        vel.vx = vx = vel.vx / 64;
        vel.vy = vy = vel.vy / 64;
        vel.vz = vz = vel.vz / 64;
        pos.vx = px = (u16)D_800B4DC8_curMonkey->posX;
        pos.vy = py = (u16)D_800B4DC8_curMonkey->posY;
        pos.vz = pz = (u16)D_800B4DC8_curMonkey->posZ;
    } while (0);

    if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_FLY) {
        pos.vy = py + 0x14;
    } else {
        pos.vx = px + vx * 3;

        do {
            t = py - 100;
            pos.vy = t + vy * 2;
        } while (0);

        pos.vz = pz + vz * 3;
    }

    y = vel.vy;
    n = ((y << 6) >= 0) ? (y << 6) : -(y << 6);

    if (D_800B4DC8_curMonkey->action != MONKEY_ACTION_FLY) {
        if ((s16)n < 0x424) {
            k = 4;
        } else if ((s16)n < 0xB50) {
            k = (y > 0) ? 2 : 6;
        } else {
            k = (y > 0) ? 0 : 8;
        }

            D_800B4DC8_curMonkey->animFrame = D_800B4DC8_curMonkey->animStart = D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start + k;
        D_800B4DC8_curMonkey->dir.vx = vel.vx;
        D_800B4DC8_curMonkey->dir.vz = vel.vz;
        VectorNormalSS(&D_800B4DC8_curMonkey->dir, &D_800B4DC8_curMonkey->dir);
    }

    if ((kind == 0 && (D_800AEC40_monkeyClock & 3) == 0) || (kind == 5 && D_800AEC40_monkeyClock % 5 == 0)) {
        D_800B4DC8_curMonkey->actionTime++;

        if (kind == 5) {
            j = 2;
            vel.vx = vel.vx * 180 / 100;
            vel.vy = vel.vy * 180 / 100;
            vel.vz = vel.vz * 180 / 100;
            Monkey_QueueVoice_80033764(0x4F, 3);
        } else {
            j = 1;
            vel.vx <<= j;
            vel.vy <<= j;
            vel.vz <<= j;
            Monkey_QueueVoice_80033764(100, j);
            Monkey_QueueVoice_80033764(100, 3);
        }

        EnemyShot_Spawn_80059324(&pos, D_800B4DC8_curMonkey, j, PTOI(s32, &vel));
        D_800B4DC8_curMonkey->animFrame = D_800B4DC8_curMonkey->animStart + 1;
        D_800B4DC8_curMonkey->shotsLeft--;
    }
}

// slot is the attack slot from Monkey_PickRunAttack (MonkeyAct_MoveAlert): slot 6 spawns enemy shot kind 10, any other kind 5.
void Monkey_ThrowRunning_800342BC(s16 slot) {
    SVECTOR pos;
    SVECTOR dir;
    Monkey *m;

    m = D_800B4DC8_curMonkey;
    m->actionTime++;
    pos.vx = m->posX;
    pos.vy = m->posY - 200;
    pos.vz = m->posZ;

    if (slot == 6) {
        EnemyShot_Spawn_80059324(&pos, D_800B4DC8_curMonkey, 10, PTOI(s32, ((void *)(Monkey_Rand_80032E50() % 3))));
    } else {
        // dir.vx is written three times; vy/vz go to EnemyShot_Spawn unset
        dir.vx = D_800B4DB8_monkeyTarget->posX - m->posX;
        dir.vx = D_800B4DB8_monkeyTarget->posY - m->posY;
        dir.vx = D_800B4DB8_monkeyTarget->posZ - m->posZ;
        EnemyShot_Spawn_80059324(&pos, m, 5, PTOI(s32, &dir));
    }

    Monkey_QueueVoice_80033764(SE_MONKEY_THROW, 0);
    D_800B4DC8_curMonkey->lampFlash = 10;
    D_800B4DC8_curMonkey->shotsLeft--;
}

void Monkey_ThrowStone_800343D0(void) {
    Monkey *m;

    m = D_800B4DC8_curMonkey;
    m->actionTime = (m->actionTime + 1);
    Monkey_SpawnEnemyShot_80033CEC(7);
    Monkey_QueueVoice_80033764(0x48, 2);
    m = D_800B4DC8_curMonkey;
    m->shotsLeft = (m->shotsLeft - 1);
}

void Monkey_ThrowCoconut_8003442C(void) {
    SVECTOR pos;
    SVECTOR dir;

    D_800B4DC8_curMonkey->actionTime = D_800B4DC8_curMonkey->actionTime + 1;
    pos.vx = D_800B4DC8_curMonkey->posX;
    pos.vy = D_800B4DC8_curMonkey->posY + 0xC8;
    pos.vz = D_800B4DC8_curMonkey->posZ;
    // dir.vx is written three times; vy/vz go to EnemyShot_Spawn unset
    dir.vx = D_800B4DB8_monkeyTarget->posX - D_800B4DC8_curMonkey->posX;
    dir.vx = D_800B4DB8_monkeyTarget->posY - D_800B4DC8_curMonkey->posY;
    dir.vx = D_800B4DB8_monkeyTarget->posZ - D_800B4DC8_curMonkey->posZ;
    EnemyShot_Spawn_80059324(&pos, D_800B4DC8_curMonkey, 8, PTOI(s32, &dir));
    Monkey_QueueVoice_80033764(SE_MONKEY_THROW, 0);
    D_800B4DC8_curMonkey->shotsLeft = D_800B4DC8_curMonkey->shotsLeft - 1;
}

// ---- Vector math, facing the target and the destination ------------------

s32 Vec_AngleXZ_800344E8(VECTOR *a, VECTOR *b) {
    VECTOR na;
    VECTOR nb;
    s32 dot;
    s32 cross;

    VectorNormal(a, &na);
    VectorNormal(b, &nb);
    dot = ((na.vx * nb.vx) + (na.vz * nb.vz)) >> 12;
    cross = ((na.vx * nb.vz) - (na.vz * nb.vx)) / 4096;
    return ratan2(cross, dot);
}

s32 Monkey_TargetAngle_8003457C(void) {
    VECTOR facing;
    VECTOR toTarget;
    s32 angle;

    facing.vx = D_800B4DC8_curMonkey->dir.vx;
    facing.vy = 0;
    facing.vz = D_800B4DC8_curMonkey->dir.vz;
    toTarget.vx = D_800B4DB8_monkeyTarget->posX - D_800B4DC8_curMonkey->posX;
    toTarget.vy = 0;
    toTarget.vz = D_800B4DB8_monkeyTarget->posZ - D_800B4DC8_curMonkey->posZ;
    angle = Vec_AngleXZ_800344E8(&facing, &toTarget);
    if (angle <= 0) {
        angle += 0x1000;
    }

    return angle;
}

// Horizontal (XZ-plane) distance from a VECTOR to an SVECTOR.
s32 Vec_DistanceXZ_800345F4(VECTOR *a, SVECTOR *b) {
    VECTOR sq;
    VECTOR d;

    memset(&d, 0, 0x10);
    d.vx = a->vx - b->vx;
    d.vy = a->vy - b->vy;
    d.vz = a->vz - b->vz;
    sq = d;
    Square0(&sq, &sq);
    return SquareRoot0(sq.vx + sq.vz);
}

// Straight-line distance between two VECTORs (Monkeys_SelectNearest uses it for
// monkey-to-Spike distance).
s32 Vec_Distance_800346A4(VECTOR *a, VECTOR *b) {
    VECTOR sq;
    VECTOR d;

    memset(&d, 0, 0x10);
    d.vx = a->vx - b->vx;
    d.vy = a->vy - b->vy;
    d.vz = a->vz - b->vz;
    sq = d;
    Square0(&sq, &sq);
    return SquareRoot0(sq.vx + sq.vy + sq.vz);
}

s32 Vec_DistanceXZV_8003475C(VECTOR *a, VECTOR *b) {
    VECTOR sq;
    VECTOR d;

    memset(&d, 0, 0x10);
    d.vx = a->vx - b->vx;
    d.vz = a->vz - b->vz;
    sq = d;
    Square0(&sq, &sq);
    return SquareRoot0(sq.vx + sq.vz);
}

void Monkey_UpdateToDest_800347F8(void) {
    u16 posY;
    s32 posZ;
    void *dir;

    posY = D_800B4DC8_curMonkey->posY;
    D_800B4DC8_curMonkey->toDest.vx = (D_800B4DC8_curMonkey->dest.vx - D_800B4DC8_curMonkey->posX);
    posZ = (u16)D_800B4DC8_curMonkey->posZ;
    D_800B4DC8_curMonkey->toDest.vy = (D_800B4DC8_curMonkey->dest.vy - posY);
    D_800B4DC8_curMonkey->toDest.vz = (D_800B4DC8_curMonkey->dest.vz - posZ);
    dir = &D_800B4DC8_curMonkey->toDest;
    VectorNormalSS(dir, dir);
}

void Monkey_FaceDest_80034854(void) {
    Monkey *p;
    u8 state;

    Monkey_UpdateToDest_800347F8();

    if (Monkey_IsJumping_80033C54() != 0) {
        return;
    }

    if (D_800B4DC8_curMonkey->action == 9) {
        return;
    }

    if (Monkey_InNodeAnim_80033C00() != 0) {
        return;
    }

    p = D_800B4DC8_curMonkey;
    state = p->action;
    if (state == 0x29 || state == 0x2B) {
        return;
    }

    p->dir.vy = 0;
    p->dir.vx = p->toDest.vx;
    p->dir.vz = p->toDest.vz;
    VectorNormalSS(&p->dir.vx, &p->dir.vx);
}

s16 Vec_DotXZ_800348EC(Vec3s *a, Vec3s *b) {
    Vec3s na;
    Vec3s nb;
    s32 dot;

    VectorNormalSS(a, &na);
    VectorNormalSS(b, &nb);
    dot = (na.x * nb.x) + (na.z * nb.z);
    return dot / 4096;
}

s16 Vec_DotXZL_80034960(VECTOR *a, VECTOR *b) {
    VECTOR na;
    VECTOR nb;

    VectorNormal(a, &na);
    VectorNormal(b, &nb);
    return ((na.vx * nb.vx) + (na.vz * nb.vz)) / 4096;
}

s32 Math_Angle_800349D4(s32 x, s32 z) {
    s32 angle;

    if (z == 0) {
        if (x > 0) {
            return 0x400;
        }

        return 0xC00;
    }

    angle = ratan2(x, z);
    if (angle < 0) {
        angle += 0x1000;
    }

    return angle;
}

// ---- Route nodes: triggers, attachments, positions, the destination ------

// Nav node index has any of flags 4, 8, 0x8000, 0x10000 (the node-trigger flags Monkey_EnterNode acts on).
s32 Monkey_NodeHasTrigger_80034A14(s16 index) {
    return (D_800B4DC0_monkeyNodes[index].flags & 0x1800C) != 0;
}

// Unreferenced. Node-trigger test: flag 4 with nodeWait 0, flag 8 with targetDist < node param (not in the
// Monkey_StageKind368OrRoom46 mode), 0x8000 with targetDist >= 0x5DD, 0x10000 with the spawn's zako status 2.
// Monkey_Think's tail tests only the flag 4 and 8 cases, inline.
s32 Monkey_NodeTriggered_80034A4C(s16 node) {
    s32 ret;

    ret = 0;

    if (((D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_WAIT) && D_800B4DC8_curMonkey->nodeWait == 0) ||
        ((D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_WAIT_UNTIL_NEAR) && Monkey_StageKind368OrRoom46_80033A0C() == 0 &&
         D_800B4DC8_curMonkey->targetDist < D_800B4DC0_monkeyNodes[node].param) ||
        ((D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_WAIT_WHILE_NEAR) &&
         D_800B4DC8_curMonkey->targetDist >= 0x5DD) ||
        ((D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_WAIT_ZAKO) &&
         Zako_GetStatusBySpawn_80052C6C(D_800B4DC0_monkeyNodes[node].param) == 2)) {
        ret = 1;
    }

    return ret;
}

// Splits nav node `node`'s +0x10 into /100 (zako index) and %100 (bone), and writes +0x12 (vertex) to *vertex: the attachment of an object-riding node (flag 0x400).
void Monkey_NodeAttachment_80034B94(s16 node, s16 *zako, s16 *bone, u16 *vertex) {
    s16 temp;

    temp = D_800B4DC0_monkeyNodes[node].param / 100;
    *zako = temp;
    *bone = D_800B4DC0_monkeyNodes[node].param - (temp * 100);
    *vertex = D_800B4DC0_monkeyNodes[node].param2;
}

// Splits nav node `node`'s +0x10/+0x12 into D_800AEC4C_nodeAnimIds[x/100] (anim id), x%100 (direction), y/100, y%100 (counts); used by Monkey_StartNodeAnim.
void Monkey_NodeAnimParams_80034C28(s16 node, u16 *anim, s16 *dir, s16 *countA, s16 *countB) {
    s16 temp;

    *anim = D_800AEC4C_nodeAnimIds[(D_800B4DC0_monkeyNodes[node].param / 100)];
    temp = D_800B4DC0_monkeyNodes[node].param / 100;
    *dir = D_800B4DC0_monkeyNodes[node].param - (temp * 100);
    temp = (s16)D_800B4DC0_monkeyNodes[node].param2 / 100;
    *countA = temp;
    *countB = D_800B4DC0_monkeyNodes[node].param2 - (temp * 100);
}

s32 Zako_VertexPos_80034D50(s16 slot, u16 mtxIdx, u16 vert, Vec3s *out) {
    Zako *z;
    PoseMatLow *mtx;

    z = &D_800E6A20_zako[slot];
    mtx = &D_800F4810_poseMat1[mtxIdx];

    if ((z == 0) || ((z->flags.w >> 4) & 1) == 0) {
        return 0;
    }

    Matrix_FromDirXZ_80014824((u16 *)&z->dir, (u16 *)z->boneMats);
    Model_PoseBones_800157A0((SkinnedModel *)z, 3);
    ApplyMatrixSV(mtx, (z->verts + (vert << 3)), out);
    out->x += mtx->tx;
    out->y += mtx->ty;
    out->z += mtx->tz;
    return 1;
}

s32 Monkey_VertexPos_80034E5C(u16 bone, u16 vert, Vec3s *out) {
    PoseMatLow *mat;

    mat = (PoseMatLow *)&D_800F47F0_poseMats[bone];

    if ((D_800B4DC8_curMonkey == 0) || (D_800B4DC8_curMonkey->state == MONKEY_STATE_NOT_YET_NEAR)) {
        return 0;
    }

    ApplyMatrixSV(mat, D_800B4DC8_curMonkey->verts + vert * 8, out);
    out->x += mat->tx;
    out->y += mat->ty;
    out->z += mat->tz;
    out->y += 0xDC;
    return 1;
}

void Monkey_NodePos_80034F18(u16 node, VECTOR *out) {
    s16 vtx[3];
    s16 zako;
    u16 bone;
    u16 vertex;

    if (D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_ON_ZAKO) {
        Monkey_NodeAttachment_80034B94((s16)node, &zako, (s16 *)&bone, &vertex);

        if (Zako_VertexPos_80034D50(zako, bone, vertex, (Vec3s *)vtx) != 0) {
            out->vx = vtx[0];
            out->vy = vtx[1];
            out->vz = vtx[2];
        } else {
            out->vx = 0;
            out->vy = 0;
            out->vz = 0;
        }
    } else if (D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_ON_OBJECT) {
        out->vx = D_800B4DC0_monkeyNodes[node].x + D_800EC410_game.roomObjs[D_800B4DC0_monkeyNodes[node].param].x;
        out->vy = D_800B4DC0_monkeyNodes[node].y + D_800EC410_game.roomObjs[D_800B4DC0_monkeyNodes[node].param].y - D_800EC410_game.roomObjs[D_800B4DC0_monkeyNodes[node].param].sizeY;
        out->vz = D_800B4DC0_monkeyNodes[node].z + D_800EC410_game.roomObjs[D_800B4DC0_monkeyNodes[node].param].z;
    } else {
        out->vx = D_800B4DC0_monkeyNodes[node].x;
        out->vy = D_800B4DC0_monkeyNodes[node].y;
        out->vz = D_800B4DC0_monkeyNodes[node].z;
    }
}

void Monkey_PushNode_800350A0(s16 node) {
    s32 i;
    u8 act;

    for (i = 5; i > 0; i--) {
        D_800B4DC8_curMonkey->nodeHistory[i] = D_800B4DC8_curMonkey->nodeHistory[i - 1];
    }

    D_800B4DC8_curMonkey->nodeHistory[0] = node;
    Monkey_RefreshNodeDest_800355FC();

    if ((Monkey_IsJumping_80033C54() == 0) || ((D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_JUMP) == 0)) {
        act = D_800B4DC8_curMonkey->action;
        if ((act != 9) && (act != 0x1A) && (act != 0x35)) {
            if ((D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_AVOID_FROM_NODE) == 0) {
                if (Monkey_StageKind368OrRoom46_80033A0C() == 0) {
                    return;
                }
            }
        }
    }

    D_800B4DC8_curMonkey->avoidNode = D_800B4DC8_curMonkey->nodeHistory[1];
}

s32 Monkey_ReachedDest_8003518C(void) {
    s16 x;
    s32 ret;

    if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_SWIM_TURNING || D_800B4DC8_curMonkey->action == MONKEY_ACTION_SWIM) {
        x = D_800B4DC8_curMonkey->speed * 2;
    } else if (D_800B4DC8_curMonkey->action == 9) {
        x = D_800B4DC8_curMonkey->speed * 15 / 10;
    } else if ((D_800EC410_game.room == ROOM_AMUSEE1 && (D_800B4DC8_curMonkey->nodeHistory[0] == 5 || D_800B4DC8_curMonkey->nodeHistory[0] == 6 || D_800B4DC8_curMonkey->nodeHistory[0] == 0x13 || D_800B4DC8_curMonkey->nodeHistory[0] == 0x14 || D_800B4DC8_curMonkey->nodeHistory[0] == 0xB4 || D_800B4DC8_curMonkey->nodeHistory[0] == 0xB5 || D_800B4DC8_curMonkey->nodeHistory[0] == 0x9E || D_800B4DC8_curMonkey->nodeHistory[0] == 0x9F || D_800B4DC8_curMonkey->nodeHistory[0] == 0xA4))) {
        x = D_800B4DC8_curMonkey->speed / 2;
    } else if (D_800EC410_game.room == ROOM_WORMHL3 && ((D_800B4DC8_curMonkey->nodeHistory[0] == 0x97 || D_800B4DC8_curMonkey->nodeHistory[0] == 0x98 || D_800B4DC8_curMonkey->nodeHistory[0] == 0x99 || D_800B4DC8_curMonkey->nodeHistory[0] == 0x9C || D_800B4DC8_curMonkey->nodeHistory[0] == 0x9D || D_800B4DC8_curMonkey->nodeHistory[0] == 0x9E || D_800B4DC8_curMonkey->nodeHistory[0] == 0x9F || D_800B4DC8_curMonkey->nodeHistory[0] == 0xA0 || D_800B4DC8_curMonkey->nodeHistory[0] == 0xA9 || D_800B4DC8_curMonkey->nodeHistory[0] == 0xAA || D_800B4DC8_curMonkey->nodeHistory[0] == 0xAB || D_800B4DC8_curMonkey->nodeHistory[0] == 0xAD))) {
        x = D_800B4DC8_curMonkey->speed / 2;
    } else {
        x = D_800B4DC8_curMonkey->speed;
    }

    ret = 0;

    if ((D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_3D) ? D_800B4DC8_curMonkey->destDist3D < x : D_800B4DC8_curMonkey->destDist < x) {
        ret = 1;
    }

    return ret;
}

void Monkey_ClassifyEdge_80035390(void) {
    VECTOR pos0;
    VECTOR pos1;
    s32 dist;
    s32 distXZ;

    Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[0], &pos0);
    Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[1], &pos1);
    dist = Vec_Distance_800346A4(&pos0, &pos1);
    distXZ = Vec_DistanceXZV_8003475C(&pos0, &pos1);
    if (dist == 0 || abs((distXZ * 100) / dist) >= 0xB) {
        D_800B4DC8_curMonkey->climbDir = 0;
    } else if (pos1.vy > pos0.vy) {
        D_800B4DC8_curMonkey->climbDir = 1;
    } else {
        D_800B4DC8_curMonkey->climbDir = 2;
    }
}

void Monkey_UpdateDest_80035494(void) {
    VECTOR nodePos;
    VECTOR pos;

    if (D_800B4DC8_curMonkey->action != MONKEY_ACTION_FLY || (D_800B4DC8_curMonkey->flags.b[3] & 1)) {
        if (D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].flags & MONKEY_NODE_AT_OBJECT) {
            D_800B4DC8_curMonkey->dest.vx = D_800B4DB8_monkeyTarget->posX;
            D_800B4DC8_curMonkey->dest.vy = 0;
            D_800B4DC8_curMonkey->dest.vz = D_800B4DB8_monkeyTarget->posZ;
        } else {
            Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[0], &nodePos);
            D_800B4DC8_curMonkey->dest = nodePos;
            pos.vx = D_800B4DC8_curMonkey->posX;
            pos.vy = D_800B4DC8_curMonkey->posY;
            pos.vz = D_800B4DC8_curMonkey->posZ;

            if ((D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_3D) && D_800B4DC8_curMonkey->action == 9 && D_800B4DC8_curMonkey->climbDir == 1) {
                pos.vy -= 0xC8;
            }
        }
    }

    D_800B4DC8_curMonkey->destDist = Vec_DistanceXZV_8003475C(&pos, &D_800B4DC8_curMonkey->dest);
    D_800B4DC8_curMonkey->destDist3D = Vec_Distance_800346A4(&pos, &D_800B4DC8_curMonkey->dest);
}

void Monkey_RefreshNodeDest_800355FC(void) {
    Monkey_ClassifyEdge_80035390();
    Monkey_UpdateDest_80035494();
}

s32 Monkey_IsNodeLooping_80035624(void) {
    if (D_800B4DC8_curMonkey->nodeHistory[0] == D_800B4DC8_curMonkey->nodeHistory[1]) {
        if (D_800B4DC8_curMonkey->nodeHistory[0] == D_800B4DC8_curMonkey->nodeHistory[2]) {
            return 1;
        }
    } else if ((D_800B4DC8_curMonkey->nodeHistory[0] == D_800B4DC8_curMonkey->nodeHistory[2]) &&
               (*(s32 *)&D_800B4DC8_curMonkey->nodeHistory[1] == *(s32 *)&D_800B4DC8_curMonkey->nodeHistory[3]) &&
               (D_800B4DC8_curMonkey->nodeHistory[3] == D_800B4DC8_curMonkey->nodeHistory[5])) {
        return 1;
    }

    if (D_800B4DC8_curMonkey->nodeHistory[0] == D_800B4DC8_curMonkey->nodeHistory[3]) {
        if (D_800B4DC8_curMonkey->nodeHistory[1] == D_800B4DC8_curMonkey->nodeHistory[4]) {
            if (D_800B4DC8_curMonkey->nodeHistory[2] == D_800B4DC8_curMonkey->nodeHistory[5]) {
                return 1;
            }
        }
    }

    return 0;
}

// ---- Voices and action starts --------------------------------------------

s32 Monkey_AlertVoice_800356E0(void) {
    s32 temp;

    temp = D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].variant;
    switch (temp) {
    case 0x40:
    case 0xC0:
        return 0x52;
    // 0x80/0x100/0x180 listed with the default: they move the compare tree's pivot to 0xC0;
    // needed for the byte match
    case 0x80:
    case 0x100:
    case 0x180:
    default:
        return 0x53;
    case 0:
    case 0x140:
        return 0x54;
    }
}

// Returns voice 0x55 for MonParams.variant (u16 +0x00) 0x40 or 0xC0, 0x57 for 0 or 0x140, else 0x56; queued when an idle monkey with flags bit19 turns to look toward the target.
s32 Monkey_LookVoice_80035770(void) {
    s32 temp;

    temp = D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].variant;
    switch (temp) {
    case 0x40:
    case 0xC0:
        return SE_MONKEY_LOOK_40;
    // 0x80/0x100/0x180 listed with the default: they move the compare tree's pivot to 0xC0;
    // needed for the byte match
    case 0x80:
    case 0x100:
    case 0x180:
    default:
        return SE_MONKEY_LOOK;
    case 0:
    case 0x140:
        return SE_MONKEY_LOOK_0;
    }
}

void Monkey_StartNotice_80035800(void) {
    Monkey_QueueVoice_80033764(Monkey_AlertVoice_800356E0(), 0);
    Monkey_SetAction_80033240(MONKEY_ACTION_NOTICE);
    Monkey_SpawnFootEffect_80038F20();
}

s32 Monkey_StartFly_8003583C(void) {
    VECTOR center;
    s16 len[4];
    s32 prev;
    s32 temp;
    s16 angle;

    prev = D_800B4DC8_curMonkey->action;
    Monkey_SetAction_80033240(MONKEY_ACTION_FLY);

    D_800B4DC8_curMonkey->hp = 0x3E8;
    D_800B4DC8_curMonkey->flyTime = 0;
    D_800B4DC8_curMonkey->flags.w |= 0x80000000;
    D_800B4DC8_curMonkey->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_FLAG_NET_SKIPS;
    D_800B4DC8_curMonkey->flags.w &= ~MONKEY_FLAG_FLY_CRASHING;
    // a fourth argument, the monkey, that Monkey_FindEdge does not take: the bytes pass it
    ((s32 (*)())Monkey_FindEdge_8003B8A0)((s16)D_800B4DC8_curMonkey->nodeHistory[1], (s16)D_800B4DC8_curMonkey->nodeHistory[0], len, D_800B4DC8_curMonkey);

    Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[0], &center);
    D_800B4DC8_curMonkey->flyCenterX = center.vx;
    D_800B4DC8_curMonkey->flyCenterY = center.vy;
    angle = len[0];
    temp = center.vz;
    D_800B4DC8_curMonkey->flyRadius = angle;
    D_800B4DC8_curMonkey->flyCenterZ = temp;
    Monkey_SpawnFootEffect_80038F20();

    if ((prev == MONKEY_ACTION_FLY) || (prev == MONKEY_ACTION_FLY_HIT)) {
        return 1;
    }

    D_800B4DC8_curMonkey->loopSnd0 = Sound_StartLoop_8008839C(1, 0x6050, D_800B4DC8_curMonkey->id);
    return 1;
}

void Monkey_StartNodeAnim_80035938(s16 node) {
    s16 dir8;
    Monkey *m;

    D_800B4DC8_curMonkey->action = MONKEY_ACTION_NODE_ANIM_START;
    Monkey_NodeAnimParams_80034C28(node, (u16 *)&D_800B4DC8_curMonkey->nodeAnim, &dir8, &D_800B4DC8_curMonkey->nodeAnimEndless, &D_800B4DC8_curMonkey->nodeAnimLoops);
    m = D_800B4DC8_curMonkey;
    m->animData = D_800EC410_game.monkeyAnimB;
    m->animTable = (MonkeyAnim *)(D_800EC410_game.monkeyData + D_800B4DD4_monkeyHeader->animTableBOfs);
    m->flags.b[0] = 0;
    Monkey_SetDir8_80036BF0(dir8);
    Monkey_RestartAnim_800331D0();
}

void Monkey_EndNodeAnim_800359D4(void) {
    Monkey_SetAction_80033240(MONKEY_ACTION_NODE_ANIM_END);
    D_800B4DC8_curMonkey->nodeAnim = (D_800B4DC8_curMonkey->nodeAnim + 1);
}

s32 Monkey_StartHiddenMove_80035A10(void) {
    s16 len;
    s32 ret;

    if (D_800B4DC8_curMonkey->action != MONKEY_ACTION_HIDDEN_MOVE) {
        Monkey_Hide_80036B44();
    }

    D_800B4DC8_curMonkey->action = MONKEY_ACTION_HIDDEN_MOVE;
    Monkey_RestartAnim_800331D0();
    Monkey_FindEdge_8003B8A0(D_800B4DC8_curMonkey->nodeHistory[1], D_800B4DC8_curMonkey->nodeHistory[0], (s32 *)&len);
    // Monkey_RefreshNodeDest returns nothing; the bytes read what it leaves in v0
    ret = ((s32 (*)(void))Monkey_RefreshNodeDest_800355FC)();
    D_800B4DC8_curMonkey->actionLen = len;
    D_800B4DC8_curMonkey->actionTime = 0;
    D_800B4DC8_curMonkey->avoidNode = D_800B4DC8_curMonkey->nodeHistory[1];

    if (ret == 0) {
        return 1;
    }

    return 1;
}

s32 Monkey_StartJump_80035A9C(void) {
    Monkey *p;

    p = D_800B4DC8_curMonkey;
    p->action = MONKEY_ACTION_JUMP;
    p->avoidNode = p->nodeHistory[1];
    Monkey_RestartAnim_800331D0();
    D_800B4DC8_curMonkey->animOfs = 5;
    D_800B4DC8_curMonkey->animSpan = (D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].end -
                          D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start) + 1;
    Monkey_RefreshNodeDest_800355FC();
    Monkey_SolveJump_800364DC();
    Monkey_SpawnFootEffect_80038F20();

    if (Monkey_StageKind368OrRoom46_80033A0C() != 0) {
        Monkey_QueueVoice_80033764(0xB1, 0);
        Monkey_QueueVoice_80033764(SE_JUMP, 0);
        Monkey_QueueVoice_80033764(SE_LAND, (D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].end -
                             D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start) - 1);
    } else {
        Monkey_QueueVoice_80033764(SE_MONKEY_JUMP, 3);
        Monkey_QueueVoice_80033764(0x45, (D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].end -
                             D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start) + 1);
    }

    return 1;
}

void Monkey_TakeHit_80035BF0(s16 act) {
    Vec3s pos;
    Vec3s hitPos;

    if (Monkey_IsJumping_80033C54() == 0) {
        D_800B4DC8_curMonkey->dest.vx = D_800B4DB8_monkeyTarget->posX;
        D_800B4DC8_curMonkey->dest.vy = D_800B4DB8_monkeyTarget->posY;
        D_800B4DC8_curMonkey->dest.vz = D_800B4DB8_monkeyTarget->posZ;
    }

    Monkey_SetAction_80033240(act);

    if (act == 0x30) {
        D_800B4DC8_curMonkey->hitCooldown = 0x5A;
    } else {
        D_800B4DC8_curMonkey->hitCooldown = 0x1E;
    }

    D_800B4DC8_curMonkey->bodyHitCooldown = 0x78;
    D_800B4DC8_curMonkey->contact = 0;
    Monkey_QueueVoice_80033764(0x47, 3);

    if (((D_800B4DC8_curMonkey->flags.w >> 21) & 1) == 0) {
        pos.x = D_800B4DC8_curMonkey->posX;
        pos.y = D_800B4DC8_curMonkey->posY;
        pos.z = D_800B4DC8_curMonkey->posZ;
        Sound_PlaySEAt_80087AF8(0x4E, (Vec3u *)&pos);
        D_800B4DC8_curMonkey->unk158 = 0x32;
        D_800B4DC8_curMonkey->flags.w |= MONKEY_FLAG_HIT_SOUND_PLAYED;
    }

    hitPos.x = D_800B4DC8_curMonkey->posX;
    hitPos.y = D_800B4DC8_curMonkey->posY - 0x80;
    hitPos.z = D_800B4DC8_curMonkey->posZ;
    Effect_Hit_8006B42C(PTOI(s32, &hitPos));
}

void Monkey_StartFall_80035D38(void) {
    Vec3s pos;
    Monkey *m;

    m = D_800B4DC8_curMonkey;
    Monkey_SetAction_80033240(MONKEY_ACTION_FALL);
    m->hitCooldown = 0x1E;
    m->actionTimer = 0;
    m->bodyHitCooldown = 0x78;
    m->hopBaseY = m->posY + 0x80;
    Monkey_QueueVoice_80033764(0x47, 3);

    if (!((m->flags.w >> 0x15) & 1)) {
        pos.x = D_800B4DC8_curMonkey->posX;
        pos.y = D_800B4DC8_curMonkey->posY;
        pos.z = D_800B4DC8_curMonkey->posZ;
        Sound_PlaySEAt_80087AF8(0x4E, (Vec3u *)&pos);
        m->unk158 = 0x32;
        m->flags.w |= MONKEY_FLAG_HIT_SOUND_PLAYED;
    }
}

void Monkey_Land_80035DF8(void) {
    Vec3s pos;
    Monkey *m;

    m = D_800B4DC8_curMonkey;
    Monkey_SetAction_80033240(MONKEY_ACTION_LAND);

    if (!((m->flags.w >> 0x15) & 1)) {
        pos.x = D_800B4DC8_curMonkey->posX;
        pos.y = D_800B4DC8_curMonkey->posY;
        pos.z = D_800B4DC8_curMonkey->posZ;
        Sound_PlaySEAt_80087AF8(0x4E, (Vec3u *)&pos);
        m->unk158 = 0x32;
        m->flags.w |= MONKEY_FLAG_HIT_SOUND_PLAYED;
    }
}

void Monkey_EndFly_80035E8C(void) {
    Monkey_SetAction_80033240(MONKEY_ACTION_FLY_END);
    D_800B4DC8_curMonkey->contact = 0;
    Monkey_QueueVoice_80033764(0x47, 3);
}

void Monkey_FlyHit_80035EC4(void) {
    u16 pos[3];

    pos[0] = D_800B4DC8_curMonkey->posX;
    pos[1] = D_800B4DC8_curMonkey->posY;
    pos[2] = D_800B4DC8_curMonkey->posZ;
    Monkey_SetAction_80033240(MONKEY_ACTION_FLY_HIT);
    Effect_Spawn_80069918(EFFECT_PUFF, pos);
    Effect_Spawn_80069918(EFFECT_PUFF, pos);
    Monkey_QueueVoice_80033764(0x78, 0);
    Monkey_QueueVoice_80033764(0x78, 2);
}

// Starts swim action 0x24 (edge flag 0x10, turnSteps <= 0), with the splash (Monkey_Splash_80039268) unless already swimming.
void Monkey_StartSwim_80035F3C(void) {
    if (Monkey_IsSwimming_80033C20() == 0) {
        Monkey_Splash_80039268();
    }

    Monkey_SetAction_80033240(MONKEY_ACTION_SWIM);
}

// Starts swim action 0xC (edge flag 0x10 while turnSteps > 0), with the splash (Monkey_Splash_80039268) unless already swimming.
void Monkey_StartSwimTurning_80035F74(void) {
    if (Monkey_IsSwimming_80033C20() == 0) {
        Monkey_Splash_80039268();
    }

    Monkey_SetAction_80033240(MONKEY_ACTION_SWIM_TURNING);
}

// Starts action 0x35 (edge flag 0x20000); avoidNode = nodeHistory[1].
void Monkey_StartEdgeMove35_80035FAC(void) {
    D_800B4DC8_curMonkey->avoidNode = D_800B4DC8_curMonkey->nodeHistory[1];
    Monkey_SetAction_80033240(0x35);
}

// Starts action 0x1A (edge flag 0x20); avoidNode = nodeHistory[1]; saves jumpStart in the Monkey_StageKind368OrRoom46_80033A0C mode. Room 0x24 plays loop sound 0x602D during 0x1A (Monkey_Draw).
void Monkey_StartEdgeMove1A_80035FDC(void) {
    D_800B4DC8_curMonkey->avoidNode = D_800B4DC8_curMonkey->nodeHistory[1];

    if (Monkey_StageKind368OrRoom46_80033A0C() != 0) {
        D_800B4DC8_curMonkey->jumpStart.vx = D_800B4DC8_curMonkey->posX;
        D_800B4DC8_curMonkey->jumpStart.vy = D_800B4DC8_curMonkey->posY;
        D_800B4DC8_curMonkey->jumpStart.vz = D_800B4DC8_curMonkey->posZ;
    }

    Monkey_SetAction_80033240(0x1A);
}

// Starts action 9 (edge flag 4): turnSteps = 0, avoidNode = nodeHistory[1], faces one of 8 directions from the edge parameter; posY += 0xC8 when leaving 0x35, or 0x1A outside the Monkey_StageKind368OrRoom46 mode, with climbDir 2 (climbing down).
void Monkey_StartEdgeMove09_8003603C(void) {
    s16 edgeDir;

    D_800B4DC8_curMonkey->turnSteps = 0;
    D_800B4DC8_curMonkey->avoidNode = D_800B4DC8_curMonkey->nodeHistory[1];
    Monkey_FindEdge_8003B8A0(D_800B4DC8_curMonkey->nodeHistory[1], D_800B4DC8_curMonkey->nodeHistory[0], (s32 *)&edgeDir);

    if ((((D_800B4DC8_curMonkey->action == 0x1A) && (Monkey_StageKind368OrRoom46_80033A0C() == 0)) || (D_800B4DC8_curMonkey->action == 0x35)) && (D_800B4DC8_curMonkey->climbDir == 2)) {
        D_800B4DC8_curMonkey->posY += 0xC8;
    }

    Monkey_SetAction_80033240(9);
    Monkey_SetDir8_80036BF0(edgeDir);
}

void Monkey_StartDash_800360F8(void) {
    Monkey *p = D_800B4DC8_curMonkey;

    p->avoidNode = p->nodeHistory[1];

    if (p->action != MONKEY_ACTION_DASH) {
        p->actionTime = 0;
        p->action = MONKEY_ACTION_DASH;
        Monkey_RestartAnim_800331D0();
        Monkey_QueueVoice_80033764(0x2B, 0);
    }
}

void Monkey_StartDashBrake_8003614C(void) {
    Monkey *p = D_800B4DC8_curMonkey;

    if (p->action != MONKEY_ACTION_DASH_BRAKE) {
        p->actionTime = 0;
        p->actionLen = 0x32;
        p->action = MONKEY_ACTION_DASH_BRAKE;
        p->avoidNode = p->nodeHistory[1];
        Monkey_RestartAnim_800331D0();
    }
}

void Monkey_StartDashStop_80036194(void) {
    Monkey *p = D_800B4DC8_curMonkey;

    if (p->action != MONKEY_ACTION_DASH_STOP) {
        p->action = MONKEY_ACTION_DASH_STOP;
        p->avoidNode = p->nodeHistory[1];
        Monkey_RestartAnim_800331D0();
    }
}

// True when the target is within the param-set distance +0xC[1] (target posture 0/1) or +0x1A (3x in action 0x33); 0 in the Monkey_StageKind368OrRoom46_80033A0C mode and while idle or looking (Monkey_IsIdleOrLooking) with flags bit19.
s32 Monkey_TargetNear_800361D4(void) {
    s32 flag;

    if (Monkey_StageKind368OrRoom46_80033A0C() != 0) {
        return 0;
    }

    if (Monkey_IsIdleOrLooking_80033B30() != 0) {
        if (((D_800B4DC8_curMonkey->flags.w >> 19) & 1) != 0) {
            return 0;
        }
    }

    flag = (D_800B4DB8_monkeyTarget->stateFlags & PLAYER_SIGHT_MASK) < (u32)PLAYER_SIGHT_WALK;
    if (flag != 0) {
        if (D_800B4DC8_curMonkey->targetDist < D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].sight[flag]) {
            return 1;
        }
    }

    if (D_800B4DC8_curMonkey->action == 0x33) {
        if (D_800B4DC8_curMonkey->targetDist <
            D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].sight[PLAYER_SIGHT_MARU] * 3) {
            return 1;
        }
    }

    return D_800B4DC8_curMonkey->targetDist < D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].sight[PLAYER_SIGHT_MARU];
}

void Monkey_StartIdle_80036320(void) {
    Monkey *p;
    u16 val;
    s32 len;

    Monkey_SetAction_80033240(MONKEY_ACTION_IDLE);
    val = Monkey_Rand_80032E50();
    p = D_800B4DC8_curMonkey;
    len = D_800B4DB0_monParams[p->id].idleTime;
    p->flags.w &= ~MONKEY_FLAG_ON_GUARD;
    p->idleWait = (len * 2) - ((val * 2) % len);
}

// Action 1 with no wait and flags bit19 set: the next look turns toward the target with voice Monkey_LookVoice_80035770. Used by Monkey_Think when actions 6 and 0x40 end with the monkey not alerted, and by its node-trigger tail.
void Monkey_StartLookAtTarget_800363C4(void) {
    Monkey *m;

    m = D_800B4DC8_curMonkey;
    Monkey_SetAction_80033240(MONKEY_ACTION_IDLE);
    m->idleWait = 0;
    m->flags.w = m->flags.w | MONKEY_FLAG_ON_GUARD;
}

// Randomly starts action 0x16 or 0x26 (both MonkeyAct_InPlace, variants not identified); used when Monkey_SelectNode fails and on flag-8 nodes when the target is beyond the node's distance.
void Monkey_StartRandomInPlace_80036404(void) {
    Monkey_SetAction_80033240(((Monkey_Rand_80032E50() & 1) == 0) ? 0x16 : 0x26);
}

// Starts action 0x17 and queues voice 0x46 after 30 frames (Monkey_DecideCalm's last branch, 9% of the time there).
void Monkey_StartAction17_8003643C(void) {
    Monkey *p = D_800B4DC8_curMonkey;

    if (p->action != 0x17) {
        p->action = 0x17;
        Monkey_RestartAnim_800331D0();
    }

    Monkey_QueueVoice_80033764(0x46, 0x1E);
}

void Monkey_StartHop_80036480(void) {
    Monkey *p;

    p = D_800B4DC8_curMonkey;
    if (p->action != MONKEY_ACTION_HOP) {
        p->action = MONKEY_ACTION_HOP;
        Monkey_RestartAnim_800331D0();
        D_800B4DC8_curMonkey->hopFrame = 0;
        p = D_800B4DC8_curMonkey;
        p->hopBaseY = p->posY;
        func_80036B98();
    }
}

void Monkey_SolveJump_800364DC(void) {
    VECTOR v;
    s32 dy;
    s32 a;
    s32 h;
    s32 s;
    s32 c;
    s32 t;
    s32 k;
    s32 p;
    s32 q;

    Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[1], &v);
    D_800B4DC8_curMonkey->dir.vx = -v.vx + D_800B4DC8_curMonkey->dest.vx;
    D_800B4DC8_curMonkey->dir.vy = 0;
    D_800B4DC8_curMonkey->dir.vz = D_800B4DC8_curMonkey->dest.vz - v.vz;
    D_800B4DC8_curMonkey->actionTime = 0;
    Monkey_RestartAnim_800331D0();
    D_800B4DC8_curMonkey->jumpStart.vx = D_800B4DC8_curMonkey->posX;
    D_800B4DC8_curMonkey->jumpStart.vy = D_800B4DC8_curMonkey->posY;
    D_800B4DC8_curMonkey->jumpStart.vz = D_800B4DC8_curMonkey->posZ;
    Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[0], &v);
    dy = D_800B4DC8_curMonkey->posY - v.vy;
    D_800B4DC8_curMonkey->toDest.vx = v.vx - D_800B4DC8_curMonkey->posX;
    D_800B4DC8_curMonkey->toDest.vy = 0;
    D_800B4DC8_curMonkey->toDest.vz = v.vz - D_800B4DC8_curMonkey->posZ;
    h = (u16)Vec_DistanceXZV_8003475C(&v, (VECTOR *)&D_800B4DC8_curMonkey->posX);

    if (dy >= 0 || ABS(dy) < 100) {
        if (h == 0) {
            a = 0x400;
        } else {
            if (ABS(dy) < 100) {
                dy = 0;
            }

            a = (Math_Angle_800349D4(dy, h) + 0x400) / 2;
        }
    } else {
        if (h == 0) {
            a = 0x400;
        } else {
            a = Math_Angle_800349D4(-dy, h);
            a = a * 70 / 100;
            if (a < 0x155) {
                a = 0x155;
            }
        }
    }

    if (a >= 0x3EA) {
        D_800B4DC8_curMonkey->actionLen = 30;
        D_800B4DC8_curMonkey->jumpVel.vz = 0;
        D_800B4DC8_curMonkey->jumpVel.vx = 0;
        D_800B4DC8_curMonkey->jumpVel.vy = -((dy + 0xA8C) << 12) / 30;
    } else {
        s = rsin(a);
        c = rcos(a);
        t = ABS(c * dy - s * h);
        if (t == 0) {
            D_800B4DC8_curMonkey->jumpVel.vz = 0;
            D_800B4DC8_curMonkey->jumpVel.vy = 0;
            D_800B4DC8_curMonkey->jumpVel.vx = 0;
        } else {
            k = SquareRoot0((c * 1080000) / (u32)(t * 100)) * h / 60;
            k = k * 120 / 100;
            D_800B4DC8_curMonkey->jumpVel.vy = 0;
            D_800B4DC8_curMonkey->jumpVel.vx = D_800B4DC8_curMonkey->toDest.vx;
            D_800B4DC8_curMonkey->jumpVel.vz = D_800B4DC8_curMonkey->toDest.vz;
            VectorNormal(&D_800B4DC8_curMonkey->jumpVel, &D_800B4DC8_curMonkey->jumpVel);
            p = s * s / (c * 100);
            q = (h * 300) * h / t;
            D_800B4DC8_curMonkey->jumpVel.vx *= k;
            D_800B4DC8_curMonkey->jumpVel.vz *= k;
            D_800B4DC8_curMonkey->jumpVel.vy = -(SquareRoot0(p * q) << 12);
            D_800B4DC8_curMonkey->actionLen = SquareRoot0(t * 100 / (c * 300)) * 110 / 100;
        }
    }

    Monkey_SpawnFootEffect_80038F20();
}

s32 Monkey_StartJumpPhased_80036984(void) {
    Monkey *m;
    s32 prevNode;
    MonkeyAnim *anim;

    m = D_800B4DC8_curMonkey;
    prevNode = m->nodeHistory[1];
    m->animOfs = 3;
    m->action = 0x2C;
    m->avoidNode = prevNode;
    Monkey_RestartAnim_800331D0();

    anim = D_800B4DC8_curMonkey->animTable;
    D_800B4DC8_curMonkey->animSpan = (anim[0x22].end - anim[0x22].start) + 1;
    Monkey_RefreshNodeDest_800355FC();
    Monkey_SolveJump_800364DC();
    Monkey_SpawnFootEffect_80038F20();
    Monkey_QueueVoice_80033764(SE_MONKEY_JUMP, 3);
    Monkey_QueueVoice_80033764(0x45,
                  D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].end -
                      D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start);
    return 1;
}

void Monkey_StartJumpUp_80036A54(void) {
    s32 temp;

    D_800B4DC8_curMonkey->action = MONKEY_ACTION_JUMP_UP;
    Monkey_RestartAnim_800331D0();

    D_800B4DC8_curMonkey->actionTime = 0;
    D_800B4DC8_curMonkey->animOfs = 7;
    D_800B4DC8_curMonkey->jumpStart.vx = D_800B4DC8_curMonkey->posX;
    D_800B4DC8_curMonkey->jumpStart.vy = D_800B4DC8_curMonkey->posY;
    D_800B4DC8_curMonkey->jumpStart.vz = D_800B4DC8_curMonkey->posZ;

    D_800B4DC8_curMonkey->animSpan = (D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].end -
                          D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start) + 1;

    temp = SquareRoot0(40000);
    D_800B4DC8_curMonkey->jumpVel.vz = 0;
    D_800B4DC8_curMonkey->jumpVel.vx = 0;
    D_800B4DC8_curMonkey->actionLen = temp / 10;
    D_800B4DC8_curMonkey->jumpVel.vy = D_800B4DC8_curMonkey->actionLen * 4;
    Monkey_QueueVoice_80033764(0x47, 3);
    Monkey_SpawnFootEffect_80038F20();
}

void Monkey_Hide_80036B44(void) {
    D_800B4DC8_curMonkey->popStep = 0;
    D_800B4DC8_curMonkey->flags.w = (((D_800B4DC8_curMonkey->flags.w | MONKEY_FLAG_HIDDEN) & 0xFFFCFFFF) | 0x20000);
    Monkey_CollisionOff_80033088();
    Monkey_SpawnPuff_800392BC();
}

// func_80036B98 (0x80036B98, after Monkey_Hide) stays its own file: a frozen legacy source, tools/data/legacy_asm.json.
void Monkey_SetDir8_80036BF0(s16 dir8) {
    Monkey *m = D_800B4DC8_curMonkey;
    m->dir.vx = 0;
    m->dir.vy = 0;
    m->dir.vz = 0;

    switch (dir8) {
    case 0:
    default:
        m->dir.vz = -0x1000;
        break;
    case 1:
        m->dir.vx = -0xB50;
        m->dir.vz = -0xB50;
        break;
    case 2:
        m->dir.vx = -0x1000;
        break;
    case 3:
        m->dir.vx = -0xB50;
        m->dir.vz = 0xB50;
        break;
    case 4:
        m->dir.vz = 0x1000;
        break;
    case 5:
        m->dir.vx = 0xB50;
        m->dir.vz = 0xB50;
        break;
    case 6:
        m->dir.vx = 0x1000;
        break;
    case 7:
        m->dir.vx = 0xB50;
        m->dir.vz = -0xB50;
        break;
    }
}

void Monkey_Explode_80036CA4(void) {
    Effect_Explosion_8006B450(D_800B4DC8_curMonkey->posX, D_800B4DC8_curMonkey->posY, D_800B4DC8_curMonkey->posZ);
    Monkey_QueueVoice_80033764(0x79, 0);
    Monkey_QueueVoice_80033764(0x79, 2);
}

// ---- Edge actions, attacks and decisions ---------------------------------

s32 Monkey_StartEdgeAction_80036CF0(void) {
    Monkey *p;
    u32 flags;
    u16 rnd;
    u8 ret;
    u8 c;

    p = D_800B4DC8_curMonkey;
    ret = 1;

    if ((p->flags.w >> 22) & 1) {
        return 0;
    }

    flags = p->edgeFlags;
    if (flags & MONKEY_EDGE_HIDDEN_MOVE) {
        Monkey_StartHiddenMove_80035A10();
    } else if ((flags & MONKEY_EDGE_FLY) && (D_800B4DC0_monkeyNodes[p->nodeHistory[1]].flags & MONKEY_NODE_FLY_START)) {
        Monkey_StartFly_8003583C();
    } else {
        p = D_800B4DC8_curMonkey;
        flags = p->edgeFlags;
        if (flags & 0x20) {
            Monkey_StartEdgeMove1A_80035FDC();
        } else if (flags & MONKEY_EDGE_HANG) {
            Monkey_StartEdgeMove35_80035FAC();
        } else if (flags & 8) {
            Monkey_SetAction_80033240(10);
        } else if (flags & 4) {
            Monkey_StartEdgeMove09_8003603C();
        } else if (flags & MONKEY_EDGE_SWIM) {
            if (p->turnSteps <= 0) {
                rnd = Monkey_Rand_80032E50() % 100;
                if (rnd < 100) {
                    Monkey_StartSwim_80035F3C();
                } else {
                    Monkey_StartSwimTurning_80035F74();
                }
            } else {
                Monkey_StartSwimTurning_80035F74();
            }
        } else if (flags & MONKEY_EDGE_JUMP) {
            Monkey_StartJump_80035A9C();
        } else if (flags & 0x10000) {
            Monkey_StartJumpPhased_80036984();
        } else if (flags & MONKEY_EDGE_DASH) {
            Monkey_StartDash_800360F8();
        } else if ((flags & MONKEY_EDGE_DASH_BRAKE) && p->action == MONKEY_ACTION_DASH) {
            Monkey_StartDashBrake_8003614C();
        } else {
            if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_RUN && Monkey_StageKind368OrRoom46_80033A0C() == 0) {
                rnd = Monkey_Rand_80032E50() % 100;
                if (rnd < 10 &&
                    (!(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].flags & MONKEY_NODE_ON_OBJECT) ||
                     !(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].flags & MONKEY_NODE_ON_OBJECT)) &&
                    (u32)(D_800B4DC8_curMonkey->destDist3D - 300) < 501) {
                    Monkey_StartJump_80035A9C();
                } else {
                    ret = 0;
                }
            } else {
                ret = 0;
            }
        }
    }

    if (ret != 0 && Monkey_IsJumping_80033C54() == 0) {
        c = D_800B4DC8_curMonkey->action;
        if (c != 9 && c != 0x1A && c != 0x35 &&
            !(D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_AVOID_FROM_NODE) && Monkey_StageKind368OrRoom46_80033A0C() == 0) {
            D_800B4DC8_curMonkey->avoidNode = -1;
        }
    }

    return ret;
}

s32 Monkey_AttackChance_80037088(s16 attack) {
    Monkey *m;

    m = D_800B4DC8_curMonkey;
    if (m->ignoreTargetCount <= 0) {
        return D_800B4DB0_monParams[m->id].attacks[attack].chance;
    }

    if (attack == 7) {
        return D_800B4DB0_monParams[m->id].attacks[7].chance * 100;
    }

    // other attacks while ignoreTargetCount > 0 fall off the end with no return value
}

s32 Monkey_TryAttack_8003712C(s16 slot) {
    MonParams *e;
    MonkeyAttackSlot *cfg;
    u16 rnd;

    if (slot == 1) {
        if (D_800B4DC8_curMonkey->missileCooldown != 0) {
            return 0;
        }
    }

    // the set shifted by slot * 8, so attacks[0] is attacks[slot]
    e = (MonParams *)(D_800B4DC8_curMonkey->id * 0x88 + PTOI(u32, D_800B4DB0_monParams)+ slot * 8);
    if (e->attacks[0].count == 0) {
        return 0;
    }

    if (D_800B4DC8_curMonkey->targetDist < e->attacks[0].minDist) {
        return 0;
    }

    if (e->attacks[0].maxDist < D_800B4DC8_curMonkey->targetDist) {
        return 0;
    }

    rnd = Monkey_Rand_80032E50() % 100;
    if (rnd < Monkey_AttackChance_80037088(slot)) {
        cfg = &D_800AEC94_monkeyAttackSlots[slot];
        D_800B4DC8_curMonkey->shotsLeft = cfg->repeat * D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[slot].count;

        if (slot == 1) {
            D_800B4DC8_curMonkey->missileCooldown = 0x5A;
        }

        if (Monkey_IsFlying_800339EC() == 0) {
            D_800B4DC8_curMonkey->action = cfg->action;
            if (((D_800AEA20_monkeyActionInfo[D_800B4DC8_curMonkey->action].flags >> 2) & 1) == 0) {
                D_800B4DC8_curMonkey->actionTime = 0;
                D_800B4DC8_curMonkey->actionLen = 0xC;
            }

            Monkey_RestartAnim_800331D0();

            if (slot == 0 || slot == 5) {
                D_800B4DC8_curMonkey->animFrame = D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start + 4;
                D_800B4DC8_curMonkey->animStart = D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start;
            }

            if (slot != 7) {
                return 1;
            }

            Monkey_QueueVoice_80033764(Monkey_AlertVoice_800356E0(), 0);
        }

        return 1;
    }

    return 0;
}

s32 Monkey_PickAttack_800373AC(void) {
    s32 i;
    s32 idx;

    if (D_800EC38A_playerHurtTimer != 0) {
        return 0x64;
    }

    for (i = 0; i < 0xC; i++) {
        idx = Monkey_Rand_80032E50() & 7;
        if ((D_800AEC94_monkeyAttackSlots[idx].classes & 1) && (Monkey_TryAttack_8003712C(idx) != 0)) {
            return idx;
        }
    }

    return 0x64;
}

s32 Monkey_PickRunAttack_80037440(void) {
    s32 index;
    s32 i;

    if (D_800EC38A_playerHurtTimer != 0) {
        return 0x64;
    }

    for (i = 0; i < 0xC; i++) {
        index = Monkey_Rand_80032E50() & 7;
        if (((D_800AEC94_monkeyAttackSlots[index].classes >> 1) & 1) != 0) {
            if (Monkey_TryAttack_8003712C(index) != 0) {
                return index;
            }
        }
    }

    return 0x64;
}

s32 Monkey_PickFlyAttack_800374D8(void) {
    s32 index;
    s32 i;

    if (D_800EC38A_playerHurtTimer != 0) {
        return 0x64;
    }

    for (i = 0; i < 0xC; i++) {
        index = Monkey_Rand_80032E50() & 7;
        if (((D_800AEC94_monkeyAttackSlots[index].classes >> 2) & 1) != 0) {
            if (Monkey_TryAttack_8003712C(index) != 0) {
                return index;
            }
        }
    }

    return 0x64;
}

void Monkey_DecideAlert_80037570(void) {
    u16 rnd;
    u8 flag;
    u8 cond;
    u8 c;

    c = D_800B4DC8_curMonkey->action;
    flag = 0;

    if (c == MONKEY_ACTION_SWIM_TURNING || c == MONKEY_ACTION_SWIM) {
        flag = 1;
    }

    if ((D_800B4DC8_curMonkey->flags.w >> 20) & 1) {
        return;
    }

    if (D_800B4DC8_curMonkey->alerted == 0) {
        D_800B4DC8_curMonkey->flags.b[1] = 0;
    }

    if (Monkey_StageKind368OrRoom46_80033A0C() != 0 && D_800EC410_game.transitionReq.b != TRANSITION_PLAYING) {
        if (D_800B4DC8_curMonkey->action == 0xB) {
            Monkey_RestartAnim_800331D0();
        } else {
            Monkey_SetAction_80033240(0xB);
        }

        return;
    }

    D_800B4DC8_curMonkey->alerted = 1;
    cond = (u32)(D_800B4DC8_curMonkey->targetDist - 300) < 1201;
    if (Monkey_StageKind368OrRoom46_80033A0C() == 0 && D_800B4DC8_curMonkey->action == 0xB && cond != 0) {
        Monkey_RestartAnim_800331D0();
    } else if (((D_800B4DC8_curMonkey->flags.w >> 26) & 1) && cond != 0) {
        Monkey_SetAction_80033240(0xB);
    } else if (((D_800AEA20_monkeyActionInfo[D_800B4DC8_curMonkey->action].flags >> 3) & 1) &&
               D_800B4DC8_curMonkey->shotsLeft > 0) {
        Monkey_RestartAnim_800331D0();
    } else {
        if (Monkey_StartEdgeAction_80036CF0() != 0) {
            if (flag != 0 && Monkey_IsSwimming_80033C20() == 0) {
                Monkey_Splash_80039268();
            }

            return;
        }

        if (Monkey_ActionRunning_80033A5C() != 0) {
            c = D_800B4DC8_curMonkey->action;
            if (c == MONKEY_ACTION_RUN || c == MONKEY_ACTION_RUN_ATTACK) {
                return;
            }
        }

        if (((D_800B4DC8_curMonkey->flags.w >> 23) & 1) && D_800B4DC8_curMonkey->action == MONKEY_ACTION_RUN &&
            Monkey_PickAttack_800373AC() != 100) {
            return;
        }

        c = D_800B4DC8_curMonkey->action;
        if (c == MONKEY_ACTION_RUN_ATTACK || c == MONKEY_ACTION_BANANA || c == 0x39 || D_800B4DC8_curMonkey->turnSteps > 0) {
            Monkey_SetAction_80033240(MONKEY_ACTION_RUN);
        } else {
            rnd = Monkey_Rand_80032E50() % 100;
            if (rnd < 30) {
                Monkey_SetAction_80033240(MONKEY_ACTION_RUN_ATTACK);
            } else {
                Monkey_SetAction_80033240(MONKEY_ACTION_RUN);
            }
        }
    }

    if (Monkey_IsJumping_80033C54() == 0) {
        c = D_800B4DC8_curMonkey->action;
        if (c != 9 && c != 0x1A && c != 0x35 && !(D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_AVOID_FROM_NODE) &&
            Monkey_StageKind368OrRoom46_80033A0C() == 0) {
            D_800B4DC8_curMonkey->avoidNode = -1;
        }
    }

    if (flag != 0 && Monkey_IsSwimming_80033C20() == 0) {
        Monkey_Splash_80039268();
    }
}

void Monkey_Decide_800378E0(void) {
    if (D_800B4DC8_curMonkey->alerted == 1) {
        Monkey_DecideAlert_80037570();
    } else {
        Monkey_DecideCalm_80037928();
    }
}

void Monkey_DecideCalm_80037928(void) {
    Monkey *p;
    u16 rnd;
    u8 flag;
    u8 cond;
    u8 c;

    cond = D_800B4DC8_curMonkey->alerted == 1;
    c = D_800B4DC8_curMonkey->action;
    flag = 0;

    if (c == MONKEY_ACTION_SWIM_TURNING || c == MONKEY_ACTION_SWIM) {
        flag = 1;
    }

    if ((D_800B4DC8_curMonkey->flags.w >> 20) & 1) {
        return;
    }

    if (Monkey_StageKind368OrRoom46_80033A0C() != 0) {
        Monkey_DecideAlert_80037570();
        return;
    }

    D_800B4DC8_curMonkey->alerted = 0;
    p = D_800B4DC8_curMonkey;
    if (((D_800AEA20_monkeyActionInfo[p->action].flags >> 3) & 1) && p->shotsLeft > 0) {
        Monkey_RestartAnim_800331D0();
    } else if (Monkey_StartEdgeAction_80036CF0() == 0) {
        p = D_800B4DC8_curMonkey;
        if (D_800B4DB0_monParams[p->id].speed1 == 0 && D_800B4DB0_monParams[p->id].speed2 == 0) {
            if (D_800B4DB0_monParams[p->id].sight[PLAYER_SIGHT_SEISHI] < p->targetDist &&
                (Monkey_Rand_80032E50() % 100) >= D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].idleChance) {
                Monkey_SetAction_80033240(0);
            } else {
                Monkey_StartIdle_80036320();
            }
        } else if (D_800B4DC8_curMonkey->turnSteps > 0) {
            Monkey_SetAction_80033240(MONKEY_ACTION_WALK);
        } else {
            c = D_800B4DC8_curMonkey->action;
            if (c == 0x19) {
                Monkey_SetAction_80033240(0x18);
            } else if ((c == MONKEY_ACTION_WALK || Monkey_IsLookEnd_80033BBC() != 0) &&
                       (Monkey_Rand_80032E50() % 100) < D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].idleChance) {
                Monkey_StartIdle_80036320();
            } else if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_WALK &&
                       (Monkey_Rand_80032E50() % 100) < 10) {
                if ((Monkey_Rand_80032E50() & 1) == 0) {
                    Monkey_SetAction_80033240(0x27);
                } else {
                    Monkey_SetAction_80033240(0x28);
                }
            } else if (cond != 0) {
                if (D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].sight[PLAYER_SIGHT_RUN] <
                    D_800B4DC8_curMonkey->targetDist) {
                    Monkey_SetAction_80033240(0x18);
                } else {
                    Monkey_SetAction_80033240(0x19);
                }
            } else {
                rnd = Monkey_Rand_80032E50() % 100;
                if (rnd < 9) {
                    Monkey_StartAction17_8003643C();
                } else {
                    Monkey_SetAction_80033240(MONKEY_ACTION_WALK);
                }
            }
        }
    }

    if (Monkey_IsJumping_80033C54() == 0) {
        c = D_800B4DC8_curMonkey->action;
        if (c != 9 && c != 0x1A && c != 0x35 && !(D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_AVOID_FROM_NODE) &&
            Monkey_StageKind368OrRoom46_80033A0C() == 0) {
            D_800B4DC8_curMonkey->avoidNode = -1;
        }
    }

    if (flag != 0 && Monkey_IsSwimming_80033C20() == 0) {
        Monkey_Splash_80039268();
    }
}

// ---- Routing -------------------------------------------------------------

// Cone angle from targetDist for rooms 0x29/0x43/0x35: a raw 50 below 800, 0 above 2000; in between the
// formula is already in 4096ths (568 at 800), so the value jumps at 800. Monkey_RouteAway converts the result
// again ((x << 12) / 360), Monkey_StepTowardGoal does not.
s32 Monkey_RoomConeAngle_80037D8C(void) {
    s32 value = D_800B4DC8_curMonkey->targetDist;

    if (value < 800)
        return 50;

    if (value > 2000)
        return 0;
    return (((2000 - value) / 24) << 12) / 360;
}

// Cone angle from targetDist: 0x2AA (60 deg) below 260, 0 above 3000, linear in between; used by routing to avoid links toward the target.
s32 Monkey_AvoidConeAngle_80037E0C(void) {
    s32 t;
    s32 min;
    s32 max;

    min = 260;
    max = 3000;
    t = D_800B4DC8_curMonkey->targetDist;
    if (t < min) {
        return 0x2AA;
    }

    if (t > max) {
        return 0;
    }

    return ((((max - t) * 60) / (max - min)) << 12) / 360;
}

s32 Monkey_CanTakeLink_80037EAC(s32 from, s32 to) {
    VECTOR nodePos;
    VECTOR pos;
    s32 param;
    s32 flags;

    flags = Monkey_FindEdge_8003B8A0(from, to, &param);
    if (((flags & 0x40) && Monkey_LinkMechanismOpen_800335F0(param) == 0) ||
        ((flags & 0x80) && Monkey_LinkMechanismOpen_800335F0(param) != 0) ||
        ((flags & 0x400) &&
         (pos.vx = D_800B4DC8_curMonkey->posX,
          pos.vy = D_800B4DC8_curMonkey->posY,
          pos.vz = D_800B4DC8_curMonkey->posZ,
          Monkey_NodePos_80034F18(to, &nodePos),
          param < Vec_Distance_800346A4(&pos, &nodePos)))) {
        return 0;
    }

    if ((flags & 0x1000) && D_800B4DC8_curMonkey->id != param) {
        return 0;
    }

    if ((flags & 0x200000) && D_800B4DC8_curMonkey->alerted != 1) {
        return 0;
    }

    if ((flags & 0x400000) && D_800B4DC8_curMonkey->alerted == 1) {
        return 0;
    }

    if ((flags & 0x40000) && Zako_GetStatusBySpawn_80052C6C(param) == 1) {
        return 0;
    }

    if ((D_800B4DC0_monkeyNodes[to].flags & MONKEY_NODE_GOAL_ONLY) && to != D_800B4DC8_curMonkey->goalNode) {
        return 0;
    }

    return 1;
}

void Monkey_MarkBlockedLinks_80038074(s16 node) {
    Monkey *m;
    u8 *q;
    s32 i;
    s32 count;

    m = D_800B4DC8_curMonkey;
    // q is the monkey shifted by i bytes, so these are m->linkBlocked[i]
    // (indexing linkBlocked directly changes the address arithmetic)
    i = 0x31;
    q = (u8 *)m + i;
    do {
        ((Monkey *)q)->linkBlocked[0] = 0;
        q--;
    } while (--i >= 0);

    count = D_800B4DC0_monkeyNodes[node].openLinkCount;
    for (i = 0; i < count; i++) {
        if (Monkey_CanTakeLink_80037EAC(node, Monkey_NodeLink_8003388C(node, i)) == 0) {
            q = (u8 *)m + i;
            ((Monkey *)q)->linkBlocked[0] = 1;
        }
    }
}

s32 Monkey_StepTowardGoal_80038140(s32 force) {
    s16 list[52];
    SVECTOR toTarget;
    s32 dotLimit;
    s32 i;
    s16 cnt;
    s16 best;
    s16 bestIdx;
    s16 bestId;
    s16 link;
    s16 own;
    s32 val;

    if (Monkey_StageKind368OrRoom46_80033A0C()) {
        return Monkey_NodeLink_8003388C(D_800B4DC8_curMonkey->nodeHistory[0], Monkey_Rand_80032E50() % D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].openLinkCount);
    }

    if (Monkey_IgnoreTargetDir_80032F44() != 0) {
        dotLimit = rcos(0);
    } else if (Monkey_InRoom29_35_43_800339AC()) {
        dotLimit = rcos(Monkey_RoomConeAngle_80037D8C());
    } else if ((D_800B4DC8_curMonkey->flags.w >> 26) & 1) {
        dotLimit = rcos(0x38);
    } else {
        dotLimit = rcos(Monkey_AvoidConeAngle_80037E0C());
    }

    if (Monkey_IsSwimming_80033C20()) {
        dotLimit <<= 1;
    }

    toTarget.vx = D_800B4DB8_monkeyTarget->posX - D_800B4DC8_curMonkey->posX;
    toTarget.vy = D_800B4DB8_monkeyTarget->posY - D_800B4DC8_curMonkey->posY;
    toTarget.vz = D_800B4DB8_monkeyTarget->posZ - D_800B4DC8_curMonkey->posZ;
    best = -10000;
    bestIdx = -1;
    Monkey_MarkBlockedLinks_80038074(D_800B4DC8_curMonkey->nodeHistory[0]);
    cnt = 0;

    for (i = 0; i < D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].openLinkCount; i++) {
        link = Monkey_NodeLink_8003388C(D_800B4DC8_curMonkey->nodeHistory[0], i);
        if (link != D_800B4DC8_curMonkey->avoidNode && D_800B4DC8_curMonkey->linkBlocked[i] == 0) {
            list[cnt++] = link;

            if (D_800B4DC0_monkeyNodes[link].goalField[D_800B4DC8_curMonkey->nearSlot] > best) {
                best = D_800B4DC0_monkeyNodes[link].goalField[D_800B4DC8_curMonkey->nearSlot];
                bestIdx = i;
                bestId = link;
            }
        }
    }

    own = D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].goalField[D_800B4DC8_curMonkey->nearSlot];
    if (best == 0 && own == 0) {
        if ((D_800B4DC8_curMonkey->flags.w >> 27) & 1) {
            D_800B4DC8_curMonkey->flags.w &= ~MONKEY_FLAG_GOAL_FIELD_DONE;
        }

        return -1;
    }

    if (own < best || (s16)force != 0) {
        if (bestIdx >= 0) {
            if (D_800B4DC8_curMonkey->alerted == 0 || Monkey_StageKind368OrRoom46_80033A0C() != 0 || D_800B4DC8_curMonkey->action == MONKEY_ACTION_DASH ||
                D_800B4DC8_curMonkey->linkTargetDot[bestIdx] < dotLimit) {
                return bestId;
            }
        }

        for (i = 0; i < D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].openLinkCount; i++) {
            link = Monkey_NodeLink_8003388C(D_800B4DC8_curMonkey->nodeHistory[0], i);
            if (link != D_800B4DC8_curMonkey->avoidNode && D_800B4DC8_curMonkey->linkBlocked[i] == 0) {
                val = D_800B4DC0_monkeyNodes[link].goalField[D_800B4DC8_curMonkey->nearSlot];
                if (own < val || (best == 0 && own == 0 && val == 0)) {
                    if (D_800B4DC8_curMonkey->alerted == 0 || D_800B4DC8_curMonkey->linkTargetDot[i] < dotLimit) {
                        return link;
                    }
                }
            }
        }
    }

    return -1;
}

// Its callers call it as int (s16, s16), as their bytes show.
s16 Monkey_HasOpenLink_80038628(s16 id, s32 target) {
    u16 *p;
    u16 c;
    s32 i;
    s32 v;
    s32 n;
    s32 key;

    n = D_800B4DC0_monkeyNodes[id].linkCount;

    i = 0;

    if (n != 0) {
        key = (s16)target;
        p = D_800B4DC0_monkeyNodes[id].links;
        do {
            c = *p;
            v = c & 0x3FFF;
            if (key < v) {
                return 0;
            }

            i++;

            if (v == key) {
                return c & 0x4000;
            }

            p++;
        } while (i < n);
    }

    return 0;
}

void Monkey_ReverseEdge_800386B4(void) {
    s32 cur;
    s32 prev;

    prev = D_800B4DC8_curMonkey->nodeHistory[1];
    cur = D_800B4DC8_curMonkey->nodeHistory[0];
    D_800B4DC8_curMonkey->nodeHistory[0] = prev;
    D_800B4DC8_curMonkey->nodeHistory[1] = cur;
    Monkey_RefreshNodeDest_800355FC();
}

s32 Monkey_CheckTurnBack_800386E8(void) {
    Vec3s toTarget;
    Vec3s toNode;
    VECTOR nodePos;
    Monkey *m;
    s32 cone;
    u16 node0;
    u16 node1;
    u8 slot;

    if (Monkey_StageKind368OrRoom46_80033A0C() != 0) {
        return 1;
    }

    m = D_800B4DC8_curMonkey;
    if (m->nodeHistory[0] == m->avoidNode) {
        Monkey_ReverseEdge_800386B4();
        return 1;
    }

    if (m->nodeHistory[1] == m->avoidNode) {
        return 1;
    }

    if (((s32 (*)(s16, s16))Monkey_HasOpenLink_80038628)(m->nodeHistory[0], m->nodeHistory[1]) == 0) {
        return 1;
    }

    if (((s32 (*)(s16, s16))Monkey_HasOpenLink_80038628)(D_800B4DC8_curMonkey->nodeHistory[1], D_800B4DC8_curMonkey->nodeHistory[0]) == 0) {
        // Monkey_ReverseEdge returns nothing; the bytes return what it leaves in v0
        return ((s32 (*)(void))Monkey_ReverseEdge_800386B4)();
    }

    if (Monkey_InRoom29_35_43_800339AC() != 0) {
        cone = Monkey_RoomConeAngle_80037D8C();
    } else {
        cone = Monkey_AvoidConeAngle_80037E0C();
    }

    toTarget.x = D_800B4DB8_monkeyTarget->posX - D_800B4DC8_curMonkey->posX;
    toTarget.y = 0;
    toTarget.z = D_800B4DB8_monkeyTarget->posZ - D_800B4DC8_curMonkey->posZ;
    node0 = D_800B4DC8_curMonkey->nodeHistory[0];
    slot = D_800B4DC8_curMonkey->nearSlot;
    node1 = D_800B4DC8_curMonkey->nodeHistory[1];
    if (D_800B4DC0_monkeyNodes[node0].goalField[slot] < D_800B4DC0_monkeyNodes[node1].goalField[slot]) {
        Monkey_NodePos_80034F18(node1, (VECTOR *)&nodePos);
        toNode.x = *(u16 *)&nodePos.vx - D_800B4DC8_curMonkey->posX;
        toNode.y = 0;
        toNode.z = *(u16 *)&nodePos.vz - D_800B4DC8_curMonkey->posZ;

        if (Monkey_IgnoreTargetDir_80032F44() != 0) {
            Monkey_ReverseEdge_800386B4();
            return 1;
        }

        if (Vec_DotXZ_800348EC(&toTarget, &toNode) < rcos(cone)) {
            Monkey_ReverseEdge_800386B4();
            return 1;
        }
    } else {
        Monkey_NodePos_80034F18(node0, (VECTOR *)&nodePos);
        toNode.x = *(u16 *)&nodePos.vx - D_800B4DC8_curMonkey->posX;
        toNode.y = 0;
        toNode.z = *(u16 *)&nodePos.vz - D_800B4DC8_curMonkey->posZ;

        if (Monkey_IgnoreTargetDir_80032F44() != 0 || Vec_DotXZ_800348EC(&toTarget, &toNode) < rcos(cone)) {
            return 1;
        }
    }

    return 0;
}

void Monkey_AvoidTargetEdge_80038934(void) {
    s16 dot0;
    s16 dot1;
    s32 cur;
    s32 next;
    s32 tgt;
    Monkey *m;

    m = D_800B4DC8_curMonkey;
    cur = m->nodeHistory[0];
    tgt = m->avoidNode;
    if (cur == tgt) {
        Monkey_ReverseEdge_800386B4();
        return;
    }

    next = m->nodeHistory[1];
    if (next == tgt) {
        return;
    }

    if (((s32 (*)(s16, s16))Monkey_HasOpenLink_80038628)(cur, next) == 0) {
        return;
    }

    if (((s32 (*)(s16, s16))Monkey_HasOpenLink_80038628)(D_800B4DC8_curMonkey->nodeHistory[1], D_800B4DC8_curMonkey->nodeHistory[0]) == 0) {
        Monkey_ReverseEdge_800386B4();
        return;
    }

    if ((Monkey_Rand_80032E50() % 10) < 7) {
        return;
    }

    // Monkey_TargetEdgeDots returns nothing; the bytes test what it leaves in v0 (the second dot)
    if (((s32 (*)(s16 *, s16 *))Monkey_TargetEdgeDots_8003B554)(&dot0, &dot1) == 0) {
        return;
    }

    if (dot0 > rcos(0x2AA)) {
        if (dot0 > dot1) {
            Monkey_ReverseEdge_800386B4();
        }
    }
}

s32 Monkey_RouteGoal_80038A3C(s16 force, s16 forceStep) {
    s16 next;

    Monkey_UpdateDest_80035494();

    if ((force != 0) || (Monkey_ReachedDest_8003518C() != 0)) {
        next = Monkey_StepTowardGoal_80038140(forceStep);
        if (next == -1) {
            return 0;
        }

        Monkey_PushNode_800350A0(next);
        return 1;
    }

    return Monkey_CheckTurnBack_800386E8();
}

s32 Monkey_RouteAway_80038ABC(s16 force, s16 takeBest) {
    s32 lim;
    s16 i;
    s16 link;
    s16 best;
    s16 bestNode;
    s16 score;

    lim = rcos(0x2AA);
    Monkey_MarkBlockedLinks_80038074(D_800B4DC8_curMonkey->nodeHistory[0]);

    if (D_800B4DC8_curMonkey->alerted == 0) {
        for (i = 0; i < D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].openLinkCount; i++) {
            link = Monkey_NodeLink_8003388C(D_800B4DC8_curMonkey->nodeHistory[0], i);
            if (link != D_800B4DC8_curMonkey->avoidNode && D_800B4DC8_curMonkey->linkBlocked[i] != 1) {
                Monkey_PushNode_800350A0(link);
                return 1;
            }
        }

        Monkey_RefreshNodeDest_800355FC();
        return 0;
    }

    if (Monkey_InRoom29_35_43_800339AC() != 0) {
        lim = rcos((Monkey_RoomConeAngle_80037D8C() << 12) / 360);
    }

    Monkey_UpdateDest_80035494();

    if (force != 0 || Monkey_ReachedDest_8003518C() != 0) {
        Monkey_ScoreLinks_8003AC74(D_800B4DC8_curMonkey->nodeHistory[0]);
        best = 0x2000;
        bestNode = -1;

        for (i = 0; i < D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].openLinkCount; i++) {
            link = Monkey_NodeLink_8003388C(D_800B4DC8_curMonkey->nodeHistory[0], i);
            if (link == D_800B4DC8_curMonkey->avoidNode || D_800B4DC8_curMonkey->linkBlocked[i] == 1) {
                continue;
            }

            score = D_800B4DC8_curMonkey->linkTargetDot[i];
            if (score < lim && Monkey_Rand_80032E50() % 100 < 5) {
                best = score;
                bestNode = link;
                break;
            }

            if (score < best) {
                best = score;
                bestNode = link;
            }
        }

        if (takeBest == 0 && !(best < lim)) {
            Monkey_RefreshNodeDest_800355FC();
            return 0;
        }

        if (bestNode >= 0) {
            Monkey_PushNode_800350A0(bestNode);
            return 1;
        }

        if (D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].openLinkCount == 0) {
            return 0;
        }

        for (i = 0; i < D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].openLinkCount; i++) {
            link = Monkey_NodeLink_8003388C(D_800B4DC8_curMonkey->nodeHistory[0], i);
            if (link != D_800B4DC8_curMonkey->avoidNode && D_800B4DC8_curMonkey->linkBlocked[i] != 1) {
                Monkey_PushNode_800350A0(link);
                return 1;
            }
        }

        Monkey_RefreshNodeDest_800355FC();
        return 0;
    }

    Monkey_AvoidTargetEdge_80038934();
    return 1;
}

// ---- Effects -------------------------------------------------------------

// Every 3rd frame spawns effect 9 at the monkey's position with y - 0x20 while the param set's Speed2 is non-zero, except in actions 0x1A/0x35/0xC/0x24;
// called by Monkey_StartJump, Monkey_StartJumpPhased, Monkey_StartJumpUp, Monkey_SolveJump, Monkey_StartNotice and MonkeyAct_MoveAlert (actions 3/8).
void Monkey_SpawnFootEffect_80038F20(void) {
    Vec3s pos;
    Monkey *m;
    u8 act;

    if (D_800AEC40_monkeyClock % 3 != 0) {
        return;
    }

    m = D_800B4DC8_curMonkey;
    if (D_800B4DB0_monParams[m->id].speed2 == 0) {
        return;
    }

    act = m->action;
    if (act == 0x1A) {
        return;
    }

    if (act == 0x35) {
        return;
    }

    if (Monkey_IsSwimming_80033C20() != 0) {
        return;
    }

    pos.x = D_800B4DC8_curMonkey->posX;
    pos.y = D_800B4DC8_curMonkey->posY - 0x20;
    pos.z = D_800B4DC8_curMonkey->posZ;
    Effect_Spawn_80069918(9, &pos);
}

// Spawns 6 smoke puffs (effect 7: a dense dark cloud in the running game) at random offsets around the monkey (x/z -99..+100, y -149..+50); MonkeyAct_Fly while damaged (hp <= 400) and in action 0x20.
void Monkey_SpawnSmokeBurst_80038FF8(void) {
    Vec3s pos;
    Vec3s at;
    s32 i;

    pos.x = D_800B4DC8_curMonkey->posX;
    pos.y = D_800B4DC8_curMonkey->posY;
    pos.z = D_800B4DC8_curMonkey->posZ;

    for (i = 0; i < 6; i++) {
        at.x = pos.x - ((Monkey_Rand_80032E50() % 200) - 100);
        at.y = pos.y - ((Monkey_Rand_80032E50() % 200) - 50);
        at.z = pos.z - ((Monkey_Rand_80032E50() % 200) - 100);
        Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &at);
    }
}

// Spawns one smoke puff (effect 7: dark smoke in the running game) at a random offset around the monkey; MonkeyAct_Fly while hp < 1000.
void Monkey_SpawnSmoke_80039118(void) {
    Vec3s pos;
    Vec3s at;

    pos.x = D_800B4DC8_curMonkey->posX;
    pos.y = D_800B4DC8_curMonkey->posY;
    pos.z = D_800B4DC8_curMonkey->posZ;
    at.x = pos.x - ((Monkey_Rand_80032E50() % 200) - 100);
    at.y = pos.y - ((Monkey_Rand_80032E50() % 200) - 50);
    at.z = pos.z - ((Monkey_Rand_80032E50() % 200) - 100);
    Effect_Spawn_80069918(EFFECT_SMOKE_DARK, &at);
}

// Spawns small bubbles (effect 0x14, seen rising from the underwater monkey in the running game) at the monkey; Monkey_Think in swim actions 0xC/0x24 for 10 of every 50 frames.
void Monkey_SpawnSwimBubbles_80039220(void) {
    u16 pos[3];

    pos[0] = D_800B4DC8_curMonkey->posX;
    pos[1] = D_800B4DC8_curMonkey->posY;
    pos[2] = D_800B4DC8_curMonkey->posZ;
    Effect_Spawn_80069918(0x14, pos);
}

// Splash on entering/leaving the swim actions 0xC/0x24: effect 0x100 at the monkey and voice 0x72 (delay 1), the pair Player_SplashIn uses.
void Monkey_Splash_80039268(void) {
    u16 pos[3];

    pos[0] = D_800B4DC8_curMonkey->posX;
    pos[1] = D_800B4DC8_curMonkey->posY;
    pos[2] = D_800B4DC8_curMonkey->posZ;
    Effect_Spawn_80069918(EFFECT_SPLASH, pos);
    Monkey_QueueVoice_80033764(SE_SPLASH, 1);
}

// Spawns effect 5 at the monkey; called by Monkey_Hide_80036B44 and func_80036B98 (its counterpart: clears flag 0x40000000, sets 0x10000, collision on).
void Monkey_SpawnPuff_800392BC(void) {
    u16 pos[3];

    pos[0] = D_800B4DC8_curMonkey->posX;
    pos[1] = D_800B4DC8_curMonkey->posY;
    pos[2] = D_800B4DC8_curMonkey->posZ;
    Effect_Spawn_80069918(EFFECT_PUFF, pos);
}

// ---- Hits, visibility, room setup, the lamp and drawing ------------------

// Returns bits 28-31 of the word at obj+0x50 (the contact word of a collision object, include/collision.h).
s32 Obj_ContactKind_80039304(Monkey *obj) {
    s32 word = obj->contact;
    return (word >> 28) & 0xF;
}

s32 Monkey_CheckHit_80039310(void) {
    s32 kind;
    u8 mode;

    kind = Obj_ContactKind_80039304(D_800B4DC8_curMonkey);
    mode = D_800B4DC8_curMonkey->action;
    if (((mode == MONKEY_ACTION_FLY) || (mode == MONKEY_ACTION_FLY_HIT)) && (kind == 8)) {
        D_800B4DC8_curMonkey->hitKind = 0;
        return 0;
    }

    D_800B4DC8_curMonkey->hitKind = kind;

    if ((kind == 8) || (kind == 1) || (kind == 0xB) || (kind == 0xA)) {
        return 1;
    }

    if (kind != 3) {
        return 0;
    }

    if ((D_800B4DC8_curMonkey->action == MONKEY_ACTION_WALK) || (Monkey_IsIdleOrLooking_80033B30() != 0) || (D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_FALL_OFF)) {
        if (D_800B4DC8_curMonkey->bodyHitCooldown <= 0) {
            return 1;
        }
    }

    return 0;
}

s32 Monkey_IsOffscreen_80039404(void) {
    Vec3s pos;
    ScreenOut scr;
    s32 temp;
    u16 x;
    s32 y;
    s32 y2;
    u8 t;

    t = D_800B4DC8_curMonkey->state;
    if (t == MONKEY_STATE_NOT_YET_NEAR || t == MONKEY_STATE_GONE) {
        return 1;
    }

#ifdef APE_NATIVE
    if (Vec_DistanceXZ_800345F4((VECTOR *)&D_800B4DC8_curMonkey->posX, (SVECTOR *)D_800F4670_cameraEye) >= ws_draw_dist_scale(0x1771)) {
#else
    if (Vec_DistanceXZ_800345F4((VECTOR *)&D_800B4DC8_curMonkey->posX, (SVECTOR *)D_800F4670_cameraEye) >= 0x1771) {
#endif
        return 1;
    }

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    pos.x = D_800B4DC8_curMonkey->posX;
    pos.y = D_800B4DC8_curMonkey->posY;
    pos.z = D_800B4DC8_curMonkey->posZ;
    temp = RotTransPers(&pos, &scr, &scr.a, &scr.b);
    x = scr.x;
    D_800B4DC8_curMonkey->screenX = x;
    y = scr.y;
    pos.x = D_800B4DC8_curMonkey->posX;
    pos.y = D_800B4DC8_curMonkey->posY - 0x190;
    pos.z = D_800B4DC8_curMonkey->posZ;
    RotTransPers(&pos, &scr, &scr.a, &scr.b);
    // y2 is never read; the s32 store makes scr.y a signed lh, needed for the byte match
    D_800B4DC8_curMonkey->screenY = y2 = scr.y;

#ifdef APE_NATIVE
    {
        s32 x_bound = ws_cull_x(0x1E5);
        s32 x_off   = 0x32 + (x_bound - 0x1E5) / 2;
        if ((u32)(x + x_off) < (u32)x_bound && (s16)y >= -0x19 && (s16)y < 0x11A && temp > 0) {
            return 0;
        }
    }
#else
    if ((u16)(x + 0x32) < 0x1E5 && (s16)y >= -0x19 && (s16)y < 0x11A && temp > 0) {
        return 0;
    }
#endif

    return 1;
}

// Returns animTable of monkey 0 +0xC8/+0xCA and D_800EC410_game.monkeyData + header +0x20; no callers.
void Monkey_GetBankAAndAnim25Range_80039550(s32 *outData, u16 *outStart, u16 *outEnd) {
    *outStart = D_800E55C0_monkeys[0].animTable[25].start;
    *outEnd = D_800E55C0_monkeys[0].animTable[25].end;
    *outData = D_800EC410_game.monkeyData + D_800B4DD4_monkeyHeader->animAOfs;
}

// Room setup for monkeys: clears the 8 slots of D_800E55C0_monkeys and the near
// set, then creates the room's monkeys from the room header (D_800EC410_game+0x8248);
// too many prints "Error!!! Too many monkeys in one area. Max is %d".
void Monkeys_InitRoom_800395AC(void) {
    s32 i;
    s32 j;
    s32 k;
    s32 n;
#ifdef APE_NATIVE
    uintptr_t base;
#else
    s32 base;
#endif
    MonkeyRoutes *p;
    u8 *data;

    D_800AEC3C_monkeyTick = 0;
    Monkeys_ClearVoiceQueue_80033728();
    D_800B4DB8_monkeyTarget = (MonkeyTarget *)&D_800EC2A0_player;

    for (i = 0; i < 8; i++) {
#ifdef APE_NATIVE
        Mem_ZeroWords_80032728((int *)&D_800E55C0_monkeys[i], sizeof(Monkey) / 4);
#else
        Mem_ZeroWords_80032728((int *)&D_800E55C0_monkeys[i], 0x94);
#endif
    }

    for (i = 0; i < 4; i++) {
        D_800E55B0_nearMonkeys[i] = 0;
    }

    if (D_800A8B38_demoPlaying != 0 || Monkey_StageKind368OrRoom46_80033A0C() != 0) {
        D_800B4DD0_monkeyRand = 0;
    } else {
        D_800B4DD0_monkeyRand = VSync(-1) * 8991;
    }

    D_800B4DD4_monkeyHeader = (MonkeyHeader *)D_800EC410_game.monkeyData;
    D_800B4DB0_monParams = D_800B4DD4_monkeyHeader->params;

    for (i = 0; i < 8; i++) {
        D_800E55C0_monkeys[i].state = MONKEY_STATE_GONE;
    }

    if (D_800B4DD4_monkeyHeader->unk0 != 0x11) {
        D_800EC410_game.totalMonkeys = 0;
        D_800AEC46_aliveMonkeys = 0;
        D_800B4DB4_noMonkeyData = 1;
        return;
    }

    D_800B4DB4_noMonkeyData = 0;

    if (D_800B4DD4_monkeyHeader->aliveMonkeys >= 5) {
        printf(D_800A4A10_strTooManyMonkeys, 4);
        D_800AEC46_aliveMonkeys = 4;
    } else {
        D_800AEC46_aliveMonkeys = D_800B4DD4_monkeyHeader->aliveMonkeys;
    }

    base = D_800EC410_game.monkeyData;
    D_800EC410_game.monkeyLods[0] = base + D_800B4DD4_monkeyHeader->lod0Ofs;
    D_800EC410_game.monkeyLods[1] = base + D_800B4DD4_monkeyHeader->lod1Ofs;
    D_800EC410_game.monkeyLods[2] = base + D_800B4DD4_monkeyHeader->lod2Ofs;
    D_800EC410_game.monkeyLods[3] = base + D_800B4DD4_monkeyHeader->lod3Ofs;
    D_800EC410_game.monkeyAnimA = base + D_800B4DD4_monkeyHeader->animAOfs;
    D_800EC410_game.monkeyAnimB = base + D_800B4DD4_monkeyHeader->animBOfs;
    D_800AEC44_initialAliveMonkeys = D_800AEC46_aliveMonkeys;
    p = (MonkeyRoutes *)(base + D_800B4DD4_monkeyHeader->routesOfs);
    if (p != 0) {
        D_800B4DCC_monkeyRoutes = p;
#ifdef APE_NATIVE
        {
            s32 nc = (u32)(p->linksOfs - 0x488) / 24;
            u8 *raw = (u8 *)(p + 1);
            MonkeyNode *nn = (MonkeyNode *)malloc(nc * sizeof(MonkeyNode));
            for (i = 0; i < nc; i++) {
                nn[i].flags       = *(u32 *)(raw + 0);
                nn[i].x           = *(s16 *)(raw + 4);
                nn[i].y           = *(s16 *)(raw + 6);
                nn[i].z           = *(s16 *)(raw + 8);
                nn[i].linkCount   = *(u8  *)(raw + 0xA);
                nn[i].openLinkCount = *(u8 *)(raw + 0xB);
                nn[i].links       = NULL;
                nn[i].param       = *(s16 *)(raw + 0x10);
                nn[i].param2      = *(u16 *)(raw + 0x12);
                memcpy(nn[i].goalField, raw + 0x14, 4);
                raw += 24;
            }
            D_800B4DC0_monkeyNodes = nn;
            D_800B4DD8_monkeyNodeCount = nc;
        }
#else
        D_800B4DC0_monkeyNodes = (MonkeyNode *)(p + 1); // the node table follows the route block
        D_800B4DD8_monkeyNodeCount = (u32)(p->linksOfs - 0x488) / 24;
#endif
        data = (u8 *)p + p->linksOfs;
        D_800B4DE0_monkeyEdgeCount = p->edgeCount;
        D_800B4DDC_monkeyEdges = (MonkeyEdge *)((u8 *)p + p->edgesOfs);
    }

    for (i = 0; i < 8; i++) {
        if (D_800B4DCC_monkeyRoutes->startNodes[i][0] == -1) {
            break;
        }
    }

    D_800EC410_game.totalMonkeys = (n = i < 0 ? 0 : i);
    D_800AEC48_roomMonkeyCount = n;

    for (i = 0; i < 8; i++) {
        D_800E55C0_monkeys[i].state = MONKEY_STATE_GONE;
    }

    for (i = 0; i < D_800AEC48_roomMonkeyCount; i++) {
        for (j = 0; j < 8; j++) {
            if (D_800B4DCC_monkeyRoutes->startNodes[i][j] == -1) {
                break;
            }
        }

        D_800E55C0_monkeys[i].startNodeCount = j;
    }

    for (i = 0; i < D_800AEC48_roomMonkeyCount; i++) {
        for (j = 0; j < 8; j++) {
            if (D_800B4DCC_monkeyRoutes->goalNodes[i][j][0] == -1) {
                D_800E55C0_monkeys[i].goalGroupCount = j;
                break;
            }

            for (k = 0; i < 8; k++) {
                if (D_800B4DCC_monkeyRoutes->goalNodes[i][j][k] == -1) {
                    break;
                }
            }

            D_800E55C0_monkeys[i].groupGoalCount[j] = k;
        }

        if (j == 8) {
            D_800E55C0_monkeys[i].goalGroupCount = j;
        }
    }

#ifndef APE_NATIVE
    DebugMenu_SetupMonCount_80043080();
    DebugMenu_SetupMonParams_80043110(0);
#endif

    if (D_800EC410_game.totalMonkeys > 0) {
        for (i = 0; i < D_800B4DD8_monkeyNodeCount; i++) {
            D_800B4DC0_monkeyNodes[i].links = (u16 *)data;
            data += D_800B4DC0_monkeyNodes[i].linkCount * 2;
        }

        for (i = 0; i < D_800AEC48_roomMonkeyCount; i++) {
            D_800B4DC8_curMonkey = &D_800E55C0_monkeys[i];
            // called with int state and slot, as the bytes show (Monkey_Init takes them as u8)
            Monkey_Init_8003A434(i, 0, 0);
        }

        Monkeys_RestoreStates_80033318();
        D_800AEC46_aliveMonkeys = D_800EC410_game.totalMonkeys > D_800AEC46_aliveMonkeys ? D_800AEC46_aliveMonkeys : D_800EC410_game.totalMonkeys;
        Monkeys_SelectNearest_800426E4();
    }
}

void Monkey_UpdateTargetInfo_80039B50(void) {
    if (Monkey_IsIdleOrLooking_80033B30() == 0) {
        Monkey_UpdateDest_80035494();
    }

    D_800B4DC8_curMonkey->targetDist = Vec_Distance_800346A4((VECTOR *)&D_800B4DC8_curMonkey->posX, (VECTOR *)&D_800B4DB8_monkeyTarget->posX);
    D_800B4DC8_curMonkey->targetAngle = Monkey_TargetAngle_8003457C();
}

// Helmet-lamp CLUT offset: LAMP_YELLOW (flags bit 19, or alerted with at least one lost-sight check: Monkey_LostSightLimit() - flags.b[1] < 2), LAMP_BLUE (calm) or LAMP_RED (alerted); Monkey_UpdateLamp_80039C58 stores it in lampClut, which Monkey_Draw adds to the clut offset.
s32 Monkey_LampColour_80039BB0(void) {
    s32 one;
    if ((D_800B4DC8_curMonkey->alerted == (one = 1) && Monkey_LostSightLimit_80033020() - D_800B4DC8_curMonkey->flags.b[1] < 2) || ((D_800B4DC8_curMonkey->flags.w >> 19) & 1)) {
        return LAMP_YELLOW;
    }

    if (D_800B4DC8_curMonkey->alerted == 0) {
        return LAMP_BLUE;
    } else if (D_800B4DC8_curMonkey->alerted == one) {
        return LAMP_RED;
    }

    // alerted other than 0 or 1 falls off the end with no return value
}

// Updates lampClut from Monkey_LampColour_80039BB0 (lampFlash = 10 on change) and calls Effect_DrawGlow_8006AC50 with colour 0/1/2 and a flash flag
// (lampFlash > 0, action flag bit 3, hit reaction, or idle/looking) at bone D_800F47F0_poseMats[6] (+ (0,100,0) rotated, y + 0xDC) for LOD 0-2,
// pos with y + 10 for LOD 3, else pos; from Monkey_Draw.
void Monkey_UpdateLamp_80039C58(void) {
    SVECTOR v;
    s32 r;
    s32 a;
    s32 b;

    r = Monkey_LampColour_80039BB0();
    if (D_800B4DC8_curMonkey->lampClut != r) {
        D_800B4DC8_curMonkey->lampFlash = 10;
    }

    D_800B4DC8_curMonkey->lampClut = r;

    switch (r) {
    case LAMP_YELLOW:
        a = 1;
        break;
    case LAMP_RED:
        a = 2;
        break;
    case LAMP_BLUE:
    default:
        a = 0;
        break;
    }

    if (D_800B4DC8_curMonkey->lampFlash > 0 || ((D_800AEA20_monkeyActionInfo[D_800B4DC8_curMonkey->action].flags >> 3) & 1)) {
        b = 1;
    } else if (Monkey_IsHitReacting_80033CA0() != 0 || Monkey_IsIdleOrLooking_80033B30() != 0) {
        b = 1;
    } else {
        b = 0;
    }

    switch (D_800B4DC8_curMonkey->lod) {
    case 0:
    case 1:
    case 2:
        v.vx = 0;
        v.vy = 100;
        v.vz = 0;
        ApplyMatrixSV(&D_800F47F0_poseMats[6], &v, &v);
        v.vx += D_800F47F0_poseMats[6].t[0];
        v.vy += D_800F47F0_poseMats[6].t[1] + 0xDC;
        v.vz += D_800F47F0_poseMats[6].t[2];
        break;
    case 3:
        v.vx = D_800B4DC8_curMonkey->posX;
        v.vy = D_800B4DC8_curMonkey->posY + 10;
        v.vz = D_800B4DC8_curMonkey->posZ;
        break;
    default:
        v.vx = D_800B4DC8_curMonkey->posX;
        v.vy = D_800B4DC8_curMonkey->posY;
        v.vz = D_800B4DC8_curMonkey->posZ;
        break;
    }

    Effect_DrawGlow_8006AC50(&v, a, b);
    D_800B4DC8_curMonkey->lampFlash--;
}

void Monkey_DrawAttached_80039E70(GadgetModel *mdl) {
    Model_ProjectRigid_800161E0(mdl, &D_800E9D20_boneMats[mdl->model->bone], D_800E7DC0_projVerts);
    Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)mdl);
}

// Draws D_800B4DC8_curMonkey (state 4, or state 3 when catchFlash % 3 == 0): builds
// its bone matrices (scaled while popStep <= 0), projects and draws the model (with the
// helmet-lamp CLUT unless LOD (+0xD5) is 3 or in the Monkey_StageKind368OrRoom46 mode),
// then the attached models: model 8 in room 0x46, a propeller model in room 0x24, one per
// attack slot with a nonzero count (not in actions 0x1E/0x20) and the variant's model.
// In room 0x24 it keeps loop sound 0x602D playing while the action (+0x78) is 0x1A.
void Monkey_Draw_80039EF4(void) {
    VECTOR v;
    GadgetModel *snd;
    s16 i;
    s32 k;
    u32 *a;

    if (D_800B4DC8_curMonkey->state == MONKEY_STATE_ACTIVE || (D_800B4DC8_curMonkey->state == MONKEY_STATE_CAUGHT && (D_800B4DC8_curMonkey->catchFlash % 3) == 0)) {
        if (Monkey_IsSwimming_80033C20() != 0) {
            Matrix_FromDir_8001486C(&D_800B4DC8_curMonkey->dir, D_800B4DC8_curMonkey->boneMats);
        } else {
            Matrix_FromDirXZ_80014824((u16 *)&D_800B4DC8_curMonkey->dir, (u16 *)D_800B4DC8_curMonkey->boneMats);
        }

        if (D_800B4DC8_curMonkey->popStep <= 0) {
            k = D_800B4DC8_curMonkey->popStep;

            if ((D_800B4DC8_curMonkey->flags.h[1] & 3) == 2) {
                v.vx = v.vy = v.vz = rcos(k << 10);
            } else if ((D_800B4DC8_curMonkey->flags.h[1] & 3) == 1) {
                v.vx = v.vy = v.vz = rsin(k << 10);
            }

            if ((D_800B4DC8_curMonkey->flags.h[1] & 3) == 1 || (D_800B4DC8_curMonkey->flags.h[1] & 3) == 2) {
                ScaleMatrix(D_800B4DC8_curMonkey->boneMats, &v);
            }
        }

        Model_BuildBoneMats_80015524((SkinnedModel *)D_800B4DC8_curMonkey, 3);
        Model_ProjectVerts_80016A80((SkinnedModel *)D_800B4DC8_curMonkey);

        if (Monkey_StageKind368OrRoom46_80033A0C() != 0) {
            Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)D_800B4DC8_curMonkey);
        } else if (D_800B4DC8_curMonkey->lod == 3) {
            Model_DrawWithClut_80017DB4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)D_800B4DC8_curMonkey, 0);
        } else {
            Monkey_UpdateLamp_80039C58();
            a = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
            Model_DrawWithClut_80017DB4(a + 4, D_800E7DC0_projVerts, (BoundModel *)D_800B4DC8_curMonkey,
                          D_800B4DC8_curMonkey->lampClut + D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].variant);
        }

        if (D_800EC410_game.room == ROOM_AMUSEB1) {
            Monkey_DrawAttached_80039E70(&D_800F4770_monkeyAttachModel8);
        }

        if (D_800EC410_game.room == ROOM_DIMB1) {
            if (D_800B4DC8_curMonkey->action == 0x1A) {
                snd = &D_800EC240_propellerFlyModel;

                if (D_800B4DC8_curMonkey->loopSnd1 == -1) {
                    D_800B4DC8_curMonkey->loopSnd1 = Sound_StartLoop_8008839C(1, 0x602D, D_800B4DC8_curMonkey->id);
                }
            } else {
                snd = &D_800EC180_propellerModel;

                if (D_800B4DC8_curMonkey->loopSnd1 != -1) {
                    Sound_StopLoop_800881A8(0x602D, D_800B4DC8_curMonkey->loopSnd1);
                    D_800B4DC8_curMonkey->loopSnd1 = -1;
                }
            }

            Monkey_DrawAttached_80039E70(snd);
        }

        if (D_800B4DC8_curMonkey->action != MONKEY_ACTION_FLY && D_800B4DC8_curMonkey->action != MONKEY_ACTION_FLY_HIT) {
            for (i = 0; i < 8; i++) {
                if (D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[i].count != 0) {
                    k = D_800AEC94_monkeyAttackSlots[i].model;
                    if (k != -1) {
                        Monkey_DrawAttached_80039E70(&D_800F46F0_monkeyAttachModels[k]);
                    }
                }
            }
        }

        if (Monkey_StageKind368OrRoom46_80033A0C() == 0 && D_800B4DC8_curMonkey->lod != 3) {
            Monkey_DrawAttached_80039E70(&D_800F46F0_monkeyAttachModels[D_800AECD8_variantAttachModel[D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].variant >> 6]]);
        }
    }
}

// Stub, returns 0; called by Monkeys_Update on each pass that has monkey data and totalMonkeys > 0.
int Monkeys_ReturnZero_8003A354(void)
{
    return 0;
}

// Level of detail for D_800B4DC8_curMonkey: XZ distance to the camera position
// D_800F4670_cameraEye < 1000 -> 0, < 2000 -> 1, else 2 (0 whenever D_800E69C8_camRadarView == 1);
// actions (+0x78) 0x1E / 0x20 force 3. A change swaps in model
// D_800EC410_game+0x81AC[lod] and records it at +0xD5. Called by Monkey_Init and every third
// frame per monkey, staggered by its nearSlot (Monkeys_UpdateNear).
void Monkey_SelectLOD_8003A35C(void) {
    s32 temp;
    u8 old;
    s32 mode;
    u8 state;

    state = D_800B4DC8_curMonkey->action;
    old = D_800B4DC8_curMonkey->lod;

    if ((state == MONKEY_ACTION_FLY) || (state == MONKEY_ACTION_FLY_HIT)) {
        mode = 3;
        D_800B4DC8_curMonkey->height = 0x100;
    } else {
        temp = Vec_DistanceXZ_800345F4((VECTOR *)&D_800B4DC8_curMonkey->posX, (SVECTOR *)D_800F4670_cameraEye);
        if ((D_800E69C8_camRadarView == 1) || (temp < 0x3E8)) {
            mode = 0;
        } else if (temp < 0x7D0) {
            mode = 1;
        } else {
            mode = 2;
        }
    }

    if (old != mode) {
        Model_Bind_80015AE0((SkinnedModel *)D_800B4DC8_curMonkey, (u8 *)D_800EC410_game.monkeyLods[mode]);
        D_800B4DC8_curMonkey->lod = mode;
    }
}

// ---- Spawning, goals, node selection and edges ---------------------------

void Monkey_Init_8003A434(s16 monId, u8 startState, u8 slot) {
    VECTOR pos;
    s32 i;
    s32 k;
    s32 node;
    u16 cur;

    D_800B4DC8_curMonkey->id = monId;
    D_800B4DC8_curMonkey->nearSlot = slot;

    if (D_800B4DC8_curMonkey->state == MONKEY_STATE_FAR) {
        D_800B4DC8_curMonkey->state = startState;

        if (!((D_800B4DC8_curMonkey->flags.w >> 30) & 1) && startState == 4) {
            Monkey_CollisionOn_80033028();
        }

        return;
    }

    D_800B4DC8_curMonkey->state = startState;

    if (startState == 2) {
        return;
    }

    D_800B4DC8_curMonkey->unk154 = -1;
    D_800B4DC8_curMonkey->loopSnd0 = -1;
    D_800B4DC8_curMonkey->flags.w &= ~MONKEY_FLAG_HIT_SOUND_PLAYED;
    D_800B4DC8_curMonkey->unk158 = 0;
    D_800B4DC8_curMonkey->loopSnd1 = -1;
    D_800B4DC8_curMonkey->speed = 0xC8;
    D_800B4DC8_curMonkey->collLife = 0;
    D_800B4DC8_curMonkey->alerted = 0;
    D_800B4DC8_curMonkey->unk8C = 0x64;
    D_800B4DC8_curMonkey->hp = 0x3E8;
    D_800B4DC8_curMonkey->dir.vx = 0x1000;
    D_800B4DC8_curMonkey->toDest.vx = 0x1000;
    D_800B4DC8_curMonkey->shadowSize = 0x50;
    // dir.vy/vz, toDest.vy/vz, angVel: plain halfword stores, not member stores, keep the original order
    *(u16 *)&D_800B4DC8_curMonkey->dir.vy = 0;
    *(u16 *)&D_800B4DC8_curMonkey->dir.vz = 0;
    *(u16 *)&D_800B4DC8_curMonkey->toDest.vy = 0;
    *(u16 *)&D_800B4DC8_curMonkey->toDest.vz = 0;
    *(u16 *)&D_800B4DC8_curMonkey->angVel.vx = 0;
    *(u16 *)&D_800B4DC8_curMonkey->angVel.vy = 0;
    *(u16 *)&D_800B4DC8_curMonkey->angVel.vz = 0;
    D_800B4DC8_curMonkey->velDamp = 0xC8;
    D_800B4DC8_curMonkey->goalGroup = 0;
    D_800B4DC8_curMonkey->groupGoalsTaken = 0;
    D_800B4DC8_curMonkey->animTable = (MonkeyAnim *)(D_800EC410_game.monkeyData + D_800B4DD4_monkeyHeader->animTableAOfs);

    if (D_800B4DC8_curMonkey->startNodeCount == 0) {
        node = Monkey_Rand_80032E50() % D_800B4DD8_monkeyNodeCount;
    } else {
        { s32 pick = Monkey_Rand_80032E50() % D_800B4DC8_curMonkey->startNodeCount;
        node = D_800B4DCC_monkeyRoutes->startNodes[monId % D_800AEC48_roomMonkeyCount][pick]; }
    }

    if (node == -1) {
        node = Monkey_Rand_80032E50() % D_800B4DD8_monkeyNodeCount;
    }

    for (i = 0; i < 6; i++) {
        D_800B4DC8_curMonkey->nodeHistory[i] = node;
    }

    Monkey_EnterNode_80040DB0(D_800B4DC8_curMonkey->nodeHistory[0]);
    Monkey_NodePos_80034F18(node, &pos);

    if (!(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].flags & MONKEY_NODE_ON_ZAKO) || D_800EC410_game.savedMonkeyStates[D_800B4DC8_curMonkey->id] != 5) {
        D_800B4DC8_curMonkey->posX = pos.vx;
        D_800B4DC8_curMonkey->posY = pos.vy;
        D_800B4DC8_curMonkey->posZ = pos.vz;
    }

    for (i = 0; i < 6; i++) {
        D_800B4DC8_curMonkey->nodeHistory[i] = node;
    }

    if (Monkey_StageKind368OrRoom46_80033A0C() != 0) {
        { u16 rnd = Monkey_Rand_80032E50();
        cur = D_800B4DC8_curMonkey->nodeHistory[0];
        k = rnd % D_800B4DC0_monkeyNodes[cur].openLinkCount; }
        D_800B4DC8_curMonkey->nodeHistory[0] = Monkey_NodeLink_8003388C(cur, k);
    }

    if (!((D_800B4DC8_curMonkey->flags.w >> 30) & 1) && startState == 4) {
        Monkey_CollisionOn_80033028();
    }

    D_800B4DC8_curMonkey->contact = 0;
    D_800B4DC8_curMonkey->animData = D_800EC410_game.monkeyAnimA;
    D_800B4DC8_curMonkey->catchFlash = 1;
    D_800B4DC8_curMonkey->dir.pad = 2;
    Monkey_RestartAnim_800331D0();
    D_800B4DC8_curMonkey->radius = 0x40;
    D_800B4DC8_curMonkey->moveX = 0;
    D_800B4DC8_curMonkey->moveY = 0;
    D_800B4DC8_curMonkey->moveZ = 0;

    if (((D_800AEA20_monkeyActionInfo[D_800B4DC8_curMonkey->action].flags >> 4) & 1) && Monkey_StageKind368OrRoom46_80033A0C() == 0) {
        D_800B4DC8_curMonkey->height = -0x100;
    } else {
        D_800B4DC8_curMonkey->height = 0x100;
    }

    if (Monkey_StageKind368OrRoom46_80033A0C() != 0 || (D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_NET_SKIPS)) {
        D_800B4DC8_curMonkey->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_FLAG_NET_SKIPS;
    } else {
        D_800B4DC8_curMonkey->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER;
    }

    D_800B4DC8_curMonkey->attack = 0;
    D_800B4DC8_curMonkey->actionTimer = 0;
    D_800B4DC8_curMonkey->goalAge = 0;
    D_800B4DC8_curMonkey->spreadCount = 0;
    D_800B4DC8_curMonkey->popStep = 0;
    D_800B4DC8_curMonkey->flags.w &= ~MONKEY_FLAG_TARGET_DETECTED;
    D_800B4DC8_curMonkey->flags.w &= ~0x20000000;
    D_800B4DC8_curMonkey->avoidNode = -1;
    D_800B4DC8_curMonkey->flags.w &= ~MONKEY_FLAG_HIDDEN;
    D_800B4DC8_curMonkey->flags.w &= ~0x80000000;
    D_800B4DC8_curMonkey->flags.w &= ~0x30000;

    if (D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].flags & MONKEY_NODE_ON_ZAKO) {
        if (D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].openLinkCount == 1) {
            D_800B4DC8_curMonkey->nodeHistory[0] = Monkey_NodeLink_8003388C(D_800B4DC8_curMonkey->nodeHistory[0], 0);
            Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[0], &pos);
        } else {
            pos.vx += 100;
            pos.vy += 100;
            pos.vz += 100;
        }

        D_800B4DC8_curMonkey->dest = pos;
        Monkey_UpdateTargetInfo_80039B50();
    } else {
        Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[0], &pos);
        D_800B4DC8_curMonkey->dest = pos;
        D_800B4DC8_curMonkey->posX -= 2;
        D_800B4DC8_curMonkey->posZ -= 2;

        if (D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].flags & MONKEY_NODE_AT_OBJECT) {
            D_800B4DC8_curMonkey->dest.vx = D_800B4DC8_curMonkey->posX + 500;
            D_800B4DC8_curMonkey->dest.vy = D_800B4DC8_curMonkey->posY;
            D_800B4DC8_curMonkey->dest.vz = D_800B4DC8_curMonkey->posZ + 500;
            Monkey_UpdateTargetInfo_80039B50();
        } else {
            Monkey_UpdateTargetInfo_80039B50();
            Monkey_SelectNode_8003B094(0, 1);
        }
    }

    Monkey_EnterNode_80040DB0(D_800B4DC8_curMonkey->nodeHistory[1]);
    Monkey_SetEdge_8003B694(D_800B4DC8_curMonkey->nodeHistory[1], D_800B4DC8_curMonkey->nodeHistory[0]);
    Monkey_DecideCalm_80037928();

    if (!(D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_3D) && !(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].flags & MONKEY_NODE_ON_ZAKO)) {
        D_800B4DC8_curMonkey->posY = Ground_GetHeight_80043420(D_800B4DC8_curMonkey->posX, D_800B4DC8_curMonkey->posY - 0xC8, D_800B4DC8_curMonkey->posZ);
    }

    Monkey_FaceDest_80034854();
    D_800B4DC8_curMonkey->lod = 0xFF;
    Monkey_SelectLOD_8003A35C();

    if (D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].flags & MONKEY_NODE_AT_OBJECT) {
        Monkey_SetAction_80033240(0xB);
    }

    if (Monkey_StageKind368OrRoom46_80033A0C() != 0) {
        Monkey_SetAction_80033240(0xB);
    }
}

void Monkey_ScoreLinks_8003AC74(s16 node) {
#ifdef APE_NATIVE
    VECTOR pos;
#else
    Vec3i pos;
#endif
    Vec3s toTarget;
    Vec3s toLink;
    s32 i;

    toTarget.x = D_800B4DB8_monkeyTarget->posX - D_800B4DC8_curMonkey->posX;
    toTarget.y = D_800B4DB8_monkeyTarget->posY - D_800B4DC8_curMonkey->posY;
    toTarget.z = D_800B4DB8_monkeyTarget->posZ - D_800B4DC8_curMonkey->posZ;

    for (i = 0; i < D_800B4DC0_monkeyNodes[node].openLinkCount; i++) {
#ifdef APE_NATIVE
        { s32 linkNode = Monkey_NodeLink_8003388C(node, i);
          Monkey_NodePos_80034F18(linkNode, &pos);
        }
        toLink.x = pos.vx - D_800B4DC8_curMonkey->posX;
        toLink.y = pos.vy - D_800B4DC8_curMonkey->posY;
        toLink.z = pos.vz - D_800B4DC8_curMonkey->posZ;
#else
        Monkey_NodePos_80034F18(Monkey_NodeLink_8003388C(node, i), (VECTOR *)&pos);
        toLink.x = pos.x - D_800B4DC8_curMonkey->posX;
        toLink.y = pos.y - D_800B4DC8_curMonkey->posY;
        toLink.z = pos.z - D_800B4DC8_curMonkey->posZ;
#endif
        D_800B4DC8_curMonkey->linkTargetDot[i] = Vec_DotXZ_800348EC(&toTarget, &toLink);
    }
}

// Picks D_800B4DC8_curMonkey's next goal node (+0xE6): a random entry of the current goal
// group (+0xD8) (if that one was already picked, the first not-yet-picked one; entry 0 if all were), moving to the next group (mod +0xD7) once groupGoalCount[group] goals were taken; a random node
// when there are no groups or the group is empty. With the debug flag D_800AEC39_monkeyGoalDebug it prints the
// developers' "goal: id=%d; gnode=%d, grp=%d ->" (monkey id +0x7C, the old goal node and group) before the pick
// and " gnode=%d, grp=%d" (the new ones) after it.
void Monkey_NextGoal_8003ADBC(void) {
    Monkey *p;
    s32 rnd;
    s32 n;
    s32 rem;
    s32 i;
    s16 idx;
    s16 mask;
    s16 temp;

    if (D_800AEC39_monkeyGoalDebug != 0) {
        printf(D_800A4A44_strMonkeyGoal, D_800B4DC8_curMonkey->id, D_800B4DC8_curMonkey->goalNode, D_800B4DC8_curMonkey->goalGroup);
    }

    Monkey_ClearGoalField_80040810();

    if (D_800B4DC8_curMonkey->goalGroupCount != 0) {
        if (D_800B4DC8_curMonkey->groupGoalsTaken < D_800B4DC8_curMonkey->groupGoalCount[D_800B4DC8_curMonkey->goalGroup]) {
            D_800B4DC8_curMonkey->groupGoalsTaken = D_800B4DC8_curMonkey->groupGoalsTaken + 1;
        } else {
            D_800B4DC8_curMonkey->groupGoalsTaken = 1;
            D_800B4DC8_curMonkey->goalGroup = (D_800B4DC8_curMonkey->goalGroup + 1) % D_800B4DC8_curMonkey->goalGroupCount;
            D_800B4DC8_curMonkey->groupPickedMask = 0;
        }

        if (D_800B4DC8_curMonkey->groupGoalCount[D_800B4DC8_curMonkey->goalGroup] != 0) {
            rnd = Monkey_Rand_80032E50();
            n = D_800B4DC8_curMonkey->groupGoalCount[D_800B4DC8_curMonkey->goalGroup];
            mask = D_800B4DC8_curMonkey->groupPickedMask;
            rem = rnd % n;
            idx = rem;

            if ((mask >> rem) & 1) {
                for (i = 0; i < n; i++) {
                    if (((mask >> i) & 1) == 0) {
                        break;
                    }
                }

                idx = i;

                if (i == D_800B4DC8_curMonkey->groupGoalCount[D_800B4DC8_curMonkey->goalGroup]) {
                    idx = 0;
                }
            }

            p = D_800B4DC8_curMonkey;
            temp = D_800B4DCC_monkeyRoutes->goalNodes[p->id][p->goalGroup][idx];
            p->groupPickedMask |= 1 << idx;
            p->goalNode = temp;
        } else {
            D_800B4DC8_curMonkey->goalNode = Monkey_Rand_80032E50() % D_800B4DD8_monkeyNodeCount;
        }
    } else {
        D_800B4DC8_curMonkey->goalNode = Monkey_Rand_80032E50() % D_800B4DD8_monkeyNodeCount;
    }

    D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->goalNode].goalField[D_800B4DC8_curMonkey->nearSlot] = 1;
    D_800B4DC8_curMonkey->spreadCount = 1;

    if (D_800AEC39_monkeyGoalDebug != 0) {
        printf(D_800A4A68_strMonkeyGoalNode, D_800B4DC8_curMonkey->goalNode, D_800B4DC8_curMonkey->goalGroup);
    }
}

// Picks the current monkey's next navigation node through Monkey_RouteGoal, else
// Monkey_RouteAway (`force` is passed on; Monkey_RouteGoal gets forceStep only while the monkey is alerted
// (forced to 1 in the Monkey_StageKind368OrRoom46 mode), otherwise 1, and Monkey_RouteAway always gets 1); the node
// history is kept in +0xF2[6]. A failure with forceStep != 0 prints "select node failed(%d)".
s32 Monkey_SelectNode_8003B094(s16 force, s16 forceStep) {
    u16 saved[6];
    s32 others[10];
    s32 i;
    s32 best;
    s32 bestVal;
    s32 count;
    s32 score;
    s16 oldNode;
    u8 ret;
    u8 flag;

    ret = 1;
    oldNode = D_800B4DC8_curMonkey->nodeHistory[0];

    for (i = 0; i < 6; i++) {
        saved[i] = D_800B4DC8_curMonkey->nodeHistory[i];
    }

    if (((D_800B4DC8_curMonkey->flags.w >> 27) & 1) &&
        D_800B4DC8_curMonkey->nodeHistory[0] == D_800B4DC8_curMonkey->goalNode) {
        Monkey_InRoom29_35_43_800339AC();
        Monkey_NextGoal_8003ADBC();
    }
    Monkey_MarkBlockedLinks_80038074(D_800B4DC8_curMonkey->nodeHistory[0]);
    Monkey_ScoreLinks_8003AC74(D_800B4DC8_curMonkey->nodeHistory[0]);

    if (D_800B4DC8_curMonkey->alerted == 0) {
        if (Monkey_RouteGoal_80038A3C(force, 1) == 0) {
            Monkey_RouteAway_80038ABC(force, 1);
        }
    } else {
        if (Monkey_StageKind368OrRoom46_80033A0C() != 0) {
            forceStep = 1;
        }

        if (Monkey_RouteGoal_80038A3C(force, forceStep) != 0 ||
            (Monkey_StageKind368OrRoom46_80033A0C() == 0 && D_800B4DC8_curMonkey->action != MONKEY_ACTION_DASH &&
             Monkey_RouteAway_80038ABC(force, 1) != 0)) {
            if (!(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].flags & MONKEY_NODE_WAIT_ZAKO) &&
                forceStep != 1 && Monkey_IsNodeLooping_80035624() != 0) {
                bestVal = 0x40000000;
                Monkey_ScoreLinks_8003AC74(D_800B4DC8_curMonkey->nodeHistory[1]);
                best = -1;
                Monkey_MarkBlockedLinks_80038074(D_800B4DC8_curMonkey->nodeHistory[1]);
                count = 0;

                for (i = 0; i < D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].openLinkCount; i++) {
                    if (Monkey_NodeLink_8003388C(D_800B4DC8_curMonkey->nodeHistory[1], i) != D_800B4DC8_curMonkey->nodeHistory[0] &&
                        Monkey_NodeLink_8003388C(D_800B4DC8_curMonkey->nodeHistory[1], i) != D_800B4DC8_curMonkey->avoidNode &&
                        D_800B4DC8_curMonkey->linkBlocked[i] == 0) {
                        score = D_800B4DC8_curMonkey->linkTargetDot[i];
                        if (score < bestVal) {
                            bestVal = score;
                            best = i;
                        } else if (count < 10) {
                            others[count] = i;
                            count++;
                        }
                    }
                }

                if (best != -1) {
                    D_800B4DC8_curMonkey->nodeHistory[0] = Monkey_NodeLink_8003388C(D_800B4DC8_curMonkey->nodeHistory[1], best);
                    Monkey_RefreshNodeDest_800355FC();
                } else if (count > 0) {
                    D_800B4DC8_curMonkey->nodeHistory[0] = Monkey_NodeLink_8003388C(
                        D_800B4DC8_curMonkey->nodeHistory[1], others[Monkey_Rand_80032E50() % count]);
                    Monkey_RefreshNodeDest_800355FC();
                } else {
                    for (i = 0; i < 6; i++) {
                        D_800B4DC8_curMonkey->nodeHistory[i] = saved[i];
                    }

                    ret = 0;
                    Monkey_StartRandomInPlace_80036404();
                }
            }
        } else if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_DASH) {
            Monkey_PushNode_800350A0(Monkey_NodeLink_8003388C(D_800B4DC8_curMonkey->nodeHistory[0], 0));
            ret = 1;
        } else {
            ret = 0;
        }
    }

    flag = ret;

    if (oldNode != D_800B4DC8_curMonkey->nodeHistory[0]) {
        Monkey_EnterNode_80040DB0(D_800B4DC8_curMonkey->nodeHistory[1]);
    }

    if (flag != 0) {
        Monkey_SetEdge_8003B694(D_800B4DC8_curMonkey->nodeHistory[1], D_800B4DC8_curMonkey->nodeHistory[0]);
    }

    if (forceStep != 0 && flag == 0) {
        printf(D_800A4A7C_strSelectNodeFailed, oldNode);
    }

    return ret;
}

// Vec_DotXZ of (to target) with (to nodeHistory[0]) and with (to nodeHistory[1]); outputs for Monkey_AvoidTargetEdge.
void Monkey_TargetEdgeDots_8003B554(s16 *dot0, s16 *dot1) {
    Vec3s toNode;
    Vec3s toTarget;
    VECTOR nodePos;

    toTarget.x = D_800B4DB8_monkeyTarget->posX - D_800B4DC8_curMonkey->posX;
    toTarget.y = D_800B4DB8_monkeyTarget->posY - D_800B4DC8_curMonkey->posY;
    toTarget.z = D_800B4DB8_monkeyTarget->posZ - D_800B4DC8_curMonkey->posZ;

    Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[0], (VECTOR *)&nodePos);
    toNode.x = *(u16 *)&nodePos.vx - D_800B4DC8_curMonkey->posX;
    toNode.y = *(u16 *)&nodePos.vy - D_800B4DC8_curMonkey->posY;
    toNode.z = *(u16 *)&nodePos.vz - D_800B4DC8_curMonkey->posZ;
    *dot0 = Vec_DotXZ_800348EC(&toTarget, &toNode);

    Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[1], (VECTOR *)&nodePos);
    toNode.x = *(u16 *)&nodePos.vx - D_800B4DC8_curMonkey->posX;
    toNode.y = *(u16 *)&nodePos.vy - D_800B4DC8_curMonkey->posY;
    toNode.z = *(u16 *)&nodePos.vz - D_800B4DC8_curMonkey->posZ;
    *dot1 = Vec_DotXZ_800348EC(&toTarget, &toNode);
}

void Monkey_SetEdge_8003B694(s16 from, s16 to) {
    s32 min;
    s32 max;
    s32 i;

    if (((s32 (*)(s16, s16))Monkey_HasOpenLink_80038628)(from, to) == 0) {
        return;
    }

    if (from < to) {
        min = from;
        max = to;
    } else {
        max = from;
        min = to;
    }

    if (D_800B4DC8_curMonkey->edgeA == from && D_800B4DC8_curMonkey->edgeB == to) {
        return;
    }

    D_800B4DC8_curMonkey->edgeFlags = 0;
    D_800B4DC8_curMonkey->edgeA = from;
    D_800B4DC8_curMonkey->edgeB = to;

    for (i = 0; i < D_800B4DE0_monkeyEdgeCount; i++) {
        if (min < D_800B4DDC_monkeyEdges[i].minNode) {
            break;
        }

        if (D_800B4DDC_monkeyEdges[i].minNode == min) {
            if (max < D_800B4DDC_monkeyEdges[i].maxNode) {
                break;
            }

            if (D_800B4DDC_monkeyEdges[i].maxNode == max) {
                D_800B4DC8_curMonkey->edgeFlags = D_800B4DDC_monkeyEdges[i].flags;
                break;
            }
        }
    }

    if (Monkey_StageKind368OrRoom46_80033A0C() != 0 || (D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_NET_SKIPS)) {
        D_800B4DC8_curMonkey->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_FLAG_NET_SKIPS;
    } else {
        D_800B4DC8_curMonkey->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER;
    }

    if (D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_AVOID_FROM_NODE) {
        D_800B4DC8_curMonkey->avoidNode = from;
    }

    if (D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_NO_ATTACKS) {
        D_800B4DC8_curMonkey->flags.w = D_800B4DC8_curMonkey->flags.w & ~MONKEY_FLAG_ATTACKS_ALLOWED;
    } else {
        D_800B4DC8_curMonkey->flags.w = D_800B4DC8_curMonkey->flags.w | MONKEY_FLAG_ATTACKS_ALLOWED;
    }

    if (D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_NO_RADAR) {
        D_800B4DC8_curMonkey->flags.w = D_800B4DC8_curMonkey->flags.w & ~MONKEY_FLAG_RADAR_TRACKABLE;
    } else {
        D_800B4DC8_curMonkey->flags.w = D_800B4DC8_curMonkey->flags.w | MONKEY_FLAG_RADAR_TRACKABLE;
    }
}

s32 Monkey_FindEdge_8003B8A0(s16 from, s16 to, s32 *param) {
    s16 lo;
    s16 hi;
    s32 i;

    lo = from;
    hi = to;

    if (((s32 (*)(s16, s16))Monkey_HasOpenLink_80038628)(from, to) == 0) {
        return 0;
    }

    if (to < from) {
        hi = from;
        lo = to;
    }

    for (i = 0; i < D_800B4DE0_monkeyEdgeCount; i++) {
        if (lo < D_800B4DDC_monkeyEdges[i].minNode) {
            return 0;
        }

        if (D_800B4DDC_monkeyEdges[i].minNode == lo) {
            if (hi < D_800B4DDC_monkeyEdges[i].maxNode) {
                return 0;
            }

            if (D_800B4DDC_monkeyEdges[i].maxNode == hi) {
                *param = D_800B4DDC_monkeyEdges[i].param;
                return D_800B4DDC_monkeyEdges[i].flags;
            }
        }
    }

    return 0;
}

// ---- Speed and turning ---------------------------------------------------

void Monkey_UpdateSpeed_8003B9E0(void) {
    SVECTOR b;
    SVECTOR a;
    SVECTOR w;
    Monkey *m1, *m2, *m3, *m4, *m5;
    s32 spd;
    s32 d;
    s32 n1;
    s32 n2;
    s32 n3;
    s16 t16;
    s32 ang;
    s32 nn;
    s32 y;
    s32 x;
    s32 s;

    if (Monkey_IsJumping_80033C54() != 0) {
        D_800B4DC8_curMonkey->speed = 0x32;
        return;
    }

    m1 = D_800B4DC8_curMonkey;
    if (m1->flags2 & 1) {
        m1->actionTime++;
        n1 = m1->actionLen;
        if (m1->actionTime >= n1) {
            spd = D_800B4DB0_monParams[m1->id].speed2;
            m1->actionLen = 0;
            m1->actionTime = 0;
            m1->flags2 &= ~1;
        } else {
            d = n1 - m1->actionTime;
            d = d * d;
            nn = n1 * n1;
            spd = D_800B4DB0_monParams[m1->id].speed2 + D_800B4DB0_monParams[m1->id].speed2 * (d << 2) / nn;
        }

        memset(&a, 0, 8);
        a.vx = D_800B4DC8_curMonkey->posX;
        a.vy = D_800B4DC8_curMonkey->posY;
        a.vz = D_800B4DC8_curMonkey->posZ;
        b = a;
        memset(&w, 0, 8);
        w.vx = -D_800B4DC8_curMonkey->dir.vx / 16;
        w.vz = -D_800B4DC8_curMonkey->dir.vz / 16;
        a = w;
        Effect_SpawnStreak_8006E13C((Vec3s *)&b, (s16 *)&a, 0);
    } else if (m1->action == MONKEY_ACTION_DASH) {
        spd = D_800B4DB0_monParams[m1->id].speed2 * 6;
        x = D_800B4DB0_monParams[m1->id].speed2 * 2 + m1->actionTime * 3;
        if (x < spd) {
            spd = x;
        }
    } else if (m1->action == MONKEY_ACTION_DASH_BRAKE) {
        n2 = m1->actionTime - 10;
        spd = (m1->actionLen - n2) * D_800B4DB0_monParams[m1->id].speed2 / m1->actionLen;
    } else {
        if (Monkey_StageKind368OrRoom46_80033A0C() != 0) {
            spd = D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].speed2;
        } else {
            m2 = D_800B4DC8_curMonkey;
            if (m2->action == MONKEY_ACTION_FLY) {
                spd = 0x168;

                if (!((m2->flags2 >> 2) & 1)) {
                    if (m2->flags.b[3] & 1) {
                        spd = D_800B4DB0_monParams[m2->id].speed2 * 120 / 100;
                    } else if (m2->flyTime < 0xB4) {
                        t16 = D_800B4DB0_monParams[m2->id].speed2;
                        y = t16;
                        spd = y / 10;
                    } else {
                        spd = rsin(D_800AEC40_monkeyClock * 6) * 50 / 4096 + 0xF0;
                    }
                }
            } else if (m2->action == MONKEY_ACTION_FLY_HIT) {
                spd = rsin(D_800AEC40_monkeyClock * 6) * 50 / 4096 + 0xF0;
            } else if (m2->action == 0x1A || m2->action == 0x35) {
                if (Monkey_StageKind368OrRoom46_80033A0C() != 0) {
                    spd = D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].speed2 * 2;
                } else {
                    spd = D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].speed1 * 80 / 100;
                }
            } else if (m2->alerted == 1) {
                n3 = m2->targetDist;
                if (n3 >= 0x259) {
                    n3 = 0x258;
                }

                ang = (n3 << 12) / 2400;
                s = rcos(ang) < 0 ? 0 : rcos(ang);
                t16 = D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].speed2;
                spd = t16 + t16 / 2 * s / 4096;
            } else {
                spd = 0;

                if (m2->alerted == 0) {
                    spd = D_800B4DB0_monParams[m2->id].speed1;
                }
            }
        }

        if (Monkey_IsSwimming_80033C20() != 0) {
            spd = D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].speed1 * 2;
        } else if (D_800B4DC8_curMonkey->action == 9) {
            t16 = D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].speed2;
            spd = t16 / 2;
        }

        m3 = D_800B4DC8_curMonkey;
        if (m3->turnLeft > 0) {
            spd = spd * 40 / 100;
        } else if (m3->turnSteps > 0) {
            if (m3->alerted == 1) {
                spd = spd * 85 / 100;
            } else {
                spd = spd / 5;
            }
        }
    }

    D_800B4DC8_curMonkey->vel = D_800B4DC8_curMonkey->toDest;
    m4 = D_800B4DC8_curMonkey;
    if (m4->action == 9) {
        m4->vel.vz = 0;
        m4->vel.vx = 0;
    }

    m5 = D_800B4DC8_curMonkey;
    m5->vel.vx = m5->vel.vx * spd / 32768;
    m5->vel.vy = m5->vel.vy * spd / 32768;
    m5->vel.vz = m5->vel.vz * spd / 32768;

    if (m5->action == MONKEY_ACTION_RUN || m5->action == MONKEY_ACTION_RUN_ATTACK || m5->action == MONKEY_ACTION_SWIM_TURNING || m5->action == MONKEY_ACTION_SWIM) {
        D_800B4DC8_curMonkey->speed = spd * 74 / 100;
    } else {
        m5->speed = spd;
    }
}

void Monkey_PlanTurn_8003C224(void) {
    SVECTOR r;
    SVECTOR save;
    VECTOR a;
    VECTOR b;
    s32 s;
    s32 d;
    s32 k;
    s32 diff;

    switch (D_800B4DC8_curMonkey->action) {
    case MONKEY_ACTION_WALK:
        s = 0x22;
        break;
    case MONKEY_ACTION_HIT:
    case MONKEY_ACTION_NOTICE:
    case 57:
    default:
        s = 0xAA;
        break;
    case MONKEY_ACTION_SWIM_TURNING:
    case MONKEY_ACTION_SWIM:
        s = 0x16;
        break;
    }

    save = D_800B4DC8_curMonkey->dir;
    Monkey_FaceDest_80034854();

    if (Monkey_IsSwimming_80033C20() != 0) {
        D_800B4DC8_curMonkey->turnFrom.vx = save.vx;
        D_800B4DC8_curMonkey->turnFrom.vy = save.vy;
        D_800B4DC8_curMonkey->turnFrom.vz = save.vz;
        Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[0], &a);
        Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[1], &b);
        D_800B4DC8_curMonkey->turnTo.vx = a.vx - b.vx;
        D_800B4DC8_curMonkey->turnTo.vy = a.vy - b.vy;
        D_800B4DC8_curMonkey->turnTo.vz = a.vz - b.vz;

        if (Vec_DotXZL_80034960(&D_800B4DC8_curMonkey->turnFrom, &D_800B4DC8_curMonkey->turnTo) < -0xE66) {
            D_800B4DC8_curMonkey->turnTo.vx = D_800B4DC8_curMonkey->turnTo.vx * 11 / 10;
            D_800B4DC8_curMonkey->turnTo.vz = D_800B4DC8_curMonkey->turnTo.vx * 9 / 10;
        }

        VectorNormal(&D_800B4DC8_curMonkey->turnTo, &D_800B4DC8_curMonkey->turnTo);
        d = abs(Vec_AngleXZ_800344E8(&D_800B4DC8_curMonkey->turnFrom, &D_800B4DC8_curMonkey->turnTo));
        D_800B4DC8_curMonkey->turnTotal = (d / 22 - 1 < 0) ? 0 : d / 22 - 1;
        D_800B4DC8_curMonkey->turnLeft = (d / 22 - 1 < 0) ? 0 : d / 22 - 1;
        D_800B4DC8_curMonkey->dir = save;
    } else {
        k = -Math_Angle_800349D4(save.vz, save.vx);
        diff = -Math_Angle_800349D4(D_800B4DC8_curMonkey->dir.vz, D_800B4DC8_curMonkey->dir.vx) - k;
        if (diff > 0x800) {
            diff -= 0x1000;
        } else if (diff < -0x800) {
            diff += 0x1000;
        }

        D_800B4DC8_curMonkey->turnSteps = abs(diff / s);

        if (diff > 0) {
            r.vx = 0;
            r.vy = s;
            r.vz = 0;
        } else {
            r.vx = 0;
            r.vy = -s;
            r.vz = 0;
        }

        RotMatrixYXZ(&r, &D_800B4DC8_curMonkey->mat);
        D_800B4DC8_curMonkey->dir = save;
    }
}

void Monkey_StepTurnLerp_8003C588(void) {
    Monkey *p = D_800B4DC8_curMonkey;

    p->dir.vx = p->turnFrom.vx + (p->turnTo.vx - p->turnFrom.vx) * (p->turnTotal - p->turnLeft) / p->turnTotal;
    p->dir.vy = p->turnFrom.vy + (p->turnTo.vy - p->turnFrom.vy) * (p->turnTotal - p->turnLeft) / p->turnTotal;
    p->dir.vz = p->turnFrom.vz + (p->turnTo.vz - p->turnFrom.vz) * (p->turnTotal - p->turnLeft) / p->turnTotal;
    VectorNormalSS(&p->dir, &p->dir);
    D_800B4DC8_curMonkey->turnLeft--;
}

// ---- Action handlers -----------------------------------------------------

// Calls Monkey_SelectNode as returning u8, as its bytes show.
void MonkeyAct_MoveAlert_8003C6F4(void) {
    Monkey *p;
    s16 tmp;
    u8 c;
    s32 prev;

    c = D_800B4DC8_curMonkey->action;
    if (c == MONKEY_ACTION_RUN || c == MONKEY_ACTION_RUN_ATTACK) {
        Monkey_SpawnFootEffect_80038F20();
    }

    c = D_800B4DC8_curMonkey->action;
    if (((c == MONKEY_ACTION_SWIM || c == MONKEY_ACTION_RUN_ATTACK) &&
         D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start == D_800B4DC8_curMonkey->animFrame - 10) ||
        ((c = D_800B4DC8_curMonkey->action, c == 0x1A || c == 0x35) &&
         D_800AEC40_monkeyClock % 300 != 0)) {
        if ((s16)Monkey_DetectTarget_800405E4(0) != 0) {
            D_800B4DC8_curMonkey->flags.b[1] = 0;
        } else {
            D_800B4DC8_curMonkey->flags.b[1]++;
        }
    }

    if (Monkey_ReachedDest_8003518C() != 0) {
        if (((u8 (*)(s16, s16))Monkey_SelectNode_8003B094)(1, 1) != 0) {
            prev = D_800B4DC8_curMonkey->action;
            Monkey_DecideAlert_80037570();

            if (D_800B4DC8_curMonkey->action != 9 && Monkey_InNodeAnim_80033C00() == 0) {
                Monkey_PlanTurn_8003C224();
            }

            if (D_800B4DC8_curMonkey->action != prev) {
                return;
            }
        } else {
            if (Monkey_StageKind368OrRoom46_80033A0C() == 0 && D_800B4DC8_curMonkey->action != 9 &&
                Monkey_InNodeAnim_80033C00() == 0) {
                c = D_800B4DC8_curMonkey->action;
                if (c != MONKEY_ACTION_DASH && c != 0x1A && c != 0x35 &&
                    Monkey_IsSwimming_80033C20() == 0 && D_800B4DC8_curMonkey->targetDist >= 200) {
                    Monkey_SetAction_80033240(0);
                    return;
                }
            }

            Monkey_SelectNode_8003B094(0, 0);
            Monkey_StartEdgeAction_80036CF0();

            if (D_800B4DC8_curMonkey->action != 9 && Monkey_InNodeAnim_80033C00() == 0) {
                Monkey_PlanTurn_8003C224();
            }
        }
    }

    if (Monkey_ActionRunning_80033A5C() != 0) {
        if (D_800AEC40_monkeyClock % 5 == 0 && Monkey_DetectTarget_800405E4(1) != 0) {
            Monkey_SelectNode_8003B094(0, 0);

            if (D_800B4DC8_curMonkey->action != 9 && Monkey_InNodeAnim_80033C00() == 0) {
                Monkey_PlanTurn_8003C224();
            }

            return;
        }

        if ((D_800B4DC8_curMonkey->animFrame - D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start) % 5 == 0 &&
            ((D_800B4DC8_curMonkey->flags.w >> 23) & 1) && D_800B4DC8_curMonkey->action == MONKEY_ACTION_RUN_ATTACK) {
            tmp = Monkey_PickRunAttack_80037440();
            if (tmp != 100) {
                Monkey_ThrowRunning_800342BC(tmp);
            }
        }

        if (Monkey_IsSwimming_80033C20() != 0) {
            if (D_800B4DC8_curMonkey->turnLeft > 0) {
                Monkey_StepTurnLerp_8003C588();
            }
        } else {
            p = D_800B4DC8_curMonkey;
            if (p->turnSteps > 0 && D_800B4DB0_monParams[p->id].speed2 != 0) {
                ApplyMatrixSV(&p->mat, &p->dir, &p->dir);
                D_800B4DC8_curMonkey->turnSteps--;
            }
        }

        if (D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_3D) {
            D_800B4DC8_curMonkey->posY += D_800B4DC8_curMonkey->vel.vy;
        }

        D_800B4DC8_curMonkey->posX += D_800B4DC8_curMonkey->vel.vx;
        D_800B4DC8_curMonkey->posZ += D_800B4DC8_curMonkey->vel.vz;
        return;
    }

    if (Monkey_DetectTarget_800405E4(0) != 0) {
        Monkey_SelectNode_8003B094(0, 0);
        Monkey_DecideAlert_80037570();

        if (D_800B4DC8_curMonkey->action != 9 && Monkey_InNodeAnim_80033C00() == 0) {
            Monkey_PlanTurn_8003C224();
        }
    } else if ((Monkey_InRoom29_35_43_800339AC() == 0 &&
                D_800B4DC8_curMonkey->flags.b[1] >= Monkey_LostSightLimit_80033020()) ||
               (Monkey_InRoom29_35_43_800339AC() != 0 && D_800B4DC8_curMonkey->flags.b[1] != 0)) {
        D_800B4DC8_curMonkey->flags.b[1] = 0;
        Monkey_DecideCalm_80037928();
    } else {
        Monkey_DecideAlert_80037570();
    }
}

void Monkey_TurnToTarget_8003CC5C(s32 step) {
    SVECTOR rot;
    MATRIX mat;
    s32 ang;
    s32 diff;

    D_800B4DC8_curMonkey->flags.w |= MONKEY_FLAG_TURNED_TO_TARGET;
    ang = -Math_Angle_800349D4(D_800B4DB8_monkeyTarget->posZ - D_800B4DC8_curMonkey->posZ,
                         D_800B4DB8_monkeyTarget->posX - D_800B4DC8_curMonkey->posX);
    diff = -Math_Angle_800349D4(D_800B4DC8_curMonkey->dir.vz, D_800B4DC8_curMonkey->dir.vx) - ang;
    if (abs(diff) >= step + 0x2D) {
        if (diff < 0) {
            rot.vx = 0;
            rot.vy = step;
            rot.vz = 0;
        } else {
            rot.vx = 0;
            rot.vy = -step;
            rot.vz = 0;
        }

        RotMatrixYXZ(&rot, &mat);
        ApplyMatrixSV(&mat, &D_800B4DC8_curMonkey->dir,
                      &D_800B4DC8_curMonkey->dir);
    }
}

void Monkey_FlyAttack_8003CD44(s32 kind) {
    switch (kind) {
    case 0:
    case 5:
        Monkey_FireGun_80033E6C(kind);
        break;
    case 1:
        Monkey_FireMissile_80033E10();
        break;
    }
}

void MonkeyAct_Fly_8003CDA4(void) {
    s32 m;
    s16 k;
    s16 r;
    u16 old;
    s32 a;
    s32 s;
    s32 sA;
    s32 sB;
    s32 sC;
    s32 c;
    s32 cc;
    s32 p;
    s16 h;
    s16 t;

    D_800B4DC8_curMonkey->flyTime++;
    D_800B4DC8_curMonkey->flags2 &= ~4;

    if (D_800B4DC8_curMonkey->flyTime < 30) {
        D_800B4DC8_curMonkey->flags.w |= 0x80000000;
        return;
    }

    D_800B4DC8_curMonkey->flags.w &= 0x7FFFFFFF;

    if (D_800B4DC8_curMonkey->hp < 1000) {
        Monkey_SpawnSmoke_80039118();
    }

    if (D_800B4DC8_curMonkey->hp <= 400) {
        if (!(D_800B4DC8_curMonkey->flags.b[3] & 1)) {
            D_800B4DC8_curMonkey->action = MONKEY_ACTION_FLY;
            D_800B4DC8_curMonkey->flags.w |= MONKEY_FLAG_FLY_CRASHING;
            D_800B4DC8_curMonkey->avoidNode = D_800B4DC8_curMonkey->nodeHistory[0];
            k = Monkey_Rand_80032E50() % D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].openLinkCount;
            r = Monkey_NodeLink_8003388C(D_800B4DC8_curMonkey->nodeHistory[0], k);
            old = D_800B4DC8_curMonkey->nodeHistory[0];

            if (r == D_800B4DC8_curMonkey->nodeHistory[1]) {
                D_800B4DC8_curMonkey->nodeHistory[0] = Monkey_NodeLink_8003388C(D_800B4DC8_curMonkey->nodeHistory[0], (k + 1) % D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].openLinkCount);
            } else {
                D_800B4DC8_curMonkey->nodeHistory[0] = r;
            }

            Monkey_PushNode_800350A0(r);
            D_800B4DC8_curMonkey->nodeHistory[1] = old;
        } else {
            Monkey_FaceDest_80034854();
            Monkey_UpdateSpeed_8003B9E0();
            Monkey_SpawnSmokeBurst_80038FF8();

            if (Vec_Distance_800346A4(&D_800B4DC8_curMonkey->dest, (VECTOR *)&D_800B4DC8_curMonkey->posX) < D_800B4DC8_curMonkey->speed) {
                Sound_StopLoop_800881A8(0x6050, D_800B4DC8_curMonkey->loopSnd0);
                Monkey_SelectNode_8003B094(1, 1);

                if (Monkey_StageKind368OrRoom46_80033A0C() != 0) {
                    D_800B4DC8_curMonkey->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | COLLSHAPE_FLAG_NET_SKIPS;
                } else {
                    D_800B4DC8_curMonkey->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER;
                }

                if (D_800B4DC8_curMonkey->action != 9 && Monkey_InNodeAnim_80033C00() == 0) {
                    Monkey_PlanTurn_8003C224();
                }

                D_800B4DC8_curMonkey->hp = 1000;
                Monkey_EndFly_80035E8C();
                Monkey_Explode_80036CA4();
                return;
            }

            D_800B4DC8_curMonkey->posX += D_800B4DC8_curMonkey->vel.vx;
            D_800B4DC8_curMonkey->posY += D_800B4DC8_curMonkey->vel.vy;
            D_800B4DC8_curMonkey->posZ += D_800B4DC8_curMonkey->vel.vz;
        }
    } else {
        if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_FLY_HIT) {
            Monkey_SpawnSmokeBurst_80038FF8();

            if (Monkey_ActionRunning_80033A5C() == 0) {
                D_800B4DC8_curMonkey->action = MONKEY_ACTION_FLY;
            }
        }

        if (D_800B4DC8_curMonkey->flyTime < 240) {
            D_800B4DC8_curMonkey->dest.vx = D_800B4DC8_curMonkey->posX;
            D_800B4DC8_curMonkey->dest.vy = D_800B4DC8_curMonkey->posY - 3000;
            D_800B4DC8_curMonkey->dest.vz = D_800B4DC8_curMonkey->posZ;
        } else {
            D_800B4DC8_curMonkey->destDist = Vec_DistanceXZV_8003475C((VECTOR *)&D_800B4DC8_curMonkey->posX, &D_800B4DC8_curMonkey->dest);

            if (D_800EC410_game.frame % 300 == 0) {
                m = Monkey_Rand_80032E50() * Monkey_Rand_80032E50();
                if (m % 300 == 0) {
                    D_800AECE8_flyCircleSign[D_800B4DC8_curMonkey->nearSlot] = -D_800AECE8_flyCircleSign[D_800B4DC8_curMonkey->nearSlot];
                    if (D_800AECE8_flyCircleSign[D_800B4DC8_curMonkey->nearSlot] == -1) {
                        sA = D_800B4DC8_curMonkey->flyRadius * (rsin((D_800AEC40_monkeyClock * 5) & 0xFFF) + 0x1000) / 8192;
                        D_800B4DC8_curMonkey->dest.vx = D_800B4DC8_curMonkey->flyCenterX + sA * rsin((D_800AEC40_monkeyClock * 5) & 0xFFF) / 4096;
                        D_800B4DC8_curMonkey->dest.vy = D_800B4DB8_monkeyTarget->posY - 500;
                        D_800B4DC8_curMonkey->dest.vz = D_800B4DC8_curMonkey->flyCenterZ + sA * rcos((D_800AEC40_monkeyClock * 5) & 0xFFF) / 4096;
                    }
                }
            }

            if (D_800AECE8_flyCircleSign[D_800B4DC8_curMonkey->nearSlot] == 1) {
                if (D_800B4DC8_curMonkey->flyRadius > Vec_DistanceXZV_8003475C((VECTOR *)&D_800B4DC8_curMonkey->flyCenterX, (VECTOR *)&D_800B4DB8_monkeyTarget->posX)) {
                    m = Monkey_Rand_80032E50() * Monkey_Rand_80032E50();
                    if (m % 600 == 0) {
                        D_800AECEC_flyOrbitDir[D_800B4DC8_curMonkey->nearSlot] = -D_800AECEC_flyOrbitDir[D_800B4DC8_curMonkey->nearSlot];
                    }

                    D_800B4DC8_curMonkey->dest.vx = D_800B4DB8_monkeyTarget->posX +
                        rsin(D_800AECEC_flyOrbitDir[D_800B4DC8_curMonkey->nearSlot] * D_800AEC40_monkeyClock * 30) * 1500 / 4096;
                    D_800B4DC8_curMonkey->dest.vy = MIN(D_800B4DB8_monkeyTarget->posY,
                        Ground_GetHeight_80043420(D_800B4DC8_curMonkey->dest.vx, D_800B4DC8_curMonkey->dest.vy, D_800B4DC8_curMonkey->dest.vz)) - 500;
                    D_800B4DC8_curMonkey->dest.vz = D_800B4DB8_monkeyTarget->posZ +
                        rcos(D_800AECEC_flyOrbitDir[D_800B4DC8_curMonkey->nearSlot] * D_800AEC40_monkeyClock * 30) * 1500 / 4096;
                } else {
                    sB = D_800B4DC8_curMonkey->flyRadius / 2 +
                        D_800B4DC8_curMonkey->flyRadius * (rsin(D_800AEC40_monkeyClock & 0xFFF) + 0x1000) / 16384;
                    D_800B4DC8_curMonkey->dest.vx = D_800B4DC8_curMonkey->flyCenterX + sB * rsin((D_800AEC40_monkeyClock * 30) & 0xFFE) / 4096;
                    D_800B4DC8_curMonkey->dest.vy = MIN(D_800B4DB8_monkeyTarget->posY,
                        Ground_GetHeight_80043420(D_800B4DC8_curMonkey->dest.vx, D_800B4DC8_curMonkey->dest.vy, D_800B4DC8_curMonkey->dest.vz)) - 300;
                    D_800B4DC8_curMonkey->dest.vz = D_800B4DC8_curMonkey->flyCenterZ + sB * rcos((D_800AEC40_monkeyClock * 30) & 0xFFE) / 4096;
                }
            } else {
                D_800B4DC8_curMonkey->flags2 |= 4;

                if (D_800B4DC8_curMonkey->destDist < 200) {
                    m = Monkey_Rand_80032E50() * Monkey_Rand_80032E50();
                    a = m % 4096;
                    cc = rsin(a);
                    h = D_800B4DC8_curMonkey->flyRadius;
                    sC = h / 2 + h * (cc % 4096 + 0x1000) / 16384;
                    D_800B4DC8_curMonkey->dest.vx = D_800B4DC8_curMonkey->flyCenterX + sC * rsin(a) / 4096;
                    D_800B4DC8_curMonkey->dest.vy = D_800B4DB8_monkeyTarget->posY - 500;
                    D_800B4DC8_curMonkey->dest.vz = D_800B4DC8_curMonkey->flyCenterZ + sC * rcos(a) / 4096;
                }
            }
        }

        Monkey_UpdateToDest_800347F8();
        Monkey_UpdateSpeed_8003B9E0();

        if (D_800B4DC8_curMonkey->destDist > 100) {
            D_800B4DC8_curMonkey->posX += D_800B4DC8_curMonkey->vel.vx;
            D_800B4DC8_curMonkey->posZ += D_800B4DC8_curMonkey->vel.vz;
        }

        if (D_800B4DC8_curMonkey->flyTime < 240) {
            D_800B4DC8_curMonkey->posY -= 5;
        } else {
            s = rcos(D_800AEC40_monkeyClock * 4096 / 80);
            c = rcos(D_800AEC40_monkeyClock * 4096 / 40);
            p = rcos((D_800AEC40_monkeyClock - 1) * 4096 / 40);
            D_800B4DC8_curMonkey->posY += D_800B4DC8_curMonkey->vel.vy + (s * 30 / 4096 + 60) * (c - p) / 4096;
        }

        D_800B4DC8_curMonkey->posY = MIN(D_800B4DC8_curMonkey->posY,
            Ground_GetHeight_80043420(D_800B4DC8_curMonkey->posX, D_800B4DC8_curMonkey->posY, D_800B4DC8_curMonkey->posZ));

        if (D_800B4DC8_curMonkey->flyTime < 240) {
            Monkey_TurnToTarget_8003CC5C(0x71);
        }

        if (D_800B4DC8_curMonkey->shotsLeft > 0 && D_800AECE0_monkeyFlyAttack[D_800B4DC8_curMonkey->id] != 100) {
            Monkey_FlyAttack_8003CD44(D_800AECE0_monkeyFlyAttack[D_800B4DC8_curMonkey->id]);
        }

        if (Monkey_ActionRunning_80033A5C() == 0) {
            if (((D_800B4DC8_curMonkey->flags.w >> 23) & 1) && (t = Monkey_PickFlyAttack_800374D8()) != 100) {
                D_800AECE0_monkeyFlyAttack[D_800B4DC8_curMonkey->id] = t;
                Monkey_FlyAttack_8003CD44(t);
            } else {
                Monkey_RestartAnim_800331D0();
            }
        }
    }

    D_800B8D60_flyMonkeyLastX = D_800B4DC8_curMonkey->posX; // LastX/LastZ are written, never read
    D_800B8D62_flyMonkeyLastZ = D_800B4DC8_curMonkey->posZ;
}

void MonkeyAct_MoveCalm_8003D9F4(void) {
    VECTOR pos0;
    VECTOR pos1;
    u32 clock;
    s32 prevAction;

    clock = D_800AEC40_monkeyClock + D_800B4DC8_curMonkey->id;
    if ((clock % 3) == 0 && Monkey_DetectTarget_800405E4(1) != 0) {
        if (Monkey_InRoom29_35_43_800339AC() != 0 || ((D_800AEA20_monkeyActionInfo[D_800B4DC8_curMonkey->action].flags >> 6) & 1) == 0) {
            Monkey_QueueVoice_80033764(Monkey_AlertVoice_800356E0(), 0);
            Monkey_DecideAlert_80037570();
        } else {
            D_800B4DC8_curMonkey->alerted = 1;
            Monkey_StartNotice_80035800();
        }

        return;
    }

    if (Monkey_ReachedDest_8003518C() != 0) {
        prevAction = D_800B4DC8_curMonkey->action;

        if (D_800B4DC8_curMonkey->turnSteps > 0) {
            if (D_800B4DC8_curMonkey->action == 0x1A || D_800B4DC8_curMonkey->action == 0x35) {
                Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[0], &pos0);
                Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[1], &pos1);
                D_800B4DC8_curMonkey->dest.vx = pos0.vx - pos1.vx;
                D_800B4DC8_curMonkey->dest.vz = pos0.vz - pos1.vz;
            }
        }

        Monkey_SelectNode_8003B094(1, 0);
        Monkey_DecideCalm_80037928();

        if (D_800B4DC8_curMonkey->action != 9) {
            Monkey_PlanTurn_8003C224();
        }

        if (D_800B4DC8_curMonkey->action != prevAction) {
            return;
        }
    }

    if (Monkey_ActionRunning_80033A5C() != 0) {
        if (Monkey_IsSwimming_80033C20() != 0) {
            if (D_800B4DC8_curMonkey->turnLeft > 0) {
                Monkey_StepTurnLerp_8003C588();
            }
        } else if (D_800B4DC8_curMonkey->turnSteps > 0) {
            ApplyMatrixSV(&D_800B4DC8_curMonkey->mat, &D_800B4DC8_curMonkey->dir, &D_800B4DC8_curMonkey->dir);
            D_800B4DC8_curMonkey->turnSteps--;
        }

        if (D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_3D) {
            D_800B4DC8_curMonkey->posY += D_800B4DC8_curMonkey->vel.vy;
        }

        D_800B4DC8_curMonkey->posX += D_800B4DC8_curMonkey->vel.vx;
        D_800B4DC8_curMonkey->posZ += D_800B4DC8_curMonkey->vel.vz;
    } else {
        Monkey_DecideCalm_80037928();
    }
}

void MonkeyAct_InPlace_8003DC9C(void) {
    VECTOR pos0;
    VECTOR pos1;
    Monkey *q1;
    Monkey *q7;
    u32 fl5, fl8;
    s32 objIdx, st4, st6, st10;
    u8 c;
    s32 st3;
    Monkey *pq;
    s32 lostCount;
    Monkey **pp;
    MonkeyNode **ps;
    Monkey *p;
    Monkey *p6;

    p = D_800B4DC8_curMonkey;
    if (D_800B4DC0_monkeyNodes[p->nodeHistory[1]].flags & MONKEY_NODE_ON_ZAKO) {
        if (p->alerted == 0) {
            if (Monkey_DetectTarget_800405E4(1) != 0) {
                Monkey_QueueVoice_80033764(Monkey_AlertVoice_800356E0(), 0);
                D_800B4DC8_curMonkey->alerted = 1;
                D_800B4DC8_curMonkey->flags.b[1] = 0;
            }
        } else {
            lostCount = p->flags.b[1];
            if (lostCount >= Monkey_LostSightLimit_80033020()) {
                D_800B4DC8_curMonkey->alerted = 0;
                D_800B4DC8_curMonkey->flags.b[1] = 0;
            } else if (D_800AEC40_monkeyClock % 300 == 0 && Monkey_DetectTarget_800405E4(1) == 0) {
                D_800B4DC8_curMonkey->flags.b[1]++;
            }
        }

        if (FLAG3(D_800B4DC8_curMonkey->action) && Monkey_ActionRunning_80033A5C() == 0) {
            if (D_800B4DC8_curMonkey->shotsLeft > 0) {
                Monkey_RestartAnim_800331D0();
            } else {
                Monkey_SetAction_80033240(0x29);
            }
        }

        {
        Monkey *p2 = D_800B4DC8_curMonkey;
        s32 st2;
        if (p2->action == 0x29 || FLAG3(st2 = p2->action)) {
            if (Zako_GetStatusBySpawn_80052C6C(D_800B4DC0_monkeyNodes[p2->nodeHistory[0]].param / 100) == 1) {
                u16 t;
                Monkey *p3;
                Monkey_StartHop_80036480();
                p3 = D_800B4DC8_curMonkey;
                t = p3->nodeHistory[0];
                p3->nodeHistory[0] = p3->nodeHistory[1];
                p3->nodeHistory[1] = t;
                Monkey_RefreshNodeDest_800355FC();
            } else {
                Monkey *p4;
                Monkey *p5;
                Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[1], &pos1);
                Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[0], &pos0);
                p4 = D_800B4DC8_curMonkey;
                p4->dest.vx = pos0.vx;
                p4->dest.vy = pos0.vy;
                p4->dest.vz = pos0.vz;
                p4->dir.vx = pos0.vx - pos1.vx;
                p4->dir.vy = 0;
                p4->dir.vz = pos0.vz - pos1.vz;
                VectorNormalSS(&p4->dir, &p4->dir);
                p5 = D_800B4DC8_curMonkey;
                p5->posX = pos1.vx;
                p5->posY = pos1.vy + 0x32;
                p5->posZ = pos1.vz;

                if (!(p5->edgeFlags & MONKEY_EDGE_3D) &&
                    !(D_800B4DC0_monkeyNodes[p5->nodeHistory[0]].flags & MONKEY_NODE_ON_ZAKO)) {
                    D_800B4DC8_curMonkey->posY = Ground_GetHeight_80043420(p5->posY, p5->posY - 0x32, p5->posZ);
                }
            }

            if (Monkey_ActionRunning_80033A5C() == 0) {
                if (((D_800B4DC8_curMonkey->flags.w >> 23) & 1) && Monkey_PickAttack_800373AC() != 0x64) {
                    return;
                }

                Monkey_RestartAnim_800331D0();
            }
        } else if (p2->action == MONKEY_ACTION_HOP) {
            s16 ground;
            s32 hop;
            hop = p2->hopFrame;
            p2->posY = p2->hopBaseY - hop * 100 + hop * 4 * hop;
            p2->hopFrame++;
            q1 = D_800B4DC8_curMonkey;
            ground = Ground_GetHeight_80043420(q1->posX, q1->posY, q1->posZ);
            if (ground < q1->posY) {
                Monkey_SetAction_80033240(0x2B);
                D_800B4DC8_curMonkey->dir.vx = 0x1000;
                D_800B4DC8_curMonkey->dir.vy = 0;
                D_800B4DC8_curMonkey->dir.vz = 0;
                D_800B4DC8_curMonkey->angVel.vx = 0;
                D_800B4DC8_curMonkey->angVel.vy = 0;
                D_800B4DC8_curMonkey->angVel.vz = 0;
                D_800B4DC8_curMonkey->posY = ground;
            }

            if (Monkey_ActionRunning_80033A5C() == 0) {
                Monkey_RestartAnim_800331D0();
            }
        } else if (p2->action == 0x2B) {
            if (Monkey_ActionRunning_80033A5C() == 0) {
                Monkey_RestartAnim_800331D0();
                return;
            }
        }
        }

        if (!FLAG3(D_800B4DC8_curMonkey->action)) {
            return;
        }
    } else {
        if (D_800B4DC0_monkeyNodes[p->nodeHistory[0]].flags & MONKEY_NODE_AT_OBJECT) {
            objIdx = D_800B4DC0_monkeyNodes[p->nodeHistory[0]].param;
            p->posX = D_800EC410_game.roomObjs[objIdx].x;
            p->posY = D_800EC410_game.roomObjs[objIdx].y;
            p->posZ = D_800EC410_game.roomObjs[objIdx].z;
            D_800B4DC8_curMonkey->posY = Ground_GetHeight_80043420(p->posX, p->posY - 0x40, p->posZ);
        }
    }

    p6 = D_800B4DC8_curMonkey;
    if (p6->action == MONKEY_ACTION_IDLE && p6->idleWait-- <= 0) {
        s32 lim;
        // lim is set by a comma expression so it is computed only after the 2000 test;
        // a plain lim < 2000 - targetDist reloads targetDist after the call; needed for the byte match
        if (((p6->flags.w >> 19) & 1) ||
            (p6->targetDist < 2000 && (lim = 2000 - p6->targetDist, (Monkey_Rand_80032E50() % 2000) < lim) &&
             (Monkey_Rand_80032E50() % 10) < 3)) {
            s32 angle;
            Monkey *p7 = D_800B4DC8_curMonkey;
            angle = p7->targetAngle;

            if ((p7->flags.w >> 19) & 1) {
                Monkey_QueueVoice_80033764(Monkey_LookVoice_80035770(), 0);
            }

            if ((u32)(angle - 0x156) < 0x555) {
                D_800B4DC8_curMonkey->action = 0xD;
            } else if ((u32)(angle - 0x556) < 0x555) {
                D_800B4DC8_curMonkey->action = 0x13;
            } else if ((u32)(angle - 0x956) < 0x555) {
                D_800B4DC8_curMonkey->action = 0x10;
            } else if ((u32)angle < 0x2E4 || (u32)(angle - 0xD1D) < 0x2E4) {
                D_800B4DC8_curMonkey->action = 0x3A;
            }
        } else {
            switch (Monkey_Rand_80032E50() & 3) {
            case 0:
                D_800B4DC8_curMonkey->action = 0xD;
                break;
            case 1:
                D_800B4DC8_curMonkey->action = 0x10;
                break;
            case 2:
                D_800B4DC8_curMonkey->action = 0x13;
                break;
            case 3:
                D_800B4DC8_curMonkey->action = 0x3A;
                break;
            }
        }

        Monkey_RestartAnim_800331D0();
        return;
    }

    if (Monkey_ActionRunning_80033A5C() != 0) {
        if (Monkey_StageKind368OrRoom46_80033A0C() != 0 && D_800B4DC8_curMonkey->action == 0xB && D_800EC410_game.transitionReq.b == TRANSITION_PLAYING) {
            Monkey_DecideAlert_80037570();
            D_800AEC3C_monkeyTick = 0;
        }

        st4 = D_800B4DC8_curMonkey->action;
        if (st4 == MONKEY_ACTION_IDLE && (D_800AEC40_monkeyClock + D_800B4DC8_curMonkey->id) % 3 == 0 && Monkey_DetectTarget_800405E4(1) != 0) {
            if (Monkey_InRoom29_35_43_800339AC() != 0 || !((D_800AEA20_monkeyActionInfo[D_800B4DC8_curMonkey->action].flags >> 6) & 1)) {
                Monkey_QueueVoice_80033764(Monkey_AlertVoice_800356E0(), 0);
                Monkey_DecideAlert_80037570();
            } else {
                D_800B4DC8_curMonkey->alerted = st4;
                Monkey_StartNotice_80035800();
            }

            return;
        }

        fl5 = D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].flags;
        if (fl5 & MONKEY_NODE_WAIT_ZAKO) {
            if (Zako_GetStatusBySpawn_80052C6C(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].param) == 2 || Zako_GetStatusBySpawn_80052C6C(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].param) == 1) {
                Monkey_DecideAlert_80037570();
            } else if ((D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].flags & MONKEY_NODE_WAIT_ZAKO) && (Monkey_Rand_80032E50() % 20) == 0) {
                Zako_SignalBySpawn_80052CC0(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].param, ZAKO_SIGNAL_MONKEY_IN_PLACE);
            }
        } else if ((fl5 & MONKEY_NODE_ON_ZAKO) || FLAG3(D_800B4DC8_curMonkey->action)) {
            if (!(fl5 & MONKEY_NODE_ON_ZAKO) && D_800B4DC8_curMonkey->shotsLeft <= 0) {
                Monkey_DecideAlert_80037570();
            } else {
                st6 = D_800B4DC8_curMonkey->action;
                if (FLAG3(st6) && D_800B4DC8_curMonkey->shotsLeft > 0) {
                    if (st6 == 0x22 && D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[1].count != 0 && D_800B4DC8_curMonkey->targetDist >= D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[1].minDist && D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[1].maxDist >= D_800B4DC8_curMonkey->targetDist) {
                        if (D_800AEC40_monkeyClock % 5 == 0) {
                            Monkey_FireMissile_80033E10();
                        }
                    } else if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_MGUN && D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[0].count != 0 && D_800B4DC8_curMonkey->targetDist >= D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[0].minDist && D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[0].maxDist >= D_800B4DC8_curMonkey->targetDist) {
                        Monkey_FireGun_80033E6C(0);
                    } else if (D_800B4DC8_curMonkey->action == 0x38 && D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[5].count != 0 && D_800B4DC8_curMonkey->targetDist >= D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[5].minDist && D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[5].maxDist >= D_800B4DC8_curMonkey->targetDist) {
                        Monkey_FireGun_80033E6C(5);
                    } else if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_STONE && D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[4].count != 0 && D_800B4DC8_curMonkey->targetDist >= D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[4].minDist && D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[4].maxDist >= D_800B4DC8_curMonkey->targetDist) {
                        if (D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start == D_800B4DC8_curMonkey->animFrame - 10) {
                            Monkey_ThrowStone_800343D0();
                        }
                    } else if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_COCONUT && D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[3].count != 0 && D_800B4DC8_curMonkey->targetDist >= D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[3].minDist && D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[3].maxDist >= D_800B4DC8_curMonkey->targetDist) {
                        if (D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start == D_800B4DC8_curMonkey->animFrame - 0x19) {
                            Monkey_ThrowCoconut_8003442C();
                        }
                    } else if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_SCRATCH && D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[7].count != 0 && D_800B4DC8_curMonkey->targetDist >= D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[7].minDist && D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].attacks[7].maxDist >= D_800B4DC8_curMonkey->targetDist) {
                        if ((D_800B4DC8_curMonkey->animFrame - D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start) % 10 == 3 ||
                            (D_800B4DC8_curMonkey->animFrame - D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start) % 10 == 7) {
                            Monkey_SpawnEnemyShot_80033CEC(3);
                            Monkey_QueueVoice_80033764(0x48, 0);
                        }
                    } else {
                        D_800B4DC8_curMonkey->shotsLeft--;
                    }
                }
            }
        }
    } else {
        if (Monkey_StageKind368OrRoom46_80033A0C() != 0 && D_800EC410_game.transitionReq.b != TRANSITION_PLAYING) {
            Monkey_RestartAnim_800331D0();
        } else {
            q7 = D_800B4DC8_curMonkey;
            if (q7->action == MONKEY_ACTION_SCRATCH) {
                q7->shotsLeft--;
                q7->actionTime++;

                if (D_800B4DC8_curMonkey->shotsLeft <= 0) {
                    Monkey_SpawnEnemyShot_80033CEC(4);
                }
            } else if (!(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].flags & MONKEY_NODE_ON_ZAKO) && FLAG3(D_800B4DC8_curMonkey->action) && D_800B4DC8_curMonkey->shotsLeft <= 0) {
                Monkey_DecideAlert_80037570();
            } else if (!(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].flags & MONKEY_NODE_ON_ZAKO) && FLAG3(D_800B4DC8_curMonkey->action) && D_800B4DC8_curMonkey->shotsLeft > 0) {
                Monkey_RestartAnim_800331D0();
            } else {
                pp = &D_800B4DC8_curMonkey;
                ps = &D_800B4DC0_monkeyNodes;
                pq = *pp;
                fl8 = (*ps)[pq->nodeHistory[1]].flags;
                if (fl8 & MONKEY_NODE_WAIT_ZAKO) {
                    if (Zako_GetStatusBySpawn_80052C6C((*ps)[pq->nodeHistory[1]].param) == 2) {
                        Monkey_DecideAlert_80037570();
                    }
                } else {
                    c = pq->action;
                    if (c == 0x27 || c == 0x28 || c == 0x17 || c == 0x18 || c == 0x29) {
                        Monkey_DecideCalm_80037928();
                        return;
                    }

                    if (((*ps)[pq->nodeHistory[0]].flags & MONKEY_NODE_AT_OBJECT) || c == MONKEY_ACTION_IDLE) {
                        Monkey_RestartAnim_800331D0();
                        return;
                    }

                    st3 = pq->action;
                    if (FLAG3(st3) ||
                        (pq->action == MONKEY_ACTION_STONE && pq->shotsLeft <= 0) ||
                        (pq->action == MONKEY_ACTION_SCRATCH && pq->shotsLeft <= 0) ||
                        (pq->action == MONKEY_ACTION_MGUN && pq->shotsLeft <= 0) ||
                        (pq->action == 0x38 && pq->shotsLeft <= 0) ||
                        (pq->action == MONKEY_ACTION_COCONUT && pq->shotsLeft <= 0) ||
                        ((fl8 & MONKEY_NODE_WAIT) && pq->nodeWait == 0) ||
                        (((*ps)[(*pp)->nodeHistory[1]].flags & MONKEY_NODE_WAIT_UNTIL_NEAR) && Monkey_StageKind368OrRoom46_80033A0C() == 0 &&
                         (*pp)->targetDist < (*ps)[(*pp)->nodeHistory[1]].param) ||
                        ((D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].flags &
                          MONKEY_NODE_WAIT_WHILE_NEAR) &&
                         D_800B4DC8_curMonkey->targetDist >= 0x5DD) ||
                        ((D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].flags & MONKEY_NODE_WAIT_ZAKO) && Zako_GetStatusBySpawn_80052C6C(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].param) == 2) ||
                        (D_800B4DC8_curMonkey->alerted == 1 && !FLAG3(D_800B4DC8_curMonkey->action) && Monkey_NodeHasTrigger_80034A14(D_800B4DC8_curMonkey->nodeHistory[1]) == 0) ||
                        (D_800B4DC8_curMonkey->action != MONKEY_ACTION_SCRATCH &&
                         ((!(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].flags & MONKEY_NODE_WAIT_ZAKO) && Monkey_NodeHasTrigger_80034A14(D_800B4DC8_curMonkey->nodeHistory[1]) == 0 &&
                           (D_800AEC40_monkeyClock + D_800B4DC8_curMonkey->id + 3) % 150 == 0 && Monkey_DetectTarget_800405E4(1) == 0) ||
                          (D_800B4DC8_curMonkey->action != MONKEY_ACTION_SCRATCH && Monkey_NodeHasTrigger_80034A14(D_800B4DC8_curMonkey->nodeHistory[1]) == 0 && D_800B4DC8_curMonkey->targetDist < 200)))) {
                        if (D_800B4DC8_curMonkey->action == 0xB && (u32)(D_800B4DC8_curMonkey->targetDist - 300) >= 0x4B1) {
                            Monkey_DecideAlert_80037570();
                        } else {
                            Monkey_Decide_800378E0();
                        }
                    }
                }
            }
        }

        Monkey_RestartAnim_800331D0();
    }

    st10 = D_800B4DC8_curMonkey->action;
    if (st10 == MONKEY_ACTION_STONE || st10 == MONKEY_ACTION_MGUN || st10 == 0x38) {
        Monkey_TurnToTarget_8003CC5C(0xAA);
    } else if (st10 == 0xB && Monkey_StageKind368OrRoom46_80033A0C() == 0) {
        Monkey_TurnToTarget_8003CC5C(0x11C);
    } else if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_SCRATCH) {
        Monkey_TurnToTarget_8003CC5C(0x1FE);
    }
}

void MonkeyAct_LookStart_8003F1AC(void) {
    Monkey *p;
    u8 var;
    u16 r;

    if (Monkey_ActionRunning_80033A5C() != 0) {
        if (((D_800AEC40_monkeyClock + D_800B4DC8_curMonkey->id) % 3) == 0 && Monkey_DetectTarget_800405E4(1) != 0) {
            if (Monkey_InRoom29_35_43_800339AC() != 0 ||
                ((D_800AEA20_monkeyActionInfo[D_800B4DC8_curMonkey->action].flags >> 6) & 1) == 0) {
                Monkey_QueueVoice_80033764(Monkey_AlertVoice_800356E0(), 0);
                Monkey_DecideAlert_80037570();
            } else {
                D_800B4DC8_curMonkey->alerted = 1;
                Monkey_StartNotice_80035800();
            }
        }
    } else {
        r = Monkey_Rand_80032E50();
        p = D_800B4DC8_curMonkey;
        p->lookTime = (r % 20) + 0xA;

        switch (p->action) {
        case 0xD:
            var = 0xE;
            break;
        case 0x10:
            var = 0x11;
            break;
        case 0x13:
            var = 0x14;
            break;
        case 0x3A:
            var = 0x3B;
            break;
        default:
            return;
        }

        p->action = var;
    }
}

void MonkeyAct_LookHold_8003F328(void) {
    s32 mode;
    s32 t;

    D_800B4DC8_curMonkey->lookTime--;
    t = (u16) D_800B4DC8_curMonkey->lookTime;
    if ((t & 7) == 0) {
        switch (D_800B4DC8_curMonkey->action) {
        case 0xE:
            mode = 2;
            break;
        case 0x11:
            mode = 4;
            break;
        case 0x14:
            mode = 3;
            break;
        case 0x3B:
            mode = 1;
            break;
        default:
            mode = 0;
            break;
        }

        if (Monkey_DetectTarget_800405E4(mode) != 0) {
            D_800B4DC8_curMonkey->alerted = 1;

            if (Monkey_InRoom29_35_43_800339AC() != 0) {
                Monkey_QueueVoice_80033764(Monkey_AlertVoice_800356E0(), 0);
                Monkey_DecideAlert_80037570();
            } else {
                D_800B4DC8_curMonkey->alerted = 1;
                Monkey_StartNotice_80035800();
            }
        }
    } else if ((s16) t < 0) {
        switch (D_800B4DC8_curMonkey->action) {
        case 0xE:
            D_800B4DC8_curMonkey->action = 0xF;
            break;
        case 0x11:
            D_800B4DC8_curMonkey->action = 0x12;
            break;
        case 0x14:
            D_800B4DC8_curMonkey->action = 0x15;
            break;
        default:
            D_800B4DC8_curMonkey->action = 0x3C;
            break;
        }

        Monkey_RestartAnim_800331D0();
    } else if (Monkey_ActionRunning_80033A5C() != 0) {
        Monkey_StartEdgeAction_80036CF0();
    } else {
        Monkey_RestartAnim_800331D0();
    }
}

void MonkeyAct_LookEnd_8003F4D4(void) {
    u16 value;

    if (Monkey_ActionRunning_80033A5C() == 0) {
        value = Monkey_Rand_80032E50();
        if ((value % 6) == 0) {
            Monkey_StartIdle_80036320();
        } else {
            Monkey_DecideCalm_80037928();
        }
    }
}

s32 MonkeyAct_Jump_8003F550(void) {
    VECTOR nodePos;
    u16 t;
    u8 c;

    t = D_800B4DC8_curMonkey->actionTime;

    if (D_800B4DC8_curMonkey->actionTime < D_800B4DC8_curMonkey->actionLen) {
        if (D_800B4DC8_curMonkey->action != MONKEY_ACTION_HIDDEN_MOVE) {
            if (D_800B4DC8_curMonkey->actionTime < (D_800B4DC8_curMonkey->actionLen >> 1)) {
                if (D_800B4DC8_curMonkey->animFrame < D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start + (u16)D_800B4DC8_curMonkey->animOfs) {
                    D_800B4DC8_curMonkey->animFrame = D_800B4DC8_curMonkey->animFrame + 1;
                }
            } else if (D_800B4DC8_curMonkey->actionTime >= (D_800B4DC8_curMonkey->actionLen - ((u16)D_800B4DC8_curMonkey->animSpan >> 1))) {
                if (Monkey_ActionRunning_80033A5C() != 0) {
                    D_800B4DC8_curMonkey->animFrame = D_800B4DC8_curMonkey->animFrame + 1;
                }
            }

            D_800B4DC8_curMonkey->animFrame = (D_800B4DC8_curMonkey->animFrame < D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].end)
                ? D_800B4DC8_curMonkey->animFrame
                : D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].end;
            D_800B4DC8_curMonkey->posX = D_800B4DC8_curMonkey->jumpStart.vx + (D_800B4DC8_curMonkey->jumpVel.vx >> 12) * (s16) t;
            D_800B4DC8_curMonkey->posZ = D_800B4DC8_curMonkey->jumpStart.vz + (D_800B4DC8_curMonkey->jumpVel.vz >> 12) * (s16) t;
            D_800B4DC8_curMonkey->posY =
                (Monkey_EdgeY_80040D1C(1) < D_800B4DC8_curMonkey->jumpStart.vy + (D_800B4DC8_curMonkey->jumpVel.vy * (s16) t) / 4096 +
                                        ((s16) t * 300) * (s16) t / 100)
                    ? Monkey_EdgeY_80040D1C(1)
                    : D_800B4DC8_curMonkey->jumpStart.vy + (D_800B4DC8_curMonkey->jumpVel.vy * (s16) t) / 4096 +
                          ((s16) t * 300) * (s16) t / 100;
        }

        D_800B4DC8_curMonkey->actionTime = D_800B4DC8_curMonkey->actionTime + 1;
    } else {
        Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[0], &nodePos);

        if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_HIDDEN_MOVE) {
            D_800B4DC8_curMonkey->posX = nodePos.vx;
            D_800B4DC8_curMonkey->posY = nodePos.vy;
            D_800B4DC8_curMonkey->posZ = nodePos.vz;
        }

        if (Monkey_SelectNode_8003B094(1, 0) != 0) {
            Monkey_Decide_800378E0();
        } else if (Monkey_StageKind368OrRoom46_80033A0C() == 0) {
            c = D_800B4DC8_curMonkey->action;
            if (c != 9 && c != MONKEY_ACTION_DASH && c != 0x1A && c != 0x35 && Monkey_IsSwimming_80033C20() == 0) {
                Monkey_SetAction_80033240(0);
            }
        }
    }
}

s32 MonkeyAct_JumpPhased_8003F88C(void) {
    VECTOR nodePos;
    u16 t;
    u8 c;

    c = D_800B4DC8_curMonkey->action;
    t = D_800B4DC8_curMonkey->actionTime;

    switch (c) {
    case 0x2C:
        if (Monkey_ActionRunning_80033A5C() == 0) {
            D_800B4DC8_curMonkey->action = 0x2D;
        }
        break;
    case 0x2D:
    default:
        if ((s16) t >= D_800B4DC8_curMonkey->actionLen) {
            D_800B4DC8_curMonkey->action = 0x2E;
            Monkey_RestartAnim_800331D0();
            Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[0], &nodePos);
            // dead branch: action was just set to 0x2E
            if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_HIDDEN_MOVE) {
                D_800B4DC8_curMonkey->posX = nodePos.vx;
                D_800B4DC8_curMonkey->posY = nodePos.vy;
                D_800B4DC8_curMonkey->posZ = nodePos.vz;
            }
        } else {
            if (D_800B4DC8_curMonkey->animFrame < D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].end) {
                Monkey_StepAnim_800330E8();
            }

            D_800B4DC8_curMonkey->posX = D_800B4DC8_curMonkey->jumpStart.vx + (D_800B4DC8_curMonkey->jumpVel.vx >> 12) * (s16) t;
            D_800B4DC8_curMonkey->posZ = D_800B4DC8_curMonkey->jumpStart.vz + (D_800B4DC8_curMonkey->jumpVel.vz >> 12) * (s16) t;
            D_800B4DC8_curMonkey->posY =
                (Monkey_EdgeY_80040D1C(1) < D_800B4DC8_curMonkey->jumpStart.vy + (D_800B4DC8_curMonkey->jumpVel.vy * (s16) t) / 4096 +
                                        ((s16) t * 300) * (s16) t / 100)
                    ? Monkey_EdgeY_80040D1C(1)
                    : D_800B4DC8_curMonkey->jumpStart.vy + (D_800B4DC8_curMonkey->jumpVel.vy * (s16) t) / 4096 +
                          ((s16) t * 300) * (s16) t / 100;
            D_800B4DC8_curMonkey->actionTime = D_800B4DC8_curMonkey->actionTime + 1;
        }
        break;
    case 0x2E:
        if (Monkey_ActionRunning_80033A5C() == 0) {
            if (Monkey_SelectNode_8003B094(1, 0) != 0) {
                Monkey_Decide_800378E0();
            } else if (Monkey_StageKind368OrRoom46_80033A0C() == 0) {
                c = D_800B4DC8_curMonkey->action;
                if (c != 9 && c != MONKEY_ACTION_DASH && c != 0x1A && c != 0x35 && Monkey_IsSwimming_80033C20() == 0) {
                    Monkey_SetAction_80033240(0);
                }
            }
        }
        break;
    }
}

s32 MonkeyAct_Dash_8003FB64(void) {
    if (Monkey_ReachedDest_8003518C() != 0) {
        Monkey_SelectNode_8003B094(1, 1);
        Monkey_Decide_800378E0();
    } else {
        if (D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_3D) {
            D_800B4DC8_curMonkey->posY += D_800B4DC8_curMonkey->vel.vy;
        }

        D_800B4DC8_curMonkey->posX += D_800B4DC8_curMonkey->vel.vx;
        D_800B4DC8_curMonkey->posZ += D_800B4DC8_curMonkey->vel.vz;
    }

    if (D_800B4DC8_curMonkey->actionTime < 0x1E) {
        D_800B4DC8_curMonkey->actionTime = D_800B4DC8_curMonkey->actionTime + 1;
    }
}

void MonkeyAct_DashBrake_8003FC28(void) {
    D_800B4DC8_curMonkey->actionTime++;
    if (D_800B4DC8_curMonkey->actionTime < D_800B4DC8_curMonkey->actionLen) {
        if (D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_3D) {
            D_800B4DC8_curMonkey->posY += D_800B4DC8_curMonkey->vel.vy;
        }

        D_800B4DC8_curMonkey->posX += D_800B4DC8_curMonkey->vel.vx;
        D_800B4DC8_curMonkey->posZ += D_800B4DC8_curMonkey->vel.vz;
    } else {
        Monkey_StartDashStop_80036194();
    }
}

// Unreferenced action handler (sits between MonkeyAct_DashBrake and MonkeyAct_Fall): Monkey_Decide once the action has ended.
void MonkeyAct_DecideAtEnd_8003FCC8(void) {
    if (Monkey_ActionRunning_80033A5C() == 0) {
        Monkey_Decide_800378E0();
    }
}

void MonkeyAct_Fall_8003FCF8(void) {
    Monkey *m;
    s32 y;
    s32 ground;

    m = D_800B4DC8_curMonkey;
    y = m->hopBaseY + (m->actionTimer * 6) * m->actionTimer;
    m->posY = y;
    ground = Ground_GetHeight_80043420(m->posX, y + 0x32, m->posZ);
    if (ground < m->posY) {
        Monkey_Land_80035DF8();
        D_800B4DC8_curMonkey->posY = ground;
    }

    D_800B4DC8_curMonkey->actionTimer++;
}

void MonkeyAct_JumpUp_8003FD9C(void) {
    s16 t;
    u16 x;
    u8 c;

    t = D_800B4DC8_curMonkey->actionTime;
    x = D_800B4DC8_curMonkey->actionTime;

    if (t < D_800B4DC8_curMonkey->actionLen) {
        if (D_800B4DC8_curMonkey->action != MONKEY_ACTION_HIDDEN_MOVE) {
            if (t < (D_800B4DC8_curMonkey->actionLen >> 1)) {
                if (D_800B4DC8_curMonkey->animFrame < D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].start + (u16)D_800B4DC8_curMonkey->animOfs) {
                    D_800B4DC8_curMonkey->animFrame = D_800B4DC8_curMonkey->animFrame + 1;
                }
            } else if (t >= (D_800B4DC8_curMonkey->actionLen - ((u16)D_800B4DC8_curMonkey->animSpan >> 1))) {
                if (Monkey_ActionRunning_80033A5C() != 0) {
                    D_800B4DC8_curMonkey->animFrame = D_800B4DC8_curMonkey->animFrame + 1;
                }
            }

            D_800B4DC8_curMonkey->animFrame = (D_800B4DC8_curMonkey->animFrame < D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].end)
                ? D_800B4DC8_curMonkey->animFrame
                : D_800B4DC8_curMonkey->animTable[Monkey_AnimId_80032EA4()].end;
            D_800B4DC8_curMonkey->posY =
                (Ground_GetHeight_80043420(D_800B4DC8_curMonkey->posX, D_800B4DC8_curMonkey->posY, D_800B4DC8_curMonkey->posZ) <
                 D_800B4DC8_curMonkey->jumpStart.vy - D_800B4DC8_curMonkey->jumpVel.vy * (s16) x + ((s16) x * 400) * (s16) x / 100)
                    ? Ground_GetHeight_80043420(D_800B4DC8_curMonkey->posX, D_800B4DC8_curMonkey->posY, D_800B4DC8_curMonkey->posZ)
                    : D_800B4DC8_curMonkey->jumpStart.vy - D_800B4DC8_curMonkey->jumpVel.vy * (s16) x + ((s16) x * 400) * (s16) x / 100;
        }

        D_800B4DC8_curMonkey->actionTime = D_800B4DC8_curMonkey->actionTime + 1;
    } else if (Monkey_SelectNode_8003B094(1, 0) != 0) {
        Monkey_Decide_800378E0();
    } else if (Monkey_StageKind368OrRoom46_80033A0C() == 0) {
        c = D_800B4DC8_curMonkey->action;
        if (c != 9 && c != MONKEY_ACTION_DASH && c != 0x1A && c != 0x35 && Monkey_IsSwimming_80033C20() == 0) {
            Monkey_SetAction_80033240(0);
        }
    }
}

void MonkeyAct_AfterFall_8004004C(void) {
#ifdef APE_NATIVE
    VECTOR pos;
#else
    Vec3i pos;
#endif
    u16 i;
    u16 best;
    u16 min;
    u16 d;

    min = 60000;

    if (Monkey_ActionRunning_80033A5C() == 0) {
        for (i = 0; i < D_800B4DD8_monkeyNodeCount; i++) {
            if (D_800B4DC0_monkeyNodes[i].flags & MONKEY_NODE_FALL_REENTRY) {
                Monkey_NodePos_80034F18(i, (VECTOR *)&pos);
                d = Vec_Distance_800346A4((VECTOR *)&D_800B4DC8_curMonkey->posX, (VECTOR *)&pos);
                if (min > d) {
                    best = i;
                    min = d;
                }
            }
        }

        Monkey_PushNode_800350A0(best);
        Monkey_SetEdge_8003B694(D_800B4DC8_curMonkey->nodeHistory[1] = Monkey_NodeLink_8003388C(best, 0), D_800B4DC8_curMonkey->nodeHistory[0]);

        if (Monkey_EnterNode_80040DB0(best) == 0) {
            Monkey_DecideAlert_80037570();
        }
    }
}

void MonkeyAct_Notice_80040190(void) {
    Monkey *self;
    TargetPosLowSigned *other;

    if (Monkey_AnimJustStarted_80033AEC() != 0) {
        self = D_800B4DC8_curMonkey;
        other = (TargetPosLowSigned *)D_800B4DB8_monkeyTarget;
        self->dir.vx = other->posX - self->posX;
        self->dir.vy = 0;
        self->dir.vz = other->posZ - self->posZ;
        VectorNormalSS(&self->dir, &self->dir);
    }

    if (Monkey_ActionRunning_80033A5C() == 0) {
        Monkey_SelectNode_8003B094(0, 0);
        Monkey_DecideAlert_80037570();
    }
}

// ---- Sight and the goal field --------------------------------------------

s32 Monkey_LineOfSight_80040214(s32 mode) {
    SVECTOR tp;
    s32 stepx;
    s32 stepz;
    u8 flagY;
    u8 flagXZ;
    s32 mx;
    s32 my;
    s32 dist;
    s32 tx;
    s32 ty;
    s32 tz;
    s32 mz;
    s32 i;
    s32 dy;
    s16 i16;
    s32 px;
    s32 pz;
    s16 h;
    Monkey *m;

    m = D_800B4DC8_curMonkey;
    if (m->targetDist < 0xFA) {
        return 1;
    }

    if (mode == 1 && ((D_800AEC40_monkeyClock + m->id) & 1) == 0) {
        return (m->flags.w >> 28) & 1;
    }

    if (D_800B4DC4_monkeyTargetIsRcCar == 0) {
        Model_GetRootTrans_800154FC((SkinnedModel *)D_800B4DB8_monkeyTarget, (Bytes8 *)&tp);
    } else {
        tp.vx = D_800B4DB8_monkeyTarget->posX;
        tp.vy = D_800B4DB8_monkeyTarget->posY;
        tp.vz = D_800B4DB8_monkeyTarget->posZ;
    }

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    dist = Vec_DistanceXZ_800345F4((VECTOR *)&D_800B4DC8_curMonkey->posX, &tp);
    if (dist == 0) {
        return 1;
    }

    tx = tp.vx;
    ty = tp.vy;
    my = D_800B4DC8_curMonkey->posY - 0x7D;
    tz = tp.vz;
    mx = D_800B4DC8_curMonkey->posX;
    mz = D_800B4DC8_curMonkey->posZ;
    if (tx == mx && tz == mz) {
        return 1;
    }

    m = D_800B4DC8_curMonkey;
    flagY = abs(my - ty) < 100;
    flagXZ = abs(mx - tx) > abs(mz - tz);
    dy = my - ty;
    stepz = ((m->posZ - tp.vz) << 12) / dist;
    stepx = ((m->posX - tp.vx) << 12) / dist;

    for (i = 1;; i++) {
        i16 = i;
        if (i16 >= dist / SquareRoot0(0x20000)) {
            break;
        }

        px = tx + SquareRoot0(0x20000) * i16 * stepx / 4096;
        pz = tz + SquareRoot0(0x20000) * i16 * stepz / 4096;

        if (flagY) {
            if (Ground_GetHeight_80043420(px, my, pz) - ty < -200) {
                return 0;
            }
        } else {
            if (flagXZ) {
                h = ty + dy * (px - tx) / (mx - tx);
            } else {
                h = ty + dy * (pz - tz) / (mz - tz);
            }

            if (Ground_GetHeight_80043420(px, h, pz) - h < -50) {
                return 0;
            }
        }
    }

    return 1;
}

s32 Monkey_DetectTarget_800405E4(u32 sector) {
    s32 k;
    s32 angle;
    s32 flag;
    s32 ok;
    u32 v;

    if (Monkey_StageKind368OrRoom46_80033A0C() != 0) {
        D_800B4DC8_curMonkey->flags.w |= MONKEY_FLAG_TARGET_DETECTED;
        return 1;
    }

    k = PLAYER_SIGHT_RUN;

    if (D_800B4DC4_monkeyTargetIsRcCar == 0) {
        k = D_800B4DB8_monkeyTarget->stateFlags & PLAYER_SIGHT_MASK;
    }

    if (D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].sight[k] > D_800B4DC8_curMonkey->targetDist ||
        D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].sight[PLAYER_SIGHT_MARU] > D_800B4DC8_curMonkey->targetDist) {
        if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_RUN || D_800B4DC8_curMonkey->action == MONKEY_ACTION_RUN_ATTACK) {
            D_800B4DC8_curMonkey->flags.w |= 0x20000000;
            D_800B4DC8_curMonkey->flags.w |= MONKEY_FLAG_TARGET_DETECTED;
            return 1;
        }

        if (k == PLAYER_SIGHT_MARU) {
            D_800B4DC8_curMonkey->flags.w |= MONKEY_FLAG_TARGET_DETECTED;
        return 1;
        }

        angle = D_800B4DC8_curMonkey->targetAngle;
        flag = 0;

        switch (sector) {
        case 0:
        default:
            flag = 1;
            ok = 1;
            break;
        case 1:
            flag = 1;
            ok = (angle >= 0 && angle < 0x239) || (angle >= 0xDC8 && angle < 0x1001);
            break;
        case 2:
            ok = angle >= 0x1C8 && angle < 0x639;
            break;
        case 3:
            ok = angle >= 0x5C8 && angle < 0xA39;
            break;
        case 4:
            ok = angle >= 0x9C8 && angle < 0xE39;
            break;
        }

        if (ok) {
            v = Monkey_LineOfSight_80040214(flag) & 1;
            D_800B4DC8_curMonkey->flags.w = (D_800B4DC8_curMonkey->flags.w & ~0x20000000) | (v << 29);
            D_800B4DC8_curMonkey->flags.w = (D_800B4DC8_curMonkey->flags.w & ~MONKEY_FLAG_TARGET_DETECTED) | (v << 28);
            return v;
        }

        D_800B4DC8_curMonkey->flags.w &= ~0x20000000;
        D_800B4DC8_curMonkey->flags.w &= ~MONKEY_FLAG_TARGET_DETECTED;
        return 0;
    }

    D_800B4DC8_curMonkey->flags.w &= ~0x20000000;
    D_800B4DC8_curMonkey->flags.w &= ~MONKEY_FLAG_TARGET_DETECTED;
    return 0;
}

void Monkey_ClearGoalField_80040810(void) {
    Monkey *p;
    s32 i;

    for (i = 0; i < D_800B4DD8_monkeyNodeCount; i++) {
        D_800B4DC0_monkeyNodes[i].goalField[D_800B4DC8_curMonkey->nearSlot] = 0;
    }

    p = D_800B4DC8_curMonkey;
    p->goalAge = 0;
    p->goalNode = -1;
    p->flags.w &= ~MONKEY_FLAG_GOAL_FIELD_DONE;
}

void Monkey_SpreadGoalField_8004088C(void) {
    Monkey *p;
    s32 flag;
    s32 i;
    s32 j;
    s32 cnt;
    u16 d;
    s32 k;
    s32 v;
    s16 m;

    flag = 0;
    p = D_800B4DC8_curMonkey;
    if ((p->flags.w >> 27) & 1) {
        if (D_800B4DC0_monkeyNodes[p->nodeHistory[0]].goalField[p->nearSlot] != 0) {
            return;
        }

        if (D_800B4DC0_monkeyNodes[p->nodeHistory[1]].goalField[p->nearSlot] != 0) {
            return;
        }

        p->flags.w &= ~MONKEY_FLAG_GOAL_FIELD_DONE;
        flag = 1;
    }

    D_800B4DC8_curMonkey->goalAge++;
    D_800B4DC8_curMonkey->flags.w &= ~MONKEY_FLAG_GOAL_FIELD_DONE;

    if ((u16)D_800B4DC8_curMonkey->goalAge % 2 == 1 && flag == 0) {
        for (i = 0; i < D_800B4DD8_monkeyNodeCount; i++) {
            if (D_800B4DC0_monkeyNodes[i].goalField[D_800B4DC8_curMonkey->nearSlot] != 0) {
                D_800B4DC0_monkeyNodes[i].goalField[D_800B4DC8_curMonkey->nearSlot] = MAX(MIN(D_800B4DC0_monkeyNodes[i].goalField[D_800B4DC8_curMonkey->nearSlot] + 1, 0xFF), 1);
            }
        }

        return;
    }

    D_800B4DC8_curMonkey->flags.w &= ~MONKEY_FLAG_GOAL_FIELD_DONE;
    cnt = 0;

    for (i = 0; i < D_800B4DD8_monkeyNodeCount; i++) {
        if (D_800B4DC0_monkeyNodes[i].goalField[D_800B4DC8_curMonkey->nearSlot] == 0) {
            for (j = 0; j < D_800B4DC0_monkeyNodes[i].linkCount; j++) {
                d = D_800B4DC0_monkeyNodes[i].links[j];
                k = d & 0x3FFF;
                if (D_800B4DC0_monkeyNodes[k].goalField[D_800B4DC8_curMonkey->nearSlot] >= 2 && (d & 0x4000) && Monkey_CanTakeLink_80037EAC(i, k)) {
                    cnt++;
                    D_800B4DC0_monkeyNodes[i].goalField[D_800B4DC8_curMonkey->nearSlot] = 1;
                }
            }
        }
    }

    D_800B4DC8_curMonkey->spreadCount = cnt;

    if (cnt == 0) {
        m = 0;
        D_800B4DC8_curMonkey->flags.w |= MONKEY_FLAG_GOAL_FIELD_DONE;

        for (i = 0; i < D_800B4DD8_monkeyNodeCount; i++) {
            v = D_800B4DC0_monkeyNodes[i].goalField[D_800B4DC8_curMonkey->nearSlot];
            if (v < m) {
                v = m;
            }

            m = v;
        }
    }
}

// ---- Node arrival and the per-monkey think -------------------------------

s32 Monkey_LerpEdgeY_80040BFC(VECTOR *p0, VECTOR *p1) {
    s32 x0 = p0->vx;
    s32 x1 = p1->vx;
    s32 z0 = p0->vz;
    s32 z1 = p1->vz;
    s32 y0 = p0->vy;
    s32 y1 = p1->vy;
    s32 dx = x0 - x1;
    s32 dz = z0 - z1;

    if (((dx == 0) && (dz == 0)) || (D_800B4DC8_curMonkey->action == 9)) {
        return D_800B4DC8_curMonkey->posY;
    }

    if (abs(dx) < abs(dz)) {
        return y1 + (((y0 - y1) * (D_800B4DC8_curMonkey->posZ - z1)) / dz);
    }

    return y1 + (((y0 - y1) * (D_800B4DC8_curMonkey->posX - x1)) / dx);
}

s32 Monkey_EdgeY_80040D1C(s16 fromJump) {
    VECTOR pos0;
    VECTOR pos1;

    Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[0], &pos0);

    if (fromJump != 0) {
        pos1.vx = D_800B4DC8_curMonkey->jumpStart.vx;
        pos1.vy = D_800B4DC8_curMonkey->jumpStart.vy;
        pos1.vz = D_800B4DC8_curMonkey->jumpStart.vz;
    } else {
        Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[1], &pos1);
    }

    return Monkey_LerpEdgeY_80040BFC(&pos0, &pos1);
}

s32 Monkey_EnterNode_80040DB0(s16 node) {
    s16 zako;
    s16 bone;
    s16 vertex;
    s16 ret;
    Monkey *m;
    Monkey *m2;
    u16 wait;
    u8 savedAlert;
    u16 kind;

    ret = 0;
    m = D_800B4DC8_curMonkey;
    if (m->state != MONKEY_STATE_ACTIVE) {
        return 0;
    }

    if (D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_HOLD) {
        m->flags.w |= MONKEY_FLAG_HOLD_NODE;
    } else {
        m->flags.w &= ~MONKEY_FLAG_HOLD_NODE;
    }

    m2 = D_800B4DC8_curMonkey;
    m2->flags.w &= ~MONKEY_FLAG_NODE_WAIT;

    if (m2->alerted == 1 && (D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_SPEED_BURST)) {
        m2->actionTime = 0;
        m2->actionLen = 0x1E;
        m2->flags2 |= 1;
        Monkey_QueueVoice_80033764(0x27, 0);
    }

    if (D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_SIGNAL_ZAKO) {
        Zako_SignalBySpawn_80052CC0(D_800B4DC0_monkeyNodes[node].param, ZAKO_SIGNAL_MONKEY_ENTER_NODE);
    }

    if (D_800B4DC0_monkeyNodes[node].flags & 0x800) {
        Mechanism_Signal_8005B8A0(0, D_800B4DC0_monkeyNodes[node].param, 0);
    }

    if (D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_SIGNAL_TRIGGER) {
        Mechanism_Signal_8005B8A0(MECHANISM_SIGNAL_TRIGGER, D_800B4DC0_monkeyNodes[node].param, 0);
    }

    if (D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_SIGNAL_SHAKE) {
        Mechanism_Signal_8005B8A0(MECHANISM_SIGNAL_SHAKE, D_800B4DC0_monkeyNodes[node].param, 0);
    }

    if (D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_ON_ZAKO) {
        Monkey_NodeAttachment_80034B94((s16)node, &zako, &bone, (u16 *)&vertex);
        Monkey_SetAction_80033240(0x29);
        ret = 1;
    }

    if (D_800B4DC8_curMonkey->alerted == 0 && (D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_ANIM)) {
        Monkey_StartNodeAnim_80035938(node);
        ret = 1;
    }

    if (D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_WAIT) {
        wait = D_800B4DC0_monkeyNodes[node].param;
        savedAlert = D_800B4DC8_curMonkey->alerted;

        if (D_800B4DC0_monkeyNodes[node].param < 0) {
            wait = 0;
        }

        D_800B4DC8_curMonkey->nodeWait = wait;
        D_800B4DC8_curMonkey->flags.w |= MONKEY_FLAG_NODE_WAIT;
        Monkey_SetAction_80033240(0x42);
        ret = 1;
        D_800B4DC8_curMonkey->alerted = savedAlert;
    } else if ((D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_STOP_IN_PLACE) && Monkey_StageKind368OrRoom46_80033A0C()) {
        kind = D_800B4DC8_curMonkey->hitKind;
        if (kind == Obj_ContactKind_80039304(D_800B4DC8_curMonkey)) {
            Monkey_SetAction_80033240(0x26);
        } else {
            Monkey_SetAction_80033240(0x16);
        }

        ret = 1;
        D_800B4DC8_curMonkey->flags.w |= MONKEY_FLAG_NODE_WAIT;
        D_800B4DC8_curMonkey->alerted = 0;
    } else if ((D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_WAIT_UNTIL_NEAR) && D_800B4DC0_monkeyNodes[node].param < D_800B4DC8_curMonkey->targetDist) {
        Monkey_StartRandomInPlace_80036404();
        ret = 1;
        D_800B4DC8_curMonkey->flags.w |= MONKEY_FLAG_NODE_WAIT;
        D_800B4DC8_curMonkey->alerted = 0;
    } else if ((D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_WAIT_WHILE_NEAR) &&
               D_800B4DC8_curMonkey->targetDist < 0x5DC) {
        D_800B4DC8_curMonkey->flags.w |= MONKEY_FLAG_NODE_WAIT;
        Monkey_SetAction_80033240(0x42);
        ret = 1;
        D_800B4DC8_curMonkey->alerted = 0;
    } else if (D_800B4DC0_monkeyNodes[node].flags & MONKEY_NODE_WAIT_ZAKO) {
        if (Zako_GetStatusBySpawn_80052C6C(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].param / 100) != 2) {
            D_800B4DC8_curMonkey->flags.w |= MONKEY_FLAG_NODE_WAIT;
            Monkey_SetAction_80033240(0);
            ret = 1;
            D_800B4DC8_curMonkey->alerted = 0;
        }
    }

    if (ret) {
        D_800B4DC8_curMonkey->flags.w |= MONKEY_FLAG_NODE_ACTION_STARTED;
    }

    return ret;
}

// A collision shape (Collision_GetShape_800721D0) read by its attack word.
s16 Monkey_HitPower_800412A0(void) {
    CollisionShape *shape;

    shape = Collision_GetShape_800721D0(D_800B4DC8_curMonkey->contact & 0xFFF);
    return (u16)shape->attack & 0xF0;
}

// AI step for D_800B4DC8_curMonkey (a near monkey). In state 3 it counts down
// catchFlash (+0x90) instead of the action dispatch (the rest of the step still
// runs); otherwise it dispatches on the current action +0x78 to behaviour routines (e.g. actions 2/3/8/9/10/12/...
// -> MonkeyAct_MoveAlert_8003C6F4 or MonkeyAct_MoveCalm_8003D9F4, 0/1/11/22/... -> MonkeyAct_InPlace_8003DC9C,
// 13/16/19/58 -> MonkeyAct_LookStart_8003F1AC). D_800AEA20_monkeyActionInfo[action] holds
// per-action flag bits (+4) consulted along the way.
void Monkey_Think_800412D0(void) {
    VECTOR nodePos;
    MATRIX mat;
    SVECTOR sv2;
    SVECTOR sv;
    s32 flag;
    s32 t;
    s16 k;
    s32 q;
    u8 act;

    if (D_800B4DC8_curMonkey->missileCooldown != 0) {
        D_800B4DC8_curMonkey->missileCooldown--;
    }

    flag = D_800AEA20_monkeyActionInfo[D_800B4DC8_curMonkey->action].flags >> 5;
    flag &= 1;
    D_800B4DC8_curMonkey->flags.w &= ~MONKEY_FLAG_NODE_ACTION_STARTED;

    if (D_800B4DC8_curMonkey->state == MONKEY_STATE_NOT_YET_NEAR || D_800B4DC8_curMonkey->state == MONKEY_STATE_GONE) {
        return;
    }

    if (D_800B4DC8_curMonkey->action != MONKEY_ACTION_WALK && !Monkey_IsIdleOrLooking_80033B30() && D_800B4DC8_curMonkey->action != MONKEY_ACTION_RUN &&
        D_800B4DC8_curMonkey->action != MONKEY_ACTION_RUN_ATTACK && D_800B4DC8_curMonkey->action != 10 && !Monkey_IsSwimming_80033C20() &&
        D_800B4DC8_curMonkey->action != 0x1A && D_800B4DC8_curMonkey->action != 0x35) {
        D_800B4DC8_curMonkey->turnSteps = 0;
    }

    if (Monkey_IsSwimming_80033C20()) {
        Monkey_UpdateToDest_800347F8();
    } else if (D_800B4DC8_curMonkey->turnSteps <= 0 && D_800B4DC8_curMonkey->action != 0 && D_800B4DC8_curMonkey->action != 0x42 &&
               !((D_800B4DC8_curMonkey->flags.w >> 25) & 1) && D_800B4DC8_curMonkey->action != MONKEY_ACTION_NOTICE) {
        Monkey_FaceDest_80034854();
    }

    D_800B4DC8_curMonkey->flags.w &= ~MONKEY_FLAG_TURNED_TO_TARGET;

    if (D_800B4DC8_curMonkey->state == MONKEY_STATE_CAUGHT) {
        D_800B4DC8_curMonkey->catchFlash--;
    } else {
        if ((D_800AEA20_monkeyActionInfo[D_800B4DC8_curMonkey->action].flags >> 2) & 1) {
            Monkey_StepAnim_800330E8();
        }

        switch (D_800B4DC8_curMonkey->action) {
        case MONKEY_ACTION_WALK:
        case MONKEY_ACTION_RUN:
        case MONKEY_ACTION_RUN_ATTACK:
        case 9:
        case 10:
        case MONKEY_ACTION_SWIM_TURNING:
        case 25:
        case 26:
        case MONKEY_ACTION_BANANA:
        case MONKEY_ACTION_SWIM:
        case 53:
        case 57:
            if (D_800B4DC8_curMonkey->alerted == 1) {
                MonkeyAct_MoveAlert_8003C6F4();
            } else {
                MonkeyAct_MoveCalm_8003D9F4();
            }
            break;
        case 0:
        case MONKEY_ACTION_IDLE:
        case 11:
        case 22:
        case 23:
        case 24:
        case MONKEY_ACTION_COCONUT:
        case MONKEY_ACTION_STONE:
        case MONKEY_ACTION_MGUN:
        case MONKEY_ACTION_MISSILE:
        case 38:
        case 39:
        case 40:
        case 41:
        case MONKEY_ACTION_HOP:
        case 43:
        case MONKEY_ACTION_SCRATCH:
        case 56:
        case 66:
            MonkeyAct_InPlace_8003DC9C();
            break;
        case 13:
        case 16:
        case 19:
        case 58:
            MonkeyAct_LookStart_8003F1AC();
            break;
        case 14:
        case 17:
        case 20:
        case 59:
            MonkeyAct_LookHold_8003F328();
            break;
        case 15:
        case 18:
        case 21:
        case 60:
            MonkeyAct_LookEnd_8003F4D4();
            break;
        case MONKEY_ACTION_JUMP:
        case MONKEY_ACTION_HIDDEN_MOVE:
            MonkeyAct_Jump_8003F550();
            break;
        case 44:
        case 45:
        case 46:
            MonkeyAct_JumpPhased_8003F88C();
            break;
        case MONKEY_ACTION_JUMP_UP:
            MonkeyAct_JumpUp_8003FD9C();
            break;
        case MONKEY_ACTION_FLY:
        case MONKEY_ACTION_FLY_HIT:
            MonkeyAct_Fly_8003CDA4();
            break;
        case MONKEY_ACTION_FLY_END:
            if (!Monkey_ActionRunning_80033A5C()) {
                Monkey_DecideCalm_80037928();
            }
            break;
        case MONKEY_ACTION_NOTICE:
            MonkeyAct_Notice_80040190();
            break;
        case MONKEY_ACTION_NODE_ANIM_START:
            if (Monkey_ActionRunning_80033A5C()) {
                break;
            }

            D_800B4DC8_curMonkey->action = 0x33;
            D_800B4DC8_curMonkey->nodeAnim++;
            Monkey_RestartAnim_800331D0();
            break;
        case 51:
            if (D_800B4DC8_curMonkey->nodeAnim == 7 && (Monkey_Rand_80032E50() % 10) == 0) {
                memset(&sv, 0, 8);
                sv.vx = D_800B4DC8_curMonkey->posX;
                sv.vy = D_800B4DC8_curMonkey->posY - 0x20;
                sv.vz = D_800B4DC8_curMonkey->posZ;
                sv2 = sv;
                Effect_Spawn_80069918(0x110, &sv2);
            }

            if (D_800B4DC8_curMonkey->targetDist >=
                D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].sight[PLAYER_SIGHT_MARU] * 3) {
                if (Monkey_ActionRunning_80033A5C()) {
                    break;
                }

                D_800B4DC8_curMonkey->flags.b[0]++;
                if (D_800B4DC8_curMonkey->flags.b[0] < D_800B4DC8_curMonkey->nodeAnimLoops ||
                    D_800B4DC8_curMonkey->nodeAnimEndless >= D_800B4DC8_curMonkey->nodeAnimLoops) {
                    Monkey_RestartAnim_800331D0();
                    break;
                }
            }

            Monkey_EndNodeAnim_800359D4();
            break;
        case MONKEY_ACTION_NODE_ANIM_END:
            if (Monkey_ActionRunning_80033A5C()) {
                break;
            }

            Monkey_Decide_800378E0();
            Monkey_FaceDest_80034854();
            break;
        case MONKEY_ACTION_DASH:
            MonkeyAct_Dash_8003FB64();
            break;
        case MONKEY_ACTION_DASH_BRAKE:
            MonkeyAct_DashBrake_8003FC28();
            break;
        case MONKEY_ACTION_DASH_STOP:
            if (!Monkey_ActionRunning_80033A5C()) {
                Monkey_Decide_800378E0();
            }
            break;
        case MONKEY_ACTION_HIT:
        case MONKEY_ACTION_HIT_STRONG:
            if (Monkey_ActionRunning_80033A5C()) {
                D_800B4DC8_curMonkey->actionTimer++;
                D_800B4DC8_curMonkey->vel.vx = D_800B4DC8_curMonkey->vel.vx * D_800B4DC8_curMonkey->velDamp / 0x8000;
                D_800B4DC8_curMonkey->vel.vy = D_800B4DC8_curMonkey->vel.vy * D_800B4DC8_curMonkey->velDamp / 0x8000;
                D_800B4DC8_curMonkey->vel.vz = D_800B4DC8_curMonkey->vel.vz * D_800B4DC8_curMonkey->velDamp / 0x8000;
                q = (400 - D_800B4DC8_curMonkey->actionTimer * D_800B4DC8_curMonkey->actionTimer) / 250;
                k = (q < 0) ? 0 : q;
                D_800B4DC8_curMonkey->moveX = -D_800B4DC8_curMonkey->vel.vx * k;
                D_800B4DC8_curMonkey->moveZ = -D_800B4DC8_curMonkey->vel.vz * k;
                break;
            }

            if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_HIT) {
                D_800B4DC8_curMonkey->actionTimer = 5;
            } else {
                D_800B4DC8_curMonkey->actionTimer = 0x28;
            }

            Monkey_SetAction_80033240(MONKEY_ACTION_KNOCKED_DOWN);
            break;
        case MONKEY_ACTION_KNOCKED_DOWN:
            if (D_800B4DC8_curMonkey->actionTimer-- > 0) {
                break;
            }

            if (D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_FALL_OFF) {
                Monkey_StartFall_80035D38();
                break;
            }

            Monkey_NodePos_80034F18(D_800B4DC8_curMonkey->nodeHistory[0], &nodePos);
            D_800B4DC8_curMonkey->action = MONKEY_ACTION_GET_UP;
            D_800B4DC8_curMonkey->dest = nodePos;
            Monkey_RestartAnim_800331D0();
            break;
        case MONKEY_ACTION_HIT_LIGHT:
            if (Monkey_ActionRunning_80033A5C()) {
                break;
            }

            if (D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_FALL_OFF) {
                Monkey_StartFall_80035D38();
                break;
            }

            if (!D_800B4DC8_curMonkey->alerted) {
                Monkey_StartLookAtTarget_800363C4();
            } else {
                Monkey_Decide_800378E0();
            }
            break;
        case MONKEY_ACTION_FALL:
            MonkeyAct_Fall_8003FCF8();
            break;
        case MONKEY_ACTION_LAND:
            MonkeyAct_AfterFall_8004004C();
            break;
        case MONKEY_ACTION_GET_UP:
            if (Monkey_ActionRunning_80033A5C()) {
                break;
            }

            if (!D_800B4DC8_curMonkey->alerted) {
                Monkey_StartLookAtTarget_800363C4();
            } else {
                Monkey_Decide_800378E0();
            }
            break;
        }
    }

    if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_NODE_ANIM_START || D_800B4DC8_curMonkey->action == 51 || D_800B4DC8_curMonkey->action == MONKEY_ACTION_NODE_ANIM_END) {
        D_800B4DC8_curMonkey->animData = D_800EC410_game.monkeyAnimB;
        D_800B4DC8_curMonkey->animTable = (MonkeyAnim *)(D_800EC410_game.monkeyData + D_800B4DD4_monkeyHeader->animTableBOfs);
    } else if (D_800B4DC8_curMonkey->animData != D_800EC410_game.monkeyAnimA) {
        D_800B4DC8_curMonkey->animData = D_800EC410_game.monkeyAnimA;
        D_800B4DC8_curMonkey->animTable = (MonkeyAnim *)(D_800EC410_game.monkeyData + D_800B4DD4_monkeyHeader->animTableAOfs);
        Monkey_RestartAnim_800331D0();
    }

    if (D_800B4DC8_curMonkey->alerted == 1 && D_800B4DB0_monParams[D_800B4DC8_curMonkey->id].speed2 == 0) {
        Monkey_TurnToTarget_8003CC5C(0x22);
    }

    if ((D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_HIDDEN) || (D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].flags & MONKEY_NODE_HIDE) ||
        D_800B4DC8_curMonkey->action == MONKEY_ACTION_HIDDEN_MOVE) {
        if (!((D_800B4DC8_curMonkey->flags.w >> 30) & 1)) {
            Monkey_Hide_80036B44();
        }
    } else if ((D_800B4DC8_curMonkey->flags.w >> 30) & 1) {
        func_80036B98();
    }

    if (D_800B4DC8_curMonkey->bodyHitCooldown > 0) {
        D_800B4DC8_curMonkey->bodyHitCooldown--;
    }

    if (!Monkey_ActionRunning_80033A5C()) {
        Monkey_RestartAnim_800331D0();
    }

    if (!Monkey_IsJumping_80033C54() &&
        !(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].flags & MONKEY_NODE_ON_ZAKO) &&
        !(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].flags & MONKEY_NODE_AT_OBJECT) &&
        (act = D_800B4DC8_curMonkey->action, act != 0x1E) && act != 0x20 && (act < 0x2F || act > 0x30)) {
        if (D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_3D) {
            if (Monkey_StageKind368OrRoom46_80033A0C() && D_800B4DC8_curMonkey->action == 0x1A) {
                D_800B4DC8_curMonkey->posY = Monkey_EdgeY_80040D1C(1);
            } else if ((D_800B4DC8_curMonkey->edgeFlags & (MONKEY_EDGE_HANG | 0x20)) &&
                       Monkey_IsHitReacting_80033CA0()) {
                D_800B4DC8_curMonkey->posY = Monkey_EdgeY_80040D1C(0) + 0x100;
            } else {
                D_800B4DC8_curMonkey->posY = Monkey_EdgeY_80040D1C(0);
            }
        } else if (!(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].flags & MONKEY_NODE_ON_ZAKO)) {
            D_800B4DC8_curMonkey->posY = Ground_GetHeight_80043420(D_800B4DC8_curMonkey->posX, D_800B4DC8_curMonkey->posY, D_800B4DC8_curMonkey->posZ);
        }
    }

    if (Monkey_IsSwimming_80033C20()) {
        t = D_800AEC40_monkeyClock % 50;
        if (t < 10) {
            Monkey_SpawnSwimBubbles_80039220();
        }
    }

    Monkey_UpdateSpeed_8003B9E0();

    if (D_800B4DC8_curMonkey->nodeWait != 0) {
        D_800B4DC8_curMonkey->nodeWait--;
    }

    if (!flag && ((D_800AEA20_monkeyActionInfo[D_800B4DC8_curMonkey->action].flags >> 5) & 1) && !((D_800B4DC8_curMonkey->flags2 >> 1) & 1) &&
        !((D_800B4DC8_curMonkey->flags.w >> 30) & 1)) {
        Monkey_CollisionOn_80033028();
    } else if (flag && !((D_800AEA20_monkeyActionInfo[D_800B4DC8_curMonkey->action].flags >> 5) & 1)) {
        Monkey_CollisionOff_80033088();
    }

    if (D_800B4DC8_curMonkey->hitCooldown != 0) {
        D_800B4DC8_curMonkey->hitCooldown--;
    }

    if (D_800B4DC8_curMonkey->state == MONKEY_STATE_ACTIVE && !Monkey_StageKind368OrRoom46_80033A0C() && !((D_800B4DC8_curMonkey->flags.w >> 30) & 1) &&
        Monkey_CheckHit_80039310()) {
        if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_FLY_HIT) {
        } else if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_FLY && D_800B4DC8_curMonkey->flyTime > 0xF0) {
            if (D_800B4DC8_curMonkey->hitKind == 0xB) {
                Monkey_FlyHit_80035EC4();
                D_800B4DC8_curMonkey->hp -= 0xC8;
            }
        } else if (D_800B4DC8_curMonkey->hitKind == 8 && Game_NoQuitPending_8005DD14()) {
            D_800B4DC8_curMonkey->state = MONKEY_STATE_CAUGHT;
            Monkey_CollisionOff_80033088();
            D_800AEC3A_lastCaughtMonkey = D_800B4DC8_curMonkey->id;
        } else if (D_800B4DC8_curMonkey->hitKind == 0xB && D_800B4DC8_curMonkey->hitCooldown == 0 && !(D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_IGNORE_ATTACKS)) {
            if ((D_800B4DC8_curMonkey->edgeFlags & MONKEY_EDGE_FALL_OFF) ||
                (!(D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[0]].flags & MONKEY_NODE_ON_ZAKO) &&
                 D_800B4DC8_curMonkey->action != 0x1A && D_800B4DC8_curMonkey->action != 0x35 && D_800B4DC8_curMonkey->action != 9 &&
                 !Monkey_IsSwimming_80033C20())) {
                t = D_800AEA20_monkeyActionInfo[D_800B4DC8_curMonkey->action].flags & MONKEY_ACTINFO_HIT_MASK;
                if (t == 1) {
                    Monkey_SetAction_80033240(MONKEY_ACTION_HIT_LIGHT);
                } else if (t >= 2) {
                    switch (Monkey_HitPower_800412A0()) {
                    case 0x10:
                    default:
                        D_800B4DC8_curMonkey->hp -= 300;
                        Monkey_TakeHit_80035BF0(MONKEY_ACTION_HIT_LIGHT);
                        break;
                    case 0x20:
                        D_800B4DC8_curMonkey->hp -= 400;
                        Monkey_TakeHit_80035BF0(5);
                        break;
                    case 0x30:
                        D_800B4DC8_curMonkey->hp -= 500;
                        Monkey_TakeHit_80035BF0(MONKEY_ACTION_HIT_STRONG);
                        break;
                    }
                }
            }
        }
    }

    if (D_800EC410_game.room == ROOM_AMUSEB1 && D_800B4DC8_curMonkey->hp < 0) {
        Mechanism_Signal_8005B8A0(10, 0, 0);
        D_800B4DC8_curMonkey->state = MONKEY_STATE_GONE;
        Monkeys_SelectNearest_800426E4();
        return;
    }

    if (D_800B4DC8_curMonkey->catchFlash == 0) {
        D_800B4DC8_curMonkey->state = MONKEY_STATE_GONE;
        Monkeys_SelectNearest_800426E4();
    }

    if (D_800B4DC8_curMonkey->action != 9 && !Monkey_InNodeAnim_80033C00() && D_800B4DC8_curMonkey->action != 0x29 && D_800B4DC8_curMonkey->action != 0x2B) {
        RotMatrix(&D_800B4DC8_curMonkey->angVel, &mat);
        ApplyMatrixSV(&mat, &D_800B4DC8_curMonkey->dir, &D_800B4DC8_curMonkey->dir);
        VectorNormalSS(&D_800B4DC8_curMonkey->dir, &D_800B4DC8_curMonkey->dir);
    }

    D_800B4DC8_curMonkey->dirCopy = D_800B4DC8_curMonkey->dir;

    if (((D_800B4DC8_curMonkey->flags.h[1] & 3) == 1 || (D_800B4DC8_curMonkey->flags.h[1] & 3) == 2) && D_800B4DC8_curMonkey->popStep <= 0) {
        D_800B4DC8_curMonkey->popStep++;
    } else if (D_800B4DC8_curMonkey->alerted == 0 && ((D_800AEA20_monkeyActionInfo[D_800B4DC8_curMonkey->action].flags >> 6) & 1) && Monkey_TargetNear_800361D4()) {
        if (!Monkey_NodeHasTrigger_80034A14(D_800B4DC8_curMonkey->nodeHistory[1]) ||
            ((D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].flags & MONKEY_NODE_WAIT) && D_800B4DC8_curMonkey->nodeWait == 0) ||
            ((D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].flags & MONKEY_NODE_WAIT_UNTIL_NEAR) && !Monkey_StageKind368OrRoom46_80033A0C() &&
             D_800B4DC8_curMonkey->targetDist < D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->nodeHistory[1]].param)) {
            if (D_800B4DC8_curMonkey->action == 0x33) {
                Monkey_EndNodeAnim_800359D4();
            } else if (D_800B4DC8_curMonkey->action != MONKEY_ACTION_NODE_ANIM_END) {
                Monkey_StartLookAtTarget_800363C4();
            }
        }
    }

    if (((D_800B4DC8_curMonkey->flags.w >> 19) & 1) && !Monkey_IsIdleOrLooking_80033B30()) {
        D_800B4DC8_curMonkey->flags.w &= ~MONKEY_FLAG_ON_GUARD;
    }

    D_800B4DC8_curMonkey->animId = Monkey_AnimId_80032EA4();

    if (((D_800AEA20_monkeyActionInfo[D_800B4DC8_curMonkey->action].flags >> 4) & 1) && !Monkey_StageKind368OrRoom46_80033A0C()) {
        D_800B4DC8_curMonkey->height = -0x100;
    } else {
        D_800B4DC8_curMonkey->height = 0x100;
    }

    if (D_800B4DC8_curMonkey->action == MONKEY_ACTION_FLY || D_800B4DC8_curMonkey->action == MONKEY_ACTION_FLY_HIT) {
        D_800B4DC8_curMonkey->height = 0x100;
    }
}

// ---- The near set and the per-frame driver -------------------------------

// Runs Monkey_Think for each monkey in D_800E55B0_nearMonkeys while the room
// has monkeys (D_800EC410_game+0x818C > 0). Called by Monkeys_Update.
s32 Monkeys_ThinkNear_800424F4(void) {
    s16 i;
    s32 d;

    if (D_800EC410_game.totalMonkeys > 0) {
        for (i = 0; i < 4; i++) {
            D_800B4DC8_curMonkey = D_800E55B0_nearMonkeys[i];

            if (D_800EC2A0_player.heldGadget == GADGET_RC_CAR &&
                (d = Vec_Distance_800346A4((VECTOR *)&D_800B4DC8_curMonkey->posX, (VECTOR *)&D_800EC2A0_player.posX),
                 Vec_Distance_800346A4((VECTOR *)&D_800B4DC8_curMonkey->posX, (VECTOR *)D_800F5B04_rcCarPosX) < d)) {
                D_800B4DC4_monkeyTargetIsRcCar = 1;
                D_800B4DB8_monkeyTarget = (MonkeyTarget *)(D_800F5B04_rcCarPosX - offsetof(MonkeyTarget, posX));
            } else {
                D_800B4DC4_monkeyTargetIsRcCar = 0;
                D_800B4DB8_monkeyTarget = (MonkeyTarget *)&D_800EC2A0_player;
            }

            if (D_800B4DC8_curMonkey != 0 && D_800B4DC8_curMonkey->state != MONKEY_STATE_GONE) {
                if ((u16)D_800B4DC8_curMonkey->goalAge > 0xA8C) {
                    Monkey_NextGoal_8003ADBC();
                } else if (D_800AEC40_monkeyClock % D_800AEC46_aliveMonkeys == D_800B4DC8_curMonkey->nearSlot % D_800AEC46_aliveMonkeys && Monkey_StageKind368OrRoom46_80033A0C() == 0) {
                    Monkey_SpreadGoalField_8004088C();
                }

                Monkey_UpdateTargetInfo_80039B50();
                Monkey_Think_800412D0();
            }
        }
    }
}

// Measures each uncaught monkey's distance to Spike (+0x210, via
// Vec_Distance_800346A4(&monkey->pos, &player pos)) and keeps the nearest ones (up to
// D_800AEC46_aliveMonkeys, at most 4) in D_800E55B0_nearMonkeys; a monkey pushed out of the
// set drops to state 1. The near set then gets its full per-frame update
// (Monkeys_UpdateNear_80042B88).
void Monkeys_SelectNearest_800426E4(void) {
    s16 sv[4];
    Monkey *save;
    Monkey *m;
    Monkey *mk;
    s16 i;
    s16 n;
    s16 best;
    s32 bestd;
    s32 found;
    s32 e6;
    s32 k;
    s32 d8;

    save = D_800B4DC8_curMonkey;

    if (D_800AEC48_roomMonkeyCount == 0 || D_800AEC46_aliveMonkeys == 0) {
        return;
    }

    for (i = 0; i < 4; i++) {
#ifdef APE_NATIVE
        sv[i] = D_800E55B0_nearMonkeys[i] ? D_800E55B0_nearMonkeys[i]->id : -1;
#else
        sv[i] = D_800E55B0_nearMonkeys[i]->id;
#endif
    }

    for (n = 0; n < D_800AEC48_roomMonkeyCount; n++) {
        mk = &D_800E55C0_monkeys[n];
        if ((u8)(mk->state - 2) < 2) {
            continue;
        }

        D_800B4DC8_curMonkey = mk;
        D_800B4DC8_curMonkey->playerDist = Vec_Distance_800346A4((VECTOR *)&mk->posX, &D_800EC2C4_playerPosX);

        if (D_800B4DC8_curMonkey->state == MONKEY_STATE_ACTIVE) {
            D_800B4DC8_curMonkey->state = MONKEY_STATE_FAR;
            Monkey_CollisionOff_80033088();
        }
    }

    for (i = 0; i < 4; i++) {
        D_800E55B0_nearMonkeys[i] = 0;
    }

    for (n = 0; n < D_800AEC48_roomMonkeyCount; n++) {
        bestd = -1000;
        best = -1;
        D_800B4DC8_curMonkey = &D_800E55C0_monkeys[n];
        found = 0;

        if ((u8)(D_800B4DC8_curMonkey->state - 2) < 2) {
            continue;
        }

        for (i = 0; i < D_800AEC46_aliveMonkeys; i++) {
            if (D_800E55B0_nearMonkeys[i] == 0) {
                D_800E55B0_nearMonkeys[i] = D_800B4DC8_curMonkey;
                found = 1;
                break;
            }

            if (bestd < D_800E55B0_nearMonkeys[i]->playerDist) {
                bestd = D_800E55B0_nearMonkeys[i]->playerDist;
                best = i;
            }
        }

        if (!found && D_800B4DC8_curMonkey->playerDist < bestd) {
            if (D_800E55B0_nearMonkeys[best]->state != MONKEY_STATE_NOT_YET_NEAR) {
                D_800E55B0_nearMonkeys[best]->state = MONKEY_STATE_FAR;
            }

            D_800E55B0_nearMonkeys[best] = D_800B4DC8_curMonkey;
        }
    }

    for (i = 0; i < D_800AEC46_aliveMonkeys; i++) {
        D_800B4DC8_curMonkey = D_800E55B0_nearMonkeys[i];
        if (D_800B4DC8_curMonkey != 0) {
            k = D_800B4DC8_curMonkey->state;
            // called with int arguments, as the bytes show (Monkey_Init takes s16, u8, u8)
            ((void (*)(s32, s32, s32))Monkey_Init_8003A434)(D_800B4DC8_curMonkey->id, 4, i);

            if (k == MONKEY_STATE_NOT_YET_NEAR) {
                Monkey_NextGoal_8003ADBC();
            }
        }
    }

    for (i = 0; i < D_800AEC46_aliveMonkeys; i++) {
        m = D_800E55B0_nearMonkeys[i];
        if (m != 0 && sv[i] != m->id) {
            e6 = m->goalNode;
            D_800B4DC8_curMonkey = m;
            d8 = m->goalGroup;

            if (e6 == -1) {
                Monkey_NextGoal_8003ADBC();
            } else {
                Monkey_ClearGoalField_80040810();
                D_800B4DC8_curMonkey->goalNode = e6;
                D_800B4DC8_curMonkey->goalGroup = d8;
            }

            D_800B4DC0_monkeyNodes[D_800B4DC8_curMonkey->goalNode].goalField[D_800B4DC8_curMonkey->nearSlot] = 1;
            D_800B4DC8_curMonkey->spreadCount = 1;
        }
    }

    D_800B4DC8_curMonkey = save;
}

// Per-frame update of the near monkeys (D_800E55B0_nearMonkeys): LOD choice
// every third frame, animation sampling (Anim_SampleTable_80014E54, skipped for actions 0x1E / 0x20),
// shadow (Shadow_Draw_8001F624) and Monkey_Draw. With the debug flag D_800AEC38_monkeyIdDebug == 2 it
// also prints each monkey's id (+0x7C) at its screen position (+0x80/+0x82).
void Monkeys_UpdateNear_80042B88(void) {
    Monkey *m;
    s16 i;

    for (i = 0; i < 4; i++) {
        D_800B4DC8_curMonkey = m = D_800E55B0_nearMonkeys[i];
#ifdef APE_NATIVE
        if (m == 0 ||
            ((m->flags.w & 0x40030000) == 0x40020000 && (m->popStep > 0 || m->popStep >= m->actionLen)) ||
            (s32)m->flags.w < 0 || (m->edgeFlags & MONKEY_EDGE_HIDDEN) || m->state == MONKEY_STATE_GONE ||
            Monkey_IsOffscreen_80039404() != 0) {
#else
        if (((m->flags.w & 0x40030000) == 0x40020000 && (m->popStep > 0 || m->popStep >= m->actionLen)) ||
            (s32)m->flags.w < 0 || (m->edgeFlags & MONKEY_EDGE_HIDDEN) || m == 0 || m->state == MONKEY_STATE_GONE ||
            Monkey_IsOffscreen_80039404() != 0) {
#endif
#ifdef APE_NATIVE
            if (m != 0 && D_800F4410_gameHi.room == ROOM_DIMB1 && D_800B4DC8_curMonkey->loopSnd1 != -1) {
#else
            if (D_800F4410_gameHi.room == ROOM_DIMB1 && D_800B4DC8_curMonkey->loopSnd1 != -1) {
#endif
                Sound_StopLoop_800881A8(0x602D, D_800B4DC8_curMonkey->loopSnd1);
                D_800B4DC8_curMonkey->loopSnd1 = -1;
            }
        } else {
            if (D_800AEC38_monkeyIdDebug == 2) {
                DebugText_SetPos_8008C4A0(D_800B4DC8_curMonkey->screenX, D_800B4DC8_curMonkey->screenY);
                DebugText_PrintfForced_8008CCDC(D_800A4C9C_strFmtD, D_800B4DC8_curMonkey->id);
            }

            if ((D_800AEC40_monkeyClock + D_800B4DC8_curMonkey->nearSlot) % 3 == 0) {
                Monkey_SelectLOD_8003A35C();
            }

            m = D_800B4DC8_curMonkey;
            if (m->action == MONKEY_ACTION_FLY || m->action == MONKEY_ACTION_FLY_HIT) {
                D_800F4BF0_boneAngles[0].vx = 0;
                D_800F4BF0_boneAngles[0].vy = 0;
                D_800F4BF0_boneAngles[0].vz = 0;
                D_800F4BF0_boneAngles[1].vx = 0;
                D_800F4BF0_boneAngles[1].vz = 0;
                D_800F4BF0_boneAngles[2].vx = 0;
                D_800F4BF0_boneAngles[2].vz = 0;
                D_800F4BF0_boneAngles[1].vy = -D_800AEC40_monkeyClock * 80;
                D_800F4BF0_boneAngles[2].vy = D_800AEC40_monkeyClock * 400;
            } else {
#ifdef APE_NATIVE
                Anim_SampleTable_80014E54(D_800B4DC8_curMonkey);
#else
                Anim_SampleTable_80014E54();
#endif
            }

            if ((u16)D_800B4DC8_curMonkey->shadowSize != 0) {
                Shadow_Draw_8001F624(&D_800B4DC8_curMonkey->posX,
                              Ground_GetHeight_80043420(D_800B4DC8_curMonkey->posX, D_800B4DC8_curMonkey->posY, D_800B4DC8_curMonkey->posZ),
                              #ifdef APE_NATIVE
                              (u16)D_800B4DC8_curMonkey->shadowSize, *(s32 *)((uintptr_t)psx_scratchpad + 0x3FC));
                              #else
                              (u16)D_800B4DC8_curMonkey->shadowSize, *(s32 *)0x1F8003FC);
                              #endif
            }

            Monkey_Draw_80039EF4();
        }
    }
}

// Monkey driver, called by Game_InGame on every non-exit frame (transitionReq != 6). Sets D_800AEC40_monkeyClock (its own
// tick in the Monkey_StageKind368OrRoom46 mode, else Game.frame), walks the 8 slots of
// D_800E55C0_monkeys (setting D_800B4DC8_curMonkey), then, when there is monkey data and
// D_800EC410_game+0x818C > 0: Monkeys_ThinkNear (unless freezeFlags bit 1), Monkeys_UpdateNear,
// Monkeys_ReturnZero_8003A354 and the voice queue, and re-picks the near set with Monkeys_SelectNearest
// when the total or alive count changes or every 30 frames.
s32 Monkeys_Update_80042E38(void) {
    s16 i;

    D_800AEC3C_monkeyTick++;

    if (Monkey_StageKind368OrRoom46_80033A0C() != 0) {
        D_800AEC40_monkeyClock = D_800AEC3C_monkeyTick;
    } else {
        D_800AEC40_monkeyClock = D_800EC410_game.frame;
    }

    for (i = 0; i < 8; i++) {
        D_800B4DC8_curMonkey = &D_800E55C0_monkeys[i];
        if ((u32)((D_800B4DC8_curMonkey->flags.w >> 21) & 1) == 1) {
            if (D_800B4DC8_curMonkey->state != MONKEY_STATE_ACTIVE || Monkey_IsHitReacting_80033CA0() == 0) {
                D_800B4DC8_curMonkey->unk154 = -1;
                D_800B4DC8_curMonkey->flags.w &= ~MONKEY_FLAG_HIT_SOUND_PLAYED;
            }
        }

        if (D_800B4DC8_curMonkey->unk158 > 0) {
            D_800B4DC8_curMonkey->unk158--;
        }
    }

    if (D_800B4DB4_noMonkeyData == 0 && D_800EC410_game.totalMonkeys > 0) {
        if (!(D_800EC410_game.freezeFlags & FREEZE_MONKEYS)) {
            Monkeys_ThinkNear_800424F4();
        }

        Monkeys_UpdateNear_80042B88();
        Monkeys_ReturnZero_8003A354();
        Monkeys_UpdateVoiceQueue_800337E4();

        if (D_800AECF0_prevTotalMonkeys != D_800EC410_game.totalMonkeys || D_800AECF2_prevAliveMonkeys != D_800AEC46_aliveMonkeys || D_800AEC40_monkeyClock % 30 == 0) {
            Monkeys_SelectNearest_800426E4();
        }

        D_800AECF0_prevTotalMonkeys = D_800EC410_game.totalMonkeys;
        D_800AECF2_prevAliveMonkeys = D_800AEC46_aliveMonkeys;
    }
}
