// galaxy_monkey.c: Galaxy Monkey, the arcade game (mode 0x21), 0x80136000-0x8013EAC8,
// GalaxyMonkey_ExplodeAllEnemies_80136000 .. GalaxyMonkey_DrawHighScores_8013EA18 in address order (94 functions).
// One of the developers' original files, recovered from the link layout: it opens the overlay, at its load address;
// it runs to the end of the overlay's code, where the data begins. Every object starts
// 16-aligned here, so only 27 of its function starts could begin an object unseen (16-aligned, no padding before
// them); the rodata order ties 25 of them to the functions before it and the other 2 show nothing either way, so it
// is one file as far as the layout shows. The file name is ours: no string in the overlay names a source file. It
// builds in 2 parts, because no single setting of this build reproduces the whole file: most of it
// with GCC 2.8.1 -O2 -G0 -mhard-float and gas; GalaxyMonkey_TitleMenu_80136F70, GalaxyMonkey_UpdateShips_80139C38:
// GCC 2.8.1 -O2 -G0 -mhard-float with maspsx.
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Sound_SetStereo_80087D3C
#define DECLARES_SetDrawMove
#define DECLARES_RotMatrixX
#define DECLARES_MulMatrix
#include "ctx.h"
#include "galaxymonkey.h"
#include "game.h"
#include "tag24.h"
#include "roomgrid.h"
#include "roommodel.h"
#include "libgpu.h"
#include "inline_n.h"
#include "gte_extra.h"
#include "sound.h"
#include "cd.h"
#include "effect.h"
#include "matrix.h"
#include "mem.h"
#include "camera.h"
#include "libgte.h"
#include "libetc.h"
#include "libc.h"
#include "debug.h"
#include "hud.h"

// Declared as taking stereo as u16 (the definition takes s16): the shipped code in this file needs it.
s32 Sound_SetStereo_80087D3C(u16 stereo);

// Declared as taking p as u8 * (Sony's declaration in libgpu.h: void SetDrawMove(DR_MOVE *p, RECT *rect, int x, int
// y)): the shipped code in this file needs it.
extern void SetDrawMove(u8 *, RECT *, s32, s32);

#define TPS(tp, px, py, puv, pclut, pwh)                       \
    ((TSprt *)p)->len = 5;                                     \
    ((TSprt *)p)->tpage = tp;                                  \
    ((TSprt *)p)->code = 0x65;                                 \
    ((TSprt *)p)->x = px;                                      \
    ((TSprt *)p)->y = py;                                      \
    ((TSprt *)p)->wh = pwh;                                    \
    ((TSprt *)p)->uv = puv;                                    \
    ((TSprt *)p)->clut = pclut;                                \
    addpDrawBackground(&buf->ot[4095], p);                                  \
    p += sizeof(TSprt);

#define SCR_SV (&scr->sv)

#define SCR_V (&scr->v)

#define CLAMP(v) ((v) < -0x7F ? -0x7F : ((v) > 0x7F ? 0x7F : (v)))

typedef struct {
    u8 pad0[0x74];
} Model;

typedef struct {
    u8 tag[3];
    u8 len;
    u32 tpage;
    u8 r, g, b, code;
    s16 x, y;
    u16 uv;
    u16 clut;
    s16 w, h;
} SprtT;

typedef struct {
    u8 tag[3];
    u8 len;
    u32 tpage;
    u8 r, g, b, code;
    s16 x, y;
    u16 uv;
    u16 clut;
    u32 wh;
} TSprt;

typedef struct {
    u8 tag[3];
    u8 len;
    u32 rgbc;
    u32 xy;
} Tile1;

typedef struct {
    u8 tag[3];
    u8 len;
    u32 rgbc;
    s16 x, y, w, h;
} Tile;

typedef struct {
    u8 tag[3];
    u8 len;
    u32 mode;
    union { u32 w; u8 b[4]; } color;   // byte 3 the GPU code
    s16 x;
    s16 y;
    u8 u;
    u8 v;
    u16 clut;
    u16 w;
    u16 h;
} Packet;

typedef struct { u8 pad[0x10]; u16 vertsOfs; u16 pad12; u16 primsOfs; u16 pad16; } Hdr; // vertsOfs / primsOfs: word offsets of the vertex array and the primitive list from the header

typedef struct { Hdr *model; Hdr *colors; u32 *prims; u32 *verts; } Out; // same layout as the first 0x10 bytes of RoomModel (include/roommodel.h:10-13)

typedef struct {
    u8 pad0[0x20];
} Obj20;

typedef struct {
    u16 a;
    u16 b;
} Pair;

typedef struct {
    u8 tag[3], len;
    union { u32 w; u8 b[4]; } color;   // byte 3 the GPU code
    s16 x0, y0, x1, y1, x2, y2, x3, y3, x4, y4;
    u32 term;
} Line5;

typedef struct {
    u8 tag[3], len;
    union { u32 w; u8 b[4]; } color;   // byte 3 the GPU code
    s16 x, y, w, h;
} DrawBoxTile;

typedef struct {
    u8 pad[0x20];
    SVECTOR v;
} Scratch;

typedef struct Point16 {
    s16 x;
    s16 pad2;
    s16 y;
    s16 pad6;
} Point16;

typedef struct {
    s32 x;
    s32 y;
} Vec2i;

typedef struct {
    s32 pad0[16];
    s32 aX;
    s32 aY;
    s32 pad1[2];
    s32 bX;
    s32 bY;
} SpawnPlayerShotTwinScratch;

typedef struct {
    u8 tag[3], len;
    u8 r0, g0, b0, code;
    s16 x0, y0;
    u16 uv0, clut;
    s16 x1, y1;
    u16 uv1, tpage;
    s16 x2, y2;
    u16 uv2, pad2;
    s16 x3, y3;
    u16 uv3, pad3;
} PolyG4;

typedef struct {
    u8 tag[3], len;
    u32 mode;
    union { u32 w; u8 b[4]; } color;   // byte 3 the GPU code
    s16 x, y;
    u16 uv;
    u16 clut;
    u32 wh;
} UpdateEnemyShotsPacket;

typedef struct {
    s32 pts;
    void *str;
} Award;

typedef struct {
    Vec2s sxy;
    s16 sz;
    s16 pad;
} Vert;

typedef struct {
    u8 pad0[8];
    u8 *prims;
} DrawModelFlashModel;

typedef struct {
    u8 pad0[0x3CC];
    Vec2s sxy[4];
    s32 otz;
    s32 opz;
    s32 opz2;
    u8 pad3E8[4];
    s16 idx[4];
    u8 pad3F4[0];
    u8 flags;
} DrawModelFlashScratch;

typedef struct {
    u8 tag[3];
    u8 len;
    u8 r0, g0, b0, code;
    u32 xy0;
    u32 xy1;
    u32 xy2;
    u32 xy3;
} PolyF4;

typedef struct {
    u8 tag[3], len;
    u32 mode;
    u8 r, g, b, code;
    s16 x, y;
    u16 uv, clut;
    u32 size;
} DrawLifeIconPacket;

typedef struct {
    s16 mode;                           // GalaxyPlayState.mode: 1 = how-to demo
} State;

typedef struct {
    char pad0[0x20];
    SVECTOR rot;
    SVECTOR scale;
    char pad30[0x10];
    VECTOR sv;
} UpdateEnemy4Scratch;

typedef struct UpdateEnemy5Scratch {
    u8 pad00[0x20];
    SVECTOR rot;
    SVECTOR scl;
    SVECTOR vec;
} UpdateEnemy5Scratch;

typedef struct {
    u8 tag[3], len;
    u32 mode;
    u8 r, g, b, code;
    u32 xy;
    u16 uv;
    u16 clut;
    u32 wh;
} DrawEdgeWarningsPacket;

typedef struct {
    u8 tag[3], len;
    union { u32 w; u8 b[4]; } color;   // byte 3 the GPU code
    s16 x0, y0, x1, y1, x2, y2, x3, y3;
} DrawSegmentDigitPolyF4;

typedef struct {
    u8 tag[3], len;
    u8 r0, g0, b0, code;
    s16 x0, y0;
    s16 x1, y1;
    s16 x2, y2;
    s16 x3, y3;
    s16 x4, y4;
    u32 pad;
} LineF5;

typedef struct { u8 pad[0x20]; SVECTOR sv; u8 pad28[0x18]; VECTOR v; } ScrD5;

typedef struct Entity1 Entity1;

typedef struct Entity {
    u8 pad0[0x5C];
    s16 unk5C;
    u8 pad5E[0x7F - 0x5E];
    s8 unk7F;
    s8 unk80;
    u8 pad81[0x88 - 0x81];
    Entity1 *unk88;
    u8 pad8C[0xB0 - 0x8C];
    s16 unkB0;
} Entity;

// Declared as returning void and taking r as s32 and m as UpdateEnemy4Scratch * (Sony's declaration in libgte.h: MATRIX
// *RotMatrixX(s32 r, MATRIX *m)): the shipped code in this file needs it.
extern void RotMatrixX(s32, UpdateEnemy4Scratch *);

// Declared as returning void and taking m1 as UpdateEnemy4Scratch * (Sony's declaration in libgte.h: MATRIX
// *MulMatrix(MATRIX *m0, MATRIX *m1)): the shipped code in this file needs it.
extern void MulMatrix(MATRIX *, UpdateEnemy4Scratch *);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
GalaxyEnemy D_8013F458_enemies[16];
GalaxyPlayState D_8013F420_playState;
s32 *D_8013FDA0_highScores;
GalaxyPlayers D_8013FC38_players;
extern GalaxyPlayer D_8013FC48_playersPl[];
u8 D_8013EAD0_str1P[4] = "1P";
char D_8013EAD4_strPress[] = "PRESS";
char D_8013EADC_strStartButton[] = "START BUTTON";
u8 D_8013EAEC_str2P[] = "2P";
char D_8013EAF0_strPressStartButton[] = "PRESS START BUTTON";
u8 D_8013EE38_strReady[] = "READY";
u8 D_8013EE40_strGo[] = "GO!";
GalaxyBody D_8013FDB0_ships[2];
extern Model D_8013FE10_shipDir[];
s32 D_8013F020_bgScroll = 0;
u8 D_8013EB04_strScoreReset[] = "SCORE RESET";
u8 D_8013EB10_strYes[] = "YES";
u8 D_8013EB14_strNo[] = "NO";
u8 D_8013EB18_str1PVibration[] = "1P VIBRATION";
u8 D_8013EB28_strOn[] = "ON";
u8 D_8013EB2C_strOff[] = "OFF";
u8 D_8013EB30_str2PVibration[] = "2P VIBRATION";
u8 D_8013EB40_strStereo[] = "STEREO";
u8 D_8013EB48_strMono[] = " MONO ";
u8 D_8013EB50_strReturn[] = "RETURN";
const char D_8013EBA0_strNormalPlay[] = "NORMAL PLAY";
const char D_8013EBAC_strTimeAttack[] = "3 MINUTE TIME ATTACK";
u8 D_8013EBC4_strHowTo[] = "HOW TO";
u8 D_8013EBCC_strOption[] = "OPTION";
u8 D_8013EBD4_strExit[] = "EXIT";
u8 D_8013EBDC_strExitQ[] = "EXIT?";
// Ends here: the 0x44 bytes after it (to D_8013F088_glyphWidths) look like strings in the overlay's glyph code;
// no name, pointer or relocation in any image reaches them.
LoadEntry D_8013F024_loadList[] = {
    { 0x124, 2, 0x80146000 }, { 87, 1, 0x80154000 }, { 88, 0, 0x80154000 }, { 0, -1, 0 },
};
RECT D_8013EC18_clearRect = { 0, 0, 640, 480 };
GalaxyStar *D_8013FCB8_stars;
u8 D_8013F088_glyphWidths[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 12, 13, 15, 10, 10,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 13, 15, 9, 11, 15, 11, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 12, 15, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 10, 12, 13, 15, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 12, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 13, 13, 15, 15, 15, 13, 13, 15, 15, 15, 15, 15, 15,
    13, 15, 15, 15, 15, 15, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 11, 11, 15, 15, 15, 13, 13, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 5, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 12, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 13, 13, 13, 13, 13, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 13, 13, 13, 13, 13, 5,
};
GalaxyText D_8013FCC0_text;
extern GalaxyPopup D_8013FCD8_scorePopups[];
GalaxyBody D_8013FEA0_enemyTemplates[5];
extern Obj20 D_80140240_stickModels[];
Pair D_8013F188_enemyHitsAndRadius[] = { { 16, 96 }, { 20, 156 }, { 20, 156 }, { 32, 156 }, { 2, 156 } };
u8 D_8013EE24_strDataInit[] = "Garaxy Data Init.\n";
GalaxyTargets D_8013FC18_enemyTargets;
u8 D_8013FBD8_enemyGrid[8][8];
u8 D_8013EE44_strPause[] = "PAUSE";
u8 D_8013EE4C_strContinue[] = "CONTINUE";
// [0] is D_8013FD20_playerShots, [1] is D_8013FD24_enemyShots: the pair is
// addressed from one base here.
GalaxyShot *D_8013FD20_playerShots[2];
extern GalaxyShot *D_8013FD24_enemyShots;
extern s32 D_8013F430_level;
extern s32 D_8013FC30_kills;
// Type 5's text pointer is also D_8013F1C0_waveScriptLoop's first word (the wave script's restart address).
Award D_8013F19C_enemyAwards[5] = {
    { 200, "200" }, { 400, "400" }, { 800, "800" }, { 5024, "5024" }, { 100, "100" },
};
extern s32 D_8013FC20_targetCentre;
extern s32 D_8013FDD4_ship0PosX;
extern s32 D_8013FE48_ship1PosX;
extern s32 D_8013F424_spawnDir;
u8 D_8013EEFC_strPlayer1[] = "PLAYER 1";
u8 D_8013EF08_strPlayer2[] = "PLAYER 2";
u8 D_8013EF14_strHighScore[] = "HIGH SCORE";
u8 D_8013F1C4_waveScript[] = {
    3, 0, 0, 64, 6, 0, 0, 0, 7, 0, 0, 0, 4, 0, 40, 1, 1, 4, 240, 129, 1, 4, 16, 129, 1, 3, 236, 129, 1, 3, 20, 129,
    1, 4, 224, 129, 1, 4, 32, 129, 1, 4, 208, 129, 1, 4, 48, 129, 1, 3, 196, 129, 1, 3, 60, 129, 1, 4, 192, 129, 1,
    4, 64, 129, 2, 0, 0, 0, 3, 0, 0, 192, 4, 0, 40, 1, 1, 4, 240, 127, 1, 4, 16, 127, 1, 3, 236, 127, 1, 3, 20,
    127, 1, 4, 224, 127, 1, 4, 32, 127, 1, 4, 208, 127, 1, 4, 48, 127, 1, 3, 196, 127, 1, 3, 60, 127, 1, 4, 192,
    127, 1, 4, 64, 127, 2, 0, 0, 0, 6, 0, 0, 0, 7, 0, 0, 0, 4, 0, 40, 1, 4, 0, 40, 1, 3, 0, 64, 0, 1, 4, 129, 211,
    1, 4, 129, 15, 3, 0, 192, 0, 1, 4, 127, 241, 1, 4, 127, 45, 3, 0, 64, 0, 1, 3, 129, 30, 1, 3, 129, 226, 3, 0,
    192, 0, 1, 3, 127, 45, 1, 3, 127, 241, 3, 0, 64, 0, 1, 4, 129, 45, 1, 4, 129, 241, 3, 0, 192, 0, 1, 4, 127, 45,
    1, 4, 127, 241, 2, 0, 0, 0, 4, 0, 40, 1, 1, 0, 224, 129, 1, 1, 32, 129, 1, 1, 32, 129, 1, 0, 224, 129, 1, 0,
    64, 129, 1, 1, 192, 129, 1, 1, 192, 129, 1, 0, 64, 129, 2, 0, 0, 0, 6, 0, 0, 0, 7, 0, 0, 0, 4, 0, 40, 1, 4, 0,
    40, 1, 1, 0, 129, 0, 1, 0, 129, 0, 1, 2, 127, 0, 1, 2, 127, 0, 1, 0, 129, 32, 1, 0, 129, 32, 1, 2, 127, 32, 1,
    2, 127, 32, 2, 0, 0, 0, 4, 0, 40, 1, 1, 0, 0, 129, 1, 0, 0, 129, 1, 0, 0, 127, 1, 0, 0, 127, 1, 0, 0, 129, 1,
    0, 0, 127, 2, 0, 0, 0, 6, 0, 0, 0, 7, 0, 0, 0, 4, 0, 40, 1, 4, 0, 40, 1, 1, 0, 0, 129, 1, 0, 0, 127, 1, 0, 129,
    0, 1, 0, 127, 0, 1, 0, 0, 129, 1, 0, 127, 0, 2, 0, 0, 0, 4, 0, 40, 1, 1, 0, 80, 129, 1, 0, 80, 129, 1, 0, 200,
    127, 1, 0, 200, 127, 1, 0, 80, 129, 1, 0, 200, 127, 2, 0, 0, 0, 255, 0, 0, 0,
};
u8 D_8013EF20_strLevel000[] = "LEVEL 000";
// D_8013F1C4_waveScript - 4: D_8013F19C_enemyAwards[4]'s text pointer, which the wave script restarts from.
extern GalaxyWaveCmd D_8013F1C0_waveScriptLoop[];
GalaxyPowerUp D_8013FD30_powerUps[5];
u8 D_8013EF2C_str500[] = "500";
extern s16 D_8013F442_playMode;
u8 D_8013FD6C_edgeWarnings[4];
// digits 0-9, then 0xA (the clock's colon)
// Ends here: the 0x2F bytes after it (to D_8013F417_howToStickX) are not part of it; no name, pointer or relocation in any image reaches them.
u32 D_8013F3BC_segmentMasks[11] = { 231, 68, 189, 221, 94, 219, 251, 69, 255, 95, 0x300 };
u8 D_8013F36C_segmentLines[][8] = {
    { 2, 0, 62, 0, 18, 16, 46, 16 }, { 0, 2, 16, 18, 0, 46, 16, 38 }, { 48, 18, 64, 2, 48, 38, 64, 46 },
    { 18, 40, 46, 40, 2, 48, 62, 48 }, { 2, 48, 62, 48, 18, 56, 46, 56 }, { 0, 50, 16, 58, 0, 94, 16, 78 },
    { 48, 58, 64, 50, 48, 78, 64, 94 }, { 18, 80, 46, 80, 2, 96, 62, 96 }, { 20, 20, 44, 20, 20, 36, 44, 36 },
    { 20, 60, 44, 60, 20, 76, 44, 76 },
};
extern RoomModel D_80140260_stickBaseModel[];
GalaxyPointer D_8013FD70_howToPointer;
extern s32 D_8013FD74_howToPointerState;
extern s16 D_8013FD36_powerUp0Kind;
u8 D_8013EF30_strMove[] = "MOVE";
u8 D_8013EF38_strLeftStick[] = "LEFT STICK";
u8 D_8013EF44_strShoot[] = "SHOOT";
u8 D_8013EF4C_strRightStick[] = "RIGHT STICK";
u8 D_8013EF58_strPowerUp[] = "POWER UP";
extern u8 D_8013FC55_pl0State;
s8 D_8013F417_howToStickX = 0;
s8 D_8013F418_howToStickY;
s8 D_8013F419_howToAimX;
s8 D_8013F41A_howToAimY;
u8 D_8013EF64_str200Points[] = "... 200 POINTS";
u8 D_8013EF74_str400Points[] = "... 400 POINTS";
u8 D_8013EF84_str800Points[] = "... 800 POINTS";
u8 D_8013EF94_strUnknownPoints[] = "... ??? POINTS";
u8 D_8013EFA4_str100Points[] = "... 100 POINTS";
char D_8013EFCC_strPressToSkip[] = "PRESS       TO SKIP";
GalaxyTally D_8013FD80_bonusTally;
extern s32 D_8013FCAC_pl1Level;
u8 D_8013EFE0_strBonus[] = "BONUS";
u8 D_8013EFE8_strX[] = "X";
u8 D_8013EFEC_strLevel[] = "LEVEL";
u8 D_8013EFF4_strScore[] = "SCORE";
GalaxyGameOver D_8013FD98_gameOverState;
char D_8013EFFC_strGameOver[] = "GAME OVER";
const char D_8013F008_strHighScores[] = "HIGH SCORES";

