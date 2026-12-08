// player.c: Spike: the per-frame update (the pad copied into the scratchpad, gadgets, movement, collision, the idle
// animation) and draw, the ledge grab, the state machine (set state, state scripts, transition lists), the
// transition conditions (PlayerCond_*) and actions (PlayerAct_*), slides and velocity limits, the requests other
// objects make (root matrix, climb, segment, push, bounce), contacts and gadget switching, the eyes, the climb,
// segment, grabbed and idle-animation modes, sounds, warps and swimming, 0x800607E0-0x80068D64, Player_Update ..
// Player_SwimSound in address order. One of the developers' original files, recovered from the link layout: nop
// padding closes its text on both sides (3 words after hud.c's Radar_DrawMonkeyInfo_80060468, 2 before tim.c's
// Tim_LoadList_80068D70); its rodata starts on a 16-byte boundary with jtbl_800A5B20, after 12 bytes of padding, and
// its data (D_800AE820_rotY30Pos ..) starts on a 16-byte boundary. Inside, the data the functions use interleaves
// across every 16-byte-aligned start the tools tested, except Player_DrawWarp_80068A50 and Player_SwimSound_80068C20,
// which come after the last function with data (Player_PlaySE_800689CC); nothing marks a boundary there. It builds in
// two parts, because no single setting of this build reproduces the whole file: PlayerCond_EnterWater and
// Player_UpdateGrabbed need MASPSX (the ASPSX 2.79 assembler) where GNU as fills a delay slot, and every other
// function needs GNU as (with MASPSX for the whole file, Player_Update, the velocity limits and Player_UpdateSegment
// change size). Both parts use GCC 2.8.1 -O2 -G0.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Gadget_SpawnHitSpheres_8007C4C8
#define DECLARES_Ground_GetHeight_80043420
#define DECLARES_CdIntToPos
#define DECLARES_ScaleMatrixL
#define DECLARES_D_800B4E88_tankRiddenCb
#define DECLARES_D_800B4E80_boatRiddenCb
#define DECLARES_D_800EC300_playerDir
#include "ctx.h"
#include "cd.h"
#include "libcd.h"
#include "hud.h"
#include "pad.h"
#include "player.h"
#include "game.h"
#include "libgpu.h"
#include "camera.h"
#include "vehicle.h"
#include "gadget.h"
#include "collision.h"
#include "sound.h"
#include "mem.h"
#include "matrix.h"
#include "effect.h"
#include "roommodel.h"
#include "roomobj.h"
#include "libgte.h"
#include "libc.h"
#include "rccar.h"

// Declared as taking radius, attack and collFlags as s32 (the definition takes them as s16): the shipped code in this
// file needs it.
void Gadget_SpawnHitSpheres_8007C4C8(s32 unused, s32 radius, s32 attack, s32 collFlags);

// Declared as returning s16 (the definition returns s32): the shipped code in this file needs it.
s16 Ground_GetHeight_80043420(s32 x, s32 y, s32 z);

// Declared as returning void and taking p as u8 * (Sony's declaration in libcd.h: CdlLOC *CdIntToPos(int i, CdlLOC
// *p)): the shipped code in this file needs it.
extern void CdIntToPos(s32, u8 *);

// Declared as returning void and taking v as Vec3i * (Sony's declaration in libgte.h: MATRIX *ScaleMatrixL(MATRIX *m,
// VECTOR *v)): the shipped code in this file needs it.
extern void ScaleMatrixL(MATRIX *, Vec3i *);

// Declared as `void (*D_800B4E88_tankRiddenCb)(void)` (vehicle.h declares `void *D_800B4E88_tankRiddenCb`): the shipped
// code in this file needs it.
extern void (*D_800B4E88_tankRiddenCb)(void);

// Declared as `void (*D_800B4E80_boatRiddenCb)(void)` (vehicle.h declares `void *D_800B4E80_boatRiddenCb`): the shipped
// code in this file needs it.
extern void (*D_800B4E80_boatRiddenCb)(void);

#ifndef APE_NATIVE
// Declared as `s16 D_800EC300_playerDir` (player.h declares `u8 D_800EC300_playerDir[]`): the shipped code in this file
// needs it.
extern s16 D_800EC300_playerDir;
#endif

// An entry of a state table (PlayerAnimState) with its behaviour word readable by byte.
typedef struct Anim {
    u16 start;                          // 0x00 first frame (PlayerAnimState.start)
    u16 end;                            // 0x02 last frame (PlayerAnimState.end)
    union {
        u32 w;
        u8 b[4];
    } flags;                            // 0x04 behaviour word (PlayerAnimState.flags), read as bytes
} Anim;

// A read queued with Cd_Queue_80012360: position, destination, sector count.
typedef struct CdReadRequest {
    CdlLOC pos;                         // 0x00 the CdlSetloc parameter
    s32 dest;                           // 0x04 read destination (the idle animation buffer)
    u32 count;                          // 0x08 sectors to read (0x14 = 0xA000 bytes, the buffer size)
} CdReadRequest;

// Player_Update's frame scratch at the start of the scratchpad (0x1F800000): the pad copy, the state tables and
// the vectors of this frame's movement, read by the conditions, actions and per-mode updates it runs.
typedef struct PlayerScratch {
    SVECTOR moveDiff;                   // 0x00 (moveX - prevVelX, 0, moveZ - prevVelZ), normalised in place; a length > 0x100 quarters moveX / moveZ
    SVECTOR newDir;                     // 0x08 this frame's facing: starts as dir, changed per the state's turn mode (state flags & 0xF), then normalised into Player.dir
    SVECTOR unk10;
    VECTOR unk18;
    MATRIX unk28;
    Anim *states;                       // 0x48 current state table (PlayerAnimSet.states of set 0 below state 0x80, else of the held gadget's set)
#ifdef APE_NATIVE
    uintptr_t transitions;              // 0x4C held gadget's transition list (PlayerAnimSet.transitions) — widened for 64-bit
    uintptr_t script;                   // 0x50 held gadget's state script (PlayerAnimSet.script) — widened for 64-bit
#else
    s32 transitions;                    // 0x4C held gadget's transition list (PlayerAnimSet.transitions)
    s32 script;                         // 0x50 held gadget's state script (PlayerAnimSet.script)
#endif
    u32 held;                           // 0x54 copy of Pad.held (0 or masked while input is blocked)
    u32 changed;                        // 0x58 copy of Pad.changed; held & changed = newly pressed
    u16 leftState;                      // 0x5C copy of Pad.state.s.left: PAD_LEFT_IDLE, 2 / 4 / 8 by leftMag
    u16 rightState;                     // 0x5E copy of Pad.state.s.right: PAD_RIGHT_IDLE, 4 / 8 flick, 0x80 held,
                                        //      0x10 / 0x20 spinning
    u16 unk60;
    u16 rightFlick;                     // 0x62 copy of Pad.rightFlick (flick bits 4 / 8 raised this frame)
    u16 leftMag;                        // 0x64 copy of Pad.leftMag (0-127)
    u16 rightMag;                       // 0x66 copy of Pad.rightMag (0-127)
    s32 rightTurn;                      // 0x68 copy of Pad.rightTurn
    s32 leftTurn;                       // 0x6C copy of Pad.leftTurn
    u16 rightFwd;                       // 0x70 copy of Pad.rightFwd (right stick along the facing; 0x1000 while blocked)
    u16 rightSide;                      // 0x72 copy of Pad.rightSide (right stick across the facing)
    u16 leftFwd;                        // 0x74 copy of Pad.leftFwd (left stick along the facing; 0x1000 while blocked)
    u16 leftSide;                       // 0x76 copy of Pad.leftSide
    u16 rightSpin;                      // 0x78 copy of Pad.rightSpin (signed spin score)
    u16 unk7A;
    u16 rightTravel;                    // 0x7C copy of Pad.rightTravel (right stick shaking)
    u16 leftTravel;                     // 0x7E copy of Pad.leftTravel
    s32 padMasked;                      // 0x80 1 while Player_Update masks or blanks the pad copy (look mode, radar view, slingshot aim, Game.inputLock == 0xB, no cookies), else 0
} PlayerScratch;

// The scratchpad (R3000 data RAM at 0x1F800000) read as Player_Update's frame scratch.
#ifdef APE_NATIVE
#define D_1F800000_scratchpad (*(PlayerScratch *)(uintptr_t)psx_scratchpad)
#else
#define D_1F800000_scratchpad (*(PlayerScratch *)0x1F800000)
#endif

// An entry of D_800AF040_surfaceGrip, per surface: velocity change limits and slope thresholds.
typedef struct SurfaceGrip {
    s32 maxDeltaSettled;                // 0x00 Player_LimitVelChangeXZ limit while velSettled is 1
    s32 maxDeltaUnsettled;              // 0x04 Player_LimitVelChangeXZ limit while velSettled is 0 (or the slope exceeds settleSlope); velSettled becomes 1 once it no longer clamps
    u8 pad8[2];
    s16 slideSlope;                     // 0x0A |slopeX| or |slopeZ| above it starts a slide (Player_StartSlide), tested when just landed (flags & 0x4000000) or surface == -1
    s16 slideJumpSlope;                 // 0x0C a slide can be jumped out of while |slopeX| and |slopeZ| are within it
    s16 settleSlope;                    // 0x0E |slope| above it clears velSettled and keeps the slope adding to the velocity
} SurfaceGrip;

// The area box the area query leaves in the scratchpad at 0x1F8003D4.
typedef struct ScratchArea {
    u8 pad0[0xA];
    u16 y;                              // 0x0A area box y, its base (y grows down: the top is y - sizeY)
    u8 padC[4];
    u16 sizeY;                          // 0x10 area box height (the top is y - sizeY)
} ScratchArea;

// The start of a model: its vertex count at 0x06.
typedef struct ModelHead {
    u8 pad0[6];
    u16 vertCount;                      // 0x06 vertex count of Spike's model
} ModelHead;

// The scratchpad as Player_Draw uses it: the water point, the shadow position, a byte at 0x3F4.
typedef struct PlayerDrawScratch {
    u8 pad0[0x10];
    s16 waterPointX;                    // 0x10 x of (posX, waterY, posZ), projected to get the screen y of the water surface
    s16 waterPointY;                    // 0x12 Player.waterY
    s16 waterPointZ;                    // 0x14 Player.posZ
    u8 pad16[2];
    s32 shadowX;                        // 0x18 position passed to Shadow_Draw_8001F624: rootTrans[0], minus dir.vx >> 8 in states 0xE / 0xF
    s32 shadowY;                        // 0x1C rootTrans[1] (Shadow_Draw shrinks the shadow by (floorY - it) / 20 and skips it when this is below floorY)
    s32 shadowZ;                        // 0x20 rootTrans[2], minus dir.vz >> 8 in states 0xE / 0xF
    u8 pad24[0x3F4 - 0x24];
    u8 unk3F4;
} PlayerDrawScratch;

// The surface the ground and collision queries leave in the scratchpad at 0x1F8003F0.
typedef struct {
    s16 source;                         // 0x00 -1 none, 0 grid node, 1 room object
    s16 index;                          // 0x02 index of the room object or grid node
    u16 shape;                          // 0x04 shape word
    u16 kind;                           // 0x06 RoomObj.kind, 0 for a node
    u16 colFlags;                       // 0x08 colFlags
} ScratchSurface;

// The box Player_TryLedgeGrab passes to Collision_QuerySurface_80078CFC.
typedef struct {
    s32 x;
    s32 y;
    s32 z;
    s32 w;
    s32 h;
    s32 unk14;
} Box;

// A hit sphere entry of a state script: offset, radius, direction angles, attack and flags of the shape.
typedef struct ScriptHitSphere {
    signed char x;
    signed char y;
    signed char z;
    signed char radius;                 // 0x03 hit sphere radius / 8
    u8 yaw;                             // 0x04 horizontal angle (<< 4) of the direction: x = rsin(yaw) * rcos(pitch), z = -rcos(yaw) * rcos(pitch)
    u8 pitch;                           // 0x05 vertical angle (<< 4) of the direction: y = rsin(pitch), scales both horizontal parts by rcos(pitch)
    u8 pad6[2];
    u16 unk8;
    u16 flags;                          // 0x0A written to the shape's flags
} ScriptHitSphere;

// A state script entry's head: state, frame, kind, argument (Player_RunStateScript_800644B4); any data follows it.
#define SCRIPT_HEAD_SIZE 4

// A transition list entry: from state id, condition (negative = must not hold), next state, action.
typedef struct {
    u8 id;
    s8 cond;
    u8 arg;
    u8 action;
} PlayerTransition;

// The rotation half of a MATRIX (m[3][3] and its pad, 0x14 bytes), copied as one block.
typedef struct MatrixRot {
    u8 unk0[0x14];
} MatrixRot;

// A push direction: vx and vy as one word, then vz.
typedef struct PushDir {
    s32 xy;                             // 0x00 direction vx and vy as one word
    u16 z;                              // 0x04 direction vz
} PushDir;

// An entry of D_800B0330_contactKnockback.
typedef struct {
    u16 speed;                          // 0x00 knockback speed
    u16 angle;                          // 0x02 knockback elevation angle
} ContactKnockback;

// The idle animation (D_800B4E30_idleAnim, 0x88 bytes from Mem_Smalloc): an animation set, then an object.
typedef struct IdleAnim {
    s32 frames;                         // 0x00 animation frame data (PlayerAnimSet.frames; copied to Player.animData)
    s32 states;                         // 0x04 state table (PlayerAnimSet.states)
    s32 transitions;                    // 0x08 transition list (PlayerAnimSet.transitions)
    s32 script;                         // 0x0C state script (PlayerAnimSet.script)
    struct {                            // 0x10 the object the frames are posed and drawn through (its words as Player's)
#ifdef APE_NATIVE
        void *model;                    // (SkinnedModel.model)
        void *colours;                  // (SkinnedModel.colours)
        void *prims;                    // (SkinnedModel.prims)
        void *bones;                    // (SkinnedModel.bones)
        void *verts;                    // (SkinnedModel.verts)
        MATRIX *boneMats;               // (SkinnedModel.boneMats)
        uintptr_t animData;             // (SkinnedModel.anim)
#else
        s8 pad0[0x14];
        MATRIX *boneMats;               // 0x24 object +0x14: MATRIX * per bone
        s8 pad18[0x24 - 0x18];
#endif
        s32 posX;                       // object +0x24: position x (Spike's)
        s32 posY;                       // object +0x28
        s32 posZ;                       // object +0x2C
        s8 pad30[0x5C - 0x30];
        s16 animFrame;                  // object +0x5C: animation frame (Spike's)
        s8 pad5E[0x70 - 0x5E];
    } obj;

    s32 file;                           // the 0xA000-byte buffer the idle animation file is read into
    u8 pad84[2];
    s16 variant;                        // idle animation variant 0-7 (also Game.lastIdleAnim)
} IdleAnim;

extern void func_80142808(void);

void Player_RunStateScript_800644B4(Anim *tbl, u8 *script);
void Player_CheckTransitions_80064A38(PlayerTransition *list);
s32 PlayerCond_OnGround_80065344(void);
s32 PlayerCond_EnterWater_80065850(void);
s32 PlayerCond_AnimDone_80065BCC(void);
void PlayerAct_DeathInWater_800660F4(void);
void PlayerAct_ResetOxygen_80066640(void);
void Player_StartSlide_80066900(SVECTOR *normal);
s32 Player_LimitVelChange_80066B3C(s32 maxDelta);
s32 Player_HandleContact_80067028(void);
s32 Gadget_SwitchOnPress_800679D4(void);
void Player_UpdateClimb_80067D0C(void);
void Player_UpdateSegment_80068244(void);
void Player_UpdateGrabbed_80068694(void);
void Player_UpdateIdleAnim_80068838(void);
void Player_UpdateWarpIn_80068B3C(void);
void Player_UpdateWarpOut_80068B7C(void);
void Player_SwimSound_80068C20(void);

// ---- Per-frame update and draw -------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
#ifndef APE_NATIVE
extern s32 D_800EC0F4_runsp;
extern s32 D_800EC0EC_tobim;
#endif
SurfaceGrip D_800AF040_surfaceGrip[8] = {
    { 49152, 16384, { 0, 16 }, 4096, 384, 4096 }, { 49152, 16384, { 0, 8 }, 2048, 384, 2048 },
    { 49152, 16384, { 0, 2 }, 512, 384, 512 }, { 49152, 16384, { 0, 2 }, 512, 384, 512 },
    { 8192, 4096, { 0, 2 }, 512, 384, 256 }, { 4096, 2048, { 0, 2 }, 512, 384, 256 }, { 0, 0, { 0 }, 0, 512, 0 },
    { 0, 0, { 0 }, 0, 64, 0 },
};
#ifdef APE_NATIVE
#define D_800F4EA8_playerTransitions ((uintptr_t)D_800F4EA0_playerAnimSets[0].transitions)
#else
extern s32 D_800F4EA8_playerTransitions;
#endif
extern void (*D_800B048C_playerActions[])(void);
MATRIX D_800AE820_rotY30Pos = { { { 3547, 0, 2048 }, { 0, 4096, 0 }, { -2048, 0, 3547 } }, { 0 } };
MATRIX D_800AE840_rotY30Neg = { { { 3547, 0, -2048 }, { 0, 4096, 0 }, { 2048, 0, 3547 } }, { 0 } };
#ifndef APE_NATIVE
extern s16 D_800F4E8E_playerBlink;
#endif
#ifndef APE_NATIVE
extern s16 D_800EC304_playerDirZ;
#endif
#ifdef APE_NATIVE
#define D_800F4EA4_playerStateTable (D_800F4EA0_playerAnimSets[0].states)
#else
extern PlayerAnimState *D_800F4EA4_playerStateTable;
#endif
extern s32 (*D_800B035C_playerScriptCallbacks[])(void);
extern s32 (*D_800B0378_playerConditions[])(void);
extern s16 D_800F5224_clubSpinHold;
#ifndef APE_NATIVE
extern unsigned char D_800EC2F3_playerContactByte3;
#endif
#ifndef APE_NATIVE
extern unsigned short D_800EC3D8_playerArea;
#endif
extern int (*D_800B03DC_playerCond25)(void);
#ifndef APE_NATIVE
extern s32 D_800EC0DC_jump2;
extern s32 D_800EC0E4_jump4;
extern s32 D_800EC0E0_jump3;
#endif
#ifndef APE_NATIVE
extern u16 D_800EC32E_playerAnimSpeed;
extern int D_800EC314_playerTargetDir;
#endif
extern s16 D_800F52A4_swimBoostTimer;
#ifndef APE_NATIVE
extern u8 D_800EC38E_playerVelSettled;
extern MatrixRot D_800EC334_playerRootMat;
extern s32 D_800EC378_playerPushDir;
extern u8 D_800EC390_playerHurtLatch;
#endif
#ifndef APE_NATIVE
extern u8 D_800EC38F_playerKnockbackHits;
#endif
s32 D_800B0344_contactVelScale[] = { 24, 8, 0, 16, 24, 40 };
ContactKnockback D_800B0330_contactKnockback[] = {
    { 0, 0x2AA }, { 24, 0x2AA }, { 40, 0x2AA }, { 56, 0x238 }, { 160, 170 },
};
// Ends here: the 0x80 bytes after it (to D_800AE920_identityMatrix) hold four more rotation matrices; no name, pointer or relocation in any image reaches them.
MATRIX D_800AE880_rotY10Neg = { { { 4034, 0, -711 }, { 0, 4096, 0 }, { 711, 0, 4034 } }, { 0 } };
MATRIX D_800AE860_rotY10Pos = { { { 4034, 0, 711 }, { 0, 4096, 0 }, { -711, 0, 4034 } }, { 0 } };
#ifndef APE_NATIVE
extern u16 D_800E5558_padLeftState;
#endif

// Data other files use too (declared in their headers), defined in the file that owns it.
struct IdleAnim *D_800B4E30_idleAnim = 0;
SVECTOR D_800B4E40_playerFootPoint = { 0 };
KakeruParams D_800EC0D0_kakeruParams;
// Pointed into: D_800EC2F3_playerContactByte3 is the top byte of contact (+0x50), which Player condition 22 reads
// on its own.
Player D_800EC2A0_player;
PlayerAnimSet D_800F4EA0_playerAnimSets[11];
SwimState D_800F5290_swim;

