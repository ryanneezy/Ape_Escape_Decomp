// mechanism_save.c: the room mechanisms' table handlers and saved states (D_800B90F0_mechanismSaves keeps
// a mechanism's state when Spike leaves the room and restores it on return; the room's handler table runs
// each group's init and update), plus the signals other code sends a mechanism, 0x8005ADB0-0x8005BDDC,
// Mechanisms_ClearSavedStates .. Cutscene_EndRoomFixup in address order. One of the developers' original
// files, recovered from the link layout: nop padding closes the text on both sides (2 words after
// Boss_Update, 1 before 0x8005BDE0), its rodata starts on a padded 16-byte boundary (12 bytes after boss.c's
// last jump table, then jtbl_800A5490) and its data (D_800AF948_mechanismTables ..) and bss
// (D_800B90F0_mechanismSaves) are its own.
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Player_WarpToEntrance_80032D58
#define DECLARES_D_800EC2C4_playerPosX
#include "ctx.h"
#include "game.h"
#include "roomobj.h"
#include "roommodel.h"
#include "player.h"
#include "camera.h"
#include "card.h"
#include "sound.h"
#include "zako.h"

// Declared as taking dirSign, room and entrance as s32 (the definition takes them as s16): the shipped code in this
// file needs it.
s32 Player_WarpToEntrance_80032D58(s32 dirSign, s32 room, s32 entrance);

#ifndef APE_NATIVE
// Declared as `VECTOR D_800EC2C4_playerPosX` (player.h declares `s32 D_800EC2C4_playerPosX`): the shipped code in this
// file needs it.
extern VECTOR D_800EC2C4_playerPosX;
#endif

// A saved mechanism: D_800B90F0_mechanismSaves[64], 0x1E bytes each.
typedef struct MechanismSave {
    s16 used;                           // -1 = free slot, 1 = in use
    s16 room;                           // room the entry was saved in
    s16 index;                          // spawn entry index
    Mechanism m;                        // the saved Mechanism; Mechanism_SaveState keeps the state to restore in its unkA or unk14 (unk8 for types 37 and 50)
} MechanismSave;

extern void func_8013D358(s32, s32, s32);
extern void func_8013FE04(void);
extern void func_8013D000(void);