static inline void addpOptionMenu(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

static inline void addpm(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

static inline void addpmm(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

static inline void addpsm(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

static inline void addpDrawBackground(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

static inline void addp(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

void GalaxyMonkey_InitStars_801378B4(void);
void GalaxyMonkey_DrawBackground_80137974(void);
void GalaxyMonkey_SetTextPalette_80138390(s32 pal);
void GalaxyMonkey_DrawText_801383A8(s32 x, s32 y, u8 *text, s32 color);
void GalaxyMonkey_DrawSmallText_8013850C(s32 x, s32 y, u8 *text, s32 color);
void GalaxyMonkey_InitAssets_80138634(void);
void GalaxyMonkey_Play_80138C70(void);
s32 GalaxyMonkey_PauseMenu_801390D8(void);
void GalaxyMonkey_AllocShots_80139484(void);
void GalaxyMonkey_ClearPlayerShots_801394C0(void);
void GalaxyMonkey_ClearEnemyShots_801394E4(void);
void GalaxyMonkey_SetSpreadRotation_80139880(s32 flip);
void GalaxyMonkey_UpdatePlayerShots_801398C8(void);
void GalaxyMonkey_UpdateEnemyShots_80139AB4(void);
void GalaxyMonkey_UpdateShips_80139C38(void);
void GalaxyMonkey_CheckShipHits_80139FC0(s32 idx);
void GalaxyMonkey_ClearEnemies_8013A2DC(void);
void GalaxyMonkey_UpdateEnemies_8013A588(void);
void GalaxyMonkey_SetEnemyTargets_8013A70C(void);
void GalaxyMonkey_DrawModelFlash_8013A900(u32 *ot, Vert *v, DrawModelFlashModel *m);
void GalaxyMonkey_ResetPlayer_8013AE5C(s32 player);
void GalaxyMonkey_RespawnShip_8013AEA4(s32 player);
void GalaxyMonkey_DrawShip_8013AF54(GalaxyBody *ship);
void GalaxyMonkey_ShipFlyIn_8013B000(s32 player);
void GalaxyMonkey_DrawHud_8013B18C(void);
DrawLifeIconPacket *GalaxyMonkey_DrawLifeIcon_8013B484(s32 x, s32 y);
void GalaxyMonkey_ResetWaveScript_8013B4F4(void);
void GalaxyMonkey_RunWaveScript_8013B570(void);
void GalaxyMonkey_ClearPowerUps_8013B8D0(void);
void GalaxyMonkey_SpawnPowerUp_8013B8F8(s16 kind, s16 *pos, s16 *vel);
void GalaxyMonkey_UpdatePowerUps_8013B96C(void);
void GalaxyMonkey_CollectPowerUps_8013BB00(s32 player);
void GalaxyMonkey_UpdateEnemy1_8013BC68(GalaxyBody *it);
void GalaxyMonkey_UpdateEnemy2_8013BE9C(GalaxyBody *it);
void GalaxyMonkey_UpdateEnemy3_8013C124(GalaxyBody *it);
void GalaxyMonkey_UpdateEnemy4_8013C3A8(GalaxyBody *e);
void GalaxyMonkey_UpdateEnemy5_8013C630(GalaxyBody *actor);
void GalaxyMonkey_ClearEdgeWarnings_8013C830(void);
void GalaxyMonkey_SetEdgeWarning_8013C83C(s32 edge, s8 warn);
void GalaxyMonkey_DrawEdgeWarnings_8013C850(void);
void GalaxyMonkey_UpdateClock_8013CC30(void);
void GalaxyMonkey_HowTo_8013DBB4(void);
void GalaxyMonkey_ResetGameOver_8013E738(void);
s32 GalaxyMonkey_GameOver_8013E754(void);
void GalaxyMonkey_Vibrate_8013E8AC(s32 player, s32 motor, u8 power, s16 time);
void GalaxyMonkey_UpdateVibration_8013E908(void);
void GalaxyMonkey_DrawSegmentNumber_8013E978(s32 x, s32 y, s32 num);
void GalaxyMonkey_DrawHighScores_8013EA18(void);

// ---- Explosions and high scores -------------------------------------------

// A packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    DR_TPAGE *tpage;
    DrawSegmentDigitPolyF4 *drawSegmentDigitPolyF4;
    LINE_F2 *lineF2;
    LineF5 *lineF5;
} PacketCursor;

void GalaxyMonkey_ExplodeAllEnemies_80136000(void) {
    s32 i;
    SVECTOR pos;
    
    for (i=0;i<16;i++) {
        if (D_8013F458_enemies[i].type) {
            GalaxyBody* p = &D_8013F458_enemies[i].body;
            pos.vx = p->posX >> 1;
            pos.vy = p->posY >> 1;
            pos.vz = p->posZ >> 1;
            Effect_Spawn_80069918(EFFECT_FLASH_YELLOW, &pos);
            D_8013F458_enemies[i].type = 0;
        }
    }
}

void GalaxyMonkey_ResetHighScores_8013609C(void) {
    D_8013F420_playState.hiNormal = 50000;
    D_8013F420_playState.hiTimeAttack = 20000;
    D_8013FDA0_highScores[1] = 50000;
    D_8013FDA0_highScores[2] = 20000;
}

void GalaxyMonkey_SaveHighScores_801360C8(void) {
    D_8013FDA0_highScores[1] = D_8013F420_playState.hiNormal;
    D_8013FDA0_highScores[2] = D_8013F420_playState.hiTimeAttack;
}

// ---- Pads -----------------------------------------------------------------

void GalaxyMonkey_ReadPads_801360F0(void) {
    PadRecv *p0;
    PadRecv *p1;
    s32 i;
    s32 val0;
    s32 val1;
    s32 old0;
    s32 old1;
    s32 stick0;
    s32 stick1;

    for (i = 0; i < 2; i++) {
        D_8013FC38_players.pl[i].recv = &D_800E5390_padBufs[i];

        if (D_800E5390_padBufs[i].id != 0x73) {
            D_800E5390_padBufs[i].status = PADRECV_NONE;
            D_800E5390_padBufs[i].btn[0] = 0xFF;
            D_800E5390_padBufs[i].btn[1] = 0xFF;
        }
    }

    p0 = D_8013FC48_playersPl[0].recv;
    val0 = ~((p0->btn[0] << 8) | p0->btn[1]);

    if (p0->status != PADRECV_NONE) {
        stick0 = p0->lx - 0x80;
        if (stick0 >= 0x79) {
            val0 |= 0x2000;
        } else if (stick0 < -0x78) {
            val0 |= 0x8000;
        }

        stick0 = p0->ly - 0x80;
        if (stick0 >= 0x79) {
            val0 |= 0x4000;
        } else if (stick0 < -0x78) {
            val0 |= 0x1000;
        }
    }

    old0 = D_8013FC38_players.held1;
    D_8013FC38_players.held1 = val0;
    D_8013FC38_players.changed1 = old0 ^ val0;

    p1 = D_8013FC38_players.pl[1].recv;
    val1 = ~((p1->btn[0] << 8) | p1->btn[1]);

    if (p1->status != PADRECV_NONE) {
        stick1 = p1->lx - 0x80;
        if (stick1 >= 0x79) {
            val1 |= 0x2000;
        } else if (stick1 < -0x78) {
            val1 |= 0x8000;
        }

        stick1 = p1->ly - 0x80;
        if (stick1 >= 0x79) {
            val1 |= 0x4000;
        } else if (stick1 < -0x78) {
            val1 |= 0x1000;
        }
    }

    old1 = D_8013FC38_players.held2;
    D_8013FC38_players.held2 = val1;
    D_8013FC38_players.changed2 = old1 ^ val1;

    GalaxyMonkey_UpdateVibration_8013E908();
}

s32 GalaxyMonkey_SetupPadActuators_8013628C(s32 mode, s32 port, s32 padid) {
    s32 i, n, t;

    if (mode == 0) {
        PadSetAct(padid, D_8013FC38_players.pl[port].motor, 2);

        for (i = 0; i < 6; i++) {
            D_8013FC38_players.pl[port].actAlign[i] = 0xFF;
        }

        D_8013FC38_players.pl[port].padFlags = 0;
        return 0;
    }

    if (!(D_8013FC38_players.pl[port].padFlags & GALAXY_PAD_MAIN_MODE_SET)) {
        if (PadInfoMode(padid, InfoModeCurID, 0) != 7) {
            n = PadInfoMode(padid, InfoModeIdTable, -1);
            for (i = 0; i < n; i++) {
                if (PadInfoMode(padid, InfoModeIdTable, i) == 7) {
                    if (PadSetMainMode(padid, i, 3)) {
                        D_8013FC38_players.pl[port].padFlags = GALAXY_PAD_MAIN_MODE_SET;
                    }

                    return 0;
                }
            }

            return -1;
        }

        if (PadSetMainMode(padid, PadInfoMode(padid, InfoModeCurExOffs, 0), 3)) {
            D_8013FC38_players.pl[port].padFlags = GALAXY_PAD_MAIN_MODE_SET;
        }

        return 0;
    }

    n = PadInfoAct(padid, -1, 0);
    for (i = 0; i < n; i++) {
        t = PadInfoAct(padid, i, InfoActFunc);
        if (t == 1) {
            switch (PadInfoAct(padid, i, InfoActSub)) {
            case 2:
                D_8013FC38_players.pl[port].actAlign[0] = i;
                break;
            case 1:
                D_8013FC38_players.pl[port].actAlign[1] = i;
                break;
            }
        }
    }

    if (PadSetActAlign(padid, D_8013FC38_players.pl[port].actAlign)) {
        D_8013FC38_players.pl[port].padFlags |= GALAXY_PAD_ACT_ALIGNED;
    }

    return 0;
}

void GalaxyMonkey_PollPadState_801364EC(void) {
    s32 i;
    s32 idx;
    s32 r;

    for (i = 0; i < 2; i++) {
        idx = i * 0x10;
        r = PadGetState(idx);
        switch (r) {
        case PadStateDiscon:
            GalaxyMonkey_SetupPadActuators_8013628C(0, i, idx);
            break;
        case PadStateFindCTP1:
            if (D_800E5390_padBufs[i].id != 0x73) {
                D_800E5390_padBufs[i].status = PADRECV_NONE;
                D_800E5390_padBufs[i].id = 0;
            }
            break;
        case PadStateFindPad:
            if (!(D_8013FC38_players.pl[i].padFlags & GALAXY_PAD_MAIN_MODE_SET)) {
                GalaxyMonkey_SetupPadActuators_8013628C(0, i, idx);
            }
            break;
        case PadStateStable:
            if (D_8013FC38_players.pl[i].padFlags != (GALAXY_PAD_MAIN_MODE_SET | GALAXY_PAD_ACT_ALIGNED)) {
                GalaxyMonkey_SetupPadActuators_8013628C(1, i, idx);
            }
            break;
        }
    }
}

void GalaxyMonkey_VSyncCallback_801365E8(void) {
    Snd_Tick_8009BB70();
    Sound_ClearFrameSE_80088650();
}

// ---- Menus and the main loop ----------------------------------------------

void GalaxyMonkey_DrawJoinText_80136610(void) {
    GalaxyMonkey_SetTextPalette_80138390(0);
    GalaxyMonkey_DrawText_801383A8(0x60, 0x3C, D_8013EAD0_str1P, 0x808080);

    if (D_8013FC38_players.pl[0].state == GALAXY_PLAYER_STATE_OUT) {
        GalaxyMonkey_DrawText_801383A8(0x50, 0x7E, D_8013EAD4_strPress, 0x808080);
        GalaxyMonkey_DrawText_801383A8(0x26, 0x8A, D_8013EADC_strStartButton, 0x808080);
    }

    GalaxyMonkey_SetTextPalette_80138390(1);
    GalaxyMonkey_DrawText_801383A8(0x108, 0x3C, D_8013EAEC_str2P, 0x808080);

    if (D_8013FC38_players.pl[1].state == GALAXY_PLAYER_STATE_OUT) {
        GalaxyMonkey_DrawText_801383A8(0xFC, 0x7E, D_8013EAD4_strPress, 0x808080);
        GalaxyMonkey_DrawText_801383A8(0xD2, 0x8A, D_8013EADC_strStartButton, 0x808080);
    }

    if (D_800EC410_game.frame & 0x20) {
        GalaxyMonkey_SetTextPalette_80138390(2);
        GalaxyMonkey_DrawSmallText_8013850C(0x78, 0xC8, D_8013EAF0_strPressStartButton, 0x808080);
    }
}

void GalaxyMonkey_JoinScreen_80136744(void) {
    s32 i;
    s32 x;
    OtBuf *b = D_800EC490_gameDbOt;
    GalaxyBody *p;
    Model *q;
    s32 f;
    Model *m;
    Model *mb = D_8013FE10_shipDir;

    while (1) {
        // dead stores: they raise f's reference count so the register allocation
        // comes out as the original (fewer than 11 = different registers; the
        // f = 0 below is needed too); needed for the byte match
        f = 1; f = 2; f = 3; f = 4; f = 5; f = 6; f = 7; f = 8; f = 9; f = 10; f = 11;
        GalaxyMonkey_ReadPads_801360F0();
        GalaxyMonkey_PollPadState_801364EC();
        D_800EC410_game.frame++;
        i = 0;
        m = mb;
        Gfx_SwapBuffers_8005DF78();
        DebugText_Reset_8008C470();
        Matrix_Identity_8004639C(&D_800E7980_viewMatrix);
        CompMatrix(&D_800AF180_aspectMatrix, &D_800E7980_viewMatrix, &D_800E7980_viewMatrix);

        for (x = -0xFA; i < 2; i++) {
            f = 0;
            p = &D_8013FDB0_ships[i];
            q = m++;
            p->posX = x;
            x += 0x1F4;
            p->posY = 0xC0;
            p->posZ = 0x3D8;
            p->dir.vx = 0;
            p->dir.vy = 0;
            p->dir.vz = -0x1000;
            Matrix_FromDirXZ_80014824((u16 *)q, (u16 *)p->boneMats);
            D_800F4BF0_boneAngles[0].vx = 0;
            f = D_800EC410_game.frame;
            D_800F4BF0_boneAngles[0].vy = f << 3;
            D_800F4BF0_boneAngles[0].vz = 0;
            D_800F4BF0_boneAngles[1].vx = 0;
            D_800F4BF0_boneAngles[1].vy = f << 5;
            D_800F4BF0_boneAngles[1].vz = 0;
            D_800F4BF0_boneAngles[2].vx = 0;
            D_800F4BF0_boneAngles[2].vy = -f << 6;
            D_800F4BF0_boneAngles[2].vz = 0;
            Model_BuildBoneMats_80015524((SkinnedModel *)p, 1);
            Model_ProjectVerts_80016A80((SkinnedModel *)p);
            Model_Draw_80017CF4(D_800EC410_game.ot, D_800E7DC0_projVerts, (BoundModel *)p);
        }

        D_8013F020_bgScroll = 0;
        GalaxyMonkey_DrawBackground_80137974();
        GalaxyMonkey_DrawJoinText_80136610();
        DrawSync(0);
        VSync(0);
        PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
#ifdef APE_NATIVE
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
#else
        DrawOTag((u32 *)(D_800EC410_game.bufIdx * 0x4078 + PTOI(u32, b)+ 0x3FFC));
#endif
        Cd_Manage_800125B8();

        if ((D_8013FC38_players.held1 & D_8013FC38_players.changed1) & 0x860) {
            if (D_8013FC38_players.pl[0].state == GALAXY_PLAYER_STATE_RESPAWN) {
                break;
            }

            D_8013FC38_players.pl[0].state = GALAXY_PLAYER_STATE_RESPAWN;
        }

        if ((D_8013FC38_players.held2 & D_8013FC38_players.changed2) & 0x860) {
            if (D_8013FC38_players.pl[1].state == GALAXY_PLAYER_STATE_RESPAWN) {
                break;
            }

            D_8013FC38_players.pl[1].state = GALAXY_PLAYER_STATE_RESPAWN;
        }
    }

    D_8013F420_playState.joined = 0;

    if (D_8013FC38_players.pl[0].state) {
        D_8013F420_playState.joined = 1;
    }

    if (D_8013FC38_players.pl[1].state) {
        D_8013F420_playState.joined |= 2;
    }

    if (D_8013F420_playState.mode == GALAXY_MODE_NORMAL) {
        D_8013F420_playState.hiScore = D_8013F420_playState.hiNormal;
    } else {
        D_8013F420_playState.hiScore = D_8013F420_playState.hiTimeAttack;
    }
}

void GalaxyMonkey_OptionMenu_80136A34(void) {
    s32 sel;
    s32 pad;
    s32 col;
    SprtT *p;
    u8 *vibText;

    sel = 0;

    while (1) {
        Gfx_SwapBuffers_8005DF78();
        GalaxyMonkey_ReadPads_801360F0();
        GalaxyMonkey_PollPadState_801364EC();
        pad = (D_8013FC38_players.held1 & D_8013FC38_players.changed1) | (D_8013FC38_players.held2 & D_8013FC38_players.changed2);
        DebugText_Reset_8008C470();
        p = (SprtT *)D_800EC410_game.prim;
        setlen(p, 5);
        p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        p->x = 0x40;
        p->y = 0x18;
        p->w = 0x100;
        p->h = 0x6E;
        p->tpage = _get_mode(0, 1, getTPage(0, 1, 576, 256));
        p->uv = 0;
        p->clut = 0x3A37;
        addpm(D_800EC410_game.ot, p);
        p++;
        D_800EC410_game.prim = p;
        GalaxyMonkey_DrawBackground_80137974();
        vibText = D_8013EB18_str1PVibration;

        if (pad & 0x4000) {
            sel++;
            Sound_PlaySE_800878D0(0);
        }

        if (pad & 0x1000) {
            sel--;
            Sound_PlaySE_800878D0(0);
        }

        if (sel >= 6) {
            sel = (sel % 2) | 0x10;
            GalaxyMonkey_SetTextPalette_80138390(1);
            GalaxyMonkey_DrawText_801383A8(0x7E, 0x9E, D_8013EB04_strScoreReset, 0x808080);
            GalaxyMonkey_SetTextPalette_80138390(0);
            GalaxyMonkey_DrawText_801383A8(0xAE, 0xAC, D_8013EB10_strYes, sel == 0x10 ? 0x808080 : 0x202020);
            GalaxyMonkey_DrawText_801383A8(0xB4, 0xBA, D_8013EB14_strNo, sel == 0x11 ? 0x808080 : 0x202020);
        } else {
            sel = (sel + 5) % 5;
            GalaxyMonkey_SetTextPalette_80138390(0);
            col = 0x202020;

            if (sel == 0) {
                col = 0x808080;
            }

            GalaxyMonkey_DrawText_801383A8(0x66, 0x94, vibText, col);
            GalaxyMonkey_DrawText_801383A8(0x10E, 0x94, D_8013FC38_players.pl[0].vibration ? D_8013EB28_strOn : D_8013EB2C_strOff, col);
            col = 0x202020;

            if (sel == 1) {
                col = 0x808080;
            }

            GalaxyMonkey_DrawText_801383A8(0x66, 0xA2, D_8013EB30_str2PVibration, col);
            GalaxyMonkey_DrawText_801383A8(0x10E, 0xA2, D_8013FC38_players.pl[1].vibration ? D_8013EB28_strOn : D_8013EB2C_strOff, col);
            col = 0x202020;

            if (sel == 2) {
                col = 0x808080;
            }

            GalaxyMonkey_DrawText_801383A8(0x9C, 0xB0, D_800F4410_gameHi.stereo ? D_8013EB40_strStereo : D_8013EB48_strMono, col);
            GalaxyMonkey_DrawText_801383A8(0x7E, 0xBE, D_8013EB04_strScoreReset, sel == 3 ? 0x808080 : 0x202020);
            {
                s32 c = 0x202020;

                if (sel == 4) {
                    c = 0x808080;
                }

                GalaxyMonkey_DrawText_801383A8(0x9C, 0xCC, D_8013EB50_strReturn, c);
            }
        }

        DrawSync(0);
        VSync(0);
        PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
        Cd_Manage_800125B8();

        switch (sel) {
        case 0:
            if (pad & 0xA060) {
                Sound_PlaySE_800878D0(0);
                D_8013FC38_players.pl[0].vibration ^= 1;
            }
            break;
        case 1:
            if (pad & 0xA060) {
                Sound_PlaySE_800878D0(0);
                D_8013FC38_players.pl[1].vibration ^= 1;
            }
            break;
        case 2:
            if (pad & 0xA860) {
                D_800F4410_gameHi.stereo ^= 1;
                Sound_SetStereo_80087D3C(D_800F4410_gameHi.stereo);
                Sound_PlaySE_800878D0(0);
            }
            break;
        case 3:
            if (pad & 0x860) {
                sel = 0x10;
                Sound_PlaySE_800878D0(0);
            }
            break;
        case 4:
            if (pad & 0x860) {
                Sound_PlaySE_800878D0(0xA5);
                return;
            }
            break;
        case 16:
            if (pad & 0x860) {
                sel = 3;
                GalaxyMonkey_ResetHighScores_8013609C();
                Sound_PlaySE_800878D0(0x6C);
            }
            break;
        case 17:
            if (pad & 0x860) {
                Sound_PlaySE_800878D0(0xA5);
                sel = 3;
            }
            break;
        }
    }
}

// Return value drives Main: 0 = a player joined (join screen, then play), 1 = HOW TO or 601 frames without a new button press (how-to / attract loop), -1 = EXIT (back to the Time Station, mode 0xD).
s32 GalaxyMonkey_TitleMenu_80136F70(void) {
    s32 sel;
    s32 idle;
    s32 pad;
    s32 i;
    s32 t;
    SprtT *p;

    sel = 0;
    idle = 0;
    GalaxyMonkey_ResetPlayer_8013AE5C(0);
    GalaxyMonkey_ResetPlayer_8013AE5C(1);

    do {
        Gfx_SwapBuffers_8005DF78();
        GalaxyMonkey_ReadPads_801360F0();
        GalaxyMonkey_PollPadState_801364EC();
        pad = (D_8013FC38_players.held1 & D_8013FC38_players.changed1) | (D_8013FC38_players.held2 & D_8013FC38_players.changed2);
        if (pad) {
            idle = 0;
        } else {
            idle++;
        }

        D_800EC410_game.frame++;
        DebugText_Reset_8008C470();
        Matrix_Identity_8004639C(&D_800E7980_viewMatrix);
        CompMatrix(&D_800AF180_aspectMatrix, &D_800E7980_viewMatrix, &D_800E7980_viewMatrix);
        p = (SprtT *)D_800EC410_game.prim;
        setlen(p, 5);
        p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        p->x = 0x40;
        p->y = 0x18;
        p->w = 0x100;
        p->h = 0x6E;
        p->tpage = _get_mode(0, 1, getTPage(0, 1, 576, 256));
        p->uv = 0;
        p->clut = 0x3A37;
        addpm(D_800EC410_game.ot, p);
        p++;
        D_800EC410_game.prim = p;
        D_8013F020_bgScroll = 0;
        GalaxyMonkey_DrawBackground_80137974();

        for (i = 0; i < 1; i++) {
            D_8013FDB0_ships[i].posX = rsin(D_800EC410_game.frame * 13) >> 3;
            t = rsin(D_800EC410_game.frame * 12);
            D_8013FDB0_ships[i].posY = t * rsin(D_800EC410_game.frame << 5) >> 15;
            D_8013FDB0_ships[i].posZ = (rsin(D_800EC410_game.frame * 11) >> 4) + 0x3D8;
            D_8013FDB0_ships[i].dir.vx = 0;
            D_8013FDB0_ships[i].dir.vy = 0;
            D_8013FDB0_ships[i].dir.vz = -0x1000;
            Matrix_FromDirXZ_80014824((u16 *)&D_8013FE10_shipDir[i], (u16 *)D_8013FDB0_ships[i].boneMats);
            D_800F4BF0_boneAngles[0].vx = 0;
            D_800F4BF0_boneAngles[0].vy = D_800EC410_game.frame * 8;
            D_800F4BF0_boneAngles[0].vz = 0;
            D_800F4BF0_boneAngles[1].vx = 0;
            D_800F4BF0_boneAngles[1].vy = D_800EC410_game.frame * 32;
            D_800F4BF0_boneAngles[1].vz = 0;
            D_800F4BF0_boneAngles[2].vx = 0;
            D_800F4BF0_boneAngles[2].vy = -D_800EC410_game.frame * 64;
            D_800F4BF0_boneAngles[2].vz = 0;
            Model_BuildBoneMats_80015524((SkinnedModel *)&D_8013FDB0_ships[i], 1);
            Model_ProjectVerts_80016A80((SkinnedModel *)&D_8013FDB0_ships[i]);
            Model_Draw_80017CF4(D_800EC410_game.ot, &D_800E7DC0_projVerts, (BoundModel *)&D_8013FDB0_ships[i]);
        }

        if (pad & 0x4000) {
            sel++;
            Sound_PlaySE_800878D0(0);
        }

        if (pad & 0x1000) {
            sel--;
            Sound_PlaySE_800878D0(0);
        }

        if (sel < 9) {
            sel = (sel + 5) % 5;
            GalaxyMonkey_SetTextPalette_80138390(0);
            GalaxyMonkey_DrawText_801383A8(0x84, 0x94, ((u8 *)&D_8013EBA0_strNormalPlay), sel == 0 ? 0x808080 : 0x202020);
            GalaxyMonkey_DrawText_801383A8(0x4E, 0xA2, ((u8 *)&D_8013EBAC_strTimeAttack), sel == 1 ? 0x808080 : 0x202020);
            GalaxyMonkey_DrawText_801383A8(0xA2, 0xB0, D_8013EBC4_strHowTo, sel == 2 ? 0x808080 : 0x202020);
            GalaxyMonkey_DrawText_801383A8(0xA2, 0xBE, D_8013EBCC_strOption, sel == 3 ? 0x808080 : 0x202020);
            GalaxyMonkey_DrawText_801383A8(0xAE, 0xCC, D_8013EBD4_strExit, sel == 4 ? 0x808080 : 0x202020);
        } else {
            sel = sel % 2 + 10;
            GalaxyMonkey_SetTextPalette_80138390(1);
            GalaxyMonkey_DrawText_801383A8(0xA2, 0x9E, D_8013EBDC_strExitQ, 0x808080);
            GalaxyMonkey_SetTextPalette_80138390(0);
            GalaxyMonkey_DrawText_801383A8(0xAE, 0xAC, D_8013EB10_strYes, sel == 10 ? 0x808080 : 0x202020);
            GalaxyMonkey_DrawText_801383A8(0xB4, 0xBA, D_8013EB14_strNo, sel == 11 ? 0x808080 : 0x202020);
        }

        DrawSync(0);
        VSync(0);
        PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
        Cd_Manage_800125B8();

        switch (sel) {
        case 0:
            {
                GalaxyPlayState *st = &D_8013F420_playState;
                st->mode = GALAXY_MODE_NORMAL;

                if ((D_8013FC38_players.held1 & D_8013FC38_players.changed1) & 0x860) {
                    D_8013FC38_players.pl[0].state = GALAXY_PLAYER_STATE_RESPAWN;
                    Sound_PlaySE_800878D0(0xA5);
                    st->clock = -1;
                } else if ((D_8013FC38_players.held2 & D_8013FC38_players.changed2) & 0x860) {
                    D_8013FC38_players.pl[1].state = GALAXY_PLAYER_STATE_RESPAWN;
                    Sound_PlaySE_800878D0(0xA5);
                    st->clock = -1;
                }
            }
            break;
        case 1:
            {
                GalaxyPlayState *st = &D_8013F420_playState;
                st->mode = GALAXY_MODE_TIME_ATTACK;

                if ((D_8013FC38_players.held1 & D_8013FC38_players.changed1) & 0x860) {
                    D_8013FC38_players.pl[0].state = GALAXY_PLAYER_STATE_RESPAWN;
                    Sound_PlaySE_800878D0(0xA5);
                    st->clock = 0x2328;
                } else if ((D_8013FC38_players.held2 & D_8013FC38_players.changed2) & 0x860) {
                    D_8013FC38_players.pl[1].state = GALAXY_PLAYER_STATE_RESPAWN;
                    Sound_PlaySE_800878D0(0xA5);
                    st->clock = 0x2328;
                }
            }
            break;
        case 2:
            if (pad & 0x860) {
                Sound_PlaySE_800878D0(0xA5);
                return 1;
            }
            break;
        case 3:
            if (pad & 0x860) {
                Sound_PlaySE_800878D0(0xA5);
                GalaxyMonkey_OptionMenu_80136A34();
            }
            break;
        case 4:
            if (pad & 0x860) {
                Sound_PlaySE_800878D0(0xA5);
                sel = 11;
            }
            break;
        case 10:
            if (pad & 0x860) {
                Sound_PlaySE_800878D0(0xA5);
                GalaxyMonkey_SaveHighScores_801360C8();
                return -1;
            }
            break;
        case 11:
            if (pad & 0x860) {
                Sound_PlaySE_800878D0(0xA5);
                sel = 0;
            }
            break;
        }

        if (D_8013FC38_players.pl[0].state) {
            return 0;
        }

        if (D_8013FC38_players.pl[1].state) {
            return 0;
        }
    } while (idle < 601);

    return 1;
}

// Galaxy Monkey, the arcade shooter built into KKIIDDZZ (game mode 0x21, overlay
// bns.0C4800). Seen in game: stepping on the pad under the "GALAXY MONKEY" screen in
// the Time Station arcade (room 0x5B) gives exit reason 30 -> mode 0x21, title menu
// NORMAL PLAY / 3 MINUTE TIME ATTACK / HOW TO / OPTION / EXIT. Returns to 0xD.
// The debug MINI GAME menu has a row that would load file 0x1AB and call this, but its cursor never reaches it.
void GalaxyMonkey_Main_80137694(void) {
    RECT rect;
    s32 choice;

    VSyncCallback(GalaxyMonkey_VSyncCallback_801365E8);
    Gfx_InitBuffers_8005D00C();
    Mem_Init_8008C0FC();
    GalaxyMonkey_InitStars_801378B4();
    GalaxyMonkey_AllocShots_80139484();
    GalaxyMonkey_ClearPlayerShots_801394C0();
    GalaxyMonkey_ClearEnemyShots_801394E4();
    GalaxyMonkey_ClearEnemies_8013A2DC();
    Effects_Init_80069560();
    Effects_ClearPools_8006AA10();
    GalaxyMonkey_SetupPadActuators_8013628C(0, 0, 0);
    GalaxyMonkey_SetupPadActuators_8013628C(0, 1, 0x10);
    D_800EC060_roomGrid.fogScale = 0;
    D_800EC060_roomGrid.fogStart = 0x1000;
    VSync(0);
    Load_StartList_80011194(D_8013F024_loadList);

    while (Load_Poll_800116C0() >= 0) {
        Cd_Manage_800125B8();
        VSync(2);
    }

    SetGeomScreen(0x148);
    GalaxyMonkey_InitAssets_80138634();
    D_800EC410_game.frame = 0;
    Sound_StopSEResetVolume_80086248();

    while ((choice = GalaxyMonkey_TitleMenu_80136F70()) >= 0) {
        if (choice == 1) {
            GalaxyMonkey_HowTo_8013DBB4();
            continue;
        }

        GalaxyMonkey_JoinScreen_80136744();
        GalaxyMonkey_Play_80138C70();

        switch (D_8013F420_playState.mode) {
        case GALAXY_MODE_NORMAL:
            D_8013F420_playState.hiNormal = D_8013F420_playState.hiScore;
            break;
        case GALAXY_MODE_TIME_ATTACK:
            D_8013F420_playState.hiTimeAttack = D_8013F420_playState.hiScore;
            break;
        }
    }

    DrawSync(0);
    rect = D_8013EC18_clearRect;
    VSync(0);
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);
    Sound_StopAndUnload_800870A8(SOUND_UNLOAD_ALL);
    VSyncCallback(Game_VSyncCallback_8005CF54);
    Pad_Setup_80012CA0(0);
    D_800EC410_game.gameMode = GAME_MODE_TIME_STATION;
    Load_NowLoading_80011754();
}

// ---- Background -----------------------------------------------------------

void GalaxyMonkey_InitStars_801378B4(void)
{
    int i;
    D_8013FCB8_stars = (GalaxyStar *)Mem_Smalloc_8008C17C(0x300);

    for (i = 0; i < 64; i++) {
        unsigned int base = PTOI(unsigned int, D_8013FCB8_stars);
        unsigned short *particle = (unsigned short *)(i * 12 + base);
        unsigned int random, random2;
        random2 = D_800AE9D2_rand2 * 5 + 1;
        random = D_800AE9D0_rand1 * 5 + 1;
        D_800AE9D2_rand2 = random2;
        particle[0] = random2 & 0x1FF;
        D_800AE9D0_rand1 = random;
        particle[2] = ((random >> 8) & 3) + 1;
        particle[1] = (D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1) >> 8;
        *(unsigned int *)(particle + 4) = 0xFFFFFF;
    }
}

void GalaxyMonkey_DrawBackground_80137974(void) {
    u8 *p;
    GalaxyStar *s;
    s32 sc;
    OtBuf *buf;
    s32 x;
    s32 y;
    s32 z;
    s32 w1, w2, w3, w4, w5, w6;
    s32 i;

    p = (u8 *)D_800EC410_game.prim;
    s = D_8013FCB8_stars;
    buf = (OtBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    sc = D_8013F020_bgScroll;
    x = sc >> 4;
    if (x > -0x100 && x < 0x100) {
        y = x + 0x80;
        TPS(_get_mode(0, 1, getTPage(1, 1, 704, 0)), 0, y, 0, 0x3FA0, 0x800100);
        TPS(_get_mode(0, 1, getTPage(1, 1, 832, 0)), 0x100, y, 0, 0x3FA0, 0x800080);
    }

    if (x - 0x200 > 0) {
        y = x - 0x280;
        if (y > 0) {
            y = 0;
        }

        TPS(_get_mode(0, 1, getTPage(1, 1, 512, 0)), 0, y, 0, 0x3FE0, 0x800100);
        TPS(_get_mode(0, 1, getTPage(1, 1, 640, 0)), 0x100, y, 0, 0x3FE0, 0x800080);
    }

    z = sc >> 3;
    w1 = z - 0x40;

    if (z > 0 && z < 0x180) {
        TPS(_get_mode(0, 1, getTPage(0, 1, 576, 0)), 0x100, w1, 0x8040, 0x36B7, 0x400040);
    }

    w2 = z - 0x130;

    if (z > 0xF0 && z < 0x270) {
        TPS(_get_mode(0, 1, getTPage(0, 1, 576, 0)), 0x20, w2, 0x8000, 0x3677, 0x400040);
    }

    w3 = z - 0x220;

    if (z > 0x1D0 && z < 0x370) {
        TPS(_get_mode(0, 1, getTPage(0, 1, 640, 0)), 0x100, w3, 0x8000, 0x3737, 0x500050);
    }

    w4 = z - 0x2C0;

    if (z > 0x280 && z < 0x400) {
        TPS(_get_mode(0, 1, getTPage(0, 1, 512, 0)), 0xC4, w4, 0x8060, 0x3777, 0x400040);
    }

    w5 = z - 0x360;

    if (z > 0x320 && z < 0x4A0) {
        TPS(_get_mode(0, 1, getTPage(0, 1, 512, 0)), 0x20, w5, 0x80A0, 0x37B7, 0x400050);
    }

    w6 = z - 0x420;

    if (z > 0x3C0 && z < 0x580) {
        TPS(_get_mode(0, 1, getTPage(0, 1, 512, 0)), 0x100, w6, 0x8000, 0x37F7, 0x600060);
    }

    for (i = 0; i < 0x40; i++, s++) {
        ((Tile1 *)p)->rgbc = ((D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1) << 8) |
                             ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) | 0x808080;
        setlen(p, 2);
        (p)[7] = 0x68;
        ((Tile1 *)p)->xy = *(u32 *)&s->x;
        addpDrawBackground(&buf->ot[4095], p);
        p += sizeof(Tile1);
        s->y += s->vy;
        if (s->y > 0x100) {
            s->x = (D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1) & 0x1FF;
            s->y = 0;
            s->vy = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 3) + 1;
            s->unk8 = ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) & 0xFF00) | 0xFF00FF;
        }
    }

    setlen(p, 3);
    ((Tile *)p)->rgbc = 0;
    (p)[7] = 0x60;
    ((Tile *)p)->w = 0x180;
    ((Tile *)p)->x = 0;
    ((Tile *)p)->y = 0;
    ((Tile *)p)->h = 0x100;
    addpDrawBackground(&buf->ot[4095], p);
    p += sizeof(Tile);
    D_800EC414_gamePrim = p;

    if (D_8013FC38_players.pl[0].state + D_8013FC38_players.pl[1].state > 0) {
        sc++;
    } else {
        sc = Math_StepToward_800463C4(sc, 0, 8);
    }

    if (sc > 0x3840) {
        sc = 0x3840;
    }

    D_8013F020_bgScroll = sc;
}

// ---- Text, messages and score popups --------------------------------------

// Not called anywhere in the overlay: a leftover glyph-string drawer (16x16 font with a subtractive shadow and 1-px jitter).
void GalaxyMonkey_DrawShadowGlyphText_80137F90(s32 x, s32 y, u8 *text, s32 clutY) {
    Packet *p = (Packet *)D_800EC410_game.prim;
    u32 *ot = D_800EC410_game.ot;
    u32 c;

    while ((c = *text) != 0) {
        setlen(&p[0], 5);
        p[0].mode = _get_mode(0, 1, getTPage(0, 1, 384, 0));
        p[0].color.b[3] = 0x67;
        p[0].x = x;
        D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
        p[0].y = y - ((D_800AE9D2_rand2 >> 8) & 1);
        p[0].clut = (clutY << 6) | 0x1B;
        p[1].clut = 0xDB;
        p[0].w = 16;
        p[1].w = 16;
        p[0].h = 16;
        p[1].h = 16;
        p[1].u = p[0].u = (c & 0xF) << 4;
        p[1].v = p[0].v = c & 0xF0;
        addp(ot, p);
        p++;
        setlen(&p[0], 5);
        p[0].color.b[3] = 0x67;
        p[0].mode = _get_mode(0, 1, getTPage(0, 2, 384, 0));
        p[0].x = x + 2;
        D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1;
        p[0].y = y - (((D_800AE9D2_rand2 >> 8) & 1) - 2);
        addp(ot, p);
        p++;
        text++;
        x += D_8013F088_glyphWidths[c];
    }

    D_800EC410_game.prim = p;
}

void GalaxyMonkey_ClearMessages_801380F4(void)
{
    GalaxyText *state = &D_8013FCC0_text;
    int index;

    state->state = GALAXY_TEXT_OFF;

    for (index = 5; index >= 0; index--) {
        state->popups[index].timer = 0;
    }
}

void GalaxyMonkey_ShowMessage_80138120(s16 x, s16 y, u8 *text, s16 time) {
    D_8013FCC0_text.x = x;
    D_8013FCC0_text.y = y;
    D_8013FCC0_text.text = text;
    D_8013FCC0_text.time = time;
    D_8013FCC0_text.state = GALAXY_TEXT_TYPING;
    D_8013FCC0_text.frame = 0;
    D_8013FCC0_text.msgClut = D_8013FCC0_text.clut;
}

void GalaxyMonkey_UpdateMessage_80138150(void) {
    #ifdef APE_NATIVE
    u8 *dst = (u8 *)(uintptr_t)psx_scratchpad, *src;
    #else
    u8 *dst = (u8 *)0x1F800000, *src;
    #endif
    s32 play, i, n;
    u8 c;

    if (D_8013FCC0_text.state) {
        play = 1;
        src = D_8013FCC0_text.text;
        D_8013FCC0_text.clut = D_8013FCC0_text.msgClut;
        n = D_8013FCC0_text.frame >> 3;
        for (i = 0; i < n; i++) {
            c = *src++;
            if (!c) {
                play = 0;
                break;
            }

            *dst++ = c;
        }

        if (D_800EC410_game.frame & 4) {
            *dst++ = 99;
        }

        *dst = 0;

        if (D_8013FCC0_text.frame & 7) {
            play = 0;
        }

        if (play) {
            Sound_PlaySE_800878D0(SE_GALAXY_MESSAGE_CHAR);
        }

        GalaxyMonkey_DrawText_801383A8(D_8013FCC0_text.x, D_8013FCC0_text.y,
                      #ifdef APE_NATIVE
                      (u8 *)(uintptr_t)psx_scratchpad, 0x808080);
                      #else
                      (u8 *)0x1F800000, 0x808080);
                      #endif

        if (D_8013FCC0_text.state > 0) {
            D_8013FCC0_text.frame++;
            if (D_8013FCC0_text.frame > D_8013FCC0_text.time) {
                D_8013FCC0_text.state = GALAXY_TEXT_ERASING;
            }
        } else {
            if (D_8013FCC0_text.frame <= 0) {
                D_8013FCC0_text.state = GALAXY_TEXT_OFF;
            } else {
                D_8013FCC0_text.frame -= 4;
            }
        }
    }
}