// Spike's per-frame update in stages and the Time Station, called by
// Game_InGame_8005BF90 on non-exit frames (transitionReq != 6) unless Game.freezeFlags (+0x8100) bit 0 is set (then
// Player_Draw_80063688 runs instead). Works on D_800EC2A0_player (position +0x24/28/2C,
// cookies +0xE8) and the controller. When the contact kind
// (D_800EC2A0_player.contact >> 28) is 8 (a monkey in the net) and Game_NoQuitPending_8005DD14() agrees, it reports a
// capture: exit reason 16 (0x21 in room 0x57).
void Player_Update_800607E0(void) {
    PlayerScratch *sc = &D_1F800000_scratchpad;
    SVECTOR sv10;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    VECTOR pad18;
    u32 surface;
    s32 v;
    s32 a;
    s32 lim;

    if (D_800EC410_game.playerMode == PLAYER_MODE_NORMAL) {
        if (D_800EC410_game.inputLock != INPUT_LOCKED && D_800E53E0_pad.state.any == 0 &&
            !(D_800E53E0_pad.held & (PAD_SHOULDER | PAD_FACE | PAD_L3 | PAD_R3 | PAD_START)) && D_800EC2A0_player.posX == D_800EC2A0_player.lastPos[0] &&
            D_800EC2A0_player.posY == D_800EC2A0_player.lastPos[1] && D_800EC2A0_player.posZ == D_800EC2A0_player.lastPos[2] &&
            D_800E6990_cameraCtl.radarView != 1) {
            if (++D_800EC2A0_player.idleTimer >= 0x385 && D_800EC2A0_player.state < 2) {
                if (D_800EC2A0_player.idleAnimReady) {
                    Player_SetMode_8007B3D4(PLAYER_MODE_IDLE_ANIM);
                } else if (!D_800EC2A0_player.idleAnimQueued) {
                    CdReadRequest req;
                    CdlFILE file;
                    u8 modeParam[8];
                    u8 *h;
                    s32 base;
                    s32 k;
                    h = Mem_Smalloc_8008C17C(0xA000);
                    D_800B4E30_idleAnim = (IdleAnim *)Mem_Smalloc_8008C17C(0x88);
                    D_800B4E30_idleAnim->file = PTOI(s32, h);
                    Cd_FilePos_80012C0C(&file, 0x13);
                    base = CdPosToInt(&file.pos);
                    // do/while(0): sched1 barrier, keeps the k * 20 offset computed ahead of the lastIdleAnim test; needed for the byte match
                    do {} while (0);
                    k = D_800EC410_game.frame & 7;
                    if (D_800EC410_game.lastIdleAnim == k) {
                        k = (k + 1) % 8;
                    }

                    D_800EC410_game.lastIdleAnim = k;
                    D_800B4E30_idleAnim->variant = k;
                    CdIntToPos(base + k * 20, (u8 *)&req);
                    modeParam[0] = 0x80;
                    Cd_Queue_80012360(CdlSetmode, modeParam, D_800E3950_cd.result, 0);
                    req.dest = D_800B4E30_idleAnim->file;
                    req.count = 0x14;
                    Cd_Queue_80012360(CdlSetloc, &req, D_800E3950_cd.result, 0);
                    Cd_Queue_80012360(CD_QUEUE_READ, &req, D_800E3950_cd.result, &D_800EC2A0_player.idleAnimReady);
                    D_800EC2A0_player.idleAnimQueued = 1;
                    Game_Transition_8005D130(TRANSITION_PLAYING, 0, 0);
                    D_800E3950_cd.loadPhase = CD_LOAD_PHASE_WAIT;
                    D_800E3950_cd.seekSector = -1;
                }
            }
        } else {
            D_800EC2A0_player.idleTimer = 0;

            if (D_800EC2A0_player.idleAnimReady) {
                Mem_Sfree_8008C144((void *)D_800B4E30_idleAnim->file);
                Mem_Sfree_8008C144(D_800B4E30_idleAnim);
                Player_SetIdleAnim_80032AFC(0);
            }
        }
    }

    if (D_800E6990_cameraCtl.lookMode == CAMERA_LOOK_ON || D_800E6990_cameraCtl.radarView == 1 || D_800E6990_cameraCtl.slingshotAim == 1 ||
        D_800EC410_game.inputLock == INPUT_LOCKED || D_800EC2A0_player.cookies == 0) {
        if (D_800EC410_game.inputLock == INPUT_LOCKED || D_800EC2A0_player.cookies == 0) {
            sc->held = 0;
            sc->changed = 0;
        } else {
            if (D_800E6990_cameraCtl.lookMode == CAMERA_LOOK_ON) {
                sc->held = D_800E53E0_pad.held & (PAD_R2 | PAD_R1 | PAD_FACE);
                sc->changed = D_800E53E0_pad.changed;
            }

            if (D_800E6990_cameraCtl.radarView == 1 || D_800E6990_cameraCtl.slingshotAim == 1) {
                sc->held = D_800E53E0_pad.held & (PAD_FACE | PAD_L3);
                sc->changed = D_800E53E0_pad.changed;
            }
        }

        sc->leftState = PAD_LEFT_IDLE;
        sc->leftMag = 0;

        if (D_800E6990_cameraCtl.slingshotAim == 1 && D_800EC410_game.inputLock != INPUT_LOCKED) {
            sc->rightState = D_800E53E0_pad.state.s.right;
            sc->rightMag = D_800E53E0_pad.rightMag;
        } else {
            sc->rightState = PAD_RIGHT_IDLE;
            sc->rightMag = 0;
        }

        sc->rightFwd = 0x1000;
        sc->leftFwd = 0x1000;
        sc->unk60 = 0;
        sc->rightFlick = 0;
        sc->rightTurn = 0;
        sc->leftTurn = 0;
        sc->rightSide = 0;
        sc->leftSide = 0;
        sc->rightSpin = 0;
        sc->unk7A = 0;
        sc->rightTravel = 0;
        sc->leftTravel = 0;
        sc->padMasked = 1;
    } else {
        sc->held = D_800E53E0_pad.held;
        sc->changed = D_800E53E0_pad.changed;
        sc->leftState = D_800E53E0_pad.state.s.left;
        sc->rightState = D_800E53E0_pad.state.s.right;
        sc->unk60 = D_800E53E0_pad.unk17C;
        sc->rightFlick = D_800E53E0_pad.rightFlick;
        sc->leftMag = D_800E53E0_pad.leftMag;
        sc->rightMag = D_800E53E0_pad.rightMag;
        sc->rightTurn = D_800E53E0_pad.rightTurn;
        sc->leftTurn = D_800E53E0_pad.leftTurn;
        sc->rightSide = D_800E53E0_pad.rightSide;
        sc->rightFwd = D_800E53E0_pad.rightFwd;
        sc->leftSide = D_800E53E0_pad.leftSide;
        sc->leftFwd = D_800E53E0_pad.leftFwd;
        sc->rightSpin = D_800E53E0_pad.rightSpin;
        sc->unk7A = D_800E53E0_pad.unk1B6;
        sc->rightTravel = D_800E53E0_pad.rightTravel;
        sc->padMasked = 0;
        sc->leftTravel = D_800E53E0_pad.leftTravel;
    }

    sc->states = (Anim *)(D_800EC2A0_player.state < 0x80 ? D_800F4EA0_playerAnimSets[0].states : D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].states);
    sc->transitions = D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].transitions;
    sc->script = D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].script;
    D_800EC2A0_player.groundY = Ground_HeightAt_800433D0(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ, (struct GroundSlope *)&D_800EC2A0_player.slopeX);

    #ifdef APE_NATIVE
    if ((*(u16 *)((uintptr_t)psx_scratchpad + 0x3F8) & 0xF) == COLFLAG_PIT) {
    #else
    if ((*(u16 *)0x1F8003F8 & 0xF) == COLFLAG_PIT) {
    #endif
        D_800EC2A0_player.notInPit = 0;
    } else {
        D_800EC2A0_player.notInPit = 1;
    }

    if ((D_800EC2A0_player.contact >> 28) == CONTACT_NET) {
        SVECTOR shapePos; // written, never read
        CollisionShape *t = Collision_GetShape_800721D0(D_800EC2A0_player.contact);
        shapePos.vx = *(u16 *)&t->x;
        shapePos.vy = *(u16 *)&t->y - 0x80;
        shapePos.vz = *(u16 *)&t->z;

        if (Game_NoQuitPending_8005DD14()) {
            if (D_800EC410_game.room == ROOM_EXSTG1) {
                Game_Transition_8005D130(0x21, D_800EC410_game.room, D_800EC410_game.entrance);
            } else {
                Game_Transition_8005D130(TRANSITION_CAPTURE, D_800EC410_game.room, D_800EC410_game.entrance);
            }
        }

        D_800EC2A0_player.contact = 0;
    } else if (D_800EC410_game.playerMode != PLAYER_MODE_WARP_OUT && D_800EC2A0_player.cookies > 0) {
        if (D_800EC2A0_player.flags & PLAYER_FLAG_CLIMB) {
            if (PlayerCond_OnGround_80065344() == 0 || (D_800E53E0_pad.held & (PAD_R2 | PAD_R1))) {
                Player_SetMode_8007B3D4(PLAYER_MODE_CLIMB);
            } else {
                D_800EC2A0_player.moveY = 0;
            }
        }

        if ((D_800EC2A0_player.flags & PLAYER_FLAG_SEGMENT) && D_800EC410_game.playerMode != PLAYER_MODE_SEGMENT && D_800EC2A0_player.moveY >= 0) {
            Player_SetMode_8007B3D4(PLAYER_MODE_SEGMENT);
        }

        if ((D_800EC2A0_player.flags & PLAYER_FLAG_BOARD) && D_800EC2A0_player.cookies > 0) {
            Vehicle *s = D_800B4E84_vehicle;

            if (!(D_800EC2A0_player.prevFlags & PLAYER_FLAG_BOARD)) {
                if (s->remountDelay >= 2) {
                    s->remountDelay--;
                } else if (D_800EC410_game.playerMode == PLAYER_MODE_NORMAL) {
                    if (D_800F51E0_gadgets.vehicleFlags & VEHICLE_FLAG_BOAT_PLACED) {
                        Player_SetMode_8007B3D4(PLAYER_MODE_BOAT);
                    } else if ((D_800F51E0_gadgets.vehicleFlags & VEHICLE_FLAG_TANK_PLACED) && s->hp > 0) {
                        Player_SetMode_8007B3D4(PLAYER_MODE_TANK);
                    }
                }
            }
        }
    }

    D_800EC2A0_player.prevFlags = D_800EC2A0_player.flags;

    switch (D_800EC410_game.playerMode) {
    case PLAYER_MODE_TANK:
        D_800B4E88_tankRiddenCb();
        return;
    case PLAYER_MODE_BOAT:
        D_800B4E80_boatRiddenCb();
        return;
    case PLAYER_MODE_SPECTER_RIDE:
        func_80142808();
        return;
    case PLAYER_MODE_CAPTURE:
        Capture_Update_8007C300();
        return;
    case PLAYER_MODE_CLIMB:
        Gadget_SwitchOnPress_800679D4();
        Player_UpdateClimb_80067D0C();
        // goto L62CC8 jumps from the switch to the shared contact handling at the end; a call and return copied into each case changes the code; needed for the byte match
        goto L62CC8;
    case PLAYER_MODE_SEGMENT:
        Gadget_SwitchOnPress_800679D4();
        Player_UpdateSegment_80068244();
        goto L62CC8;
    case PLAYER_MODE_GRABBED:
        Gadget_SwitchOnPress_800679D4();
        Player_UpdateGrabbed_80068694();
        goto L62CC8;
    case PLAYER_MODE_IDLE_ANIM:
        Player_UpdateIdleAnim_80068838();
        goto L62CC8;
    case PLAYER_MODE_WARP_IN:
        Player_UpdateWarpIn_80068B3C();
        return;
    case PLAYER_MODE_WARP_OUT:
        Player_UpdateWarpOut_80068B7C();
        return;
    }

    sc->moveDiff.vy = 0;
    sc->moveDiff.vx = D_800EC2A0_player.moveX - D_800EC2A0_player.prevVelX;
    sc->moveDiff.vz = D_800EC2A0_player.moveZ - D_800EC2A0_player.prevVelZ;

    if (VectorNormalSS(&sc->moveDiff, &sc->moveDiff) > 0x100) {
        D_800EC2A0_player.moveX /= 4;
        D_800EC2A0_player.moveZ /= 4;
    }

    if (D_800EC2A0_player.prevVelY - D_800EC2A0_player.moveY >= 8 && D_800EC2A0_player.moveY < 0) {
        D_800EC2A0_player.moveY = D_800EC2A0_player.prevVelY - 7;
    }

    // do/while(0) around the flags tests: loop notes change instruction scheduling below; needed for the byte match
    do {
    if (D_800EC2A0_player.flags & PLAYER_FLAG_PUSH) {
        D_800EC2A0_player.dir = D_800EC2A0_player.pushDir;
        D_800EC2A0_player.prevVelX = D_800EC2A0_player.pushDir.vx << 5;
        D_800EC2A0_player.prevVelZ = D_800EC2A0_player.pushDir.vz << 5;
        Player_SetState_80064268(PLAYER_STATE_PUSHED);
        Sound_PlaySE_800878D0(0x27);
    } else if (D_800EC2A0_player.flags & PLAYER_FLAG_BOUNCE) {
        v = D_800EC2A0_player.posY - 1;
        D_800EC2A0_player.moveY = -0x6E;
        D_800EC2A0_player.posY = v;
        Player_SetState_80064268(PLAYER_STATE_BOUNCE);
        Player_GroundImpact_8006BFE4();

        if (D_800E53E0_pad.state.s.left != PAD_LEFT_IDLE) {
            D_800EC2A0_player.prevVelX = D_800E53E0_pad.leftWorld.vx * D_800E53E0_pad.leftMag >> 2;
            D_800EC2A0_player.prevVelZ = D_800E53E0_pad.leftWorld.vz * D_800E53E0_pad.leftMag >> 2;
            D_800EC2A0_player.targetDir = D_800E53E0_pad.leftWorld;
        } else {
            D_800EC2A0_player.targetDir = D_800EC2A0_player.dir;
        }
    } else {
        if (D_800EC2A0_player.flags & PLAYER_FLAG_LEAVE_STAGE) {
            switch (D_800EC2A0_player.state) {
            case PLAYER_STATE_IDLE:
                v = D_800EC2A0_player.posY - 1;
                D_800EC2A0_player.moveY = -0x3C;
                D_800EC2A0_player.posY = v;
                Player_SetState_80064268(PLAYER_STATE_JUMP);
                break;
            case PLAYER_STATE_JUMP_AIR:
                v = D_800EC2A0_player.moveY;
                if (abs(v) < 0x26) {
                    D_800EC2A0_player.moveY = v - 0x14;
                    D_800EC2A0_player.targetDir = D_800EC2A0_player.dir;
                    Player_SetState_80064268(PLAYER_STATE_TWO_STEP_JUMP);
                }
                break;
            case PLAYER_STATE_TWO_STEP_JUMP_AIR:
                Player_SetMode_8007B3D4(PLAYER_MODE_WARP_OUT);
                break;
            }
        }

        D_800EC2A0_player.prevVelX = (D_800EC2A0_player.moveX << 12) + D_800EC2A0_player.accelX;
        D_800EC2A0_player.prevVelZ = (D_800EC2A0_player.moveZ << 12) + D_800EC2A0_player.accelZ;
    }
    } while (0);

    D_800EC2A0_player.prevArea = D_800EC2A0_player.area;
    D_800EC2A0_player.area = Room_AreaAt_80079858(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ);
    if ((D_800EC2A0_player.area >> 12) == 1) {
        #ifdef APE_NATIVE
        ScratchArea *q = (ScratchArea *)((uintptr_t)psx_scratchpad + 0x3D4);
        #else
        ScratchArea *q = (ScratchArea *)0x1F8003D4;
        #endif
        D_800EC2A0_player.waterBoxY = q->y;
        D_800EC2A0_player.waterY = q->y - q->sizeY;
        if (D_800EC2A0_player.posY - D_800EC2A0_player.waterY < 0x100 && D_800EC2A0_player.cookies > 0) {
            HudPanels *r = &D_800F4E70_hudPanels;
            s32 t = r->oxygen;
            if (t < 0x258) {
                t += 0xF;
                if (t > 0x258) {
                    t = 0x258;
                    Sound_PlaySE_800878D0(SE_OXYGEN_FULL);
                }

                if (t < 0x1C2 && r->oxygenDraining != 0) {
                    Sound_PlaySE_800878D0(SE_OXYGEN_REFILL);
                }
            }

            D_800F4E70_hudPanels.oxygen = t;
            D_800F4E70_hudPanels.oxygenDraining = 0;
        } else if ((u16)(D_800EC2A0_player.state - 0x46) < 2) {
            s32 t = D_800F4E70_hudPanels.oxygen - 1;
            if (t < 0x96) {
                if (D_800EC410_game.frame == D_800EC410_game.frame / 10 * 10) {
                    Sound_PlaySE_800878D0(SE_OXYGEN_LOW);
                }
            } else if (t < 0x12C) {
                if (D_800EC410_game.frame == D_800EC410_game.frame / 25 * 25) {
                    Sound_PlaySE_800878D0(SE_OXYGEN_LOW);
                }
            }

            D_800F4E70_hudPanels.oxygen = t;
            D_800F4E70_hudPanels.oxygenDraining = 1;

            if (t <= 0) {
                Player_Damage_8005E720(5);
            }
        }
    }

    switch (D_800EC2A0_player.state) {
    case PLAYER_STATE_DROWN:
    case PLAYER_STATE_DROWN_END:
        D_800EC2A0_player.moveX = 0;
        D_800EC2A0_player.moveY = 0;
        D_800EC2A0_player.moveZ = 0;
        D_800EC2A0_player.accelY = 0;
        D_800EC2A0_player.prevVelX = 0;
        D_800EC2A0_player.prevVelZ = 0;
    case PLAYER_STATE_SWIM_STILL:
    case PLAYER_STATE_SWIM:
    case PLAYER_STATE_SWIM_HURT:
        switch (D_800EC2A0_player.area & 0xF) {
        case 0:
            if (D_800EC2A0_player.state != PLAYER_STATE_SWIM) {
                D_800EC2A0_player.accelY -= 0x800;
            }
            break;
        case 1:
            D_800EC2A0_player.moveY /= 2;

            if (D_800EC2A0_player.posY - 0x9C < D_800EC2A0_player.waterY) {
                D_800EC2A0_player.accelY += 0x2000;
            }
            break;
        case 2:
            D_800EC2A0_player.accelY += 0x5000;
            break;
        }

        D_800EC2A0_player.moveY = D_800EC2A0_player.moveY < -0x10 ? -0x10 : (D_800EC2A0_player.moveY > 0x10 ? 0x10 : D_800EC2A0_player.moveY);
        break;
    case PLAYER_STATE_FLOOR_HURT:
        D_800EC2A0_player.moveX = 0;
        D_800EC2A0_player.moveY = 0;
        D_800EC2A0_player.moveZ = 0;
        break;
    default:
        D_800EC2A0_player.accelY += D_800EC0D4_gravt << 7;
        break;
    }

    D_800EC2A0_player.velY = D_800EC2A0_player.prevVelY = (D_800EC2A0_player.moveY << 12) + D_800EC2A0_player.accelY;
    D_800EC2A0_player.accelX = D_800EC2A0_player.accelY = D_800EC2A0_player.accelZ = D_800EC2A0_player.velX = D_800EC2A0_player.velZ = 0;

    if (Gadget_SwitchOnPress_800679D4()) {
        sc->states = (Anim *)(D_800EC2A0_player.state < 0x80 ? D_800F4EA0_playerAnimSets[0].states : D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].states);
        sc->transitions = D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].transitions;
        sc->script = D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].script;

        if (D_800EC2A0_player.state >= 0x80) {
            Player_SetState_80064268(D_800EC2A0_player.groundY > D_800EC2A0_player.posY ? PLAYER_STATE_FALL : PLAYER_STATE_IDLE);
        }
    }

    a = sc->states[D_800EC2A0_player.state & 0x7F].flags.w & 0xF;
    sc->newDir = D_800EC2A0_player.dir;

    if (D_800E6990_cameraCtl.slingshotAim != 1) {
        switch (a) {
        case 0:
            if (sc->leftState) {
                sc->newDir = D_800E53E0_pad.leftWorld;
                if (sc->newDir.vx == 0 && sc->newDir.vz == 0) {
                    sc->newDir = D_800EC2A0_player.dir;
                }
            }
            break;
        case 1:
            if (sc->leftState) {
                sc->unk10 = D_800E53E0_pad.leftWorld;
                Vec_TurnTowardXZ_80066CF0(&sc->unk10, &sc->newDir, 0x71);
            }
            break;
        case 2:
            if (sc->leftState) {
                sc->unk10 = D_800E53E0_pad.leftWorld;
                Vec_TurnTowardXZ_80066CF0(&sc->unk10, &sc->newDir, 0x155);
            }
            break;
        case 4:
            if (sc->leftState) {
                sc->unk10 = D_800E53E0_pad.leftWorld;
                Vec_TurnTowardXZ_80066CF0(&sc->unk10, &sc->newDir, 0x71);
            }

            {
            s32 t;
            t = 0;

            if (D_800E53E0_pad.state.s.left == PAD_LEFT_IDLE) {
                if (D_800E53E0_pad.held & PAD_L3) {
                    t = 0x300;
                } else if (D_800E53E0_pad.held & (PAD_R2 | PAD_R1)) {
                    t = -0x300;
                }
            } else if (D_800E53E0_pad.held & PAD_L3) {
                t = 0x300;
            } else {
                t = D_800E53E0_pad.leftMag * 6 - 0x300;
            }

            if (D_800EC2A0_player.swimPitch - t > 0x20) {
                D_800EC2A0_player.swimPitch -= 0x20;
            } else if (D_800EC2A0_player.swimPitch - t < -0x20) {
                D_800EC2A0_player.swimPitch += 0x20;
            } else {
                D_800EC2A0_player.swimPitch = t;
            }
            }

            sc->unk10.vx = 0;
            sc->unk10.vy = rsin(D_800EC2A0_player.swimPitch);
            sc->unk10.vz = -rcos(D_800EC2A0_player.swimPitch);
            Matrix_FromDirXZ_80014824((u16 *)&sc->newDir, (u16 *)&sc->unk28);
            ApplyMatrixSV(&sc->unk28, &sc->unk10, &D_800EC2A0_player.swimDir);
            break;
        case 5:
            if (!(D_800E53E0_pad.held & PAD_L3) && D_800E53E0_pad.state.s.right) {
                sc->unk10.vy = 0;
                sc->unk10.vx = -D_800E53E0_pad.rightWorld.vx;
                sc->unk10.vz = -D_800E53E0_pad.rightWorld.vz;
                Vec_TurnTowardXZ_80066CF0(&sc->unk10, &sc->newDir, 0x38);
            }
            break;
        case 6:
            if (sc->rightState) {
                sc->unk10 = D_800E53E0_pad.rightWorld;
                Vec_TurnTowardXZ_80066CF0(&sc->unk10, &sc->newDir, 0x155);
            }
            break;
        case 7:
            Vec_TurnTowardXZ_80066CF0(&D_800EC2A0_player.targetDir, &D_800EC2A0_player.dir, 0x155);
            sc->newDir = D_800EC2A0_player.dir;
            break;
        case 8:
            ApplyMatrixSV(&D_800AE820_rotY30Pos, &D_800EC2A0_player.dir, &sc->newDir);
            break;
        case 9:
            ApplyMatrixSV(&D_800AE840_rotY30Neg, &D_800EC2A0_player.dir, &sc->newDir);
            break;
        case 10:
            if (sc->newDir.vx >= 0x800) {
                sc->newDir.vx = 0x1000;
            } else if (sc->newDir.vx < -0x7FF) {
                sc->newDir.vx = -0x1000;
            } else {
                sc->newDir.vx = 0;
            }

            if (sc->newDir.vz >= 0x800) {
                sc->newDir.vz = 0x1000;
            } else if (sc->newDir.vz < -0x7FF) {
                sc->newDir.vz = -0x1000;
            } else {
                sc->newDir.vz = 0;
            }

            VectorNormalSS(&sc->newDir, &sc->newDir);
            break;
        }
    }

    VectorNormalSS(&sc->newDir, &D_800EC2A0_player.dir);
    Player_SwapStateForGadget_80067A7C();

    if (D_800E6990_cameraCtl.slingshotAim == 1) {
        D_800EC2A0_player.velZ = 0;
        D_800EC2A0_player.velX = 0;
        D_800EC2A0_player.animFrame++;
    } else {
        switch (sc->states[D_800EC2A0_player.state & 0x7F].flags.b[1]) {
        case 0:
            D_800EC2A0_player.velZ = 0;
            D_800EC2A0_player.velX = 0;
            D_800EC2A0_player.animFrame++;
            break;
        case 1:
            D_800EC2A0_player.velX = D_800EC2A0_player.prevVelX * 4000 / 4096;
            D_800EC2A0_player.velZ = D_800EC2A0_player.prevVelZ * 4000 / 4096;
            D_800EC2A0_player.velSettled = 0;
            D_800EC2A0_player.animFrame++;
            break;
        case 2:
            D_800EC2A0_player.velX = D_800EC2A0_player.dir.vx / 2 * sc->leftMag >> 2;
            D_800EC2A0_player.velZ = D_800EC2A0_player.dir.vz / 2 * sc->leftMag >> 2;
            D_800EC2A0_player.animFrame++;
            break;
        case 3:
            if (D_800E53E0_pad.state.s.left != PAD_LEFT_IDLE) {
                if (D_800E53E0_pad.leftFwd > 0) {
                    D_800EC2A0_player.velX = D_800EC2A0_player.dir.vx * sc->leftMag / 8;
                    D_800EC2A0_player.velZ = D_800EC2A0_player.dir.vz * sc->leftMag / 8;
                } else {
                    D_800EC2A0_player.velX = 0;
                    D_800EC2A0_player.velZ = 0;
                }
            } else {
                D_800EC2A0_player.velZ = 0;
                D_800EC2A0_player.velX = 0;
            }

            D_800EC2A0_player.animFrac += D_800E53E0_pad.leftMag << 5;
            if (D_800EC2A0_player.animFrac >= 0x1000) {
                D_800EC2A0_player.animFrac -= 0x1000;
                D_800EC2A0_player.animFrame++;
            }
            break;
        case 4:
            D_800EC2A0_player.velX = (D_800EC2A0_player.dir.vx * sc->leftMag >> 7) * D_800EC0F4_runsp >> 5;
            D_800EC2A0_player.velZ = (D_800EC2A0_player.dir.vz * sc->leftMag >> 7) * D_800EC0F4_runsp >> 5;
            D_800EC2A0_player.animFrame++;
            break;
        case 5:
            D_800EC2A0_player.velX = sc->leftMag * D_800E53E0_pad.leftWorld.vx * D_800EC0EC_tobim >> 10;
            D_800EC2A0_player.velZ = sc->leftMag * D_800E53E0_pad.leftWorld.vz * D_800EC0EC_tobim >> 10;
            D_800EC2A0_player.animFrame++;
            break;
        case 6:
            D_800EC2A0_player.animFrac += D_800EC2A0_player.animSpeed;
            D_800EC2A0_player.velX = 0;
            D_800EC2A0_player.velZ = 0;
            D_800EC2A0_player.velSettled = 0;
            D_800EC2A0_player.blendTimer = 0xFFFF;
            D_800EC2A0_player.animFrame += D_800EC2A0_player.animFrac / 4096;
            D_800EC2A0_player.animFrac %= 4096;
            break;
        case 7:
            D_800EC2A0_player.velX = (D_800E53E0_pad.leftWorld.vx * sc->leftMag >> 7) * D_800EC0F4_runsp >> 5;
            D_800EC2A0_player.velZ = (D_800E53E0_pad.leftWorld.vz * sc->leftMag >> 7) * D_800EC0F4_runsp >> 5;
            D_800EC2A0_player.animFrame++;
            break;
        case 8:
            D_800EC2A0_player.velX = 0;
            D_800EC2A0_player.velZ = 0;
            D_800EC2A0_player.velSettled = 0;
            D_800EC2A0_player.animFrame++;
            break;
        case 9:
            D_800EC2A0_player.velX = 0;
            D_800EC2A0_player.velY = 0;
            D_800EC2A0_player.velZ = 0;
            D_800EC2A0_player.animFrame++;
            break;
        case 10:
            D_800EC2A0_player.velX = D_800E53E0_pad.leftWorld.vx << 3;
            D_800EC2A0_player.velZ = D_800E53E0_pad.leftWorld.vz << 3;
            D_800EC2A0_player.animFrame++;
            break;
        case 11:
            if (D_800E53E0_pad.state.s.left != PAD_LEFT_IDLE) {
                D_800EC2A0_player.velX = D_800EC2A0_player.dir.vx * sc->leftMag / 8;
                D_800EC2A0_player.velZ = D_800EC2A0_player.dir.vz * sc->leftMag / 8;
            } else {
                D_800EC2A0_player.velZ = 0;
                D_800EC2A0_player.velX = 0;
            }

            D_800EC2A0_player.animFrame++;
            break;
        case 12:
            if (D_800EC2A0_player.state == PLAYER_STATE_SWIM_STILL) {
                D_800EC2A0_player.velX = 0;
                D_800EC2A0_player.velY = -0xA000;
                D_800EC2A0_player.velZ = 0;

                if ((sc->changed & (PAD_R2 | PAD_R1)) && D_800F5290_swim.boostEffectTimer == 0) {
                    D_800F5290_swim.boostEffectTimer = 0x1E;
                }
            } else if (sc->held & (PAD_R2 | PAD_R1)) {
                D_800EC2A0_player.velX = D_800EC2A0_player.swimDir.vx << 5;
                D_800EC2A0_player.velY = D_800EC2A0_player.swimDir.vy << 5;
                D_800EC2A0_player.velZ = D_800EC2A0_player.swimDir.vz << 5;
                D_800EC2A0_player.animFrame++;

                if ((sc->changed & (PAD_R2 | PAD_R1)) && D_800F5290_swim.boostEffectTimer == 0) {
                    D_800F5290_swim.boostEffectTimer = 0x1E;
                } else {
                    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x4A, 2);
                }
            } else {
                D_800EC2A0_player.velX = D_800EC2A0_player.swimDir.vx * 21;
                D_800EC2A0_player.velY = D_800EC2A0_player.swimDir.vy * 21;
                D_800EC2A0_player.velZ = D_800EC2A0_player.swimDir.vz * 21;
            }

            {
                SwimState *r = &D_800F5290_swim;
                s32 t = r->boostEffectTimer;
                if (t > 0) {
                    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, t * 8, 1);

                    if (t == 0x1C) {
                        Sound_PlaySE_800878D0(SE_SWIM_BOOST);
                    }

                    if (t >= 0xB) {
                        Player_SwimBoostWake_8006BF70();
                    }

                    r->boostEffectTimer = t - 1;
                }
            }

            Player_LimitVelChange_80066B3C(0x1000);
            D_800EC2A0_player.animFrame++;
            break;
        case 14:
            D_800EC2A0_player.velX = D_800EC2A0_player.prevVelX * 3800 / 4096;
            D_800EC2A0_player.velZ = D_800EC2A0_player.prevVelZ * 3800 / 4096;
            D_800EC2A0_player.velY = D_800EC2A0_player.velY * 3800 / 4096;
            D_800EC2A0_player.animFrame++;
            break;
        case 15:
            D_800EC2A0_player.velX = D_800EC2A0_player.dir.vx * D_800EC0F4_runsp >> 3;
            D_800EC2A0_player.velZ = D_800EC2A0_player.dir.vz * D_800EC0F4_runsp >> 3;
            Player_LimitVelChangeXZ_800669FC(0x6000);
            D_800EC2A0_player.animFrame++;
            break;
        case 16:
            D_800EC2A0_player.velX = D_800EC2A0_player.dir.vx * D_800EC0F4_runsp >> 4;
            D_800EC2A0_player.velZ = D_800EC2A0_player.dir.vz * D_800EC0F4_runsp >> 4;

            if (D_800F51E0_gadgets.u.dashHoop.dashStart != 0) {
                D_800EC2A0_player.prevVelX = D_800EC2A0_player.velX;
                D_800EC2A0_player.prevVelZ = D_800EC2A0_player.velZ;
                D_800F51E0_gadgets.u.dashHoop.dashStart = 0;
                Sound_PlaySE_800878D0(0x27);
            }

            D_800EC2A0_player.animFrame++;
            break;
        }
    }

    if (D_800EC2A0_player.cookies > 0) {
        sv10.vy = 0x200;
        sv10.vx = -D_800EC2A0_player.slopeX;
        sv10.vz = -D_800EC2A0_player.slopeZ;
        VectorNormalSS(&sv10, &sv10);

        if (D_800EC2A0_player.posY >= D_800EC2A0_player.groundY) {
            // volatile scratchpad view: a plain pointer changes the code; needed for the byte match
            #ifdef APE_NATIVE
            volatile ScratchSurface *q = (volatile ScratchSurface *)((uintptr_t)psx_scratchpad + 0x3F0);
            #else
            volatile ScratchSurface *q = (volatile ScratchSurface *)0x1F8003F0;
            #endif
            SVECTOR b;
            surface = (q->colFlags >> 1) & 7;
            v = Vec_Length_80046638(D_800EC2A0_player.slopeX, 0x200, 0);
            if (v) {
                D_800EC2A0_player.velX = (D_800EC2A0_player.velX << 9) / v;
            }

            v = Vec_Length_80046638(D_800EC2A0_player.slopeZ, 0x200, 0);
            if (v) {
                D_800EC2A0_player.velZ = (D_800EC2A0_player.velZ << 9) / v;
            }

            if (q->colFlags & 1) {
                if (surface != 0) {
                    if (surface < 4 && D_800EC2A0_player.state != PLAYER_STATE_FLOOR_HURT) {
                        Player_SetState_80064268(PLAYER_STATE_FLOOR_HURT);
                        Player_StartHurtEffect_8006C348(surface);
                        Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x96, 0xC);
                        D_800EC2A0_player.hazardTimer = 0xF;
                        Player_Damage_8005E720(1);

                        if (D_800E6990_cameraCtl.lookMode == CAMERA_LOOK_ON) {
                            Camera_ExitLook_80048450();
                        }

                        if (D_800E6990_cameraCtl.slingshotAim == 1) {
                            Camera_EndSlingshotAim_8004B530();
                        }

                        switch (surface) {
                        case 1:
                            Sound_PlaySE_800878D0(SE_HURT_KIND_1);
                            break;
                        case 2:
                            Sound_PlaySE_800878D0(SE_HURT_KIND_2);
                            break;
                        case 3:
                            Sound_PlaySE_800878D0(SE_HURT_KIND_3);
                            break;
                        }
                    }
                } else {
                    Player_Damage_8005E720(5);
                    Player_SetState_80064268(PLAYER_STATE_PIT_FALL);
                    Player_PlaySE_800689CC(10);

                    if (D_800EC2A0_player.heldGadget == GADGET_DASH_HOOP) {
                        Gadget_Switch_8007ACC4(GADGET_DASH_HOOP, GADGET_DASH_HOOP);
                    }

                    goto L62CC8;
                }
            } else if (surface < 8) {
                if (surface >= 6) {
                    Player_LimitVelChangeXZ_800669FC(0);

                    if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) != PLAYER_CLASS_SLIDE) {
                        Player_StartSlide_80066900(&sv10);
                    }

                    if (D_800EC2A0_player.moveY < 0) {
                        D_800EC2A0_player.prevVelX = D_800EC2A0_player.velX >> 1;
                        D_800EC2A0_player.prevVelZ = D_800EC2A0_player.velZ >> 1;
                    }

                    D_800EC2A0_player.velX += D_800EC2A0_player.slopeX * 56;
                    D_800EC2A0_player.velZ += D_800EC2A0_player.slopeZ * 56;
                    Player_LimitVelChangeXZ_800669FC(0x4000);
                } else {
                    goto lim_block; // a "surface >= 6 && surface < 8" else-if folds into a range test; needed for the byte match
                }
            } else {
            lim_block:
                lim = D_800AF040_surfaceGrip[surface].settleSlope;
                if (!D_800EC2A0_player.velSettled || D_800EC2A0_player.slopeX > lim || D_800EC2A0_player.slopeX < -lim ||
                    D_800EC2A0_player.slopeZ > lim || D_800EC2A0_player.slopeZ < -lim) {
                    Player_LimitVelChangeXZ_800669FC(D_800AF040_surfaceGrip[surface].maxDeltaUnsettled);
                    D_800EC2A0_player.velSettled = 0;
                    D_800EC2A0_player.velX += D_800EC2A0_player.slopeX * 56;
                    D_800EC2A0_player.velZ += D_800EC2A0_player.slopeZ * 56;
                }

                if ((D_800EC2A0_player.flags & PLAYER_FLAG_LANDED) || D_800EC2A0_player.surface == -1) {
                    s32 t = D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK;
                    if (t != PLAYER_CLASS_SLIDE && t != PLAYER_CLASS_SWIM) {
                        lim = D_800AF040_surfaceGrip[surface].slideSlope;
                        if (lim < abs(D_800EC2A0_player.slopeX) || lim < abs(D_800EC2A0_player.slopeZ)) {
                            Player_StartSlide_80066900(&sv10);
                        }
                    }
                }

                if (D_800EC2A0_player.velSettled) {
                    if (Player_LimitVelChangeXZ_800669FC(D_800AF040_surfaceGrip[surface].maxDeltaSettled)) {
                        D_800EC2A0_player.velSettled = 0;

                        if (surface == 5 && (D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_RUN && (D_800EC410_game.frame & 0x20)) {
                            Sound_PlaySE_800878D0(0x83);
                        }
                    }
                } else {
                    Player_SpawnPuff_8006B76C();

                    if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_SLIDE &&
                        D_800EC2A0_player.moveY < 0) {
                        D_800EC2A0_player.prevVelX = D_800EC2A0_player.velX >> 1;
                        D_800EC2A0_player.prevVelZ = D_800EC2A0_player.velZ >> 1;
                    }

                    if (Player_LimitVelChangeXZ_800669FC(D_800AF040_surfaceGrip[surface].maxDeltaUnsettled) == 0) {
                        D_800EC2A0_player.velSettled = 1;
                    }
                }
            }

            if (D_800EC2A0_player.state == PLAYER_STATE_SLIDE_FORWARD) {
                s32 x = D_800EC2A0_player.moveX;
                s32 z = D_800EC2A0_player.moveZ;
                if ((abs(x) + abs(z)) / 2 >= 0xB) {
                    SVECTOR c;
                    memset(&c, 0, 8);
                    c.vx = D_800EC2A0_player.posX;
                    c.vy = D_800EC2A0_player.posY;
                    c.vz = D_800EC2A0_player.posZ;
                    b = c;
                    Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &b);
                }
            }

            if (D_800EC2A0_player.state == PLAYER_STATE_LEAVE_STAGE && D_800EC2A0_player.animFrame % 5 == 0) {
                SVECTOR b2;
                SVECTOR c2;
                memset(&c2, 0, 8);
                c2.vx = D_800EC2A0_player.posX + rsin(D_800EC410_game.frame * 360) / 32;
                c2.vy = D_800EC2A0_player.posY - rsin(D_800EC410_game.frame * 360) / 32 - 0x80;
                c2.vz = D_800EC2A0_player.posZ + rcos(D_800EC410_game.frame * 360) / 32;
                b2 = c2;
                Effect_Spawn_80069918(EFFECT_STAR_BURST, &b2);
            }

            D_800EC2A0_player.surface = surface;
        } else {
            D_800EC2A0_player.surface = -1;
            Player_LimitVelChangeXZ_800669FC(D_800EC2A0_player.state == PLAYER_STATE_LAUNCHED ? 0x3000 : 0x1000);
        }

        if (PlayerCond_EnterWater_80065850()) {
            Player_SetState_80064268(PLAYER_STATE_SWIM_STILL);
            PlayerAct_ResetOxygen_80066640();

            switch (D_800EC2A0_player.heldGadget) {
            case GADGET_DASH_HOOP:
                D_800F51E0_gadgets.u.dashHoop.dashing = 0;
                D_800F51E0_gadgets.u.dashHoop.charge = 0;
                D_800F51E0_gadgets.u.dashHoop.hoops[0] = 0;
                D_800F51E0_gadgets.u.dashHoop.hoops[1] = 0;
                D_800F51E0_gadgets.u.dashHoop.hoops[2] = 0;
                break;
            case GADGET_SLINGSHOT:
                D_800F51E0_gadgets.u.slingshot.pouchSet = 0;
                break;
            }
        }
    } else if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) != PLAYER_CLASS_DEATH) {
        Player_SetState_80064268(PLAYER_STATE_DEATH);
        PlayerAct_DeathInWater_800660F4();
        Cd_PlayXA_80011F6C((D_800EC410_game.frame & 1) ? 0xD : 0xF);
    }

    Player_CheckTransitions_80064A38((PlayerTransition *)D_800F4EA8_playerTransitions);

    if (D_800EC2A0_player.heldGadget != 9) {
        Player_CheckTransitions_80064A38((PlayerTransition *)sc->transitions);
    }

    if (sc->states[D_800EC2A0_player.state & 0x7F].flags.b[2]) {
#ifdef APE_NATIVE
        if (D_800B048C_playerActions[sc->states[D_800EC2A0_player.state & 0x7F].flags.b[2]])
#endif
        D_800B048C_playerActions[sc->states[D_800EC2A0_player.state & 0x7F].flags.b[2]]();
    }