s32 Mechanism_SaveState_8005B150(s32 id, Mechanism *src);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
MechanismSave D_800B90F0_mechanismSaves[64];
// The main EXE's own handler table (D_800AF948_mechanismTables[1]): the message object, then the init = 0 entry that
// ends a table.
MechanismHandler D_800AF930_messageObjHandlers[] = { { MessageObj_Init_80091140, MessageObj_Update_80091258, 0 }, { 0 } };
MechanismHandler *D_800AF948_mechanismTables[] = {
    0, D_800AF930_messageObjHandlers, (MechanismHandler *)0x8013F26C, (MechanismHandler *)0x801410D0, (MechanismHandler *)0x801410F4,
    (MechanismHandler *)0x80141118, (MechanismHandler *)0x80142774, (MechanismHandler *)0x8014278C,
    (MechanismHandler *)0x801427D4, (MechanismHandler *)0x8014281C, (MechanismHandler *)0x80142840,
    (MechanismHandler *)0x80141280, (MechanismHandler *)0x801412E0, (MechanismHandler *)0x80141310,
    (MechanismHandler *)0x80141370, (MechanismHandler *)0x8013E860, (MechanismHandler *)0x8013E8C0,
    (MechanismHandler *)0x8013E8FC, (MechanismHandler *)0x8013E95C, (MechanismHandler *)0x8013D730,
    (MechanismHandler *)0x8013E8C0, (MechanismHandler *)0x8013E920, (MechanismHandler *)0x801412D8,
    (MechanismHandler *)0x80141308, (MechanismHandler *)0x80142B10, (MechanismHandler *)0x80142B88,
    (MechanismHandler *)0x80142BC4, (MechanismHandler *)0x80142C24, (MechanismHandler *)0x80142C48,
    (MechanismHandler *)0x80140B04, 0, (MechanismHandler *)0x801418FC, (MechanismHandler *)0x80141914,
    (MechanismHandler *)0x80141240, (MechanismHandler *)0x80141270, (MechanismHandler *)0x80141288,
    (MechanismHandler *)0x8013D754, (MechanismHandler *)0x8013F830, (MechanismHandler *)0x8013F848,
    (MechanismHandler *)0x8013F86C, (MechanismHandler *)0x80141BD0, (MechanismHandler *)0x80141C18,
    (MechanismHandler *)0x80141C90, (MechanismHandler *)0x80141D08, (MechanismHandler *)0x80141D5C,
    (MechanismHandler *)0x80144CDC, (MechanismHandler *)0x80144D48, (MechanismHandler *)0x80144DA8,
    (MechanismHandler *)0x80144E08, (MechanismHandler *)0x80144E2C, (MechanismHandler *)0x80144E8C,
    (MechanismHandler *)0x80144ED4, 0, (MechanismHandler *)0x801413FC, (MechanismHandler *)0x80141438,
    (MechanismHandler *)0x80141480, (MechanismHandler *)0x801415D4, (MechanismHandler *)0x80141634,
    (MechanismHandler *)0x801416B8, (MechanismHandler *)0x80141C9C, (MechanismHandler *)0x80141D14,
    (MechanismHandler *)0x80141D80, (MechanismHandler *)0x80141DC8, (MechanismHandler *)0x80144190,
    (MechanismHandler *)0x801441B4, (MechanismHandler *)0x801441F0, (MechanismHandler *)0x80144280,
    (MechanismHandler *)0x8014431C, (MechanismHandler *)0x8013D1C0, (MechanismHandler *)0x8013D6F0,
    (MechanismHandler *)0x8013D410, (MechanismHandler *)0x80140A0C, (MechanismHandler *)0x80142AE0,
    (MechanismHandler *)0x80142B10, (MechanismHandler *)0x80142B28, (MechanismHandler *)0x80142B64,
    (MechanismHandler *)0x80142BE8, (MechanismHandler *)0x8013D3C0, (MechanismHandler *)0x80144280,
    (MechanismHandler *)0x801442B0, (MechanismHandler *)0x80144328, (MechanismHandler *)0x8013FA70,
    (MechanismHandler *)0x801443C4, (MechanismHandler *)0x80141850, (MechanismHandler *)0x8014449C,
    (MechanismHandler *)0x80144514, (MechanismHandler *)0x80145980, (MechanismHandler *)0x80142CF0,
    (MechanismHandler *)0x8013E4C0, 0, (MechanismHandler *)0x8013E520, (MechanismHandler *)0x8013E544,
    (MechanismHandler *)0x8013DB30, (MechanismHandler *)0x8013DB90, (MechanismHandler *)0x8013DBCC,
    (MechanismHandler *)0x8013DC08, (MechanismHandler *)0x8013DC50, (MechanismHandler *)0x8013DC74,
    (MechanismHandler *)0x8013DCA4, (MechanismHandler *)0x801410F4, (MechanismHandler *)0x801427D4,
    (MechanismHandler *)0x8013E860, (MechanismHandler *)0x8013E8C0, (MechanismHandler *)0x80141480, 0, 0, 0, 0, 0,
    0,
};

// Data other files use too (declared in their headers), defined in the file that owns it.
s16 D_800AFB00_slideZFlag = 0;
s16 D_800AFB02_barrierFlag = 0;
s16 D_800AFB04_poweredRideFlag = 0;

s32 Mechanisms_ClearSavedStates_8005ADB0(void) {
    s32 i;

    for (i = 0; i < 0x40; i++) {
        D_800B90F0_mechanismSaves[i].used = -1;
        D_800B90F0_mechanismSaves[i].room = -1;
        D_800B90F0_mechanismSaves[i].index = -1;
    }

    if (D_800EC410_game.transitionReq.b != TRANSITION_DOOR_ENTERED) {
        D_800AFB00_slideZFlag = 0;
        D_800AFB02_barrierFlag = 0;
        D_800AFB04_poweredRideFlag = 0;
    }

    return 0;
}

s32 Mechanisms_SaveRoomStates_8005AE18(void) {
    MechanismGroup *row;
    s32 i;
    s32 j;
    s32 k;

    if (D_800EC410_game.stage == STAGE_TRAINING) {
        return 0;
    }

    for (i = 0; i < D_800EC410_game.mechanismGroupCount; i++) {
        row = &((MechanismGroup *)D_800EC410_game.mechanismGroups)[i];
        for (j = 0; j < row->count; j++) {
            k = row->first + j;
            switch (D_800EC410_game.mechanisms[k].type) {
            case 2:
                if (D_800EC410_game.mechanisms[k].unk8 >= 0x37 && D_800EC410_game.mechanisms[k].unk8 <= 0x3A) {
                    break;
                }

                // fallthrough
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
            case 9:
            case 10:
            case 12:
            case 13:
            case 14:
            case 23:
            case 24:
            case 32:
            case 33:
            case MECHANISM_TYPE_SAVE_FLAG:
            case 35:
            case 37:
            case 39:
            case 41:
            case 42:
            case 45:
            case 46:
            case 47:
            case 48:
            case MECHANISM_TYPE_SAVE_PROGRESS:
                Mechanism_SaveState_8005B150(k, &D_800EC410_game.mechanisms[k]);
                break;
            }
        }
    }

    return 0;
}

