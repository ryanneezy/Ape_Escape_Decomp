// cutscene_cmd.c: the cutscene command handlers (the stream's draw, camera, fade and VRAM commands) and the bone
// matrices they use, 0x80137DA0-0x80139928, Cutscene_AllocWork_80137DA0 .. Cutscene_ComposeBoneMatrices_80139888 in
// address order (41 functions). One of the developers' original files, recovered from the link layout: 2 nop words
// of padding after Cutscene_Main_80137B40 end the object before it; 2 nop words pad it out to a 16-byte boundary,
// ending the object. Every object starts 16-aligned here, so only 10 of its function starts
// could begin an object unseen (16-aligned, no padding before them); none of them shows anything either way, so it
// is one file as far as the layout shows. The file name is ours: no string in the overlay names a source file. It
// builds in 2 parts, because no single setting of this build reproduces the whole file: most of it
// with GCC 2.8.1 -O2 -G0 -mhard-float and gas; Cutscene_CmdDrawFixedQuad_80138970: GCC 2.8.1 -O2 -G0 with maspsx.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_SetDrawMove
#define DECLARES_SetDrawStp
#define DECLARES_DpqColor
#define DECLARES_RotMatrixZYX
#define DECLARES_D_800AE9D0_rand1
#define DECLARES_D_800E9D40_boneMat1
#include "ctx.h"
#include "cutscene.h"
#include "roomgrid.h"
#include "game.h"
#include "tag24.h"
#include "libgpu.h"
#include "ottag.h"
#include "mem.h"
#include "roommodel.h"
#include "matrix.h"
#include "effect.h"
#include "libgte.h"

// Declared as taking p as u8 * (Sony's declaration in libgpu.h: void SetDrawMove(DR_MOVE *p, RECT *rect, int x, int
// y)): the shipped code in this file needs it.
extern void SetDrawMove(u8 *, RECT *, s32, s32);

// Declared as taking p as u8 * (Sony's declaration in libgpu.h: void SetDrawStp(DR_STP *p, int pbw)): the shipped code
// in this file needs it.
extern void SetDrawStp(u8 *, s32);

// Declared as taking v0 as s32 *, p as s32 and v1 as s32 * (Sony's declaration in libgte.h: void DpqColor(CVECTOR *v0,
// s32 p, CVECTOR *v1)): the shipped code in this file needs it.
extern void DpqColor(s32 *, s32, s32 *);

// Declared as `u16 D_800AE9D0_rand1[]` (game.h declares `u16 D_800AE9D0_rand1`): the shipped code in this file needs
// it.
extern u16 D_800AE9D0_rand1[];

typedef struct StructInner {
    s16 unk0;
    u16 flagsHi;                        // bits 16-31 of the model header word (the word RoomModel_Bind_80015C54 calls flags); bits 0-3 pick the OT entry (n * 4), as RoomModels_Draw_80016F54 does with (w >> 12) & 0xF0
} StructInner;

typedef struct UnkArg8013808C {
    s32 geomScreen;                     // projection distance (SetGeomScreen)
    MATRIX view;                        // view matrix
} UnkArg8013808C;

typedef struct {
    s16 x, y;
} Pos __attribute__((aligned(4)));

typedef struct {
    RECT r;
    u16 n;
} Arg;

typedef struct {
    u32 tag;
    u8 r, g, b, code;
    s32 xy;
    s16 w, h;
} Tile;

typedef struct {
    u8 tag[3];
    u8 len;
    u32 c0;
    s16 x0, y0;
    u32 c1;
    s16 x1, y1;
    u32 c2;
    s16 x2, y2;
    u32 c3;
    s16 x3, y3;
} PolyG4;

typedef struct {
    RECT r0;
    RECT r1;
    s16 u1, v1;
    s16 u0, v0;
    RECT frame;
} CmdCopyVramRectsArg;

typedef struct SubA {
    u8 pad0[8];
    u16 count;
} SubA;

typedef struct Ent {
    SubA *model;                        // model header (colour count at +8)
    s32 *colours;                       // the CVECTOR colours drawn; DpqColor writes the cued colours here
    u8 pad8[0x10];
    s32 *srcColours;                    // DpqColor input colours (Cutscene_CmdDepthCueObject: DpqColor(srcColours -> colours)); Cutscene_BindModel/BindRoomModel set it equal to colours, and Cutscene_BindObjects gives flag-0x10 copies (CutObjEntry.flags bit 4) private colours and srcColours buffers
} Ent;

typedef struct Arg0 {
    u8 pad0[3];
    u8 object;                          // packet byte 3: object index (Cutscene_GetObject_80139950)
} Arg0;

typedef struct Arg1 {
    u8 r;                               // far colour red (SetFarColor)
    u8 g;                               // far colour green (SetFarColor)
    u8 b;                               // far colour blue (SetFarColor)
    u8 pad3;
    s32 p;                              // DpqColor interpolation value p
} Arg1;

typedef struct {
    SVECTOR a[4];
    SVECTOR b[4];
} Quad8;

