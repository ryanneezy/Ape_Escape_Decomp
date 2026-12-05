// zako_debug.c: the minor enemies' debug tools: kill every enemy that has a collider, set every enemy's life (the ZAKO
// menu's callback), the ZAKO debug menu (D_800AF670_zakoMenuItems) and its area display (search and territory circles,
// view cones, paths) with a box marker, 0x80058720-0x800592F4, Zako_KillAllWithCollider .. Zako_DebugDrawBox in address
// order. One of the developers' original files, recovered from the link layout: nop padding closes its text (2 words
// before 0x80059300), and its rodata starts on a 16-byte boundary after 8 zero bytes, a gap one object never leaves
// between its own items (GCC aligns strings and tables to 4 or 8 bytes): first the ZAKO menu labels (0x800A52F0, the
// strings of D_800AF670_zakoMenuItems, whose data also starts on a 16-byte boundary after 8 zero bytes), then
// Zako_DebugDrawAreas' own strings (D_800A53D8_strFmtBracketD ..). Retail pads no start: Zako_KillAllWithCollider
// begins on a 16-byte boundary right after zako_util.c's Zako_FacePathPoint_8005868C. The prototype's link layout
// shows the edge: there 1 nop word pads its copy of Zako_FacePathPoint to its copy of Zako_KillAllWithCollider, the
// padding to a 16-byte object start that marks every padded edge in retail; the two functions are next to each other in
// both builds. One setting builds the whole file: GCC 2.8.1 -O2 -G0
// -mhard-float (the loop-invariant hoisting pin, which Zako_DebugDrawAreas needs) with GNU as
// (tools/data/compiler_assignments.json).
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_D_800E78A4_zakoMask
#include "ctx.h"
#include "zako.h"
#include "game.h"
#include "debug.h"
#include "libgte.h"
#include "roommodel.h"
#include "camera.h"

// Declared as `u8 D_800E78A4_zakoMask[]` (zako.h declares `u8 D_800E78A4_zakoMask`): the shipped code in this file
// needs it.
extern u8 D_800E78A4_zakoMask[];

// A LINE_F2 packet.
typedef struct {
    u32 addr : 24;
    u32 len : 8;
    u32 code;
    s32 xy0;
    s32 xy1;
} Line;

// A POLY_F4 packet.
typedef struct {
    OtTag tag;
    u32 c0;
    u32 xy0;
    u32 xy1;
    u32 xy2;
    u32 xy3;
} PolyF4;

// ---- Debug commands ------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern DebugMenuItem *D_800B0184_debugMenuZakoValue; // the ZAKO row's value in D_800B00EC_debugMenuMain
char D_800A53D8_strFmtBracketD[] = "[%d]";
char D_800A53E0_strO[] = "o";
char D_800A53E4_strDash[] = "-";
char D_800A53E8_strFmtD[] = "%d";

// Data other files use too (declared in their headers), defined in the file that owns it.
DebugMenuItem D_800AF670_zakoMenuItems[17] = {
    { DEBUG_ITEM_VALUE, 0, (u8 *)"Mask        :", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"AreaDisp    :", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_LABEL, 0, (u8 *)"~~~~~~", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"Walk  spd   :", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"Chase spd   :", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"Search len  :", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"Homing      :", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"Life        :", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"Size(1/10)  :", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"time        :", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"Weight   5+ :", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_LABEL, 0, (u8 *)"~~~~~~", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"dwn,hbk,jmp :", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"value 1 (+v):", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"value 2 (-v):", 0, 0, 0, 0, 0, 0, 0 },
    { DEBUG_ITEM_VALUE, 0, (u8 *)"value 3(act):", 0, 0, 0, 0, 0, 0, 0 }, { 0 },
};


// No callers: when enable != 0 kills (Zako_Kill(o, 0)) every active slot with flags.hasColl (bit 14)
s32 Zako_KillAllWithCollider_80058720(s32 enable) {
    s32 i;
    u32 flags;

    if (enable == 0) {
        return 0;
    }

    for (i = 0; i < D_800E7890_zakoCtl.count; i++) {
        flags = D_800E6A20_zako[i].flags.w;
        if (((flags >> 4) & 1) && ((flags >> 14) & 1)) {
            Zako_Kill_80051EB8(&D_800E6A20_zako[i], 0);
        }
    }

    return 0;
}

s32 Zako_DebugSetLife_800587BC(s32 life) {
    s32 i;

    if (life == 0) {
        return 0;
    }

    for (i = 0; i < D_800E7890_zakoCtl.count; i++) {
        D_800E6A20_zako[i].life = life;
    }

    return 0;
}

// ---- ZAKO debug menu and area display ------------------------------------

