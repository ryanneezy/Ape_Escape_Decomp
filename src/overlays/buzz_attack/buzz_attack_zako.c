// buzz_attack_zako.c: the Buzz Attack races' enemy types 0x59 and 0x2F, 0x8013D770-0x8013DDD4,
// ZakoAI_Type59to5E_Update_8013D770 .. ZakoAI_Type2F_Update_8013DAEC in address order (3 functions). One of the
// developers' original files, recovered from the link layout: it starts right after the data of the object before
// it (0x8013D72C-0x8013D770): this linker places each object's rodata, data and bss right behind its code, as
// Sony's LIBMCX objects in bns.00E000 show, so data between two runs of code ends an object; it runs to the end of
// the overlay's code, where the data begins. Every object starts 16-aligned here, so only 1
// of its function starts could begin an object unseen (16-aligned, no padding before it); it shows nothing either
// way, so it is one file as far as the layout shows. The file name is ours: no string in the overlay names a source
// file. One setting builds the whole file: GCC 2.8.1 -O2 -G0 with gas.
#include "ctx.h"
#include "effect.h"
#include "zako.h"
#include "player.h"
#include "roomobj.h"
#include "collision.h"
#include "roommodel.h"
#include "libgte.h"
#include "game.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
s16 D_8013DEC8[] = {
    30, 192, 12079, 48, 0, 43, 37, 96, 96, 96, 40, 3, 2, 9, 256, 128, 128, 64, 256, 128, 35, 30, 24, 19, 128, 64,
    128, 128, 128, 64, 2, 30, 14, 12, 36, 3686, 3686, 24, 3686, 3686, 3686, 23, 0, 9, 0, 3, 4, 0,
};
s16 D_8013DE84[] = {
    30, 192, 12079, 48, 0, 43, 37, 96, 96, 96, 40, 3, 1, 35, 6, 6, 19, 32, 16, 32, 22, 32, 16, 2, 10, 8, 12, 23, 0,
    4, 0, 3, 4, 0,
};
s16 D_8013DE34[] = {
    30, 30840, 16191, 48, 0, 43, 37, 96, 96, 96, 39, 9, 9, 80, 40, 20, 10, 80, 40, 35, 60, 80, 15, 0, 0, 0, 2, 3,
    2, 2, 2, 1, 36, 3686, 3686, 12, 3, 3, 4, 0,
};
s16 *D_8013DF28_type2FFlameEffect[3] = { D_8013DE34, D_8013DE84, D_8013DEC8 };
RingEffect D_8013DDE0_type2FRingEffect = {
    { 0 }, 0, 0, 0, 32, 30, 0, 0, 0x7C2C, 0, 136, 39, 27, 5263440, { 0 }, 263172, 0, 34, 28, 20, 0, 0, 0, 0, 0,
};

// ---- Zako types 0x59-0x5E -------------------------------------------------

// Draws nothing but a shadow: a hit sphere and the shadow sit 797 units from the zako, at an angle that follows the
// animation frame; plays SE 0x81 every 0x16 frames while Spike is within 0x400 of home.
// Main's ZakoAI_Type59to5E runs this for types 0x59-0x5E at levels 7 and 14; types 0x59-0x5B take the branch below.
void ZakoAI_Type59to5E_Update_8013D770(Zako *obj) {
    VECTOR v;
    s32 a;
    s32 s;
    s32 c;
    s32 t;

    if (!((obj->flags.w >> 3) & 1)) {
        obj->shadowSize = 0x3C;
        obj->turnSpeed = 0x5B;
        obj->radius = 100;
        // bit 14 stays a number: a zako is not a net target, so nothing reads it (from the code)
        obj->collFlags = COLLSHAPE_FLAG_PUSHES_PLAYER | 0x4000 | COLLSHAPE_KNOCK_SLIDE | 1;
        obj->attack = 0;
        obj->posY = obj->homeY - 0xD7;
        obj->flags.w |= ZAKO_FLAG_WIDE_CULL;
        obj->anim = 0;
        obj->flags.w &= ~ZAKO_FLAG_HITTABLE;
        obj->animFrame = obj->animTable[0].start;

        if ((u8)(obj->type - 0x59) < 3) {
            obj->flags.w |= ZAKO_FLAG_ORBIT_REV;
            obj->animFrame = (obj->animTable[obj->anim].start + obj->animTable[obj->anim].end) >> 1;
        } else {
            obj->flags.w &= ~ZAKO_FLAG_ORBIT_REV;
        }

        Obj_Countdown_800558AC(obj, 0);
        obj->flags.w |= ZAKO_FLAG_INIT;
    }

    Zako_EmptyStub_80058154(obj, obj->radius);

    if (obj->countdown != 0) {
        obj->countdown--;
    } else {
        Obj_Countdown_800558AC(obj, 0x16);

        if (Player_WithinXZ_80057114(obj->homeX, obj->homeZ, 0x400) != 0) {
            Obj_PlaySE_80055424(obj, 0x81);
        }
    }

    if ((obj->flags.w >> 19) & 1) {
        t = obj->animFrame - 2;
        if (t < obj->animTable[obj->anim].start) {
            s32 d = obj->animTable[obj->anim].start - t;
            s32 n = obj->animTable[obj->anim].end + 1;
            t = n - d;
        }

        obj->animFrame = t;
    }

    if (!((obj->flags.w >> 2) & 1)) {
        a = ((obj->animFrame - obj->animTable[obj->anim].start) << 12) / (obj->animTable[obj->anim].end - obj->animTable[obj->anim].start + 1);
        a = (a + 0x5FA) % 4096;
        s = (rcos(a) * 797) >> 12;
        c = (rsin(a) * 797) >> 12;
        Zako_AddHitSphereNear_80058240(obj, 0x78, obj->posX + s, obj->posY, obj->posZ + c, 1, 0x203);
        v.vx = obj->posX + s;
        v.vy = obj->posY;
        v.vz = obj->posZ + c;
        #ifdef APE_NATIVE
        Shadow_Draw_8001F624((s32 *)&v, Ground_GetHeight_80043420(v.vx, v.vy, v.vz), 100, *(s32 *)((uintptr_t)psx_scratchpad + 0x3FC));
        #else
        Shadow_Draw_8001F624((s32 *)&v, Ground_GetHeight_80043420(v.vx, v.vy, v.vz), 100, *(s32 *)0x1F8003FC);
        #endif
    }
}

