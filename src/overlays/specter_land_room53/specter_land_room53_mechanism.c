// specter_land_room53_mechanism.c: Specter Land room 0x53's mechanisms (debris, the boss trigger, the step lift),
// 0x80140D60-0x80141830, Mechanism_DebrisInit_80140D60 .. Mechanism_Room53StepLiftUpdate_801416D8 in address order (7
// functions). One of the developers' original files, recovered from the link layout: it starts right after the data of
// the object before it (0x80140274-0x80140D60, specter_land_room53_boss.c's); it runs to the end of the overlay's code,
// where the data begins. None of its other function starts is 16-aligned, and every object
// starts 16-aligned here, so nothing inside can begin another object. Mechanism_DebrisInit is the same code as
// bns.0B9000's and bns.0A3000's Mechanism_DebrisInit. The file name is ours: no string in the overlay names a source file. One setting builds the
// whole file: GCC 2.8.1 -O2 -G0 -mhard-float with gas, pinned for each of its functions
// (tools/data/compiler_assignments.json).
#include "ctx.h"
#include "room53boss.h"
#include "inline_n.h"
#include "game.h"
#include "player.h"
#include "roomobj.h"
#include "ottag.h"
#include "libgpu.h"
#include "sound.h"
#include "debris.h"
#include "collision.h"
#include "effect.h"
#include "card.h"
#include "libgte.h"
#include "roommodel.h"
#include "zako.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
Room53BossDebris D_80141880_debris[16];

#define RND ((u16)(D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8)

typedef struct {
    s16 x;
    s16 y;
    s16 z;
    s16 w;
} Vec4s;

typedef struct Effect {
    s32 type;
    s32 x;
    s32 y;
    s32 z;
    s32 r;                              // trigger zone r (Room_CheckTriggerZones Zone.r): distance limit when checked with mode 0; 0x800 here
    s32 hx;                             // trigger zone hx (Zone.hx): half size x of box zones; type-0 zones (this one, 0x200) use it as the distance limit when checked with mode != 0
    s32 hy;                             // trigger zone hy (Zone.hy): half size y of box zones; unread for the type-0 zone set here
    s32 hz;                             // trigger zone hz (Zone.hz): half size z of box zones; unread for the type-0 zone set here
    s32 room;                           // destination room (0x56)
    s32 entrance;                       // entrance in the destination room (0)
} Effect;

// ---- Mechanisms -----------------------------------------------------------

s32 Mechanism_DebrisInit_80140D60(void) {
    s32 i;

    for (i = 15; i >= 0; i--) {
        D_80141880_debris[i].life = 0;
    }

    return 0;
}

void Mechanism_DebrisSpawn_80140D88(Vec4s *p, s32 n) {
    s32 i;
    s32 count;
    s16 groundY;
    u16 x;
    u16 y;
    u16 z;

    count = n;
    x = p->x;
    y = p->y;
    z = p->z;
    groundY = Ground_GetHeight_80043420(p->x, p->y, p->z);

    for (i = 15; i >= 0; i--) {
        if (D_80141880_debris[i].life == 0) {
            D_80141880_debris[i].life = (RND & 0x1F) + 0x28;
            D_80141880_debris[i].floor = groundY;
            D_80141880_debris[i].x = x + ((RND - 0x80) / 4);
            D_80141880_debris[i].y = y - ((RND - 0x80) / 4);
            D_80141880_debris[i].z = z + ((RND - 0x80) / 4);
            D_80141880_debris[i].vx = (RND - 0x80) / 8;
            D_80141880_debris[i].vy = -(RND & 0x1F) - 0x18;
            D_80141880_debris[i].vz = (RND - 0x80) / 8;

            if (--count == 0) {
                break;
            }
        }
    }
}

