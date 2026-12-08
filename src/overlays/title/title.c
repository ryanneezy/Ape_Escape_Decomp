// title.c: the title screen (mode 3): NEW GAME / LOAD GAME and the debug option menu, 0x80136000-0x80137708,
// Title_Main_80136000 .. Title_DrawFade_801375DC in address order (9 functions). One of the developers' original
// files, recovered from the link layout: it opens the overlay, at its load address; it runs to the end of the
// overlay's code, where the data begins. Every object starts 16-aligned here, so only 2 of
// its function starts could begin an object unseen (16-aligned, no padding before them); the rodata order ties 1 of
// them to the functions before it and the other one shows nothing either way, so it is one file as far as the
// layout shows. The file name is ours: no string in the overlay names a source file. It builds in 2 parts
// because no single setting of this build reproduces the whole file: most of it with GCC 2.8.1 -O2
// -G0 and gas; Title_Main_80136000, Title_LoadModels_80136AC0: GCC 2.8.1 -O2 -G0 -mhard-float with gas.
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Sound_SetStereo_80087D3C
#include "ctx.h"
#include "roomgrid.h"
#include "tag24.h"
#include "game.h"
#include "libgpu.h"
#include "pad.h"
#include "ottag.h"
#include "gadget.h"
#include "roommodel.h"
#include "zako.h"
#include "cd.h"
#include "camera.h"
#include "matrix.h"
#include "effect.h"
#include "sound.h"
#include "debug.h"
#include "libgte.h"
#include "libetc.h"
#include "room.h"
#include "mem.h"
#include "hud.h"
#ifdef APE_NATIVE
#include "native/port_settings.h"
#endif

// Declared as taking stereo as s32 (the definition takes s16): the shipped code in this file needs it.
s32 Sound_SetStereo_80087D3C(s32 stereo);

#define PRESSED(m) ((D_800E53E0_pad.changed & D_800E53E0_pad.held) & (m))

typedef struct {
    u8 tag[3];
    u8 len;
    u32 tpage;
    u8 r, g, b, code;
    u32 xy;
    u16 uv;
    u16 clut;
    u32 wh;
} SprtT;

typedef struct {
    u8 tag[3], len;
    u32 mode;
    u8 r, g, b, code;
    s16 x, y;
    u8 u, v;
    u16 clut;
    u16 w, h;
} ModeSprite;

typedef struct {
    s8 pad0[0x14];
    MATRIX *boneMats;                   // MATRIX * per bone
    s8 pad18[0xC];
    s32 posX;                           // position
    s32 posY;                           // position
    s32 posZ;                           // position
    s8 pad30[0x2C];
    u16 animFrame;                      // current animation frame
    u16 anim;                           // current animation: index into animTable
    SVECTOR dir;                        // facing direction (Matrix_FromDirXZ_80014824)
    s8 pad68[0x8];
    u16 nextAnim;                       // animation switched to when the current one passes its end frame
    s8 pad72[2];
    AnimRange *animTable;               // {start, end} frames per animation
    s8 pad78[0x10];
} Actor;

typedef struct Ent {
    u16 ofs;
    u16 pad;
} Ent;

typedef struct Hdr {
    u32 id;
    Ent e[7];
} Hdr;

typedef struct ObjA {
    u8 pad0[0x18];
    u32 *animData;                      // animation data (the object header name, include/player.h:14)
#ifdef APE_NATIVE
    u8 pad1C[0x44];                     // 64-bit: boneMats ptr grows 4 bytes; absorb here so animFrame stays at Actor's offset
#else
    u8 pad1C[0x40];
#endif
    s16 animFrame;                      // current animation frame
    s16 anim;                           // current animation: index into animTable
    s16 dirX;                           // facing direction (SVECTOR at 0x60, Matrix_FromDirXZ_80014824)
    s16 dirY;                           // facing direction (SVECTOR at 0x60, Matrix_FromDirXZ_80014824)
    s16 dirZ;                           // facing direction (SVECTOR at 0x60, Matrix_FromDirXZ_80014824)
    u8 pad66[0xA];
    s16 nextAnim;                       // animation switched to when the current one passes its end frame
    s16 unk72;
    u32 *animTable;                     // {start, end} frames per animation
    u8 pad78[0x10];
} ObjA;