L62CC8:
    Player_HandleContact_80067028();

    if (D_800EC410_game.playerMode == PLAYER_MODE_IDLE_ANIM) {
        D_800EC2A0_player.stateFlags = 0x10 | PLAYER_SIGHT_WALK;
    } else {
        u32 w = sc->states[D_800EC2A0_player.state & 0x7F].flags.w;
        D_800EC2A0_player.stateFlags = ((w >> 24) & 0xF) | ((w >> 28) << 4);
    }

    if (D_800EC2A0_player.envMapDraw != 0) {
        D_800EC2A0_player.stateFlags &= PLAYER_CLASS_MASK;
    }

    v = sc->states[D_800EC2A0_player.state & 0x7F].flags.b[0];
    switch ((u32)v >> 4) {
    case 0:
        D_800EC2A0_player.yAxis.vz = 0;
        D_800EC2A0_player.yAxis.vx = 0;
        D_800EC2A0_player.yAxis.vy = 0x1000;
        break;
    case 1:
        sv10.vx /= 4;
        sv10.vz /= 4;
        sv10.vx = (sv10.vx + D_800EC2A0_player.yAxis.vx) >> 1;
        sv10.vz = (sv10.vz + D_800EC2A0_player.yAxis.vz) >> 1;
        VectorNormalSS(&sv10, &D_800EC2A0_player.yAxis);
        break;
    case 2:
        sv10.vx /= 2;
        sv10.vz /= 2;
        sv10.vx = (sv10.vx + D_800EC2A0_player.yAxis.vx) >> 1;
        sv10.vz = (sv10.vz + D_800EC2A0_player.yAxis.vz) >> 1;
        VectorNormalSS(&sv10, &D_800EC2A0_player.yAxis);
        break;
    case 3:
        sv10.vx = (sv10.vx + D_800EC2A0_player.yAxis.vx) >> 1;
        sv10.vz = (sv10.vz + D_800EC2A0_player.yAxis.vz) >> 1;
        VectorNormalSS(&sv10, &D_800EC2A0_player.yAxis);
        break;
    case 4:
        sv10.vy = 0x1000;
        D_800EC2A0_player.yAxis.vy = 0x1000;

        if (D_800EC2A0_player.state == PLAYER_STATE_SWIM_STILL) {
            sv10.vx = 0;
            sv10.vz = 0;
        } else {
            sv10.vx = -(D_800E53E0_pad.rightWorld.vx * D_800E53E0_pad.rightMag) >> 8;
            sv10.vz = -(D_800E53E0_pad.rightWorld.vz * D_800E53E0_pad.rightMag) >> 8;
        }

        { u32 dd;
        v = sv10.vx - (dd = D_800EC2A0_player.yAxis.vx);
        if (abs(v) > 0x80) {
            if (v > 0) {
                D_800EC2A0_player.yAxis.vx = dd + 0x80;
            } else {
                D_800EC2A0_player.yAxis.vx = dd - 0x80;
            }
        } else {
            D_800EC2A0_player.yAxis.vx = sv10.vx;
        } }

        { u32 dd;
        v = sv10.vz - (dd = D_800EC2A0_player.yAxis.vz);
        if (abs(v) > 0x80) {
            if (v > 0) {
                D_800EC2A0_player.yAxis.vz = dd + 0x80;
            } else {
                D_800EC2A0_player.yAxis.vz = dd - 0x80;
            }
        } else {
            D_800EC2A0_player.yAxis.vz = sv10.vz;
        } }
        break;
    }

    D_800EC2A0_player.prevDir = D_800EC2A0_player.dir;

    if (D_800EC2A0_player.heldGadget == GADGET_TIME_NET && D_800EC2A0_player.state == PLAYER_NET_HOLD) {
        u16 t;
        D_800EC2A0_player.blendTimer = 0xFFFE;

        if (D_800E53E0_pad.rightSide < 0) {
            t = sc->states[2].start;
        } else {
            t = sc->states[2].end;
        }

        if (D_800EC2A0_player.blendFrame != t) {
            D_800EC2A0_player.blendFrame = t;
            D_800EC2A0_player.animFrac = 0;
        }

        {
            v = abs(D_800E53E0_pad.rightSide * 4);
            v = v < 0 ? 0 : (v > 0x1000 ? 0x1000 : v);
            if (v - D_800EC2A0_player.animFrac > 0x80) {
                D_800EC2A0_player.animFrac += 0x80;
            } else if (v - D_800EC2A0_player.animFrac < -0x80) {
                D_800EC2A0_player.animFrac -= 0x80;
            } else {
                D_800EC2A0_player.animFrac = v;
            }
        }

        if (D_800EC410_game.inputLock != INPUT_LOCKED) {
            if (D_800EC2A0_player.cookies > 0 && (D_800EC2A0_player.groundY > D_800EC2A0_player.posY || D_800E53E0_pad.rightTravel >= 0x29)) {
                CollisionShape *f = Collision_AllocShape_80072280();
                if (f) {
                    f->dir = D_800EC2A0_player.dir;
                    f->x = D_800F51E0_gadgets.netPos.vx;
                    f->y = D_800F51E0_gadgets.netPos.vy;
                    f->z = D_800F51E0_gadgets.netPos.vz;
                    f->radius = 0x80;
                    Collision_Set_80071EA4(COLLISION_NET, f, (CollisionOwner *)&D_800EC2A0_player);
                    f->attack = 0x100;
                    f->flags = 0;
                }
            }
        }
    }

    if (D_800EC2A0_player.heldGadget == GADGET_STUN_CLUB) {
        if (D_800F51E0_gadgets.u.stunClub.hitA && ((CollisionShape *)D_800F51E0_gadgets.u.stunClub.hitA)->contact) {
            Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 1);
        }

        if (D_800F51E0_gadgets.u.stunClub.hitB && ((CollisionShape *)D_800F51E0_gadgets.u.stunClub.hitB)->contact) {
            Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 1);
        }

        D_800F51E0_gadgets.u.stunClub.hitA = 0;
        D_800F51E0_gadgets.u.stunClub.hitB = 0;
    }

    {
        if (D_800EC2A0_player.heldGadget == GADGET_PROPELLER && D_800EC2A0_player.state == PLAYER_PROP_FLY &&
            D_800EC2A0_player.moveY < -7) {
            CollisionShape *f = Collision_AllocShape_80072280();
            if (f) {
                f->dir.vx = 0;
                f->dir.vy = -0x1000;
                f->dir.vz = 0;
                f->x = D_800EC2A0_player.posX;
                f->y = D_800EC2A0_player.posY - 0x100;
                f->z = D_800EC2A0_player.posZ;
                f->radius = 0x80;
                Collision_Set_80071EA4(6, f, (CollisionOwner *)&D_800EC2A0_player);
                f->attack = 0x12;
                f->flags = COLLSHAPE_KNOCK_AIRBORNE | 1;
            }
        }
    }

    if (D_800EC2A0_player.heldGadget == GADGET_RC_CAR && D_800EC410_game.inputLock != INPUT_LOCKED &&
        (D_800E53E0_pad.held & D_800E53E0_pad.changed & PAD_R3)) {
        Gadget_Switch_8007ACC4(GADGET_RC_CAR, GADGET_RC_CAR);
    }

    D_800EC2A0_player.velX += D_800EC2A0_player.accelX;
    D_800EC2A0_player.velY += D_800EC2A0_player.accelY;
    D_800EC2A0_player.velZ += D_800EC2A0_player.accelZ;
    D_800EC2A0_player.velX = D_800EC2A0_player.velX < -0x40000 ? -0x40000 : (D_800EC2A0_player.velX > 0x40000 ? 0x40000 : D_800EC2A0_player.velX);
    D_800EC2A0_player.velZ = D_800EC2A0_player.velZ < -0x40000 ? -0x40000 : (D_800EC2A0_player.velZ > 0x40000 ? 0x40000 : D_800EC2A0_player.velZ);
    D_800EC2A0_player.velY = D_800EC2A0_player.velY < -0x80000 ? -0x80000 : (D_800EC2A0_player.velY > 0x80000 ? 0x80000 : D_800EC2A0_player.velY);
    if (D_800EC2A0_player.velY == 0x80000) {
        D_800EC2A0_player.fallFrames++;
    } else {
        D_800EC2A0_player.fallFrames = 0;
    }

    D_800EC2A0_player.flags = 0;
    Player_Draw_80063688();
    {
        s32 x;
        s32 y;
        s32 z;
        D_800EC2A0_player.moveX = x = D_800EC2A0_player.velX / 4096;
        D_800EC2A0_player.moveY = y = D_800EC2A0_player.velY / 4096;
        D_800EC2A0_player.moveZ = z = D_800EC2A0_player.velZ / 4096;
        D_800EC2A0_player.accelX = D_800EC2A0_player.velX - (x << 12);
        D_800EC2A0_player.accelY = D_800EC2A0_player.velY - (y << 12);
        D_800EC2A0_player.accelZ = D_800EC2A0_player.velZ - (z << 12);
        D_800EC2A0_player.prevVelX = x;
        D_800EC2A0_player.prevVelZ = z;
        D_800EC2A0_player.prevVelY = y;
    }

    D_800EC2A0_player.lastPos[0] = D_800EC2A0_player.posX;
    D_800EC2A0_player.lastPos[1] = D_800EC2A0_player.posY;
    D_800EC2A0_player.lastPos[2] = D_800EC2A0_player.posZ;
    sc->states = (Anim *)(D_800EC2A0_player.state < 0x80 ? D_800F4EA0_playerAnimSets[0].states : D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].states);
    sc->script = D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].script;
    Player_RunStateScript_800644B4(sc->states, (u8 *)D_800F4EA0_playerAnimSets[0].script);

    if (D_800EC2A0_player.heldGadget != 9) {
        Player_RunStateScript_800644B4(sc->states, (u8 *)sc->script);
    }

    if (D_800EC2A0_player.blendTimer > 0xFFFD) {
        D_800EC2A0_player.blendTimer = 0;
    } else if (D_800EC2A0_player.blendTimer != 0) {
        D_800EC2A0_player.blendTimer--;
    }

    if (D_800EC2A0_player.squashTimer > 0) {
        D_800EC2A0_player.squashTimer--;
    }

    if (D_800F4E70_hudPanels.playerBlink > 0) {
        D_800F4E70_hudPanels.playerBlink--;
    }

    if (D_800EC410_game.playerMode == PLAYER_MODE_IDLE_ANIM) {
        if (D_800E53E0_pad.state.any != 0 || (D_800E53E0_pad.held & (PAD_SHOULDER | PAD_FACE | PAD_SELECT | PAD_L3 | PAD_R3 | PAD_START)) || D_800EC2A0_player.idleTimer == 0) {
            Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
        } else {
            D_800EC2A0_player.idleTimer--;
        }
    }
}