// Called through a cast where the bytes need it: calls that pass a pointer as an integer (or the reverse); calls that
// pass s32 where it takes s16.
void GalaxyMonkey_SpawnScorePopup_8013829C(s16 x, s16 y, s32 text, s32 player) {
    GalaxyPopup *popup;
    s32 i;

    for (popup = D_8013FCD8_scorePopups, i = 0; i < 6; popup++, i++) {
        if (popup->timer <= 0) {
            popup->text = (u8 *)text;
            popup->x = x;
            popup->y = y;
            popup->timer = 0x3C;
            popup->clut = ((0xF1 - player) << 6) | 0x37;
            return;
        }
    }
}

void GalaxyMonkey_DrawScorePopups_80138300(void) {
    s32 i;
    GalaxyPopup *p = D_8013FCC0_text.popups;
    for (i = 0; i < 6; i++, p++) {
        if (p->timer != 0) {
            p->timer--;
            D_8013FCC0_text.clut = p->clut;
            GalaxyMonkey_DrawSmallText_8013850C(p->x, p->y, p->text, 0x808080);
        }
    }
}

void GalaxyMonkey_SetTextPalette_80138390(s32 pal) {
    D_8013FCC0_text.clut = ((pal + 0xF0) << 6) | 0x37;
}

void GalaxyMonkey_DrawText_801383A8(s32 x, s32 y, u8 *text, s32 color) {
    Packet *p = (Packet *)D_800EC410_game.prim;
    u32 *ot = D_800EC410_game.ot;
    u32 c;

    while ((c = *text) != 0) {
        switch (c) {
        case ' ':
            text++;
            x += 12;
            continue;
        case '0': case '1': case '2': case '3': case '4':
        case '5': case '6': case '7': case '8': case '9':
            c -= 0x30;
            break;
        case 'A': case 'B': case 'C': case 'D': case 'E': case 'F': case 'G':
        case 'H': case 'I': case 'J': case 'K': case 'L': case 'M': case 'N':
        case 'O': case 'P': case 'Q': case 'R': case 'S': case 'T': case 'U':
        case 'V': case 'W': case 'X': case 'Y': case 'Z':
            c -= 0x37;
            break;
        case 'a': case 'b': case 'c': case 'd':
            c -= 0x39;
            break;
        case '.':
            c = 0x24;
            break;
        case '?':
            c = 0x26;
            break;
        case '!':
            c = 0x27;
            break;
        }

        p->color.w = color;
        setlen(p, 5);
        p->mode = _get_mode(0, 1, getTPage(0, 1, 576, 256));
        p->color.b[3] = 0x64;
        p->x = x;
        p->y = y;
        p->u = (c % 10) * 12;
        p->v = (c / 10) * 12 + 0x88;
        p->w = 12;
        p->h = 12;
        p->clut = D_8013FCC0_text.clut;
        addp(ot, p);
        p++;
        text++;
        x += 12;
    }

    D_800EC410_game.prim = p;
}

void GalaxyMonkey_DrawSmallText_8013850C(s32 x, s32 y, u8 *text, s32 color) {
    Packet *p = (Packet *)D_800EC410_game.prim;
    u32 *ot = D_800EC410_game.ot;
    u32 c;

    // two nested do/while(0) plus the c++; c--; below: loop depth and extra uses set the register order of c and p; needed for the byte match
    do {
    do {
    while ((c = *text) != 0) {
        switch (c) {
        case ' ':
            text++;
            x += 8;
            continue;
        case '-':
            break;
        case '0': case '1': case '2': case '3': case '4':
        case '5': case '6': case '7': case '8': case '9':
            c -= 0x30;
            break;
        case 'A': case 'B': case 'C': case 'D': case 'E': case 'F': case 'G':
        case 'H': case 'I': case 'J': case 'K': case 'L': case 'M': case 'N':
        case 'O': case 'P': case 'Q': case 'R': case 'S': case 'T': case 'U':
        case 'V': case 'W': case 'X': case 'Y': case 'Z':
            c++;
            c--;
            c -= 0x36;
            break;
        }

        p->color.w = color;
        setlen(p, 5);
        p->mode = _get_mode(0, 1, getTPage(0, 1, 576, 256));
        p->color.b[3] = 0x64;
        p->x = x;
        p->y = y;
        p->u = (c & 15) << 3;
        p->v = ((c >> 4) << 3) + 0x70;
        p->w = 8;
        p->h = 8;
        p->clut = D_8013FCC0_text.clut;
        addp(ot, p);
        p++;
        text++;
        x += 8;
    }
    } while (0);
    } while (0);

    D_800EC410_game.prim = p;
}

// ---- Rounds, the grid and play --------------------------------------------

void GalaxyMonkey_BindStaticModel_801385F8(Out *out, Hdr *h) {
    out->model = h;
    out->colors = h + 1;
    out->verts = (u32 *)out->model + out->model->vertsOfs;
    out->prims = (u32 *)out->model + out->model->primsOfs;
}

void GalaxyMonkey_InitAssets_80138634(void) {
    u32 *base = (u32 *)PSX_RAM_PTR(0x80154000);
    u32 *q;
    s32 i;
    s32 *r;
    s32 t;

    for (i = 0; i < 2; i++) {
        Model_Bind_80015AE0((SkinnedModel *)&D_8013FDB0_ships[i], (u8 *)(base + (u16)base[i + 1]));
        D_8013FDB0_ships[i].animFrame = 0;
        D_8013FDB0_ships[i].anim = 0;
    }

    for (i = 0; i < 3; i++) {
        Model_Bind_80015AE0((SkinnedModel *)&D_8013FEA0_enemyTemplates[i], (u8 *)(base + (u16)base[i * 2 + 3]));
        q = (u32 *)(((u16)base[i * 2 + 4] << 2) + PTOI(u32, base));
        D_8013FEA0_enemyTemplates[i].animData = q + *q + 1;
        D_8013FEA0_enemyTemplates[i].ranges = (GalaxyAnimRange *)(base + (u16)base[i * 2 + 4] + 1);
        D_8013FEA0_enemyTemplates[i].animFrame = 0;
        D_8013FEA0_enemyTemplates[i].anim = 0;
        D_8013FEA0_enemyTemplates[i].hits = D_8013F188_enemyHitsAndRadius[i].a;
        D_8013FEA0_enemyTemplates[i].radius = D_8013F188_enemyHitsAndRadius[i].b;
        D_8013FEA0_enemyTemplates[i].drawKind = 0;
    }

    for (; i < 5; i++) {
        GalaxyMonkey_BindStaticModel_801385F8((Out *)&D_8013FEA0_enemyTemplates[i], (Hdr *)(base + (u16)base[i + 6]));
        D_8013FEA0_enemyTemplates[i].hits = D_8013F188_enemyHitsAndRadius[i].a;
        D_8013FEA0_enemyTemplates[i].radius = D_8013F188_enemyHitsAndRadius[i].b;
        D_8013FEA0_enemyTemplates[i].drawKind = 1;
    }

    for (i = 0; i < 2; i++) {
        RoomModel_Bind_80015C54((RoomModel *)&D_80140240_stickModels[i], (RoomModelHdr *)(base + (u16)base[i + 11]));
    }

    r = (s32 *)Save_MinigameData_800119F4(2);
    t = *r;
    D_8013FDA0_highScores = r;

    if (t == 0) {
        printf(D_8013EE24_strDataInit);
        *D_8013FDA0_highScores = 1;
        GalaxyMonkey_ResetHighScores_8013609C();
    }

    if (D_800EC410_game.vibration) {
        D_8013FC38_players.pl[0].vibration = 1;
        D_8013FC38_players.pl[1].vibration = 1;
    }

    D_8013F420_playState.hiNormal = D_8013FDA0_highScores[1];
    D_8013F420_playState.hiTimeAttack = D_8013FDA0_highScores[2];
}

