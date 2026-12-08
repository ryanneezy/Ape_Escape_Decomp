// mechanism.c: the room's mechanism handlers (the empty and default ones, the vehicle place, the message
// object, the breakable box and falling to the ground, the step mover, the grow box, the hazard box, the tilt
// panel, the pendulum, the count display, the two camera triggers, the spin bar, a point-to-line distance and
// the hazard sphere), 0x80090F90-0x8009381C, Mechanism_EmptyInit .. HazardSphere_Update in address order. One
// of the developers' original files, recovered from the link layout: nop padding closes the text on both
// sides (3 words after Mechanism_SwapModel, 1 before PushBox_Init at 0x80093820); its rodata (three jump
// tables from jtbl_800A67E0) starts on a 16-byte boundary. Less certain:
// eight 16-aligned function starts inside it (MessageObj_Init, GrowBox_Init, TiltPanel_Init and
// CamOnCount_Init among them, where the name family changes) have no data on either side to rule a hidden
// boundary in or out, so this may be more than one original file. The file name is ours, from the
// Mechanism_ prefix; no string names it.
#include "ctx.h"
#include "game.h"
#include "roomobj.h"
#include "player.h"
#include "roommodel.h"
#include "collision.h"
#include "camera.h"
#include "pad.h"
#include "vehicle.h"
#include "sound.h"
#include "matrix.h"
#include "libgte.h"
#include "card.h"
#include "effect.h"

// A Mechanism (include/roomobj.h) as HazardBox_Update reads it: the push mode and the box kept in the entry.
typedef struct HazardBoxMech {
    char pad[8];
    s16 mode;                           // push direction mode for Mechanism_HazardBox (0-3 fixed, 4 away from the centre, 5/6 by side)
    char box[0x80];                     // the hazard box (x, y, z, sizeX, sizeY, sizeZ) kept in the entry from +0xA
} HazardBoxMech;

// The box Mechanism_HazardBox_80091E04 tests the player against.
typedef struct HazardArea {
    s16 x;                              // box centre x
    s16 y;                              // box base y (y grows down: the box spans y - sizeY .. y)
    s16 z;                              // box centre z
    s16 sizeX;                          // half-width (radius for mode 4)
    s16 sizeY;                          // height above y (the box spans y - sizeY .. y)
    s16 sizeZ;                          // half-depth
} HazardArea;

// A point on the floor plane (x, z) as SpinBar_Update keeps it.
typedef struct PointXZPad {
    s16 x;
    s16 z;
    s16 unk4;
    s16 unk6;
} PointXZPad;

// Math_PointToLineXZ_800934D8's result: the nearest point (x, z) and the distance from it.
typedef struct Vec3l {
    s32 x;
    s32 z;
    s32 d;
    s32 unkC;
} Vec3l;

// A Mechanism (include/roomobj.h) as the hazard sphere reads it.
typedef struct HazardSphereMech {
    u8 pad0[8];
    s16 x;                              // sphere centre
    s16 y;                              // sphere centre
    s16 z;                              // sphere centre
    s16 radius;                         // sphere radius: nothing happens while Spike is farther than this from (x, y, z); also the hit shape's radius
    s16 unk10;                          // hurt kind: 1 -> hit word 0x301 (Player_StartHurtEffect kind 1, SE 0x34), 2 -> 0x401 (kind 3, SE 0x35), else 0x201 (kind 2, SE 0x33); damage is 1 in every case
} HazardSphereMech;

s32 GrowBox_Apply_80091BD0(RoomObj *obj, Mechanism *e);

// ---- Simple handlers -----------------------------------------------------

// Empty mechanism handler; the no-op init of 18 {init, update} pairs in the BNS mechanism tables (with Mechanism_EmptyUpdate_80090F98 x4, HazardBox_Update_80091DD8 x2, HazardSphere_Update_800936D0 x3 and stage-overlay updates x9).
int Mechanism_EmptyInit_80090F90(void) {
    return 0;
}

// Empty mechanism handler; the no-op update of 11 {init, update} pairs in bns 03E000/078000/092000/0A3000/0C3000, with Mechanism_EmptyInit_80090F90 (4), Mechanism_DefaultInit_80090FA0 (1) or a stage-overlay init (6).
int Mechanism_EmptyUpdate_80090F98(void) {
    return 0;
}

s32 Mechanism_DefaultInit_80090FA0(void *entry) {
    s16 *arg0s = (s16 *)entry;
    RoomObj *obj;
    s16 idx;

    idx = arg0s[2];
    obj = &D_800EC410_game.roomObjs[idx];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    arg0s[1] = 0;
    arg0s[3] = 0;
    return 0;
}

s32 Mechanism_VehiclePlaceInit_80090FEC(Mechanism *e) {
    RoomObj *obj;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->areaMask = 0x1111;
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    e->state = 0;
    e->unk6 = 0;
    Vehicle_Place_8009B658(e->unk8, e->roomObj, e->unkA, e);
    return 0;
}

s32 Mechanism_VehiclePlaceUpdate_80091060(Mechanism *e) {
    RoomObj *obj;
    s32 dx;
    s32 dz;
    s32 r;
    s32 y;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    if (obj->flags & ROOMOBJ_FLAG_NO_COLLISION) {
        return 0;
    }

    dx = obj->x - D_800EC2A0_player.posX;
    dz = obj->z - D_800EC2A0_player.posZ;
    r = obj->sizeX;
    if (((dx * dx) + (dz * dz)) >= (r * r)) {
        return 0;
    }

    y = obj->y;
    if (D_800EC2A0_player.posY < (y - obj->sizeY)) {
        return 0;
    }

    if (y < D_800EC2A0_player.posY) {
        return 0;
    }

    // Vehicle_RequestBoard takes no argument; the 0 is ignored
    Vehicle_RequestBoard_8009B490(0);
    return 0;
}

// ---- Message object and breakable box ------------------------------------