static inline void squash(Player *p) {
    s32 t;
    VECTOR tmp;
    VECTOR v;
    s32 n;
    memset(&v, 0, 0x10);
    v.vx = 0x1000;
    t = rsin(p->squashTimer * 300);
    n = p->squashTimer;
    v.vz = 0x1000;
    v.vy = 0x1000 - (t * n) / 240;
    v.vy -= (n << 12) / 80;
    tmp = v;
    ScaleMatrix(p->boneMats, &tmp);
}

// Not the shadow (that is Shadow_Draw below): draws the player env-mapped plus a grey textured sphere,
// 0xC0 above his position, used instead of the normal draw while envMapDraw != 0.
static inline void shadow(Player *p, PlayerDrawScratch *sc) {
    VECTOR pad; // unused: places tmp/spherePos at sp+0x20/0x28
    SVECTOR tmp;
    SVECTOR spherePos;
    Model_EnvMapUVs_80016BB4((SkinnedModel *)p);
    sc->unk3F4 = 2;
    Model_DrawEnvMap_8001CE74(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, (struct ProjVertXY *)D_800E7DC0_projVerts, (BoundModel *)p);
    memset(&spherePos, 0, 8);
    spherePos.vx = p->posX;
    spherePos.vy = p->posY - 0xC0;
    spherePos.vz = p->posZ;
    tmp = spherePos;
    Effect_DrawTexturedSphere_8006E614(&tmp, 0x180, 1, 0x404040);
}

void Player_Draw_80063688(void) {
    #ifdef APE_NATIVE
    PlayerDrawScratch *sc = (PlayerDrawScratch *)(uintptr_t)psx_scratchpad;
    #else
    PlayerDrawScratch *sc = (PlayerDrawScratch *)0x1F800000;
    #endif
    Player *p;
    Player *q;
    Player *w;
    Player *u;
    s32 sxy;
    GadgetModel *e;
    SwimState *r;
    s32 x, y, z;

    if (D_800EC410_game.playerMode == PLAYER_MODE_WARP_IN) {
        return;
    }

    p = &D_800EC2A0_player;
    if ((p->stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_WALK || p->blendTimer == 0xFFFF) {
        p->blendFrame = p->animFrame + 1;
        Anim_BlendFrames_80014FC0((SkinnedModel *)p, p->animFrame, p->blendFrame, p->animFrac);
    } else if (p->blendTimer == 0xFFFE) {
        Anim_BlendFrames_80014FC0((SkinnedModel *)p, p->animFrame, p->blendFrame, p->animFrac);
    } else if (p->blendTimer != 0) {
        Anim_BlendFramePtrs_8001528C((SkinnedModel *)p, (PackedXYZ *)(Anim_FramePtr_80015260((void **)p, p->animFrame)), (PackedXYZ *)p->blendPose, p->blendTimer * 819);
    } else {
        Anim_DecodeFrame_80014D90((SkinnedModel *)p);
    }

    if (D_800EC2A0_player.flags & PLAYER_FLAG_ROOT_MATRIX) {
        Matrix_Copy_80015F44((void *)D_800EC2A0_player.boneMats, &D_800EC2A0_player.rootMat);
    } else {
        switch (D_800EC2A0_player.state) {
        case PLAYER_STATE_SWIM_STILL:
        case PLAYER_STATE_SWIM:
        case PLAYER_STATE_SWIM_HURT:
            Matrix_FromDirYAxis_80014AA4((s32 *)&D_800EC2A0_player.swimDir, (s32 *)&D_800EC2A0_player.yAxis, D_800EC2A0_player.boneMats, 1);
            break;
        default:
            Matrix_FromDirYAxis_80014AA4((s32 *)&D_800EC2A0_player.dir, (s32 *)&D_800EC2A0_player.yAxis, D_800EC2A0_player.boneMats, 0);
            break;
        }
    }

    q = &D_800EC2A0_player;
    if (q->squashTimer > 0) {
        squash(q);
    }

    if (D_800E69C2_camLookMode == 1) {
        D_800F4BF0_boneAngles[3].vy -= D_800E53E0_pad.stick.b[2] * 4;
        D_800F4BF0_boneAngles[3].vz -= D_800E53E0_pad.stick.b[3] * 4;
    }

    Model_BuildBoneMats_80015524((SkinnedModel *)q, D_800EC410_game.playerMode == PLAYER_MODE_SEGMENT ? 7 : 3);
    Model_ProjectVerts_80016A80((SkinnedModel *)q);

    if ((q->area >> 12) == 1 && (D_800EC410_game.cameraArea >> 12) != 1) {
        x = (u16)q->posX;
        y = (u16)q->waterY;
        z = (u16)q->posZ;
        sc->waterPointX = x;
        sc->waterPointY = y;
        sc->waterPointZ = z;
        SetRotMatrix(&D_800E7980_viewMatrix);
        SetTransMatrix(&D_800E7980_viewMatrix);
        gte_ldv0(&sc->waterPointX);
        gte_rtps();
        gte_ReadSXY2(sxy);
        Model_WobbleBelowWater_8001F454((struct ScreenVert *)D_800E7DC0_projVerts, ((ModelHead *)D_800EC2A0_player.model)->vertCount, sxy >> 16);
    }

    w = &D_800EC2A0_player;
    if (w->envMapDraw != 0) {
        shadow(w, sc);
    } else if (D_800E6990_cameraCtl.lookMode != CAMERA_LOOK_ON && D_800E6990_cameraCtl.slingshotAim != 1) {
        if (D_800F4E8E_playerBlink <= 0 || !(D_800F4E8E_playerBlink & 1)) {
            Light_SetMode_80015D78(2, w->colour[0] << 4, w->colour[1] << 4, w->colour[2] << 4);

            if (*(s32 *)w->colour != *(s32 *)w->colourTarget) {
                w->colour[0] = Math_StepToward_800463C4(w->colour[0], w->colourTarget[0], 4);
                w->colour[1] = Math_StepToward_800463C4(w->colour[1], w->colourTarget[1], 4);
                w->colour[2] = Math_StepToward_800463C4(w->colour[2], w->colourTarget[2], 4);
            }

            Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)w);
            Light_SetMode_80015D78(3, 0, 0, 0);
        }
    }

    if (D_800E6990_cameraCtl.lookMode == CAMERA_LOOK_ON) {
        if (D_800EC392_heldGadget == GADGET_DASH_HOOP && D_800F51E0_gadgets.u.dashHoop.dashing == 1) {
            D_800F51E0_gadgets.u.dashHoop.dashing = 0;
            D_800F51E0_gadgets.u.dashHoop.charge = 0;
            Gadget_StopSounds_8007A1E0(GADGET_DASH_HOOP);
        }
    } else if (Player_IsSwimming_80068BDC() != 0) {
        Model_ProjectRigid_800161E0(&D_800EC1A0_waterNetModel, &D_800E9F00_gadgetBoneMat, D_800E7DC0_projVerts);
        Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)&D_800EC1A0_waterNetModel);

        if (D_800E6990_cameraCtl.lookMode != CAMERA_LOOK_ON && (D_800E53E0_pad.held & D_800E53E0_pad.changed & PAD_R3) &&
            D_800EC388_playerCookies > 0 && D_800F52A0_swimShotTimer == 0) {
            WaterNet_ShotStart_8007C678();
        }

        if (D_800F52A0_swimShotTimer > 0) {
            WaterNet_ShotUpdate_8007C72C();
        }

        Player_SwimSound_80068C20();
    } else {
        r = &D_800F5290_swim;
        if (r->voice != -1) {
            Sound_StopSE_80088144(r->voiceSe, r->voice);
            r->voice = -1;
            r->voiceSe = -1;
        }

        switch (D_800EC392_heldGadget) {
        default:
            e = &D_800EC120_gadgetModels[D_800EC392_heldGadget];
            Model_ProjectRigid_800161E0(e, &D_800E9D20_boneMats[e->model->bone], D_800E7DC0_projVerts);
            Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts, (BoundModel *)e);
            break;
        case GADGET_DASH_HOOP:
            DashHoop_Update_800987C0();
            break;
        case GADGET_SLINGSHOT:
            Slingshot_UpdateGadget_8009AE40();
            break;
        case GADGET_TIME_NET:
            TimeNet_Draw_800990CC();
            break;
        case GADGET_STUN_CLUB:
            StunClub_Update_8009A8E0();
            break;
        case GADGET_RC_CAR:
            RCCar_DrawRemote_80099D24();
            break;
        case GADGET_MAGIC_PUNCH:
            MagicPunch_Update_8007A574();
            break;
        case GADGET_PROPELLER:
            Propeller_Update_8009B2A0();
            break;
        case GADGET_RADAR:
            Radar_UpdateGadget_80099E50();
            break;
        case 9:
            break;
        }
    }

    EmptyStub_8005E030(1, 0xFFFFFF);

    u = &D_800EC2A0_player;
    sc->shadowX = u->rootTrans[0];
    sc->shadowY = u->rootTrans[1];
    sc->shadowZ = u->rootTrans[2];

    if ((u16)(u->state - 0xE) < 2) {
        sc->shadowX -= u->dir.vx >> 8;
        sc->shadowZ -= u->dir.vz >> 8;
    }

    if (D_800E6990_cameraCtl.lookMode != CAMERA_LOOK_ON && D_800E6990_cameraCtl.slingshotAim != 1 && u->notInPit != 0) {
        Shadow_Draw_8001F624(&sc->shadowX, u->groundY, 0x54, *(s32 *)&u->slopeX);
    }
}

void Player_TryLedgeGrab_80063F24(void) {
    #ifdef APE_NATIVE
    ScratchSurface *sp = (ScratchSurface *)((uintptr_t)psx_scratchpad + 0x3F0);
    #else
    ScratchSurface *sp = (ScratchSurface *)0x1F8003F0;
    #endif
    SVECTOR dir;
    Box box;
    SVECTOR hit;
    s32 h;
    u16 id;

    if (D_800EC2A0_player.cookies <= 0) {
        return;
    }

    if ((D_800EC2A0_player.contact >> 28) == CONTACT_NET) {
        return;
    }

    switch (D_800EC410_game.playerMode) {
    case PLAYER_MODE_TANK:
    case PLAYER_MODE_BOAT:
    case PLAYER_MODE_CLIMB:
    case PLAYER_MODE_SEGMENT:
        return;
    }

    dir.vy = 0;

    if (D_800EC300_playerDir > 0x800) {
        dir.vx = 1;
    } else if (D_800EC300_playerDir < -0x800) {
        dir.vx = -1;
    } else {
        dir.vx = 0;
    }

    if (D_800EC304_playerDirZ > 0x800) {
        dir.vz = 1;
    } else if (D_800EC304_playerDirZ < -0x800) {
        dir.vz = -1;
    } else {
        dir.vz = 0;
    }

    VectorNormalSS(&dir, &dir);

    if (D_800EC2A0_player.moveY <= 0) {
        return;
    }

    if (D_800EC2A0_player.posY >= Ground_GetHeight_80043420(D_800EC2A0_player.posX, D_800EC2A0_player.posY, D_800EC2A0_player.posZ)) {
        return;
    }

    if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_SWIM) {
        return;
    }

    D_800EC410_game.queryMode = GAME_QUERY_PROBE;
    h = Ground_HeightAt_800433D0(D_800EC2A0_player.posX + dir.vx / 32, D_800EC2A0_player.posY - 0x100,
                      D_800EC2A0_player.posZ + dir.vz / 32, (struct GroundSlope *)&D_800EC2A0_player.slopeX);
    box.x = D_800EC2A0_player.posX + dir.vx / 32;
    box.y = D_800EC2A0_player.posY - 0x100;
    box.z = D_800EC2A0_player.posZ + dir.vz / 32;
    box.w = D_800EC2A0_player.radius;
    box.h = D_800EC2A0_player.height;
    if (D_800EC2A0_player.posY - h < 0x81 || D_800EC2A0_player.posY - h >= 0x100) {
        return;
    }

    if (*(s32 *)&D_800EC2A0_player.slopeX != 0) {
        return;
    }

    if (sp->source < 0) {
        return;
    }

    if (sp->colFlags & 0x4000) {
        return;
    }

    id = sp->shape & 0xFF;
    if (id == 0x24) {
        return;
    }

    if (id == 0x25) {
        return;
    }

    if (id == 0x53) {
        return;
    }

    if (id == 0x54) {
        return;
    }

    if ((sp->kind & 0xFF) == 0xA) {
        return;
    }

    if (Collision_QuerySurface_80078CFC(0, (s32 *)&box, (s16 *)&hit) >= 0) {
        return;
    }

    D_800EC2A0_player.posX += dir.vx / 32;
    D_800EC2A0_player.posZ += dir.vz / 32;
    D_800EC2A0_player.posY = h;
    D_800EC2A0_player.moveX = 0;
    D_800EC2A0_player.moveY = 0;
    D_800EC2A0_player.moveZ = 0;
    Player_SetState_80064268(PLAYER_STATE_LEDGE_HANG);
    D_800EC2A0_player.dir = dir;
}

// ---- State machine -------------------------------------------------------

// Switches Spike to state `newState`: animSpeed 0x1000, animFrac 0, animFrame = the state's start frame,
// animData and stateFlags from the tables. Only some changes (to 0 before the old animation ended, into
// 0x24 from most states, 0x46 <-> 0x47) start the 5-frame blend from the current pose; others clear blendTimer, except 0x24 -> 0x24, which leaves it.
// States below 0x80 come from the common table D_800F4EA4_playerStateTable, 0x80 and above from
// the held gadget's own table (D_800F4EA0_playerAnimSets[gadget + 1]); sets 0-9 are loaded from
// the player data at 0x80103000 by Player_Init_8003274C, set 10 (gadget 9, idle animation mode 10) by Player_SetIdleAnim_80032AFC.
void Player_SetState_80064268(s32 newState) {
    PlayerScratch *sp = &D_1F800000_scratchpad;
    PlayerAnimState *p;
    s32 state;
    u32 temp;

    D_800EC2A0_player.animSpeed = 0x1000;
    D_800EC2A0_player.animFrac = 0;

    if (D_800EC2A0_player.state < 0x80) {
        p = D_800F4EA4_playerStateTable;
    } else {
        p = D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].states;
    }

    sp->states = (Anim *)p;

    if ((newState == PLAYER_STATE_IDLE && D_800EC2A0_player.state != PLAYER_STATE_IDLE &&
         D_800EC2A0_player.animFrame != p[D_800EC2A0_player.state & 0x7F].end + 1) ||
        (newState == PLAYER_STATE_FALL && (state = D_800EC2FE_playerState) != newState && state != PLAYER_STATE_LEDGE_HANG && state != 0x8D) ||
        (D_800EC2FE_playerState == PLAYER_STATE_SWIM_STILL && newState == PLAYER_STATE_SWIM) ||
        (D_800EC2FE_playerState == PLAYER_STATE_SWIM && newState == PLAYER_STATE_SWIM_STILL)) {
        D_800EC2A0_player.blendTimer = 5;
        // Called through a cast where the bytes need it: it passes Player * where the function takes void **; it passes s32 where the function takes int; it reads the int * return value as s32.
#ifdef APE_NATIVE
        D_800EC2A0_player.blendPose = ((uintptr_t (*)(Player *, s32))Anim_FramePtr_80015260)(&D_800EC2A0_player, D_800EC2A0_player.animFrame);
#else
        D_800EC2A0_player.blendPose = ((s32 (*)(Player *, s32))Anim_FramePtr_80015260)(&D_800EC2A0_player, D_800EC2A0_player.animFrame);
#endif
    } else if (newState != PLAYER_STATE_FALL || D_800EC2FE_playerState != newState) {
        D_800EC32C_playerBlendTimer = 0;
    }

    if (newState < 0x80) {
        sp->states = (Anim *)D_800F4EA4_playerStateTable;
    } else {
        sp->states = (Anim *)(D_800F4EA0_playerAnimSets[D_800EC392_heldGadget + 1].states);
    }

    D_800EC2A0_player.state = newState;
    D_800EC2A0_player.animFrame = sp->states[newState % 0x80].start;

    if (newState < 0x80) {
        D_800EC2A0_player.animData = D_800F4EA0_playerAnimSets[0].frames;
    } else {
        D_800EC2A0_player.animData = D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].frames;
    }

    temp = sp->states[D_800EC2A0_player.state & 0x7F].flags.w;
    D_800EC2A0_player.stateFlags = ((temp >> 24) & 0xF) | ((temp >> 28) << 4);
}

// Per-state script interpreter for Spike: its opcodes include 4 (call from
// D_800B035C_playerScriptCallbacks) and 5 (run a player action from D_800B048C_playerActions).
void Player_RunStateScript_800644B4(Anim *tbl, u8 *script) {
    SVECTOR sv;
    Player *pl;
#ifdef APE_NATIVE
    Game *g;
#else
    GameHi *g;
#endif
    Gadgets *cam;
    MATRIX *m;
    MATRIX *m3;
    s32 (**tb)(void);
    u8 *p;
    s32 off;
    ScriptHitSphere *q;
    CollisionShape *o;
    CollisionShape *o3;
    CollisionShape *o7;
    ScriptHitSphere *q3;
    ScriptHitSphere *q6;
    s32 s;
    s32 id;
    signed long long matrixBase;

    pl = &D_800EC2A0_player;
    tb = D_800B035C_playerScriptCallbacks;
    m = D_800F47F0_poseMats;
    g = &D_800F4410_gameHi;
    cam = &D_800F51E0_gadgets;
    //  Keep the address addition wide: GCC 2.8.1 then rematerializes the
    // high half and uses addiu for D_800F47F0_poseMats in case 3.
    matrixBase = 0x800F0000LL;
    p = script;
    off = SCRIPT_HEAD_SIZE; // the entry's data
    // goto loop, not while: a real loop goes through loop.c and changes the register
    // allocation -- needed for the byte match
loop:
    if (p[0] != 0xFF) {
        id = p[0];
        if (id == pl->state && p[1] + tbl[id % 128].start == pl->animFrame && pl->animFrac == 0) {
            switch (p[2]) {
            case 1:
                Sound_PlaySE_800878D0(p[3]);
                break;
            case 8:
                Player_PlaySE_800689CC(p[3]);
                break;
            case 2:
                o = Collision_AllocShape_80072280();
                if (o != 0) {
                    q = (ScriptHitSphere *)(script + off);
                    sv.vx = q->x * 8;
                    sv.vy = q->y * 8;
                    sv.vz = q->z * 8;
                    ApplyMatrixSV(m, &sv, &sv);
                    o->x = pl->posX + sv.vx;
                    o->y = pl->posY + sv.vy;
                    o->z = pl->posZ + sv.vz;
                    o->radius = q->radius * 8;
                    s = rsin(q->yaw << 4);
                    sv.vx = s * rcos(q->pitch << 4) / 4096;
                    sv.vy = rsin(q->pitch << 4);
                    sv.vz = -rcos(q->yaw << 4) * rcos(q->pitch << 4) / 4096;
                    ApplyMatrixSV(m, &sv, &o->dir);
                    o->attack = q->unk8;
                    o->flags = q->flags;
                    Collision_Set_80071EA4(6, o, (CollisionOwner *)pl);
                }
                break;
            case 3:
                if (g->inputLock != INPUT_LOCKED && pl->cookies > 0) {
                    o3 = Collision_AllocShape_80072280();
                    if (o3 != 0) {
                        q3 = (ScriptHitSphere *)(script + off);
                        o3->dir = pl->dir;
                        m3 = (MATRIX *)(matrixBase + 0x47F0);
                        sv.vx = q3->x * 8;
                        sv.vy = q3->y * 8;
                        sv.vz = q3->z * 8;
                        ApplyMatrixSV(m3, &sv, &sv);
                        o3->x = pl->posX + sv.vx;
                        o3->y = pl->posY + sv.vy;
                        o3->z = pl->posZ + sv.vz;
                        o3->radius = q3->radius * 8;
                        Collision_Set_80071EA4(COLLISION_NET, o3, (CollisionOwner *)pl);
                        o3->attack = 0x100;
                        o3->flags = 0;
                    }
                }
                break;
            case 7:
                if (g->inputLock != INPUT_LOCKED && pl->cookies > 0) {
                    o7 = Collision_AllocShape_80072280();
                    if (o7 != 0) {
                        o7->dir = pl->dir;
                        o7->x = cam->netPos.vx;
                        o7->y = cam->netPos.vy;
                        o7->z = cam->netPos.vz;
                        o7->radius = ((ScriptHitSphere *)(script + off))->radius * 8;
                        Collision_Set_80071EA4(COLLISION_NET, o7, (CollisionOwner *)pl);
                        o7->attack = 0x100;
                        o7->flags = 0;
                    }
                }
                break;
            case 4:
#ifdef APE_NATIVE
                if (tb[p[3]])
#endif
                tb[p[3]]();
                break;
            case 5:
#ifdef APE_NATIVE
                if (D_800B048C_playerActions[p[3]])
#endif
                D_800B048C_playerActions[p[3]]();
                break;
            case 6:
                q6 = (ScriptHitSphere *)(script + off);
                s = rsin(q6->yaw << 4);
                sv.vx = s * rcos(q6->pitch << 4) / 4096;
                sv.vy = rsin(q6->pitch << 4);
                sv.vz = -rcos(q6->yaw << 4) * rcos(q6->pitch << 4) / 4096;
                Gadget_SpawnHitSpheres_8007C4C8(PTOI(s32, &sv), q6->radius * 8, q6->unk8, q6->flags);
                break;
            }
        }

        // to the next entry: its 4-byte head, plus a ScriptHitSphere for kinds 2 and 6, or just the
        // sphere's x, y, z and radius for kinds 3 and 7
        switch (p[2]) {
        case 2:
        case 6:
            p += SCRIPT_HEAD_SIZE + sizeof(ScriptHitSphere);
            off += SCRIPT_HEAD_SIZE + sizeof(ScriptHitSphere);
            break;
        case 3:
        case 7:
            p += SCRIPT_HEAD_SIZE + offsetof(ScriptHitSphere, yaw);
            off += SCRIPT_HEAD_SIZE + offsetof(ScriptHitSphere, yaw);
            break;
        default:
            p += SCRIPT_HEAD_SIZE;
            off += SCRIPT_HEAD_SIZE;
            break;
        }

        goto loop;
    }
}