// The pool's init is 0x80140D60, a 10-instruction function that the segment dump keeps inside T_80140280 (no C file).
s32 Mechanism_DebrisUpdate_80140F78(void) {
    #ifdef APE_NATIVE
    DebrisScratch *sp = (DebrisScratch *)(uintptr_t)psx_scratchpad;
    #else
    DebrisScratch *sp = (DebrisScratch *)0x1F800000;
    #endif
    Room53BossDebris *p;
    DebrisPacket prim;
    u32 *ot;
    s32 i;
    s32 v;

    sp->base = D_800E7980_viewMatrix;
    v = 0x1C;
    sp->tri[0].v[0].vx = -v;
    sp->tri[0].v[0].vy = -v;
    sp->tri[0].v[0].vz = 0;
    sp->tri[0].v[1].vx = v;
    sp->tri[0].v[1].vy = -v;
    sp->tri[0].v[1].vz = 0;
    sp->tri[0].v[2].vx = 0;
    sp->tri[0].v[2].vy = v;
    sp->tri[0].v[2].vz = 0;
    sp->tri[1].v[0].vx = -v * 2;
    sp->tri[1].v[0].vy = -v * 2;
    sp->tri[1].v[0].vz = 0;
    sp->tri[1].v[1].vx = v * 2;
    sp->tri[1].v[1].vy = -v * 2;
    sp->tri[1].v[1].vz = 0;
    sp->tri[1].v[2].vx = 0;
    sp->tri[1].v[2].vy = v * 2;
    sp->tri[1].v[2].vz = 0;
    sp->tri[2].v[0].vx = -v / 3;
    sp->tri[2].v[0].vy = -v * 2;
    sp->tri[2].v[0].vz = 0;
    sp->tri[2].v[1].vx = v / 3;
    sp->tri[2].v[1].vy = -v * 2;
    sp->tri[2].v[1].vz = 0;
    sp->tri[2].v[2].vx = 0;
    sp->tri[2].v[2].vy = v * 3;
    sp->tri[2].v[2].vz = 0;
    sp->tri[3].v[0].vx = -v / 2;
    sp->tri[3].v[0].vy = -v / 2;
    sp->tri[3].v[0].vz = 0;
    sp->tri[3].v[1].vx = v / 2;
    sp->tri[3].v[1].vy = -v / 2;
    sp->tri[3].v[1].vz = 0;
    sp->tri[3].v[2].vx = 0;
    sp->tri[3].v[2].vy = v / 2;
    sp->tri[3].v[2].vz = 0;
    prim.polyG3 = (PolyG3Words *)D_800EC410_game.prim;
    ot = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;

    for (i = 15; i >= 0; i--) {
        p = &D_80141880_debris[i];
        if (p->life != 0) {
            p->life--;
            p->x += p->vx;
            p->y += p->vy;
            p->z += p->vz;
            p->vy += 4;

            if (p->y > p->floor) {
                p->y = p->floor;
                p->vy = -p->vy / 3;
                Effect_Spawn_80069918(EFFECT_PUFF_SMALL, p);

                if ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 3) == 0) {
                    Sound_PlaySE_800878D0(0x67);
                }

                if (p->vy >= -0xB) {
                    p->life = 0;
                    continue;
                }
            }

            sp->rot.vx = (p->life << 7) & 0xFFF;
            sp->rot.vy = (p->life << 7) & 0xFFF;
            sp->rot.vz = (p->life << 7) & 0xFFF;
            RotMatrixZYX(&sp->rot, &sp->m);
            sp->m.t[0] = p->x;
            sp->m.t[1] = p->y;
            sp->m.t[2] = p->z;
            CompMatrix(&sp->base, &sp->m, &sp->m);
            SetRotMatrix(&sp->m);
            SetTransMatrix(&sp->m);
            gte_ldv3c(&sp->tri[i & 3]);
            gte_rtpt();
            gte_stsxy3c(sp->sxy);
            gte_stszotz(&sp->otz);

            if ((u32)(sp->otz - 1) < 0xFFF) {
                setlen(prim.polyG3, 6);
                prim.polyG3->c0 = 0x323C8028;
                prim.polyG3->c1 = 0x1E4014;
                prim.polyG3->c2 = 0xA1C00;
                prim.polyG3->xy0 = sp->sxy[0];
                prim.polyG3->xy1 = sp->sxy[1];
                prim.polyG3->xy2 = sp->sxy[2];
                addPrim(&ot[sp->otz], prim.polyG3);
                prim.polyG3++;
                setDrawTPage(prim.tpage, 0, 1, getTPage(0, 1, 0, 0));
                addPrim(&ot[sp->otz], prim.polyG3);
                prim.polyG3 = (PolyG3Words *)(prim.tpage + 1);
            }
        }
    }

    D_800EC414_gamePrim = (u8 *)prim.polyG3;
    return 0;
}

// ---- Zako types 0x3A, 0x43 ------------------------------------------------

// Called from main's handler for types 0x3A and 0x43 (ZakoAI_Type3A_43) in rooms other than 0x51/0x52. Same C as the
// 0x8013D6B8 BreakBurst in bns.0A3000 and bns.0B9000; each calls its own overlay's debris spawner.
void ZakoAI_Type3A_43_BreakBurst_80141418(s16 x, s16 y, s16 z) {
    Vec4s pos;

    memset(&pos, 0, 8);
    pos.x = x;
    pos.y = y - 0x60;
    pos.z = z;
    Mechanism_DebrisSpawn_80140D88(&pos, 0x10);
    Effect_Spawn_80069918(EFFECT_FLASH_BLUE, &pos);
    Effect_SpawnGlow_8006EDD8((Bytes8 *)&pos, 5, 0x80, 0);
}

// ---- Mechanisms -----------------------------------------------------------

// Mechanism fields as Mechanism_BossTriggerInit_8014149C uses them:
//   state: loaded from unk8; a 5 becomes 2 unless Save_ProgressByte(3) is 5
s32 Mechanism_BossTriggerInit_8014149C(Mechanism *self) {
    s16 mode;

    self->state = self->unk8;
    self->unk6 = 0;
    mode = self->state;
    if (mode == BOSSTRIGGER_DONE) {
        if (Save_ProgressByte_8009648C(3) != mode) {
            self->state = BOSSTRIGGER_WAIT_NO_INTRO;
        }
    }

    return 0;
}

