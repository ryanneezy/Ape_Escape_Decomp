// specter_land_room46_mechanism.c: Specter Land room 0x46's mechanisms (the boss gate), 0x8013D000-0x8013D3EC,
// Mechanism_BossGateInit_8013D000 .. Mechanism_ZoneModelSwapUpdate_8013D2A0 in address order (3 functions). One of
// the developers' original files, recovered from the link layout: it opens the overlay, at its load address; its
// object's data (0x8013D3EC-0x8013D440) follows, and this linker puts each object's data right behind its code, so
// the data closes the object. Every object starts 16-aligned here, so only 1 of its function
// starts could begin an object unseen (16-aligned, no padding before it); it shows nothing either way, so it is one
// file as far as the layout shows. The file name is ours: no string in the overlay names a source file. One setting
// builds the whole file: GCC 2.8.1 -O2 -G0 with gas.
#include "ctx.h"
#include "roommodel.h"
#include "game.h"
#include "roomobj.h"
#include "player.h"
#include "sound.h"
#include "room46boss.h"
#include "zako.h"

s32 Mechanism_BossGateInit_8013D000(Mechanism *e) {
    RoomObj *obj;
    s16 model;

    e->unk6 = 0;
    e->state = e->unk8;
    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
    model = e->unkC;
    if (model >= 0) {
        D_800B4E24_roomModels[model].areaMask = 0;
    }

    return 0;
}

// Shows its object and plays cutscene 7 when Spike reaches x >= -0x1BF, then starts the boss when the cutscene ends (state 2 does the same without the cutscene); hides the object, calls Sound_StopAndUnload(2) and plays cutscene 8 when the boss sets D_800E6A7E_zako0Status = 1 (end of its death sequence).
s32 Mechanism_BossGateUpdate_8013D06C(Mechanism *e) {
    RoomObj *obj;

    switch (e->state) {
    case BOSSGATE_WAIT:
        if (D_800EC2C4_playerPosX >= -0x1BF) {
            e->state = BOSSGATE_INTRO;
            e->unk6 = 0;
            obj = &D_800EC410_game.roomObjs[e->roomObj];
            obj->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;

            if (e->unkC >= 0) {
                D_800B4E24_roomModels[e->unkC].areaMask = 0xFFFF;
            }

            Sound_SetBGMVolume_80086488(2, 0x28);
            Cutscene_Request_8009B890(7);
        }
        break;
    case BOSSGATE_INTRO:
        if (Cutscene_IsActive_8009B880() == CUTSCENEREQ_NONE) {
            Sound_SetBGMVolume_80086488(0, 0);
            e->state = BOSSGATE_FIGHT;
            SpecterLand_Room46Boss_StartFight_8013EEB8();
        }
        break;
    case BOSSGATE_WAIT_NO_INTRO:
        if (D_800EC2C4_playerPosX >= -0x1BF) {
            e->state = BOSSGATE_FIGHT;
            obj = &D_800EC410_game.roomObjs[e->roomObj];
            obj->flags &= ~ROOMOBJ_FLAG_NO_COLLISION;

            if (e->unkC >= 0) {
                D_800B4E24_roomModels[e->unkC].areaMask = 0xFFFF;
            }

            SpecterLand_Room46Boss_StartFight_8013EEB8();
        }
        break;
    case BOSSGATE_FIGHT:
        if (D_800E6A7E_zako0Status == 1) {
            e->state = BOSSGATE_OUTRO;
            obj = &D_800EC410_game.roomObjs[e->roomObj];
            obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;

            if (e->unkC >= 0) {
                D_800B4E24_roomModels[e->unkC].areaMask = 0;
            }

            Sound_StopAndUnload_800870A8(SOUND_UNLOAD_NONE);
            Cutscene_Request_8009B890(8);
        }
        break;
    case BOSSGATE_OUTRO:
        if (Cutscene_IsActive_8009B880() == CUTSCENEREQ_NONE) {
            e->state = BOSSGATE_DONE;
        }
        break;
    case BOSSGATE_DONE:
        break;
    }

    return 0;
}

// Mechanism fields as Mechanism_ZoneModelSwapUpdate_8013D2A0 uses them:
//   unkC (model): room model swapped (D_800B4E24_roomModels index)
//   unkE (mesh1): mesh bound in state 1 (Spike inside the box)
//   unk10 (mesh0): mesh bound in state 0 (Spike left the box)
s32 Mechanism_ZoneModelSwapUpdate_8013D2A0(Mechanism *self) {
    s16 state;
    s32 x;
    s32 y;
    s32 z;

    state = self->state;
    switch (state) {
    case ZONEMODELSWAP_OUTSIDE:
        x = D_800EC2A0_player.posX - 0x620;
        if (x < 0) {
            x = -x;
        }

        if (x < 0x3A0) {
            y = D_800EC2A0_player.posY + 0xA00;
            if (y < 0) {
                y = -y;
            }

            if (y < 0x100) {
                z = D_800EC2A0_player.posZ + 0xDC0;
                if (z < 0) {
                    z = -z;
                }

                if (z < 0x1C0) {
                    self->state = ZONEMODELSWAP_INSIDE;
                    RoomModel_BindFromTable_80015CE8((RoomModel *)((*(u8 **)&D_800B4E24_roomModels) + (self->unkC * ROOMMODEL_STRIDE)), self->unkE);
                }
            }
        }
        break;
    case ZONEMODELSWAP_INSIDE:
        x = D_800EC2A0_player.posX - 0x620;
        if (x < 0) {
            x = -x;
        }

        if (x < 0x3A0) {
            y = D_800EC2A0_player.posY + 0xA00;
            if (y < 0) {
                y = -y;
            }

            if (y < 0x100) {
                z = D_800EC2A0_player.posZ + 0xDC0;
                if (z < 0) {
                    z = -z;
                }

                if (z < 0x1C0) {
                    break;
                }
            }
        }

        self->state = ZONEMODELSWAP_OUTSIDE;
        RoomModel_BindFromTable_80015CE8((RoomModel *)((*(u8 **)&D_800B4E24_roomModels) + (self->unkC * ROOMMODEL_STRIDE)), self->unk10);
        break;
    }

    return 0;
}

// ---- Mechanism handler tables ----------------------------------------------

// The room mechanism tables in this file's data: D_800AF948_mechanismTables[room] (mechanism_save.c) holds each
// one's address, Mechanisms_StartRoom_8005B558 / Mechanisms_UpdateRoom_8005B6AC run its handlers with each entry of
// the handler's group: the inits up to the first init = 0, the updates up to the first update = 0. A handler whose
// definition takes another view of the entry, or no parameter, or extra ones, is cast to the table's type; it is still
// called with one argument, the entry (0 for a handler with no group).

// Room 0x46 (D_800AF948_mechanismTables).
MechanismHandler D_8013D410[] = {
    { Mechanism_BossGateInit_8013D000, Mechanism_BossGateUpdate_8013D06C, 0 },
    { (s32 (*)(Mechanism *))Mechanism_EmptyInit_80090F90, Mechanism_ZoneModelSwapUpdate_8013D2A0, 0 },
    { 0 },
};