// ---- Zako type 0x2F -------------------------------------------------------

void ZakoAI_Type2F_PlaySENear_8013DAA0(Zako *z, s32 se) {
    if (Player_WithinXZ_80057114(z->posX, z->posZ, 0xA00) != 0) {
        Obj_PlaySE_80055424(z, se);
    }
}

void ZakoAI_Type2F_Update_8013DAEC(Zako *z) {
    SVECTOR pos;
    s32 i;

    if (((z->flags.w >> 3) & 1) == 0) {
        z->shadowSize = 0x32;
        z->turnSpeed = 0x5B;
        z->attack = 0x201;
        z->collFlags = -0x7DFE;
        z->height = 1;
        z->radius = 1;
        Zako_PlaceRandomAroundHome_80056D00(z, 100);
        z->velY = -0x78 - (s32)((((D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1) >> 8) * 5U) >> 5);
        z->posY += 100;
        z->anim = 0;
        z->animFrame = z->animTable[0].start;
        z->flags.w |= ZAKO_FLAG_INIT;
    }

    z->velY += 4;
    Obj_ApplyVelocity_80055510(z);

    if (((z->flags.w >> 2) & 1) == 0) {
        pos.vx = z->posX;
        pos.vy = z->posY;
        pos.vz = z->posZ;
        Zako_AddHitSphereNear_80058240(z, 100, z->posX, z->posY, z->posZ, z->attack, z->collFlags);
        Effect_SpawnFrom_8006974C(0xC8, (Vec3s *)&pos, D_8013DF28_type2FFlameEffect, 0);
        Effect_SpawnFrom_8006974C(0xC8, (Vec3s *)&pos, D_8013DF28_type2FFlameEffect, 0);

        if ((((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 7) == 0) {
            Effect_SpawnFrom_8006974C(0xC9, (Vec3s *)&pos, D_8013DF28_type2FFlameEffect, 0);
        }
    }

    if (z->countdown == 0) {
        if (z->homeY < z->posY) {
            pos.vx = z->posX;
            pos.vy = z->homeY;
            pos.vz = z->posZ;
            Effect_SpawnRings_800702E4(&pos, &D_8013DDE0_type2FRingEffect, 1, 0, 0);
            Effect_SpawnRings_800702E4(&pos, (RingEffect *)D_800B1FFC_explosionDisc, 1, 0, 0);

            for (i = 0; i < 16; i++) {
                Effect_SpawnFrom_8006974C(0xCA, (Vec3s *)&pos, D_8013DF28_type2FFlameEffect, 0);
            }

            Zako_PlaceRandomAroundHome_80056D00(z, 300);
            z->velZ = 0;
            z->velX = 0;
            z->posY = z->homeY;
            z->velY = -0x78 - (s32)((((D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1) >> 8) * 5U) >> 5);
            Obj_Countdown_800558AC(z, 0x1E);
            ZakoAI_Type2F_PlaySENear_8013DAA0(z, 0x94);
            ZakoAI_Type2F_PlaySENear_8013DAA0(z, 0x43);
        }
    } else {
        z->countdown--;
    }
}