void GalaxyMonkey_ResetRound_801388A0(void) {
    s32 i;
    GalaxyBody *p;
    void *q;

    D_8013FC18_enemyTargets.centre[0] = 0;
    D_8013FC18_enemyTargets.centre[1] = 0;
    D_8013FC18_enemyTargets.centre[2] = 0xA40;
    q = &D_8013FC18_enemyTargets.centre[0];

    for (i = 1; i >= 0; i--) {
        D_8013FC18_enemyTargets.target[i] = (s32 *)q;
    }

    GalaxyMonkey_ClearEnemies_8013A2DC();
    GalaxyMonkey_ClearPlayerShots_801394C0();
    GalaxyMonkey_ClearEnemyShots_801394E4();
    Effects_Init_80069560();
    Effects_ClearPools_8006AA10();
    GalaxyMonkey_ClearEdgeWarnings_8013C830();

    for (i = 0; i < 2; i++) {
        p = D_8013FDB0_ships;
        p->posX = 0;
        p->posY = 0;
        p->posZ = 0xA40;
        p->animFrame = 0;
        p->anim = 0;
        p->dir.vx = 0;
        p->dir.vy = -0x1000;
        p->dir.vz = 0;
        p->up.vx = 0;
        p->up.vy = 0;
        p->up.vz = 0x1000;
        p++;
    }
}

s32 *GalaxyMonkey_ClearGrid_80138974(void)
{
    s32 i;
    s32 *entry = ((s32 *)&D_8013FBD8_enemyGrid);

    for (i = 0; i < 16; i++) {
        *entry++ = 0;
    }

    return entry;
}

s32 GalaxyMonkey_ClaimGridCell_80138998(s32 posX, s32 posY) {
    s32 x;
    s32 y;

    x = (posX + 0x600) / 328;
    y = (posY + 0x400) / 328;
    if ((x >= 8U) || (y >= 8U)) {
        return -1;
    }

    if (D_8013FBD8_enemyGrid[x][y] != 0) {
        return 0;
    }

    D_8013FBD8_enemyGrid[x][y] = 1;
    return 1;
}

void GalaxyMonkey_ReadSticks_80138A24(void) {
    s32 i;
    GalaxyPlayer *p;
    SVECTOR v;

    for (i = 0; i < 2; i++) {
        PadRecv *d;
        s32 m;

        p = &D_8013FC48_playersPl[i];
        d = p->recv;
        if (d->status != PADRECV_NONE) {
            p->stick[0] = d->rx + 0x80;
            p->stick[1] = d->ry + 0x80;
            p->stick[2] = d->lx + 0x80;
            p->stick[3] = d->ly + 0x80;
        } else {
            d->rx = 0x80;
            d->ry = 0x80;
            d->lx = 0x80;
            d->ly = 0x80;
            *(s32 *)p->stick = 0;
        }

        v.vx = p->stick[2];
        v.vz = 0;
        v.vy = p->stick[3];
        m = VectorNormalSS(&v, &p->moveDir) / 128;
        m = (m < 0x15) ? 0 : m - 0x15;
        m = (m * 127) / 106;
        m = (m > 0x7F) ? 0x7F : m;
        p->moveMag = m;
        p->stick[2] = (p->moveDir.vx * m) / 4096;
        p->stick[3] = (p->moveDir.vy * m) / 4096;
        v.vx = p->stick[0];
        v.vz = 0;
        v.vy = p->stick[1];
        m = VectorNormalSS(&v, &p->aimDir) / 128;
        m = (m < 0x15) ? 0 : m - 0x15;
        m = (m * 127) / 106;
        m = (m > 0x7F) ? 0x7F : m;
        p->aimMag = m;
        p->stick[0] = (p->aimDir.vx * m) / 4096;
        p->stick[1] = (p->aimDir.vy * m) / 4096;
    }
}

// Game mode lives at D_8013F420_playState+0x22: 1 how-to demo, 2 NORMAL PLAY, 3 3 MINUTE TIME ATTACK, 4 quit from the pause menu.
void GalaxyMonkey_Play_80138C70(void) {
    GalaxyMonkey_ResetRound_801388A0();
    GalaxyMonkey_ClearPowerUps_8013B8D0();
    GalaxyMonkey_ClearMessages_801380F4();
    D_800EC410_game.cameraEye.vx = 0;
    D_800EC410_game.cameraEye.vy = 0;
    D_800EC410_game.cameraEye.vz = 0;
    D_800EC410_game.cameraAt.vx = 0;
    D_800EC410_game.cameraAt.vy = 0;
    D_800EC410_game.cameraAt.vz = 0x1000;
    Camera_LookAt_80046690((SVECTOR *)D_800F4670_cameraEye, (SVECTOR *)D_800F4678_cameraAt, &D_800E7980_viewMatrix, (MATRIX *)&D_800EC3F0_cameraRot, 0);
    GalaxyMonkey_ResetWaveScript_8013B4F4();

    while (1) {
        GalaxyMonkey_ReadPads_801360F0();
        GalaxyMonkey_PollPadState_801364EC();
        GalaxyMonkey_ReadSticks_80138A24();
        GalaxyMonkey_ClearGrid_80138974();
        GalaxyMonkey_SetEnemyTargets_8013A70C();
        D_800EC410_game.frame++;
        Gfx_SwapBuffers_8005DF78();
        DebugText_Reset_8008C470();
        Effects_Update_80069C4C();
        Effects_UpdatePools_8006AA58();
        GalaxyMonkey_UpdateShips_80139C38();
        GalaxyMonkey_UpdateEnemies_8013A588();
        GalaxyMonkey_UpdatePlayerShots_801398C8();
        GalaxyMonkey_UpdateEnemyShots_80139AB4();
        GalaxyMonkey_UpdatePowerUps_8013B96C();

        if (((D_8013FC38_players.held1 & D_8013FC38_players.changed1) & 0x800) ||
            ((D_8013FC38_players.held2 & D_8013FC38_players.changed2) & 0x800)) {
            if ((D_8013FC38_players.pl[0].state + D_8013FC38_players.pl[1].state) > 0) {
                D_8013F420_playState.paused = 1;
            }
        }

        GalaxyMonkey_RunWaveScript_8013B570();
        GalaxyMonkey_DrawBackground_80137974();
        GalaxyMonkey_DrawHud_8013B18C();
        GalaxyMonkey_DrawEdgeWarnings_8013C850();
        GalaxyMonkey_SetTextPalette_80138390(2);

        if (D_8013F420_playState.delay == 0xF0) {
            GalaxyMonkey_ShowMessage_80138120(0x9C, 0x70, D_8013EE38_strReady, 0x64);
        }

        if (D_8013F420_playState.delay == 0x78) {
            GalaxyMonkey_ShowMessage_80138120(0xA8, 0x70, D_8013EE40_strGo, 0x64);
        }

        GalaxyMonkey_UpdateMessage_80138150();
        GalaxyMonkey_DrawScorePopups_80138300();
        GalaxyMonkey_UpdateClock_8013CC30();

        if ((D_8013FC38_players.pl[0].state + D_8013FC38_players.pl[1].state) == 0) {
            if (GalaxyMonkey_GameOver_8013E754()) {
                break;
            }
        } else {
            GalaxyMonkey_ResetGameOver_8013E738();
        }

        if (D_8013F420_playState.paused != 0) {
            Sound_PlaySE_800878D0(3);

            if (GalaxyMonkey_PauseMenu_801390D8()) {
                break;
            }
        }

        DrawSync(0);
        VSync(0);
        PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
        Cd_Manage_800125B8();
    }

    DrawSync(0);
    VSync(0);
    PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
    PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
    DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
}

void *GalaxyMonkey_DrawBox_80139014(s32 x, s32 y, s32 w, s32 h) {
    void *p = D_800EC410_game.prim;

    ((Line5 *)p)->color.w = 0x8000;
    setlen(p, 7);
    ((Line5 *)p)->color.b[3] = 0x4C;
    ((Line5 *)p)->x1 = x + w;
    ((Line5 *)p)->x2 = x + w;
    ((Line5 *)p)->term = 0x55555555;
    ((Line5 *)p)->x0 = x;
    ((Line5 *)p)->y0 = y;
    ((Line5 *)p)->x4 = x;
    ((Line5 *)p)->y4 = y;
    ((Line5 *)p)->y1 = y;
    ((Line5 *)p)->y2 = y + h;
    ((Line5 *)p)->x3 = x;
    ((Line5 *)p)->y3 = y + h;
    {
        u32 *ot = D_800EC410_game.ot;
        addPrim24(ot, p);
    }

    p = (Line5 *)p + 1;
    setlen(p, 3);
    ((DrawBoxTile *)p)->color.w = 0;
    ((DrawBoxTile *)p)->color.b[3] = 0x60;
    ((DrawBoxTile *)p)->x = x;
    ((DrawBoxTile *)p)->y = y;
    ((DrawBoxTile *)p)->w = w;
    ((DrawBoxTile *)p)->h = h;
    {
        u32 *ot = D_800EC410_game.ot;
        addPrim24(ot, p);
    }

    return D_800EC410_game.prim = (DrawBoxTile *)p + 1;
}