void Zako_InitDebugMenu_8005880C(void) {
    DebugMenuItem *p;
    u8 *t;

    p = D_800AF670_zakoMenuItems;
    t = D_800E78A4_zakoMask;
    D_800B0184_debugMenuZakoValue = p;
    DebugMenu_BindToggle_8007D29C((DebugMenuItem *)(p++), &t[0], DEBUG_VALUE_S8);
    DebugMenu_BindValue_8007D240((DebugMenuItem *)(p++), &t[1], DEBUG_VALUE_S8);
    p++;
    DebugMenu_BindValue_8007D240((DebugMenuItem *)(p++), &t[2], DEBUG_VALUE_S8);
    DebugMenu_BindValue_8007D240((DebugMenuItem *)(p++), &t[3], DEBUG_VALUE_S8);
    DebugMenu_BindValue_8007D240((DebugMenuItem *)(p++), &t[7], DEBUG_VALUE_S8);
    DebugMenu_BindValue_8007D240((DebugMenuItem *)(p++), &t[13], DEBUG_VALUE_S8);
    DebugMenu_BindValue_8007D240((DebugMenuItem *)p, &t[4], DEBUG_VALUE_S8);
    DebugMenu_SetCallback_8007D2FC((DebugMenuItem *)(p++), Zako_DebugSetLife_800587BC);
    DebugMenu_BindValue_8007D240((DebugMenuItem *)(p++), &t[10], DEBUG_VALUE_S8);
    DebugMenu_BindValue_8007D240((DebugMenuItem *)(p++), &t[12], DEBUG_VALUE_U8);
    DebugMenu_BindValue_8007D240((DebugMenuItem *)(p++), &t[11], DEBUG_VALUE_S8);
    p++;
    DebugMenu_BindValue_8007D240((DebugMenuItem *)(p++), &t[5], DEBUG_VALUE_S8);
    DebugMenu_BindValue_8007D240((DebugMenuItem *)(p++), &t[6], DEBUG_VALUE_S8);
    DebugMenu_BindValue_8007D240((DebugMenuItem *)(p++), &t[8], DEBUG_VALUE_S8);
    DebugMenu_BindValue_8007D240((DebugMenuItem *)p, &t[9], DEBUG_VALUE_S8);
}

