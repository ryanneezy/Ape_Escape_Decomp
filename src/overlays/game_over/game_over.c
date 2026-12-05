// game_over.c: the GAME OVER screen (mode 0xF), 0x80136000-0x80136DE8, GameOver_LookAt_80136000 ..
// GameOver_PickVariant_80136C94 in address order (10 functions). One of the developers' original files, recovered
// from the link layout: it opens the overlay, at its load address; it runs to the end of the overlay's code, where
// the data begins. Every object starts 16-aligned here, so only 2 of its function starts
// could begin an object unseen (16-aligned, no padding before them); none of them shows anything either way, so it
// is one file as far as the layout shows. The file name is ours: no string in the overlay names a source file. One
// setting builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float with gas, pinned for each of its functions
// (tools/data/compiler_assignments.json).
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_VectorNormalSS
#include "ctx.h"
#include "cd.h"
#include "game.h"
#include "roomgrid.h"
#include "tag24.h"
#include "libgpu.h"
#include "pad.h"
#include "sound.h"
#include "roommodel.h"
#include "zako.h"
#include "scriptctl.h"
#include "matrix.h"
#include "mem.h"
#include "card.h"
#include "libgte.h"
#include "libetc.h"
#include "debug.h"

typedef struct {
    u8 tag[3];
    u8 len;
    u32 tpage;
    u8 r, g, b, code;
    s16 x, y;
    u8 u, v;
    u16 clut;
    s16 w, h;
} SprtT;

typedef struct {
    u8 tag[3];
    u8 len;
    union {
        u32 rgbc;
        struct {
            u8 r, g, b, code;
        } c;
    } u;

    u32 xy;
    u32 wh;
} TileP;

typedef struct {
    u8 pad0[0x10];
    SVECTOR pos;
    SVECTOR tgt;
    u8 pad20[0x14];
    s16 dx, dy, dz;
    s16 steps;
    u8 pad3C[0x20];
    s32 frame;
} Cam;

typedef struct {
    u16 off;
    u16 pad;
} Ent;

typedef struct {
    u32 unk0;
    Ent m[2];
    Ent t[2];
    Ent s[1];
} Hdr;

typedef struct UnkA {
    s32 unk00;
    s32 unk04;
    s32 unk08;
    s32 unk0C;
    s32 unk10;
    MATRIX *boneMats;                       // MATRIX * per bone
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    s32 posX;                           // position x
    s32 posY;                           // position y
    s32 posZ;                           // position z
    s32 unk30[11];
    u16 animFrame;                      // current animation frame
    u16 anim;                           // current animation
    s32 dir[4];                         // facing direction (dirX/Y/Z as s16 in the other copies)
    s16 loopAnim;                       // animation started when the current one passes its end; < 0 holds the last frame
    s16 unk72;
    AnimRange *anims;                     // {start, end} per animation
} UnkA;

typedef struct UnkB {
    s32 pad[21];
    u32 startDelay;                     // frames before the character animates and draws (variant +4: 0xB4 / 0xE6)
    u32 unk58;
    u32 frame;                          // frames since the screen started
} UnkB;

typedef struct UnkD {
    s32 unk0;
    s32 unk4;
} UnkD;

typedef struct Unk80136E4C {
    u8 unk0;
    u8 anim;                            // animation the character starts with
    u8 unk2;
    u8 unk3;
    s32 unk4;
    s32 unk8;
} Unk80136E4C;

typedef struct Unk80136F88 {
    s32 unk00[10];
    s32 posY;                           // position y
    s32 unk2C[11];
    s16 unk58;
    s16 unk5A;
    s16 animFrame;                      // current animation frame
    s16 anim;                           // current animation
    s16 dirX;                           // facing direction x
    s16 unk62;
    s16 dirZ;                           // facing direction z
    s16 unk66;
    s16 unk68;
    s16 unk6A;
    s16 unk6C;
    s16 unk6E;
    s16 loopAnim;                       // -1 = hold the last frame
    s16 unk72;
    u16 *anims;                         // {start, end} per animation (read as u16 pairs)
} Unk80136F88;

typedef struct { u16 a,xaTrack; s16 startDelay,d; u16 modelFile,f; } Entry; // file id (0x45-0x49) of the model file loaded to 0x80154000 (load list D_80136E34_loadList entry 1) and bound by GameOver_LoadModels_80136780

typedef struct { char pad[0x48]; s32 variantIndex,xaTrack,d,startDelay; } State; // frames before the character appears

