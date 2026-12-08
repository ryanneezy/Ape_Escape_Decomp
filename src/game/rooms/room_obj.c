// room_obj.c: the room objects (setup from the room file, the per-frame update through the kind handlers, the
// handlers themselves: fall, push block, path lerp, orbit, turntable, path step, area push, externally moved;
// moving and rotating whatever rides one, spinning their models, probing the ground, the link nodes that
// trigger them, resetting to the base position, probing a point), 0x80088750-0x8008C0D8, RoomObjs_Init ..
// RoomObj_ProbePoint in address order. One of the developers' original files, recovered from the link layout:
// nop padding closes the text on both sides (3 words after Sound_MarkPlayedThisFrame, 2 before
// Mem_GetBufBelowBumpPtrVar at 0x8008C0E0); its rodata (jump tables from jtbl_800A6390) starts on a 16-byte
// boundary after 8 bytes of padding and ends in 8 bytes of padding before 0x800A6420, and its data
// (D_800B3400_roomObjScratch, the handler table D_800B3404_roomObjHandlers ..) starts on a 16-byte boundary
// after 8 bytes of padding. Less certain: six 16-aligned function
// starts inside it (RoomObjKind03_Orbit, RoomObjKind06_Turntable and RoomObjKind09_AreaPush among them, where
// the name family changes) have no data on either side to rule a hidden boundary in or out. The file name is
// ours, from the RoomObj prefix; no string names it. It builds in two parts: RoomObjs_Update needs
// -mhard-float (the loop-invariant hoisting pin), the rest the default register count
// (tools/data/compiler_assignments.json).
#include "ctx.h"
#include "game.h"
#include "roommodel.h"
#include "roomobj.h"
#include "player.h"
#include "rccar.h"
#include "sound.h"
#include "matrix.h"
#include "collision.h"
#include "libgte.h"
#include "libc.h"
#include "camera.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s32 D_800B3444_kind13Obj = 0;
s32 D_800B3448_pushBlockSeTimer = 0;
#ifdef APE_NATIVE
RoomObj *D_800B3400_roomObjScratch = NULL;
#else
RoomObj *D_800B3400_roomObjScratch = (RoomObj *)0x1F800000;
#endif
s32 D_800B3440_roomObjIdx = 0;
extern void (*D_800B3404_roomObjHandlers[])(RoomObj *, s16);

// The ground hit record at 0x1F8003F0 (Ground_GetHeight_80043420 fills it), as RoomObjKind00_Fall reads it.
typedef struct GroundHitS {
    s16 unk0;
    s16 unk2;
    s16 unk4;
    s16 unk6;
    s16 unk8;
} GroundHitS;

// The ground hit record at 0x1F8003F0, as RoomObj_ProbeGround_8008B484 reads it (shape unsigned).
typedef struct {
    s16 unk0;
    s16 unk2;
    s16 unk4;
    s16 unk6;
    u16 unk8;
} GroundHitU;

s32 RoomObj_MoveRiders_8008AB4C(RoomObj *obj, Vec3s *delta, s16 id);
s32 RoomObj_RotateRiders_8008AC90(RoomObj *obj, SVECTOR *center, s16 id);
s32 RoomObj_RotateRiderPos_8008ADF4(RoomObj *obj, SVECTOR *center, SVECTOR *rel, s32 *out);
s32 RoomObj_SpinDelta_8008B078(s16 rate, s16 phase);
s32 RoomObj_SpinModel_8008B140(RoomObj *a);
s32 RoomObj_StepSpin_8008B308(RoomObj *obj);
s32 RoomObj_ProbeGround_8008B484(RoomObj *box, s16 offX, s16 offZ, u16 *outY);
s32 RoomObj_RunLinks_8008B8D8(RoomObj *obj, s16 id);
s32 RoomObj_LinkTrigger_8008BA60(RoomObj *a, LinkNode *n, s32 dist, s16 id);
s32 RoomObj_ResetToBase_8008BE94(RoomObj *obj);
s32 RoomObj_ProbePoint_8008BF2C(RoomObj *obj, SVECTOR *out);
extern void func_8013FC00(s32);
extern void func_8013FC18(s16, s16);

// ---- Setup and update ----------------------------------------------------

// GameHi fields as RoomObjs_Init_80088750 uses them:
//   pad268+36 (roomObjCount)
s32 RoomObjs_Init_80088750(void) {
    SVECTOR v;
    RoomModel *n;
    s32 i;
    s32 k;
    s32 r;
    s32 c;
    s32 d;
    s16 res;
    u8 *b;
    s32 o8;

    D_800B3448_pushBlockSeTimer = 0;
    b = (u8 *)&D_800EC410_game;
    o8 = 0x8000;

    for (i = D_800EC410_game.roomObjCount - 1; i >= 0; i--) {
#ifdef APE_NATIVE
        struct RoomObj *_ro = D_800EC410_game.roomObjs;
#else
        GameHi *g = (GameHi *)(b + o8);
        struct RoomObj *_ro = g->roomObjs;
#endif
        if (_ro[i].flags & ROOMOBJ_FLAG_NO_COLLISION) {
            res = 0;
        } else if (*(u8 *)&_ro[i].kind != 0 && *(u8 *)&_ro[i].kind != 9) {
            res = 0x1111;
        } else {
            res = RoomObj_AreaMask_80088ACC(&_ro[i]);
        }

        _ro[i].areaMask = res;
        // do/while(0): stops the constant 3 being hoisted into a saved register for the loop; needed for the byte match
        // (goto next = continue; a plain continue would bind to the do/while)
        do { if ((_ro[i].flags & ROOMOBJ_MODE_MASK) == ROOMOBJ_MODE_OFF) goto next; } while (0);

        if (_ro[i].model >= 0) {
#ifdef APE_NATIVE
            { uintptr_t b = (uintptr_t)D_800B4E24_roomModels; n = (RoomModel *)(_ro[i].model * 32 + b); }
#else
            { s32 b = PTOI(s32, D_800B4E24_roomModels); n = (RoomModel *)(_ro[i].model * 32 + b); }
#endif
            n->posX = _ro[i].x;
            n->posY = _ro[i].y;
            n->posZ = _ro[i].z;
        }

        k = *(u8 *)&_ro[i].kind;
        if (k >= 3 && k < 7) {
            r = _ro[i].unk1C;
            c = _ro[i].phase * r / 180;
            _ro[i].phase = c;
            d = r * 2;
            _ro[i].unk1C = d;

            if (k == 5) {
                _ro[i].unk32 = c / 5;
                _ro[i].unk34 = d / 5;
            } else if (3 == k) {
                _ro[i].unk2A *= 2;
                _ro[i].unk2C *= 2;
                _ro[i].unk2E *= 2;
                _ro[i].unk36 = 0;
            }
        } else if (k == 8 || k == 12 || k == 14) {
            _ro[i].unk32 = _ro[i].phase;

            if (k == 12) {
                { RoomObj *t = _ro;
                v.vx = 0;
                v.vy = 0;
                v.vz = 0;
                Matrix_FromScale_800147F0((unsigned short *)&v, (unsigned short *)((MATRIX *)D_800B4E24_roomModels[t[i].model].rotOrMtx)); }
            }
        } else if (k == 13) {
            func_8013FC00(i);
            D_800B3444_kind13Obj = i;
        } else if (k == 2) {
            _ro[i].unk2A *= 2;
            _ro[i].unk2C *= 2;
            _ro[i].unk2E *= 2;
            _ro[i].unk36 = 0;
        }

    next:;
    }

    return 0;
}