#ifdef APE_NATIVE
#include <stddef.h>
_Static_assert(sizeof(ObjA) == sizeof(Actor), "ObjA and Actor must match for D_80137870_actors overlay");
_Static_assert(offsetof(ObjA, animTable) == offsetof(Actor, animTable), "animTable offset mismatch");
_Static_assert(offsetof(ObjA, animFrame) == offsetof(Actor, animFrame), "animFrame offset mismatch");
#endif

typedef struct {
    u8 tag[3];
    u8 len;
    u32 tpage;
    u8 r, g, b, code;
    s16 x, y;
    u8 u, v;
    u16 clut;
    s16 w, h;
} TSprt;

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
LoadEntry D_80137848_titleLoadList[] = {
    { 29, 2, 0x80146000 }, { 40, 1, 0x80154000 }, { 41, 0, 0x80154000 }, { 0, -1, 0 },
};
s32 D_80137830_subState = 0;
short D_80137838_fadeState = 0;
short D_8013783A_fadeLevel = 0;
// Ends here: the 0xA bytes after it (a zero halfword, then 0x8013771C and 0x80137710) are not part of it;
// no name, pointer or relocation in any image reaches them.
s16 D_8013783C_idleTimer = 0;
u32 D_80137868_groundScroll = 0;
extern u8 D_80137980_groundModel[];
Actor D_80137870_actors[2];
extern GadgetModel D_801379C0_attachModels[2];
extern RoomModel D_801378C0[]; // not an object of its own: Title_LoadModels_80136AC0 only uses [6] (0x801378C0 + 6 * 0x20 = D_80137980_groundModel), so the base lies 0xC0 bytes before it, inside D_80137870_actors
s32 D_8013786C_cursor = 1;
s32 D_80137834_optionRow = 0;
char D_80137778_strVibPow[] = "VibPow = %d\n";
char D_80137788_strOptionMenu[] = "--- OPTION MENU ---\n";
char D_801377A0_strActionStick[] = "%c Action Stick";
char D_801377B0_strFmtS[] = "%s";
char D_801377B4_strSubjective[] = "Subjective";
char D_801377C0_strObjective[] = "Objective";
char D_801377CC_strStereoType[] = "%c Stereo Type";
char D_801377DC_strOff[] = "OFF";
char D_801377E0_strOn[] = "ON";
char D_801377E4_strVibration[] = "%c VIBRATION";
char D_801377F4_strVibrationTest[] = "%c Vibration TEST";
char D_80137808_strRemoteVib[] = "%c Remote VIB";