// Declared as returning void and taking v0 as s32 * and v1 as UnkD * (Sony's declaration in libgte.h: s32
// VectorNormalSS(SVECTOR *v0, SVECTOR *v1)): the shipped code in this file needs it.
extern void VectorNormalSS(s32 *, UnkD *);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
RECT D_80136DF0_clearRect = { 0, 0, 384, 512 };
u16 D_80136E30_timer = 0;
// Entry 1's file id is the character's model file (D_80136E3C_loadListModelFile, set per variant).
LoadEntry D_80136E34_loadList[] = { { 68, 1, 0x80154000 }, { 69, 0, 0x80154000 }, { 0, -1, 0 } };
Cam D_80137010_camera;
extern ScriptModel D_80136F00_models[];
extern Unk80136F88 D_80136F88_character;
extern s32 D_80137060_variantCharacterY;
extern s32 D_80137058_variantIndex;
Entry D_80136E4C_variants[] = {
    { 1, 47, 180, 0, 69, 0 }, { 0x101, 48, 180, 0, 69, 0 }, { 1, 46, 180, 0, 69, 0 }, { 0x102, 51, 180, 0, 70, 0 },
    { 0x102, 52, 180, 0, 70, 0 }, { 0x102, 53, 180, 0, 70, 0 }, { 3, 43, 180, 0, 71, 0 },
    { 0x103, 44, 180, 0, 71, 0 }, { 0x203, 45, 180, 0, 71, 0 }, { 4, 49, 230, 0, 72, 0 },
    { 0x104, 50, 230, 0, 72, 0 }, { 5, 54, 180, 128, 73, 0 }, { 0x105, 55, 180, 128, 73, 0 },
    { 0x205, 56, 180, 128, 73, 0 },
};
extern void *D_8013705C_xaTrack;
extern u16 D_80136E3C_loadListModelFile;