// Returns D_800B3444_kind13Obj, the index of the kind-13 room object RoomObjs_Init handed to the stage overlay.
int RoomObj_Kind13Index_80088A84(void) {
    return D_800B3444_kind13Obj;
}

// Quadrant bit for a point relative to the origin: 1 (x<0,z<0), 0x1000 (x<0), 0x10 (z<0), 0x100 (both >= 0); RoomObj_AreaMask ORs it over the footprint corners and Ground_FindFloor_8004D8E0 tests a point's bit against areaMask.
s32 RoomObj_QuadrantBit_80088A94(s16 x, s16 z) {
    if (x < 0) {
        if (z < 0) {
            return 1;
        }

        return 0x1000;
    }

    if (z < 0) {
        return 0x10;
    }

    return 0x100;
}

s16 RoomObj_AreaMask_80088ACC(RoomObj *obj) {
    s16 x;
    s16 z;
    s16 dx;
    s16 dz;
    s16 xp;
    s16 zp;
    s16 ret;

    x = obj->x;
    dx = obj->sizeX;
    z = obj->z;
    dz = obj->sizeZ;
    xp = x + dx;
    zp = z + dz;
    ret = RoomObj_QuadrantBit_80088A94(xp, zp);
    ret |= RoomObj_QuadrantBit_80088A94((x - dx), zp);
    ret |= RoomObj_QuadrantBit_80088A94((x - dx), (z - dz));
    ret |= RoomObj_QuadrantBit_80088A94(xp, (z - dz));
    return ret;
}

s32 RoomObjs_Update_80088B98(void) {
    s32 i;
    u8 k;

    if (D_800EC410_game.freezeFlags & FREEZE_ROOM_OBJS) {
        return 0;
    }

    for (i = D_800EC410_game.roomObjCount - 1; i >= 0; i--) {
        D_800B3440_roomObjIdx = i;

        if ((D_800EC410_game.roomObjs[i].flags & ROOMOBJ_MODE_MASK) == ROOMOBJ_MODE_OFF) {
            continue;
        }

        if ((D_800EC410_game.roomObjs[i].flags & ROOMOBJ_MODE_MASK) == ROOMOBJ_MODE_LINKS_ONLY) {
            if (D_800EC410_game.roomObjs[i].link >= 0) {
                RoomObj_RunLinks_8008B8D8(&D_800EC410_game.roomObjs[i], i);
            }

            continue;
        }

        *D_800B3400_roomObjScratch = D_800EC410_game.roomObjs[i];
        k = D_800B3400_roomObjScratch->kind;
        if (k < 2) {
            D_800EC410_game.floorIgnoreObj = i;
        }

#ifdef APE_NATIVE
        if (D_800B3404_roomObjHandlers[k]) {
            D_800B3404_roomObjHandlers[k](D_800B3400_roomObjScratch, i);
        }
#else
        D_800B3404_roomObjHandlers[k](D_800B3400_roomObjScratch, i);
#endif
        RoomObj_RunLinks_8008B8D8(D_800B3400_roomObjScratch, i);
        D_800EC410_game.roomObjs[i] = *D_800B3400_roomObjScratch;
    }

    return 0;
}

// ---- Kind handlers -------------------------------------------------------

s32 RoomObjKind00_Fall_80088E58(RoomObj *obj) {
    #ifdef APE_NATIVE
    GroundHitS *regs = (GroundHitS *)((uintptr_t)psx_scratchpad + 0x3F0);
    #else
    GroundHitS *regs = (GroundHitS *)0x1F8003F0;
    #endif
    SVECTOR probe;
    s16 h;
    s16 d;
    s16 t;

    if (obj->y >= 0xC01) {
        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].areaMask = 0;
        }

        return 0;
    }

    RoomObj_ProbePoint_8008BF2C(obj, &probe);
    D_800EC410_game.skipAreaFloor = 1;
    h = Ground_GetHeight_80043420(probe.vx, probe.vy, probe.vz);

    if (regs->unk8 == 1 && regs->unk0 < 0) {
        h = 0x7FFF;
    }

    if (obj->unk32 > 0) {
        if (obj->y >= h) {
            obj->unk1C = 0;
            obj->unk34 = 0;
            return 0;
        }

        t = --obj->unk32;
        d = (1 - (t % 2) * 2) * 32;

        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].posY += d;
        }

        obj->y += d;
        return 0;
    } else {
        u16 e = obj->unk1C + 8;
        obj->unk1C = e;

        if (obj->y + (s16)e > h) {
            d = h - obj->y;
            obj->unk1C = 0;
            obj->unk34 = 0;
        } else {
            d = e;
        }
    }

    if (obj->model >= 0) {
        D_800B4E24_roomModels[obj->model].posY += d;
    }

    obj->y += d;
    return 0;
}