s32 GalaxyMonkey_PauseMenu_801390D8(void) {
    RECT r;
    u8 *prim;
    s32 cur;
    s32 sel;
    u32 pad;

    DrawSync(0);
    VSync(0);
    PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
    PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
    DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
    sel = 0;
    Gfx_SwapBuffers_8005DF78();
    prim = (u8 *)D_800EC410_game.prim;
    r.x = 0;
    r.w = 0x180;
    r.h = 0x100;
    cur = D_800EC410_game.bufIdx;
    if (cur != 0) {
        r.y = 0x100;
        SetDrawMove(prim, &r, 0, 0);
    } else {
        r.y = 0;
        SetDrawMove(prim, &r, 0, 0x100);
    }

    addp(D_800EC410_game.ot, prim);
    prim += sizeof(DR_MOVE);
    D_800EC410_game.prim = prim;
    DrawSync(0);
    VSync(1);
    PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
    PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
    DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
    Cd_Manage_800125B8();

    while (1) {
        GalaxyMonkey_ReadPads_801360F0();
        GalaxyMonkey_PollPadState_801364EC();
        Gfx_SwapBuffers_8005DF78();
        pad = (D_8013FC38_players.held1 & D_8013FC38_players.changed1) | (D_8013FC38_players.held2 & D_8013FC38_players.changed2);
        if (pad & 0x860) {
            Sound_PlaySE_800878D0(3);
            break;
        }

        if (pad & 0x5000) {
            Sound_PlaySE_800878D0(0);
            sel ^= 1;
        }

        GalaxyMonkey_SetTextPalette_80138390(3);
        GalaxyMonkey_DrawText_801383A8(0xA2, 0x6C, D_8013EE44_strPause, 0x808080);
        GalaxyMonkey_SetTextPalette_80138390(2);
        GalaxyMonkey_DrawText_801383A8(0x90, 0x7C, D_8013EE4C_strContinue, sel == 0 ? 0x808080 : 0x202020);
        GalaxyMonkey_DrawText_801383A8(0xA8, 0x8C, D_8013EBD4_strExit, sel == 1 ? 0x808080 : 0x202020);
        GalaxyMonkey_DrawBox_80139014(0x82, 0x62, 0x7C, 0x3C);
        DrawSync(0);
        VSync(0);
        PutDispEnv(&D_800EC410_game.db[cur].disp);
        PutDrawEnv(&D_800EC410_game.db[cur ^ 1].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
        Cd_Manage_800125B8();
    }

    D_8013F420_playState.paused = 0;

    if (sel == 1) {
        D_8013F420_playState.mode = GALAXY_MODE_EXIT;
    }

    return sel;
}

// ---- Shots ----------------------------------------------------------------

void GalaxyMonkey_AllocShots_80139484(void) {
    D_8013FD20_playerShots[0] = (GalaxyShot *)Mem_Smalloc_8008C17C(0x120);
    D_8013FD20_playerShots[1] = (GalaxyShot *)Mem_Smalloc_8008C17C(0x180);
}

void GalaxyMonkey_ClearPlayerShots_801394C0(void) {
    GalaxyShot *p;
    s32 i;

    p = (*D_8013FD20_playerShots);

    for (i = 0x17; i >= 0; i--) {
        p->active = 0;
        p++;
    }
}

void GalaxyMonkey_ClearEnemyShots_801394E4(void) {
    GalaxyShot *ptr;
    s32 i;

    ptr = D_8013FD24_enemyShots;

    for (i = 0x1F; i >= 0; i--) {
        ptr->active = 0;
        ptr++;
    }
}

// Called through a cast where the bytes need it: calls that pass a pointer as an integer (or the reverse).
void GalaxyMonkey_SpawnEnemyShot_80139508(u16 *pos, Vec2s *dir, s8 owner) {
    GalaxyShot *shot;
    s32 i;
    s32 n;

    shot = D_8013FD24_enemyShots;
    n = (D_8013F430_level * 32) / 100;
    if (n > 32) {
        n = 32;
    }

    for (i = 0; i < n; i++, shot++) {
        if (shot->active == 0) {
            shot->vel.w = *(s32 *)dir;
            shot->active = 1;
            shot->owner = owner;
            shot->x = pos[0];
            shot->y = pos[2];
            shot->z = 0xA40;
            shot->vel.v.vx = dir->x;
            shot->vel.v.vy = dir->y;

            if (dir->x == 0 && dir->y == 0) {
                shot->vel.v.vy = 0x1000;
            }

            return;
        }
    }
}

// gte_ldv0_t0: VXY0/VZ0 loaded through $t0 with lw + mtc2 (not lwc2) -- local, gte_extra.h style
// gte_stirv: IR1-IR3 read into general registers
void GalaxyMonkey_SpawnEnemyShot3Way_801395F8(void *pos, SVECTOR *dir, void *kind) {
    Scratch *s;
    s32 i;
    s32 x, y, z;

    #ifdef APE_NATIVE
    s = (Scratch *)(uintptr_t)psx_scratchpad;
    #else
    s = (Scratch *)0x1F800000;
    #endif
    ((void (*)(void *, SVECTOR *, void *))GalaxyMonkey_SpawnEnemyShot_80139508)(pos, dir, kind);

    for (i = 1; i >= 0; i--) {
        GalaxyMonkey_SetSpreadRotation_80139880(i);
        gte_ldv0_t0(dir);
        gte_rtv0();
        gte_stirv(x, y, z);
        s->v.vx = x;
        s->v.vy = y;
        s->v.vz = z;
        ((void (*)(void *, SVECTOR *, void *))GalaxyMonkey_SpawnEnemyShot_80139508)(pos, &s->v, kind);
    }
}

// Called through a cast where the bytes need it: calls that pass a pointer as an integer (or the reverse); calls that
// pass s32 where it takes u8.
void GalaxyMonkey_SpawnPlayerShot_801396AC(Point16 *pos, Vec2s *dir, u8 player)
{
    GalaxyShot *shot;
    s32 i;
    s32 vel;

    shot = (*D_8013FD20_playerShots);
    i = 0;
    do {
        i++;

        if (shot->active == 0) {
            vel = *(s32 *)dir;
            shot->active = 1;
            shot->owner = player;
            shot->vel.w = vel;
            shot->x = pos->x + (dir->x >> 5);
            shot->y = pos->y + (dir->y >> 5);
            shot->z = 0xA40;
            return;
        }

        shot++;
    } while (i < 24);
}

void GalaxyMonkey_SpawnPlayerShotTwin_80139734(Vec2i *pos, Vec3s *dir, void *player) {
    SpawnPlayerShotTwinScratch *scr;
    s32 h;
    s32 v;
    s32 x;
    s32 y;

    #ifdef APE_NATIVE
    scr = (SpawnPlayerShotTwinScratch *)(uintptr_t)psx_scratchpad;
    #else
    scr = (SpawnPlayerShotTwinScratch *)0x1F800000;
    #endif
    h = ((u16)dir->y << 16) >> 22;
    x = pos->x;
    scr->aX = x - h;
    scr->bX = x + h;
    v = ((u16)dir->x << 16) >> 22;
    y = pos->y;
    scr->aY = y + v;
    scr->bY = y - v;
    ((void (*)(Vec2i *, Vec3s *, void *))GalaxyMonkey_SpawnPlayerShot_801396AC)((Vec2i *)&scr->aX, dir, player);
    ((void (*)(Vec2i *, Vec3s *, void *))GalaxyMonkey_SpawnPlayerShot_801396AC)((Vec2i *)&scr->bX, dir, player);
}

// gte_ldv0_t0 (gte_extra.h): VXY0/VZ0 loaded through $t0 with lw + mtc2 (not lwc2)
// gte_stirv (gte_extra.h): IR1-IR3 read into general registers
void GalaxyMonkey_SpawnPlayerShot3Way_801397CC(s32 *pos, SVECTOR *dir, void *player) {
    Scratch *s;
    s32 i;
    s32 x, y, z;

    #ifdef APE_NATIVE
    s = (Scratch *)(uintptr_t)psx_scratchpad;
    #else
    s = (Scratch *)0x1F800000;
    #endif
    ((void (*)(void *, SVECTOR *, void *))GalaxyMonkey_SpawnPlayerShot_801396AC)(pos, dir, player);

    for (i = 1; i >= 0; i--) {
        GalaxyMonkey_SetSpreadRotation_80139880(i);
        gte_ldv0_t0(dir);
        gte_rtv0();
        gte_stirv(x, y, z);
        s->v.vx = x;
        s->v.vy = y;
        s->v.vz = z;
        ((void (*)(void *, SVECTOR *, void *))GalaxyMonkey_SpawnPlayerShot_801396AC)(pos, &s->v, player);
    }
}

// gte_ldR11R12:  Rotation matrix control registers (ctc2 $0..$4) written one at a time from a
// general register (gte_extra.h) -- inline_n.h's gte_SetRotMatrix only loads from memory.
void GalaxyMonkey_SetSpreadRotation_80139880(s32 flip) {
    s32 a, b;

    a = 0x04690F61;
    if (flip != 0) a = 0xFB970F61;
    b = 0xFB970000;
    if (flip != 0) b = 0x04690000;
    gte_ldR11R12(a);
    gte_ldR13R21(b);
    a = 0xF61;
    b = 0;
    gte_ldR22R23(a);
    gte_ldR31R32(b);
    a = 0x1000;
    gte_ldR33(a);
}

void GalaxyMonkey_UpdatePlayerShots_801398C8(void) {
    PolyG4 *p = (PolyG4 *)D_800EC410_game.prim;
    u32 *ot = D_800EC410_game.ot;
    GalaxyShot *q;
    SVECTOR v;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    VECTOR unused;
    s32 i;

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    q = (*D_8013FD20_playerShots);
    for (i = 0; i < 24; i++, q++) {
        if (q->active) {
            s32 x = q->x;
            s32 y = q->y;
            s32 sx, sy;

            if (x < -0x600 || x > 0x600 || y > 0x500 || y < -0x500) {
                q->active = 0;
            }

            v.vx = x;
            v.vy = y;
            v.vz = 0xA40;
            x += q->vel.v.vx >> 5;
            y += q->vel.v.vy >> 5;
            q->x = x;
            q->y = y;
            gte_ldv0_m(&v);
            gte_rtps();
            setlen(p, 9);
            p->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
            p->uv0 = 0;
            p->uv1 = 0x1F;
            p->uv2 = 0x1F00;
            p->uv3 = 0x1F1F;
            p->clut = 0x3ADF;
            p->tpage = 0x38;
            gte_stsxy_m(&v);
            {
                s32 ax = q->vel.v.vx >> 8;
                s32 ay = q->vel.v.vy >> 8;
                sx = v.vx;
                sy = v.vy;
                p->x0 = sx + ax + (ay >> 1);
                p->y0 = sy + ay - (ax >> 1);
                p->x1 = sx + ax - (ay >> 1);
                p->y1 = sy + ay + (ax >> 1);
                p->x2 = sx + (ay >> 1);
                p->y2 = sy - (ax >> 1);
                p->x3 = sx - (ay >> 1);
                p->y3 = sy + (ax >> 1);
            }

            addPrim24(ot, p);
            p++;
        }
    }

    D_800EC410_game.prim = p;
}

void GalaxyMonkey_UpdateEnemyShots_80139AB4(void) {
    UpdateEnemyShotsPacket *p = (UpdateEnemyShotsPacket *)D_800EC410_game.prim;
    u32 *ot = D_800EC410_game.ot;
    u32 frame = D_800EC410_game.frame >> 2;
    GalaxyShot *q;
    SVECTOR v;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    VECTOR unused;
    s32 i;

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    q = D_8013FD24_enemyShots;
    for (i = 0; i < 32; i++, q++) {
        if (q->active) {
            s32 x = q->x;
            s32 y = q->y;
            if (x < -0x600 || x > 0x600 || y > 0x500 || y < -0x500) {
                q->active = 0;
            }

            v.vx = x - 0x40;
            v.vy = y - 0x40;
            v.vz = 0xA40;
            x += q->vel.v.vx >> 8;
            y += q->vel.v.vy >> 8;
            q->x = x;
            q->y = y;
            gte_ldv0_m(&v);
            gte_rtps();
            setlen(p, 5);
            p->mode = _get_mode(0, 1, getTPage(0, 1, 448, 0));
            p->color.b[3] = 0x65;
            p->uv = (((frame + i) & 3) << 4) + 0xC0;
            p->wh = 0x100010;
            p->clut = 0x391F;
            gte_stsxy_m(&p->x);
            addPrim24(ot, p);
            p++;
        }
    }

    D_800EC410_game.prim = p;
}

// ---- Ships ----------------------------------------------------------------

void GalaxyMonkey_UpdateShips_80139C38(void) {
    GalaxyPlayer *e;
    GalaxyBody *pl;
    VECTOR *v;
    s32 i;
    s32 dx, dy;
    s32 x, y;
    s32 x0, y0, x1, y1;

    s32 ex, ey;

    for (i = 0; i < 2; i++) {
        e = &D_8013FC38_players.pl[i];
        switch (e->state) {
        case GALAXY_PLAYER_STATE_OUT:
            continue;
        case GALAXY_PLAYER_STATE_RESPAWN:
            GalaxyMonkey_RespawnShip_8013AEA4(i);
        case GALAXY_PLAYER_STATE_FLY_IN:
            GalaxyMonkey_ShipFlyIn_8013B000(i);
            continue;
        default:
            D_8013FC38_players.pl[i].level = D_8013F420_playState.level;
            GalaxyMonkey_CheckShipHits_80139FC0(i);
            GalaxyMonkey_CollectPowerUps_8013BB00(i);
            break;
        }

        pl = &D_8013FDB0_ships[i];
        dx = e->stick[2] >> 2;
        dy = e->stick[3] >> 2;
        x = pl->posX + dx;
        y = pl->posY + dy;

        if (D_8013F420_playState.mode != GALAXY_MODE_HOWTO) {
            x = (x < -0x540) ? -0x540 : (x > 0x540) ? 0x540 : x;
            y = (y < -0x400) ? -0x400 : (y > 0x400) ? 0x400 : y;
        }

        pl->posX = x;
        pl->posY = y;
        pl->up.vx = Math_StepToward_800463C4(pl->up.vx, -dx << 7, 0x80);
        pl->up.vy = Math_StepToward_800463C4(pl->up.vy, -dy << 7, 0x80);

        if (pl->timer == 0 || (pl->timer & 1)) {
            GalaxyMonkey_DrawShip_8013AF54(pl);
        }

        if (e->aimMag >= 0x79 && !(D_800EC410_game.frame & 3)) {
            switch (pl->power) {
            case 0:
                ((void (*)(s32 *, SVECTOR *, s32))GalaxyMonkey_SpawnPlayerShot_801396AC)(&pl->posX, &e->aimDir, i + 1);
                break;
            case 1:
                GalaxyMonkey_SpawnPlayerShotTwin_80139734((Vec2i *)&pl->posX, (Vec3s *)&e->aimDir, (void *)(i + 1));
                break;
            case 2:
                GalaxyMonkey_SpawnPlayerShot3Way_801397CC(&pl->posX, &e->aimDir, (void *)(i + 1));
                break;
            }

            Sound_PlaySE_800878D0(0x4F);
        }
    }

    if (D_8013FC38_players.pl[0].state >= 3 && D_8013FC38_players.pl[1].state >= 3) {
        #ifdef APE_NATIVE
        v = (VECTOR *)(uintptr_t)psx_scratchpad;
        #else
        v = (VECTOR *)0x1F800000;
        #endif
        x0 = D_8013FDB0_ships[0].posX;
        y0 = D_8013FDB0_ships[0].posY;
        x1 = D_8013FDB0_ships[1].posX;
        y1 = D_8013FDB0_ships[1].posY;
        ex = x0 - x1;
        gte_ldir1(ex);
        ey = y0 - y1;
        gte_ldir2(ey);
        v->vz = 0;
        v->vy = ey;
        gte_sqr0_b();

        if (ex == 0 && ey == 0) {
            ex = 1;
        }

        v->vx = ex;
        gte_stmac12(ex, ey);

        if (ex + ey <= 0x23FFF) {
            VectorNormal(v, v);
            x0 = (x0 + x1) >> 1;
            y0 = (y0 + y1) >> 1;
            x1 = (v->vx * 0xC0) >> 12;
            y1 = (v->vy * 0xC0) >> 12;
            D_8013FDB0_ships[0].posX = x0 + x1;
            D_8013FDB0_ships[0].posY = y0 + y1;
            D_8013FDB0_ships[1].posX = x0 - x1;
            D_8013FDB0_ships[1].posY = y0 - y1;
        }
    }
}

void GalaxyMonkey_CheckShipHits_80139FC0(s32 idx) {
    GalaxyBody *pl;
    GalaxyShot *p;
    GalaxyEnemy *o;
    SVECTOR *v;
    s32 x, y;
    s32 i;
    s32 dx, dy, r;

    pl = &D_8013FDB0_ships[idx];
    if (pl->timer != 0) {
        pl->timer--;
        return;
    }

    p = (*D_8013FD20_playerShots);
    x = pl->posX;
    y = pl->posY;

    for (i = 0; i < 24; i++, p++) {
        if (p->active == 0) {
            continue;
        }

        if (p->owner == idx + 1) {
            continue;
        }

        dx = p->x - x;
        dy = p->y - y;
        gte_ldir12(dx, dy);
        gte_sqr0();
        gte_stmac12(dx, dy);

        if (dx + dy > 0x8FFF) {
            continue;
        }

        p->active = 0;
        Effect_Spawn_80069918(0x10A, p);
        GalaxyMonkey_Vibrate_8013E8AC(idx, 0, 1, 1);
    }

    p = D_8013FD24_enemyShots;
    for (i = 0; i < 32; i++, p++) {
        if (p->active == 0) {
            continue;
        }

        dx = p->x - x;
        dy = p->y - y;
        gte_ldir12(dx, dy);
        gte_sqr0();
        gte_stmac12(dx, dy);

        if (dx + dy < 0x4000) {
            p->active = 0;
            p->x = p->x >> 1;
            p->y = p->y >> 1;
            p->z = p->z >> 1;
            Effect_Spawn_80069918(EFFECT_EXPLOSION, p);
            GalaxyMonkey_Vibrate_8013E8AC(idx, 1, 200, 15);
            GalaxyMonkey_Vibrate_8013E8AC(idx, 0, 1, 5);
            Sound_PlaySE_800878D0(0x6C);
            GalaxyMonkey_RespawnShip_8013AEA4(idx);
            return;
        }
    }

    o = D_8013F458_enemies;
    for (i = 0; i < 16; i++, o++) {
        if (o->type == 0) {
            continue;
        }

        dx = o->body.posX - x;
        dy = o->body.posY - y;
        r = o->body.radius;
        gte_ldirv(dx, dy, r);
        gte_sqr0();
        gte_stmacv(dx, dy, r);

        if (dx + dy < r) {
            #ifdef APE_NATIVE
            v = (SVECTOR *)(uintptr_t)psx_scratchpad;
            #else
            v = (SVECTOR *)0x1F800000;
            #endif
            v->vx = x >> 1;
            v->vy = y >> 1;
            v->vz = 0x520;
            Effect_Spawn_80069918(EFFECT_EXPLOSION, v);
            Sound_PlaySE_800878D0(0x6C);
            GalaxyMonkey_Vibrate_8013E8AC(idx, 1, 200, 15);
            GalaxyMonkey_Vibrate_8013E8AC(idx, 0, 1, 5);
            GalaxyMonkey_RespawnShip_8013AEA4(idx);
            return;
        }
    }
}

// ---- Enemies --------------------------------------------------------------

void GalaxyMonkey_ClearEnemies_8013A2DC(void) {
    s32 i;

    for (i = 15; i >= 0; i--) {
        D_8013F458_enemies[i].type = 0;
    }

    D_8013FC30_kills = 0;
}

// gte_ldir312:  IR3, IR1, IR2 written from general registers in that order, hazard nops
// between -- local, gte_extra.h style (gte_ldirv writes IR1 first)
// Points per enemy type come from D_8013F19C_enemyAwards {points, text}: 200, 400, 800, 5024, 100.
void GalaxyMonkey_CheckEnemyHits_8013A308(GalaxyEnemy *o) {
    GalaxyBody *b;
    GalaxyShot *p;
    SVECTOR v;
    s32 x, y;
    s32 r;
    s32 i;
    s32 m3;
    s32 dx, dy;
    u32 c;

    b = &o->body;
    x = b->posX;
    y = b->posY;
    if ((u32)(x + 0xC00) > 0x1800 || y < -0x800 || y > 0x800) {
        o->type = 0;
        return;
    }

    r = b->radius;
    p = (*D_8013FD20_playerShots);
    for (i = 0; i < 24; i++, p++) {
        if (p->active == 0) {
            continue;
        }

        dx = p->x - x;
        dy = p->y - y;
        gte_ldir312(r, dx, dy);
        gte_sqr0();
        gte_stmacv(dx, dy, m3);

        if (dx + dy < m3) {
            p->active = 0;
            b->hit = 1;
            D_8013FC38_players.pl[p->owner - 1].score++;

            if (o->type == 1) {
                b->moveX += p->vel.v.vx >> 9;
                b->moveY += p->vel.v.vy >> 9;
            }

            if (--b->hits <= 0) {
                D_8013FC38_players.pl[p->owner - 1].score += D_8013F19C_enemyAwards[o->type - 1].pts;
                ((void (*)(s32, s32, void *, s32))GalaxyMonkey_SpawnScorePopup_8013829C)((b->posX >> 3) + 0xC0, (b->posY >> 3) + 0x80, D_8013F19C_enemyAwards[o->type - 1].str, p->owner - 1);
                o->type = 0;
                v.vx = b->posX >> 1;
                v.vy = b->posY >> 1;
                v.vz = b->posZ >> 1;
                Effect_Spawn_80069918(EFFECT_FLASH_YELLOW, &v);
                c = D_8013FC18_enemyTargets.kills++;
                if ((c & 7) == 0) {
                    GalaxyMonkey_SpawnPowerUp_8013B8F8(1, (s16 *)&b->posX, &p->vel.v.vx);
                }

                Sound_PlaySE_800878D0(0x6E);
                return;
            }
        }
    }
}

void GalaxyMonkey_UpdateEnemies_8013A588(void) {
    s32 i;
    GalaxyEnemy *e = D_8013F458_enemies;

    for (i = 0; i < 16; i++, e++) {
        if (e->type) {
            GalaxyBody *item = &e->body;

            switch (e->type) {
            case 1:
                GalaxyMonkey_UpdateEnemy1_8013BC68(item);
                break;
            case 2:
                GalaxyMonkey_UpdateEnemy2_8013BE9C(item);
                break;
            case 3:
                GalaxyMonkey_UpdateEnemy3_8013C124(item);
                break;
            case 5:
                GalaxyMonkey_UpdateEnemy5_8013C630(item);
                break;
            case 4:
                GalaxyMonkey_UpdateEnemy4_8013C3A8(item);
                break;
            }

            GalaxyMonkey_CheckEnemyHits_8013A308(e);

            if (item->hit && !item->flashed) {
                item->hit = 0;
                item->flashed = 1;
                GalaxyMonkey_DrawModelFlash_8013A900(D_800EC410_game.ot, (Vert *)(&D_800E7DC0_projVerts), (DrawModelFlashModel *)item);
            } else {
                item->flashed = 0;

                switch (item->drawKind) {
                case 0:
                    Model_Draw_80017CF4(D_800EC410_game.ot, (&D_800E7DC0_projVerts), (BoundModel *)item);
                    break;
                case 1:
                    RoomModel_Draw_80017F1C(D_800EC410_game.ot, &D_800E7DC0_projVerts, (RoomModel *)item, 6);
                    break;
                }
            }
        }
    }
}

void GalaxyMonkey_SetEnemyTargets_8013A70C(void) {
    s32 i;
    void *p;

    i = 0;
    p = &D_8013FC20_targetCentre;

    if (D_8013FC38_players.pl[0].state != GALAXY_PLAYER_STATE_OUT) {
        p = &D_8013FDD4_ship0PosX;
        D_8013FC18_enemyTargets.target[0] = &D_8013FDD4_ship0PosX;
        i = 1;
    }

    if (D_8013FC38_players.pl[1].state != GALAXY_PLAYER_STATE_OUT) {
        p = &D_8013FE48_ship1PosX;
        D_8013FC18_enemyTargets.target[i] = &D_8013FE48_ship1PosX;
        i++;
    }

    for (; i < 2; i++) {
        D_8013FC18_enemyTargets.target[i] = (s32 *)p;
    }
}

void GalaxyMonkey_CopyWords_8013A7A0(s32 *dst, s32 *src, s32 size) {
    s32 *d;
    s32 *s;
    s32 words;
    s32 w;
    s32 i;

    d = dst;
    s = src;
    words = (size + 3) >> 2;
    i = 0;

    if (words > 0) {
        do {
            w = *s;
            s += 1;
            i += 1;
            *d = w;
            d += 1;
        } while (i < words);
    }
}

s32 GalaxyMonkey_SpawnEnemy_8013A7D4(s32 type, s16 *pos) {
    s32 i;
    GalaxyEnemy *e;
    s32 n;
    s32 speed;

    e = D_8013F458_enemies;
    n = (D_8013F430_level / 10) + 2;
    if (n > 0x10) {
        n = 0x10;
    }

    for (i = 0; i < n; i++, e++) {
        if (e->type == 0) {
            GalaxyMonkey_CopyWords_8013A7A0((s32 *)&e->body, (s32 *)&D_8013FEA0_enemyTemplates[type], 0x74);
            speed = 0xA40;
            e->body.posX = pos[0];
            e->body.posY = pos[1];
            e->body.posZ = speed;
            e->body.moveX = 0;
            e->body.moveY = 0;
            *(s32 *)&e->body.dir = D_8013F424_spawnDir;
            e->type = type + 1;
            e->body.target = i & 1;
            return 0;
        }
    }

    return 1;
}

void GalaxyMonkey_DrawModelFlash_8013A900(u32 *ot, Vert *v, DrawModelFlashModel *m) {
    DrawModelFlashScratch *s;
    union { u8 *b; PrimHead *h; PrimIdx *idx; u32 *w; } p;
    PolyF4 *prim;
    u32 *o;
    s32 z;
    s32 zq;
    s32 t;
    s32 tq;

    #ifdef APE_NATIVE
    s = (DrawModelFlashScratch *)(uintptr_t)psx_scratchpad;
    #else
    s = (DrawModelFlashScratch *)0x1F800000;
    #endif
    prim = (PolyF4 *)D_800EC414_gamePrim;
    p.b = m->prims;
    s->flags = 2;

    for (;;) {
        switch (p.h->w0.b.code & 0xFC) {
        case 0x20:
        case 0x24:
        case 0x30:
        case 0x34:
            s->idx[0] = p.idx->unk4[0];
            *(u32 *)&s->sxy[0] = *(u32 *)&v[s->idx[0]].sxy;
            s->idx[1] = p.idx->unk4[1];
            *(u32 *)&s->sxy[1] = *(u32 *)&v[s->idx[1]].sxy;
            s->idx[2] = p.idx->unk4[2];
            *(u32 *)&s->sxy[2] = *(u32 *)&v[s->idx[2]].sxy;
            gte_ldsxy3c(s->sxy);
            gte_nclip();

            if ((s->sxy[0].x > 0x180) & (s->sxy[1].x > 0x180) & (s->sxy[2].x > 0x180) ||
                (s->sxy[0].y > 0x100) & (s->sxy[1].y > 0x100) & (s->sxy[2].y > 0x100)) {
                p.w += p.h->w0.b.len;
                continue;
            }

            gte_stopz(&s->opz);

            if (s->opz < 0 || v[s->idx[0]].sz < 0x1B) {
                p.w += p.h->w0.b.len;
                continue;
            }

            z = ((v[s->idx[0]].sz >> 2) + (v[s->idx[1]].sz >> 2) + (v[s->idx[2]].sz >> 2)) / 3;
            s->otz = z;

            if (z >= 0) {
                if (z < 0xFC0) {
                    t = z;
                } else {
                    t = 0xFBF;
                }
            } else {
                t = 0;
            }

            s->otz = t;
            addpDrawBackground((s->flags & 1) ? ot : ot + t, prim);
            *(u32 *)&prim->r0 = 0xFFFFFF;
            gte_stsxy3_m(&prim->xy0, &prim->xy1, &prim->xy2);
            setlen(prim, 4);
            prim->code = GPU_CODE_POLY_F3;
            prim = (PolyF4 *)((POLY_F3 *)prim + 1);
            p.w += p.h->w0.b.len;
            continue;
        case 0x28:
        case 0x2C:
        case 0x38:
        case 0x3C:
            s->idx[0] = p.idx->unk4[0];
            *(u32 *)&s->sxy[0] = *(u32 *)&v[s->idx[0]].sxy;
            s->idx[1] = p.idx->unk4[1];
            *(u32 *)&s->sxy[1] = *(u32 *)&v[s->idx[1]].sxy;
            s->idx[2] = p.idx->unk4[2];
            *(u32 *)&s->sxy[2] = *(u32 *)&v[s->idx[2]].sxy;
            s->idx[3] = p.idx->unk4[3];
            *(u32 *)&s->sxy[3] = *(u32 *)&v[s->idx[3]].sxy;
            gte_ldsxy3c(s->sxy);
            gte_nclip();

            if ((s->sxy[0].x > 0x180) & (s->sxy[1].x > 0x180) & (s->sxy[2].x > 0x180) & (s->sxy[3].x > 0x180) ||
                (s->sxy[0].y > 0x100) & (s->sxy[1].y > 0x100) & (s->sxy[2].y > 0x100) & (s->sxy[3].y > 0x100)) {
                p.w += p.h->w0.b.len;
                continue;
            }

            gte_stopz(&s->opz);
            gte_ldsxy0(*(u32 *)&s->sxy[3]);
            gte_nclip();

            if (v[s->idx[0]].sz < 0x1B) {
                p.w += p.h->w0.b.len;
                continue;
            }

            gte_stopz(&s->opz2);

            if (s->opz < 0 && s->opz2 > 0) {
                p.w += p.h->w0.b.len;
                continue;
            }

            zq = (v[s->idx[0]].sz >> 4) + (v[s->idx[1]].sz >> 4) + (v[s->idx[2]].sz >> 4) + (v[s->idx[3]].sz >> 4);
            s->otz = zq;

            if (zq >= 0) {
                if (zq < 0xFC0) {
                    tq = zq;
                } else {
                    tq = 0xFBF;
                }
            } else {
                tq = 0;
            }

            s->otz = tq;
            o = ot;

            if (!(s->flags & 1)) {
                o += tq;
            }

            addpDrawBackground(o, prim);
            prim->xy0 = *(u32 *)&s->sxy[0];
            gte_stsxy3_m(&prim->xy3, &prim->xy1, &prim->xy2);
            setlen(prim, 5);
            *(u32 *)&prim->r0 = 0xFFFFFF;
            prim->code = GPU_CODE_POLY_F4;
            prim++;
            p.w += p.h->w0.b.len;
            continue;
        }

        break;
    }

    D_800EC414_gamePrim = (u8 *)prim;
}

// ---- The player's ship and the HUD ----------------------------------------

void GalaxyMonkey_ResetPlayer_8013AE5C(s32 player) {
    GalaxyPlayer *a;
    GalaxyBody *b;

    a = &D_8013FC48_playersPl[player];
    a->state = GALAXY_PLAYER_STATE_OUT;
    b = &D_8013FDB0_ships[player];
    b->power = 0;
    a->lives = 3;
    a->score = 0;
}

void GalaxyMonkey_RespawnShip_8013AEA4(s32 player) {
    s32 y;
    GalaxyPlayer *st;
    GalaxyBody *ship;

    ship = &D_8013FDB0_ships[player];
    st = &D_8013FC48_playersPl[player];
    if (st->lives <= 0) {
        st->state = GALAXY_PLAYER_STATE_OUT;
        return;
    }

    st->lives -= 1;
    ship->power = 0;

    if (player == 0) {
        ship->posX = 0x1F4;
        y = 0x12C;
    } else {
        ship->posX = -0x1F4;
        y = -0x3C;
    }

    ship->posY = y;
    ship->posZ = 0x3D8;
    ship->up.vy = 0x1000;
    ship->dir.vz = -0x1000;
    ship->up.vx = 0;
    ship->up.vz = 0;
    ship->dir.vx = 0;
    ship->dir.vy = 0;
    st->state = GALAXY_PLAYER_STATE_FLY_IN;
    st->flyIn = 0;
}

void GalaxyMonkey_DrawShip_8013AF54(GalaxyBody *ship) {
    s32 frame;

    Matrix_FromDirYAxis_80014AA4((s32 *)&ship->dir, (s32 *)&ship->up, ship->boneMats, 0);
    frame = D_800EC410_game.frame;
    D_800F4BF0_boneAngles[0].vx = 0;
    D_800F4BF0_boneAngles[0].vy = frame * 8;
    D_800F4BF0_boneAngles[0].vz = 0;
    D_800F4BF0_boneAngles[1].vx = 0;
    D_800F4BF0_boneAngles[1].vy = frame * 32;
    D_800F4BF0_boneAngles[1].vz = 0;
    D_800F4BF0_boneAngles[2].vx = 0;
    D_800F4BF0_boneAngles[2].vy = -frame * 64;
    D_800F4BF0_boneAngles[2].vz = 0;
    Model_BuildBoneMats_80015524((SkinnedModel *)ship, 1);
    Model_ProjectVerts_80016A80((SkinnedModel *)ship);
    Model_Draw_80017CF4(D_800EC410_game.ot, D_800E7DC0_projVerts, (BoundModel *)ship);
}

void GalaxyMonkey_ShipFlyIn_8013B000(s32 player) {
    GalaxyPlayer *st;
    GalaxyBody *ship;
    s32 old;
    s32 next;
    s32 delta;

    st = &D_8013FC48_playersPl[player];
    ship = &D_8013FDB0_ships[player];

    switch (st->flyIn) {
    case 0:
        old = ship->posX;
        next = Math_StepToward_800463C4(old, 0, 0x10);
        if (old == next) {
            st->flyIn = 1;
        }

        ship->posX = next;
        break;
    case 1:
        delta = 0x200;

        if (player == 0) {
            delta = -0x200;
        }

        ship->posX = Math_StepToward_800463C4(ship->posX, delta, 0x10);
        ship->posY = Math_StepToward_800463C4(ship->posY, 0x3D8, 0x10);
        ship->posZ = Math_StepToward_800463C4(ship->posZ, 0xA40, 0x10);
        ship->dir.vx = Math_StepToward_800463C4(ship->dir.vx, 0, 0x3F);
        ship->dir.vy = Math_StepToward_800463C4(ship->dir.vy, -0x1000, 0x3F);
        ship->dir.vz = Math_StepToward_800463C4(ship->dir.vz, 0, 0x3F);
        ship->up.vx = Math_StepToward_800463C4(ship->up.vx, 0, 0x3F);
        ship->up.vy = Math_StepToward_800463C4(ship->up.vy, 0, 0x3F);
        ship->up.vz = Math_StepToward_800463C4(ship->up.vz, 0x1000, 0x3F);

        if (ship->posZ == 0xA40) {
            st->state = GALAXY_PLAYER_STATE_PLAYING;
            ship->timer = 0xB4;
        }
        break;
    default:
        return;
    }

    GalaxyMonkey_DrawShip_8013AF54(ship);
}

void GalaxyMonkey_DrawHud_8013B18C(void) {
    #ifdef APE_NATIVE
    u8 *buf = (u8 *)(uintptr_t)psx_scratchpad;
    #else
    u8 *buf = (u8 *)0x1F800000;
    #endif
    u32 t;
    s32 st;
    s32 i;
    s32 d;

    if (D_8013FC38_players.pl[0].score > 99999999) {
        D_8013FC38_players.pl[0].score = 99999999;
    }

    if (D_8013FC38_players.pl[1].score > 99999999) {
        D_8013FC38_players.pl[1].score = 99999999;
    }

    GalaxyMonkey_SetTextPalette_80138390(0);
    t = D_8013FC38_players.pl[0].score;
    buf[8] = 0;

    if (D_8013F420_playState.hiScore < t) {
        D_8013F420_playState.hiScore = t;
    }

    for (i = 7; i >= 0; i--) {
        d = t % 10;
        buf[i] = d + '0';
        t /= 10;
    }

    GalaxyMonkey_DrawText_801383A8(0x10, 0x1A, buf, 0x808080);
    GalaxyMonkey_SetTextPalette_80138390(1);
    GalaxyMonkey_DrawSmallText_8013850C(0x22, 0x12, D_8013EEFC_strPlayer1, 0x808080);
    GalaxyMonkey_SetTextPalette_80138390(1);
    t = D_8013FC38_players.pl[1].score;
    buf[8] = 0;

    if (D_8013F420_playState.hiScore < t) {
        D_8013F420_playState.hiScore = t;
    }

    for (i = 7; i >= 0; i--) {
        d = t % 10;
        buf[i] = d + '0';
        t /= 10;
    }

    GalaxyMonkey_DrawText_801383A8(0x106, 0x1A, buf, 0x808080);
    GalaxyMonkey_SetTextPalette_80138390(0);
    GalaxyMonkey_DrawSmallText_8013850C(0x118, 0x12, D_8013EF08_strPlayer2, 0x808080);
    GalaxyMonkey_SetTextPalette_80138390(2);
    st = D_8013F420_playState.hiScore;

    for (i = 7; i >= 0; i--) {
        d = st % 10;
        buf[i] = d + '0';
        st /= 10;
    }

    GalaxyMonkey_DrawText_801383A8(0x90, 0x1A, buf, 0x808080);
    GalaxyMonkey_DrawSmallText_8013850C(0x98, 0x12, D_8013EF14_strHighScore, 0x808080);

    if (D_8013FC38_players.pl[0].state) {
        for (i = 0; i < D_8013FC38_players.pl[0].lives; i++) {
            GalaxyMonkey_DrawLifeIcon_8013B484(0x10 + i * 0x18, 0x24);
        }
    }

    if (D_8013FC38_players.pl[1].state) {
        for (i = 0; i < D_8013FC38_players.pl[1].lives; i++) {
            GalaxyMonkey_DrawLifeIcon_8013B484(0x150 - i * 0x18, 0x24);
        }
    }
}

DrawLifeIconPacket *GalaxyMonkey_DrawLifeIcon_8013B484(s32 x, s32 y) {
    u32 *ot;
    DrawLifeIconPacket *p = (DrawLifeIconPacket *)D_800EC410_game.prim;

    setlen(p, 5);
    p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    p->uv = 0x40A0;
    p->mode = _get_mode(0, 1, getTPage(0, 0, 960, 0));
    p->clut = 0x3A7F;
    p->x = x;
    p->y = y;
    p->size = 0x200020;
    ot = D_800EC410_game.ot;
    addPrim24(ot, p);
    return D_800EC410_game.prim = p + 1;
}

// ---- Wave script ----------------------------------------------------------

void GalaxyMonkey_ResetWaveScript_8013B4F4(void) {
    D_8013F420_playState.pc = (GalaxyWaveCmd *)D_8013F1C4_waveScript;
    D_8013F420_playState.spawnDirY = 0x1000;
    D_8013F420_playState.text = D_8013EF20_strLevel000;
    D_8013F420_playState.wait = 0;
    D_8013F420_playState.spawnDirX = 0;
    D_8013F420_playState.unk08 = 0;
    D_8013F420_playState.level = 0;
    D_8013F420_playState.delay = 300;
}

s32 GalaxyMonkey_CountEnemies_8013B538(void) {
    GalaxyEnemy *p;
    s32 count;
    s32 i;

    p = D_8013F458_enemies;
    count = 0;

    for (i = 0xF; i >= 0; i--) {
        if (p->type != 0) {
            count++;
        }

        p++;
    }

    return count;
}

// Commands are 4 bytes {op, a, b, c}: 1 spawn type a at (b*19, c*12), 2 wait for no enemies, 3 direction given to new enemies (spawnDirX/Y = b<<6, c<<6), 4 wait b*c frames, 5 edge warning a for b frames, 6 level +1, 7 show "LEVEL nnn", 0xFF restart (pc = D_8013F1C0_waveScriptLoop, which is D_8013F1C4_waveScript - 4, so the pc++ after the switch lands on the first command).
void GalaxyMonkey_RunWaveScript_8013B570(void) {
    GalaxyWaveCmd *pc = D_8013F420_playState.pc;
    #ifdef APE_NATIVE
    s16 *v = (s16 *)(uintptr_t)psx_scratchpad;
    #else
    s16 *v = (s16 *)0x1F800000;
    #endif

    if (D_8013FC38_players.pl[0].state + D_8013FC38_players.pl[1].state == 0) {
        return;
    }

    if (D_8013F420_playState.delay > 0) {
        D_8013F420_playState.delay--;
        return;
    }

    if (D_8013F420_playState.wait > 0) {
        D_8013F420_playState.wait--;
        return;
    }

    switch (pc->op) {
    case 1:
        v[0] = pc->b * 19;
        v[1] = pc->c * 12;

        #ifdef APE_NATIVE
        if (GalaxyMonkey_SpawnEnemy_8013A7D4(pc->a, (s16 *)(uintptr_t)psx_scratchpad) == 0) {
        #else
        if (GalaxyMonkey_SpawnEnemy_8013A7D4(pc->a, (s16 *)0x1F800000) == 0) {
        #endif
            if (pc->b == 0x7F) {
                GalaxyMonkey_SetEdgeWarning_8013C83C(3, 0x1E);
            } else if (pc->b == -0x7F) {
                GalaxyMonkey_SetEdgeWarning_8013C83C(2, 0x1E);
            } else if (pc->c == 0x7F) {
                GalaxyMonkey_SetEdgeWarning_8013C83C(1, 0x1E);
            } else if (pc->c == -0x7F) {
                GalaxyMonkey_SetEdgeWarning_8013C83C(0, 0x1E);
            }
        }
        break;
    case 2:
        if (GalaxyMonkey_CountEnemies_8013B538() != 0) {
            pc--;
        }
        break;
    case 0xFF:
        pc = D_8013F1C0_waveScriptLoop;
        break;
    case 4:
        D_8013F420_playState.wait = pc->b * pc->c;
        break;
    case 3:
        D_8013F420_playState.spawnDirX = pc->b << 6;
        D_8013F420_playState.spawnDirY = pc->c << 6;
        break;
    case 5:
        GalaxyMonkey_SetEdgeWarning_8013C83C(pc->a, pc->b);
        break;
    case 6:
        if (++D_8013F420_playState.level > 100) {
            D_8013F420_playState.level = 101;
        }
        break;
    case 7:
        if (D_8013F420_playState.level != 101) {
            u8 *text;
            GalaxyMonkey_SetTextPalette_80138390(2);
            text = D_8013F420_playState.text;

            if (D_8013F420_playState.level >= 100) {
                text[6] = 'M';
                text[7] = 'A';
                text[8] = 'X';
            } else {
                text[6] = D_8013F420_playState.level / 100 % 10 + '0';
                text[7] = D_8013F420_playState.level / 10 % 10 + '0';
                text[8] = D_8013F420_playState.level % 10 + '0';
            }

            GalaxyMonkey_ShowMessage_80138120(0x88, 0x70, text, 0x8C);
        }
        break;
    case 0:
        break;
    }

    D_8013F420_playState.pc = pc + 1;
}

// ---- Power-ups ------------------------------------------------------------

void GalaxyMonkey_ClearPowerUps_8013B8D0(void) {
    s32 i;

    for (i = 4; i >= 0; i--) {
        D_8013FD30_powerUps[i].kind = 0;
    }
}

void GalaxyMonkey_SpawnPowerUp_8013B8F8(s16 kind, s16 *pos, s16 *vel) {
    s32 i;

    for (i = 0; i < 5; i++) {
        if (D_8013FD30_powerUps[i].kind == 0) {
            D_8013FD30_powerUps[i].kind = kind;
            D_8013FD30_powerUps[i].x = pos[0];
            D_8013FD30_powerUps[i].y = pos[2];
            D_8013FD30_powerUps[i].z = 0xA40;
            D_8013FD30_powerUps[i].vx = -vel[0];
            D_8013FD30_powerUps[i].vy = -vel[1];
            return;
        }
    }
}

void GalaxyMonkey_UpdatePowerUps_8013B96C(void) {
    #ifdef APE_NATIVE
    SVECTOR *sp = (SVECTOR *)(uintptr_t)psx_scratchpad;
    #else
    SVECTOR *sp = (SVECTOR *)0x1F800000;
    #endif
    UpdateEnemyShotsPacket *p = (UpdateEnemyShotsPacket *)D_800EC410_game.prim;
    u32 *ot = D_800EC410_game.ot;
    s32 i;

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);

    for (i = 0; i < 5; i++) {
        if (D_8013FD30_powerUps[i].kind) {
            s32 x = D_8013FD30_powerUps[i].x + (D_8013FD30_powerUps[i].vx >> 9);
            s32 y = D_8013FD30_powerUps[i].y + (D_8013FD30_powerUps[i].vy >> 9);
            s32 f;

            if (x < -0x600 || x > 0x600 || y > 0x500 || y < -0x500) {
                D_8013FD30_powerUps[i].kind = 0;
                continue;
            }

            sp[4].vx = x - 0x80;
            sp[4].vy = y - 0x80;
            sp[4].vz = 0xA40;
            gte_ldv0_m(&sp[4]);
            gte_rtps();
            D_8013FD30_powerUps[i].x = x;
            D_8013FD30_powerUps[i].y = y;
            setlen(p, 5);
            p->mode = _get_mode(0, 1, getTPage(0, 1, 512, 256));
            p->color.b[3] = 0x65;
            f = (D_800EC410_game.frame >> 2) & 0x1F;
            if (f >= 7) {
                f = 0;
            }

            p->uv = (f << 5) | 0x4000;
            p->wh = 0x200020;
            p->clut = 0x3A5F;
            gte_stsxy_m(&p->x);
            addPrim24m(ot, p);
            p++;
        }
    }

    D_800EC410_game.prim = p;
}

// gte_ldir12:  IR1/IR2 written from general registers with the hazard nop between --
// local, gte_extra.h style (the two-register form of gte_ldirv)
void GalaxyMonkey_CollectPowerUps_8013BB00(s32 player) {
    GalaxyBody *pl;
    s32 px, py;
    s32 a, b;
    s32 i;
    GalaxyPowerUp *arr;

    pl = &D_8013FDB0_ships[player];
    arr = D_8013FD30_powerUps;
    px = pl->posX;
    py = pl->posY;

    for (i = 0; i < 5; i++) {
        if (arr[i].kind != 0) {
            a = arr[i].x - px;
            b = arr[i].y - py;
            gte_ldir12(a, b);
            gte_sqr0();
            gte_ReadMac1(a);
            gte_ReadMac2(b);

            if (a + b < 0x9000) {
                if (arr[i].kind == 1) {
                    if (pl->power < 2) {
                        pl->power++;
                    } else {
                        ((void (*)(s32, s32, void *, s32))GalaxyMonkey_SpawnScorePopup_8013829C)((pl->posX >> 3) + 0xC0, (pl->posY >> 3) + 0x80, D_8013EF2C_str500, player);
                        D_8013FC38_players.pl[player].score += 500;
                    }
                }

                arr[i].kind = 0;
                Sound_PlaySE_800878D0(0xD);
            }
        }
    }
}

// ---- Enemy kinds ----------------------------------------------------------

void GalaxyMonkey_UpdateEnemy1_8013BC68(GalaxyBody *it) {
    GalaxyAnimRange *a;
    s32 *t;
    s32 v, c;
    u32 s;
    u16 f;
    VECTOR scale;

    f = it->animFrame + 1;
    a = (GalaxyAnimRange *)((it->anim << 2) + PTOI(u32, it->ranges));
    it->animFrame = f;

    if (a->end < f) {
        it->animFrame = a->start;
    }

    it->dir.vz = -0x1000;
    it->up.vy = 0x1000;
    it->dir.vx = 0;
    it->dir.vy = 0;
    it->up.vx = 0;
    it->up.vz = 0;

    if (((State *)&D_8013F442_playMode)->mode != GALAXY_MODE_HOWTO) {
        if (GalaxyMonkey_ClaimGridCell_80138998(it->posX + it->moveX, it->posY + it->moveY)) {
            t = D_8013FC18_enemyTargets.target[it->target];
            it->posX += it->moveX;
            it->posY += it->moveY;
            it->moveX += (it->posX < t[0]) ? 1 : -1;
            it->moveY += (it->posY < t[1]) ? 1 : -1;
            v = it->moveX;
            c = v < -0x10 ? -0x10 : (v > 0x10 ? 0x10 : v);
            it->moveX = c;
            v = it->moveY;
            c = v < -0x10 ? -0x10 : (v > 0x10 ? 0x10 : v);
            it->moveY = c;
        } else {
            it->moveX = 0;
            it->moveY = 0;
        }
    }

    it->posZ = 0xA40;
    Matrix_FromDirYAxis_80014AA4((s32 *)&it->dir, (s32 *)&it->up, it->boneMats, 0);

    if (((State *)&D_8013F442_playMode)->mode != GALAXY_MODE_HOWTO) {
        s = ((0x10 - it->hits) << 12) / 3 + 0x1000;
    } else {
        s = 0x1800;
    }

    scale.vx = s;
    scale.vy = s;
    scale.vz = s;
    ScaleMatrixL(it->boneMats, &scale);
    it->radius = (s * 3) >> 7;
    Model_PoseBones_800157A0((SkinnedModel *)it, 1);
    Model_ProjectVerts_80016A80((SkinnedModel *)it);
}

void GalaxyMonkey_UpdateEnemy2_8013BE9C(GalaxyBody *it) {
    GalaxyAnimRange *a;
    s32 *t;
    s32 v, c;
    u32 s;
    u16 f;
    SVECTOR sv;
    VECTOR scale;

    f = it->animFrame + 1;
    a = (GalaxyAnimRange *)((it->anim << 2) + PTOI(u32, it->ranges));
    it->animFrame = f;

    if (a->end < f) {
        it->animFrame = a->start;
    }

    it->dir.vy = 0x1000;
    it->up.vz = -0x1000;
    it->dir.vx = 0;
    it->dir.vz = 0;
    it->up.vx = 0;
    it->up.vy = 0;

    if (((State *)&D_8013F442_playMode)->mode != GALAXY_MODE_HOWTO) {
        if ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8 < 8) {
            s32 *p = D_8013FC18_enemyTargets.target[it->target];
            sv.vx = p[0] - it->posX;
            sv.vy = p[1] - it->posY;
            sv.vz = 0;
            VectorNormalSS(&sv, &sv);
            GalaxyMonkey_SpawnEnemyShot_80139508((u16 *)&it->posX, (Vec2s *)&sv, 1);
        }

        if (GalaxyMonkey_ClaimGridCell_80138998(it->posX + it->moveX, it->posY + it->moveY)) {
            t = D_8013FC18_enemyTargets.target[it->target];
            it->posX += it->moveX;
            it->posY += it->moveY;
            it->moveX += (it->posX < t[0]) ? 1 : -1;
            it->moveY += (it->posY < t[1]) ? 1 : -1;
            v = it->moveX;
            c = v < -0x10 ? -0x10 : (v > 0x10 ? 0x10 : v);
            it->moveX = c;
            v = it->moveY;
            c = v < -0x10 ? -0x10 : (v > 0x10 ? 0x10 : v);
            it->moveY = c;
        } else {
            it->moveX = 0;
            it->moveY = 0;
        }
    }

    it->posZ = 0xA40;
    Matrix_FromDirYAxis_80014AA4((s32 *)&it->dir, (s32 *)&it->up, it->boneMats, 0);

    if (((State *)&D_8013F442_playMode)->mode != GALAXY_MODE_HOWTO) {
        s = 0x2000;
    } else {
        s = 0x1000;
    }

    scale.vx = s;
    scale.vy = s;
    scale.vz = s;
    ScaleMatrixL(it->boneMats, &scale);
    it->radius = (s * 3) >> 7;
    Model_PoseBones_800157A0((SkinnedModel *)it, 1);
    Model_ProjectVerts_80016A80((SkinnedModel *)it);
}