// Spike's state machine step. `list` holds {state, cond, next, action} entries
// sorted by state; for the current state (D_800EC2FE_playerState) the first
// entry whose condition D_800B0378_playerConditions[cond]() holds (a negative
// cond means "does not hold") switches to `next` via Player_SetState and runs
// D_800B048C_playerActions[action]().
void Player_CheckTransitions_80064A38(PlayerTransition *list) {
    s32 i;
    PlayerTransition *e;
    s32 cur;

    i = 0;
    cur = D_800EC2FE_playerState;
#ifdef APE_NATIVE
    if (!list) return;
#endif
    while (1) {
        e = (PlayerTransition *)(i * 4 + PTOI(s32, list));
        if (cur < e->id)
            return;

        if (e->id != cur) {
    next:
            i++;
            continue;
        }

        if (e->cond > 0) {
#ifdef APE_NATIVE
            if (!D_800B0378_playerConditions[e->cond] || D_800B0378_playerConditions[e->cond]() == 0)
#else
            if (D_800B0378_playerConditions[e->cond]() == 0)
#endif
                goto next;
        } else {
#ifdef APE_NATIVE
            if (D_800B0378_playerConditions[-e->cond] && D_800B0378_playerConditions[-e->cond]() != 0)
#else
            if (D_800B0378_playerConditions[-e->cond]() != 0)
#endif
                goto next;
        }
        Player_SetState_80064268(e->arg);

        if (e->action != 0) {
            // do/while(0): raises the action table's loop weight so it gets s4 and list s5; needed for the byte match
#ifdef APE_NATIVE
            if (D_800B048C_playerActions[e->action])
#endif
            do { D_800B048C_playerActions[e->action](); } while (0);
        }

        return;
    }
}

// ---- Transition conditions -----------------------------------------------

int PlayerCond_Never_80064B50(void) {
    return 0;
}

// Player condition 25: R1 or R2 held (held buttons at scratchpad 0x1F800054, mask 0xA).
int PlayerCond_JumpHeld_80064B58(void)
{
    int temp;
    
    temp = D_1F800000_scratchpad.held;
    return temp & (PAD_R2 | PAD_R1);
}

// Player condition 26: R1 or R2 newly pressed. Idle (0) goes to jump take-off
// (8) with PlayerAct_Jump on it (seen in game).
s32 PlayerCond_JumpPressed_80064B68(void) {
    #ifdef APE_NATIVE
    u32 *p = (u32 *)(uintptr_t)psx_scratchpad;
    #else
    u32 *p = (u32 *)0x1F800000;
    #endif
    return (p[0x16] & p[0x15]) & 0xA;
}

s32 PlayerCond_FlickForward_80064B84(void) {
    s32 i;
    s32 t;
    s32 index;

    if (D_1F800000_scratchpad.padMasked!= 0) {
        return 0;
    }

    index = D_800E53E0_pad.head;

    for (i = 0; i < 10; i++) {
        t = i - 40;
        if (D_800E53E0_pad.rightGesture[(index - t) % 40] == 2) {
            return 1;
        }
    }

    return 0;
}

s32 PlayerCond_FlickBack_80064C1C(void) {
    s32 i;
    s32 t;
    s32 index;

    index = D_800E53E0_pad.head;

    for (i = 0; i < 10; i++) {
        t = i - 40;
        if (D_800E53E0_pad.rightGesture[(index - t) % 40] == 0x40) {
            return 1;
        }
    }
}

s32 PlayerCond_RightPulledBack_80064C9C(void) {
    s32 ret;

    ret = 0;

    if ((s16) D_1F800000_scratchpad.rightFwd < -0xB50) {
        ret = (D_1F800000_scratchpad.rightMag < 0x6F) ^ 1;
    }

    return ret;
}

// Player condition 56: D_800F5224_clubSpinHold (set to 5 by action 18) nonzero, right stick spinning (class & 0x30), or rightFwd < 0xB50. The Stun Club spin states 0x8A/0x8B end (-> 0x8C/0x8D) on its negation.
s32 PlayerCond_ClubSpinContinue_80064CD4(void) {
    s32 ret;
    PlayerScratch *p;

    ret = 0;
    p = &D_1F800000_scratchpad;
    if ((D_800F5224_clubSpinHold != 0) || (p->rightState & 0x30) || ((s16)p->rightFwd < 0xB50)) {
        ret = 1;
    }

    return ret;
}

// Player condition 57: facing (dir) within about 30 degrees of targetDir (dot >= 0xDDC). Not used by the shared or gadget transition lists.
s32 PlayerCond_FacingTarget_80064D28(void) {
    s32 dot;

    dot = ((D_800EC2A0_player.dir.vx * D_800EC2A0_player.targetDir.vx) + (D_800EC2A0_player.dir.vz * D_800EC2A0_player.targetDir.vz)) / 4096;
    return dot >= 0xDDC;
}

s32 PlayerCond_RightHeldSideNeg_80064D78(void) {
    PlayerScratch *p = &D_1F800000_scratchpad;
    s32 ret = 0;

    if (p->rightMag != 0) {
        ret = (s16)p->rightSide < -0xDDB;
    }

    return ret;
}

s32 PlayerCond_RightHeldSidePos_80064DAC(void) {
    PlayerScratch *p = &D_1F800000_scratchpad;
    s32 ret = 0;

    if (p->rightMag != 0) {
        ret = (s16)p->rightSide > 0xDDB;
    }

    return ret;
}

s32 PlayerCond_RightHeldForward_80064DDC(void) {
    PlayerScratch *p = &D_1F800000_scratchpad;
    s32 ret = 0;

    if (p->rightMag != 0) {
        ret = (s16)p->rightFwd > 0xDDB;
    }

    return ret;
}

s32 PlayerCond_RightHeldBack_80064E0C(void) {
    s32 ret;
    s16 v;

    ret = 0;

    if (D_1F800000_scratchpad.rightMag != 0) {
        v = D_1F800000_scratchpad.rightFwd;
        ret = v < -0xDDB;
    }

    return ret;
}

s32 PlayerCond_PushTimerDone_80064E40(void) {
    u16 timer;

    timer = D_800EC2A0_player.pushDir.pad - 1;
    D_800EC2A0_player.pushDir.pad = timer;
    return (timer << 0x10) == 0;
}

// Player condition 61: the ground dir/32 behind Spike (0x80 units for a 0x1000 facing) is less than 0x100 below his feet. Ledge hang 0xE -> 0xF on it.
s32 PlayerCond_GroundBehind_80064E64(void) {
    s16 result;
    result = Ground_GetHeight_80043420(D_800EC2A0_player.posX - (((u16)D_800EC2A0_player.dir.vx << 16) >> 21), D_800EC2A0_player.posY, D_800EC2A0_player.posZ - (((u16)D_800EC2A0_player.dir.vz << 16) >> 21));
    return result < (D_800EC2A0_player.posY + 0x100);
}

s32 PlayerCond_RightSpinOrShake_80064ECC(void) {
    PlayerScratch *regs;
    s32 ret;

    regs = &D_1F800000_scratchpad;
    ret = 0;

    if ((regs->rightState & 0x30) || (s16)regs->rightTravel >= 0x321) {
        ret = 1;
    }

    return ret;
}

s32 PlayerCond_AnimDoneRandom_80064F0C(void) {
    s32 ret;
    u16 val;

    val = (D_800AE9D0_rand1 * 5) + 1;
    D_800AE9D0_rand1 = val;
    ret = 0;

    if ((val >> 8) & 1) {
        ret = PlayerCond_AnimDone_80065BCC() != 0;
    }

    return ret;
}

int PlayerCond_NoMoveInput_80064F58(void)
{
    PlayerScratch *scratch = &D_1F800000_scratchpad;
    unsigned int result = 0;
    unsigned int flags;

    if (scratch->leftState == PAD_LEFT_IDLE) {
        flags = scratch->held;
        flags &= 0x20A;
        result = flags < 1;
    }

    return result;
}

s32 PlayerCond_StickForward_80064F88(void) {
    u16 temp;
    s32 ret;

    temp = D_1F800000_scratchpad.leftFwd;
    ret = 0;

    if ((s16) temp >= 0xB51) {
        ret = D_1F800000_scratchpad.leftState > 0;
    }

    return ret;
}

s32 PlayerCond_StickBack_80064FBC(void) {
    s32 ret;

    ret = 0;

    if ((s16) D_1F800000_scratchpad.leftFwd < -0xB50) {
        ret = D_1F800000_scratchpad.leftState != PAD_LEFT_IDLE;
    }

    return ret;
}

s32 PlayerCond_FlickSideNeg_80064FF0(void) {
    s32 i;
    s32 j;

    if (D_1F800000_scratchpad.padMasked!= 0) {
        return 0;
    }

    for (i = 0; i < 10; i++) {
        j = i - 40;
        if (D_800E53E0_pad.rightGesture[(D_800E53E0_pad.head - j) % 40] == 4) {
            return 1;
        }
    }

    return 0;
}

s32 PlayerCond_FlickSidePos_8006507C(void) {
    s32 i;
    s32 t;

    if (D_1F800000_scratchpad.padMasked!= 0) {
        return 0;
    }

    for (i = 0; i < 10; i++) {
        t = i - 40;
        if (D_800E53E0_pad.rightGesture[(D_800E53E0_pad.head - t) % 40] == 8) {
            return 1;
        }
    }

    return 0;
}

s32 PlayerCond_R3Held_80065108(void) {
    PlayerScratch *p;
    u32 ret;

    p = &D_1F800000_scratchpad;
    ret = 0;

    if (p->rightState == PAD_RIGHT_IDLE) {
        ret = ret < (p->held & PAD_R3);
    }

    return ret;
}

short PlayerCond_RightSpinning_80065138(void)
{
    #ifdef APE_NATIVE
    return D_1F800000_scratchpad.rightState & 0x30;
    #else
    return (*(unsigned short *)0x1F80005E) & 0x30;
    #endif
}

s32 PlayerCond_RightSpinFast_80065148(void) {
    PlayerScratch *p;
    s32 ret;
    s32 val;

    ret = 0;
    p = &D_1F800000_scratchpad;
    if (p->rightState & 0x30) {
        val = (s16)p->rightSpin;
        if (val < 0) {
            val = -val;
        }

        ret = (val < 0x15) ^ 1;
    }

    return ret;
}

s32 PlayerCond_NetFlickForward_8006518C(void) {
    s32 ret;
    PlayerScratch *p;

    ret = 0;
    p = &D_1F800000_scratchpad;
    if ((s16)p->rightFwd >= 0xB51) {
        if (p->rightState & 0xC) {
            ret = (D_800EC392_heldGadget == GADGET_TIME_NET);
        }
    }

    return ret;
}

s32 PlayerCond_SlingshotPullBack_800651D8(void) {
    s32 ret;

    ret = 0;

    if (((s16)D_1F800000_scratchpad.rightFwd < -0xB50) && (D_1F800000_scratchpad.rightMag >= 0x6FU)) {
        ret = D_800EC392_heldGadget == GADGET_SLINGSHOT;
    }

    return ret;
}

int PlayerCond_RightSpinPos_80065224(void) {
    #ifdef APE_NATIVE
    int bit = D_1F800000_scratchpad.rightState & 0x10;
    #else
    int bit = (*(unsigned short*)0x1F80005E) & 0x10;
    #endif
    return bit;
}

short PlayerCond_RightSpinNeg_80065234(void)
{
    #ifdef APE_NATIVE
    return D_1F800000_scratchpad.rightState & 0x20;
    #else
    return (*(unsigned short *)0x1F80005E) & 0x20;
    #endif
}

short PlayerCond_RightStickNeutral_80065244(void)
{
    #ifdef APE_NATIVE
    return D_1F800000_scratchpad.rightState < 1;
    #else
    return (*(unsigned short *)0x1F80005E) < 1;
    #endif
}

short PlayerCond_RightFlickSlow_80065254(void)
{
    #ifdef APE_NATIVE
    return D_1F800000_scratchpad.rightFlick & 0x4;
    #else
    return (*(unsigned short *)0x1F800062) & 0x4;
    #endif
}

short PlayerCond_RightFlickFast_80065264(void)
{
    #ifdef APE_NATIVE
    return D_1F800000_scratchpad.rightFlick & 0x8;
    #else
    return (*(unsigned short *)0x1F800062) & 0x8;
    #endif
}

// Player condition 11: L3 (0x200) held while the stick class (scratchpad +0x5C) is 0. The shared
// list uses it from standing (0 -> 0x10, take cover), under cover (0x11 leaves to 0x12 when it
// fails, 0x12 -> 0x10 when it holds) and in the air (-> 0x15, hip drop; also the Propeller's 0x84);
// never from the swim states. The game's help text gives
// L3 all three uses: take cover (PAL .bin 0x29F457), Hip Drop Attack (0x2BC92D) and, in water,
// dive (0x29FD7B).
int PlayerCond_L3Held_80065274(void)
{
    PlayerScratch *scratch = &D_1F800000_scratchpad;
    unsigned int result = 0;

    if (scratch->leftState == PAD_LEFT_IDLE) {
        result = result < (scratch->held & PAD_L3);
    }

    return result;
}

// Player condition 12: stick class (scratchpad 0x1F80005C) is 0, stick
// neutral. In the loaded player transition table (set 0, read from RAM) state 5 -> 0 uses it.
short PlayerCond_StickNeutral_800652A4(void)
{
    #ifdef APE_NATIVE
    return D_1F800000_scratchpad.leftState < 1;
    #else
    return (*(unsigned short *)0x1F80005C) < 1;
    #endif
}

// Player condition 55: stick class (0x1F80005C) bit 2, a light tilt. Idle (0)
// goes to state 2 on it (and the Dash Hoop's 0x8C).
int PlayerCond_StickSlight_800652B4(void) {
    return D_1F800000_scratchpad.leftState& 2;
}

// Player condition 13: stick class bit 4, a medium tilt (0 -> 3, 1 -> 4, 2 -> 3; Dash Hoop 0x8C -> 3).
short PlayerCond_StickMid_800652C4(void)
{
    #ifdef APE_NATIVE
    return D_1F800000_scratchpad.leftState & 0x4;
    #else
    return (*(unsigned short *)0x1F80005C) & 0x4;
    #endif
}

// Player condition 14: stick class bit 8, stick pushed fully. Idle (0) starts
// running (5) on it (seen in game).
short PlayerCond_StickFull_800652D4(void)
{
    #ifdef APE_NATIVE
    return D_1F800000_scratchpad.leftState & 0x8;
    #else
    return (*(unsigned short *)0x1F80005C) & 0x8;
    #endif
}

// Player condition 15: left stick magnitude (scratchpad 0x1F800064, leftMag) >= 125. Used by state 3 -> 5 and 4 -> 7 in the loaded player transition table (set 0, read from RAM).
int PlayerCond_StickHard_800652E4(void) {
    return !(D_1F800000_scratchpad.leftMag< 0x7D);
}

int PlayerCond_RightStickHard_800652FC(void) {
    return D_1F800000_scratchpad.rightMag>= 0x7D;
}

// Player condition 17: left stick magnitude (scratchpad 0x1F800064, leftMag) 1..123. Used by state 5 -> 3 and 7 -> 4 in the loaded player transition table (set 0, read from RAM).
int PlayerCond_StickPartial_80065314(void) {
    return ((unsigned int)(D_1F800000_scratchpad.leftMag- 1)) < 0x7B;
}

int PlayerCond_RightStickPartial_8006532C(void) {
    return ((unsigned int)(D_1F800000_scratchpad.rightMag- 1)) < 0x7B;
}

// Player condition 19: on the ground: floor height (player +0x12C) <= y (+0x28)
// and not in a pit (notInPit, +0x136). Airborne (9) lands to idle (0) on it.
s32 PlayerCond_OnGround_80065344(void) {
    s32 ret;

    ret = 0;

    if (D_800EC2A0_player.groundY <= D_800EC2A0_player.posY) {
        ret = D_800EC2A0_player.notInPit != 0;
    }

    return ret;
}

// Player condition 20: not in a pit (notInPit) and the ground height one velY step ahead is above posY + (velY / 4096) * 3 (divided first, then multiplied). Not used by the player-data lists seen in play: no call or table read over ground, air, swim, tank and RC car play (seen in game).
s32 PlayerCond_GroundWithin3VelSteps_80065378(void) {
    s32 ret;
    s16 groundY;

    ret = 0;

    if (D_800EC2A0_player.notInPit != 0) {
        groundY = Ground_GetHeight_80043420(D_800EC2A0_player.posX, D_800EC2A0_player.posY + D_800EC2A0_player.velY / 4096, D_800EC2A0_player.posZ);
        if (groundY < D_800EC2A0_player.posY + (D_800EC2A0_player.velY / 4096) * 3) {
            ret = 1;
        }
    }

    return ret;
}

// Player condition 21: touching a contact of kind 0xA (sub-kinds 3 and 9 excluded) while moveDiff (scratch 0x1F800000: moveX/Z - prevVelX/Z, normalised) points within about 30 degrees of straight against the facing (dot < -0xDDB000). Walk/run states 3/4/5/7 -> 0x26 with action 10.
s32 PlayerCond_PushingObject_80065420(void) {
    PlayerScratch *sp;
    u32 val;

    sp = &D_1F800000_scratchpad;
    val = D_800EC2A0_player.contact;
    return ((val >> 28) == 0xA) && ((val & 0xF000) != 0x3000) &&
           ((val & 0xF000) != 0x9000) &&
           (((sp->moveDiff.vx * D_800EC2A0_player.dir.vx) +
             (sp->moveDiff.vz * D_800EC2A0_player.dir.vz)) < (s32)0xFF225000);
}

// Player condition 22: contact byte 3 (D_800EC2F3_playerContactByte3 = player +0x53) low nibble == 8. State 0x27 -> 0x28 on it, 0x28 -> 0 and 0x2A -> 0 on its negation.
int PlayerCond_ContactBits24Is8_8006549C(void) {
    return ((D_800EC2F3_playerContactByte3 & 0xF) ^ 0x8) < 1;
}

// Player condition 23: contact byte 3 low nibble != 8. State 0x27 -> 0x29.
int PlayerCond_ContactBits24Not8_800654B8(void) {
    return ((D_800EC2F3_playerContactByte3 & 0xF) ^ 0x8) != 0;
}

// Player condition 24: the floor (player +0x12C) is more than 0x40 below Spike and
// moveY +0x34 >= 0x11; ground states 0-5, 7 and 0x2C (and the Dash Hoop dash 0x8D) go to the falling state 0x24 on it.
s32 PlayerCond_Falling_800654D4(void) {
    s32 ret;

    ret = 0;

    if ((D_800EC2A0_player.posY + 0x40) < D_800EC2A0_player.groundY) {
        ret = (D_800EC2A0_player.moveY < 0x11) ^ 1;
    }

    return ret;
}

s32 PlayerCond_RightTurnPos_8006550C(void) {
    s32 i;
    s32 j;

    if (D_1F800000_scratchpad.padMasked!= 0) {
        return 0;
    }

    for (i = 0; i < 10; i++) {
        j = i - 40;
        if (D_800E53E0_pad.rightGesture[(D_800E53E0_pad.head - j) % 40] == 0x10) {
            return 1;
        }
    }

    return 0;
}

s32 PlayerCond_RightTurnNeg_80065598(void) {
    s32 i;
    s32 j;

    if (D_1F800000_scratchpad.padMasked!= 0) {
        return 0;
    }

    for (i = 0; i < 10; i++) {
        j = i - 40;
        if (D_800E53E0_pad.rightGesture[(D_800E53E0_pad.head - j) % 40] == 0x20) {
            return 1;
        }
    }

    return 0;
}

// Player condition 51: when animFrame is the state's start frame + 1, the newest rightGesture is 0x10 (turning). No transition list uses it (RAM dump of the animation sets).
s32 PlayerCond_RightTurnPosAtStart_80065624(void) {
    u16 *ptr;

    #ifdef APE_NATIVE
    ptr = (u16 *)D_1F800000_scratchpad.states;
    #else
    ptr = *(u16 **)0x1F800048;
    #endif
    if (D_800EC2A0_player.animFrame == ptr[(D_800EC2A0_player.state & 0x7F) * 4] + 1) {
        if (D_800E53E0_pad.rightGesture[D_800E53E0_pad.head] == 0x10) {
            return 1;
        }
    }

    return 0;
}

// Player condition 52: when animFrame is the state's start frame + 1, the newest rightGesture is 0x20. No transition list uses it (RAM dump of the animation sets).
s32 PlayerCond_RightTurnNegAtStart_8006568C(void) {
    Anim *tbl;
    Pad *p;

    #ifdef APE_NATIVE
    tbl = D_1F800000_scratchpad.states;
    #else
    tbl = *(Anim **)0x1F800048;
    #endif
    if (D_800EC2A0_player.animFrame == tbl[D_800EC2A0_player.state & 0x7F].start + 1) {
        p = &D_800E53E0_pad;
        if (p->rightGesture[p->head] == 0x20) {
            return 1;
        }
    }

    return 0;
}

s32 PlayerCond_HoldsRadarPunchOrCar_800656F4(void) {
    switch (D_800EC392_heldGadget) {
    case GADGET_RADAR:
    case GADGET_MAGIC_PUNCH:
    case GADGET_RC_CAR:
        return 1;
    }

    return 0;
}

// Player condition 38: R1/R2 pressed again while |D_800EC2D4_playerMoveY| (player +0x34) < 0x26,
// near the top of a jump; it then calls Player_TwoStepJumpBurst. Airborne 9 / 0xA / 0xC / 0xD go to 0x35 (53) with action 19 on it; a
// second R1 at the apex did exactly that in game (9 -> 53 -> 54). The game's help text calls this
// the "2-step jump", done by pressing jump again in the air (PAL .bin 0x2A0733 / 0x2A075F).
s32 PlayerCond_TwoStepJumpPressed_8006573C(void) {
    s32 temp;

    if (((D_1F800000_scratchpad.held & D_1F800000_scratchpad.changed) & (PAD_R2 | PAD_R1)) != 0) {
        temp = D_800EC2D4_playerMoveY;
        if (temp < 0) {
            temp = -temp;
        }

        if (temp < 0x26) {
            Player_TwoStepJumpBurst_8006C5EC();
            return 1;
        }

        return 0;
    }

    return 0;
}

int PlayerCond_StickSidePos_800657A8(void) {
    #ifdef APE_NATIVE
    return (s16)D_1F800000_scratchpad.leftSide >= 0xB51;
    #else
    return *(short *)0x1F800076 >= 0xB51;
    #endif
}

int PlayerCond_StickSideNeg_800657C0(void) {
    #ifdef APE_NATIVE
    return (s16)D_1F800000_scratchpad.leftSide < -0xB50;
    #else
    return (*(short *)0x1F800076) < -0xB50;
    #endif
}

int PlayerCond_StickSide_800657D0(void) {
    return (unsigned int)(unsigned short)(D_1F800000_scratchpad.leftSide+ 0xB50) >= 0x16A1;
}

// Player condition 42: left stick neutral while moveX^2 + moveZ^2 > 0x400. No transition list uses it (RAM dump of the animation sets).
s32 PlayerCond_NeutralWhileMoving_800657F0(void) {
    s32 ret;

    ret = 0;

    if (D_1F800000_scratchpad.leftState == PAD_LEFT_IDLE) {
        s32 dist;

        dist = (D_800EC2A0_player.moveX * D_800EC2A0_player.moveX) + (D_800EC2A0_player.moveZ * D_800EC2A0_player.moveZ);
        ret = dist > 0x400;
    }

    return ret;
}

unsigned int PlayerCond_RightFlickAny_80065840(void) {
    return D_1F800000_scratchpad.rightFlick& 0xC;
}

s32 PlayerCond_EnterWater_80065850(void) {
    if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_SWIM ||
        (D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_DEATH)
        return 0;

    if ((D_800EC2A0_player.area >> 12) == 1 && !(D_800EC2A0_player.area & 15)) {
        Gadget_StopSounds_8007A1E0(D_800EC2A0_player.heldGadget);
        D_800F5290_swim.shotTimer = 0;
        D_800EC2A0_player.swimPitch = 0;
        D_800EC2A0_player.swimDir = D_800EC2A0_player.dir;
        Player_SplashIn_8006B8A8();
        D_800F5290_swim.voice = -1;
        D_800F5290_swim.voiceSe = -1;

        if (D_800E69D6_camSlingshotAim == 1)
            Camera_EndSlingshotAim_8004B530();

        if (D_800EC2A0_player.heldGadget == GADGET_RADAR)
            Radar_ResetGadget_80099E00();
        return 1;
    }

    return 0;
}

int PlayerCond_InWater_80065948(void) {
    return ((D_800EC3D8_playerArea >> 12) ^ 1) < 1;
}