// D_800B3404_roomObjHandlers[1], the kind-1 push block: falls with gravity (+0x10 per frame) to RoomObj_ProbeGround, sliding on by last frame's move (unk34/unk36) while the ground there is lower; while player stateFlags & 0xF0 == 0x70 and unk32 >= 0 it moves by the player's moveX/moveZ instead, halving the step until clear, with SE 0xAE (room 0xB) or 0xB1 (rooms 0xF, 0x65) at most every 0x18 frames. Below y 0xC00 it hides its model and switches to mode 1.
s32 RoomObjKind01_PushBlock_8008900C(RoomObj *obj, s16 id) {
    Vec3s move;
    s16 groundY;
    s16 aheadY;
    s16 dx;
    s16 dz;
    s16 t;

    move.z = 0;
    move.y = 0;
    move.x = 0;

    if (obj->y >= 0xC01) {
        if (obj->model >= 0) {
            D_800B4E24_roomModels[obj->model].areaMask = 0;
        }

        obj->flags = (obj->flags & ROOMOBJ_FLAG_NO_COLLISION) | ROOMOBJ_MODE_LINKS_ONLY;
        return 0;
    }

    if (D_800B3448_pushBlockSeTimer > 0) {
        D_800B3448_pushBlockSeTimer--;
    }

    if (obj->unk32 < 0 || (D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) != PLAYER_CLASS_PUSH) {
        RoomObj_ProbeGround_8008B484(obj, 0, 0, (u16 *)&groundY);

        if ((obj->unk34 != 0 || obj->unk36 != 0) &&
            (RoomObj_ProbeGround_8008B484(obj, obj->unk34, obj->unk36, (u16 *)&aheadY), groundY < aheadY)) {
            move.x = obj->unk34;
            groundY = aheadY;
            move.z = obj->unk36;
        } else {
            move.z = 0;
            move.x = 0;
        }

        t = obj->unk1C + 0x10;
        obj->unk1C = t;
        move.y = t;
        if (obj->y + t > groundY) {
            move.y = groundY - obj->y;
            if (move.y == 0) {
                move.z = 0;
                move.x = 0;
            }

            obj->unk1C = 0;
        }
    } else {
        move.x = D_800EC2A0_player.moveX;
        move.z = D_800EC2A0_player.moveZ;
        while (RoomObj_ProbeGround_8008B484(obj, move.x, move.z, (u16 *)&groundY) != 0) {
            dx = move.x / 2;
            dz = move.z / 2;
            if (dx == 0 && dz == 0) {
                move.z = 0;
                move.x = 0;
                break;
            }

            move.x -= dx;
            move.z -= dz;
        }

        obj->unk1C = 0x20;
        move.y = 0x20;
        if (groundY < obj->y + 0x20) {
            move.y = groundY - obj->y;
            obj->unk1C = 0;
        }

        if (D_800B3448_pushBlockSeTimer == 0) {
            D_800B3448_pushBlockSeTimer = 0x18;

            if (D_800EC410_game.room == ROOM_RUINSA1) {
                Sound_PlaySE_800878D0(0xAE);
            } else if (D_800EC410_game.room == ROOM_RUINSB1 || D_800EC410_game.room == 0x65) {
                Sound_PlaySE_800878D0(0xB1);
            }
        }
    }

    if (obj->model >= 0) {
        D_800B4E24_roomModels[obj->model].posX += move.x;
        D_800B4E24_roomModels[obj->model].posY += move.y;
        D_800B4E24_roomModels[obj->model].posZ += move.z;
    }

    RoomObj_MoveRiders_8008AB4C(obj, &move, id);
    obj->x += move.x;
    obj->y += move.y;
    obj->z += move.z;
    obj->unk34 = move.x;
    obj->unk36 = move.z;
    obj->areaMask = RoomObj_AreaMask_80088ACC(obj);
    return 0;
}

s32 RoomObjKind02_PathLerp_800893A4(RoomObj *obj, s16 id) {
    Vec3s v;
    PathNode *node;
    s16 idx;
    s16 nx;
    s16 ny;
    s16 nz;
    s32 den;
    s32 dx;
    s32 dy;
    s32 dz;

    idx = obj->unk22;
    if (idx < 0) {
        return 0;
    }

    node = &(D_800EC410_game.pathNodes)[idx];
    den = node->duration * 2;
    dx = obj->phase * (node->x - obj->baseX) / den;
    dy = obj->phase * (node->y - obj->baseY) / den;
    dz = obj->phase * (node->z - obj->baseZ) / den;

    nx = obj->baseX + dx;
    ny = obj->baseY + dy;
    nz = obj->baseZ + dz;
    v.x = nx - obj->x;
    v.y = ny - obj->y;
    v.z = nz - obj->z;
    RoomObj_MoveRiders_8008AB4C(obj, &v, id);

    v.x = nx;
    v.y = ny;
    v.z = nz;
    RoomObj_RotateRiders_8008AC90(obj, (SVECTOR *)&v, id);

    if (obj->model >= 0) {
        D_800B4E24_roomModels[obj->model].posX = nx;
        D_800B4E24_roomModels[obj->model].posY = ny;
        D_800B4E24_roomModels[obj->model].posZ = nz;
        RoomObj_SpinModel_8008B140(obj);
    }

    obj->x = nx;
    obj->y = ny;
    obj->z = nz;
    obj->areaMask = RoomObj_AreaMask_80088ACC(obj);
    RoomObj_StepSpin_8008B308(obj);

    obj->phase++;
    obj->unk32++;

    if (obj->phase < node->duration * 2) {
        return 0;
    }

    obj->phase = 0;
    obj->unk22 = node->next;
    if ((D_800EC410_game.pathNodes)[obj->unk22].duration <= 0) {
        obj->baseX = (D_800EC410_game.pathNodes)[obj->unk22].x;
        obj->baseY = (D_800EC410_game.pathNodes)[obj->unk22].y;
        obj->baseZ = (D_800EC410_game.pathNodes)[obj->unk22].z;
        obj->unk22 = (D_800EC410_game.pathNodes)[obj->unk22].next;
        obj->unk32 = 0;
    } else {
        obj->baseX = node->x;
        obj->baseY = node->y;
        obj->baseZ = node->z;
    }

    return 0;
}