void GalaxyMonkey_UpdateEnemy3_8013C124(GalaxyBody *it) {
    GalaxyAnimRange *a;
    s32 *t;
    s32 v, c;
    u32 s;
    u16 f;
    SVECTOR sv;
    VECTOR scale;

    f = it->animFrame + 1;
    a = (GalaxyAnimRange *)((it->anim << 2) + PTOI(u32, it->ranges));
    it->animFrame = f;

    if (a->end < f) {
        it->animFrame = a->start;
    }

    it->dir.vy = 0x1000;
    it->up.vz = 0x1000;
    it->dir.vx = 0;
    it->dir.vz = 0;
    it->up.vx = 0;
    it->up.vy = 0;

    if (((State *)&D_8013F442_playMode)->mode != GALAXY_MODE_HOWTO) {
        if ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8 < 8) {
            s32 *p = D_8013FC18_enemyTargets.target[it->target];
            sv.vx = p[0] - it->posX;
            sv.vy = p[1] - it->posY;
            sv.vz = 0;
            VectorNormalSS(&sv, &sv);
            GalaxyMonkey_SpawnEnemyShot_80139508((u16 *)&it->posX, (Vec2s *)&sv, 1);
        }

        if (GalaxyMonkey_ClaimGridCell_80138998(it->posX + it->moveX, it->posY + it->moveY)) {
            t = D_8013FC18_enemyTargets.target[it->target];
            it->posX += it->moveX;
            it->posY += it->moveY;
            it->moveX += (it->posX < t[0]) ? 1 : -1;
            it->moveY += (it->posY < t[1]) ? 1 : -1;
            v = it->moveX;
            c = v < -0x10 ? -0x10 : (v > 0x10 ? 0x10 : v);
            it->moveX = c;
            v = it->moveY;
            c = v < -0x10 ? -0x10 : (v > 0x10 ? 0x10 : v);
            it->moveY = c;
        } else {
            it->moveX = 0;
            it->moveY = 0;
        }
    }

    it->posZ = 0xA40;
    Matrix_FromDirYAxis_80014AA4((s32 *)&it->dir, (s32 *)&it->up, it->boneMats, 0);

    if (((State *)&D_8013F442_playMode)->mode != GALAXY_MODE_HOWTO) {
        s = 0x3000;
    } else {
        s = 0x1800;
    }

    scale.vx = s;
    scale.vy = s;
    scale.vz = s;
    ScaleMatrixL(it->boneMats, &scale);
    it->radius = (s * 3) >> 7;
    Model_PoseBones_800157A0((SkinnedModel *)it, 1);
    Model_ProjectVerts_80016A80((SkinnedModel *)it);
}

void GalaxyMonkey_UpdateEnemy4_8013C3A8(GalaxyBody *e) {
    #ifdef APE_NATIVE
    UpdateEnemy4Scratch *sc = (UpdateEnemy4Scratch *)(uintptr_t)psx_scratchpad;
    #else
    UpdateEnemy4Scratch *sc = (UpdateEnemy4Scratch *)0x1F800000;
    #endif

    e->posZ = 0xA40;

    if (D_8013F442_playMode != GALAXY_MODE_HOWTO) {
        e->posX += e->dir.vx >> 8;
        e->posY += e->dir.vy >> 8;
        sc->rot.vx = e->dir.vx;
        sc->rot.vy = e->dir.vy;
        sc->rot.vz = 0;
    } else {
        sc->rot.vx = -0x1000;
        sc->rot.vy = 0;
        sc->rot.vz = 0;
    }

    sc->scale.vx = 0;
    sc->scale.vy = 0;
    sc->scale.vz = 0x1000;
    Matrix_FromDirYAxis_80014AA4((s32 *)&sc->rot, (s32 *)&sc->scale, D_800E9D20_boneMats, 0);
    Matrix_Identity_8004639C((MATRIX *)sc);
    RotMatrixX(D_800EC410_game.frame * 32, sc);
    MulMatrix(D_800E9D20_boneMats, sc);
    D_800E9D20_boneMats[0].t[0] = e->posX;
    D_800E9D20_boneMats[0].t[1] = e->posY;
    D_800E9D20_boneMats[0].t[2] = 0xA40;

    if (D_8013F442_playMode == GALAXY_MODE_HOWTO) {
        sc->sv.vx = 0x800;
        sc->sv.vy = 0x800;
        sc->sv.vz = 0x800;
        ScaleMatrixL(D_800E9D20_boneMats, &sc->sv);
    }

    CompMatrix(&D_800E7980_viewMatrix, D_800E9D20_boneMats, D_800E9D20_boneMats);
    RoomModel_Project_8001610C((RoomModel *)e, D_800E9D20_boneMats, (s32 *)&D_800E7DC0_projVerts);
}

void GalaxyMonkey_TurnToward_8013C514(SVECTOR *a, SVECTOR *b, s32 c) {
    s32 cross;
    s32 ang;

    if ((((a->vx * b->vx) + (a->vy * b->vy)) >> 12) < rcos(c)) {
        #ifdef APE_NATIVE
        Matrix_Identity_8004639C((void *)(uintptr_t)psx_scratchpad);
        #else
        Matrix_Identity_8004639C((void *)0x1F800000);
        #endif
        cross = ((a->vx * b->vy) - (a->vy * b->vx)) / 4096;
        ang = -c;

        if (cross <= 0) {
            ang = c;
        }

        #ifdef APE_NATIVE
        RotMatrixZ(ang, (void *)(uintptr_t)psx_scratchpad);
        #else
        RotMatrixZ(ang, (void *)0x1F800000);
        #endif
        #ifdef APE_NATIVE
        ApplyMatrixSV((void *)(uintptr_t)psx_scratchpad, b, b);
        #else
        ApplyMatrixSV((void *)0x1F800000, b, b);
        #endif
    } else {
        *b = *a;
    }

    VectorNormalSS(b, b);
}