// State 3 calls Game_Transition(0x1F): Game_InGame turns exit reason 31 into game mode 0x1A with cutscene 8 (SFIN_D2). Nothing here sets state 4 (it comes from the entry's initial state unk8, or Mechanism_Signal 9 with value 3); once no cutscene is active it turns the first type-3 trigger zone into a type-0 zone at Spike's position that leads to room 0x56, entrance 0.
s32 Mechanism_BossTriggerUpdate_801414F8(Mechanism *self) {
    Effect *e;
    s32 i, n;
    Effect *list;

    switch (self->state) {
    case BOSSTRIGGER_WAIT:
        if (D_800EC2F8_playerFloorObj == self->roomObj) {
            self->state = BOSSTRIGGER_INTRO;
            Sound_SetBGMVolume_80086488(2, 0x28);
            Cutscene_Request_8009B890(9);
        }
        break;
    case BOSSTRIGGER_INTRO:
        if (Cutscene_IsActive_8009B880() == CUTSCENEREQ_NONE) {
            Sound_SetBGMVolume_80086488(0, 0);
            self->state = BOSSTRIGGER_FIGHT;
            SpecterLand_Room53Boss_Activate_8013FC74();
        }
        break;
    case BOSSTRIGGER_WAIT_NO_INTRO:
        if (D_800EC2F8_playerFloorObj == self->roomObj) {
            self->state = BOSSTRIGGER_FIGHT;
            SpecterLand_Room53Boss_Activate_8013FC74();
        }
        break;
    case BOSSTRIGGER_FIGHT:
        if (D_800E6A7E_zako0Status == 1) {
            self->state = BOSSTRIGGER_DONE;
            Player_SetMode_8007B3D4(PLAYER_MODE_LOCK_FREEZE);
            Game_Transition_8005D130(0x1F, D_800EC410_game.room, D_800EC410_game.entrance);
        }
        break;
    case BOSSTRIGGER_OPEN_EXIT:
        if (Cutscene_IsActive_8009B880() == CUTSCENEREQ_NONE) {
            self->state = BOSSTRIGGER_DONE;
            Sound_SetBGMVolume_80086488(0, 0);
            Player_SetMode_8007B3D4(PLAYER_MODE_LOCK_FREEZE);
            n = D_800EC410_game.triggerZoneCount;
            list = (Effect *)D_800EC410_game.triggerZones;

            for (i = 0; i < n; i++) {
                e = &list[i];
                if (e->type == 3) {
                    e->type = 0;
                    e->x = D_800EC2A0_player.posX;
                    e->y = D_800EC2A0_player.posY;
                    e->z = D_800EC2A0_player.posZ;
                    e->r = 0x800;
                    e->hx = 0x200;
                    e->hy = 0x200;
                    e->hz = 0x200;
                    e->room = 0x56;
                    e->entrance = 0;
                    break;
                }
            }
        }
        break;
    case BOSSTRIGGER_DONE:
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_Room53StepLiftUpdate_801416D8 uses them:
//   unk6 (riderLatch): set 1 when a run starts; a run starts only while 0; cleared whenever Spike is not standing on it (state 0); at the end of a run = whether he stands on it
//   unkE (stopStep): the run ends (flags mode 1, state 0, SE 0x9C) when RoomObj.unk32 reaches stopStep * 2 + 1
//   unk10 (seStep1): SE 0x9C also plays when RoomObj.unk32 equals seStep1 * 2 + 1 (state 3)
//   unk12 (seStep2): second step that plays SE 0x9C (see seStep1)
s32 Mechanism_Room53StepLiftUpdate_801416D8(Mechanism *self) {
    RoomObj *obj;
    s16 state;
    s16 idx;
    s16 frame;

    idx = self->roomObj;
    state = self->state;
    obj = D_800EC410_game.roomObjs + idx;

    switch (state) {
    case ROOM53STEPLIFT_WAIT:
        if (D_800EC2F8_playerFloorObj == idx) {
            if (self->unk6 == 0) {
                obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_RUN;
                self->unk6 = 1;
                self->state = ROOM53STEPLIFT_RUN;
                Sound_PlaySEAt_80087AF8(0x9C, (Vec3u *)obj);
            }
        } else {
            self->unk6 = 0;
        }
        break;
    case ROOM53STEPLIFT_RUN:
        frame = obj->unk32;
        if ((frame == (self->unk10 * 2) + 1) || (frame == (self->unk12 * 2) + 1)) {
            Sound_PlaySEAt_80087AF8(0x9C, (Vec3u *)obj);
        }

        if (obj->unk32 >= (self->unkE * 2) + 1) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            self->state = ROOM53STEPLIFT_WAIT;
            Sound_PlaySEAt_80087AF8(0x9C, (Vec3u *)obj);
            self->unk6 = (D_800EC2F8_playerFloorObj == self->roomObj);
        }
        break;
    }

    return 0;
}