s32 Mechanisms_RestoreStates_8005AF6C(void) {
    s32 k;
    s32 i;

    for (i = 0; i < 64; i++) {
        if (D_800B90F0_mechanismSaves[i].used >= 0 && D_800B90F0_mechanismSaves[i].room == D_800F4410_gameHi.room) {
            k = D_800B90F0_mechanismSaves[i].index;

            switch (D_800B90F0_mechanismSaves[i].m.type) {
            case 2:
            case 3:
            case 9:
            case 12:
            case 13:
            case 23:
                D_800F4410_gameHi.mechanisms[k].unkA = D_800B90F0_mechanismSaves[i].m.unkA;
                break;
            case 24:
                D_800F4410_gameHi.mechanisms[k].unk8 = D_800B90F0_mechanismSaves[i].m.unkA;
                break;
            case 5:
            case 7:
            case 32:
            case 33:
            case MECHANISM_TYPE_SAVE_FLAG:
            case 35:
                D_800F4410_gameHi.mechanisms[k].unk8 = D_800B90F0_mechanismSaves[i].m.unkA;
                break;
            case 6:
                D_800F4410_gameHi.mechanisms[k].unk14 = D_800B90F0_mechanismSaves[i].m.unkA;
                break;
            case 10:
            case 39:
            case 41:
            case 42:
            case 45:
            case 46:
            case 47:
            case 48:
                D_800F4410_gameHi.mechanisms[k].unk14 = D_800B90F0_mechanismSaves[i].m.unk14;
                break;
            case 4:
                D_800F4410_gameHi.mechanisms[k].unkC = D_800B90F0_mechanismSaves[i].m.unkC;
                break;
            case 14:
                D_800F4410_gameHi.mechanisms[k].unk8 = D_800B90F0_mechanismSaves[i].m.unk8;
                D_800F4410_gameHi.mechanisms[k].unkE = D_800B90F0_mechanismSaves[i].m.unkE;
                D_800F4410_gameHi.mechanisms[k].unk10 = D_800B90F0_mechanismSaves[i].m.unk10;
                D_800F4410_gameHi.mechanisms[k].unk12 = D_800B90F0_mechanismSaves[i].m.unk12;
                break;
            case 37:
                D_800F4410_gameHi.mechanisms[k].unk8 = D_800B90F0_mechanismSaves[i].m.unk8;
                D_800F4410_gameHi.mechanisms[k].unkC = D_800B90F0_mechanismSaves[i].m.unkC;
                break;
            case MECHANISM_TYPE_SAVE_PROGRESS:
                D_800F4410_gameHi.mechanisms[k].unk8 = D_800B90F0_mechanismSaves[i].m.unk8;
                break;
            }

            D_800B90F0_mechanismSaves[i].used = -1;
            D_800B90F0_mechanismSaves[i].room = -1;
            D_800B90F0_mechanismSaves[i].index = -1;
        }
    }

    return 0;
}