typedef struct Unk801396E4 {
    s32 unk00;
    s32 unk04;
    s32 unk08;
    s32 unk0C;
    s32 unk10;
    s32 tx;                             // MATRIX translation (MATRIX.t[0])
    s32 ty;                             // MATRIX translation (MATRIX.t[1])
    s32 tz;                             // MATRIX translation (MATRIX.t[2])
} Unk801396E4;

typedef struct {
    s32 unk0;
    u16 boneCount;                      // bone count (model header +4)
    u8 pad6[0x2];
} Inner;

typedef struct {
    Inner *model;                       // model header
} SetBoneMatricesArg1;

typedef struct Unk20 {
    s32 unk0[8];
} Unk20;

// Declared as `Unk20 D_800E9D40_boneMat1[]` (roommodel.h declares `s32 D_800E9D40_boneMat1`): the shipped code in this
// file needs it.
extern Unk20 D_800E9D40_boneMat1[];

// Declared as returning void and taking r as s16 * and m as Unk801396E4 * (Sony's declaration in libgte.h: MATRIX
// *RotMatrixZYX(SVECTOR *r, MATRIX *m)): the shipped code in this file needs it.
extern void RotMatrixZYX(s16 *, Unk801396E4 *);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u8 *D_8013C5B4_work = 0;
u8 *D_8013C5B8_workVerts = 0;
CutDrawCmd D_8013C5C0_lastDrawCmd = { 0 };
CutDrawParams D_8013C5C8_drawParams = { 0 };
s32 D_8013C5A0_copyVramFrame = -1;
u8 *D_8013C5B0_copyVramOt = 0;
extern u8 D_800F5B63_cutsceneScene;
Quad8 D_8013C560_zoomCorners = {
    { { -192, -128, 0, 0 }, { 0, -128, 0, 0 }, { -192, 128, 0, 0 }, { 0, 128, 0, 0 } },
    { { 0, -128, 0, 0 }, { 192, -128, 0, 0 }, { 0, 128, 0, 0 }, { 192, 128, 0, 0 } },
};
s32 D_8013C5A4_zoomCapture = 1;