s32 MessageObj_Init_80091140(Mechanism *e) {
#ifdef APE_NATIVE
    SVECTOR pos;
#else
    Vec3s pos;
#endif
    RoomObj *ent;

    ent = &D_800EC410_game.roomObjs[e->roomObj];
    ent->flags = (ent->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;

    if (Stage_IsTimed_80097758() != 0) {
        e->state = MESSAGEOBJ_OFF;
        ent->flags |= ROOMOBJ_FLAG_NO_COLLISION;
    } else {
        ent->sizeZ = 0x50;
        ent->sizeX = 0x50;
        ent->sizeY = 0x100;
#ifdef APE_NATIVE
        pos.vx = ent->x;
        pos.vy = ent->y;
        pos.vz = ent->z;
        pos.pad = 0;
        e->unk14 = MessageObj_Add_8007174C(e->unkA, &pos, e->unkC);
#else
        pos.x = ent->x;
        pos.y = ent->y;
        pos.z = ent->z;
        // unkA is the message object's type (MessageObj_DrawAll: 0/1 use messageModel, others messageModel2) and unkC its angle; unk14 keeps the index MessageObj_Add returns
        e->unk14 = MessageObj_Add_8007174C(e->unkA, (SVECTOR *)&pos, e->unkC);
#endif
        e->unk6 = 0;

        if (((D_800EC410_game.room - 0x5C) < 7U) || (e->unk8 == 0)) {
            e->state = MESSAGEOBJ_OPEN_ON_NEAR;
        } else {
            e->state = MESSAGEOBJ_OPEN_ON_HIT;
        }

        e->unk10 = 0;
    }

    return 0;
}

s32 MessageObj_Update_80091258(Mechanism *e) {
    RoomObj *ent;
    s32 dist;
    u8 mode;

    mode = D_800EC410_game.transitionReq.b;
    if (mode == TRANSITION_CARD_MENU || mode == TRANSITION_LEVEL_SELECT || mode == TRANSITION_ARCADE) {
        return 0;
    }

    ent = &D_800EC410_game.roomObjs[e->roomObj];
    dist = Vec_Length_80046638(D_800EC2A0_player.posX - ent->x, D_800EC2A0_player.posY - ent->y, D_800EC2A0_player.posZ - ent->z);
    // unkE is the distance that activates it, unk12 the message number, unk14 the message object index; in state 1 it reopens only when hit (contact) and unk10 is 0
    switch (e->state) {
    case MESSAGEOBJ_OPEN_ON_NEAR:
        if (dist < e->unkE) {
            MessageObj_Activate_80071814(e->unk14, e->unk12);

            if ((D_800EC410_game.room - 0x5C) < 7U) {
                e->state = MESSAGEOBJ_OPENED_NEAR;
            } else {
                e->state = MESSAGEOBJ_OPEN_ON_HIT;
            }
        }
        break;
    case MESSAGEOBJ_OPEN_ON_HIT:
        if (dist < e->unkE && ent->contact >= 0 && e->unk10 == 0) {
            MessageObj_Activate_80071814(e->unk14, e->unk12);
            Effect_SpawnXYZ_80069944(EFFECT_FLASH_BLUE, ent->x, ent->y - 0xBE, ent->z);
        }
        break;
    case MESSAGEOBJ_OFF:
        break;
    case MESSAGEOBJ_OPENED_NEAR:
        if (e->unkE < dist) {
            e->state = MESSAGEOBJ_OPEN_ON_NEAR;
        } else if (ent->contact >= 0) {
            MessageObj_Activate_80071814(e->unk14, e->unk12);
            Effect_SpawnXYZ_80069944(EFFECT_FLASH_BLUE, ent->x, ent->y - 0xBE, ent->z);
        }
        break;
    }

    return 0;
}

s32 Breakable_Init_80091438(Mechanism *e) {
    RoomObj *obj;
    s32 idx;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    // unkA != 0 at room start: start broken (model hidden, collision off); otherwise it is the hit counter (Breakable_Update's unk8[1]) and unk6 = 3 the first mesh slot
    if (e->unkA == 0) {
        e->state = BREAKABLE_INTACT;
        e->unk6 = 3;
        e->unkA = 0;
        e->unk16 = 0;
    } else {
        e->state = BREAKABLE_BROKEN;
        idx = obj->model;
        if (idx >= 0) {
            D_800B4E24_roomModels[idx].areaMask = 0;
        }

        obj->flags = obj->flags | ROOMOBJ_FLAG_NO_COLLISION;
    }

    return 0;
}

// Mechanism fields as Breakable_Update_800914CC and Mechanism_FallToGround_80091678 use them:
//   unk16 (fallSpeed): here the fall speed (+8 per frame, added to y, 0 on landing)
// MechanismList fields as Breakable_Update_800914CC uses them:
//   state: 1 = broken
//   unk6 (meshSlot): index of the next unk8[] slot holding the mesh to bind (starts at 3); >= 8 or a negative mesh breaks it
s32 Breakable_Update_800914CC(MechanismList *e) {
    RoomObj *obj;
    s16 hit;
    s16 v;
    s32 idx;

    obj = &D_800EC410_game.roomObjs[e->roomObj];

    if (e->state != BREAKABLE_INTACT) {
        return 0;
    }

    hit = obj->contact;
    if (hit >= 0) {
        // unk8[0] = 1: only contact codes with (& 0xFF00) == 0x800 count. Attack words 0x8xx in C include the
        // Magic Punch's 0x836 (MagicPunch_Update_8007A574, also PlayerShot_Spawn_80085324 case 5) and the zako crash sphere
        // 0x800 (Zako_AddHitSphereAttack800_8005838C). Room 0x5F's help text reads "Walls that look strange may be breakable
        // with the Magic Punch" (PAL .bin 0x2B1B23), and its three Breakables all have unk8[0] = 1 (seen in game).
        if (e->list[0] == 1 && (hit & 0xFF00) != 0x800) {
            return 0;
        }

        // unk8[1] counts hits, unk8[2] is the hits per mesh step, unk8[3..7] the meshes in order
        Camera_Shake_80048A20(CAMERA_SHAKE_SMALL);
        e->list[1]++;
        if (e->list[1] >= e->list[2]) {
            e->list[1] = 0;
            idx = (u8) e->unk6;
            if (idx >= 8 || (v = e->list[idx]) < 0) {
                e->state = BREAKABLE_BROKEN;
                obj->flags |= ROOMOBJ_FLAG_NO_COLLISION;
                Pad_Vibrate_8001418C(PAD_MOTOR_ON_OFF, 1, 3);

                if (obj->model >= 0) {
                    D_800B4E24_roomModels[obj->model].areaMask = 0;

                    if (D_800EC410_game.room == ROOM_SNOWYA1) {
                        Effect_Break_8006AAC0(obj, obj->model, 2);
                        return 0;
                    }

                    Effect_Break_8006AAC0(obj, obj->model, 1);
                    return 0;
                }

                return 0;
            }

            if (obj->model >= 0) {
                RoomModel_BindFromTable_80015CE8(&D_800B4E24_roomModels[obj->model], v);
            }

            e->unk6++;
        }
    }

    Mechanism_FallToGround_80091678(obj, (Mechanism *)e);
    return 0;
}

s32 Mechanism_FallToGround_80091678(RoomObj *obj, Mechanism *entry) {
    s32 groundY;
    s32 model;

    D_800EC410_game.floorIgnoreObj = entry->roomObj;
    groundY = Ground_GetHeight_80043420(obj->x, obj->y + entry->unk16 + 8, obj->z);
    if (groundY < obj->y + entry->unk16 + 8) {
        entry->unk16 = 0;
        model = obj->model;
        obj->y = groundY;

        if (model >= 0) {
            D_800B4E24_roomModels[model].posY = groundY;
        }
    } else {
        entry->unk16 += 8;
        model = obj->model;
        obj->y += entry->unk16;

        if (model >= 0) {
            D_800B4E24_roomModels[model].posY += entry->unk16;
        }
    }

    return 0;
}

// ---- Step mover and grow box ---------------------------------------------

// Mechanism init paired with the empty update Mechanism_EmptyUpdate_800917DC (6 tables): room object mode 1 (links only), state 0; unk8 == 0 hides the model (areaMask 0).
s32 Mechanism_HideIfUnk8ZeroInit_80091768(Mechanism *e) {
    RoomObj *obj;
    s32 model;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    e->state = 0;
    e->unk6 = 0;

    if (e->unk8 == 0) {
        model = obj->model;
        if (model >= 0) {
            D_800B4E24_roomModels[model].areaMask = 0;
        }
    }

    return 0;
}

// Empty mechanism update paired with Mechanism_HideIfUnk8ZeroInit_80091768.
int Mechanism_EmptyUpdate_800917DC(void) {
    return 0;
}

// Mechanism init paired with Mechanism_MoveStepsUpdate_8009184C (bns 042800, 05D800, 0C3000): room object mode 1 (links only), model hidden (areaMask 0), state 0. Mechanism_Trigger_8008FD10's type 6/22 case shows the model, sets state 1 and mode 2; room 0x0F's entries are type 22 and a TouchSwitch trigger extends them (seen in game) (room 0x29's are type 0 in its save RAM).
s32 Mechanism_MoveStepsInit_800917E4(Mechanism *e) {
    RoomObj *obj;
    s32 model;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    model = obj->model;
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;

    if (model >= 0) {
        D_800B4E24_roomModels[model].areaMask = 0;
    }

    e->state = MOVESTEPS_WAIT;
    e->unk6 = 0;
    return 0;
}

// Mechanism update paired with Mechanism_MoveStepsInit_800917E4: once triggered (state 1) waits until the room object's path step counter unk32 reaches unkC, then mode 1 (stopped) and state 2; SE 0x9B at the first and last step except in level 6 / room 0x65.
s32 Mechanism_MoveStepsUpdate_8009184C(Mechanism *e) {
    RoomObj *obj;
    s16 state;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    state = e->state;
    if (state == MOVESTEPS_RUN) {
        if (obj->unk32 == state) {
            if ((D_800EC410_game.stage != STAGE_CRYPTIC_RELICS) && (D_800EC410_game.room != 0x65)) {
                Sound_PlaySEAt_80087AF8(0x9B, (Vec3u *) obj);
            }
        }

        if (obj->unk32 >= e->unkC) {
            obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
            e->state = MOVESTEPS_STOPPED;

            if ((D_800EC410_game.stage != STAGE_CRYPTIC_RELICS) && (D_800EC410_game.room != 0x65)) {
                Sound_PlaySEAt_80087AF8(0x9B, (Vec3u *) obj);
            }
        }
    }

    return 0;
}

// Mechanism fields as GrowBox_Init_80091950, GrowBox_Update_800919DC, GrowBox_UpdateHold_80091AF8 and GrowBox_Apply_80091BD0 use them:
//   unk6 (scale): current scale, 0 .. 0x1000
//   unk8 (axis): 0 = x, 1 = z, else y
s32 GrowBox_Init_80091950(Mechanism *e) {
    RoomObj *obj;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    obj->flags = (obj->flags & ~ROOMOBJ_MODE_MASK) | ROOMOBJ_MODE_LINKS_ONLY;
    e->state = GROWBOX_IDLE;
    e->unk6 = 0;
    obj->unk32 = obj->sizeX;
    obj->unk34 = obj->sizeY;
    obj->unk36 = obj->sizeZ;

    if (obj->model >= 0) {
        GrowBox_Apply_80091BD0(obj, e);
    }

    return 0;
}

s32 GrowBox_Update_800919DC(Mechanism *e) {
    RoomObj *obj;
    s16 state;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    state = e->state;
    // unk6 is the scale (0 .. 0x1000), unkA the grow step and unkE the shrink step per frame; state 1 grows, 2 shrinks back
    switch (state) {
    case GROWBOX_IDLE:
        break;
    case GROWBOX_GROW:
        if (e->unk6 == 0) {
            Sound_PlaySEAt_80087AF8(0x9B, (Vec3u *)obj);
        }

        e->unk6 += e->unkA;
        if (e->unk6 > 0x1000) {
            e->unk6 = 0x1000;
            e->state = GROWBOX_SHRINK;
            Sound_PlaySEAt_80087AF8(0x9B, (Vec3u *)obj);
        }
        break;
    case GROWBOX_SHRINK:
        e->unk6 -= e->unkE;
        if (e->unk6 < 0) {
            e->unk6 = 0;
            e->state = GROWBOX_IDLE;
        }
        break;
    }

    if (e->state != GROWBOX_IDLE) {
        GrowBox_Apply_80091BD0(obj, e);
    }

    return 0;
}

s32 GrowBox_UpdateHold_80091AF8(Mechanism *e) {
    RoomObj *obj;
    s16 scale;

    obj = &D_800EC410_game.roomObjs[e->roomObj];
    // unk6 is the scale (0 .. 0x1000), unkA the grow step and unkE the shrink step; it holds at either end until the state changes
    switch (e->state) {
    case GROWBOXHOLD_IDLE:
        break;
    case GROWBOXHOLD_GROW:
        scale = e->unk6 + e->unkA;
        e->unk6 = scale;

        if (scale > 0x1000) {
            e->unk6 = 0x1000;
        }
        break;
    case GROWBOXHOLD_SHRINK:
        scale = e->unk6 - e->unkE;
        e->unk6 = scale;

        if (scale < 0) {
            e->unk6 = 0;
        }
        break;
    }

    if (e->state != GROWBOXHOLD_IDLE) {
        GrowBox_Apply_80091BD0(obj, e);
    }

    return 0;
}

s32 GrowBox_Apply_80091BD0(RoomObj *obj, Mechanism *e) {
    SVECTOR scale;
    s16 type;
    s32 size;

    // obj->unk32/34/36 are the sizeX/sizeY/sizeZ backup from GrowBox_Init_80091950
    type = e->unk8;
    if (type == 0) {
        size = obj->unk32 * e->unk6 / 4096;
        obj->sizeX = size;
        scale.vx = e->unk6;
        scale.vz = 0x1000;
        scale.vy = 0x1000;
    } else if (type == 1) {
        scale.vy = 0x1000;
        scale.vx = 0x1000;
        scale.vz = e->unk6;
        size = obj->unk36 * e->unk6 / 4096;
        obj->sizeZ = size;
    } else {
        scale.vz = 0x1000;
        scale.vx = 0x1000;
        scale.vy = e->unk6;
        size = obj->unk34 * e->unk6 / 4096;
        obj->sizeY = size;
    }

    if (obj->model >= 0) {
        Matrix_FromScale_800147F0((unsigned short *)&scale, (unsigned short *)D_800B4E24_roomModels[obj->model].rotOrMtx);
    }

    return 0;
}

s32 RoomModel_RotateByDir_80091CE4(s16 dir, s16 idx, s16 angle) {
    SVECTOR rot;
    s32 amount;

    if (idx < 0) {
        return 0;
    }

    if ((D_800B4E24_roomModels[idx].model->flags & ROOMMODEL_MATRIX_TYPE_MASK) != ROOMMODEL_TYPE_OWN_MATRIX) {
        return 0;
    }

    rot.vz = 0;
    rot.vy = 0;
    rot.vx = 0;

    switch (dir) {
    case 5:
    case 6:
        amount = angle;
        rot.vx = -amount;
        break;
    case 4:
    case 7:
        rot.vx = angle;
        break;
    case 1:
    case 2:
        amount = angle;
        rot.vz = -amount;
        break;
    case 0:
    case 3:
        rot.vz = angle;
        break;
    case 8:
        rot.vy = angle;
        break;
    }

    RotMatrixZYX(&rot, (MATRIX *)D_800B4E24_roomModels[idx].rotOrMtx);
    return 0;
}

// ---- Hazard box ----------------------------------------------------------

s32 HazardBox_Update_80091DD8(HazardBoxMech *e) {
    Mechanism_HazardBox_80091E04(e->mode, (HazardArea *)e->box, 0x80);
    return 0;
}

s32 Mechanism_HazardBox_80091E04(s16 dirMode, HazardArea *box, s16 radius) {
    SVECTOR dir;
    VECTOR pos;
    CollisionShape *shape;
    s16 mode;
    s32 size;

    mode = dirMode;

    if (box->x - box->sizeX < D_800EC2A0_player.posX && D_800EC2A0_player.posX < box->x + box->sizeX &&
        box->y > D_800EC2A0_player.posY && box->y - box->sizeY < D_800EC2A0_player.posY &&
        box->z - box->sizeZ < D_800EC2A0_player.posZ && D_800EC2A0_player.posZ < box->z + box->sizeZ) {
        if (dirMode == 5) {
            mode = D_800EC2A0_player.posX < box->x;
        } else if (dirMode == 6) {
            if (D_800EC2A0_player.posZ < box->z) {
                mode = 3;
            } else {
                mode = 2;
            }
        }

        pos.vx = D_800EC2A0_player.posX;
        pos.vy = D_800EC2A0_player.posY;
        pos.vz = D_800EC2A0_player.posZ;
        size = radius;
        dir.vz = 0;
        dir.vy = 0;
        dir.vx = 0;

        switch (mode) {
        case 0:
            dir.vx = 0x1000;
            pos.vx -= 0x40;
            break;
        case 1:
            dir.vx = -0x1000;
            pos.vx += 0x40;
            break;
        case 2:
            dir.vz = 0x1000;
            pos.vz -= 0x40;
            break;
        case 3:
            dir.vz = -0x1000;
            pos.vz += 0x40;
            break;
        case 4:
            dir.vx = D_800EC2A0_player.posX - box->x;
            dir.vy = D_800EC2A0_player.posY - box->y;
            dir.vz = D_800EC2A0_player.posZ - box->z;
            VectorNormalSS(&dir, &dir);
            pos.vx = box->x;
            pos.vy = box->y;
            pos.vz = box->z;
            size = box->sizeX;
            break;
        }

        shape = Collision_AllocShape_80072280();
        if (shape != 0) {
            shape->dir = dir;
            shape->x = pos.vx;
            shape->y = pos.vy;
            shape->z = pos.vz;
            shape->attack = 1;
            shape->radius = size;
            shape->flags = COLLSHAPE_KNOCK_AIRBORNE | 2;
            Collision_Set_80071EA4(6, shape, 0);
        }
    }

    return 0;
}

// ---- Tilt panel ----------------------------------------------------------

// Mechanism fields as TiltPanel_Init_80092090 and TiltPanel_Update_8009218C use them:
//   unk6 (holdTimer): frames held at full tilt (state 1)
//   unk8 (dir): direction 0-7 (RoomModel_RotateByDir / TiltPanel_UpdateBox)
//   unkA (entryPair): two spawn entry indices, low byte and high byte (0xFF = none); half their count is the weight
//   unkC (model): room model the tilt is applied to (RoomModel_RotateByDir idx)
//   unkE (angleMax): largest tilt; reaching it starts the hold
//   unk12 (angleStep): subtracted from the tilt per frame while it returns
//   unk14 (holdFrames): frames the full tilt is held
//   unk16 (angle): here the tilt angle (RoomModel_RotateByDir_80091CE4 angle), clamped to angleMax
// Mechanism fields as TiltPanel_Init_80092090, TiltPanel_Update_8009218C and TiltPanel_UpdateBox_80092404 use them:
//   unk8 (dir)
//   unk16 (angle): here the tilt angle (RoomModel_RotateByDir_80091CE4 angle), clamped to angleMax
s32 TiltPanel_Init_80092090(Mechanism *panel) {
    RoomObj *obj;
    Mechanism *slot;

    obj = &D_800EC410_game.roomObjs[panel->roomObj];
    obj->unk1C = -1;
    obj->baseX = obj->x;
    obj->baseY = obj->y;
    obj->baseZ = obj->z;
    obj->unk32 = obj->sizeX;
    obj->unk34 = obj->sizeY;
    obj->unk36 = obj->sizeZ;
    panel->state = TILTPANEL_FOLLOW;
    panel->unk6 = 0;
    panel->unk16 = 0;

    if (((u16)panel->unkA & 0xFF) != 0xFF) {
        slot = D_800EC410_game.mechanisms + ((u16)panel->unkA & 0xFF);
        slot->unk6 = panel->unkE * 2;
    }

    if (((u16)panel->unkA >> 8) != 0xFF) {
        slot = D_800EC410_game.mechanisms + ((u16)panel->unkA >> 8);
        slot->unk6 = panel->unkE * 2;
    }

    obj->shape = TiltPanel_UpdateBox_80092404(panel, obj);
    return 0;
}

s32 TiltPanel_Update_8009218C(Mechanism *panel) {
    RoomObj *obj;
    Mechanism *e;
    s32 weight;
    u16 links;
    u32 idx;
    u16 cur;
    s16 tmp;

    weight = 0;
    links = panel->unkA;
    idx = links & 0xFF;
    obj = &D_800EC410_game.roomObjs[panel->roomObj];

    if (idx != 0xFF) {
        e = &D_800EC410_game.mechanisms[idx];
        weight = e->unk16 / 2;
    }

    idx = links >> 8;
    if (idx != 0xFF) {
        e = &D_800EC410_game.mechanisms[idx];
        weight += e->unk16 / 2;
    }

    switch (panel->state) {
    case TILTPANEL_FOLLOW:
        cur = panel->unk16;

        if (weight < panel->unk16) {
            panel->state = TILTPANEL_RETURN;
            panel->unk16 = cur - panel->unk12;
        } else {
            panel->unk16 = weight;

            if ((s16)weight >= panel->unkE) {
                panel->unk16 = panel->unkE;
                panel->unk6 = 0;
                panel->state = TILTPANEL_HELD;
            }
        }
        break;
    case TILTPANEL_HELD:
        panel->unk6 = panel->unk6 + 1;
        if (panel->unk14 < panel->unk6) {
            panel->state = TILTPANEL_RETURN;
        }
        break;
    case TILTPANEL_RETURN:
        tmp = panel->unk16 - panel->unk12;
        panel->unk16 = tmp;

        if (tmp < weight) {
            panel->unk16 = weight;

            if (panel->unkE < (s16)weight) {
                panel->unk16 = panel->unkE;
                panel->unk6 = 0;
                panel->state = TILTPANEL_HELD;
            } else {
                panel->state = TILTPANEL_FOLLOW;
            }
        } else if (tmp < 0) {
            panel->unk16 = 0;
            panel->state = TILTPANEL_FOLLOW;
        }
        break;
    }

    if (panel->unk16 > 0) {
        if (obj->unk1C < 0) {
            obj->unk1C = Sound_PlayLooped_800879B8(1, 0x7F);
        } else {
            Sound_SetSEPosVolume_80087C0C(0x7F, obj->unk1C, 0x2000, &obj->baseX);
        }
    } else if (obj->unk1C >= 0) {
        Sound_StopSE_80088144(0x7F, obj->unk1C);
        obj->unk1C = -1;
    }

    obj->shape = TiltPanel_UpdateBox_80092404(panel, obj);
    RoomModel_RotateByDir_80091CE4(panel->unk8, panel->unkC, panel->unk16);
    return 0;
}

s32 TiltPanel_UpdateBox_80092404(Mechanism *a, RoomObj *t) {
    s32 hit;
    s32 h;
    s32 w;
    s32 ret;
    s32 v;
    Player *c2;
    s16 r;
    // never used: reserves its bytes of the frame, which the other locals' stack offsets need; needed for the byte match
    s32 unused[2];

    // t->unk32/34/36 hold the sizeX/sizeY/sizeZ backup that TiltPanel_Init_80092090 copies there
    hit = 0;

    if ((u16)((u16)a->unk8 - 4) < 4) {
        if ((u16)((u16)a->unk8 - 6) < 2) {
            h = t->unk36 * (rcos(a->unk16) << 1) / 4096;
            v = rsin(a->unk16);
            w = t->unk36 * (v << 1) / 8192;
        } else {
            h = t->unk36 * (rsin(a->unk16) << 1) / 4096;
            v = rcos(a->unk16);
            w = t->unk36 * (v << 1) / 8192;
        }

        if (t->unk34 - 0x20 < h || w < 0x40) {
                        w = a->unk10;
            ret = 0;

            if (t->y - 0x10 >= D_800EC2A0_player.posY && D_800EC2A0_player.posY >= t->y - h + 0x20) {
                if ((D_800EC2A0_player.posX - t->x >= 0 ? D_800EC2A0_player.posX - t->x : t->x - D_800EC2A0_player.posX) < t->sizeX) {
                    if ((D_800EC2A0_player.posZ - t->z >= 0 ? D_800EC2A0_player.posZ - t->z : t->z - D_800EC2A0_player.posZ) < t->sizeZ + D_800EC2A0_player.radius) {
                        hit = 1;
                    }
                }
            }

            h = t->unk34;
        } else {
            ret = 0;

            if (h < 0x40) {
                h = a->unk10 * 2;
                w = t->unk36;
            } else {
                ret = 0x2000;
            }
        }

        t->sizeZ = w;
        t->sizeY = h;
    } else if ((u16)a->unk8 < 4) {
        if ((u16)((u16)a->unk8 - 2) < 2) {
            h = t->unk32 * (rcos(a->unk16) << 1) / 4096;
            v = rsin(a->unk16);
            w = t->unk32 * (v << 1) / 8192;
        } else {
            h = t->unk32 * (rsin(a->unk16) << 1) / 4096;
            v = rcos(a->unk16);
            w = t->unk32 * (v << 1) / 8192;
        }

        if (t->unk34 - 0x20 < h || w < 0x40) {
                        w = a->unk10;
            ret = 0;

            if (t->y - 0x10 >= D_800EC2A0_player.posY && D_800EC2A0_player.posY >= t->y - h + 0x20) {
                if ((D_800EC2A0_player.posZ - t->z >= 0 ? D_800EC2A0_player.posZ - t->z : t->z - D_800EC2A0_player.posZ) < t->sizeZ) {
                    if ((D_800EC2A0_player.posX - t->x >= 0 ? D_800EC2A0_player.posX - t->x : t->x - D_800EC2A0_player.posX) < t->sizeX + D_800EC2A0_player.radius) {
                        hit = 1;
                    }
                }
            }

            h = t->unk34;
        } else {
            ret = 0;

            if (h < 0x40) {
                h = a->unk10 * 2;
                w = t->unk32;
            } else {
                ret = 0x2000;
            }
        }

        t->sizeX = w;
        t->sizeY = h;
    }

    if (a->unk16 < 0x200 && hit == 0 && ret == 0x2000) {
        t->colFlags = COLFLAG_SLIDE;
    } else {
        t->colFlags = 6;
    }

    t->y = t->baseY;

    switch (a->unk8) {
    case 6:
        t->z = r = t->baseZ - (t->unk36 - w);

        if (ret == 0x2000) {
            ret = 0x2055;
            t->y -= a->unk10 * 2;
            break;
        }

        if (hit) {
            { s32 k = t->sizeZ; k += D_800EC2A0_player.radius; D_800EC2A0_player.posZ = r - k; }
        }
        break;
    case 5:
        t->z = t->baseZ - (t->unk36 - w);
        t->y -= t->unk34 - h;

        if (ret == 0x2000) {
            ret = 0x2057;
        }
        break;
    case 7:
        t->z = r = t->baseZ + (t->unk36 - w);

        if (ret == 0x2000) {
            ret = 0x2057;
            t->y -= a->unk10 * 2;
            break;
        }

        if (hit) {
            D_800EC2A0_player.posZ = t->sizeZ + D_800EC2A0_player.radius + r;
        }
        break;
    case 4:
        t->z = t->baseZ + (t->unk36 - w);
        t->y -= t->unk34 - h;

        if (ret == 0x2000) {
            ret = 0x2055;
        }
        break;
    case 3:
        t->x = r = t->baseX - (t->unk32 - w);

        if (ret == 0x2000) {
            ret = 0x2058;
            t->y -= a->unk10 * 2;
            break;
        }

        if (hit) {
            D_800EC2A0_player.posX -= (t->sizeX + D_800EC2A0_player.radius) - (D_800EC2A0_player.posX - r);
        }
        break;
    case 0:
        t->x = t->baseX + (t->unk32 - w);
        t->y -= t->unk34 - h;

        if (ret == 0x2000) {
            ret = 0x2058;
        }
        break;
    case 2:
        t->x = r = t->baseX + (t->unk32 - w);

        if (ret == 0x2000) {
            ret = 0x2056;
            t->y -= a->unk10 * 2;
            break;
        }

        if (hit) {
            D_800EC2A0_player.posX += (t->sizeX + D_800EC2A0_player.radius) - (r - D_800EC2A0_player.posX);
        }
        break;
    case 1:
        t->x = t->baseX - (t->unk32 - w);
        t->y -= t->unk34 - h;

        if (ret == 0x2000) {
            ret = 0x2056;
        }
        break;
    }

    if ((D_800EC2A0_player.posX - t->x >= 0 ? D_800EC2A0_player.posX - t->x : t->x - D_800EC2A0_player.posX) < t->sizeX &&
        (D_800EC2A0_player.posZ - t->z >= 0 ? D_800EC2A0_player.posZ - t->z : t->z - D_800EC2A0_player.posZ) < t->sizeZ) {
        c2 = &D_800EC2A0_player;
        v = Ground_GetHeight_80043420(c2->posX, c2->posY + c2->moveY, c2->posZ);
        if (v < c2->posY + c2->moveY) {
            c2->posY = v;
        }
    }

    return ret;
}

// ---- Pendulum ------------------------------------------------------------

// Mechanism fields as Pendulum_Init_80092B48 and Pendulum_Update_80092BEC use them:
//   state: swing direction 0/1
//   unk6 (counter): frame within the current swing
//   unk8 (axis): 0 swings about x, else about z
//   unkA (halfPeriod): frames per swing
//   unkC (model): room model swung (-1 = none)
//   unkE (angle): full swing: the angle runs between -angle/2 and +angle/2
//   unk10 (hitSize): size of the hit box passed to Mechanism_HazardBox_80091E04 (mode 4 uses it as the sphere size)
//   unk12 (hitOffsetY): y offset of the hit sphere from the model position, rotated with the swing
int Pendulum_Init_80092B48(Mechanism *task)
{
    SVECTOR rotation;
    task->state = PENDULUM_SWING_POS;
    task->unk6 = 0;

    if (task->unkC >= 0) {
        rotation.vx = rotation.vy = rotation.vz = 0;

        if (task->unk8 == 0) {
            rotation.vx = -task->unkE / 2;
        } else {
            rotation.vz = task->unkE / 2;
        }

        RotMatrixZYX(&rotation, (MATRIX *)D_800B4E24_roomModels[task->unkC].rotOrMtx);
    }

    return 0;
}

s32 Pendulum_Update_80092BEC(Mechanism *p) {
    SVECTOR sv;
    SVECTOR ofs;
    MATRIX mtx;
    HazardArea box;
    s32 angle;

    sv.vz = 0;
    sv.vy = 0;
    sv.vx = 0;

    switch (p->state) {
    case PENDULUM_SWING_POS:
        p->unk6++;
        if (p->unkA < p->unk6) {
            p->state = PENDULUM_SWING_NEG;
            p->unk6 = 0;
            angle = p->unkE / 2;
        } else {
            angle = (-p->unkE / 2) * rcos((p->unk6 << 11) / p->unkA) / 4096;
        }
        break;
    case PENDULUM_SWING_NEG:
        p->unk6++;
        if (p->unkA < p->unk6) {
            p->state = PENDULUM_SWING_POS;
            p->unk6 = 0;
            angle = -p->unkE / 2;
        } else {
            angle = (p->unkE / 2) * rcos((p->unk6 << 11) / p->unkA) / 4096;
        }
        break;
    }

    if (p->unkC >= 0) {
        if (p->unk8 == 0) {
            sv.vx = angle;
        } else {
            sv.vz = angle;
        }

        RotMatrixZYX(&sv, &mtx);
        sv.vx = 0;
        sv.vy = p->unk12;
        sv.vz = 0;
        ApplyMatrixSV(&mtx, &sv, &ofs);
        box.x = D_800B4E24_roomModels[p->unkC].posX + ofs.vx;
        box.y = D_800B4E24_roomModels[p->unkC].posY + ofs.vy;
        box.z = D_800B4E24_roomModels[p->unkC].posZ + ofs.vz;
        box.sizeX = p->unk10;
        box.sizeY = p->unk10;
        box.sizeZ = p->unk10;
        Mechanism_HazardBox_80091E04(4, &box, p->unk10);
        *(MATRIX *)D_800B4E24_roomModels[p->unkC].rotOrMtx = mtx;

        if (p->unk6 == p->unkA / 2) {
            if (D_800EC410_game.room == ROOM_PLANTB5) {
                if (D_800EC2C8_playerPosY < -0xB00) {
                    Sound_PlaySEAt_80087AF8(0xB4, (Vec3u *)&box);
                }
            } else if (D_800EC410_game.room == ROOM_SUICYU2) {
                Sound_PlaySEAt_80087AF8(0xB2, (Vec3u *)&box);
            }
        }
    }

    return 0;
}

// ---- Count display and camera triggers -----------------------------------

// Of the modelCount models from firstModel, rebinds the first mechanisms[watchEntry].unk16 to mesh `mesh`. In room
// 0x14 it watches CaughtTrigger entry 4 with 3 models and mesh 0x61 (seen in the running game). The 3 models are icon
// panels stacked in a box beside the door; mesh 0x61 shows a time-net picture on blue on each (unbound: a monkey head
// on red) (seen in game).
// Mechanism fields as CountDisplay_Update_80092F54 uses them:
//   unk8 (modelCount): models in the display
//   unkA (watchEntry): mechanism whose count is shown
//   unkC (firstModel): first room model of the display
//   unkE (mesh): mesh bound to the counted models (RoomModel_BindFromTable)
s32 CountDisplay_Update_80092F54(Mechanism *self) {
    s16 idx;
    s32 count;
    s32 i;
    Mechanism *e;

    idx = self->unkA;
    if ((idx >= 0) && (self->unkC >= 0) && (self->unkE >= 0)) {
        e = &D_800EC410_game.mechanisms[idx];
        count = e->unk16;

        for (i = 0; i < self->unk8; i++) {
            if (i < count) {
                RoomModel_BindFromTable_80015CE8(&D_800B4E24_roomModels[self->unkC + i], self->unkE);
            }
        }
    }

    return 0;
}

// Mechanism fields as CamOnCount_Init_80093030 and CamOnCount_Update_8009309C use them:
//   state: 0 waiting, 1 count reached, 2 done
//   unk8 (watchEntry): spawn entry whose count (unk16) is compared with threshold
//   unkA (threshold): count at which the camera starts
//   unkC (eventCam): event camera number + 1
s32 CamOnCount_Init_80093030(Mechanism *e) {
    Mechanism *target;

    e->unk6 = 0;
    // unk14 != 0 starts in state 2 (done). Mechanisms_RestoreStates_8005AF6C restores unk14 from a save slot for types 10/39/41/42/45-48, where Mechanism_SaveState_8005B150 stores a nonzero value when the state was set
    if (e->unk14 == 0) {
        target = D_800EC410_game.mechanisms + e->unk8;
        if (target->unk16 < e->unkA) {
            e->state = CAMONCOUNT_WAIT;
        } else {
            e->state = CAMONCOUNT_DONE;
        }
    } else {
        e->state = CAMONCOUNT_DONE;
    }

    return 0;
}

s32 CamOnCount_Update_8009309C(Mechanism *e) {
    s16 idx;
    Mechanism *target;

    idx = e->unk8;
    if (idx < 0) {
        return 0;
    }

    switch (e->state) {
    case CAMONCOUNT_WAIT:
        target = &D_800EC410_game.mechanisms[idx];
        if ((target->unk16 >= e->unkA) && (D_800EC410_game.playerMode == PLAYER_MODE_CAPTURE)) {
            e->state = CAMONCOUNT_REACHED;
        }
        break;
    case CAMONCOUNT_REACHED:
        if (D_800EC410_game.playerMode == PLAYER_MODE_NORMAL) {
            EventCam_Start_8004D3BC(e->unkC - 1);
            D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
            e->state = CAMONCOUNT_DONE;
        }
        break;
    case CAMONCOUNT_DONE:
        break;
    }

    return 0;
}

// Mechanism fields as CamOnTrigger_Init_80093184 and CamOnTrigger_Update_800931F0 use them:
//   state: 0 waiting, 1 done
//   unk8 (watchEntry): spawn entry whose state 1 starts the camera
//   unkC (eventCam): event camera number + 1
s32 CamOnTrigger_Init_80093184(Mechanism *e) {
    Mechanism *target;
    s32 st;

    e->unk6 = 0;
    // unk14 != 0 starts in state 1 (done). Mechanisms_RestoreStates_8005AF6C restores unk14 from a save slot for types 10/39/41/42/45-48, where Mechanism_SaveState_8005B150 stores a nonzero value when the state was set
    if (e->unk14 == 0) {
        target = D_800EC410_game.mechanisms + e->unk8;
        st = target->state;
        if (st == 1) {
            e->state = st;
        } else {
            e->state = CAMONTRIGGER_WAIT;
        }
    } else {
        e->state = CAMONTRIGGER_STARTED;
    }

    return 0;
}

s32 CamOnTrigger_Update_800931F0(Mechanism *e) {
    s16 idx;
    s32 state;
    Mechanism *target;

    idx = e->unk8;
    if (idx < 0) {
        return 0;
    }

    if (e->state != CAMONTRIGGER_WAIT) {
        return 0;
    }

    target = &D_800EC410_game.mechanisms[idx];
    state = target->state;
    if (state == 1) {
        EventCam_Start_8004D3BC(e->unkC - 1);
        D_800EC410_game.freezeFlags = (FREEZE_PLAYER | FREEZE_MONKEYS | FREEZE_ZAKO);
        D_800EC2F8_playerFloorObj = -1;
        e->state = state;
    }

    return 0;
}

// ---- Spin bar and hazard sphere ------------------------------------------

// e is the Mechanism
int SpinBar_Init_8009329C(short *e) {
    e[3] = 0;
    return 0;
}

// Mechanism fields as SpinBar_Update_800932A8 uses them:
//   unk6 (angle): bar angle about y, 0 .. 0x1000
//   unkA (speed): added to angle each frame (sign = direction)
//   unkC (model): room model turned (-1 = off)
//   unkE (hitRadius): distance from the bar that hits Spike, and the hit sphere's radius
//   unk10 (length): reach of the bar from its centre
s32 SpinBar_Update_800932A8(Mechanism *bar) {
    SVECTOR v;
    Vec3l hit;
    PointXZPad center;
    PointXZPad pt;
    CollisionShape *p;
    s16 ang;

    if (bar->unkC < 0) {
        return 0;
    }

    ang = bar->unk6 + bar->unkA;
    bar->unk6 = ang;

    if (ang > 0x1000) {
        bar->unk6 = ang - 0x1000;
    } else if (ang < 0) {
        bar->unk6 = ang + 0x1000;
    }

    v.vz = 0;
    v.vx = 0;
    v.vy = bar->unk6;
    RotMatrixZYX(&v, (MATRIX *)D_800B4E24_roomModels[bar->unkC].rotOrMtx);

    if (D_800B4E24_roomModels[bar->unkC].posY < D_800EC2A0_player.posY - D_800EC2A0_player.height) {
        return 0;
    }

    if (D_800EC2A0_player.posY < D_800B4E24_roomModels[bar->unkC].posY) {
        return 0;
    }

    center.x = D_800B4E24_roomModels[bar->unkC].posX;
    center.z = D_800B4E24_roomModels[bar->unkC].posZ;
    pt.x = D_800EC2A0_player.posX;
    pt.z = D_800EC2A0_player.posZ;

    if ((u32)Math_PointToLineXZ_800934D8((Vec2s *)&center, (Vec2s *)&pt, -bar->unk6, (s32 *)&hit) > bar->unk10) {
        return 0;
    }

    if (hit.d < bar->unkE) {
        v.vx = D_800EC2A0_player.posX - hit.x;
        v.vy = D_800EC2A0_player.posY - D_800B4E24_roomModels[bar->unkC].posY;
        v.vz = D_800EC2A0_player.posZ - hit.z;
        VectorNormalSS(&v, &v);
        p = Collision_AllocShape_80072280();
        if (p != 0) {
            p->dir = v;
            p->x = hit.x;
            p->y = D_800B4E24_roomModels[bar->unkC].posY;
            p->z = hit.z;
            p->radius = bar->unkE;
            p->attack = 1;
            p->flags = COLLSHAPE_KNOCK_AIRBORNE | 3;
            Collision_Set_80071EA4(6, p, 0);
        }
    }

    return 0;
}

s32 Math_PointToLineXZ_800934D8(Vec2s *a, Vec2s *b, s16 ang, s32 *out) {
    s32 cc;
    s32 ss;
    s32 cs;
    s32 r;

    cc = rsin(ang) * rsin(ang) / 4096;
    ss = rcos(ang) * rcos(ang) / 4096;
    cs = rcos(ang) * rsin(ang) / 4096;
    out[1] = cs * (a->x - b->x) / 4096 + ss * b->y / 4096 + cc * a->y / 4096;
    out[0] = cs * (a->y - b->y) / 4096 + cc * b->x / 4096 + ss * a->x / 4096;
    r = Vec_Length_80046638(out[0] - a->x, out[1] - a->y, 0);
    out[2] = Vec_Length_80046638(out[0] - b->x, out[1] - b->y, 0);
    return r;
}

// Mechanism update: while Spike is within `radius` of the entry's point (x, y, z), registers a type-6 attack shape there (flags 0x202, hit word 0x201/0x301/0x401 by unk10); Player_HandleContact turns it into 1 damage and a knockback away from the centre. The sphere twin of Mechanism_HazardBox_80091E04
s32 HazardSphere_Update_800936D0(HazardSphereMech *t) {
    Player *c;
    SVECTOR v;
    CollisionShape *e;
    s16 k;
    s32 d;

    c = &D_800EC2A0_player;
    d = Vec_Length_80046638(c->posX - t->x, c->posY - t->y, c->posZ - t->z);
    if (t->radius < d) {
        return 0;
    }

    v.vx = c->posX - t->x;
    v.vy = c->posY - t->y;
    v.vz = c->posZ - t->z;
    VectorNormalSS(&v, &v);

    switch (t->unk10) {
    case 1:
        k = 0x301;
        break;
    case 2:
        k = 0x401;
        break;
    default:
        k = 0x201;
        break;
    }

    e = Collision_AllocShape_80072280();
    if (e != 0) {
        e->dir = v;
        e->x = t->x;
        e->y = t->y;
        e->z = t->z;
        e->radius = t->radius;
        e->attack = k;
        e->flags = COLLSHAPE_KNOCK_AIRBORNE | 2;
        Collision_Set_80071EA4(6, e, 0);
    }

    return 0;
}