static inline void addp(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

s32 GameOver_CheckExit_80136724(void);
s32 GameOver_LoadModels_80136780(void);
void GameOver_DrawSpinModels_801368CC(void);
void GameOver_DrawCharacter_80136AA0(void);
void GameOver_StartCharacterAnim_80136C04(void);
void GameOver_PlayVoice_80136C6C(void);
void GameOver_PickVariant_80136C94(void);

void GameOver_LookAt_80136000(SVECTOR *a, SVECTOR *b) {
    VECTOR d;
    VECTOR out;
    MATRIX m;
    VECTOR scale;
    s32 x1;
    s32 z1;
    s32 y2;
    s32 r;

    D_800E7980_viewMatrix.t[0] = -a->vx;
    D_800E7980_viewMatrix.t[1] = -a->vy;
    D_800E7980_viewMatrix.t[2] = -a->vz;

    d.vx = b->vx - a->vx;
    d.vy = 0;
    d.vz = b->vz - a->vz;
    if (d.vx == 0 && d.vz == 0) {
        d.vz = 0x1000;
    }

    VectorNormal(&d, &out);
    x1 = -out.vx;
    z1 = out.vz;
    d.vy = b->vy - a->vy;
    VectorNormal(&d, &out);
    y2 = out.vy;
    r = SquareRoot0(out.vz * out.vz + out.vx * out.vx);

    D_800E7980_viewMatrix.m[0][0] = z1;
    D_800E7980_viewMatrix.m[0][1] = 0;
    D_800E7980_viewMatrix.m[0][2] = x1;
    D_800E7980_viewMatrix.m[1][0] = (x1 * y2) >> 12;
    D_800E7980_viewMatrix.m[1][1] = r;
    D_800E7980_viewMatrix.m[1][2] = (-(y2 * z1)) >> 12;
    D_800E7980_viewMatrix.m[2][0] = (-(r * x1)) >> 12;
    D_800E7980_viewMatrix.m[2][1] = y2;
    D_800E7980_viewMatrix.m[2][2] = (r * z1) >> 12;

    ApplyMatrixLV(&D_800E7980_viewMatrix, (VECTOR *)&D_800E7980_viewMatrix.t[0], (VECTOR *)&D_800E7980_viewMatrix.t[0]);
    CompMatrix(&D_800AF180_aspectMatrix, &D_800E7980_viewMatrix, &D_800E7980_viewMatrix);

    Matrix_Identity_8004639C(&m);
    scale.vx = 0x2000;
    scale.vy = 0x2000;
    scale.vz = 0x2000;
    ScaleMatrixL(&m, &scale);
    CompMatrix(&m, &D_800E7980_viewMatrix, &D_800E7980_viewMatrix);
}

u8 *GameOver_NthString_801361D8(u8 *strs, s32 n) {
    s32 more;
    s32 count;
    u8 *p;

    p = strs;
    count = 0;

    if (n > 0) {
        do {
            if (*p == 0) {
                count += 1;
            }

            more = count < n;
            p += 1;
        } while (more != 0);
    }

    return p;
}

s32 GameOver_Main_80136208(void) {
    RECT r;
    SprtT *p;
    TileP *t;
    u32 *ot;
    u32 *ot2;
    s32 n;
    s32 dx, dy, dz;

    r = D_80136DF0_clearRect;
    Mem_Init_8008C0FC();
    Gfx_InitBuffers_8005D00C();
    ClearImage(&r, 0, 0, 0);
    DrawSync(0);
    D_800EC410_game.bufIdx = 0;
    PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
    PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
    VSync(0);
    D_80136E30_timer = 0;
    GameOver_PickVariant_80136C94();
    Load_StartList_80011194(D_80136E34_loadList);

    while (Load_Poll_800116C0() >= 0) {
        VSync(2);
        Cd_Manage_800125B8();
    }

    Cd_Sync_8001256C(0);
    GameOver_LoadModels_80136780();
    Sound_StopSEResetVolume_80086248();
    SetGeomScreen(0x148);
    Light_SetMode_80015D78(0, 0, 0, 0);
    D_800EC060_roomGrid.fogStart = 0x1000;
    D_800EC060_roomGrid.modelFarZ = 0x1000;
    D_800EC060_roomGrid.fogScale = 0;
    D_80137010_camera.pos.vx = 0;
    D_80137010_camera.pos.vy = -0x100;
    D_80137010_camera.pos.vz = -0x200;
    D_80137010_camera.dx = 0;
    D_80137010_camera.dy = -0x100;
    D_80137010_camera.dz = -0x200;
    D_80137010_camera.steps = 0x3C;
    D_80137010_camera.tgt.vx = 0;
    D_80137010_camera.tgt.vy = -0x80;
    D_80137010_camera.tgt.vz = 0;
    D_80137010_camera.frame = 0;
    GameOver_LookAt_80136000(&D_80137010_camera.pos, &D_80137010_camera.tgt);
    GameOver_StartCharacterAnim_80136C04();
    GameOver_PlayVoice_80136C6C();

    while (1) {
        Pad_Update_80013254(0);
        Gfx_SwapBuffers_8005DF78();
        DebugText_Reset_8008C470();
        p = (SprtT *)D_800EC410_game.prim;
        ot = D_800EC410_game.ot;
        setlen(p, 5);
        p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        p->y = 0x20;
        p->w = 0xC0;
        p->h = 0x40;
        p->tpage = _get_mode(0, 1, getTPage(0, 0, 384, 0));
        p->x = 0x60;
        p->u = 0;
        p->v = 0;
        p->clut = 0x3C1B;
        addp(ot + 0xFFF, p);
        D_800EC410_game.prim = p + 1;
        GameOver_DrawSpinModels_801368CC();
        GameOver_DrawCharacter_80136AA0();
        t = (TileP *)D_800EC410_game.prim;
        t->u.rgbc = 0;
        setlen(t, 3);
        t->u.c.code = GPU_CODE_TILE;
        t->xy = 0;
        t->wh = 0x1000180;
        ot2 = &D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF];
        addp(ot2, t);
        D_800EC410_game.prim = t + 1;

        if (GameOver_CheckExit_80136724() < 0 && D_800E3950_cd.state == CD_STATE_IDLE) {
            break;
        }

        DrawSync(0);
        VSync(0);
        D_800EC410_game.frame++;
        PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
        Cd_Manage_800125B8();
        n = D_80137010_camera.steps;
        if (n > 0) {
            dx = (D_80137010_camera.dx - D_80137010_camera.pos.vx) / n;
            dy = (D_80137010_camera.dy - D_80137010_camera.pos.vy) / n;
            dz = (D_80137010_camera.dz - D_80137010_camera.pos.vz) / n;
            n--;
            D_80137010_camera.steps = n;
            D_80137010_camera.pos.vx += dx;
            D_80137010_camera.pos.vy += dy;
            D_80137010_camera.pos.vz += dz;
        }

        GameOver_LookAt_80136000(&D_80137010_camera.pos, &D_80137010_camera.tgt);
        D_80137010_camera.frame++;
    }

    D_800EC410_game.gameMode = GAME_MODE_TIME_STATION;
    ClearImage(&r, 0, 0, 0);
    DrawSync(0);
    VSync(0);
    ClearImage(&r, 0, 0, 0);
    DrawSync(0);
    Gfx_InitBuffers_8005D00C();
    PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
    PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
    VSync(0);
    return 0;
}