s32 RoomObjKind03_Orbit_800896D0(RoomObj *a, s16 id) {
    SVECTOR rot;
    Vec3s v;
    s16 type;
    s16 kind;
    s16 cx, cy, cz;
    s16 nx, ny, nz;
    s32 ang;
    s32 ang2;
    s16 c;
    s32 d;

    type = a->kind & 0xFF;
    kind = a->kind & 0xF00;

    if (a->unk22 < 0) {
        cx = a->x;
        cy = a->y;
        cz = a->z;
    } else {
        cx = D_800EC410_game.roomObjs[a->unk22].x;
        cy = D_800EC410_game.roomObjs[a->unk22].y;
        cz = D_800EC410_game.roomObjs[a->unk22].z;
    }

    ang = (a->phase << 12) / a->unk1C;

    if (type == 5) {
        ang2 = (a->unk32 << 12) / a->unk34;
    }

    if (kind == 0x100) {
        nx = cx + a->radius * rsin(ang) / 4096;

        if (type == 5) {
            d = rsin(ang2) / 32 - 0x80;
            ny = cy + d;
        } else {
            ny = cy;
        }

        nz = cz + a->radius * rcos(ang) / 4096;
    } else if (kind == 0x200) {
        nx = cx;
        ny = cy + a->radius * rcos(ang) / 4096;
        nz = cz + a->radius * rsin(ang) / 4096;
    } else {
        nx = cx + a->radius * rcos(ang) / 4096;
        ny = cy + a->radius * rsin(ang) / 4096;
        nz = cz;
    }

    v.x = nx - a->x;
    v.y = ny - a->y;
    v.z = nz - a->z;
    RoomObj_MoveRiders_8008AB4C(a, &v, id);
    v.x = nx;
    v.y = ny;
    v.z = nz;
    RoomObj_RotateRiders_8008AC90(a, (SVECTOR *)&v, id);

    if (a->model >= 0) {
        if (kind == 0x100) {
            D_800B4E24_roomModels[a->model].posX = nx;
            D_800B4E24_roomModels[a->model].posZ = nz;
        } else if (kind == 0x200) {
            D_800B4E24_roomModels[a->model].posY = ny;
            D_800B4E24_roomModels[a->model].posZ = nz;
        } else {
            D_800B4E24_roomModels[a->model].posX = nx;
            D_800B4E24_roomModels[a->model].posY = ny;
        }

        if (type == 4) {
            D_800B4E24_roomModels[a->model].posY -= a->sizeY;
        }

        if (RoomObj_SpinModel_8008B140(a) == 0 && kind == 0x100 && type == 3) {
            rot.vx = 0;
            rot.vy = ang;
            rot.vz = 0;
            RotMatrixZYX(&rot, (MATRIX *)D_800B4E24_roomModels[a->model].rotOrMtx);
        }
    }

    if (kind == 0x100) {
        a->x = nx;
        a->z = nz;
    } else if (kind == 0x200) {
        a->y = ny;
        a->z = nz;
    } else {
        a->x = nx;
        a->y = ny;
    }

    a->areaMask = RoomObj_AreaMask_80088ACC(a);
    RoomObj_StepSpin_8008B308(a);

    if ((a->kind & 0xF000) == 0) {
        c = a->phase + 1;
        a->phase = c;

        if (a->unk1C < c) {
            a->phase = c - a->unk1C;
        }

        if (type == 5) {
            c = a->unk32 + 1;
            a->unk32 = c;

            if (a->unk34 < c) {
                a->unk32 = c - a->unk34;
            }
        }
    } else {
        c = a->phase - 1;
        a->phase = c;

        if (c < 0) {
            a->phase = c + a->unk1C;
        }

        if (type == 5) {
            c = a->unk32 - 1;
            a->unk32 = c;

            if (c < 0) {
                a->unk32 = c + a->unk34;
            }
        }
    }

    return 0;
}

s32 RoomObjKind06_Turntable_80089BF0(RoomObj *obj, s16 id) {
    s32 ang;
    s32 ang2;
    s32 dist;
    s32 sc;
    s16 dx;
    s16 dy;
    s16 dz;

    ang = ratan2(D_800EC2A0_player.posZ - obj->z, D_800EC2A0_player.posX - obj->x);
    if (ang < 0) {
        ang += 0x1000;
    }

    if ((obj->kind & 0xF000) == 0) {
        sc = obj->unk1C;
        ang2 = ((((ang * sc) / 4096) + obj->phase) << 12) / sc;
    } else {
        sc = obj->unk1C;
        ang2 = ((((ang * sc) / 4096) - obj->phase) << 12) / sc;
    }

    dist = Vec_Length_80046638(D_800EC2A0_player.posX - obj->x, 0, D_800EC2A0_player.posZ - obj->z);
    dx = ((dist * rcos(ang)) / 4096) - ((dist * rcos(ang2)) / 4096);
    dz = ((dist * rsin(ang)) / 4096) - ((dist * rsin(ang2)) / 4096);
    dy = 0;

    if (dx == 0 && dz == 0) {
        obj->phase = obj->phase + 1;
    } else {
        obj->phase = 1;
    }

    if (D_800EC2A0_player.floorObj == id) {
        D_800EC2A0_player.posX += dx;
        D_800EC2A0_player.posY += dy;
        D_800EC2A0_player.posZ += dz;
    }

    return 0;
}

// D_800B3404_roomObjHandlers[7] room-object handler: stub that returns 0.
int RoomObjKind07_None_80089E44(void) {
    return 0;
}

s32 RoomObjKind08_PathStep_80089E4C(RoomObj *obj, s16 id) {
    Vec3s d;
    SVECTOR r;
    u16 type;
    s32 objKind;
    PathNode *node;
    Player *c;
    RCCar *c2;
    s16 cid;
    s16 x;
    s16 y;
    s16 z;

    if (obj->unk22 < 0) {
        return 0;
    }

    node = &(D_800EC410_game.pathNodes)[obj->unk22];
    objKind = *(u8 *)&obj->kind;
    x = node->x;
    y = node->y;
    z = node->z;
    d.x = x - (u16)obj->x;
    d.y = y - obj->y;
    d.z = z - obj->z;
    cid = id;
    RoomObj_MoveRiders_8008AB4C(obj, &d, cid);
    type = objKind;
    if (type == 0xE) {
        obj->baseX += d.x;
        obj->baseY += d.y;
        obj->baseZ += d.z;

        if (D_800EC410_game.playerMode == PLAYER_MODE_SEGMENT && D_800EC2F8_playerFloorObj == cid) {
            Player_SetSegment_80066EEC((Vec3u *)obj, (Vec3u *)&obj->baseX);
        }
    }

    if ((*(u8 *)&obj->shape == 0x3B || *(u8 *)&obj->shape == 0x59) && D_800EC410_game.playerMode == PLAYER_MODE_CLIMB && D_800EC2F8_playerFloorObj == id) {
        if (*(u8 *)&obj->shape == 0x3B) {
            Player_SetClimb_80066E88(x, y, z, obj->sizeX, obj->sizeY, 1);
        } else {
            Player_SetClimb_80066E88(x, y, z, obj->sizeX, obj->sizeY, 0);
        }
    }

    if (obj->model >= 0) {
        D_800B4E24_roomModels[obj->model].posX = x;
        D_800B4E24_roomModels[obj->model].posY = y;
        D_800B4E24_roomModels[obj->model].posZ = z;

        if ((D_800B4E24_roomModels[obj->model].model->flags & ROOMMODEL_MATRIX_TYPE_MASK) ==
            ROOMMODEL_TYPE_OWN_MATRIX) {
            if (type == 8) {
                r.vx = (-node->unk6 / 100 << 12) / 360;
                r.vy = (-node->unk8 / 100 << 12) / 360;
                r.vz = (-node->unkA / 100 << 12) / 360;
                RotMatrixZYX(&r, (MATRIX *)D_800B4E24_roomModels[obj->model].rotOrMtx);
                cid = id;
                c = &D_800EC2A0_player;
                if (c->floorObj == cid) {
                    c->dir.vx = rcos(-r.vy);
                    c->dir.vz = rsin(-r.vy);
                    c->posX = D_800B4E24_roomModels[obj->model].posX;
                    c->posZ = D_800B4E24_roomModels[obj->model].posZ;
                }

                c2 = &D_800F5AE0_rcCar;
                if (c2->floorObj == cid) {
                    c2->dir.vx = rcos(-r.vy);
                    c2->dir.vz = rsin(-r.vy);
                    c2->posX = D_800B4E24_roomModels[obj->model].posX;
                    c2->posZ = D_800B4E24_roomModels[obj->model].posZ;
                }
            } else {
                r.vx = (node->unk6 << 12) / obj->unk2A;
                r.vy = (node->unk8 << 12) / obj->unk2C;
                r.vz = (node->unkA << 12) / obj->unk2E;
                Matrix_FromScale_800147F0((unsigned short *)&r, (unsigned short *)D_800B4E24_roomModels[obj->model].rotOrMtx);

                if (D_800EC2A0_player.floorObj == id) {
                    D_800EC2A0_player.posY += obj->sizeY - node->unk8;
                    D_800EC2A0_player.posX = (D_800EC2A0_player.posX < obj->x) ? D_800EC2A0_player.posX + (obj->sizeX - node->unk6) : D_800EC2A0_player.posX - (obj->sizeX - node->unk6);
                    D_800EC2A0_player.posZ = (D_800EC2A0_player.posZ < obj->z) ? D_800EC2A0_player.posZ + (obj->sizeZ - node->unkA) : D_800EC2A0_player.posZ - (obj->sizeZ - node->unkA);
                }

                if (D_800F5AE0_rcCar.floorObj == id) {
                    D_800F5AE0_rcCar.posY += obj->sizeY - node->unk8;
                    D_800F5AE0_rcCar.posX = (D_800F5AE0_rcCar.posX < obj->x) ? D_800F5AE0_rcCar.posX + (obj->sizeX - node->unk6) : D_800F5AE0_rcCar.posX - (obj->sizeX - node->unk6);
                    D_800F5AE0_rcCar.posZ = (D_800F5AE0_rcCar.posZ < obj->z) ? D_800F5AE0_rcCar.posZ + (obj->sizeZ - node->unkA) : D_800F5AE0_rcCar.posZ - (obj->sizeZ - node->unkA);
                }
            }
        }
    }

    obj->x = x;
    obj->y = y;
    obj->z = z;

    if (type == 0xC) {
        obj->sizeX = node->unk6;
        obj->sizeY = node->unk8;
        obj->sizeZ = node->unkA;
    }

    obj->areaMask = RoomObj_AreaMask_80088ACC(obj);
    {
        s16 nx = (D_800EC410_game.pathNodes)[obj->unk22].next;
        obj->unk32++;
        obj->unk22 = nx;
    }

    if (node->duration <= 0) {
        obj->unk32 = 0;
    }

    return 0;
}