s32 Mechanism_SaveState_8005B150(s32 id, Mechanism *src) {
    s32 i;

    for (i = 0; i < 64; i++) {
        if (D_800B90F0_mechanismSaves[i].used < 0) {
            D_800B90F0_mechanismSaves[i].used = 1;
            D_800B90F0_mechanismSaves[i].room = D_800F4410_gameHi.room;
            D_800B90F0_mechanismSaves[i].index = id;
            D_800B90F0_mechanismSaves[i].m = *src;
            switch (D_800B90F0_mechanismSaves[i].m.type) {
            case 2:
            case 3:
            case 5:
            case 7:
            case 9:
            case 12:
            case 13:
            case 23:
            case 32:
            case 33:
            case MECHANISM_TYPE_SAVE_FLAG:
            case 35:
                D_800B90F0_mechanismSaves[i].m.unkA = D_800B90F0_mechanismSaves[i].m.state;
                break;
            case 24:
                D_800B90F0_mechanismSaves[i].m.unkA = D_800B90F0_mechanismSaves[i].m.unk8 | (D_800B90F0_mechanismSaves[i].m.state << 8);
                break;
            case 6:
                if (D_800B90F0_mechanismSaves[i].m.state == 3)
                    D_800B90F0_mechanismSaves[i].m.unkA = 1;
                else
                    D_800B90F0_mechanismSaves[i].m.unkA = 0;
                break;
            case 10:
            case 41:
            case 46:
            case 48:
                if (D_800B90F0_mechanismSaves[i].m.state != 0)
                    D_800B90F0_mechanismSaves[i].m.unk14 = 1;
                else
                    D_800B90F0_mechanismSaves[i].m.unk14 = 0;
                break;
            case 42:
            case 45:
            case 47:
                if (D_800B90F0_mechanismSaves[i].m.state != 0)
                    D_800B90F0_mechanismSaves[i].m.unk14 = 2;
                else
                    D_800B90F0_mechanismSaves[i].m.unk14 = 0;
                break;
            case 39:
                if (D_800B90F0_mechanismSaves[i].m.state != 4)
                    D_800B90F0_mechanismSaves[i].m.unk14 = 1;
                else
                    D_800B90F0_mechanismSaves[i].m.unk14 = 4;
                break;
            case MECHANISM_TYPE_SAVE_PROGRESS:
                switch (D_800B90F0_mechanismSaves[i].m.state) {
                case 0:
                    D_800B90F0_mechanismSaves[i].m.unk8 = 0;
                    break;
                case 1:
                case 2:
                case 3:
                    D_800B90F0_mechanismSaves[i].m.unk8 = 2;
                    break;
                case 4:
                case 5:
                    D_800B90F0_mechanismSaves[i].m.unk8 = 5;
                    break;
                }
                break;
            case 37:
                D_800B90F0_mechanismSaves[i].m.unk8 = D_800B90F0_mechanismSaves[i].m.state;
                break;
            }

            return 0;
        }
    }

    return -1;
}

s32 Mechanisms_LoadSaveProgress_8005B338(void) {
    MechanismHandler *tbl;
    MechanismGroup *grp;
    Mechanism *o;
    s32 i, j;

    if (D_800EC410_game.stage != STAGE_TRAINING) {
        tbl = D_800AF948_mechanismTables[D_800EC410_game.room];
        if (tbl == 0)
            return 0;

        for (i = 0; tbl[i].init != 0; i++) {
            grp = &((MechanismGroup *)D_800EC410_game.mechanismGroups)[i];
            for (j = 0; j < grp->count; j++) {
                o = &D_800EC410_game.mechanisms[grp->first + j];
                switch (o->type) {
                case MECHANISM_TYPE_SAVE_FLAG:
                    if (Save_GetFlag_8009640C(o->unk12) != 0)
                        o->unk8 = 1;
                    break;
                case MECHANISM_TYPE_SAVE_PROGRESS:
                    o->unk8 = Save_ProgressByte_8009648C(o->unkA);
                    break;
                }
            }
        }
    }

    return 0;
}

s32 Mechanisms_WriteSaveProgress_8005B4A0(void) {
    s32 i;

    for (i = 0; i < 64; i++) {
        if (D_800B90F0_mechanismSaves[i].used >= 0) {
            // type 0x22 sets save flag unk12 when the saved state is set, type 0x32 writes progress byte unkA = unk8
            if (D_800B90F0_mechanismSaves[i].m.type == MECHANISM_TYPE_SAVE_FLAG) {
                if (D_800B90F0_mechanismSaves[i].m.unkA != 0) {
                    Save_SetFlag_800963D4(D_800B90F0_mechanismSaves[i].m.unk12);
                }
            }

            if (D_800B90F0_mechanismSaves[i].m.type == MECHANISM_TYPE_SAVE_PROGRESS) {
                Save_SetProgressByte_80096440(D_800B90F0_mechanismSaves[i].m.unkA, D_800B90F0_mechanismSaves[i].m.unk8);
            }
        }
    }

    return 0;
}