s32 GameOver_CheckExit_80136724(void) {
    u16 temp;

    if (D_800E53E0_pad.held & D_800E53E0_pad.changed & PAD_START) {
        return -1;
    }

    temp = D_80136E30_timer + 1;
    D_80136E30_timer = temp;

    if ((s16) temp >= 0x259) {
        return -1;
    }

    return 0;
}

// ScriptModel fields as GameOver_LoadModels_80136780 uses them:
//   dirX: facing direction x
//   dirY: facing direction y
//   dirZ: facing direction z
//   loopAnim: animation started when the current one passes its end; < 0 holds the last frame in GameOver_DrawCharacter_80136AA0 (the character)
s32 GameOver_LoadModels_80136780(void) {
    Hdr *hdr = (Hdr *)PSX_RAM_PTR(0x80154000);
    u32 *q;
    s32 i;

    D_800EC410_game.modelCount = 2;
    D_800B4E24_roomModels = (RoomModel *)Mem_Smalloc_8008C17C(0x40);

    for (i = 0; i < D_800EC410_game.modelCount; i++) {
        RoomModel_Bind_80015C54(&D_800B4E24_roomModels[i], (RoomModelHdr *)((u32 *)hdr + hdr->s[i].off));
    }

    for (i = 0; i < 2; i++) {
        Model_Bind_80015AE0((SkinnedModel *)&D_80136F00_models[i], (u8 *)((u32 *)hdr + hdr->m[i].off));
        q = (u32 *)(hdr->t[i].off * 4 + PTOI(s32, hdr));
        D_80136F00_models[i].animData = q + *q + 1;
        D_80136F00_models[i].anims = (AnimRange *)((u32 *)hdr + hdr->t[i].off + 1);
        D_80136F00_models[i].animFrame = 0;
        D_80136F00_models[i].anim = 0;
        D_80136F00_models[i].loopAnim = 0;
        D_80136F00_models[i].flags = 0;
        D_80136F00_models[i].dirX = 0;
        D_80136F00_models[i].dirY = 0;
        D_80136F00_models[i].dirZ = -0x1000;
    }

    return 0;
}

void GameOver_DrawSpinModels_801368CC(void) {
    MATRIX mtx;
    SVECTOR rot;
    VECTOR scale;
    s32 temp;

    rot.vx = 0;
    rot.vz = 0;
    rot.vy = D_800EC410_game.frame * 12;
    RotMatrixZYX(&rot, D_80136F00_models[0].boneMats);

    D_80136F00_models[0].posX = 0;
    D_80136F00_models[0].posY = 0;
    D_80136F00_models[0].posZ = 0;
    D_80136F00_models[0].animFrame = D_80136F00_models[0].animFrame + 1;
    // (u16): this function indexes with the unsigned animation number -- needed for the byte match
    if ((s16)D_80136F00_models[0].anims[(u16)D_80136F00_models[0].anim].end < D_80136F00_models[0].animFrame) {
        D_80136F00_models[0].animFrame = D_80136F00_models[0].anims[D_80136F00_models[0].loopAnim].start;
        D_80136F00_models[0].anim = D_80136F00_models[0].loopAnim;
    }

    Model_PoseBones_800157A0((SkinnedModel *)D_80136F00_models, 1);
    Model_ProjectVerts_80016A80((SkinnedModel *)&D_80136F00_models[0]);
    Model_Draw_80017CF4(D_800EC410_game.ot, &D_800E7DC0_projVerts, (BoundModel *)&D_80136F00_models[0]);
    RoomModel_Project_8001610C(D_800B4E24_roomModels, D_80136F00_models[0].boneMats, (s32 *)&D_800E7DC0_projVerts);
    RoomModel_Draw_80017F1C(D_800EC410_game.ot, &D_800E7DC0_projVerts, D_800B4E24_roomModels, 0);

    rot.vx = 0;
    rot.vz = 0;
    rot.vy = -(D_800EC410_game.frame * 64);
    RotMatrixZYX(&rot, &mtx);

    temp = rsin(D_800EC410_game.frame * 128) >> 3;
    scale.vx = 0x1000 - temp;
    scale.vz = 0x1000 - temp;
    scale.vy = temp + 0x1000;
    ScaleMatrix(&mtx, &scale);

    mtx.t[0] = 0;
    mtx.t[1] = -0x80;
    mtx.t[2] = 0x60;
    CompMatrix(D_80136F00_models[0].boneMats, &mtx, &mtx);

    RoomModel_Project_8001610C(&D_800B4E24_roomModels[1], &mtx, (s32 *)&D_800E7DC0_projVerts);
    RoomModel_Draw_80017F1C(D_800EC410_game.ot, &D_800E7DC0_projVerts, &D_800B4E24_roomModels[1], 0);
}