s32 PlayerCond_StandInWater_80065964(void) {
    s32 ret;
    s32 x;
    s32 y;
    u16 flags;

    ret = 0;
    flags = D_800EC2A0_player.area;
    if (((flags >> 12) == 1) && (flags & 0xF)) {
        x = D_800EC2A0_player.slopeX;
        y = D_800EC2A0_player.slopeZ;

        if (x < 0) {
            x = -x;
        }

        if (y < 0) {
            y = -y;
        }

        x += y;
        if (x < 0x200) {
            ret = PlayerCond_OnGround_80065344() != 0;
        }
    }

    return ret;
}

// Player condition 47: contact kind 0xA with low byte 0x3B. Not used by the lists in the player data.
// Was PlayerCond_TouchingPole. Tests contact kind 0xA (set by Collision_PushOut with the obstacle's surface
// value) with surface 0x3B; against room 0x02's climbable trunk (shape 0x3B) the contact read 0xA0000000
// (surface 0), so 0x3B here is not that object (seen in game). Nothing calls it.
s32 PlayerCond_ContactSurface3B_800659E0(void) {
    s32 ret;
    u32 sub;

    ret = 0;

    if ((D_800EC2F0_playerContact >> 0x1C) == 0xA) {
        sub = D_800EC2F0_playerContact & 0xFF;
        sub = sub ^ 0x3B;
        ret = sub < 1;
    }

    return ret;
}

s32 PlayerCond_JumpOutOfWater_80065A0C(void) {
    if (((D_1F800000_scratchpad.changed & D_1F800000_scratchpad.held) & (PAD_R2 | PAD_R1)) != 0) {
        if ((D_1F800000_scratchpad.held & PAD_L3) == 0) {
            if ((D_800EC2A0_player.posY - D_800EC2A0_player.waterY) < 0xC8) {
                Player_SplashOut_8006B9B0();
                return 1;
            }
        }

        return 0;
    }

    return 0;
}

// Player condition 49: jump pressed and either (water area and contact kind 0xA) or, on a surface (surface >= 0), |slopeX|, |slopeZ| within D_800AF040_surfaceGrip[surface].slideJumpSlope. Slide states 0x2F / 0x42 (Player_StartSlide) -> 8 with action 1 (jump).
s32 PlayerCond_SlideJumpPressed_80065A84(void) {
    s32 lim;

    if (PlayerCond_JumpPressed_80064B68() != 0) {
        if (((D_800EC2A0_player.area >> 12) == 1) && ((D_800EC2A0_player.contact >> 28) == 0xA)) {
            return 1;
        }

        if (D_800EC2A0_player.surface >= 0) {
            lim = D_800AF040_surfaceGrip[D_800EC2A0_player.surface].slideJumpSlope;
            return (abs(D_800EC2A0_player.slopeZ) <= lim) && (abs(D_800EC2A0_player.slopeX) <= lim);
        }
    }

    return 0;
}

// Player condition 50: L3 newly pressed with the stick neutral. States 1 and 2 go to 0x10 (take cover)
// on it; see PlayerCond_L3Held_80065274.
s32 PlayerCond_L3Pressed_80065B48(void) {
    u32 ret;
    PlayerScratch *p;

    p = &D_1F800000_scratchpad;
    ret = 0;

    if (D_1F800000_scratchpad.leftState == PAD_LEFT_IDLE) {
        ret = ret < (p->held & p->changed & PAD_L3);
    }

    return ret;
}

s32 PlayerCond_NoCookies_80065B80(void) {
    u32 ret;

    ret = 0;

    if (D_800EC2A0_player.cookies <= 0) {
        ret = ret < ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) ^ PLAYER_CLASS_DEATH);
    }

    return ret;
}

// Player condition 66: D_800F51E0_gadgets.u.dashHoop.dashing == 1, the Dash Hoop's dashing flag (cleared by PlayerAct_Jump, Player_Draw, Player_Update, Player_SetMode, Gadget_Switch and DashHoop_Update). Hoop list: 2/3/5 -> 0x8D on it, 0x8D -> 5 on its negation.
int PlayerCond_HoopDashing_80065BB4(void) {
    return D_800F51E0_gadgets.u.dashHoop.dashing == 1;
}

// Player condition 30: the state's animation has passed its end (animFrame +0x5C, plus 1 while animFrac > 0,
// is past the state entry's end frame). Every state in the shared list has an AnimDone edge, the last one
// except in state 0x47; many gadget-list states have none.
s32 PlayerCond_AnimDone_80065BCC(void) {
    Anim *base;
    s32 idx;
    s32 hasFrac;
    s32 frame;
    s32 end;

    hasFrac = 0 < D_800EC2A0_player.animFrac;
    idx = D_800EC2A0_player.state & 0x7F;
    #ifdef APE_NATIVE
    base = D_1F800000_scratchpad.states;
    #else
    base = *(Anim **)0x1F800048;
    #endif
    frame = D_800EC2A0_player.animFrame;
    end = base[idx].end;
    return end < (frame + hasFrac);
}

// Player condition 31: always 0 (the 5/7 -> 0x2F edges are disabled).
int PlayerCond_AlwaysFalse_80065C08(void) {
    return 0;
}

s32 PlayerCond_Stopped_80065C10(void) {
    s32 ret;

    ret = 0;

    if (((D_800EC2A0_player.moveX + 4) < 9U) && ((D_800EC2A0_player.moveZ + 4) < 9U) &&
        ((u16) (D_800EC2A0_player.slopeZ + 0xFF) < 0x1FFU)) {
        ret = (u16) (D_800EC2A0_player.slopeX + 0xFF) < 0x1FFU;
    }

    return ret;
}

// ---- Transition actions --------------------------------------------------

// Player action 1 (D_800B048C_playerActions[1]). Starts a jump:
// vertical velocity (player +0x124) = (gravt + jump1) << 7,
// velX/velZ (+0x120 / +0x128) and prevVelX/prevVelZ = prevVelX/prevVelZ scaled by jusp1 percent. Also ends a Dash Hoop dash (halving prevVel while dashing) and calls Camera_ExitLook.
void PlayerAct_Jump_80065C80(void) {
    s32 x, z, m;

    if (D_800EC2A0_player.heldGadget == GADGET_DASH_HOOP) {
        if (D_800F51E0_gadgets.u.dashHoop.dashing == 1) {
            D_800EC2A0_player.prevVelX >>= 1;
            D_800EC2A0_player.prevVelZ >>= 1;
        }

        D_800F51E0_gadgets.u.dashHoop.dashing = 0;
        D_800F51E0_gadgets.u.dashHoop.charge = 0;
    }

    Camera_ExitLook_80048450();
    x = D_800EC2A0_player.prevVelX * D_800EC0D0_kakeruParams.jusp1 / 100;
    m = D_800EC0D0_kakeruParams.jump1;
    z = D_800EC2A0_player.prevVelZ * D_800EC0D0_kakeruParams.jusp1 / 100;
    D_800EC2A0_player.velY = (D_800EC0D0_kakeruParams.gravt + m) << 7;
    D_800EC2A0_player.prevVelX = x;
    D_800EC2A0_player.velX = x;
    D_800EC2A0_player.prevVelZ = z;
    D_800EC2A0_player.velZ = z;
}

// Player action 2 (jump take-off -> airborne): adds jump2 to the vertical
// velocity if condition 25 (D_800B03DC_playerCond25 = PlayerCond_JumpHeld: R1/R2 still held)
// holds, so holding jump gives a higher jump.
void PlayerAct_JumpBoost_80065D7C(void) {
    if (D_800B03DC_playerCond25() != 0) {
        D_800EC2A0_player.velY += D_800EC0DC_jump2 << 7;
    }
}

// Jump variant: vertical velocity = jump3 << 7, horizontal scaled by jusp3 percent.
void PlayerAct_JumpJusp3_80065DC8(void) {
    D_800EC2A0_player.velY = D_800EC0D0_kakeruParams.jump3 << 7;
    D_800EC2A0_player.prevVelX = (D_800EC2A0_player.prevVelX * D_800EC0D0_kakeruParams.jusp3) / 100;
    D_800EC2A0_player.prevVelZ = (D_800EC2A0_player.prevVelZ * D_800EC0D0_kakeruParams.jusp3) / 100;
}

// Player action 4 (state 0x16 -> 0x17, after L3 in the air): stops horizontal motion and sets vertical
// velocity to jump4, so Spike falls straight down; landing in state 0x45 calls Player_GroundImpact. The
// game's help text: L3 while jumping lands "straight down with a Hip Drop Attack" (PAL .bin 0x2BC8FC /
// 0x2BC92D).
void PlayerAct_HipDrop_80065E4C(void) {
    D_800EC2A0_player.velX = 0;
    D_800EC2A0_player.prevVelX = 0;
    D_800EC2A0_player.velZ = 0;
    D_800EC2A0_player.prevVelZ = 0;
    D_800EC2A0_player.velY = D_800EC0E4_jump4 << 7;
}

// Jump variant: vertical velocity = jump3 << 7, horizontal scaled by jusp2 percent.
void PlayerAct_JumpJusp2_80065E78(void) {
    D_800EC2A0_player.velY = D_800EC0D0_kakeruParams.jump3 << 7;
    D_800EC2A0_player.prevVelX = (D_800EC2A0_player.prevVelX * D_800EC0D0_kakeruParams.jusp2) / 100;
    D_800EC2A0_player.prevVelZ = (D_800EC2A0_player.prevVelZ * D_800EC0D0_kakeruParams.jusp2) / 100;
}

void PlayerAct_FlyStart_80065EFC(void) {
    D_800EC2A0_player.flyWarpTimer = 0;
    D_800EC2A0_player.velY = 0;
    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xFF, 0x14);
}

// One frame of flying ("tobu"): while flyWarpTimer (counted up here) is below flyT the vertical
// velocity (player +0x124) gets tobup << 7 (upward) and a strong rumble; after that it gets tobdm << 7
// and is capped at toblt << 5 while the right stick spins or shakes (rightSpin outside -7..7 or
// rightTravel >= 0x321), else at 0, with a lighter rumble.
void Player_FlyStep_80065F34(void) {
    s32 temp;

    if (D_800EC2A0_player.flyWarpTimer++ < D_800EC0D0_kakeruParams.flyT) {
        D_800EC2A0_player.velY += D_800EC0D0_kakeruParams.tobup << 7;
        Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x8C, 5);
    } else {
        temp = 0;
        D_800EC2A0_player.velY += D_800EC0D0_kakeruParams.tobdm << 7;

        if ((u16) (D_800E53E0_pad.rightSpin + 7) >= 0xF || D_800E53E0_pad.rightTravel >= 0x321) {
            temp = D_800EC0D0_kakeruParams.toblt << 5;
        }

        if (temp < D_800EC2A0_player.velY) {
            D_800EC2A0_player.velY = temp;
        }

        Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0x50, 5);
    }
}

// Starts flying: sets the fly counter flyWarpTimer (+0x100) to flyT and the
// vertical velocity from tobjp.
void PlayerAct_FlyStartJump_80066028(void) {
    D_800EC2A0_player.flyWarpTimer = D_800EC0D0_kakeruParams.flyT;
    D_800EC2A0_player.velY = D_800EC0D0_kakeruParams.tobjp << 5;
}

// Like PlayerAct_FlyStartJump_80066028 but with tobnp; the propeller list runs it from state 0x36, the
// 2-step jump's airborne state.
void PlayerAct_FlyStartTwoStepJump_80066050(void) {
    D_800EC2A0_player.flyWarpTimer = D_800EC0D0_kakeruParams.flyT;
    D_800EC2A0_player.velY = D_800EC0D0_kakeruParams.tobnp << 5;
}

void PlayerAct_StartBlink_80066078(void) {
    D_800F4E8E_playerBlink = 0xF;
}

// Player action 38: while the right stick spins (cond 5) and D_800F51E0_gadgets+0x28 < 8192, adds |rightSpin| to +0x2A and sets +0x2C = -64.
// Never reached in the retail game: its action number is in no transition, per-frame or state-script entry of any
// of the 10 animation sets (dumped from RAM, identical in 14 scenes) and its only callers, actions 31/32, are unreferenced too, so what it looks like
// in game cannot be checked.
void PlayerAct_ClubSpinBoost_80066088(void) {
    if (((s32 (*)(void))PlayerCond_RightSpinning_80065138)() && D_800F51E0_gadgets.u.stunClub.stretch < 8192) {
        #ifdef APE_NATIVE
        s16 value = (s16)D_1F800000_scratchpad.rightSpin;
        #else
        s16 value = *(s16 *)0x1F800078;
        #endif

        D_800F51E0_gadgets.u.stunClub.accel = -64;
        D_800F51E0_gadgets.u.stunClub.stretchSpeed += __builtin_abs(value);
    }
}

// Player action 39: in a water area (kind 1), Player_SetState(0x49). Player_Update calls it right after setting the out-of-cookies death state 0x22.
void PlayerAct_DeathInWater_800660F4(void) {
    if ((D_800EC3D8_playerArea >> 0xC) == 1) {
        Player_SetState_80064268(PLAYER_STATE_DROWN);
    }
}

void PlayerAct_SlingshotFire_80066128(void) {
    Slingshot_Fire_8007AAF8();
}

// Player action 9: adds dir << 5 to accelX / accelZ (an impulse along the facing). No transition, per-frame or state-script entry of the 10 animation sets uses action 9 (RAM dump) and nothing calls it directly.
void PlayerAct_ImpulseForward_80066148(void) {
    D_800EC2A0_player.accelX = D_800EC2A0_player.accelX + (D_800EC2A0_player.dir.vx << 5);
    D_800EC2A0_player.accelZ = D_800EC2A0_player.accelZ + (D_800EC2A0_player.dir.vz << 5);
}

// Player action 10: sets this frame's facing (scratch newDir, 0x1F800008) to -moveDiff (scratch 0x1F800000) in x / z, y 0. Run on the PlayerCond_PushingObject (21) edges 3/4/5/7 -> 0x26.
void PlayerAct_NegateScratchXZ_8006617C(void) {
    PlayerScratch *reg = &D_1F800000_scratchpad;
    u16 x = reg->moveDiff.vx;
    u16 z = reg->moveDiff.vz;
    reg->newDir.vy = 0;
    x = -x;
    z = -z;
    reg->newDir.vx = x;
    reg->newDir.vz = z;
}

void PlayerAct_TurnAround_800661A0(void) {
    D_800EC2A0_player.blendTimer = 0;
    D_800EC2A0_player.dir.vx = -D_800EC2A0_player.dir.vx;
    D_800EC2A0_player.dir.vz = -D_800EC2A0_player.dir.vz;
}

void PlayerAct_TurnAroundJump_800661C8(void) {
    PlayerAct_TurnAround_800661A0();
    PlayerAct_Jump_80065C80();
}

// Player action 14: empty.
void PlayerAct_Empty_800661F0(void) {
}

void PlayerAct_AimRightStick_800661F8(void) {
    if (D_800E53E0_pad.rightMag >= 0x41U) {
        D_800EC2A0_player.targetDir.vy = 0;
        D_800EC2A0_player.targetDir.vx = D_800E53E0_pad.rightWorld.vx;
        D_800EC2A0_player.targetDir.vz = D_800E53E0_pad.rightWorld.vz;
    }
}

// Player action 19, the mid-air second jump (the game's help text calls it the "2-step jump", PAL .bin
// 0x2A0733): vertical velocity = jump3 << 7, and a
// horizontal velocity steered by the stick (x runsp x jusp3) that also sets targetDir; with the stick
// neutral it keeps the previous horizontal velocity and only sets targetDir to the current facing.
void PlayerAct_TwoStepJump_80066234(void) {
    PlayerScratch *p;
    s16 x;
    s16 z;

    p = &D_1F800000_scratchpad;

    if (D_800E53E0_pad.state.s.left != 0) {
        x = D_800E53E0_pad.leftWorld.vx;
        z = D_800E53E0_pad.leftWorld.vz;
        D_800EC2A0_player.targetDir.vy = 0;
        D_800EC2A0_player.targetDir.vx = x;
        D_800EC2A0_player.targetDir.vz = z;
        D_800EC2A0_player.prevVelX = ((x * p->leftMag >> 7) * D_800EC0D0_kakeruParams.runsp * D_800EC0D0_kakeruParams.jusp3) >> 12;
        D_800EC2A0_player.prevVelZ = ((z * p->leftMag >> 7) * D_800EC0D0_kakeruParams.runsp * D_800EC0D0_kakeruParams.jusp3) >> 12;
    } else {
        D_800EC2A0_player.targetDir = D_800EC2A0_player.dir;
    }

    D_800EC2A0_player.velY = D_800EC0E0_jump3 << 7;
    D_800EC2A0_player.velX = D_800EC2A0_player.prevVelX;
    D_800EC2A0_player.velZ = D_800EC2A0_player.prevVelZ;
}

void PlayerAct_LedgeLetGo_8006633C(void) {
    D_800EC2A0_player.posX -= D_800EC2A0_player.dir.vx / 32;
    D_800EC2A0_player.posZ -= D_800EC2A0_player.dir.vz / 32;
    D_800EC2A0_player.velX = 0;
    D_800EC2A0_player.velZ = 0;
    D_800EC2A0_player.velY = 0;
    D_800EC2A0_player.posY += 0x100;
    PlayerAct_AimRightStick_800661F8();
}

void PlayerAct_ClimbJumpOff_800663B8(void) {
    D_800EC2A0_player.posX -= D_800EC2A0_player.dir.vx / 32;
    D_800EC2A0_player.posZ -= D_800EC2A0_player.dir.vz / 32;
    D_800EC2A0_player.velX = -D_800EC2A0_player.dir.vx * 16;
    D_800EC2A0_player.velZ = -D_800EC2A0_player.dir.vz * 16;
    D_800EC2A0_player.velY = 0xFFFE2000;
    D_800EC2A0_player.targetDir = D_800E53E0_pad.rightWorld;
    D_800EC2A0_player.dir = D_800EC2A0_player.targetDir;
    Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
}

void PlayerAct_SegmentLetGo_80066494(void) {
    Pad *src = &D_800E53E0_pad;

    D_800EC2A0_player.velY = 0;
    D_800EC2A0_player.prevVelY = 0;
    D_800EC2A0_player.posY += 0x10;
    D_800EC2A0_player.velX = D_800EC2A0_player.dir.vx * 16;
    D_800EC2A0_player.velZ = D_800EC2A0_player.dir.vz * 16;
    D_800EC2A0_player.targetDir = src->rightWorld;
    D_800EC2A0_player.dir = D_800EC2A0_player.targetDir;
    Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
}

void PlayerAct_AnimSpeedNormal_80066530(void) {
    D_800EC32E_playerAnimSpeed = 0x1000;
}

void PlayerAct_AnimSpeedHalf_80066540(void) {
    D_800EC32E_playerAnimSpeed = 0x800;
}

void PlayerAct_SwingStart_80066550(void) {
    PlayerScratch *sp = &D_1F800000_scratchpad;
    PlayerAct_AimRightStick_800661F8();

    if (sp->rightFlick & 4) {
        D_800EC32E_playerAnimSpeed = 0x800;
    }
}

// Player action 26: PlayerAct_AimRightStick, then rotates targetDir (D_800EC314_playerTargetDir) by the matrix D_800AE840_rotY30Neg.
void PlayerAct_AimTurn30Neg_80066590(void) {
    PlayerAct_AimRightStick_800661F8();
    ApplyMatrixSV(&D_800AE840_rotY30Neg, (SVECTOR *)&D_800EC314_playerTargetDir, (SVECTOR *)&D_800EC314_playerTargetDir);
}

// Player action 27: PlayerAct_AimRightStick, then rotates targetDir by the matrix D_800AE820_rotY30Pos.
void PlayerAct_AimTurn30Pos_800665C8(void) {
    PlayerAct_AimRightStick_800661F8();
    ApplyMatrixSV(&D_800AE820_rotY30Pos, (SVECTOR *)&D_800EC314_playerTargetDir, (SVECTOR *)&D_800EC314_playerTargetDir);
}

// Never reached in the retail game: its action number is in no transition, per-frame or state-script entry of any
// of the 10 animation sets (dumped from RAM, identical in 14 scenes) and nothing calls it, so what it looks like
// in game cannot be checked.
void PlayerAct_SlingshotAimStart_80066600(void) {
    Camera_StartSlingshotAim_8004B4D8();
}

// Never reached in the retail game: its action number is in no transition, per-frame or state-script entry of any
// of the 10 animation sets (dumped from RAM, identical in 14 scenes) and nothing calls it, so what it looks like
// in game cannot be checked.
void PlayerAct_SlingshotAimEnd_80066620(void) {
    Camera_EndSlingshotAim_8004B530();
}

// Player action 30: fills the oxygen meter (HudPanels.oxygen = 600) and clears the swim boost timer.
void PlayerAct_ResetOxygen_80066640(void) {
    D_800F4E88_hudOxygen = 0x258;
    D_800F52A4_swimBoostTimer = 0;
}

// Player action 31: targetDir = the right stick's world direction turned 90 degrees (-z, x), then action 38 (PlayerAct_ClubSpinBoost_80066088).
// Never reached in the retail game: its action number is in no transition, per-frame or state-script entry of any
// of the 10 animation sets (dumped from RAM, identical in 14 scenes) and nothing calls it, so what it looks like
// in game cannot be checked.
void PlayerAct_ClubSpinTurn90Neg_80066658(void) {
    D_800EC2A0_player.targetDir.vy = 0;
    D_800EC2A0_player.targetDir.vx = -D_800E53E0_pad.rightWorld.vz;
    D_800EC2A0_player.targetDir.vz = D_800E53E0_pad.rightWorld.vx;
    // PlayerAct_ClubSpinBoost takes no argument; the &player passed here is ignored
    ((void (*)(Player *))PlayerAct_ClubSpinBoost_80066088)(&D_800EC2A0_player);
}

// Player action 32: targetDir = the right stick's world direction turned 90 degrees the other way (z, -x), then action 38.
// Never reached in the retail game: its action number is in no transition, per-frame or state-script entry of any
// of the 10 animation sets (dumped from RAM, identical in 14 scenes) and nothing calls it, so what it looks like
// in game cannot be checked.
void PlayerAct_ClubSpinTurn90Pos_8006669C(void) {
    u32 t;
    D_800EC2A0_player.targetDir.vy = 0;
    t = (u16)D_800E53E0_pad.rightWorld.vz;
    D_800EC2A0_player.targetDir.vx = D_800E53E0_pad.rightWorld.vz;
    D_800EC2A0_player.targetDir.vz = -D_800E53E0_pad.rightWorld.vx;
    // PlayerAct_ClubSpinBoost takes no argument; t passed here is ignored
    ((void (*)(u32))PlayerAct_ClubSpinBoost_80066088)(t);
}

// Player action 33: turns dir 90 degrees (-z, 0, x).
void PlayerAct_Turn90Neg_800666E0(void) {
    s32 dx;
    s32 dz;

    dz = D_800EC2A0_player.dir.vz;
    dx = D_800EC2A0_player.dir.vx;
    D_800EC2A0_player.dir.vy = 0;
    D_800EC2A0_player.dir.vx = -dz;
    D_800EC2A0_player.dir.vz = dx;
}

// Player action 34: turns dir 90 degrees the other way (z, 0, -x).
void PlayerAct_Turn90Pos_80066704(void) {
    s32 z;
    s32 x;

    z = D_800EC2A0_player.dir.vz;
    x = D_800EC2A0_player.dir.vx;
    D_800EC2A0_player.dir.vy = 0;
    D_800EC2A0_player.dir.vx = z;
    D_800EC2A0_player.dir.vz = -x;
}