// D_800B3404_roomObjHandlers[9], the kind-9 area box: while Spike (or the RC car) is inside, moves him by (unk2A, unk2C, unk2E) * unk1C per frame; sub-kind 0x300 adds to his move vector instead (halved in stateFlags class 0x80; in room 0x1D it also calls func_8013FC18), 0x800 only calls the stage overlay's func_8013FC18, 0x100 moves him only in class 0xC0. The RC car is moved for every sub-kind except 0x300 and 0x800.
s32 RoomObjKind09_AreaPush_8008A590(RoomObj *a) {
    Player *p;
    RCCar *q;
    s16 dx, dy, dz;
    s16 kind;
    s16 off;

    dz = 0;
    dy = 0;
    dx = 0;
    kind = a->kind & 0xF00;

    if (a->unk2A != 0) {
        dx = a->unk2A * a->unk1C;
    }

    if (a->unk2C != 0) {
        dy = a->unk2C * a->unk1C;
    }

    if (a->unk2E != 0) {
        dz = a->unk2E * a->unk1C;
    }

    off = 0;

    if (kind == 0x300 && (D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_LEDGE) {
        off = D_800EC2A0_player.height;
    }

    p = &D_800EC2A0_player;
    if (p->posX >= a->x - a->sizeX && a->x + a->sizeX >= p->posX &&
        p->posZ >= a->z - a->sizeZ && a->z + a->sizeZ >= p->posZ &&
        p->posY + off >= a->y - a->sizeY && a->y >= p->posY + off) {
        switch (kind) {
        case 0x800:
            func_8013FC18(dx, dz);
            break;
        case 0x300:
            if (D_800EC410_game.room == ROOM_SNOWYA1) {
                func_8013FC18(dx, dz);
            }

            if ((p->stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_COVER) {
                p->moveX += dx / 2;
                p->moveY += dy / 2;
                p->moveZ += dz / 2;
            } else {
                p->moveX += dx;
                p->moveY += dy;
                p->moveZ += dz;
            }

            Camera_MoveCurrent_800476B0(dx, 0, dz);
            p = &D_800EC2A0_player;
            if ((p->stateFlags & PLAYER_CLASS_MASK) == PLAYER_CLASS_LEDGE) {
                if (Ground_GetHeight_80043420(p->posX + p->moveX, p->posY + p->moveY, p->posZ + p->moveZ) > p->posY + p->moveY) {
                    Player_SetState_80064268(PLAYER_STATE_JUMP);
                }
            }
            break;
        case 0x100:
            if ((p->stateFlags & PLAYER_CLASS_MASK) != PLAYER_CLASS_SWIM) {
                break;
            }
        default:
            D_800EC2A0_player.posX += dx;
            D_800EC2A0_player.posY += dy;
            D_800EC2A0_player.posZ += dz;
            Camera_MoveCurrent_800476B0(dx, dy, dz);
            break;
        }
    }

    q = &D_800F5AE0_rcCar;
    if (q->active == 0) {
        return 0;
    }

    if (q->posX < a->x - a->sizeX || a->x + a->sizeX < q->posX ||
        q->posZ < a->z - a->sizeZ || a->z + a->sizeZ < q->posZ ||
        q->posY < a->y - a->sizeY || a->y < q->posY) {
        return 0;
    }

    if (kind != 0x300 && kind != 0x800) {
        q->posX += dx;
        q->posY += dy;
        q->posZ += dz;
    }

    return 0;
}

// D_800B3404_roomObjHandlers[10] room-object handler: carries riders by the move since last frame (x/y/z - baseX/Y/Z), copies the unk2A-2E facing to Spike while he stands on it, then syncs the model and base.
s32 RoomObjKind0A_External_8008A9FC(RoomObj *obj, s16 id) {
    Vec3s move;

    move.x = obj->x - obj->baseX;
    move.y = obj->y - obj->baseY;
    move.z = obj->z - obj->baseZ;
    RoomObj_MoveRiders_8008AB4C(obj, &move, id);

    if (D_800EC2F8_playerFloorObj == id) {
        if ((obj->unk2A != 0) || (obj->unk2C != 0) || (obj->unk2E != 0)) {
            D_800EC2A0_player.dir.vx = obj->unk2A;
            D_800EC2A0_player.dir.vy = obj->unk2C;
            D_800EC2A0_player.dir.vz = obj->unk2E;
        }
    }

    if (obj->model >= 0) {
        D_800B4E24_roomModels[obj->model].posX = obj->x;
        D_800B4E24_roomModels[obj->model].posY = obj->y;
        D_800B4E24_roomModels[obj->model].posZ = obj->z;
    }

    obj->baseX = obj->x;
    obj->baseY = obj->y;
    obj->baseZ = obj->z;
    obj->areaMask = RoomObj_AreaMask_80088ACC(obj);
    return 0;
}

// D_800B3404_roomObjHandlers[11] room-object handler: stub that returns 0.
int RoomObjKind0B_None_8008AB44(void) {
    return 0;
}

// ---- Riders and spin -----------------------------------------------------

s32 RoomObj_MoveRiders_8008AB4C(RoomObj *obj, Vec3s *delta, s16 id) {
    s16 x;

    x = delta->x;
    if (abs(x) > 0x200) {
        return 0;
    }

    if (abs(delta->y) > 0x400) {
        return 0;
    }

    if (abs(delta->z) > 0x200) {
        return 0;
    }

    if (D_800EC2A0_player.floorObj == id) {
        D_800EC2A0_player.posX += x;
        D_800EC2A0_player.posY += delta->y;
        D_800EC2A0_player.posZ += delta->z;
        Camera_MoveCurrent_800476B0(delta->x, delta->y, delta->z);
    }

    if (D_800F5AE0_rcCar.floorObj == id) {
        D_800F5AE0_rcCar.posX += delta->x;
        D_800F5AE0_rcCar.posY += delta->y;
        D_800F5AE0_rcCar.posZ += delta->z;
    }

    return 0;
}

s32 RoomObj_RotateRiders_8008AC90(RoomObj *obj, SVECTOR *center, s16 id) {
    SVECTOR rel;
    SVECTOR delta;
    SVECTOR prev;

    if ((obj->shape & 0xF000) != ROOMOBJ_SHAPE_CYLINDER) {
        return 0;
    }

    if (D_800EC2A0_player.floorObj == id) {
        rel.vx = D_800EC2A0_player.posX - center->vx;
        rel.vy = D_800EC2A0_player.posY - center->vy;
        rel.vz = D_800EC2A0_player.posZ - center->vz;
        prev.vx = D_800EC2A0_player.posX;
        prev.vy = D_800EC2A0_player.posY;
        prev.vz = D_800EC2A0_player.posZ;
        RoomObj_RotateRiderPos_8008ADF4(obj, center, &rel, &D_800EC2A0_player.posX);
        delta.vx = D_800EC2A0_player.posX - prev.vx;
        delta.vy = D_800EC2A0_player.posY - prev.vy;
        delta.vz = D_800EC2A0_player.posZ - prev.vz;
        Camera_MoveCurrent_800476B0(delta.vx, delta.vy, delta.vz);
    }

    if (D_800F5AE0_rcCar.floorObj != id) {
        return 0;
    }

    rel.vx = D_800F5AE0_rcCar.posX - center->vx;
    rel.vy = D_800F5AE0_rcCar.posY - center->vy;
    rel.vz = D_800F5AE0_rcCar.posZ - center->vz;
    RoomObj_RotateRiderPos_8008ADF4(obj, center, &rel, &D_800F5AE0_rcCar.posX);
    return 0;
}

s32 RoomObj_RotateRiderPos_8008ADF4(RoomObj *obj, SVECTOR *center, SVECTOR *rel, s32 *out) {
    s32 ang;
    s32 c;
    s32 s;
    s32 tmp;

    if (obj->unk2C != 0) {
        ang = RoomObj_SpinDelta_8008B078(obj->unk2C, obj->unk36);
        c = rcos(ang);
        s = rsin(ang);
        out[0] = center->vx + (((rel->vx * c) - (rel->vz * s)) / 4096);
        out[2] = center->vz + (((rel->vx * s) + (rel->vz * c)) / 4096);
    } else if (obj->unk2A != 0) {
        ang = RoomObj_SpinDelta_8008B078(obj->unk2A, obj->unk36);
        c = rcos(ang);
        s = rsin(ang);
        tmp = center->vz + (((rel->vz * c) - (rel->vy * s)) / 4096);
        out[2] = tmp;

        if (tmp == center->vz + rel->vz) {
            if (rel->vz > 0) {
                out[2] = tmp + 1;
            } else {
                out[2] = tmp - 1;
            }
        }

        out[1] = center->vy + (((rel->vz * s) + (rel->vy * c)) / 4096);
    } else if (obj->unk2E != 0) {
        ang = RoomObj_SpinDelta_8008B078(obj->unk2E, obj->unk36);
        c = rcos(ang);
        s = rsin(ang);
        tmp = center->vx + (((rel->vx * c) - (rel->vy * s)) / 4096);
        out[0] = tmp;

        if (tmp == center->vx + rel->vx) {
            if (rel->vx > 0) {
                out[0] = tmp + 1;
            } else {
                out[0] = tmp - 1;
            }
        }

        out[1] = center->vy + (((rel->vx * s) + (rel->vy * c)) / 4096);
    }

    return 0;
}

// Angle step (0x1000 units) between spin phase `phase` and the previous phase (phase-1, or phase+1 when rate < 0) for spin rate `rate`; used by RoomObj_RotateRiderPos.
s32 RoomObj_SpinDelta_8008B078(s16 rate, s16 phase) {
    s32 prev;
    s32 cur;

    cur = (phase << 12) / rate;

    if (rate > 0) {
        prev = phase - 1;
        if (prev < 0) {
            prev += rate;
        }
    } else if (rate < 0) {
        prev = phase + 1;
        if (prev > rate) {
            prev -= rate;
        }
    }

    prev = (prev << 12) / rate;

    if (rate < 0) {
        prev = -prev;
        cur = -cur;
    }

    return cur - prev;
}

s32 RoomObj_SpinModel_8008B140(RoomObj *a) {
    SVECTOR v;
    RoomModel *n;

    n = D_800B4E24_roomModels;
    if ((n[a->model].model->flags & ROOMMODEL_MATRIX_TYPE_MASK) != ROOMMODEL_TYPE_OWN_MATRIX) {
        return -1;
    }

    if ((a->shape & 0xF000) == ROOMOBJ_SHAPE_CYLINDER) {
        if (a->unk2C != 0) {
            v.vy = (a->unk36 << 12) / a->unk2C;

            if (a->unk2C > 0) {
                v.vy = -v.vy;
            }

            v.vx = 0;
            v.vz = 0;
        } else if (a->unk2A != 0) {
            v.vx = (a->unk36 << 12) / a->unk2A;

            if (a->unk2A > 0) {
                v.vx = -v.vx;
            }

            v.vy = 0;
            v.vz = 0;
        } else if (a->unk2E != 0) {
            v.vz = (a->unk36 << 12) / a->unk2E;

            if (a->unk2E < 0) {
                v.vz = -v.vz;
            }

            v.vx = 0;
            v.vy = 0;
        } else {
            return 0;
        }

        RotMatrixZYX(&v, (MATRIX *)n[a->model].rotOrMtx);
        return 1;
    }

    return 0;
}

s32 RoomObj_StepSpin_8008B308(RoomObj *obj) {
    if ((obj->shape & 0xF000) != ROOMOBJ_SHAPE_CYLINDER) {
        return 0;
    }

    if (obj->unk2C != 0) {
        if (obj->unk2C > 0) {
            obj->unk36++;
            if (obj->unk36 > obj->unk2C) {
                obj->unk36 -= obj->unk2C;
            }
        } else if (obj->unk2C < 0) {
            obj->unk36--;
            if (obj->unk36 < obj->unk2C) {
                obj->unk36 -= obj->unk2C;
            }
        }
    } else if (obj->unk2A != 0) {
        if (obj->unk2A > 0) {
            obj->unk36++;
            if (obj->unk36 > obj->unk2A) {
                obj->unk36 -= obj->unk2A;
            }
        } else if (obj->unk2A < 0) {
            obj->unk36--;
            if (obj->unk36 < obj->unk2A) {
                obj->unk36 -= obj->unk2A;
            }
        }
    } else if (obj->unk2E != 0) {
        if (obj->unk2E > 0) {
            obj->unk36++;
            if (obj->unk36 > obj->unk2E) {
                obj->unk36 -= obj->unk2E;
            }
        } else if (obj->unk2E < 0) {
            obj->unk36--;
            if (obj->unk36 < obj->unk2E) {
                obj->unk36 -= obj->unk2E;
            }
        }
    }

    return 0;
}

// ---- Ground probes and links ---------------------------------------------

s32 RoomObj_ProbeGround_8008B484(RoomObj *box, s16 offX, s16 offZ, u16 *outY) {
    GroundHitU *hw;
    s16 *scr;
    s16 dx;
    s16 dz;
    s16 t;
    s16 va2;
    s16 va1;
    s16 va0;
    u16 tmp;

    #ifdef APE_NATIVE
    hw = (GroundHitU *)((uintptr_t)psx_scratchpad + 0x3F0);
    #else
    hw = (GroundHitU *)0x1F8003F0;
    #endif
    #ifdef APE_NATIVE
    scr = (s16 *)((uintptr_t)psx_scratchpad + 0x3C);
    #else
    scr = (s16 *)0x1F80003C;
    #endif

    dx = box->sizeX - 2;
    dz = box->sizeZ - 2;
    D_800EC410_game.queryMode = GAME_QUERY_PROBE;

    t = Ground_GetHeight_80043420(box->x + offX - dx, box->y, box->z + offZ + dz);
    scr[0] = t;

    if (t < box->y) {
        *outY = box->y;
        return 1;
    }

    if ((s16)hw->unk8 == 1 && hw->unk0 < 0) {
        scr[0] = 0x7FFF;
    }

    D_800EC410_game.queryMode = GAME_QUERY_PROBE;
    t = Ground_GetHeight_80043420(box->x + offX + dx, box->y, box->z + offZ + dz);
    scr[1] = t;

    if (t < box->y) {
        *outY = box->y;
        return 1;
    }

    if ((s16)hw->unk8 == 1 && hw->unk0 < 0) {
        scr[1] = 0x7FFF;
    }

    D_800EC410_game.queryMode = GAME_QUERY_PROBE;
    t = Ground_GetHeight_80043420(box->x + offX - dx, box->y, box->z + offZ - dz);
    scr[2] = t;

    if (t < box->y) {
        *outY = box->y;
        return 1;
    }

    if ((s16)hw->unk8 == 1 && hw->unk0 < 0) {
        scr[2] = 0x7FFF;
    }

    D_800EC410_game.queryMode = GAME_QUERY_PROBE;
    t = Ground_GetHeight_80043420(box->x + offX + dx, box->y, box->z + offZ - dz);
    scr[3] = t;

    if (t < box->y) {
        *outY = box->y;
        return 1;
    }

    if ((s16)hw->unk8 == 1 && hw->unk0 < 0) {
        scr[3] = 0x7FFF;
    }

    D_800EC410_game.queryMode = GAME_QUERY_PROBE;
    scr[4] = Ground_GetHeight_80043420(box->x + offX, box->y, box->z + offZ);
    if (scr[3] < box->y) {
        *outY = box->y;
        return 1;
    }

    if ((s16)hw->unk8 == 1 && hw->unk0 < 0) {
        scr[4] = 0x7FFF;
    }

    va2 = scr[1];

    if (scr[0] < scr[1]) {
        va2 = scr[0];
    }

    tmp = scr[3];

    if (scr[3] > scr[2]) {
        tmp = scr[2];
    }

    va1 = tmp;
    if (va2 < va1) {
        va1 = va2;
    }

    va0 = scr[4];

    if (va1 < scr[4]) {
        va0 = va1;
    }

    *outY = va0;
    return 0;
}

s32 RoomObj_RunLinks_8008B8D8(RoomObj *obj, s16 id) {
    s16 idx;
    s32 dist;
    LinkNode *node;

    idx = obj->link;
    if (idx < 0) {
        return 0;
    }

    {
        dist = Vec_Length_80046638(D_800EC2A0_player.posX - obj->x, D_800EC2A0_player.posY - obj->y, D_800EC2A0_player.posZ - obj->z);
        obj->flags &= ~ROOMOBJ_FLAG_LINK_TRIGGERED;
        do {
            node = &D_800F4410_gameHi.links[idx];
            switch (node->type) {
            case 0:
            case 1:
            case 2:
            case 4:
            case 6:
            case 7:
                break;
            case 3:
                RoomObj_LinkTrigger_8008BA60(obj, node, dist, id);
                break;
            case 5:
                if (node->letter == 0x50 && node->unk4 >= 0 && node->unk6 >= 0) {
                    if ((D_800F4410_gameHi.roomObjs[node->unk4].flags & ROOMOBJ_MODE_MASK) == ROOMOBJ_MODE_LINKS_ONLY) {
                        D_800F4410_gameHi.pathNodes[node->unk6].next = node->unk8;
                    } else {
                        D_800F4410_gameHi.pathNodes[node->unk6].next = node->unkA;
                    }
                }
                break;
            }

            idx = node->next;
        } while (idx >= 0);
    }

    return 0;
}

s32 RoomObj_LinkTrigger_8008BA60(RoomObj *a, LinkNode *n, s32 dist, s16 id) {
    s16 type;
    s16 kind;
    s32 lo;
    u16 st;
    s16 c;
    s16 m;
    s32 h;
    s16 v;

    type = a->kind & 0xFF;
    kind = a->kind & 0xF00;

    switch (n->letter) {
    case 'A':
        break;
    case 'M':
        if (D_800EC2A0_player.floorObj == id) {
            u16 st = a->flags;
            if ((st & ROOMOBJ_MODE_MASK) == ROOMOBJ_MODE_LINKS_ONLY &&
                (D_800EC2A0_player.stateFlags & PLAYER_CLASS_MASK) != PLAYER_CLASS_LEDGE) {
                a->flags = (st & ROOMOBJ_FLAG_NO_COLLISION) | ROOMOBJ_MODE_RUN;

                if (type == 0) {
                    a->unk1C = 0x20;
                    a->unk32 = n->unk4;
                    a->unk34 = st & ROOMOBJ_MODE_MASK;
                }
                break;
            }
            else if ((a->flags & ROOMOBJ_MODE_MASK) == ROOMOBJ_MODE_RUN && a->unk34 == 0 && type == 0) {
                a->flags = (a->flags & ROOMOBJ_FLAG_NO_COLLISION) | ROOMOBJ_MODE_LINKS_ONLY;
                a->unk1C = 0;
                a->unk34 = 0;
            }
            break;
        }

        lo = a->flags & ROOMOBJ_MODE_MASK;
        if (lo == ROOMOBJ_MODE_RUN && (type == 2 || type == 8 || type == 0xC) && a->unk32 == 0) {
            a->flags = (a->flags & ROOMOBJ_FLAG_NO_COLLISION) | ROOMOBJ_MODE_LINKS_ONLY;
        }
        break;
    case 'T':
        if (n->unk4 >= 0) {
            dist = Vec_Length_80046638(D_800EC410_game.roomObjs[n->unk4].x - a->x, D_800EC410_game.roomObjs[n->unk4].y - a->y, D_800EC410_game.roomObjs[n->unk4].z - a->z);
        }

        if (dist < n->unk6) {
            u16 st = a->flags;
            lo = st & ROOMOBJ_MODE_MASK;
            if (lo != ROOMOBJ_MODE_LINKS_ONLY) {
                break;
            }

            a->flags = (st & ROOMOBJ_FLAG_NO_COLLISION) | ROOMOBJ_MODE_RUN;

            if (type == 0) {
                a->unk1C = 0x20;
                a->unk32 = 0;
                a->unk34 = lo;
            }

            a->flags |= ROOMOBJ_FLAG_LINK_TRIGGERED;
            break;
        }

        lo = a->flags & (ROOMOBJ_MODE_MASK | ROOMOBJ_FLAG_LINK_TRIGGERED);
        if (lo == ROOMOBJ_MODE_RUN && (type == 2 || type == 8 || type == 0xC) && a->unk32 == 0) {
            a->flags = (a->flags & ROOMOBJ_FLAG_NO_COLLISION) | ROOMOBJ_MODE_LINKS_ONLY;
        }
        break;
    case 'C':
        if (n->unk4 < dist) {
            RoomObj_ResetToBase_8008BE94(a);
        }
        break;
    case 'S':
        st = a->flags;
        if ((st & ROOMOBJ_MODE_MASK) != ROOMOBJ_MODE_LINKS_ONLY) {
            break;
        }

        if ((D_800EC410_game.roomObjs[n->unk4].flags & ROOMOBJ_MODE_MASK) != ROOMOBJ_MODE_RUN) {
            break;
        }

        a->flags = (st & ROOMOBJ_FLAG_NO_COLLISION) | ROOMOBJ_MODE_RUN;

        if (type != 0) {
            break;
        }

        a->unk1C = 0x20;
        a->unk32 = n->unk6;
        a->unk34 = st & ROOMOBJ_MODE_MASK;
        break;
    case 'Z':
        if ((a->flags & ROOMOBJ_MODE_MASK) != ROOMOBJ_MODE_RUN) {
            break;
        }

        if (n->unk6 == 0 || (a->kind & 0xF00) == 0x600) {
            a->unk1C = n->unk4;
            break;
        }

        c = ++a->unk32;
        if (a->unk34 == 0) {
            if (c > (s16)n->unkA) {
                a->unk32 = 0;
                a->unk34 = 1;
            }

        zero:
            a->unk1C = 0;
            break;
        } else {
            if (c > (m = n->unk8)) {
                a->unk32 = 0;
                a->unk34 = 0;
                // shares the unk1C = 0 tail above; written out here it lands in this branch instead; needed for the byte match
                goto zero;
            } else {
                if (kind == 0x300) {
                    h = m / 2;
                    if (c < h) {
                        a->unk1C = n->unk4 * c / h;
                        break;
                    }

                    v = n->unk4 - n->unk4 * (c - h) / h;
                } else {
                    v = n->unk4;
                }

                a->unk1C = v;
                break;
            }
        }
        break;
    }

    return 0;
}

s32 RoomObj_ResetToBase_8008BE94(RoomObj *obj) {
    s32 idx;

    obj->flags = (obj->flags & ROOMOBJ_FLAG_NO_COLLISION) | ROOMOBJ_MODE_LINKS_ONLY;
    obj->x = obj->baseX;
    obj->y = obj->baseY;
    obj->z = obj->baseZ;
    idx = obj->model;
    if (idx >= 0) {
        D_800B4E24_roomModels[idx].posX = obj->x;
        D_800B4E24_roomModels[obj->model].posY = obj->y;
        D_800B4E24_roomModels[obj->model].posZ = obj->z;
        D_800B4E24_roomModels[obj->model].areaMask = 0xFFFF;
    }

    obj->unk32 = 0;
    obj->phase = 0;
    return 0;
}

s32 RoomObj_ProbePoint_8008BF2C(RoomObj *obj, SVECTOR *out) {
    out->vx = obj->x;
    out->vy = obj->y;
    out->vz = obj->z;

    if ((obj->shape & 0xF000) != ROOMOBJ_SHAPE_DIAGONAL) {
        return 0;
    }

    switch (obj->shape & 0xF00) {
    case 0x000:
        out->vx += obj->sizeX / 2;
        out->vz += obj->sizeZ / 2;
        break;
    case 0x400:
        out->vx += obj->sizeX / 2;
        out->vz -= obj->sizeZ / 2;
        break;
    case 0x800:
        out->vx -= obj->sizeX / 2;
        out->vz -= obj->sizeZ / 2;
        break;
    case 0xC00:
        out->vx -= obj->sizeX / 2;
        out->vz += obj->sizeZ / 2;
        break;
    }

    return 0;
}