void GameOver_DrawCharacter_80136AA0(void) {
    UnkD dir;
    s32 flag;
    UnkA *p;

    flag = 0;
    p = ((UnkA *)&D_80136F88_character);

    if (((UnkB *)&D_80137010_camera)->frame >= ((UnkB *)&D_80137010_camera)->startDelay) {
        p->animFrame = p->animFrame + 1;
        if ((s16)p->anims[p->anim].end < p->animFrame) {
            if (p->loopAnim < 0) {
                p->animFrame = p->animFrame - 1;
                flag = 1;
            } else {
                p->animFrame = p->anims[p->loopAnim].start;
                p->anim = p->loopAnim;
            }
        }

        VectorNormalSS(p->dir, &dir);
        Matrix_FromDirXZ_80014824((u16 *)&dir, (u16 *)p->boneMats);

        if (flag != 0) {
            p->posX = Math_StepToward_800463C4(p->posX, 0x13C, 0x10);
            p->posZ = -0x12C;
        } else {
            p->posX = 0x40;
            p->posZ = -0x12C;
            p->posY = (p->posY + D_80137060_variantCharacterY + 0x30) >> 1;
        }

        Model_PoseBones_800157A0((SkinnedModel *)p, 1);
        Model_ProjectVerts_80016A80((SkinnedModel *)p);
        Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (BoundModel *)p);
    }
}

void GameOver_StartCharacterAnim_80136C04(void) {
    s32 i;
    s32 idx;
    u16 val;

    i = D_80137058_variantIndex;
    idx = ((Unk80136E4C *)&D_80136E4C_variants)[i].anim;
    val = D_80136F88_character.anims[idx * 2];
    D_80136F88_character.dirX = -0x400;
    D_80136F88_character.dirZ = -0x1000;
    D_80136F88_character.loopAnim = -1;
    D_80136F88_character.anim = idx;
    D_80136F88_character.posY = 0x200;
    D_80136F88_character.animFrame = val;
}

void GameOver_PlayVoice_80136C6C(void) {
    Cd_PlayXA_80011F6C(PTOI(s32, D_8013705C_xaTrack));
}

// Chooses one of 14 game-over variants (XA line, delay, animation, model file), adjusted by story progress.
void GameOver_PickVariant_80136C94(void) {
    s32 index = D_800EC410_game.frame % 14;
    switch (index) {
    case 0: case 1: case 2:
        if (Save_StageStatus_80096660(STAGE_TRICK_CASTLE) > 0 && Save_ProgressByte_8009648C(4) != SAVE_PROGRESS_DONE) index += 6;
        break;
    case 3: case 4: case 5:
        if (Save_StageStatus_80096660(STAGE_TRICK_CASTLE) > 0 && Save_ProgressByte_8009648C(5) != SAVE_PROGRESS_DONE) index += 3;
        break;
    case 9: case 10:
        if (Save_ProgressByte_8009648C(8) == SAVE_PROGRESS_DONE) index -= 2;
        break;
    case 11: case 12: case 13:
        if (Save_ProgressByte_8009648C(0xC) == SAVE_PROGRESS_DONE) index -= 5;
        break;
    case 6: case 7: case 8: break;
    }

    ((State *)&D_80137010_camera)->variantIndex = index;
    ((State *)&D_80137010_camera)->xaTrack = D_80136E4C_variants[index].xaTrack;
    ((State *)&D_80137010_camera)->d = D_80136E4C_variants[index].d;
    ((State *)&D_80137010_camera)->startDelay = D_80136E4C_variants[index].startDelay;
    D_80136E3C_loadListModelFile = D_80136E4C_variants[index].modelFile;
}