s32 Mechanisms_StartRoom_8005B558(void) {
    MechanismHandler *tbl;
    MechanismGroup *grp;
    s32 i, j;

    tbl = D_800AF948_mechanismTables[D_800EC410_game.room];
    if (tbl == 0) {
        D_800EC410_game.mechanismGroupCount = 0;
        return 0;
    }

    Mechanisms_RestoreStates_8005AF6C();
    Mechanisms_LoadSaveProgress_8005B338();

    for (i = 0; tbl[i].init != 0; i++) {
        if (i < D_800EC410_game.mechanismGroupCount) {
            tbl[i].grp = &((MechanismGroup *)D_800EC410_game.mechanismGroups)[i];
            tbl[i].grp->unk2 = 0;
            grp = tbl[i].grp;
            for (j = 0; j < grp->count; j++)
                tbl[i].init(&D_800EC410_game.mechanisms[grp->first + j]);
        } else {
            tbl[i].init(0);
        }
    }

    return 0;
}

s32 Mechanisms_UpdateRoom_8005B6AC(void) {
    MechanismHandler *tbl;
    MechanismGroup *grp;
    s32 i, j;

    tbl = D_800AF948_mechanismTables[D_800EC410_game.room];
    if (tbl == 0)
        return 0;
    D_800EC410_game.floorIgnoreObj = -1;

    for (i = 0; tbl[i].update != 0; i++) {
        if (tbl[i].grp == 0) {
            tbl[i].update(0);
        } else if (!(D_800EC410_game.freezeFlags & FREEZE_ROOM_OBJS)) {
            grp = tbl[i].grp;
            for (j = 0; j < grp->count; j++)
                tbl[i].update(&D_800EC410_game.mechanisms[grp->first + j]);
        }
    }

    return 0;
}

// Mechanism fields as Mechanism_GetInfo_8005B7DC uses them:
//   type: the entry's type
//   state: the entry's state
//   roomObj: the entry's room object
s32 Mechanism_GetInfo_8005B7DC(s16 idx, Mechanism *out) {
    s32 i;
    s32 total;

    total = 0;

    for (i = 0; i < D_800EC410_game.mechanismGroupCount; i++) {
        total += ((MechanismGroup *)D_800EC410_game.mechanismGroups)[i].count;
    }

    if (idx >= total) {
        return -1;
    }

    out->type = D_800EC410_game.mechanisms[idx].type;
    out->state = D_800EC410_game.mechanisms[idx].state;
    out->roomObj = D_800EC410_game.mechanisms[idx].roomObj;
    return 0;
}

s32 Mechanism_Signal_8005B8A0(s32 cmd, s32 idx, s32 arg) {
    Mechanism *o;
    RoomObj *d;

    if (idx < 0)
        return -1;
    o = &D_800EC410_game.mechanisms[idx];
    d = &D_800EC410_game.roomObjs[o->roomObj];

    switch (cmd) {
    case 0:
        break;
    case MECHANISM_SIGNAL_TRIGGER:
        if (o->type == 0x2B) {
            if (o->state == 4) {
                o->state = 5;
                Sound_PlaySEAt_80087AF8(0xB0, (Vec3u *)d);
            }
        } else if (o->state == 0) {
            Mechanism_Trigger_8008FD10(o->unkC, o);
            o->state = 1;
            d->flags |= ROOMOBJ_FLAG_NO_COLLISION;
            // cmd 1: unk10 is the mesh bound to the room object (RoomModel_BindFromTable_80015CE8), < 0 = no change
            Sound_PlaySEAt_80087AF8(0x75, (Vec3u *)d);

            if (o->unk10 >= 0 && d->model >= 0)
                RoomModel_BindFromTable_80015CE8(&D_800B4E24_roomModels[d->model], o->unk10);
        }
        break;
    case MECHANISM_SIGNAL_SHAKE:
        if (o->state == 0) {
            o->state = 1;
            o->unk6 = o->unkA;

            if (D_800EC410_game.room == ROOM_CIVILB2) {
                Sound_PlaySEAt_80087AF8(0xAC, (Vec3u *)d);
                func_8013D358(d->x, d->y, d->z);
            } else {
                Sound_PlaySEAt_80087AF8(0xAF, (Vec3u *)d);
            }

            Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
            Zako_TriggerGenerator_80052D0C(1);
        }
        break;
    case 3:
    case MECHANISM_SIGNAL_ADVANCE:
        if (o->state == 4)
            o->state = 5;
        else if (o->state == 1)
            o->state = 2;
        break;
    case MECHANISM_SIGNAL_EVENT_CAM:
        o->state = 1;
        EventCam_Start_8004D3BC(0);
        D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
        break;
    case MECHANISM_SIGNAL_SET_UNK10:
        o->unk10 = 1;
        break;
    case MECHANISM_SIGNAL_SET_UNKE:
        o->unkE = 1;
        break;
    case MECHANISM_SIGNAL_START:
        if (o->state == 0)
            o->state = 1;
        break;
    case MECHANISM_SIGNAL_SET_STATE:
        if (arg == 0) {
    case MECHANISM_SIGNAL_SET_STATE_1:
            o->state = 1;
        } else if (arg == 1)
            o->state = 2;
        else if (arg == 2)
            o->state = 3;
        else if (arg == 3)
            o->state = 4;
        break;
    case MECHANISM_SIGNAL_COLUMN_GONE:
    case 13:
    case 15:
        if (o->state == 4)
            o->state = 5;
        break;
    case 14:
        if (o->state == 0) {
            o->state = 1;
            o->unk6 = 0;
        }
        break;
    }

    return 0;
}