void GalaxyMonkey_UpdateEnemy5_8013C630(GalaxyBody *actor) {
    UpdateEnemy5Scratch *sp;

    #ifdef APE_NATIVE
    sp = (UpdateEnemy5Scratch *)(uintptr_t)psx_scratchpad;
    #else
    sp = (UpdateEnemy5Scratch *)0x1F800000;
    #endif
    actor->posZ = 0xA40;

    if (D_8013F442_playMode != GALAXY_MODE_HOWTO) {
        D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1;
        if ((D_800AE9D0_rand1 >> 8) < 2) {
            GalaxyMonkey_SpawnEnemyShot3Way_801395F8(&actor->posX, &actor->dir, (void *)1);
        }

        if (GalaxyMonkey_ClaimGridCell_80138998(actor->posX + actor->moveX, actor->posY + actor->moveY) != 0) {
            actor->posX += (((u16)actor->dir.vx << 16)) >> 24;
            actor->posY += (((u16)actor->dir.vy << 16)) >> 24;
        }

        sp->rot.vx = actor->dir.vx;
        sp->rot.vy = actor->dir.vy;
        sp->rot.vz = 0;
        sp->scl.vx = 0;
        sp->scl.vy = 0;
        sp->scl.vz = 0x1000;
        sp->vec.vx = D_8013FC18_enemyTargets.target[actor->target][0] - actor->posX;
        sp->vec.vy = ((u16 *)D_8013FC18_enemyTargets.target[actor->target])[2] - actor->posY;
        sp->vec.vz = 0;
        VectorNormalSS(&sp->vec, &sp->vec);
        GalaxyMonkey_TurnToward_8013C514(&sp->vec, &sp->rot, 0xB);
        actor->dir.vx = sp->rot.vx;
        actor->dir.vy = sp->rot.vy;
    } else {
        sp->rot.vx = -0x1000;
        sp->rot.vy = 0;
        sp->rot.vz = 0;
        sp->scl.vx = 0;
        sp->scl.vy = 0;
        sp->scl.vz = 0x1000;
    }

    Matrix_FromDirYAxis_80014AA4((s32 *)&sp->rot, (s32 *)&sp->scl, D_800E9D20_boneMats, 0);
    D_800E9D20_boneMats[0].t[0] = actor->posX;
    D_800E9D20_boneMats[0].t[1] = actor->posY;
    D_800E9D20_boneMats[0].t[2] = 0xA40;
    CompMatrix(&D_800E7980_viewMatrix, D_800E9D20_boneMats, D_800E9D20_boneMats);
    RoomModel_Project_8001610C((RoomModel *)actor, D_800E9D20_boneMats, (s32 *)D_800E7DC0_projVerts);
}

// ---- Edge warnings --------------------------------------------------------

void GalaxyMonkey_ClearEdgeWarnings_8013C830(void) {
    (*(s32 *)&D_8013FD6C_edgeWarnings) = 0;
}

void GalaxyMonkey_SetEdgeWarning_8013C83C(s32 edge, s8 warn) {
    D_8013FD6C_edgeWarnings[edge] = warn;
}

void GalaxyMonkey_DrawEdgeWarnings_8013C850(void) {
    DrawEdgeWarningsPacket *p = (DrawEdgeWarningsPacket *)D_800EC410_game.prim;
    u32 *ot = D_800EC410_game.ot;
    s32 i;

    if (D_800EC410_game.frame & 1) {
        return;
    }

    i = D_8013FD6C_edgeWarnings[0];
    if (i > 0) {
        D_8013FD6C_edgeWarnings[0] = i - 1;

        for (i = 0; i < 0x180; i += 0x20) {
            *(u32 *)&p->r = 0x606060;
            setlen(p, 5);
            p->mode = _get_mode(0, 1, getTPage(0, 1, 512, 256));
            p->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS);
            p->xy = i | (8 << 16);
            p->uv = 0x2000;
            p->wh = 0x200020;
            p->clut = 0x3A9F;
            addp(ot, p);
            p++;
        }
    }

    i = D_8013FD6C_edgeWarnings[1];
    if (i > 0) {
        D_8013FD6C_edgeWarnings[1] = i - 1;

        for (i = 0; i < 0x180; i += 0x20) {
            *(u32 *)&p->r = 0x606060;
            setlen(p, 5);
            p->mode = _get_mode(0, 1, getTPage(0, 1, 512, 256));
            p->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS);
            p->xy = i | (0xC8 << 16);
            p->uv = 0x2000;
            p->wh = 0x200020;
            p->clut = 0x3A9F;
            addp(ot, p);
            p++;
        }
    }

    i = D_8013FD6C_edgeWarnings[2];
    if (i > 0) {
        D_8013FD6C_edgeWarnings[2] = i - 1;

        for (i = 8; i < 0xE0; i += 0x20) {
            *(u32 *)&p->r = 0x606060;
            setlen(p, 5);
            p->mode = _get_mode(0, 1, getTPage(0, 1, 512, 256));
            p->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS);
            p->xy = i << 16;
            p->uv = 0x2000;
            p->wh = 0x200020;
            p->clut = 0x3A9F;
            addp(ot, p);
            p++;
        }
    }

    i = D_8013FD6C_edgeWarnings[3];
    if (i > 0) {
        D_8013FD6C_edgeWarnings[3] = i - 1;

        for (i = 8; i < 0xE0; i += 0x20) {
            *(u32 *)&p->r = 0x606060;
            setlen(p, 5);
            p->mode = _get_mode(0, 1, getTPage(0, 1, 512, 256));
            p->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS);
            p->xy = (i << 16) | 0x160;
            p->uv = 0x2000;
            p->wh = 0x200020;
            p->clut = 0x3A9F;
            addp(ot, p);
            p++;
        }
    }

    D_800EC410_game.prim = p;
}

// ---- Clock ----------------------------------------------------------------

void GalaxyMonkey_DrawSegmentDigit_8013CAD4(s32 digit, s32 x, s32 y, s32 shift) {
    PacketCursor p;
    u32 *ot = D_800EC410_game.ot;
    s32 i;

    p.drawSegmentDigitPolyF4 = (DrawSegmentDigitPolyF4 *)D_800EC410_game.prim;

    for (i = 0; i < 10; i++) {
        if (D_8013F3BC_segmentMasks[digit] & (1 << i)) {
            p.drawSegmentDigitPolyF4->color.w = 0xFF00;
            setlen(p.drawSegmentDigitPolyF4, 5);
            setcode(p.drawSegmentDigitPolyF4, GPU_CODE_POLY_F4);
            p.drawSegmentDigitPolyF4->x0 = x + (D_8013F36C_segmentLines[i][0] >> shift);
            p.drawSegmentDigitPolyF4->y0 = y + (D_8013F36C_segmentLines[i][1] >> shift);
            p.drawSegmentDigitPolyF4->x1 = x + (D_8013F36C_segmentLines[i][2] >> shift);
            p.drawSegmentDigitPolyF4->y1 = y + (D_8013F36C_segmentLines[i][3] >> shift);
            p.drawSegmentDigitPolyF4->x2 = x + (D_8013F36C_segmentLines[i][4] >> shift);
            p.drawSegmentDigitPolyF4->y2 = y + (D_8013F36C_segmentLines[i][5] >> shift);
            p.drawSegmentDigitPolyF4->x3 = x + (D_8013F36C_segmentLines[i][6] >> shift);
            p.drawSegmentDigitPolyF4->y3 = y + (D_8013F36C_segmentLines[i][7] >> shift);
            addp(ot, p.drawSegmentDigitPolyF4);
            p.drawSegmentDigitPolyF4++;
        }
    }

    setDrawTPage(p.tpage, 0, 1, getTPage(0, 1, 0, 0));
    addp(ot, p.drawSegmentDigitPolyF4);
    p.drawSegmentDigitPolyF4 = (DrawSegmentDigitPolyF4 *)(p.tpage + 1);
    D_800EC410_game.prim = p.drawSegmentDigitPolyF4;
}

void GalaxyMonkey_UpdateClock_8013CC30(void) {
    s32 frames;
    s32 val;

    frames = D_8013F420_playState.clock;
    if (frames < 0) {
        return;
    }

    if (D_8013F420_playState.delay > 0) {
        return;
    }

    val = frames / 3000;
    GalaxyMonkey_DrawSegmentDigit_8013CAD4(val / 10, 0xF8, 0xC4, 2);
    GalaxyMonkey_DrawSegmentDigit_8013CAD4(val % 10, 0x10A, 0xC4, 2);
    GalaxyMonkey_DrawSegmentDigit_8013CAD4(0xA, 0x11C, 0xC4, 2);

    val = (frames / 50) - (val * 60);
    GalaxyMonkey_DrawSegmentDigit_8013CAD4(val / 10, 0x12E, 0xC4, 2);
    GalaxyMonkey_DrawSegmentDigit_8013CAD4(val % 10, 0x140, 0xC4, 2);

    if (frames > 0) {
        D_8013F420_playState.clock = frames - 1;
        return;
    }

    D_8013F420_playState.clock = -1;

    if (D_8013FC38_players.pl[0].state != GALAXY_PLAYER_STATE_OUT) {
        D_8013FC38_players.pl[0].lives = D_8013FC38_players.pl[0].lives + 1;
    }

    if (D_8013FC38_players.pl[1].state != GALAXY_PLAYER_STATE_OUT) {
        D_8013FC38_players.pl[1].lives = D_8013FC38_players.pl[1].lives + 1;
    }

    D_8013FC38_players.pl[0].state = GALAXY_PLAYER_STATE_OUT;
    D_8013FC38_players.pl[1].state = GALAXY_PLAYER_STATE_OUT;
}

// ---- How to play ----------------------------------------------------------

void GalaxyMonkey_HowToDrawSticks_8013CDE8(void) {
    MATRIX mat;
    MATRIX stickMat;
    VECTOR scale;
    SVECTOR rot;
    s32 frame;

    if (D_800EC410_game.frame < 0x781) {
        Matrix_Identity_8004639C(&mat);
        mat.t[0] = -0x30;
        frame = D_800EC410_game.frame;
        if ((u32)frame < 0x680) {
            mat.t[1] = 0x50;
        } else {
            mat.t[1] = frame - 0x630;
        }

        mat.t[2] = 0x180;
        scale.vx = 0x400;
        scale.vy = 0x400;
        scale.vz = 0x400;
        ScaleMatrix(&mat, &scale);
        CompMatrix(&mat, &D_800E7980_viewMatrix, &mat);
        RoomModel_Project_8001610C(D_80140260_stickBaseModel, &mat, (s32 *)D_800E7DC0_projVerts);
        RoomModel_Draw_80017F1C(D_800EC410_game.ot + 0x40, D_800E7DC0_projVerts, D_80140260_stickBaseModel, 0);

        Matrix_Identity_8004639C(&stickMat);
        rot.vz = 0;
        rot.vx = D_8013FC38_players.pl[0].stick[3] * 4;
        rot.vy = -(D_8013FC38_players.pl[0].stick[2] * 4);
        mat.t[2] -= 0x10;
        RotMatrixZYX(&rot, &stickMat);
        CompMatrix(&mat, &stickMat, &stickMat);
        RoomModel_Project_8001610C(D_80140260_stickBaseModel - 1, &stickMat, (s32 *)D_800E7DC0_projVerts);
        RoomModel_Draw_80017F1C(D_800EC410_game.ot, D_800E7DC0_projVerts, D_80140260_stickBaseModel - 1, 0);

        Matrix_Identity_8004639C(&mat);
        mat.t[0] = 0x30;
        frame = D_800EC410_game.frame;
        if ((u32)frame < 0x680) {
            mat.t[1] = 0x50;
        } else {
            mat.t[1] = frame - 0x630;
        }

        mat.t[2] = 0x180;
        scale.vx = 0x400;
        scale.vy = 0x400;
        scale.vz = 0x400;
        ScaleMatrix(&mat, &scale);
        CompMatrix(&mat, &D_800E7980_viewMatrix, &mat);
        RoomModel_Project_8001610C(D_80140260_stickBaseModel, &mat, (s32 *)D_800E7DC0_projVerts);
        RoomModel_Draw_80017F1C(D_800EC410_game.ot + 0x40, D_800E7DC0_projVerts, D_80140260_stickBaseModel, 0);

        Matrix_Identity_8004639C(&stickMat);
        rot.vz = 0;
        rot.vx = D_8013FC38_players.pl[0].stick[1] * 4;
        rot.vy = -(D_8013FC38_players.pl[0].stick[0] * 4);
        mat.t[2] -= 0x10;
        RotMatrixZYX(&rot, &stickMat);
        CompMatrix(&mat, &stickMat, &stickMat);
        RoomModel_Project_8001610C(D_80140260_stickBaseModel - 1, &stickMat, (s32 *)D_800E7DC0_projVerts);
        RoomModel_Draw_80017F1C(D_800EC410_game.ot, D_800E7DC0_projVerts, D_80140260_stickBaseModel - 1, 0);
    }
}

void GalaxyMonkey_HowToMovePointer_8013D07C(s32 state) {
    s32 prev = D_8013FD70_howToPointer.state;
    SVECTOR *sp;

    switch (state) {
    case 0:
        D_8013FD70_howToPointer.x = 0;
        D_8013FD70_howToPointer.y = 0xBE;
        D_8013FD70_howToPointer.state = state;
        break;
    case 1:
        D_8013FD70_howToPointer.x = Math_StepToward_800463C4(D_8013FD70_howToPointer.x, 0x94, 8);
        D_8013FD70_howToPointer.y = Math_StepToward_800463C4(D_8013FD70_howToPointer.y, 0xBE, 8);
        D_8013FD70_howToPointer.state = state;
        break;
    case 2:
        D_8013FD70_howToPointer.x = Math_StepToward_800463C4(D_8013FD70_howToPointer.x, 0xEC, 8);
        D_8013FD70_howToPointer.y = Math_StepToward_800463C4(D_8013FD70_howToPointer.y, 0xBE, 8);
        D_8013FD70_howToPointer.state = state;
        break;
    case 3:
        if (D_8013FD30_powerUps[0].kind == 0) {
            D_8013FD70_howToPointer.state = GALAXY_POINTER_HIDDEN;
            return;
        }

        SetRotMatrix(&D_800E7980_viewMatrix);
        SetTransMatrix(&D_800E7980_viewMatrix);
        #ifdef APE_NATIVE
        sp = (SVECTOR *)(uintptr_t)psx_scratchpad;
        #else
        sp = (SVECTOR *)0x1F800000;
        #endif
        sp[4].vz = 0xA40;
        sp[4].vx = D_8013FD30_powerUps[0].x;
        sp[4].vy = D_8013FD30_powerUps[0].y;
        gte_ldv0_m(&sp[4]);
        gte_rtps();
        gte_stsxy_m(&sp[4]);
        sp[4].vy += 2;
        D_8013FD70_howToPointer.x = Math_StepToward_800463C4(D_8013FD70_howToPointer.x, sp[4].vx, 8);
        D_8013FD70_howToPointer.y = Math_StepToward_800463C4(D_8013FD70_howToPointer.y, sp[4].vy, 8);
        D_8013FD70_howToPointer.state = state;
        D_8013FD70_howToPointer.powerUp.w = *(s32 *)&sp[4];
        break;
    }

    if (state > 0 && prev != state) {
        Sound_PlaySE_800878D0(0x24);
    }
}

void GalaxyMonkey_HowToDrawLabels_8013D228(void) {
    PacketCursor prim;
    s32 i;
    s32 j;
    s32 x, y;
    s32 s, c;

    prim.b = (u8 *)D_800EC410_game.prim;

    if (D_8013FD70_howToPointer.state != GALAXY_POINTER_HIDDEN) {
        x = D_8013FD70_howToPointer.x;
        y = D_8013FD70_howToPointer.y;

        for (i = 0; i < 3; i++) {
            LineF5 *p = prim.lineF5;
            s = rsin((D_800EC410_game.frame + i * 2) << 5) >> 7;
            c = rcos((D_800EC410_game.frame + i * 2) << 5) >> 7;
            setlen(p, 7);
            *(u32 *)&p->r0 = (i + 2) << 13;
            p->code = GPU_CODE_LINE_F4;
            p->x4 = p->x0 = x + c;
            p->y4 = p->y0 = y + s;
            p->x1 = x - s;
            p->y1 = y + c;
            p->x2 = x - c;
            p->y2 = y - s;
            p->pad = 0x55555555;
            p->x3 = x + s;
            p->y3 = y - c;
            p->code |= 2;
            addp(D_800EC410_game.ot, p);
            prim.lineF5++;
        }
    }

    D_800EC410_game.prim = prim.b;

    if (D_800EC410_game.frame <= 0x680) {
        for (j = 0; j < 3; j++) {
            if (j == 2) {
                if (D_8013FD30_powerUps[0].kind == 0) {
                    continue;
                }

                x = D_8013FD70_howToPointer.powerUp.v.x;
                y = D_8013FD70_howToPointer.powerUp.v.y;
            } else {
                y = 0xBE;

                if (j == 0) {
                    x = 0x94;
                } else {
                    x = 0xEC;
                }
            }

            *(u32 *)&prim.lineF2->r0 = 0xA000;
            setlen(prim.b, 3);
            prim.lineF2->code = (GPU_CODE_LINE_F2 | GPU_CODE_SEMI_TRANS);

            if (j == 1) {
                prim.lineF2->x0 = x + 0x20;
            } else {
                prim.lineF2->x0 = x - 0x20;
            }

            prim.lineF2->y0 = y - 0x20;
            prim.lineF2->x1 = x;
            prim.lineF2->y1 = y;
            addp(D_800EC410_game.ot, prim.b);
            prim.lineF2++;
        }

        setDrawTPage(prim.tpage, 0, 1, getTPage(0, 1, 0, 0));
        addp(D_800EC410_game.ot, prim.b);
        prim.tpage++;
        D_800EC410_game.prim = prim.b;
        GalaxyMonkey_SetTextPalette_80138390(2);
        GalaxyMonkey_DrawText_801383A8(0x40, 0x94, D_8013EF30_strMove, 0x808080);
        GalaxyMonkey_DrawText_801383A8(0x1C, 0x88, D_8013EF38_strLeftStick, 0x808080);
        GalaxyMonkey_DrawText_801383A8(0x10E, 0x94, D_8013EF44_strShoot, 0x808080);
        GalaxyMonkey_DrawText_801383A8(0xEA, 0x88, D_8013EF4C_strRightStick, 0x808080);

        if (D_8013FD74_howToPointerState == 3 && D_8013FD36_powerUp0Kind != 0) {
            GalaxyMonkey_DrawText_801383A8(x - 0x40, y - 0x2C, D_8013EF58_strPowerUp, 0x808080);
        }
    }
}

void GalaxyMonkey_HowToInitShip_8013D560(void) {
    D_8013FC55_pl0State = GALAXY_PLAYER_STATE_PLAYING;
    D_8013FDB0_ships[0].posZ = 0xA40;
    D_8013FDB0_ships[0].dir.vy = 0x1000;
    D_8013FDB0_ships[0].up.vz = 0x1000;
    D_8013FDB0_ships[0].posX = 0;
    D_8013FDB0_ships[0].posY = 0;
    D_8013FDB0_ships[0].dir.vx = 0;
    D_8013FDB0_ships[0].dir.vz = 0;
    D_8013FDB0_ships[0].up.vx = 0;
    D_8013FDB0_ships[0].up.vy = 0;
    D_8013F442_playMode = GALAXY_MODE_HOWTO;
}

void GalaxyMonkey_HowToScriptSticks_8013D5B0(void) {
    s32 lx, ly, rx, ry;
    s32 d;
    s32 e;
    s8 va, vb, vc, vd;
    s32 t;
    #ifdef APE_NATIVE
    ScrD5 *scr = (ScrD5 *)(uintptr_t)psx_scratchpad;
    #else
    ScrD5 *scr = (ScrD5 *)0x1F800000;
    #endif

    lx = 0;
    ly = 0;
    rx = 0;
    ry = 0;
    // empty do/while(0): keeps the frame-counter load out of the prologue saves; needed for the byte match
    do {} while (0);
    // goto layout: places the ly clamp right after the late-frame branch with the earlier
    // ranges after it in reverse; an if/else chain lays the blocks out in source order.
    // Needed for the byte match
    if (D_800EC410_game.frame < 0x80) goto A;

    if (D_800EC410_game.frame < 0x100) goto B;

    if (D_800EC410_game.frame < 0x280) goto C;

    if (D_800EC410_game.frame < 0x380) goto D;

    if (D_800EC410_game.frame == 0x3A0 || D_800EC410_game.frame == 0x460) {
        SCR_V->vx = 0x600;
        SCR_V->vy = D_8013FDB0_ships[0].posY;
        SCR_V->vz = D_8013FDB0_ships[0].posZ;
        SCR_SV->vx = 0x1000;
        SCR_SV->vy = 0;
        SCR_SV->vz = 0;
        GalaxyMonkey_SpawnPowerUp_8013B8F8(1, (s16 *)SCR_V, (s16 *)SCR_SV);
    }

    if (D_800EC410_game.frame < 0x480) goto E;
    GalaxyMonkey_HowToMovePointer_8013D07C(0);

    if (D_800EC410_game.frame < 0x680) {
        rx = rsin(D_800EC410_game.frame << 5) >> 5;
        ry = rcos(D_800EC410_game.frame << 5) >> 5;
    }
CL:
    t = CLAMP(ly);
    goto REST;
E:
    GalaxyMonkey_HowToMovePointer_8013D07C(3);
    goto CL;
D:
    rx = rsin(D_800EC410_game.frame << 5) >> 5;
    ry = rcos(D_800EC410_game.frame << 5) >> 5;
    GalaxyMonkey_HowToMovePointer_8013D07C(2);
    goto CL;
C:
    lx = rsin(D_800EC410_game.frame << 5) >> 5;
    ly = rcos(D_800EC410_game.frame << 5) >> 5;
    goto L1;
B:
    lx = rsin(D_800EC410_game.frame << 5) >> 5;
    goto L1;
A:
    ly = rsin(D_800EC410_game.frame << 5) >> 5;
L1:
    GalaxyMonkey_HowToMovePointer_8013D07C(1);
    goto CL;
REST:
    ly = t;
    lx = CLAMP(lx);
    va = Math_StepToward_800463C4(D_8013F417_howToStickX, lx, 0x20);
    D_8013FC38_players.pl[0].stick[2] = va;
    D_8013F417_howToStickX = va;
    vb = Math_StepToward_800463C4(D_8013F418_howToStickY, ly, 0x20);
    D_8013FC38_players.pl[0].stick[3] = vb;
    D_8013F418_howToStickY = vb;
    ry = CLAMP(ry);
    rx = CLAMP(rx);
    vc = Math_StepToward_800463C4(D_8013F419_howToAimX, rx, 0x20);
    D_8013FC38_players.pl[0].stick[0] = vc;
    D_8013F419_howToAimX = vc;
    vd = Math_StepToward_800463C4(D_8013F41A_howToAimY, ry, 0x20);
    D_8013FC38_players.pl[0].stick[1] = vd;
    D_8013F41A_howToAimY = vd;
    SCR_SV->vy = vd;
    SCR_SV->vz = 0;
    SCR_SV->vx = D_8013F419_howToAimX;
    d = VectorNormalSS(SCR_SV, &D_8013FC38_players.pl[0].aimDir) / 128;
    d = d > 20 ? d - 21 : 0;
    d = d * 127 / 106;
    if (d < 128) e = d; else e = 127;
    D_8013FC38_players.pl[0].aimMag = e;
}