void Zako_DebugDrawAreas_80058974(void) {
    SVECTOR pt0;
    SVECTOR pt1;
    s32 xy0[1];
    s32 flag;
    s32 xy1[1];
    s32 i;
    ZakoSpawn *e;
    ZakoSpawn *ent;
    s32 y;
    Line *p;
    OtTagBuf *b;
    Zako *m;
    s16 a;
    s16 bb;
    s16 c;
    s16 r;
    s16 ang;
    s32 k;
    s32 t;
    u32 col;
    s32 z;
    SVECTOR *pts;

    if (D_800E7890_zakoCtl.areaDisp == 0) {
        return;
    }

    ent = D_800E7890_zakoCtl.spawns;

    for (i = 0; i < D_800E7890_zakoCtl.spawnCount; i++) {
        y = i * 10 + 100;
        e = &ent[i];
        DebugText_SetPos_8008C4A0(0x10, y);
        DebugText_PrintfForced_8008CCDC((u8 *)D_800A53D8_strFmtBracketD, i);
        DebugText_SetPos_8008C4A0(0x3C, y);

        if (e->spawned == 1) {
            DebugText_PrintfForced_8008CCDC((u8 *)D_800A53E0_strO);
        } else {
            DebugText_PrintfForced_8008CCDC((u8 *)D_800A53E4_strDash);
        }

        DebugText_SetPos_8008C4A0(0x4C, y);
        DebugText_PrintfForced_8008CCDC((u8 *)D_800A53E8_strFmtD, e->spawnCount);
        DebugText_SetPos_8008C4A0(0x64, y);
        DebugText_PrintfForced_8008CCDC((u8 *)D_800A53E8_strFmtD, e->spawnRadius);
        // t and k are overwritten unread; the copies of i are needed for the byte match
        t = i; k = i;
    }

    SetRotMatrix(&D_800E7980_viewMatrix);
    SetTransMatrix(&D_800E7980_viewMatrix);
    p = (Line *)D_800EC410_game.prim;
    b = (OtTagBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    for (i = 0; i < D_800E7890_zakoCtl.count; i++) {
        m = &D_800E6A20_zako[i];
        if (!((m->flags.w >> 4) & 1)) {
            continue;
        }

        a = m->homeX;
        bb = m->homeY;
        c = m->homeZ;

        if (D_800E7890_zakoCtl.areaDisp == 1) {
            col = 0x5028F0;
            r = m->searchRadius;
        } else {
            r = m->areaRadius;
            col = 0x50F028;
        }

        ang = 0;
        pt0.vx = a + r;
        pt0.vy = bb;
        pt0.vz = c;

        for (k = 0; k < 19; k++) {
            ang = (ang + 0xE3) % 0x1000;
            pt1.vx = a + rcos(ang) * r / 4096;
            pt1.vy = bb;
            pt1.vz = c + rsin(ang) * r / 4096;
            z = (RotTransPers(&pt0, xy0, &flag, &flag) + RotTransPers(&pt1, xy1, &flag, &flag)) / 2;
            if (z > 0 && z < 0x1000) {
                p->len = 3;
                p->code = col | 0x41000000;
                p->xy0 = xy0[0];
                p->xy1 = xy1[0];
                p->addr = b->ot[1].addr;
                b->ot[1].addr = PTOI(u32, p);
                p++;
                pt0.vx = pt1.vx;
                pt0.vy = pt1.vy;
                pt0.vz = pt1.vz;
            }
        }

        pt0.vx = m->posX;
        pt0.vy = m->posY;
        pt0.vz = m->posZ;
        t = m->viewAngle / 2 - 0x1000;
        ang = (m->heading - t) % 0x1000;

        for (k = 0; k < 2; k++) {
            pt1.vx = pt0.vx + rcos(ang) * r / 8192;
            pt1.vy = pt0.vy;
            pt1.vz = pt0.vz + rsin(ang) * r / 8192;
            z = (RotTransPers(&pt0, xy0, &flag, &flag) + RotTransPers(&pt1, xy1, &flag, &flag)) / 2;
            if (z > 0 && z < 0x1000) {
                p->len = 3;
                p->code = 0x4150E6F0;
                p->xy0 = xy0[0];
                p->xy1 = xy1[0];
                p->addr = b->ot[1].addr;
                b->ot[1].addr = PTOI(u32, p);
                p++;
                ang = (ang + (0x1000 + D_800E6A20_zako[i].viewAngle)) % 0x1000;
            }
        }

        if (m->pathLen == 0) {
            continue;
        }

        {
        s32 first;
        pts = (SVECTOR *)m->path;
        pt0.vx = pts[0].vx;
        pt0.vy = pts[0].vy;
        pt0.vz = pts[0].vz;
        RotTransPers(&pt0, xy0, &flag, &flag);
        first = xy0[0];

        for (k = 1; k < D_800E6A20_zako[i].pathLen; k++) {
            pt1.vx = pts[k].vx;
            pt1.vy = pts[k].vy;
            pt1.vz = pts[k].vz;
            z = RotTransPers(&pt1, xy1, &flag, &flag);
            if (z > 0 && z < 0x1000) {
                p->len = 3;
                p->code = 0x41F09E5A;
                p->xy0 = xy0[0];
                p->xy1 = xy1[0];
                p->addr = b->ot[1].addr;
                *(s32 *)PTOI(s32, xy0) = xy1[0];
                b->ot[1].addr = PTOI(u32, p);
                p++;
                pt0 = pt1;
            }
        }

        p->len = 3;
        p->code = 0x41A0502D;
        p->xy0 = xy0[0];
        p->xy1 = first;
        p->addr = b->ot[1].addr;
        b->ot[1].addr = PTOI(u32, p);
        p++;
        }
    }

    D_800EC410_game.prim = p;
}

// Debug draw (callers gate it on ZAKO debug 'AreaDisp' D_800E78A5_zakoAreaDisp >= 2): flat red POLY_F4 (code 0x29: the semi-transparency bit 0x02 is clear), 2*w wide and h tall standing on pos, oriented by D_800EC3F0_cameraRot and the view matrix
void Zako_DebugDrawBox_800590EC(VECTOR *pos, s32 w, s32 h) {
    SVECTOR v[4];
    u32 sxy[4];
    MATRIX m;
    s32 otz;
    PolyF4 *p;
    OtTag *ot;
    s32 idx;

    m = D_800EC3F0_cameraRot;
    v[0].vx = -w;
    v[0].vy = -h;
    v[0].vz = 0;
    v[1].vx = w;
    v[1].vy = -h;
    v[1].vz = 0;
    v[2].vx = -w;
    v[2].vy = 0;
    v[2].vz = 0;
    v[3].vx = w;
    v[3].vy = 0;
    v[3].vz = 0;
    m.t[0] = pos->vx;
    m.t[1] = pos->vy;
    m.t[2] = pos->vz;
    CompMatrix(&D_800E7980_viewMatrix, &m, &m);
    SetRotMatrix(&m);
    SetTransMatrix(&m);
    gte_ldv3c(v);
    gte_rtpt();
    gte_stsxy3c(sxy);
    gte_stszotz(&otz);
    gte_ldv0(&v[3]);
    gte_rtps();
    gte_stsxy(&sxy[3]);

    if ((u32)(otz - 1) < 0xFFF) {
        p = (PolyF4 *)D_800EC410_game.prim;
        idx = D_800EC410_game.bufIdx;
        p->tag.len = 5;
        p->c0 = 0x290000FF;
        p->xy0 = sxy[0];
        p->xy1 = sxy[1];
        p->xy2 = sxy[2];
        p->xy3 = sxy[3];
        ot = (OtTag *)D_800EC410_game.db[idx].ot;
        p->tag.addr = ot[otz].addr;
        ot[otz].addr = PTOI(u32, p);
        p++;
        D_800EC410_game.prim = p;
    }
}