s16 Mechanism_GetState_8005BB7C(s32 idx) {
    if (idx < 0) {
        return -1;
    }

    return D_800EC410_game.mechanisms[idx].state;
}

// Maps any collision surface code (low 5 bits) to an SE id, -1 = none; also used by
// Collision_HitSurfaceSE_80078868 and Mechanism_CountRiseUpdate, not only for room objects.
s32 RoomObj_SurfaceSoundId_8005BBB8(s32 surface) {
    switch ((s16)((surface & 0x1F) - 2)) {
    case 8:  return 0x75;
    case 13: return 0x7E;
    case 7:  return 0x2A;
    case 4:
    case 5:  return 0x80;
    case 0:
    case 1:  return 0x82;
    case 2:
    case 3:  return 0x81;
    case 15: return 0xB1;
    default: return -1;
    }
}

// Called by the cutscene overlay (bns.000000 Cutscene_EndInGame_80137950) when it ends: in rooms 0x30, 0x47, 0x4B and 0x56 it re-places Spike with Player_WarpToEntrance_80032D58 (room 0x47 picks the warp's first argument from mechanisms[0].state), and in those rooms and 0x45 it shifts the camera by how far he moved. Room 0x30, and room 0x47 when that state is not 1, also call a stage-overlay function.
s32 Cutscene_EndRoomFixup_8005BC30(void) {
    VECTOR old;
#ifdef APE_NATIVE
    old.vx = D_800EC2A0_player.posX;
    old.vy = D_800EC2A0_player.posY;
    old.vz = D_800EC2A0_player.posZ;
#else
    old = D_800EC2C4_playerPosX;
#endif

    switch (D_800EC410_game.room) {
    case ROOM_AMUSEC1:
        if (D_800EC410_game.mechanisms->state == 1) {
            Player_WarpToEntrance_80032D58(1, D_800EC410_game.room, 2);
        } else {
            Player_WarpToEntrance_80032D58(-1, D_800EC410_game.room, 2);
            func_8013FE04();
        }

        Camera_MoveCurrent_800476B0(D_800EC2A0_player.posX - old.vx, D_800EC2A0_player.posY - old.vy, D_800EC2A0_player.posZ - old.vz);
        break;
    case ROOM_AMUSED4:
        Player_WarpToEntrance_80032D58(1, D_800EC410_game.room, 2);
        Camera_MoveCurrent_800476B0(D_800EC2A0_player.posX - old.vx, D_800EC2A0_player.posY - old.vy, D_800EC2A0_player.posZ - old.vz);
        break;
    case ROOM_AMUSEF9:
        Player_WarpToEntrance_80032D58(1, D_800EC410_game.room, 1);
        Camera_MoveCurrent_800476B0(D_800EC2A0_player.posX - old.vx, D_800EC2A0_player.posY - old.vy, D_800EC2A0_player.posZ - old.vz);
        break;
    case ROOM_AMUSEA1:
        Camera_MoveCurrent_800476B0(D_800EC2A0_player.posX - old.vx, D_800EC2A0_player.posY - old.vy, D_800EC2A0_player.posZ - old.vz);
        break;
    case ROOM_CASTLE4:
        Player_WarpToEntrance_80032D58(1, D_800EC410_game.room, 2);
        Camera_MoveCurrent_800476B0(D_800EC2A0_player.posX - old.vx, D_800EC2A0_player.posY - old.vy, D_800EC2A0_player.posZ - old.vz);
        func_8013D000();
        break;
    }

    return 0;
}