static inline void addp(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

static inline void addpCmdGradientBg(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

static inline void addpCmdCopyVramRects(void *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

static inline void addpCmdZoomScreen(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24m(p, t); }

static inline void addb(OtBuf *b, void *p) { addpCmdZoomScreen(&b->ot[1], p); }

static inline void addc(u32 *ot, void *p) { addpCmdZoomScreen(ot + 1, p); }

void Cutscene_DrawFixedQuad_80138A00(void);
void Cutscene_SetBoneMatrices_801397B8(s16 *bones, SetBoneMatricesArg1 *obj, s32 hasScale);
void Cutscene_ComposeBoneMatrices_80139888(Unk20 *bones, SetBoneMatricesArg1 *obj);

// ---- Work memory ----------------------------------------------------------

// A packet cursor: one packet after another, of several kinds.
typedef union {
    u8 *b;
    POLY_F4 *f4;
    POLY_FT4 *ft4;
} PacketCursor;

void Cutscene_AllocWork_80137DA0(void) {
    s32 vertCount;
    s32 colourCount;
    u8 *work;

    Cutscene_GetMaxCounts_80139930(&vertCount, &colourCount);
    work = Mem_Smalloc_8008C17C((vertCount * 8) + (colourCount * 4));
    D_8013C5B4_work = work;
    D_8013C5B8_workVerts = work + (colourCount * 4);
}

void Cutscene_FreeWork_80137DF4(void) {
    Mem_Sfree_8008C144(D_8013C5B4_work);
    Mem_Sfree_8008C144(D_8013C5B8_workVerts); // AllocWork set this to a pointer inside the work block (no caller)
}

// ---- Commands -------------------------------------------------------------

void Cutscene_CmdNop_80137E2C(void) {

}

void Cutscene_CmdDrawObjectScaled_80137E34(CutCmdHead *cmd, s16 *args) {
    MATRIX mtx;
    StructInner **obj;

    obj = (StructInner **)Cutscene_GetObject_80139950(cmd->unk3);
    D_8013C5C0_lastDrawCmd.handler = Cutscene_CmdDrawObjectScaled_80137E34;
    D_8013C5C0_lastDrawCmd.args = args;
    Cutscene_BuildMatrix_801396E4((Unk801396E4 *)&mtx, args, 1);
    CompMatrix(&D_800E7980_viewMatrix, &mtx, &mtx);
    RoomModel_Project_8001610C((RoomModel *)obj, &mtx, (s32 *)&D_800E7DC0_projVerts);
    D_8013C5C8_drawParams.uvOffset = 4;
    D_8013C5C8_drawParams.emitFlags = 1;
    D_8013C5C8_drawParams.clutOffset = 0;
    D_8013C5C8_drawParams.unk6 = 2; // the four stores above are overwritten at once below
    D_8013C5C8_drawParams.uvOffset = 0;
    D_8013C5C8_drawParams.clutOffset = 0;
    D_8013C5C8_drawParams.emitFlags = 0;
    D_8013C5C8_drawParams.unk6 = 0;

    if (Cutscene_GetObjectFlags_80139E64(cmd->unk3) & 1) {
        SetBackColor(0xFF, 0xFF, 0xFF);
        Cutscene_DrawModel_8013BA20(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[((*obj)->flagsHi & 0xF) * 4], &D_800E7DC0_projVerts, (BoundModel *)obj, (struct UnkBA20Arg3 *)&D_8013C5C8_drawParams);
        SetBackColor(D_800EC060_roomGrid.backColour.r, D_800EC060_roomGrid.backColour.g, D_800EC060_roomGrid.backColour.b);
    } else {
        Cutscene_DrawModel_8013BA20(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[((*obj)->flagsHi & 0xF) * 4], &D_800E7DC0_projVerts, (BoundModel *)obj, (struct UnkBA20Arg3 *)&D_8013C5C8_drawParams);
    }
}

void Cutscene_CmdDrawBonedScaled_80137FE4(CutCmdHead *cmd, void *args) {
    s32 obj;

    obj = Cutscene_GetObject_80139950(cmd->unk3);
    D_8013C5C0_lastDrawCmd.handler = Cutscene_CmdDrawBonedScaled_80137FE4;
    D_8013C5C0_lastDrawCmd.args = args;
    Cutscene_SetBoneMatrices_801397B8(args, (SetBoneMatricesArg1 *)obj, 1);
    D_8013C5C8_drawParams.uvOffset = 0;
    D_8013C5C8_drawParams.clutOffset = 0;
    D_8013C5C8_drawParams.emitFlags = EMIT_FLAG_NO_SUBDIV;
    D_8013C5C8_drawParams.unk6 = 0;
    Cutscene_DrawModel_8013BA20(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (BoundModel *)obj, (struct UnkBA20Arg3 *)&D_8013C5C8_drawParams);
}

void Cutscene_CmdSetCamera_8013808C(s32 cmd, UnkArg8013808C *args) {
    MATRIX *dst;

    ((s32 (*)(s32))SetGeomScreen)(args->geomScreen);
    dst = &D_800E7980_viewMatrix;
    *dst = args->view;
    CompMatrix(&D_800AF180_aspectMatrix, &D_800E7980_viewMatrix, &D_800E7980_viewMatrix);
}

// UnkArg8013808C fields as Cutscene_CmdSetCameraScaled_80138114 uses them:
//   geomScreen: projection distance; this variant keeps 0x148 and scales the view by 0x148 / geomScreen instead
void Cutscene_CmdSetCameraScaled_80138114(s32 cmd, UnkArg8013808C *args) {
    MATRIX mtx;
    VECTOR scale;
    s32 s;

    SetGeomScreen(0x148);
    s = 0x148000 / args->geomScreen;
    scale.vx = s;
    scale.vy = s;
    scale.vz = s;
    Matrix_Identity_8004639C(&mtx);
    ScaleMatrix(&mtx, &scale);
    D_800E7980_viewMatrix = args->view;
    CompMatrix(&mtx, &D_800E7980_viewMatrix, &D_800E7980_viewMatrix);
    CompMatrix(&D_800AF180_aspectMatrix, &D_800E7980_viewMatrix, &D_800E7980_viewMatrix);
}

void Cutscene_CmdCopyVramFrame_8013820C(s32 cmd, Arg *args) {
    RECT r;
    Pos pos;
    u8 *prim;
    OtTagBuf *buf;
    OtTag *ot;
    s32 d;

    r = args->r;
    d = args->n;
    prim = (u8 *)D_800EC410_game.prim;
    D_800EC410_game.prim = prim;
    pos = *(Pos *)&r;
    r.x += (u16)r.w * d;
    SetDrawMove(prim, &r, pos.x, pos.y);
    buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    ot = &buf->ot[0xFFF];
    addPrim24(ot, prim);
    D_800EC410_game.prim = prim + sizeof(DR_MOVE);
}

void Cutscene_CmdDrawBoned_801382D4(CutCmdHead *cmd, s32 args) {
    s32 obj;

    obj = Cutscene_GetObject_80139950(cmd->unk3);
    D_8013C5C0_lastDrawCmd.handler = Cutscene_CmdDrawBoned_801382D4;
    D_8013C5C0_lastDrawCmd.args = args;
    Cutscene_SetBoneMatrices_801397B8((s16 *)args, (SetBoneMatricesArg1 *)obj, 0);
    D_8013C5C8_drawParams.uvOffset = 0;
    D_8013C5C8_drawParams.clutOffset = 0;
    D_8013C5C8_drawParams.emitFlags = EMIT_FLAG_NO_SUBDIV;
    D_8013C5C8_drawParams.unk6 = 0;
    Cutscene_DrawModel_8013BA20(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (BoundModel *)obj, (struct UnkBA20Arg3 *)&D_8013C5C8_drawParams);
}

void Cutscene_CmdSetBackColor_8013837C(s32 cmd, RoomColour *src) {
    D_800EC060_roomGrid.backColour = *src;
    SetBackColor(D_800EC060_roomGrid.backColour.r, D_800EC060_roomGrid.backColour.g, D_800EC060_roomGrid.backColour.b);
}

void Cutscene_CmdNop_801383C4(void) {

}

void Cutscene_CmdNop_801383CC(void) {

}

void Cutscene_CmdFadeTile_801383D4(s32 cmd, u8 *args) {
    u8 *p = (u8 *)D_800EC410_game.prim;
    addp(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, p);
    ((DR_TPAGE *)p)->code[0] = _get_mode(0, 0, getTPage(0, args[3], 0, 0));
    setlen(p, 4);
    // one 5-word packet: past its tag, the draw-mode word stands where the Tile's own tag would be
    p += sizeof(u32);
    ((Tile *)p)->w = 0x180;
    ((Tile *)p)->xy = 0;
    ((Tile *)p)->h = 0x100;
    ((Tile *)p)->r = args[0];
    ((Tile *)p)->g = args[1];
    ((Tile *)p)->b = args[2];
    ((Tile *)p)->code = 0x63;
    p += sizeof(Tile);
    D_800EC410_game.prim = p;
}

void Cutscene_CmdNop_8013847C(void) {

}

void Cutscene_CmdDrawObjectMatrix_80138484(CutCmdHead *cmd, MATRIX *args) {
    MATRIX mtx;
    StructInner **obj;

    obj = (StructInner **)Cutscene_GetObject_80139950(cmd->unk3);
    mtx = *args;
    D_8013C5C0_lastDrawCmd.handler = Cutscene_CmdDrawObjectMatrix_80138484;
    D_8013C5C0_lastDrawCmd.args = args;
    CompMatrix(&D_800E7980_viewMatrix, &mtx, &mtx);
    RoomModel_Project_8001610C((RoomModel *)obj, &mtx, (s32 *)&D_800E7DC0_projVerts);
    D_8013C5C8_drawParams.uvOffset = 0;
    D_8013C5C8_drawParams.clutOffset = 0;
    D_8013C5C8_drawParams.emitFlags = 0;
    D_8013C5C8_drawParams.unk6 = 0;

    if (Cutscene_GetObjectFlags_80139E64(cmd->unk3) & 1) {
        SetBackColor(0xFF, 0xFF, 0xFF);
        Cutscene_DrawModel_8013BA20(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[((*obj)->flagsHi & 0xF) * 4], &D_800E7DC0_projVerts, (BoundModel *)obj, (struct UnkBA20Arg3 *)&D_8013C5C8_drawParams);
        SetBackColor(D_800EC060_roomGrid.backColour.r, D_800EC060_roomGrid.backColour.g, D_800EC060_roomGrid.backColour.b);
    } else {
        Cutscene_DrawModel_8013BA20(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[((*obj)->flagsHi & 0xF) * 4], &D_800E7DC0_projVerts, (BoundModel *)obj, (struct UnkBA20Arg3 *)&D_8013C5C8_drawParams);
    }
}

void Cutscene_CmdDrawBonedMatrix_8013864C(CutCmdHead *cmd, void *args) {
    s32 obj;

    obj = Cutscene_GetObject_80139950(cmd->unk3);
    D_8013C5C0_lastDrawCmd.handler = Cutscene_CmdDrawBonedMatrix_8013864C;
    D_8013C5C0_lastDrawCmd.args = args;
    Cutscene_ComposeBoneMatrices_80139888(args, (SetBoneMatricesArg1 *)obj);
    D_8013C5C8_drawParams.uvOffset = 0;
    D_8013C5C8_drawParams.clutOffset = 0;
    D_8013C5C8_drawParams.emitFlags = EMIT_FLAG_NO_SUBDIV;
    D_8013C5C8_drawParams.unk6 = 0;
    Cutscene_DrawModel_8013BA20(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (BoundModel *)obj, (struct UnkBA20Arg3 *)&D_8013C5C8_drawParams);
}

void Cutscene_CmdGradientBg_801386F0(s32 cmd, u32 *args) {
    PolyG4 *p = (PolyG4 *)D_800EC410_game.prim;
    OtTagBuf *buf;
    OtTag *ot;

    p->x0 = 0;
    p->y0 = 0;
    p->x1 = 0x180;
    p->y1 = 0;
    p->x2 = 0;
    p->y2 = 0x100;
    p->x3 = 0x180;
    p->y3 = 0x100;
    p->c0 = args[0];
    p->c1 = args[1];
    p->c2 = args[2];
    p->c3 = args[3];
    setlen(p, 8);
    setcode(p, GPU_CODE_POLY_G4);
    buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    ot = &buf->ot[0xFFF];
    addpCmdGradientBg(ot, p);
    D_800EC410_game.prim += sizeof(PolyG4);
}

void Cutscene_CmdNop_801387A8(void) {

}

void Cutscene_CmdCopyVramRects_801387B0(s32 cmd, CmdCopyVramRectsArg *args) {
    u8 *prim = (u8 *)D_800EC410_game.prim;
    RECT r;
    s16 ofs;
    s32 f;

    if (D_8013C5A0_copyVramFrame != D_800EC410_game.frame) {
        D_8013C5A0_copyVramFrame = D_800EC410_game.frame;
        f = D_800EC410_game.bufIdx;
        D_8013C5B0_copyVramOt = (u8 *)&D_800EC410_game.db[f].ot[0xFFF];
    }

    if (args->frame.w != 0) {
        SetDrawMove(prim, &args->frame, 0x370, 0x40);
        addpCmdCopyVramRects(D_8013C5B0_copyVramOt, prim);
        D_8013C5B0_copyVramOt = prim;
        prim += sizeof(DR_MOVE);
    }

    ofs = args->frame.x - 0x370;
    r.x = args->r0.x - ofs;
    ofs = args->frame.y - 0x40;
    r.y = args->r0.y - ofs;
    r.w = args->r0.w;
    r.h = args->r0.h;
    SetDrawMove(prim, &r, args->u0, args->v0);
    addpCmdCopyVramRects(D_8013C5B0_copyVramOt, prim);
    D_8013C5B0_copyVramOt = prim;
    prim += sizeof(DR_MOVE);
    ofs = args->frame.x - 0x370;
    r.x = args->r1.x - ofs;
    ofs = args->frame.y - 0x40;
    r.y = args->r1.y - ofs;
    r.w = args->r1.w;
    r.h = args->r1.h;
    SetDrawMove(prim, &r, args->u1, args->v1);
    addpCmdCopyVramRects(D_8013C5B0_copyVramOt, prim);
    D_8013C5B0_copyVramOt = prim;
    prim += sizeof(DR_MOVE);
    D_800EC410_game.prim = prim;
}

void Cutscene_CmdNop_80138958(void) {

}

void Cutscene_CmdNop_80138960(void) {

}

void Cutscene_CmdNop_80138968(void) {

}

// Command 25 (D_8013C21C_cmdHandlers[25]): copies the packet's 3 halfwords into an unused SVECTOR; only when the in-game scene D_800F5B60_cutsceneReq+3 is 7 does it call Cutscene_DrawFixedQuad_80138A00.
void Cutscene_CmdDrawFixedQuad_80138970(s32 cmd, u16 *packet) {
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    u8 unused[0x40];
    SVECTOR vecCopy;
    SVECTOR vec;

    memset(&vec, 0, 8);
    vec.vx = packet[0];
    vec.vy = packet[1];
    vec.vz = packet[2];
    // vecCopy is never read, but the original performs this copy; needed for the byte match
    vecCopy = vec;

    if (D_800F5B63_cutsceneScene == 7) {
        Cutscene_DrawFixedQuad_80138A00();
    }
}

// Adds one fixed POLY_FT4 (screen 0xDC,0xAA-0x16C,0xCE, uv 0x40,0xC0-0xFF,0xEF, tpage 0x2C, clut 0x3830, grey 0x80) at ot[1]; only caller command 25 during in-game scene 7.
void Cutscene_DrawFixedQuad_80138A00(void) {
    POLY_FT4 *p = (POLY_FT4 *)D_800EC410_game.prim;

    setlen(p, 9);
    p->code = GPU_CODE_POLY_FT4;
    p->r0 = 0x80;
    p->g0 = 0x80;
    p->b0 = 0x80;
    p->x0 = 0xDC;
    p->y0 = 0xAA;
    p->x1 = 0x16C;
    p->y1 = 0xAA;
    p->x2 = 0xDC;
    p->y2 = 0xCE;
    p->x3 = 0x16C;
    p->y3 = 0xCE;
    p->u0 = 0x40;
    p->v0 = 0xC0;
    p->u1 = 0xFF;
    p->v1 = 0xC0;
    p->u2 = 0x40;
    p->v2 = 0xEF;
    p->u3 = 0xFF;
    p->v3 = 0xEF;
    p->tpage = 0x2C;
    p->clut = 0x3830;
    p->code = (p->code & ~1) | 2;
    {
        OtTagBuf *buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        OtTag *ot = &buf->ot[1];
        u32 t = getaddr24(ot);
        setaddr24(ot, PTOI(u32, p)<< 8);
        setaddr24(p, t);
    }

    D_800EC410_game.prim = p + 1;
}

void Cutscene_CmdSpawnEffect_80138AEC(s32 cmd, s16 *args) {
    s16 *p = args;

    switch (args[0]) {
    case 0:
        Effect_Spawn_80069918(args[1] + 4, ((args + 2)));
        break;
    case 1:
        Effect_Spawn_80069918(EFFECT_FLASH_WHITE, ((p + 2)));
        break;
    case 2:
        break;
    }
}

void Cutscene_CmdSetStp_80138B48(void) {
    u8 *prim = (u8 *)D_800EC410_game.prim;
    OtTagBuf *buf;
    OtTag *ot;

    SetDrawStp(prim, 1);
    buf = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    ot = &buf->ot[0xFFF];
    addPrim24(ot, prim);
    D_800EC410_game.prim = prim + sizeof(DR_STP);
}

void Cutscene_CmdOverlayFrontBuffer_80138BC0(void) {
    Game *g = &D_800EC410_game;
    u8 *p = (u8 *)g->prim;
    u8 *q;
    s32 y = g->db[g->bufIdx].disp.disp.y;

    setlen(p, 4);
    ((SPRT *)p)->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
    ((SPRT *)p)->x0 = 0x100;
    ((SPRT *)p)->y0 = 0;
    ((SPRT *)p)->w = 0x80;
    ((SPRT *)p)->h = 0x100;
    ((SPRT *)p)->u0 = 0;
    ((SPRT *)p)->v0 = 0;
    { OtBuf *bb = (OtBuf *)g->db[0].ot; u32 *ot = &bb[g->bufIdx].ot[0]; addPrim24(ot, p); }
    q = p + sizeof(SPRT); p = 0;
    setlen(q, 1);
    ((DR_TPAGE *)q)->code[0] = _get_mode(0, 1, getTPage(2, 0, 0x100, y));
    { OtBuf *bb = (OtBuf *)g->db[0].ot; u32 *ot = &bb[g->bufIdx].ot[0]; addPrim24(ot, q); }
    p = q + sizeof(DR_TPAGE); q = 0;
    setlen(p, 4);
    ((SPRT *)p)->code = (GPU_CODE_SPRT | GPU_CODE_SEMI_TRANS | GPU_CODE_SHADE_TEX);
    ((SPRT *)p)->x0 = 0;
    ((SPRT *)p)->y0 = 0;
    ((SPRT *)p)->w = 0x100;
    ((SPRT *)p)->h = 0x100;
    ((SPRT *)p)->u0 = 0;
    ((SPRT *)p)->v0 = 0;
    { OtBuf *bb = (OtBuf *)g->db[0].ot; u32 *ot = &bb[g->bufIdx].ot[0]; addPrim24(ot, p); }
    q = p + sizeof(SPRT); p = 0;
    setlen(q, 1);
    ((DR_TPAGE *)q)->code[0] = _get_mode(0, 1, getTPage(2, 0, 0, y));
    { OtBuf *bb = (OtBuf *)g->db[0].ot; u32 *ot = &bb[g->bufIdx].ot[0]; addPrim24(ot, q); }
    p = q + sizeof(DR_TPAGE); q = 0;
    g->prim = p;
}

void Cutscene_CmdNop_80138D58(void) {

}

void Cutscene_CmdJitterLine_80138D60(s32 cmd, s16 *args) {
    SVECTOR a;
    SVECTOR b;

    a.vx = args[0];
    a.vy = args[1];
    a.vz = args[2];
    b.vx = args[3];
    b.vy = args[4];
    b.vz = args[5];
    D_800AE9D0_rand1[0] = D_800AE9D0_rand1[0] * 5 + 1;
    Effect_DrawBolt_8006F2D4(&a, &b, (D_800AE9D0_rand1[0] >> 4) & 0xFF0);
}

// Command 31: command 2 (Cutscene_CmdDrawBonedScaled, recorded in D_8013C5C0_lastDrawCmd) with packet halfword 0 x 64 as the second draw parameter (D_8013C5C8_drawParams+2 -> scratchpad +0x3C4); bone data from packet +4.
void Cutscene_CmdDrawBonedScaledClut_80138DDC(CutCmdHead *cmd, u16 *packet) {
    u16 *bones;
    s32 obj;

    bones = packet + 2;
    obj = Cutscene_GetObject_80139950(cmd->unk3);
    D_8013C5C0_lastDrawCmd.handler = Cutscene_CmdDrawBonedScaled_80137FE4;
    D_8013C5C0_lastDrawCmd.args = bones;
    Cutscene_SetBoneMatrices_801397B8(bones, (SetBoneMatricesArg1 *)obj, 1);
    D_8013C5C8_drawParams.uvOffset = 0;
    D_8013C5C8_drawParams.clutOffset = *packet << 6;
    D_8013C5C8_drawParams.emitFlags = EMIT_FLAG_NO_SUBDIV;
    D_8013C5C8_drawParams.unk6 = 0;
    Cutscene_DrawModel_8013BA20(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (BoundModel *)obj, (struct UnkBA20Arg3 *)&D_8013C5C8_drawParams);
}

// Command 32: command 5 (bones without scale) with packet halfword 0 x 64 as the second draw parameter (D_8013C5C8_drawParams+2 -> scratchpad +0x3C4); records Cutscene_CmdDrawBonedScaled in D_8013C5C0_lastDrawCmd.
void Cutscene_CmdDrawBonedClut_80138E98(CutCmdHead *cmd, u16 *packet) {
    s32 obj;
    u16 *bones;
    s32 v;

    bones = &packet[2];
    obj = Cutscene_GetObject_80139950(cmd->unk3);
    D_8013C5C0_lastDrawCmd.handler = Cutscene_CmdDrawBonedScaled_80137FE4;
    D_8013C5C0_lastDrawCmd.args = bones;
    Cutscene_SetBoneMatrices_801397B8(bones, (SetBoneMatricesArg1 *)obj, 0);
    D_8013C5C8_drawParams.uvOffset = 0;
    v = packet[0];
    D_8013C5C8_drawParams.emitFlags = EMIT_FLAG_NO_SUBDIV;
    D_8013C5C8_drawParams.unk6 = 0;
    D_8013C5C8_drawParams.clutOffset = v << 6;
    Cutscene_DrawModel_8013BA20(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (BoundModel *)obj, (struct UnkBA20Arg3 *)&D_8013C5C8_drawParams);
}

// Command 33: command 16 (Cutscene_CmdDrawBonedMatrix, ready bone matrices) with packet halfword 0 x 64 as the second draw parameter (D_8013C5C8_drawParams+2 -> scratchpad +0x3C4).
void Cutscene_CmdDrawBonedMatrixClut_80138F54(CutCmdHead *cmd, u16 *packet) {
    s32 obj;
    void *bones;

    bones = packet + 2;
    obj = Cutscene_GetObject_80139950(cmd->unk3);
    D_8013C5C0_lastDrawCmd.handler = Cutscene_CmdDrawBonedMatrix_8013864C;
    D_8013C5C0_lastDrawCmd.args = bones;
    Cutscene_ComposeBoneMatrices_80139888(bones, (SetBoneMatricesArg1 *)obj);
    D_8013C5C8_drawParams.uvOffset = 0;
    D_8013C5C8_drawParams.clutOffset = *packet << 6;
    D_8013C5C8_drawParams.emitFlags = EMIT_FLAG_NO_SUBDIV;
    D_8013C5C8_drawParams.unk6 = 0;
    Cutscene_DrawModel_8013BA20(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, &D_800E7DC0_projVerts, (BoundModel *)obj, (struct UnkBA20Arg3 *)&D_8013C5C8_drawParams);
}

void Cutscene_CmdDrawObject_8013900C(CutCmdHead *cmd, s16 *args) {
    MATRIX mtx;
    StructInner **obj;

    obj = (StructInner **)Cutscene_GetObject_80139950(cmd->unk3);
    D_8013C5C0_lastDrawCmd.handler = Cutscene_CmdDrawObject_8013900C;
    D_8013C5C0_lastDrawCmd.args = args;
    Cutscene_BuildMatrix_801396E4((Unk801396E4 *)&mtx, args, 0);
    CompMatrix(&D_800E7980_viewMatrix, &mtx, &mtx);
    RoomModel_Project_8001610C((RoomModel *)obj, &mtx, (s32 *)&D_800E7DC0_projVerts);
    D_8013C5C8_drawParams.uvOffset = 0;
    D_8013C5C8_drawParams.clutOffset = 0;
    D_8013C5C8_drawParams.emitFlags = 0;
    D_8013C5C8_drawParams.unk6 = 0;

    if (Cutscene_GetObjectFlags_80139E64(cmd->unk3) & 1) {
        SetBackColor(0xFF, 0xFF, 0xFF);
        Cutscene_DrawModel_8013BA20(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[((*obj)->flagsHi & 0xF) * 4], &D_800E7DC0_projVerts, (BoundModel *)obj, (struct UnkBA20Arg3 *)&D_8013C5C8_drawParams);
        SetBackColor(D_800EC060_roomGrid.backColour.r, D_800EC060_roomGrid.backColour.g, D_800EC060_roomGrid.backColour.b);
    } else {
        Cutscene_DrawModel_8013BA20(&D_800EC410_game.db[D_800EC410_game.bufIdx].ot[((*obj)->flagsHi & 0xF) * 4], &D_800E7DC0_projVerts, (BoundModel *)obj, (struct UnkBA20Arg3 *)&D_8013C5C8_drawParams);
    }
}

void Cutscene_CmdDepthCueObject_801391A0(Arg0 *cmd, Arg1 *args) {
    Ent *ent;
    s32 *a;
    s32 *b;
    s32 i;
    s32 count;
    s32 d;

    ent = (Ent *)Cutscene_GetObject_80139950(cmd->object);
    count = ent->model->count;
    SetFarColor(args->r, args->g, args->b);
    a = ent->srcColours;
    b = ent->colours;
    d = args->p;

    for (i = 0; i < count; i++) {
        DpqColor(a++, d, b++);
    }
}

void Cutscene_CmdZoomScreen_80139244(s32 cmd, s32 *args) {
    RECT r2;
    RECT r;
    MATRIX m;
    Quad8 q;
    s32 scale;
    s32 i;
    PacketCursor p;
    Game *g;

    if (cmd) {
        scale = *args;
    } else {
        scale = *args;
    }

    r.x = 0;
    r.y = D_800EC410_game.db[D_800EC410_game.bufIdx].disp.disp.y;
    r.w = 0x180;
    r.h = 0x100;
    r2 = r;
    m.m[0][0] = scale;
    m.m[0][1] = 0;
    m.m[0][2] = 0;
    m.m[1][0] = 0;
    m.m[1][1] = scale;
    m.m[1][2] = 0;
    m.m[2][0] = 0;
    m.m[2][1] = 0;
    m.m[2][2] = scale;
    memset(m.t, 0, 0xC);
    q = D_8013C560_zoomCorners;
    MulMatrix0(&D_800AF180_aspectMatrix, &m, &m);

    for (i = 3; i >= 0; i--) {
        ApplyMatrixSV(&m, &q.a[i], &q.a[i]);
        q.a[i].vx += 0xC0;
        q.a[i].vy += 0x80;
    }

    g = &D_800EC410_game;
    p.ft4 = (POLY_FT4 *)g->prim;
    setlen(p.ft4, 9);
    p.ft4->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
    p.ft4->x0 = q.a[0].vx;
    p.ft4->y0 = q.a[0].vy;
    p.ft4->x1 = q.a[1].vx;
    p.ft4->y1 = q.a[1].vy;
    p.ft4->x2 = q.a[2].vx;
    p.ft4->y2 = q.a[2].vy;
    p.ft4->x3 = q.a[3].vx;
    p.ft4->y3 = q.a[3].vy;
    p.ft4->u0 = 0;
    p.ft4->v0 = 0x1E;
    p.ft4->u1 = 0xBF;
    p.ft4->v1 = 0x1E;
    p.ft4->u2 = 0;
    p.ft4->v2 = 0xE1;
    p.ft4->u3 = 0xBF;
    p.ft4->v3 = 0xE1;
    p.ft4->tpage = 0x10A;
#ifdef APE_NATIVE
    addpCmdZoomScreen(&g->db[g->bufIdx].ot[1], p.ft4);
#else
    g = (Game *)((u8 *)g - -(g->bufIdx * sizeof(OtBuf)));
    addpCmdZoomScreen(&g->db[0].ot[1], p.ft4);
#endif
    p.ft4++;

    for (i = 3; i >= 0; i--) {
        ApplyMatrixSV(&m, &q.b[i], &q.b[i]);
        q.b[i].vx += 0xC0;
        q.b[i].vy += 0x80;
    }

    setlen(p.ft4, 9);
    p.ft4->code = (GPU_CODE_POLY_FT4 | GPU_CODE_SHADE_TEX);
    p.ft4->x0 = q.b[0].vx;
    p.ft4->y0 = q.b[0].vy;
    p.ft4->x1 = q.b[1].vx;
    p.ft4->y1 = q.b[1].vy;
    p.ft4->x2 = q.b[2].vx;
    p.ft4->y2 = q.b[2].vy;
    p.ft4->x3 = q.b[3].vx;
    p.ft4->y3 = q.b[3].vy;
    p.ft4->u0 = 0;
    p.ft4->v0 = 0x1E;
    p.ft4->u1 = 0xBF;
    p.ft4->v1 = 0x1E;
    p.ft4->u2 = 0;
    p.ft4->v2 = 0xE1;
    p.ft4->u3 = 0xBF;
    p.ft4->v3 = 0xE1;
    p.ft4->tpage = 0x10D;
    addb((OtBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot, p.ft4);
    p.ft4++;
    setlen(p.ft4, 5);
    p.ft4->code = GPU_CODE_POLY_F4;
    p.ft4->r0 = 1;
    p.ft4->g0 = 1;
    p.ft4->b0 = 1;
    p.ft4->x0 = 0;
    p.ft4->y0 = 0;
    p.f4->x1 = 0x180;
    p.f4->y1 = 0;
    p.f4->x2 = 0;
    p.f4->y2 = 0x100;
    p.f4->x3 = 0x180;
    p.f4->y3 = 0x100;
    addb((OtBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot, p.ft4);
    D_800EC410_game.prim = (u8 *)p.ft4 + sizeof(POLY_F4);

    if (D_8013C5A4_zoomCapture != 0) {
        D_8013C5A4_zoomCapture = 0;
        SetDrawMove((u8 *)p.ft4 + sizeof(POLY_F4), &r2, 0x280, 0);
        addb((OtBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot, (u8 *)p.ft4 + sizeof(POLY_F4));
    }
}

// ---- Matrices -------------------------------------------------------------

void Cutscene_BuildMatrix_801396E4(Unk801396E4 *mtx, s16 *key, s32 mode) {
    Vec3i vec;

    if (mode == 1) {
        RotMatrixZYX(&key[6], mtx);
        vec.x = key[0];
        vec.y = key[1];
        vec.z = key[2];
        ScaleMatrix((MATRIX *)mtx, (VECTOR *)&vec);
        mtx->tx = key[3];
        mtx->ty = key[4];
        mtx->tz = key[5];
        return;
    }

    RotMatrixZYX(&key[3], mtx);
    mtx->tx = key[0];
    mtx->ty = key[1];
    mtx->tz = key[2];
}

// Empty; no caller.
void Unused_EmptyStub_801397A0(void) {

}

// Empty; no caller.
void Unused_EmptyStub_801397A8(void) {

}

// Empty; no caller.
void Unused_EmptyStub_801397B0(void) {

}

void Cutscene_SetBoneMatrices_801397B8(s16 *bones, SetBoneMatricesArg1 *obj, s32 hasScale) {
    s32 i;
    s32 n = hasScale * 3 + 6;

    for (i = 0; i < obj->model->boneCount; i++, bones += n) {
        Cutscene_BuildMatrix_801396E4((Unk801396E4 *)&D_800E9D40_boneMat1[i], bones, hasScale);
        CompMatrix(&D_800E7980_viewMatrix, (MATRIX *)&D_800E9D40_boneMat1[i], (MATRIX *)&D_800E9D40_boneMat1[i]);
    }

    Model_ProjectVerts_80016A80((SkinnedModel *)obj);
}

void Cutscene_ComposeBoneMatrices_80139888(Unk20 *bones, SetBoneMatricesArg1 *obj) {
    s32 i;

    for (i = 0; i < obj->model->boneCount; i++) {
        CompMatrix(&D_800E7980_viewMatrix, (MATRIX *)&bones[i], (MATRIX *)&D_800E9D40_boneMat1[i]);
    }

    Model_ProjectVerts_80016A80((SkinnedModel *)obj);
}