static inline void addp(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

void Title_DrawScene_8013674C(void);
void Title_LoadModels_80136AC0(Hdr *h0);
s32 Title_Update_80136C5C(void);
s32 Title_Menu_80136D00(void);
s32 Title_DebugOptionMenu_80136F6C(void);
s32 Title_Fade_801374FC(void);
s32 Title_DrawFade_801375DC(void);

// Title screen (game mode 3, overlay bns.009800): LOAD GAME / NEW GAME.
// Exits, seen in game where marked (*):
//   -6  LOAD GAME   -> mode 0xE  (memory card screen, bns.00E000) (*)
//   -3  NEW GAME    -> mode 0x1A (opening cutscene, bns.000000), fades to white (*)
//   -9  idle for 0x709 loop passes (each is 2 VSyncs) -> mode 0x24 with the next
//       of 5 rooms 0x63..0x67 (the attract demo: a level plays itself under a
//       'DEMO' label, seen in game)
//   -4/-5/-8/-10 -> modes 6 / 5 (Sound Test) / 0x1B / 0x22, reachable only from
//       sub-states nothing in this overlay sets (debug leftovers).
//   -1/-2 -> modes 0xD / 0xB are never returned: Title_Update returns -1 only
//       when Title_Menu is negative (it always returns 0) and never returns -2.
s32 Title_Main_80136000(void) {
    RECT r;
    s32 ret;
    s32 idx;
    s32 v;
    s32 k;
    SprtT *p;
    u32 *ot;

    r.w = 0x180;
    r.x = 0;
    r.y = 0;
    r.h = 0x200;
    Gfx_InitBuffers_8005D00C();
    Game_ResetNewGame_8005CE24();
    SetGeomScreen(0x148);
    ClearImage(&r, 0xFF, 0xFF, 0xFF);
    DrawSync(0);
    D_800EC410_game.db[1].draw.isbg = 1;
    D_800EC410_game.db[0].draw.isbg = 1;
    D_800EC410_game.bufIdx = 0;
    Load_StartList_80011194(D_80137848_titleLoadList);
    while (Load_Poll_800116C0() >= 0) {
        Cd_Manage_800125B8();
        VSync(2);
    }

    Title_LoadModels_80136AC0((Hdr *)PSX_RAM_PTR(0x80154000));
    Effects_Init_80069560();
    D_800EC060_roomGrid.fogScale = 0xF000;
    D_800EC060_roomGrid.fogStart = 0x600;
    D_800EC060_roomGrid.modelFarZ = 0x4000;
    *(s32 *)&D_800EC060_roomGrid.fogColour = 0;
    Room_ApplyFog_80032418();
    Light_SetMode_80015D78(0, 0, 0, 0);
    D_80137830_subState = 0;
    D_8013783A_fadeLevel = 0x1E;
    D_8013783C_idleTimer = 0;
    D_80137838_fadeState = 0;
    D_800A8B38_demoPlaying = 0;

    while (1) {
        Pad_Update_80013254(2);
        Gfx_SwapBuffers_8005DF78();
        DebugText_Reset_8008C470();

        if (Title_Fade_801374FC() < 0) {
            break;
        }

        v = Title_Update_80136C5C();
#ifdef APE_NATIVE
        if (!ae_vanilla_mode() && D_80137838_fadeState == 1 && D_8013783C_idleTimer > 100 && v >= 0) {
            v = -3;
            D_8013786C_cursor = 1;
        }
#endif
        if (v < 0 && D_80137838_fadeState == 1) {
            ret = v;
            if (ret == -3) {
                D_80137838_fadeState = 3;
            } else {
                D_80137838_fadeState = 2;
            }
        }

        D_8013783C_idleTimer++;
        if (D_80137838_fadeState == 1 && D_8013783C_idleTimer >= 0x709) {
            ret = -9;
            D_80137838_fadeState = 2;
            Sound_FadeOutBGM_800876E4();
        }

        p = (SprtT *)D_800EC410_game.prim;
        ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        setlen(p, 5);
        p->tpage = _get_mode(0, 1, getTPage(0, 1, 576, 0));
        p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        p->xy = 0xD40040;
        p->wh = 0x100100;
        p->uv = 0x8000;
        p->clut = 0x3CB7;
        addPrim24m(ot, p);
        p++;
        setlen(p, 5);
        p->tpage = _get_mode(0, 1, getTPage(1, 1, 576, 0));
        p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        p->xy = 0x180040;
        p->wh = 0x800100;
        p->uv = 0;
        p->clut = 0x3F98;
        addPrim24m(ot, p);
        p++;
        D_800EC410_game.prim = p;
        Title_DrawScene_8013674C();
        DrawSync(0);
        VSync(2);
        idx = D_800EC410_game.bufIdx;
        D_800EC410_game.frame = D_800EC410_game.frame + 1;
        PutDispEnv(&D_800EC410_game.db[idx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        DrawOTag(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[0xFFF]);
    }

    DrawSync(0);
    VSync(0);
    Sound_StopAndUnload_800870A8(SOUND_UNLOAD_KEEP_BANK0);

    if (ret == -3) {
        ClearImage(&r, 0xFF, 0xFF, 0xFF);
    } else {
        ClearImage(&r, 0, 0, 0);
    }

    DrawSync(0);

    switch (ret) {
    case -1:
        D_800EC410_game.gameMode = GAME_MODE_TIME_STATION;
        break;
    case -2:
        D_800EC410_game.gameMode = GAME_MODE_STAGE;
        break;
    case -3:
        D_800EC410_game.gameMode = GAME_MODE_CUTSCENE;
        D_800EC410_game.cutscene = CUTSCENE_OP;
        break;
    case -4:
        D_800EC410_game.gameMode = GAME_MODE_DEBUG_MINIGAME_MENU;
        break;
    case -5:
        D_800EC410_game.gameMode = GAME_MODE_SOUND_TEST;
        break;
    case -6:
        D_800EC410_game.gameMode = GAME_MODE_CARD_FILES;
        break;
    case -8:
        D_800EC410_game.gameMode = GAME_MODE_FMV;
        break;
    case -9:
        k = D_800EC410_game.demoIdx + 1;
        k %= 5;
        D_800EC410_game.room = k + 0x63;
        D_800EC410_game.gameMode = GAME_MODE_ATTRACT_DEMO;
        D_800EC410_game.demoIdx = k;
        Game_ResetActors_80010B50(D_800EC410_game.room);
        Load_StartTable_80011104(LOAD_FROM_ROOM, D_800EC410_game.room);

        while (Load_Poll_800116C0() == 0) {
            Cd_Manage_800125B8();
            VSync(2);
        }
        break;
    case -10:
        D_800EC410_game.gameMode = 0x22;
        break;
    }

    return 0;
}

// Scrolling ground: a 16x16 grid of the ground model in the y=0 plane, every
// tile's z moved by 0x40 per frame (wrapping at 0x400), plus one 384x128 sprite
// (the sky: the blue, cloudy band above the horizon, seen in game) at the back of the ordering table whose y follows the
// view matrix and whose u scrolls with the frame counter.
void Title_DrawBackground_8013654C(void) {
    SVECTOR *v;
    ModeSprite *p;
    s32 i;
    s32 j;
    s32 y;
    s16 t;

    #ifdef APE_NATIVE
    v = (SVECTOR *)((uintptr_t)psx_scratchpad + 0x3C8);
    #else
    v = (SVECTOR *)0x1F8003C8;
    #endif
    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    D_80137868_groundScroll += 0x40;
    if (D_80137868_groundScroll > 0x400) {
        D_80137868_groundScroll -= 0x400;
    }

    for (j = 0; j < 16; j++) {
        for (i = 0; i < 16; i++) {
            v->vx = (i - 8) * 0x400;
            v->vy = 0;
            v->vz = D_80137868_groundScroll + (j + 0x38) * 0x400;
            RoomModel_ProjectTurned_800162B4((RoomModel *)D_80137980_groundModel, (struct ProjVert *)(((u8 *)&D_800E7DC0_projVerts)));
            RoomModel_Draw_80017F1C(D_800EC410_game.ot + 0x40, ((u8 *)&D_800E7DC0_projVerts), (RoomModel *)D_80137980_groundModel, 0);
        }
    }

    p = (ModeSprite *)D_800EC414_gamePrim;
    y = 8 - (D_800E798E_viewMatrixM21 / 18);
    if (y >= -0x80) {
        if (y > 0) t = 0; else t = y;
    } else {
        t = -0x80;
    }

    {
        s32 c;
        c = *(u8 *)&D_800EC410_game.frame;
        setlen(p, 5);
        p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
        p->clut = 0x3F58;
        p->mode = _get_mode(0, 1, getTPage(1, 1, 768, 0));
        *(s32 *)&p->x = t << 16;
        *(s32 *)&p->w = 0x800180;
        *(u16 *)&p->u = (0xFF - c) | 0x4000;
    }

    addp(D_800EC410_game.ot + 0xFFF, p);
    p++;
    D_800EC410_game.prim = p;
}

// Sways the camera, then animates and draws the title's two characters at
// z 0x200 and -0x200 (Spike with his net, and a monkey in a red siren helmet;
// seen in game), each with
// an attached rigid model and a shadow, a glow near the second one's pose
// matrix 6, and the background.
void Title_DrawScene_8013674C(void) {
    MATRIX m;
    SVECTOR r;
    SVECTOR v;
    Actor *a;

    a = D_80137870_actors;
    D_800EC410_game.cameraAt.vx = 0;
    D_800EC410_game.cameraAt.vy = -0xDA;
    D_800EC410_game.cameraAt.vz = 0;
    D_800EC410_game.cameraEye.vx = rsin(D_800EC410_game.frame << 3) / 5;
    D_800EC410_game.cameraEye.vy = (rsin(D_800EC410_game.frame << 2) >> 2) - 0x500;
    D_800EC410_game.cameraEye.vz = rcos(D_800EC410_game.frame << 3) / 5;
    Camera_LookAt_80046690((SVECTOR *)&D_800F4670_cameraEye, (SVECTOR *)&D_800F4678_cameraAt, &D_800E7980_viewMatrix, (MATRIX *)&D_800EC3F0_cameraRot, 0);

#ifndef APE_NATIVE
    a->posX = 0;
    a->posY = 0;
    a->posZ = 0x200;
    Matrix_FromDirXZ_80014824((u16 *)&a->dir, (u16 *)a->boneMats);
    a->animFrame++;
    if ((s16)a->animTable[a->anim].end < a->animFrame) {
        a->animFrame = a->animTable[(s16)a->nextAnim].start;
        a->anim = a->nextAnim;
    }

    Model_PoseBones_800157A0((SkinnedModel *)a, 1);
    Model_ProjectVerts_80016A80((SkinnedModel *)a);
    Model_Draw_80017CF4(D_800EC410_game.ot, &D_800E7DC0_projVerts, (BoundModel *)a);
    Shadow_Draw_8001F624(&a->posX, a->posY, 0x60, 0);
    a++;

    r.vx = 0x400;
    r.vy = 0x400;
    r.vz = 0;
    RotMatrixZYX(&r, &m);
    m.t[0] = 0;
    m.t[1] = 0;
    m.t[2] = 0;
    CompMatrix(&D_800E9D20_boneMats[D_801379C0_attachModels[0].model->bone], &m, &m);
    Model_ProjectRigid_800161E0(&D_801379C0_attachModels[0], &m, (s32 *)&D_800E7DC0_projVerts);
    Model_Draw_80017CF4(D_800EC410_game.ot, &D_800E7DC0_projVerts, (BoundModel *)&D_801379C0_attachModels[0]);

    a->posX = 0;
    a->posY = 0;
    a->posZ = -0x200;
    Matrix_FromDirXZ_80014824((u16 *)&a->dir, (u16 *)a->boneMats);
    a->animFrame++;
    if ((s16)a->animTable[a->anim].end < a->animFrame) {
        a->animFrame = a->animTable[(s16)a->nextAnim].start;
        a->anim = a->nextAnim;
    }

    Model_PoseBones_800157A0((SkinnedModel *)a, 3);
    Model_ProjectVerts_80016A80((SkinnedModel *)a);
    Model_DrawWithClut_80017DB4(D_800EC410_game.ot, &D_800E7DC0_projVerts, (BoundModel *)a, 0x400);
    Model_ProjectRigid_800161E0(&D_801379C0_attachModels[1], &D_800E9D20_boneMats[D_801379C0_attachModels[1].model->bone], (s32 *)&D_800E7DC0_projVerts);
    Model_Draw_80017CF4(D_800EC410_game.ot, &D_800E7DC0_projVerts, (BoundModel *)&D_801379C0_attachModels[1]);
    Shadow_Draw_8001F624(&a->posX, a->posY, 0x40, 0);

    v.vx = 0;
    v.vy = 0x64;
    v.vz = 0;
    ApplyMatrixSV(&D_800F47F0_poseMats[6], &v, &v);
    v.vx += D_800F47F0_poseMats[6].t[0];
#else
    (void)m; (void)r; (void)a;
    v.vx = 0;
    v.vy = 0;
    v.vz = 0;
    /* Skip glow effect (depends on pose matrices from 3D models) */
#endif
#ifndef APE_NATIVE
    v.vy += 0xDC + D_800F47F0_poseMats[6].t[1];
    v.vz += D_800F47F0_poseMats[6].t[2];
    Effect_DrawGlow_8006AC50(&v, 2, 1);
    Title_DrawBackground_8013654C();
#endif
    (void)v;
}

// Sets up the title scene's models from the pack loaded at 0x80154000: two
// animated characters (D_80137870_actors) plus the extra models.
void Title_LoadModels_80136AC0(Hdr *h0) {
    Hdr *h = h0;
    ObjA *o;
    u32 *p;
    s32 i;

    Mem_Init_8008C0FC();

    for (i = 0; i < 4; i += 2) {
        o = &((ObjA *)&D_80137870_actors)[i >> 1];

        if (i == 0) {
            Model_BindWide_80015B50((SkinnedModel *)o, (u8 *)((u32 *)h + h->e[0].ofs));
        } else {
            Model_Bind_80015AE0((SkinnedModel *)o, (u8 *)((u32 *)h + h->e[i].ofs));
        }

        p = (u32 *)((&h->e[i])[1].ofs * 4 + PTOI(s32, h));
        o->animData = p + *p + 1;
        o->animTable = (u32 *)h + (&h->e[i])[1].ofs + 1;
        o->animFrame = 0;
        o->anim = 0;
        o->nextAnim = 0;
        o->unk72 = 0;
        o->dirX = 0;
        o->dirY = 0;
        o->dirZ = -0x1000;
    }

    for (i = 4; i < 6; i++) { // groundModel[4..5] (0x10 each) are D_801379C0_attachModels[0..1]
        Model_BindRigid_80015D30((GadgetModel *)(&((Bytes16 *)&D_80137980_groundModel)[i]), (RigidModelHdr *)((u32 *)h + h->e[i].ofs));
    }

    for (i = 6; i < 7; i++) {
        RoomModel_Bind_80015C54(&D_801378C0[i], (RoomModelHdr *)((u32 *)h + h->e[i].ofs));
        ((RoomModel *)(((i - 6) * ROOMMODEL_STRIDE) + PTOI(u32, &D_801378C0[6])))->rotOrMtx = 0;
    }
}

// Dispatches on D_80137830_subState: 0 = the LOAD/NEW menu, 4 = the debug
// option menu, 1/2/5/6/8/9 return exit codes -3/-6/-4/-5/-8/-10 to Title_Main,
// 3 and 7 do nothing.
s32 Title_Update_80136C5C(void) {
    switch (D_80137830_subState) {
    case 0:
        if (Title_Menu_80136D00() < 0) return -1;
        break;
    case 1: return -3;
    case 2: return -6;
    case 4: Title_DebugOptionMenu_80136F6C(); return 0;
    case 5: return -4;
    case 6: return -5;
    case 8: return -8;
    case 9: return -10;
    case 3:
    case 7: break;
    }

    return 0;
}

// LOAD GAME / NEW GAME menu. D_8013786C_cursor: 0 = LOAD GAME, 1 = NEW GAME
// (checked at runtime). Up/Down move and reset the idle timer; Circle, Cross or
// Start confirm. Input is read only once the fade-in is done (fade state 1) and
// only while game.libCryptFailed is 0.
s32 Title_Menu_80136D00(void) {
    TSprt *p;
    u32 *ot;
    s32 sel;
    s32 btn;
    Game *g;
    u32 m;

    g = &D_800EC410_game;
    m = (g->frame >> 2) % 3;
    p = (TSprt *)g->prim;
    ot = g->ot;
    setlen(p, 5);
    p->tpage = _get_mode(0, 1, getTPage(0, 1, 640, 256));
    p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    p->y = D_8013786C_cursor * 24 + (m + 0x80);
    p->x = 0x7C;
    *(u32 *)&p->u = 0x7DEBA0A0;
    p->w = 0x20;
    p->h = 0x20;
    {
        u32 t = getaddr24(ot);
        setaddr24m(ot, PTOI(u32, p)<< 8);
        setaddr24(p, t);
    }

    p++;
    setlen(p, 5);
    p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    p->tpage = _get_mode(0, 1, getTPage(0, 1, 704, 0));
    p->x = 0x90;
    p->w = 0x60;
    *(u16 *)&p->u = 0x20A0;
    p->h = 0x20;
    p->y = 0x98;
    p->clut = D_8013786C_cursor == 0 ? 0x3E2F : 0x3E6F;
    {
        u32 t = getaddr24(ot);
        setaddr24m(ot, PTOI(u32, p)<< 8);
        setaddr24(p, t);
    }

    p++;
    setlen(p, 5);
    p->code = (GPU_CODE_SPRT | GPU_CODE_SHADE_TEX);
    *(u16 *)&p->u = 0xA0;
    p->tpage = _get_mode(0, 1, getTPage(0, 1, 704, 0));
    p->x = 0x90;
    p->y = 0xA8;
    p->w = 0x60;
    p->h = 0x20;
    p->clut = D_8013786C_cursor == 0 ? 0x3E6F : 0x3E2F;
    {
        u32 t = getaddr24(ot);
        setaddr24m(ot, PTOI(u32, p)<< 8);
        setaddr24(p, t);
    }

    p++;
    sel = D_80137838_fadeState;
    g->prim = p;

    if (sel == 1) {
        if ((u16)g->libCryptFailed != 0) {
            return 0;
        }

        btn = D_800E53E0_pad.changed & D_800E53E0_pad.held;
#ifdef APE_NATIVE
        if (!ae_vanilla_mode() && D_8013783C_idleTimer > 50) btn |= PAD_START;
#endif
        if (btn & (PAD_CIRCLE | PAD_CROSS | PAD_START)) {
            Sound_PlaySE_800878D0(2);

            if (D_8013786C_cursor == 0) {
                D_80137830_subState = 2;
            } else if (D_8013786C_cursor == sel) {
                D_80137830_subState = sel;
            }
        } else if (btn & PAD_UP) {
            Sound_PlaySE_800878D0(0);

            if (--D_8013786C_cursor < 0) {
                D_8013786C_cursor = sel;
            }

            D_8013783C_idleTimer = 0;
        } else if (btn & PAD_DOWN) {
            Sound_PlaySE_800878D0(0);

            if (++D_8013786C_cursor >= 2) {
                D_8013786C_cursor = 0;
            }

            D_8013783C_idleTimer = 0;
        }
    }

    return 0;
}

// "--- OPTION MENU ---" debug page printed with main's debug font: Action Stick
// (Subjective/Objective), Stereo Type, VIBRATION, Vibration TEST (prints
// "VibPow"), Remote VIB. Sub-state 4, which nothing in this overlay sets.
s32 Title_DebugOptionMenu_80136F6C(void) {
    s32 s;

    if (PRESSED((PAD_SELECT | PAD_START))) {
        Sound_PlaySE_800878D0(2);
        D_80137830_subState = 0;
        return 0;
    }

    if (PRESSED(PAD_UP)) {
        Sound_PlaySE_800878D0(0);
        D_80137834_optionRow--;
    }

    if (PRESSED(PAD_DOWN)) {
        Sound_PlaySE_800878D0(0);
        D_80137834_optionRow++;
    }

    D_80137834_optionRow = (D_80137834_optionRow + 5) % 5;
    switch (D_80137834_optionRow) {
    case 0:
        if (PRESSED((PAD_RIGHT | PAD_LEFT))) {
            Sound_PlaySE_800878D0(1);

            if (D_800E53E0_pad.actionStickMode == PAD_ACTION_STICK_OBJECTIVE) {
                D_800E53E0_pad.actionStickMode = PAD_ACTION_STICK_SUBJECTIVE;
            } else {
                D_800E53E0_pad.actionStickMode = PAD_ACTION_STICK_OBJECTIVE;
            }
        }
        break;
    case 1:
        if (PRESSED((PAD_RIGHT | PAD_LEFT))) {
            Sound_PlaySE_800878D0(1);
            D_800EC410_game.stereo ^= 1;
            Sound_SetStereo_80087D3C(D_800EC410_game.stereo);
        }
        break;
    case 2:
        if (PRESSED(PAD_LEFT)) {
            Sound_PlaySE_800878D0(1);
            D_800EC410_game.vibration = !D_800EC410_game.vibration;
        }

        if (PRESSED(PAD_RIGHT)) {
            Sound_PlaySE_800878D0(1);
            D_800EC410_game.vibration = !D_800EC410_game.vibration;
        }
        break;
    case 3:
        if (D_800E53E0_pad.samples[D_800E53E0_pad.head].b[3] >= 0x29) {
            Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 2);
        }

        if (D_800EC410_game.vibration != 0) {
            s = D_800E53E0_pad.samples[D_800E53E0_pad.head].b[1];
            if (s >= 11) {
                Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, s * 2, 2);
                DebugText_SetPosThunk_8008CD40(200, 200);
                DebugText_PrintfForced_8008CCDC((u8 *)D_80137778_strVibPow, s * 2);
            }
        }
        break;
    case 4:
        if (PRESSED((PAD_RIGHT | PAD_LEFT))) {
            Sound_PlaySE_800878D0(1);
            D_800EC410_game.remoteVib ^= 1;
        }
        break;
    }

    DebugText_SetPosThunk_8008CD40(100, 0x3C);
    DebugText_PrintfForced_8008CCDC((u8 *)D_80137788_strOptionMenu);
    DebugText_SetPosThunk_8008CD40(100, 0x5A);
    DebugText_PrintfForced_8008CCDC((u8 *)D_801377A0_strActionStick, D_80137834_optionRow == 0 ? 0x3E : 0x20);
    DebugText_SetPosThunk_8008CD40(0xFA, 0x5A);
    DebugText_PrintfForced_8008CCDC((u8 *)D_801377B0_strFmtS, D_800E55A0_padActionStickMode ? D_801377B4_strSubjective : D_801377C0_strObjective);
    DebugText_SetPosThunk_8008CD40(100, 0x69);
    DebugText_PrintfForced_8008CCDC((u8 *)D_801377CC_strStereoType, D_80137834_optionRow == 1 ? 0x3E : 0x20);
    DebugText_SetPosThunk_8008CD40(0xFA, 0x69);

    if (D_800EC410_game.stereo == 0) {
        DebugText_PrintfForced_8008CCDC((u8 *)D_801377DC_strOff);
    } else {
        DebugText_PrintfForced_8008CCDC((u8 *)D_801377E0_strOn);
    }

    DebugText_SetPosThunk_8008CD40(100, 0x78);
    DebugText_PrintfForced_8008CCDC((u8 *)D_801377E4_strVibration, D_80137834_optionRow == 2 ? 0x3E : 0x20);
    DebugText_SetPosThunk_8008CD40(0xFA, 0x78);

    if (D_800EC410_game.vibration) {
        DebugText_PrintfForced_8008CCDC((u8 *)D_801377E0_strOn);
    } else {
        DebugText_PrintfForced_8008CCDC((u8 *)D_801377DC_strOff);
    }

    DebugText_SetPosThunk_8008CD40(100, 0x87);
    DebugText_PrintfForced_8008CCDC((u8 *)D_801377F4_strVibrationTest, D_80137834_optionRow == 3 ? 0x3E : 0x20);
    DebugText_SetPosThunk_8008CD40(0xFA, 0x87);
    DebugText_SetPosThunk_8008CD40(100, 0x96);
    DebugText_PrintfForced_8008CCDC((u8 *)D_80137808_strRemoteVib, D_80137834_optionRow == 4 ? 0x3E : 0x20);
    DebugText_SetPosThunk_8008CD40(0xFA, 0x96);

    if (D_800EC410_game.remoteVib) {
        DebugText_PrintfForced_8008CCDC((u8 *)D_801377E0_strOn);
    } else {
        DebugText_PrintfForced_8008CCDC((u8 *)D_801377DC_strOff);
    }

    Pad_DebugSticks_8005EF58();
    Pad_DebugGraph_8005ECCC();
    return 0;
}

// Fade state machine, D_80137838_fadeState: 0 fading in (level 30 -> 0), 1 idle,
// 2 fading out to black, 3 fading out to white; returns -1 once a fade-out
// reaches 31.
s32 Title_Fade_801374FC(void) {
    switch (D_80137838_fadeState) {
    case 0:
        Title_DrawFade_801375DC();
        D_8013783A_fadeLevel--;
        if (D_8013783A_fadeLevel < 0) {
            D_80137838_fadeState = 1;
            D_8013783A_fadeLevel = 0;
        }
        break;
    case 1:
        break;
    case 2:
    case 3:
        Title_DrawFade_801375DC();
        D_8013783A_fadeLevel++;
        if (D_8013783A_fadeLevel >= 0x1F) {
            D_80137838_fadeState = 1;
            D_8013783A_fadeLevel = 0;
            return -1;
        }
        break;
    }

    return 0;
}

// Full-screen tile with intensity fadeLevel * 255 / 30, blended additively
// (white) in fade states 0 and 3 and subtractively (black) otherwise.
s32 Title_DrawFade_801375DC(void) {
    u8 *prim = (u8 *)D_800EC410_game.prim;
    s32 c = D_8013783A_fadeLevel * 255 / 30;

    setlen(prim, 3);
    ((TILE *)prim)->code = (GPU_CODE_TILE | GPU_CODE_SEMI_TRANS);
    ((TILE *)prim)->w = 0x180;
    ((TILE *)prim)->x0 = 0;
    ((TILE *)prim)->y0 = 0;
    ((TILE *)prim)->h = 0x100;
    ((TILE *)prim)->r0 = ((TILE *)prim)->g0 = ((TILE *)prim)->b0 = c;
    {
        u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        u32 t = getaddr24(ot);
        setaddr24(ot, PTOI(u32, prim)<< 8);
        setaddr24(prim, t);
    }

    prim += sizeof(TILE);

    if (D_80137838_fadeState == 0 || D_80137838_fadeState == 3) {
        setDrawTPage(prim, 0, 1, getTPage(0, 1, 0, 0));
    } else {
        setDrawTPage(prim, 0, 1, getTPage(0, 2, 0, 0));
    }

    {
        u32 *ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        u32 t = getaddr24(ot);
        setaddr24(ot, PTOI(u32, prim)<< 8);
        setaddr24(prim, t);
    }

    prim += sizeof(DR_TPAGE);
    D_800EC410_game.prim = prim;
    return 0;
}