// Player action 16: when the newest rightGesture is 0x10 or 0x20 (turning), targetDir = the right stick's world direction.
void PlayerAct_AimOnRightTurn_80066728(void) {
    u16 temp;

    temp = D_800E53E0_pad.rightGesture[D_800E53E0_pad.head];
    if ((temp == 0x10) || (temp == 0x20)) {
        D_800EC2A0_player.targetDir.vy = 0;
        D_800EC2A0_player.targetDir.vx = D_800E53E0_pad.rightWorld.vx;
        D_800EC2A0_player.targetDir.vz = D_800E53E0_pad.rightWorld.vz;
    }
}

// Player action 17: velY = -prevVelY / 2 (a bounce at half speed).
void PlayerAct_BounceHalf_8006677C(void) {
    D_800EC2A0_player.velY = -D_800EC2A0_player.prevVelY / 2;
}

// Player action 18: D_800F5224_clubSpinHold = 5 and Player_PlaySE_800689CC(2). Stun Club spin start (0x80/0x81/0x86 -> 0x8A/0x8B, 0x88 -> 0x8A, 0x89 -> 0x8B).
void PlayerAct_ClubSpinStart_800667A4(void) {
    D_800F5224_clubSpinHold = 5;
    Player_PlaySE_800689CC(2);
}

// Player action 12, landing: in the loaded player transition table (set 0, read from RAM) it runs on PlayerCond_OnGround (condition 19) edges such as 9 -> 0.
// After a long fall (fallFrames +0xFC >= 6, frames at the terminal falling speed) Spike loses a cookie
// (Player_Damage(1)), a strong rumble, Player_PlaySE(9) and SE 0x43 play and he enters state 0x4B
// (with squashTimer 0x3C), or 0x18 when landing in the hip-drop state 0x45. Otherwise state 0x45 gives a
// light rumble and SE 0x42, a hard landing (moveY +0x34 >= 0x21) a light rumble and SE 0x13, a soft one
// SE 0x12. State 0x45 always calls Player_GroundImpact (the 0x4B branch too); every path sets flags 0x4000000 (just landed).
void PlayerAct_Land_800667D0(void) {
    if (D_800EC2A0_player.state == PLAYER_STATE_HIP_DROP_LAND) {
        Player_GroundImpact_8006BFE4();

        if ((s16)D_800EC2A0_player.fallFrames >= 6) {
            Player_Damage_8005E720(1);
            Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xF0, 8);
            Player_SetState_80064268(0x18);
            Player_PlaySE_800689CC(9);
            Sound_PlaySE_800878D0(0x43);
        } else {
            Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 2);
            Sound_PlaySE_800878D0(0x42);
        }
    } else if ((s16)D_800EC2A0_player.fallFrames >= 6) {
        Player_Damage_8005E720(1);
        Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xF0, 8);
        D_800EC2A0_player.squashTimer = 0x3C;
        Player_GroundImpact_8006BFE4();
        Player_SetState_80064268(PLAYER_STATE_LAND_HURT);
        Player_PlaySE_800689CC(9);
        Sound_PlaySE_800878D0(0x43);
    } else if (D_800EC2A0_player.moveY >= 0x21) {
        Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 1);
        Sound_PlaySE_800878D0(SE_LAND);
    } else {
        Sound_PlaySE_800878D0(0x12);
    }

    D_800EC2A0_player.flags |= PLAYER_FLAG_LANDED;
}

// ---- Slides and velocity limits ------------------------------------------

// Starts a slide. Player_Update calls it on surfaces 6/7 with no slope test (unless stateFlags class is 0xA0), and on other surfaces when just landed (flags & 0x4000000) or surface == -1, class not 0xA0/0xC0, and |slopeX| or |slopeZ| > D_800AF040_surfaceGrip[surface].slideSlope: with cookies left, SE 0x2B, upward velY clamped to 0, state 0x2F (slope along the facing, speed / 4) or 0x42 (against it, / 2).
void Player_StartSlide_80066900(SVECTOR *normal) {
    s32 temp;

    if (D_800EC2A0_player.cookies > 0) {
        temp = (D_800EC2A0_player.dir.vx * normal->vx) + (D_800EC2A0_player.dir.vz * normal->vz);

        if (D_800EC2A0_player.velY < 0) {
            D_800EC2A0_player.velY = 0;
        }

        Sound_PlaySE_800878D0(0x2B);

        if (temp > 0) {
            Player_SetState_80064268(PLAYER_STATE_SLIDE_FORWARD);
            D_800EC2A0_player.velX = D_800EC2A0_player.velX / 4;
            D_800EC2A0_player.velZ = D_800EC2A0_player.velZ / 4;
        } else {
            Player_SetState_80064268(PLAYER_STATE_SLIDE_BACKWARD);
            D_800EC2A0_player.velX = D_800EC2A0_player.velX / 2;
            D_800EC2A0_player.velZ = D_800EC2A0_player.velZ / 2;
        }

        D_800EC38E_playerVelSettled = 0;
    }
}

// Limits the change of (velX, velZ) from (prevVelX, prevVelZ) to length arg; returns the unclamped length when it had to clamp, else 0 (Player_Update then clears velSettled, and sets it once an unsettled call returns 0). Player_Update passes the D_800AF040_surfaceGrip limits of the surface or constants (0, 0x1000, 0x3000, 0x4000, 0x6000); the boat-ride overlays (Jungle River, Icicle Cave, TV Tower) call it with 0x2AA / 0x3000.
s32 Player_LimitVelChangeXZ_800669FC(s32 maxDelta) {
    s32 dx;
    s32 dz;
    s32 len;

    dx = (D_800EC2A0_player.velX - D_800EC2A0_player.prevVelX) / 64;
    dz = (D_800EC2A0_player.velZ - D_800EC2A0_player.prevVelZ) / 64;
    len = Vec_Length_80046638(dx, 0, dz) * 64;
    if (maxDelta < len) {
        D_800EC2A0_player.velX = D_800EC2A0_player.prevVelX + (dx * maxDelta) / (len / 64);
        D_800EC2A0_player.velZ = D_800EC2A0_player.prevVelZ + (dz * maxDelta) / (len / 64);
        return len;
    }

    return 0;
}

// 3-D form of Player_LimitVelChangeXZ_800669FC: also limits velY - prevVelY. Called by Player_Update with 0x1000.
s32 Player_LimitVelChange_80066B3C(s32 maxDelta) {
    s32 dx;
    s32 dy;
    s32 dz;
    s32 len;

    dx = (D_800EC2A0_player.velX - D_800EC2A0_player.prevVelX) / 64;
    dy = (D_800EC2A0_player.velY - D_800EC2A0_player.prevVelY) / 64;
    dz = (D_800EC2A0_player.velZ - D_800EC2A0_player.prevVelZ) / 64;
    len = Vec_Length_80046638(dx, dy, dz) * 64;
    if (maxDelta < len) {
        D_800EC2A0_player.velX = D_800EC2A0_player.prevVelX + (dx * maxDelta) / (len / 64);
        D_800EC2A0_player.velY = D_800EC2A0_player.prevVelY + (dy * maxDelta) / (len / 64);
        D_800EC2A0_player.velZ = D_800EC2A0_player.prevVelZ + (dz * maxDelta) / (len / 64);
        return len;
    }

    return 0;
}

void Vec_TurnTowardXZ_80066CF0(SVECTOR *target, SVECTOR *dir, s32 step) {
    s32 dot;
    s32 cross;

    dot = ((target->vx * dir->vx) + (target->vz * dir->vz)) >> 12;
    if (dot < rcos(step)) {
        #ifdef APE_NATIVE
        Matrix_Identity_8004639C((MATRIX *)((uintptr_t)psx_scratchpad + 0x28));
        #else
        Matrix_Identity_8004639C((MATRIX *)0x1F800028);
        #endif
        cross = ((target->vx * dir->vz) - (target->vz * dir->vx)) / 4096;
        if (cross > 0) {
            #ifdef APE_NATIVE
            RotMatrixY(step, (MATRIX *)((uintptr_t)psx_scratchpad + 0x28));
            #else
            RotMatrixY(step, (MATRIX *)0x1F800028);
            #endif
        } else {
            #ifdef APE_NATIVE
            RotMatrixY(-step, (MATRIX *)((uintptr_t)psx_scratchpad + 0x28));
            #else
            RotMatrixY(-step, (MATRIX *)0x1F800028);
            #endif
        }

        #ifdef APE_NATIVE
        ApplyMatrixSV((MATRIX *)((uintptr_t)psx_scratchpad + 0x28), dir, dir);
        #else
        ApplyMatrixSV((MATRIX *)0x1F800028, dir, dir);
        #endif
    } else {
        *dir = *target;
    }
}

// ---- Requests from other objects -----------------------------------------

void Player_SetRootMatrix_80066E0C(MatrixRot *m, s32 tx, s32 ty, s32 tz) {
    Player *temp;

    D_800EC334_playerRootMat = *m;
    temp = (Player *) ((u8 *) &D_800EC334_playerRootMat - offsetof(Player, rootMat));
    temp->rootMat.t[0] = tx;
    temp->rootMat.t[1] = ty;
    temp->rootMat.t[2] = tz;
    temp->flags |= PLAYER_FLAG_ROOT_MATRIX;
}

void Player_SetClimb_80066E88(s16 x, s16 y, s16 z, s16 radius, s32 height, s32 toLedge) {
    D_800EC2A0_player.climbX = x;
    D_800EC2A0_player.climbY = y;
    D_800EC2A0_player.climbZ = z;
    D_800EC2A0_player.climbRadius = radius;
    D_800EC2A0_player.climbHeight = height - 0x100;
    D_800EC2A0_player.climbToLedge = toLedge;

    if (D_800EC410_game.playerMode != PLAYER_MODE_CLIMB) {
        D_800EC2A0_player.flags |= PLAYER_FLAG_CLIMB;
    }
}

void Player_SetSegment_80066EEC(Vec3u *a, Vec3u *b) {
    u16 tmp;

    D_800EC2A0_player.segAX = a->x;
    D_800EC2A0_player.segAY = (a->y + 0x100);
    D_800EC2A0_player.segAZ = a->z;
    D_800EC2A0_player.segBX = b->x;
    D_800EC2A0_player.segBY = (b->y + 0x100);
    tmp = b->z;
    D_800EC2A0_player.flags |= PLAYER_FLAG_SEGMENT;
    D_800EC2A0_player.segBZ = tmp;
}

void Player_SetPush_80066F4C(PushDir *dir, s32 timer) {
    u8 *bytes;
    Player *player;
    s32 dirXY;
    s32 dirZ;

    bytes = (u8 *) &D_800EC378_playerPushDir;
    bytes = bytes - offsetof(Player, pushDir);
    player = (Player *)bytes;

    dirXY = dir->xy;
    dirZ = dir->z;
    player->pushDir.pad = timer;
    D_800EC378_playerPushDir = dirXY;
    player->pushDir.vz = dirZ;
    player->flags |= PLAYER_FLAG_PUSH;
    Player_PushEffect_8006CEFC(dirZ, timer, dirXY);
}

// Sets player flags 0x40; the next Player_Update moves Spike up 1, sets moveY = -0x6E and state 0x2C (a hop). Only caller Bouncer_Update_80093A6C.
void Player_SetBounce_80066F94(void) {
    D_800EC2A0_player.flags |= PLAYER_FLAG_BOUNCE;
}

// ---- Contacts and gadget switching ---------------------------------------

s32 Gadget_CanSwitch_80066FB0(void) {
    switch (D_800EC410_game.playerMode) {
    case PLAYER_MODE_TANK:
    case PLAYER_MODE_SPECTER_RIDE:
    case PLAYER_MODE_BOAT:
    case PLAYER_MODE_LEAVE_STAGE:
    case PLAYER_MODE_LOCK_FREEZE:
        return 0;
    }

    return Player_IsSwimming_80068BDC() == 0;
}

// The knock-back class (COLLSHAPE_KNOCK_MASK) of the shape that touched Spike, as Player_HandleContact_80067028 reads
// it in the normal player mode; the low byte is a table row (from the code; the push and launch seen in game).
#define PLAYER_CONTACT_PUSH 0x100   // pushed back along the ground with no lift: PLAYER_STATE_STAGGER below row 2,
                                    // PLAYER_STATE_KNOCKED_BACK from row 2 (D_800B0344_contactVelScale); row 0 skips
                                    // the hit flash; swimming, PLAYER_STATE_SWIM_HURT
#define PLAYER_CONTACT_LAUNCH 0x400 // thrown up on D_800B0330_contactKnockback's angle and speed:
                                    // PLAYER_STATE_LAUNCHED, swimming too
#define PLAYER_CONTACT_HURT 0x200   // any other class: knocked back and up on D_800B0330_contactKnockback's angle and
                                    // speed, PLAYER_STATE_HURT (swimming, PLAYER_STATE_SWIM_HURT)

s32 Player_HandleContact_80067028(void) {
    PlayerScratch *scr = &D_1F800000_scratchpad;
    Player *c;
    CollisionShape *o;
    CameraCtl *m;
    s32 n;
    s32 t;
    u16 flags;
    u16 attack;
    s32 k;
    s32 angle;
    s32 speed; s32 velScale;
    s32 a; s32 a_g6;
    s32 a_g2, b_g2;
    s32 a_g3, b_g3;
    s32 a_g4;
    s32 a_g5, b_g5;
    u32 k2;

    t = D_800EC38A_playerHurtTimer - 1;
    if (t >= 0) {
        if (t < 0x97) {
            n = t;
        } else {
            n = 0x96;
        }
    } else {
        n = 0;
    }

    D_800EC2A0_player.hurtTimer = n;

    if (D_800EC2A0_player.state == PLAYER_STATE_FLOOR_HURT) {
        if (--D_800EC2A0_player.hazardTimer == 0) {
            D_800EC2A0_player.velY = 0xFFF80000;
            Player_SetState_80064268(PLAYER_STATE_LAUNCHED);
            Player_PlaySE_800689CC(0xB);
            Player_GroundImpact_8006BFE4();
        }

        return 0;
    }

    if ((D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_NO_HIT || D_800EC2A0_player.state == PLAYER_STATE_SWIM_HURT || D_800EC2A0_player.state == PLAYER_STATE_DEATH || D_800F4E8E_playerBlink > 0) {
        D_800EC390_playerHurtLatch = 0;
        return 0;
    }

    if (D_800EC410_game.playerMode == PLAYER_MODE_IDLE_ANIM) {
        switch (D_800EC2A0_player.contact >> 28) {
        case 4:
        case 5:
        case CONTACT_HIT_BY_ATTACK:
            Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
            break;
        }
    }

    c = &D_800EC2A0_player;
    if (c->cookies <= 0) {
        return 0;
    }

    switch (c->contact >> 28) {
    default:
        c->hurtLatch = 0;
        return 0;
    case 4:
    case 5:
        if ((c->area >> 12) == 1) {
            return 0;
        }

        if (c->groundY < c->posY + 0x20) {
            return 0;
        }

        o = Collision_GetShape_800721D0(c->contact & CONTACT_NODE_MASK);
        scr->unk18.vx = o->x - c->posX;
        scr->unk18.vy = 0;
        scr->unk18.vz = o->z - c->posZ;
        VectorNormalS(&scr->unk18, &scr->newDir);
        { s32 x = scr->newDir.vx; s32 z;
        c->accelY = 0;
        z = scr->newDir.vz;
        c->accelX = -(x << 3);
        c->accelZ = -(z << 3); }

        if (c->state == PLAYER_STATE_FALL) {
            goto ret0;
        }

        c->velY = 0;
        Player_SetState_80064268(PLAYER_STATE_FALL);
        return 0;
    case CONTACT_HIT_BY_ATTACK:
        break;
    }

    o = Collision_GetShape_800721D0(c->contact & CONTACT_NODE_MASK);
    m = &D_800E6990_cameraCtl;
    flags = o->flags;
    attack = o->attack;

    if (m->radarView == 1) {
        Camera_EndRadarView_80048768();
    }

    if (m->slingshotAim == 1) {
        Camera_EndSlingshotAim_8004B530();
    }

    if (m->lookMode == CAMERA_LOOK_ON) {
        Camera_ExitLook_80048450();
    }

    switch (attack & 0xFF00) {
    case 0x600:
        Player_SetState_80064268(PLAYER_STATE_SLIDE_FORWARD);
        Sound_PlaySE_800878D0(0x4A);
        Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 5);
        goto r2;
    case 0xA00:
        if ((c->stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_NO_HIT || c->state == PLAYER_STATE_SWIM_HURT) {
            return 1;
        }

        c->squashTimer = 0x3C;
        Player_Damage_8005E720(1);
        Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xF0, 5);

        switch (D_800EC410_game.playerMode) {
        case PLAYER_MODE_SEGMENT:
            if (c->cookies <= 0) {
                PlayerAct_SegmentLetGo_80066494();
            }

            PlayerAct_StartBlink_80066078();
            Player_PlaySE_800689CC(8);
            goto r2;
        case PLAYER_MODE_CLIMB:
            if (c->cookies <= 0) {
                PlayerAct_ClimbJumpOff_800663B8();
            }

            PlayerAct_StartBlink_80066078();
            Player_PlaySE_800689CC(8);
            goto r2;
        }

        Player_GroundImpact_8006BFE4();
        Player_SetState_80064268(PLAYER_STATE_LAND_HURT);
        Sound_PlaySE_800878D0(0x42);
        Player_PlaySE_800689CC(9);
        goto r1;
    case ATTACK_GRAB:
        Player_SetMode_8007B3D4(PLAYER_MODE_GRABBED);
    r1:
        return 1;
    }

    if ((flags & (COLLSHAPE_KNOCK_MASK | COLLSHAPE_KNOCK_ROW_MASK)) != PLAYER_CONTACT_PUSH) {
        Player_HitFlash_8006C320();
    }

    c = &D_800EC2A0_player;
    if (c->hurtLatch == 0) {
        Player_Damage_8005E720(attack & 0xF);
    }

    if ((k = c->state) < 0x1D) {
        if (k >= 0x1B) {
            if (c->knockbackHits++ >= 6) {
                flags = PLAYER_CONTACT_HURT | 2; // a seventh hit while pushed back is a hurt, row 2 (from the code)
            }
        } else {
            D_800EC38F_playerKnockbackHits = 0;
        }
    } else {
        D_800EC38F_playerKnockbackHits = 0;
    }

    switch (attack & 0xFF00) {
    case ATTACK_HURT_BLUE_SPARKLES:
        Player_StartHurtEffect_8006C348(PLAYER_HURT_BLUE_SPARKLES);
        Player_PlaySE_800689CC(0xB);
        Sound_PlaySE_800878D0(SE_HURT_KIND_1);
        break;
    case ATTACK_HURT_FLAMES:
        Player_StartHurtEffect_8006C348(PLAYER_HURT_FLAMES);
        Player_PlaySE_800689CC(0xB);
        Sound_PlaySE_800878D0(SE_HURT_KIND_2);
        break;
    case ATTACK_HURT_ZIGZAGS:
        Player_StartHurtEffect_8006C348(PLAYER_HURT_ZIGZAGS);
        Sound_PlaySE_800878D0(SE_HURT_KIND_3);
        break;
    }

    {
    Player *cc = &D_800EC2A0_player;
    scr->unk18.vx = o->x - cc->posX;
    scr->unk18.vy = 0;
    scr->unk18.vz = o->z - cc->posZ;
    }

    if (scr->unk18.vx != 0 || scr->unk18.vz != 0) {
        VectorNormalS(&scr->unk18, &scr->unk10);
    }

    switch (D_800EC410_game.playerMode) {
    case PLAYER_MODE_SEGMENT:
        if (D_800EC388_playerCookies <= 0) {
            PlayerAct_SegmentLetGo_80066494();
        }

        PlayerAct_StartBlink_80066078();
        Player_PlaySE_800689CC(8);
        break;
    case PLAYER_MODE_CLIMB:
        if (D_800EC388_playerCookies <= 0) {
            PlayerAct_ClimbJumpOff_800663B8();
        }

        PlayerAct_StartBlink_80066078();
        Player_PlaySE_800689CC(8);
        break;
    default:
        switch (flags & COLLSHAPE_KNOCK_MASK) {
        case PLAYER_CONTACT_PUSH: {
            Player *cc;
            { s32 *t = D_800B0344_contactVelScale;
            k2 = flags & COLLSHAPE_KNOCK_ROW_MASK;
            velScale = t[k2]; }
            cc = &D_800EC2A0_player;
            if ((cc->stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_SWIM) {
                Player_SetState_80064268(PLAYER_STATE_SWIM_HURT);
                Player_SpawnSwimKnockbackEffect_8006C264();
                a_g2 = -(scr->unk10.vx << 4);
                b_g2 = -(scr->unk10.vz << 4);
                cc->prevVelX = a_g2;
                cc->velX = a_g2;
                cc->prevVelZ = b_g2;
                cc->velZ = b_g2;
                PlayerAct_StartBlink_80066078();

                if (attack & 0xF) {
                    Player_PlaySE_800689CC(8);
                }
            } else {
                if (k2 < 2) {
                    Player_SetState_80064268(PLAYER_STATE_STAGGER);
                } else {
                    Player_SetState_80064268(PLAYER_STATE_KNOCKED_BACK);
                    Player_PlaySE_800689CC(8);
                }

                a_g3 = -scr->unk10.vx * velScale;
                b_g3 = -scr->unk10.vz * velScale;
                D_800EC2A0_player.prevVelX = a_g3;
                D_800EC2A0_player.velX = a_g3;
                D_800EC2A0_player.prevVelZ = b_g3;
                D_800EC2A0_player.velZ = b_g3;
            }

            D_800EC2A0_player.dir.vx = scr->unk10.vx;
            D_800EC2A0_player.dir.vz = scr->unk10.vz;

            if (velScale == 0) {
                Sound_PlaySE_800878D0(0x5B);
            }
            break;
        }
        case PLAYER_CONTACT_LAUNCH:
            angle = D_800B0330_contactKnockback[flags & COLLSHAPE_KNOCK_ROW_MASK].angle;
            speed = D_800B0330_contactKnockback[flags & COLLSHAPE_KNOCK_ROW_MASK].speed;
            a = scr->unk10.vx * rcos(angle);
            c = &D_800EC2A0_player;
            c->prevVelX = -(a / 4096) * speed;
            c->prevVelZ = -(scr->unk10.vz * rcos(angle) / 4096) * speed;
            a_g4 = -speed * rsin(angle);
            c->velX = c->prevVelX;
            c->velZ = c->prevVelZ;
            {
            s16 x = -scr->unk10.vx;
            s16 z = -scr->unk10.vz;
            c->dir.vx = x;
            c->dir.vz = z;
            }

            c->prevVelY = a_g4;
            c->velY = a_g4;
            Player_SetState_80064268(PLAYER_STATE_LAUNCHED);
            Sound_PlaySE_800878D0(0x5F);
            break;
        default:
            c = &D_800EC2A0_player;
            if ((c->stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_SWIM) {
                Player_SetState_80064268(PLAYER_STATE_SWIM_HURT);
                Player_SpawnSwimKnockbackEffect_8006C264();
                a_g5 = -(scr->unk10.vx << 4);
                b_g5 = -(scr->unk10.vz << 4);
                c->prevVelX = a_g5;
                c->velX = a_g5;
                c->prevVelZ = b_g5;
                c->velZ = b_g5;
                PlayerAct_StartBlink_80066078();
            } else {
                angle = D_800B0330_contactKnockback[flags & COLLSHAPE_KNOCK_ROW_MASK].angle;
                speed = D_800B0330_contactKnockback[flags & COLLSHAPE_KNOCK_ROW_MASK].speed;
                c->prevVelX = -(scr->unk10.vx * rcos(angle) / 4096) * speed;
                c->prevVelZ = -(scr->unk10.vz * rcos(angle) / 4096) * speed;
                a_g6 = -speed * rsin(angle);
                {
                s32 velX = c->prevVelX;
                s32 velZ = c->prevVelZ;
                s16 x = scr->unk10.vx;
                s16 z = scr->unk10.vz;
                c->velX = velX;
                c->velZ = velZ;
                c->dir.vx = x;
                c->dir.vz = z;
                }

                c->prevVelY = a_g6;
                c->velY = a_g6;
                Player_SetState_80064268(PLAYER_STATE_HURT);
                Sound_PlaySE_800878D0(0x5F);
            }

            Player_PlaySE_800689CC(9);
            break;
        }
        break;
    }

    Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, 0xF0, 5);
    Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
    // the remaining goto r1 / r2 / ret0 choose which shared return block a path jumps to;
    // plain return statements change the branch targets; needed for the byte match
r2:
    return 1;
ret0:
    return 0;
}

s32 Gadget_SwitchOnPress_800679D4(void) {
    s32 *hw;
    s32 flags;
    s32 idx;
    s32 mode;
    s32 val;

    #ifdef APE_NATIVE
    hw = (s32 *)(uintptr_t)psx_scratchpad;
    #else
    hw = (s32 *)0x1F800000;
    #endif

    if (Gadget_CanSwitch_80066FB0() != 0) {
        flags = hw[0x16] & hw[0x15];
        mode = D_800EC392_heldGadget;
        idx = -1;

        if (flags & 0x10) {
            idx = 0;
        }

        if (flags & 0x80) {
            idx = 1;
        }

        if (flags & 0x20) {
            idx = 2;
        }

        if (flags & 0x40) {
            idx = 3;
        }

        if (idx < 0) {
            return 0;
        }

        val = D_800F51E0_gadgets.buttons[idx];
        if (val < 0) {
            return 0;
        }

        return ((s32 (*)(s32, s32, s32))Gadget_Switch_8007ACC4)(val, mode, idx);
    }
}

void Player_SwapStateForGadget_80067A7C(void) {
    if (PlayerCond_HoldsRadarPunchOrCar_800656F4()) {
        switch (D_800EC2FE_playerState) {
        case PLAYER_STATE_IDLE: Player_SetState_80064268(PLAYER_STATE_IDLE_HOLDING); break;
        case PLAYER_STATE_WALK: Player_SetState_80064268(PLAYER_STATE_WALK_HOLDING); break;
        case PLAYER_STATE_RUN: Player_SetState_80064268(PLAYER_STATE_RUN_HOLDING); break;
        case PLAYER_STATE_CRAWL: Player_SetState_80064268(PLAYER_STATE_CRAWL_HOLDING); break;
        }
    } else {
        switch (D_800EC2FE_playerState) {
        case PLAYER_STATE_IDLE_HOLDING: Player_SetState_80064268(PLAYER_STATE_IDLE); break;
        case PLAYER_STATE_WALK_HOLDING: Player_SetState_80064268(PLAYER_STATE_WALK); break;
        case PLAYER_STATE_RUN_HOLDING: Player_SetState_80064268(PLAYER_STATE_RUN); break;
        case PLAYER_STATE_CRAWL_HOLDING: Player_SetState_80064268(PLAYER_STATE_CRAWL); break;
        }
    }
}

// ---- Eyes ----------------------------------------------------------------

// Chooses Spike's eye strip for Player_SetEyeTexture_80067C68: 0 (open) in cutscenes, 1 with no cookies, 2 in idle animation 7, else a blink on a 120-frame cycle (1, 2, 1 at frames 0x72/0x74/0x76, 0 at 0). Called by Game_InGame on every non-exit frame (transitionReq != 6).
void Player_UpdateEyes_80067B50(void) {
    s32 eye;
    u32 temp;

    eye = -1;

    if (Cutscene_IsActive_8009B880() == CUTSCENEREQ_PLAY) {
        eye = 0;
    } else if (D_800EC388_playerCookies <= 0) {
        eye = 1;
    } else if ((D_800EC410_game.playerMode == PLAYER_MODE_IDLE_ANIM) && (D_800B4E30_idleAnim->variant == 7)) {
        eye = 2;
    }

    if (eye < 0) {
        temp = D_800EC410_game.frame;
        switch (temp - ((temp / 120) * 120)) {
        case 0:
            eye = 0;
            break;
        case 0x76:
            eye = 1;
            break;
        case 0x72:
            eye = 1;
            break;
        case 0x74:
            eye = 2;
            break;
        }
    }

    if (eye >= 0) {
        Player_SetEyeTexture_80067C68(eye);
    }
}

// Copies the 16x64 VRAM rect at x 0x3D0 + index * 16 to (0x3C0, 0) through the OT. Called by Player_UpdateEyes_80067B50 and Briefing_Screen.
void Player_SetEyeTexture_80067C68(s32 index) {
    DR_MOVE *p = (DR_MOVE *)D_800EC410_game.prim;
    RECT rect;
    OtTagBuf *buf;
    OtTag *ot;

    rect.x = (index << 4) + 0x3D0;
    rect.y = 0;
    rect.w = 16;
    rect.h = 64;
    buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    ot = &buf->ot[4095];
    SetDrawMove(p, &rect, 0x3C0, 0);
    addPrim24(ot, p);
    p++;
    D_800EC410_game.prim = p;
}

// ---- Climbing, segments, grabbed, idle animation -------------------------

void Player_UpdateClimb_80067D0C(void) {
    PlayerScratch *sc = &D_1F800000_scratchpad;
    Player *p;
    s32 t;
    s32 dy;
    s32 v;
    PlayerAnimState *r;

    if (D_800EC2A0_player.state < 0x80) {
        r = D_800F4EA4_playerStateTable;
    } else {
        r = D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].states;
    }

    sc->states = (Anim *)r;
    sc->transitions = D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].transitions;
    sc->script = D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].script;
    t = D_800EC2A0_player.climbX - D_800EC2A0_player.targetDir.vx / 128;
    if (D_800EC2A0_player.posX != t) {
        D_800EC2A0_player.posX = (D_800EC2A0_player.posX + t) / 2;
    }

    t = D_800EC2A0_player.climbZ - D_800EC2A0_player.targetDir.vz / 128;
    if (D_800EC2A0_player.posZ != t) {
        D_800EC2A0_player.posZ = (D_800EC2A0_player.posZ + t) / 2;
    }

    D_800EC2A0_player.animFrame++;

    if (sc->padMasked == 0) {
        dy = -D_800E5483_padStickLeftY / 8;
    } else {
        dy = 0;
    }

    if (dy > 0) {
        dy *= 2;
    }

    D_800EC2A0_player.posY += dy;

    switch (D_800EC2A0_player.state) {
    case PLAYER_STATE_CLIMB_START:
        break;
    case PLAYER_STATE_CLIMB_DOWN_START:
    case PLAYER_STATE_CLIMB_DOWN:
        p = &D_800EC2A0_player;
        if (p->climbY < p->posY) {
            Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
            p->posX -= p->dir.vx / 32;
            p->posZ -= p->dir.vz / 32;
            p->velX = -p->dir.vx * 16;
            p->velZ = -p->dir.vz * 16;
            Player_SetState_80064268(PLAYER_STATE_IDLE);
        } else if (dy <= 0) {
            Player_SetState_80064268(PLAYER_STATE_CLIMB_HOLD);
        }
        break;
    case PLAYER_STATE_CLIMB_HOLD:
        if (dy > 0) {
            Player_SetState_80064268(PLAYER_STATE_CLIMB_DOWN_START);
        } else if (dy < 0) {
            Player_SetState_80064268(PLAYER_STATE_CLIMB_UP);
        }
        break;
    case PLAYER_STATE_CLIMB_UP:
        if (dy > 0) {
            Player_SetState_80064268(PLAYER_STATE_CLIMB_DOWN_START);
            break;
        }

        p = &D_800EC2A0_player;
        if (p->posY < p->climbY - p->climbHeight) {
            if (p->climbToLedge == 1) {
                Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
                p->velX = 0;
                p->velY = 0;
                p->velZ = 0;
                p->posY = p->climbY - p->climbHeight - 0x100;
                Player_SetState_80064268(PLAYER_STATE_LEDGE_HANG);
                return;
            }

            p->posY = p->climbY - p->climbHeight;
        }

        if (dy == 0) {
            v = D_800EC2A0_player.animFrame - sc->states[D_800EC2A0_player.state].start;
            if (v == 5 || v == 0xF) {
                Player_SetState_80064268(PLAYER_STATE_CLIMB_HOLD);
            }
        }
        break;
    default:
        Player_SetState_80064268(PLAYER_STATE_CLIMB_START);
        break;
    }

    Player_CheckTransitions_80064A38((PlayerTransition *)D_800F4EA8_playerTransitions);
    Player_CheckTransitions_80064A38((PlayerTransition *)sc->transitions);

    if (sc->padMasked == 0) {
        if (D_800E53E0_pad.stick.b[2] >= 0x79) {
            ApplyMatrixSV(&D_800AE880_rotY10Neg, &D_800EC2A0_player.targetDir, &D_800EC2A0_player.targetDir);
        }

        if (D_800E53E0_pad.stick.b[2] < -0x78) {
            ApplyMatrixSV(&D_800AE860_rotY10Pos, &D_800EC2A0_player.targetDir, &D_800EC2A0_player.targetDir);
        }
    }

    Vec_TurnTowardXZ_80066CF0(&D_800EC2A0_player.targetDir, &D_800EC2A0_player.dir, 0x155);
    p = &D_800EC2A0_player;
    if (p->animFrame < sc->states[p->state].start) {
        p->animFrame = sc->states[p->state].end;
    }

    if (p->animFrame > sc->states[p->state].end) {
        p->animFrame = sc->states[p->state].start;
    }

    if (p->posY < p->climbY - p->climbHeight) {
        p->posY = p->climbY - p->climbHeight;
    }

    if (p->climbY < p->posY) {
        p->posY = p->climbY;
    }

    if ((sc->held & sc->changed & (PAD_R2 | PAD_R1)) && D_800EC2A0_player.state != PLAYER_STATE_CLIMB_START) {
        Player_SetState_80064268(PLAYER_STATE_JUMP);
        D_800EC2A0_player.posX -= D_800EC2A0_player.dir.vx / 32;
        D_800EC2A0_player.posZ -= D_800EC2A0_player.dir.vz / 32;
        D_800EC2A0_player.velX = -D_800EC2A0_player.dir.vx * 16;
        D_800EC2A0_player.velZ = -D_800EC2A0_player.dir.vz * 16;
        D_800EC2A0_player.velY = 0xFFFE2000;
        Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
        return;
    }

    D_800EC2A0_player.moveX = 0;
    D_800EC2A0_player.moveY = 0;
    D_800EC2A0_player.moveZ = 0;
    D_800EC2A0_player.velX = 0;
}