// HowTo calls it with no arguments; neither parameter is read.
// Called through a cast where the bytes need it: calls that pass no arguments.
void GalaxyMonkey_HowToPlaceEnemies_8013D8F0(Entity *unused0, s32 unused1) {
    D_8013FEA0_enemyTemplates[0].posX = 0x600;
    D_8013FEA0_enemyTemplates[0].posY = -0x300;
    D_8013FEA0_enemyTemplates[1].posX = 0x780;
    D_8013FEA0_enemyTemplates[1].posY = -0x180;
    D_8013FEA0_enemyTemplates[2].posX = 0x900;
    D_8013FEA0_enemyTemplates[2].posY = 0;
    D_8013FEA0_enemyTemplates[3].posX = 0xA80;
    D_8013FEA0_enemyTemplates[3].posY = 0x180;
    D_8013FEA0_enemyTemplates[4].posX = 0xC00;
    D_8013FEA0_enemyTemplates[4].posY = 0x300;
}

void GalaxyMonkey_HowToShowEnemies_8013D948(void) {
    s32 i;
    GalaxyBody *it;

    for (i = 0; i < 5; i++) {
        s32 x, v;
        it = &D_8013FEA0_enemyTemplates[i];
        it->posX -= 0x20;
        x = it->posX;

        if (D_800EC410_game.frame < 0x980) {
            v = x < -0x300 ? -0x300 : (x > 0x1000 ? 0x1000 : x);
        } else {
            v = x < -0x1000 ? -0x1000 : (x > 0x1000 ? 0x1000 : x);
        }

        it->posX = v;

        switch (i) {
        case 0:
            GalaxyMonkey_UpdateEnemy1_8013BC68(it);
            GalaxyMonkey_SetTextPalette_80138390(0);
            GalaxyMonkey_DrawText_801383A8((it->posX >> 3) + 0xF0, 0x34, D_8013EF64_str200Points, 0x808080);
            break;
        case 1:
            GalaxyMonkey_UpdateEnemy2_8013BE9C(it);
            GalaxyMonkey_SetTextPalette_80138390(1);
            GalaxyMonkey_DrawText_801383A8((it->posX >> 3) + 0xF0, 0x56, D_8013EF74_str400Points, 0x808080);
            break;
        case 2:
            GalaxyMonkey_UpdateEnemy3_8013C124(it);
            GalaxyMonkey_SetTextPalette_80138390(0);
            GalaxyMonkey_DrawText_801383A8((it->posX >> 3) + 0xF0, 0x78, D_8013EF84_str800Points, 0x808080);
            break;
        case 3:
            GalaxyMonkey_UpdateEnemy4_8013C3A8(it);
            GalaxyMonkey_SetTextPalette_80138390(1);
            GalaxyMonkey_DrawText_801383A8((it->posX >> 3) + 0xF0, 0x9A, D_8013EF94_strUnknownPoints, 0x808080);
            break;
        case 4:
            GalaxyMonkey_UpdateEnemy5_8013C630(it);
            GalaxyMonkey_SetTextPalette_80138390(0);
            GalaxyMonkey_DrawText_801383A8((it->posX >> 3) + 0xF0, 0xBC, D_8013EFA4_str100Points, 0x808080);
            break;
        }

        switch (it->drawKind) {
        case 0:
            Model_Draw_80017CF4(D_800EC410_game.ot, (&D_800E7DC0_projVerts), (BoundModel *)it);
            break;
        case 1:
            RoomModel_Draw_80017F1C(D_800EC410_game.ot, &D_800E7DC0_projVerts, (RoomModel *)it, 6);
            break;
        }
    }
}

void GalaxyMonkey_DrawPressToSkip_8013DB28(s32 x, s32 y) {
    GalaxyMonkey_SetTextPalette_80138390(2);
    GalaxyMonkey_DrawSmallText_8013850C(x - 8, y, D_8013EFCC_strPressToSkip, 0x808080);
    Text_SetPos_8008DE90((x + 0x28), (y - 4));
    Text_DrawGlyph_8008DAB0(0x101, 0x1F0, 0);
    Text_DrawGlyph_8008DAB0(0x104, 0x1F0, 0);
}

void GalaxyMonkey_HowTo_8013DBB4(void) {
    u32 pad;

    GalaxyMonkey_ResetRound_801388A0();
    GalaxyMonkey_ClearPowerUps_8013B8D0();
    GalaxyMonkey_HowToInitShip_8013D560();
    GalaxyMonkey_HowToMovePointer_8013D07C(0);
    ((void (*)(void))GalaxyMonkey_HowToPlaceEnemies_8013D8F0)();
    GalaxyMonkey_ClearMessages_801380F4();
    D_800EC410_game.cameraEye.vx = 0;
    D_800EC410_game.cameraEye.vy = 0;
    D_800EC410_game.cameraEye.vz = 0;
    D_800EC410_game.cameraAt.vx = 0;
    D_800EC410_game.cameraAt.vy = 0;
    D_800EC410_game.cameraAt.vz = 0x1000;
    Camera_LookAt_80046690((SVECTOR *)D_800F4670_cameraEye, (SVECTOR *)D_800F4678_cameraAt, &D_800E7980_viewMatrix, (MATRIX *)&D_800EC3F0_cameraRot, 0);
    GalaxyMonkey_ResetWaveScript_8013B4F4();
    D_800EC410_game.frame = 0;

    while (1) {
        GalaxyMonkey_ReadPads_801360F0();
        GalaxyMonkey_PollPadState_801364EC();
        GalaxyMonkey_ReadSticks_80138A24();
        GalaxyMonkey_HowToScriptSticks_8013D5B0();
        D_800EC410_game.frame++;
        pad = (D_8013FC38_players.held1 & D_8013FC38_players.changed1) | (D_8013FC38_players.held2 & D_8013FC38_players.changed2);
        Gfx_SwapBuffers_8005DF78();
        DebugText_Reset_8008C470();
        Effects_Update_80069C4C();
        Effects_UpdatePools_8006AA58();

        if (D_800EC410_game.frame < 0x700) {
            if (D_800EC410_game.frame > 0x680) {
                D_8013FDB0_ships[0].posY -= 0x20;
            }

            GalaxyMonkey_UpdateShips_80139C38();
        } else if (D_800EC410_game.frame < 0xA40) {
            GalaxyMonkey_HowToShowEnemies_8013D948();
        } else {
            GalaxyMonkey_DrawHighScores_8013EA18();
        }

        GalaxyMonkey_UpdatePlayerShots_801398C8();
        GalaxyMonkey_HowToDrawSticks_8013CDE8();
        GalaxyMonkey_HowToDrawLabels_8013D228();
        GalaxyMonkey_UpdatePowerUps_8013B96C();

        if (D_800EC410_game.frame & 0x20) {
            GalaxyMonkey_DrawPressToSkip_8013DB28(0xC8, 0x1A);
        }

        if (pad & 0x60) {
            Sound_PlaySE_800878D0(0);

            if (D_800EC410_game.frame < 0x700) {
                D_800EC410_game.frame = 0x700;
                GalaxyMonkey_ClearPowerUps_8013B8D0();
            } else if (D_800EC410_game.frame < 0xA40) {
                D_800EC410_game.frame = 0xA40;
            } else {
                break;
            }
        }

        if (D_800EC410_game.frame > 0xB80) {
            Sound_PlaySE_800878D0(0);
            break;
        }

        GalaxyMonkey_DrawBackground_80137974();
        GalaxyMonkey_UpdateMessage_80138150();
        GalaxyMonkey_DrawScorePopups_80138300();
        DrawSync(0);
        VSync(0);
        PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
        Cd_Manage_800125B8();
    }

    DrawSync(0);
    VSync(0);
    PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
    PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
    DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
}

// ---- Bonus tally ----------------------------------------------------------

void GalaxyMonkey_FormatNumber_8013DF34(int value, char *text)
{
    int i;
    int digit;
    text[8] = 0;

    for (i = 7; i >= 0; i--) {
        digit = value % 10;
        value /= 10;
        if (digit == 0 && value == 0 && i != 7) {
            text[i] = ' ';
        } else {
            text[i] = digit + '0';
        }
    }
}

void GalaxyMonkey_ResetBonusTally_8013DFB4(void) {
    D_8013FD80_bonusTally.step = 0;
}

// The bonus tally's text, built in the scratchpad: each player's level and lives as digits, and the four
// bonus amounts (GalaxyMonkey_FormatNumber_8013DF34).
typedef struct BonusText {
    u8 level[2][5];
    u8 lives[2][10];
    u8 livesBonus[2][10];
    u8 levelBonus[2][10];
} BonusText;

s32 GalaxyMonkey_BonusTally_8013DFC0(void) {
    BonusText *txt;
    s32 pad;
    s32 done;
    s32 ticked;
    s32 n;

    done = 1;
    #ifdef APE_NATIVE
    txt = (BonusText *)(uintptr_t)psx_scratchpad;
    #else
    txt = (BonusText *)0x1F800000;
    #endif
    pad = (D_8013FC38_players.held1 & D_8013FC38_players.changed1) | (D_8013FC38_players.held2 & D_8013FC38_players.changed2);

    if (D_8013FD80_bonusTally.step == 0) {
        D_8013FD80_bonusTally.livesBonus1 = D_8013FC38_players.pl[0].lives * 10000;
        D_8013FD80_bonusTally.livesBonus2 = D_8013FC38_players.pl[1].lives * 10000;
        D_8013FD80_bonusTally.levelBonus1 = D_8013FC38_players.pl[0].level * 1000;
        D_8013FD80_bonusTally.levelBonus2 = D_8013FC38_players.pl[1].level * 1000;
    }

    if (D_800EC410_game.frame & 0x20) {
        GalaxyMonkey_DrawPressToSkip_8013DB28(0xC8, 0xCA);
    }

    if (D_8013FD80_bonusTally.step < 0x7BC) {
        GalaxyMonkey_SetTextPalette_80138390(2);
        GalaxyMonkey_DrawText_801383A8(0xA2, 0x34, D_8013EFE0_strBonus, 0x808080);
        n = D_8013FC38_players.pl[0].level;
        if (n < 10) {
            txt->level[0][0] = n + '0';
            txt->level[0][1] = 0;
        } else {
            txt->level[0][2] = 0;
            txt->level[0][0] = n / 10 + '0';
            txt->level[0][1] = n % 10 + '0';
        }

        n = D_8013FCAC_pl1Level;
        if (n < 10) {
            txt->level[1][0] = n + '0';
            txt->level[1][1] = 0;
        } else {
            txt->level[1][2] = 0;
            txt->level[1][0] = n / 10 + '0';
            txt->level[1][1] = n % 10 + '0';
        }

        txt->lives[0][1] = 0;
        txt->lives[1][1] = 0;
        txt->lives[0][0] = D_8013FC38_players.pl[0].lives + '0';
        txt->lives[1][0] = D_8013FC38_players.pl[1].lives + '0';
        GalaxyMonkey_FormatNumber_8013DF34(D_8013FD80_bonusTally.livesBonus1, txt->livesBonus[0]);
        GalaxyMonkey_FormatNumber_8013DF34(D_8013FD80_bonusTally.livesBonus2, txt->livesBonus[1]);
        GalaxyMonkey_FormatNumber_8013DF34(D_8013FD80_bonusTally.levelBonus1, txt->levelBonus[0]);
        GalaxyMonkey_FormatNumber_8013DF34(D_8013FD80_bonusTally.levelBonus2, txt->levelBonus[1]);
        ticked = 0;

        if (D_8013F420_playState.joined & 1) {
            GalaxyMonkey_SetTextPalette_80138390(0);
            GalaxyMonkey_DrawText_801383A8(0xB4, 0x4A, D_8013EAD0_str1P, 0x808080);
            GalaxyMonkey_SetTextPalette_80138390(2);
            GalaxyMonkey_DrawLifeIcon_8013B484(0x50, 0x54);
            GalaxyMonkey_DrawSmallText_8013850C(0x70, 0x64, D_8013EFE8_strX, 0x808080);
            GalaxyMonkey_DrawText_801383A8(0x50, 0x76, D_8013EFEC_strLevel, 0x808080);
            GalaxyMonkey_DrawText_801383A8(0x80, 0x60, txt->lives[0], 0x808080);
            GalaxyMonkey_DrawText_801383A8(0x98, 0x76, txt->level[0], 0x808080);
            GalaxyMonkey_DrawText_801383A8(0xDC, 0x60, txt->livesBonus[0], 0x808080);
            GalaxyMonkey_DrawText_801383A8(0xDC, 0x76, txt->levelBonus[0], 0x808080);

            if (D_8013FD80_bonusTally.step >= 0xB5) {
                if (pad & 0x860) {
                    D_8013FC38_players.pl[0].score += D_8013FD80_bonusTally.livesBonus1 + D_8013FD80_bonusTally.levelBonus1;
                    D_8013FD80_bonusTally.livesBonus1 = 0;
                    D_8013FD80_bonusTally.levelBonus1 = 0;
                }

                if (D_8013FD80_bonusTally.livesBonus1 > 0) {
                    ticked = 1;
                    done = 0;
                    D_8013FD80_bonusTally.livesBonus1 -= 100;
                    D_8013FC38_players.pl[0].score += 100;
                }

                if (D_8013FD80_bonusTally.levelBonus1 > 0) {
                    ticked = 1;
                    done = 0;
                    D_8013FD80_bonusTally.levelBonus1 -= 100;
                    D_8013FC38_players.pl[0].score += 100;
                }
            } else {
                done = 0;
            }
        }

        if (D_8013F420_playState.joined & 2) {
            GalaxyMonkey_SetTextPalette_80138390(1);
            GalaxyMonkey_DrawText_801383A8(0xB4, 0x8C, D_8013EAEC_str2P, 0x808080);
            GalaxyMonkey_SetTextPalette_80138390(2);
            GalaxyMonkey_DrawLifeIcon_8013B484(0x50, 0x96);
            GalaxyMonkey_DrawSmallText_8013850C(0x70, 0xA6, D_8013EFE8_strX, 0x808080);
            GalaxyMonkey_DrawText_801383A8(0x50, 0xB8, D_8013EFEC_strLevel, 0x808080);
            GalaxyMonkey_DrawText_801383A8(0x80, 0xA2, txt->lives[1], 0x808080);
            GalaxyMonkey_DrawText_801383A8(0x98, 0xB8, txt->level[1], 0x808080);
            GalaxyMonkey_DrawText_801383A8(0xDC, 0xA2, txt->livesBonus[1], 0x808080);
            GalaxyMonkey_DrawText_801383A8(0xDC, 0xB8, txt->levelBonus[1], 0x808080);

            if (D_8013FD80_bonusTally.step >= 0xB5) {
                if (pad & 0x60) {
                    D_8013FC38_players.pl[1].score += D_8013FD80_bonusTally.livesBonus2 + D_8013FD80_bonusTally.levelBonus2;
                    D_8013FD80_bonusTally.livesBonus2 = 0;
                    D_8013FD80_bonusTally.levelBonus2 = 0;
                }

                if (D_8013FD80_bonusTally.livesBonus2 > 0) {
                    ticked = 1;
                    done = 0;
                    D_8013FD80_bonusTally.livesBonus2 -= 100;
                    D_8013FC38_players.pl[1].score += 100;
                }

                if (D_8013FD80_bonusTally.levelBonus2 > 0) {
                    ticked = 1;
                    done = 0;
                    D_8013FD80_bonusTally.levelBonus2 -= 100;
                    D_8013FC38_players.pl[1].score += 100;
                }
            } else {
                done = 0;
            }
        }

        if (ticked && (D_8013FD80_bonusTally.step & 1)) {
            Sound_PlaySE_800878D0(1);
        }

        if (done && D_8013FD80_bonusTally.step < 0x708) {
            D_8013FD80_bonusTally.step = 0x708;
        }

        if (D_8013FD80_bonusTally.step++ >= 0x709) {
            if (D_8013F420_playState.joined & 1) {
                D_8013FC38_players.pl[0].score += D_8013FD80_bonusTally.livesBonus1 + D_8013FD80_bonusTally.levelBonus1;
                D_8013FD80_bonusTally.livesBonus1 = 0;
                D_8013FD80_bonusTally.levelBonus1 = 0;
            }

            if (D_8013F420_playState.joined & 2) {
                D_8013FC38_players.pl[1].score += D_8013FD80_bonusTally.livesBonus2 + D_8013FD80_bonusTally.levelBonus2;
                D_8013FD80_bonusTally.livesBonus2 = 0;
                D_8013FD80_bonusTally.levelBonus2 = 0;
            }

            if (pad & 0x60) {
                D_8013FD80_bonusTally.step = 0x7BC;
            }
        }
    } else {
    GalaxyMonkey_SetTextPalette_80138390(2);
    GalaxyMonkey_DrawText_801383A8(0xA2, 0x34, D_8013EFF4_strScore, 0x808080);

    if (D_8013F420_playState.joined & 1) {
        GalaxyMonkey_SetTextPalette_80138390(0);
        GalaxyMonkey_DrawText_801383A8(0xB4, 0x4A, D_8013EAD0_str1P, 0x808080);
        GalaxyMonkey_DrawSegmentNumber_8013E978(0x66, 0x62, D_8013FC38_players.pl[0].score);
    }

    if (D_8013F420_playState.joined & 2) {
        GalaxyMonkey_SetTextPalette_80138390(1);
        GalaxyMonkey_DrawText_801383A8(0xB4, 0x8C, D_8013EAEC_str2P, 0x808080);
        GalaxyMonkey_DrawSegmentNumber_8013E978(0x66, 0xA4, D_8013FC38_players.pl[1].score);
    }

    if (pad & 0x60) {
        return 1;
    }
    }

    return 0;
}

// ---- Game over ------------------------------------------------------------

void GalaxyMonkey_ResetGameOver_8013E738(void) {
    D_8013FD98_gameOverState.timer = 0;
    D_8013FD98_gameOverState.loopHandle = -1;
    D_8013FD98_gameOverState.unk2 = 0;
}

s32 GalaxyMonkey_GameOver_8013E754(void) {
    s32 timer;
    s32 y;

    timer = D_8013FD98_gameOverState.timer;

    if (D_8013F420_playState.clock > 0) {
        D_8013F420_playState.clock = 0;
    }

    if (timer == 0) {
        D_8013FD98_gameOverState.loopHandle = Sound_PlayLooped_800879B8(0, SE_GALAXY_GAME_OVER);
        GalaxyMonkey_ExplodeAllEnemies_80136000();
    }

    timer++;
    if (timer < 0x1AC) {
        GalaxyMonkey_SetTextPalette_80138390(3);
        y = timer - 6;
        if (y >= 0x7B) {
            y = 0x7A;
        }

        GalaxyMonkey_DrawText_801383A8(0x8A, y, D_8013EFFC_strGameOver, 0x808080);

        if (timer == 0x7F) {
            if (D_8013FD98_gameOverState.loopHandle != -1) {
                Sound_StopSE_80088144(SE_GALAXY_GAME_OVER, D_8013FD98_gameOverState.loopHandle);
            }

            Sound_PlaySE_800878D0(0x6C);
        }
    }

    if (D_8013F442_playMode == 3) {
        if (timer < 0x1E8) {
            GalaxyMonkey_ResetBonusTally_8013DFB4();
        } else {
            if (GalaxyMonkey_BonusTally_8013DFC0() != 0) {
                return 1;
            }

            timer--;
        }
    } else if (timer >= 0x9F) {
        if (timer >= 0x1AD) {
            return 1;
        }

        if ((D_8013FC38_players.held1 & D_8013FC38_players.changed1 & 0x860) != 0) {
            return 1;
        }
    }

    D_8013FD98_gameOverState.timer = timer;
    return 0;
}

// ---- Vibration ------------------------------------------------------------

void GalaxyMonkey_Vibrate_8013E8AC(s32 player, s32 motor, u8 power, s16 time) {
    GalaxyPlayer *entry = &D_8013FC48_playersPl[player];

    if (entry->vibration != 0) {
        switch (motor) {
        case 0:
            entry->motor[0] = power;
            entry->motorTime[0] = time;
            break;
        case 1:
            entry->motor[1] = power;
            entry->motorTime[1] = time;
            break;
        }
    }
}

void GalaxyMonkey_UpdateVibration_8013E908(void) {
    s32 i;
    GalaxyPlayer *p;

    for (i = 0; i < 2; i++) {
        p = &D_8013FC48_playersPl[i];
        if (p->vibration != 0) {
            if (p->motorTime[0] > 0) {
                p->motorTime[0]--;
            } else {
                p->motor[0] = 0;
            }

            if (p->motorTime[1] > 0) {
                p->motorTime[1]--;
            } else {
                p->motor[1] = 0;
            }
        } else {
            p->motor[0] = 0;
            p->motor[1] = 0;
        }
    }
}

// ---- High score table -----------------------------------------------------

void GalaxyMonkey_DrawSegmentNumber_8013E978(s32 x, s32 y, s32 num) {
    s32 i;
    s32 d;

    x += 0x90;

    for (i = 7; i >= 0; i--) {
        d = num % 10;
        num = num / 10;
        GalaxyMonkey_DrawSegmentDigit_8013CAD4(d, x, y, 2);
        x -= 0x12;
    }
}

void GalaxyMonkey_DrawHighScores_8013EA18(void) {
    GalaxyMonkey_SetTextPalette_80138390(2);
    // (u8 *) on the const strings: without it cc1 2.8.1 crashes on the pointer-sign warning; needed to build
    GalaxyMonkey_DrawText_801383A8(0x7E, 0x34, (u8 *)D_8013F008_strHighScores, 0x808080);
    GalaxyMonkey_SetTextPalette_80138390(0);
    GalaxyMonkey_DrawText_801383A8(0x7E, 0x4A, (u8 *)D_8013EBA0_strNormalPlay, 0x808080);
    GalaxyMonkey_DrawSegmentNumber_8013E978(0x66, 0x62, D_8013F420_playState.hiNormal);
    GalaxyMonkey_SetTextPalette_80138390(0);
    GalaxyMonkey_DrawText_801383A8(0x48, 0x8C, (u8 *)D_8013EBAC_strTimeAttack, 0x808080);
    GalaxyMonkey_DrawSegmentNumber_8013E978(0x66, 0xA4, D_8013F420_playState.hiTimeAttack);
}
