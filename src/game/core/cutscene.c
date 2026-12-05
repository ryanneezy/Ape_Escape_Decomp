// cutscene.c: the in-stage cutscene request (its state, the room data pointers, loading the cutscene overlay
// into the overlay slot behind the letterbox bars, then handing control back), 0x8009B880-0x8009BB6C,
// Cutscene_IsActive .. Cutscene_DrawBars in address order. One of the developers' original files, recovered
// from the link layout: nop padding closes the text on both sides (3 words after Vehicle_UpdateRemount, 1
// before Snd_Tick at 0x8009BB70); no data of its own. The file name is ours, from the
// Cutscene_ prefix; no string names it.
#include "ctx.h"
#include "game.h"
#include "cd.h"
#include "libcd.h"
#include "tag24.h"
#include "libgpu.h"
#include "player.h"
#include "hud.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern s32 D_800F5B6C_cutsceneRoomData49;
extern s32 D_800F5B70_cutsceneRoomData50;

// Data other files use too (declared in their headers), defined in the file that owns it.
CutsceneReq D_800F5B60_cutsceneReq;

// The parameter of a queued data read (command 0x20).
typedef struct {
    CdlLOC pos;                         // the CdlSetloc parameter
    u32 dest;                           // read destination
    u32 sectors;                        // sectors to read
} CdReadRequest;

// A TILE primitive.
typedef struct {
    u8 tag[3], len;
    u8 r, g, b, code;
    u32 xy;
    u32 wh;
} TilePrim;

// The draw-mode primitive is libgpu.h's DR_TPAGE.

extern void func_801372A8(s32 arg0);

static inline void addp(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

s32 Cutscene_IsActive_8009B880(void) {
    return D_800F5B60_cutsceneReq.state;
}

// Requests in-stage cutscene `scene`: D_800F5B60_cutsceneReq.state = CUTSCENEREQ_PLAY, .scene = scene. Callers
// pass cutscene ids: stage mechanisms in the bns overlays (ids 0-9, 0xB, 0xC) and the cutscene viewer's selected entry.
void Cutscene_Request_8009B890(u8 scene) {
    D_800F5B60_cutsceneReq.state = CUTSCENEREQ_PLAY;
    D_800F5B60_cutsceneReq.scene = scene;
}

void Cutscene_SetRoomData_8009B8A8(s32 data) {
    *(s32 *)&D_800F5B60_cutsceneReq = 0;
    D_800F5B60_cutsceneReq.objects = (void *)data;
    D_800F5B60_cutsceneReq.text = 0;
    D_800F5B60_cutsceneReq.text50 = 0;
}

// Room_Enter: stores the room file's chunk-49 pointer in D_800F5B6C_cutsceneRoomData49 (D_800F5B60_cutsceneReq +0xC), which the cutscene overlay (bns.000000) passes to Cutscene_LoadText_8013A910.
void Cutscene_SetRoomData49_8009B8C4(s32 data) {
    D_800F5B6C_cutsceneRoomData49 = data;
}

// Room_Enter: stores the room file's chunk-50 pointer in D_800F5B70_cutsceneRoomData50 (D_800F5B60_cutsceneReq +0x10); the cutscene overlay copies it to +0xC for scenes 1, 3 and 8.
void Cutscene_SetRoomData50_8009B8D0(s32 data) {
    D_800F5B70_cutsceneRoomData50 = data;
}

void Cutscene_UpdateInGame_8009B8DC(void) {
    CdReadRequest req;
    CdlFILE pos;
    s32 state;
    s32 h;
    s32 h2;

    state = D_800F5B60_cutsceneReq.state;
    switch (state) {
    case CUTSCENEREQ_NONE:
        break;
    case CUTSCENEREQ_PLAY:
        D_800F4E90_hudPanelFlags = 0;

        if (D_800F5B60_cutsceneReq.loading == 0) {
            Player_SetMode_8007B3D4(PLAYER_MODE_LOCK_FREEZE);

            if (D_800E3950_cd.state == CD_STATE_IDLE) {
                Cd_FilePos_80012C0C(&pos, 0x180);
                req.pos = pos.pos;
                req.dest = 0x80136000;
                req.sectors = pos.size >> 11;
                Cd_Queue_80012360(CdlSetmode, &D_800E3950_cd.mode, D_800E3950_cd.result, 0);
                Cd_Queue_80012360(CdlSetloc, &req, D_800E3950_cd.result, 0);
                Cd_Queue_80012360(CD_QUEUE_READ, &req, D_800E3950_cd.result, &D_800F5B60_cutsceneReq.loaded);
                D_800F5B60_cutsceneReq.loading = state;
                D_800F5B60_cutsceneReq.barShade = 0;
            }
        } else {
            h = D_800F5B60_cutsceneReq.barShade;
            if (h < 0xF0) {
                h += 0x10;
                D_800F5B60_cutsceneReq.barShade = h;
            }

            Cutscene_DrawBars_8009BAA8(0x1E, 0x1E, D_800F5B60_cutsceneReq.barShade);

            if (D_800F5B60_cutsceneReq.loaded != 0) {
                func_801372A8(D_800F5B60_cutsceneReq.scene);
                D_800F5B60_cutsceneReq.state = CUTSCENEREQ_BARS_OUT;
                D_800F5B60_cutsceneReq.barShade = 0xF0;
                Cutscene_DrawBars_8009BAA8(0x1E, 0x1E, 0xF0);
            }
        }
        break;
    case CUTSCENEREQ_BARS_OUT:
        h2 = D_800F5B60_cutsceneReq.barShade;
        if (h2 > 0) {
            h2 -= 0x10;
            D_800F5B60_cutsceneReq.barShade = h2;
            Cutscene_DrawBars_8009BAA8(0x1E, 0x1E, (s16)h2);
        } else {
            *(s32 *) &D_800F5B60_cutsceneReq = 0;
            D_800F4E90_hudPanelFlags = (HUD_HINTS | HUD_COOKIES | HUD_GADGETS);
            Player_SetMode_8007B3D4(PLAYER_MODE_NORMAL);
        }
        break;
    }
}

void Cutscene_DrawBars_8009BAA8(s32 a, s32 b, s32 c) {
    u8 *p;
    u32 *ot;
    u32 col;

    p = (u8 *)D_800EC410_game.prim;
    col = (c << 16) | (c << 8) | c;
    ot = D_800EC410_game.ot;

    *(u32 *)&((TilePrim *)p)->r = col;
    ((TilePrim *)p)->len = 3;
    ((TilePrim *)p)->code = (GPU_CODE_TILE | GPU_CODE_SEMI_TRANS);
    ((TilePrim *)p)->xy = 0;
    ((TilePrim *)p)->wh = (a << 16) | 0x180;
    addp(ot, p);
    p += sizeof(TilePrim);
    *(u32 *)&((TilePrim *)p)->r = col;
    ((TilePrim *)p)->len = 3;
    ((TilePrim *)p)->code = (GPU_CODE_TILE | GPU_CODE_SEMI_TRANS);
    ((TilePrim *)p)->xy = (0x100 - b) << 16;
    ((TilePrim *)p)->wh = (b << 16) | 0x180;
    addp(ot, p);
    p += sizeof(TilePrim);
    setDrawTPage(p, 0, 1, getTPage(0, 2, 0, 0));
    addp(ot, p);
    p += sizeof(DR_TPAGE);
    D_800EC410_game.prim = p;
}