void Player_UpdateSegment_80068244(void) {
    PlayerScratch *sp = &D_1F800000_scratchpad;
    Player *c;
    Player *d;
    PlayerAnimState *p;
    s32 t;
    s32 u;
    s32 x;
    s32 s;

    if (D_800EC2A0_player.state < 0x80) {
        p = D_800F4EA4_playerStateTable;
    } else {
        p = D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].states;
    }

    c = &D_800EC2A0_player;
    sp->states = (Anim *)p;
    sp->transitions = D_800F4EA0_playerAnimSets[c->heldGadget + 1].transitions;
    sp->script = D_800F4EA0_playerAnimSets[c->heldGadget + 1].script;
    c->velZ = 0;
    c->velX = 0;
    c->velY = 0;
    x = (c->segAX * (t = c->segPos) + c->segBX * (u = 0x1000 - t)) / 4096;
    if (c->posX != x) {
        c->posX = (c->posX + x) / 2;
    }

    x = (c->segAY * t + c->segBY * u) / 4096;
    if (c->posY != x) {
        c->posY = (c->posY + x) / 2;
    }

    x = (c->segAZ * t + c->segBZ * u) / 4096;
    if (c->posZ != x) {
        c->posZ = (c->posZ + x) / 2;
    }

    c->animFrame++;

    if (D_800E69D6_camSlingshotAim == 1) {
        Camera_EndSlingshotAim_8004B530();
    }

    if (sp->padMasked == 0 && D_800E53E0_pad.leftMag != 0) {
        Vec_TurnTowardXZ_80066CF0(&D_800E53E0_pad.leftWorld, &c->dir, 0x155);
    }

    s = 0;

    switch (D_800EC2FE_playerState) {
    case PLAYER_STATE_SEGMENT_START:
        break;
    case 0x40:
    case 0x41:
        s = D_800EC2A0_player.dir.vx * D_800EC2A0_player.segDir.vx + D_800EC2A0_player.dir.vz * D_800EC2A0_player.segDir.vz;
        s = s / D_800EC2A0_player.segLen;
        s = (s * sp->leftMag) >> 15;
        break;
    case 0x3F:
        if (sp->leftMag != 0) {
            Player_SetState_80064268(0x41);
        }
        break;
    case 0x3E:
        if (sp->leftMag != 0) {
            Player_SetState_80064268(0x40);
        }
        break;
    default:
        Player_SetState_80064268(PLAYER_STATE_SEGMENT_START);
        break;
    }

    D_800EC2A0_player.segPos -= s;
    D_800EC2A0_player.segPos = (D_800EC2A0_player.segPos < 0) ? 0 : ((D_800EC2A0_player.segPos > 0x1000) ? 0x1000 : D_800EC2A0_player.segPos);
    ((s32 (*)(s32))Player_CheckTransitions_80064A38)(D_800F4EA8_playerTransitions);
    ((s32 (*)(s32))Player_CheckTransitions_80064A38)(sp->transitions);

    if ((sp->held & sp->changed & (PAD_R2 | PAD_R1)) && (d = &D_800EC2A0_player)->state != PLAYER_STATE_SEGMENT_START) {
        Player_SetState_80064268(PLAYER_STATE_TWO_STEP_JUMP);

        if (D_800E5558_padLeftState == 0) {
            d->velX = 0;
            d->velZ = 0;
        } else {
            d->velX = d->dir.vx << 4;
            d->velZ = d->dir.vz << 4;
        }

        D_800EC2A0_player.velY = 0xFFFC0000;
        D_800EC2A0_player.prevVelY = 0xFFFC0000;
        *(s32 *)&D_800EC2A0_player.targetDir = *(s32 *)&D_800EC2A0_player.dir;
        *(s32 *)&D_800EC2A0_player.targetDir.vz = *(s32 *)&D_800EC2A0_player.dir.vz;
        Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
    } else {
        d = &D_800EC2A0_player;
        if (!(d->flags & PLAYER_FLAG_SEGMENT)) {
            Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
            Player_SetState_80064268(PLAYER_STATE_FALL);
        }

        (d->boneMats)->t[1] = -0x100;
        (d->boneMats)->t[0] = 0;
        (d->boneMats)->t[2] = 0;
    }
}

void Player_UpdateGrabbed_80068694(void) {
    PlayerScratch *sc = &D_1F800000_scratchpad;
    CollisionShape *sp;
    s32 t;

    if (D_800EC2A0_player.state < 0x80)
        t = PTOI(s32, D_800F4EA0_playerAnimSets[0].states);
    else
        t = PTOI(s32, D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].states);
    sc->states = (Anim *)t;
    sc->transitions = D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].transitions;
    sc->script = D_800F4EA0_playerAnimSets[D_800EC2A0_player.heldGadget + 1].script;
    D_800EC2A0_player.velZ = 0;
    D_800EC2A0_player.velX = 0;
    D_800EC2A0_player.velY = 0;
    D_800EC2A0_player.animFrame += (D_800E53E0_pad.rightTravel + D_800E53E0_pad.leftTravel > 100) ? 2 : 1;

    if ((D_800EC2A0_player.contact >> 28) == CONTACT_HIT_BY_ATTACK) {
        sp = Collision_GetShape_800721D0(D_800EC2A0_player.contact & CONTACT_NODE_MASK);
        if (((u16)sp->attack & 0xFF00) == ATTACK_GRAB) {
            D_800EC2A0_player.posX = sp->x;
            D_800EC2A0_player.posY = sp->y;
            D_800EC2A0_player.posZ = sp->z;
            D_800EC2A0_player.dir = sp->dir;
            Player_CheckTransitions_80064A38((PlayerTransition *)D_800F4EA0_playerAnimSets[0].transitions);
            Player_CheckTransitions_80064A38((PlayerTransition *)sc->transitions);
            return;
        }
    }

    Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
    Player_SetState_80064268(PLAYER_STATE_IDLE);
}

// Player_Update mode 10, the idle animation loaded into D_800B4E30_idleAnim after idleTimer reaches 0x385: runs its transition list, hands it Spike's position and frame, and draws its model.
void Player_UpdateIdleAnim_80068838(void) {
    PlayerScratch *scr;
    s32 arg;
    u32 temp;

    scr = &D_1F800000_scratchpad;
    scr->states = (Anim *)D_800B4E30_idleAnim->states;
    arg = D_800B4E30_idleAnim->transitions;
    scr->transitions = arg;
    scr->script = D_800B4E30_idleAnim->script;
    D_800EC2A0_player.animData = D_800B4E30_idleAnim->frames;
    D_800EC2A0_player.animFrame++;
    D_800EC2A0_player.velX = 0;
    D_800EC2A0_player.velY = 0;
    D_800EC2A0_player.velZ = 0;
    Player_CheckTransitions_80064A38((PlayerTransition *)arg);
    D_800B4E30_idleAnim->obj.posX = D_800EC2A0_player.posX;
    D_800B4E30_idleAnim->obj.posY = D_800EC2A0_player.posY;
    D_800B4E30_idleAnim->obj.posZ = D_800EC2A0_player.posZ;
    D_800B4E30_idleAnim->obj.animFrame = D_800EC2A0_player.animFrame;
    Matrix_FromDirYAxis_80014AA4((s32 *)&D_800EC2A0_player.dir, (s32 *)&D_800EC2A0_player.yAxis, D_800B4E30_idleAnim->obj.boneMats, 1);
    Model_PoseBones_800157A0((SkinnedModel *)&D_800B4E30_idleAnim->obj, 1);
    Model_ProjectVerts_80016A80((SkinnedModel *)&D_800B4E30_idleAnim->obj);
    Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800E7DC0_projVerts,
                  (BoundModel *)&D_800B4E30_idleAnim->obj);

    if (D_800B4E30_idleAnim->variant == 5) {
        temp = D_800EC410_game.frame & 0x1F;
        if (temp >= 0x11U) {
            temp = 0x20 - temp;
        }

        Effect_DrawGlowLine_8002022C((SVECTOR *)&D_800E7DC0_projVerts[0x268 / 4], (SVECTOR *)&D_800E7DC0_projVerts[0x270 / 4], temp + 0x18, 0xFF8080);
    }

    scr->states = (Anim *)D_800B4E30_idleAnim->states;
    scr->transitions = D_800B4E30_idleAnim->transitions;
    scr->script = D_800B4E30_idleAnim->script;
}

// ---- Sounds, warps and swimming ------------------------------------------

// Plays SE 0x84-0x8B by a small id (0/4 -> 0x86, 2/5 -> 0x84, 3 -> 0x85, 7-11 -> 0x87-0x8B, 6 silent). Used by the state script (op 8), PlayerAct_Land (9), Player_HandleContact (8, 9, 0xB), Player_Update (10), Capture_Update (5, 6) and action 18 (2).
void Player_PlaySE_800689CC(s32 id) {
    s32 sound;

    switch (id) {
    case 0:
    case 4:
        sound = 0x86;
        break;
    case 3:
        sound = 0x85;
        break;
    case 2:
    case 5:
        sound = 0x84;
        break;
    case 7:
        sound = 0x87;
        break;
    case 8:
        sound = 0x88;
        break;
    case 9:
        sound = 0x89;
        break;
    case 10:
        sound = 0x8A;
        break;
    case 11:
        sound = 0x8B;
        break;
    case 6:
        return;
    }

    Sound_PlaySE_800878D0(sound);
}

// Player modes 12/13: while flyWarpTimer < 8, animates Spike and scales his bones (x/z shrink, y stretch by flyWarpTimer) before drawing. Called by Player_UpdateWarpIn_80068B3C and Player_UpdateWarpOut_80068B7C.
void Player_DrawWarp_80068A50(void) {
    Vec3i scale;
    s16 timer;
    s32 t;

    timer = D_800EC2A0_player.flyWarpTimer;
    if (timer < 8) {
        Anim_DecodeFrame_80014D90((SkinnedModel *)&D_800EC2A0_player);
        Matrix_FromDirYAxis_80014AA4((s32 *)&D_800EC2A0_player.dir, (s32 *)&D_800EC2A0_player.yAxis, (MATRIX *)(D_800EC2A0_player.boneMats), 0);
        t = 0x1000 - (timer << 9);
        scale.x = t;
        scale.y = (timer << 11) + 0x1000;
        scale.z = t;
        ScaleMatrixL(D_800EC2A0_player.boneMats, &scale);
        (D_800EC2A0_player.boneMats)->t[0] = 0;
        (D_800EC2A0_player.boneMats)->t[1] = timer << 5;
        (D_800EC2A0_player.boneMats)->t[2] = 0;
        Model_BuildBoneMats_80015524((SkinnedModel *)&D_800EC2A0_player, 7);
        Model_ProjectVerts_80016A80((SkinnedModel *)&D_800EC2A0_player);
        Model_RainbowColours_8001D4C8((struct RainbowVert *)D_800E7DC0_projVerts, ((ModelHead *)D_800EC2A0_player.model)->vertCount);
        Model_DrawRainbow_8001D550((u32 *)D_800EC418_gameOt, (struct ProjVertS16 *)D_800E7DC0_projVerts, (struct RainbowModel *)&D_800EC2A0_player);
    }
}

// Player_Update mode 12 (stage arrival, Game_Transition: flyWarpTimer 0x1E, posY -= 0x200, state 0x24): Player_DrawWarp_80068A50, and Player_WarpInEffects_8006C98C while flyWarpTimer < 0x1E.
void Player_UpdateWarpIn_80068B3C(void) {
    Player_DrawWarp_80068A50();

    if (D_800EC3A0_playerFlyTimer < 0x1E) {
        Player_WarpInEffects_8006C98C();
    }
}

// Player_Update mode 13 (level exit, Game_Transition): stops motion, Player_DrawWarp_80068A50, Player_WarpOutEffects_8006CC88 while flyWarpTimer < 0x10, then flyWarpTimer++.
void Player_UpdateWarpOut_80068B7C(void) {
    D_800EC2A0_player.moveZ = 0;
    D_800EC2A0_player.moveY = 0;
    D_800EC2A0_player.moveX = 0;
    Player_DrawWarp_80068A50();

    if (D_800EC2A0_player.flyWarpTimer < 0x10) {
        Player_WarpOutEffects_8006CC88();
    }

    D_800EC2A0_player.flyWarpTimer++;
}

s32 Player_IsSwimming_80068BDC(void) {
    u16 v = D_800EC2FE_playerState;
    if (((v - 0x46) < 2U) || (v == 0x49) || (v == 0x4A) || (v == 0x4C)) {
        return 1;
    }

    return 0;
}

void Player_SwimSound_80068C20(void) {
    s32 id = 0;

    if (D_800EC2A0_player.state == PLAYER_STATE_SWIM) {
        if (D_800EC410_game.inputLock != INPUT_LOCKED) {
            id = 0x73;

            if (D_800E5538_padHeld & (PAD_R2 | PAD_R1))
                id = 0x3F;
        }
    } else {
        if (abs(D_800EC2A0_player.moveX) + abs(D_800EC2A0_player.moveY) + abs(D_800EC2A0_player.moveZ) >= 9)
            id = 0x73;
    }

    if (id == 0) {
        id = -1;

        if (D_800F5290_swim.voice != -1) {
            Sound_StopSE_80088144(D_800F5290_swim.voiceSe, D_800F5290_swim.voice);
            D_800F5290_swim.voice = id;
            D_800F5290_swim.voiceSe = id;
        }
    } else if (D_800F5290_swim.voiceSe != id) {
        if (D_800F5290_swim.voice != -1)
            Sound_StopSE_80088144(D_800F5290_swim.voiceSe, D_800F5290_swim.voice);
        D_800F5290_swim.voice = Sound_PlayLooped_800879B8(0, id);
        if (D_800F5290_swim.voice != -1)
            D_800F5290_swim.voiceSe = id;
    }
}
