// item.c: the room's pickups (D_800BF060_items, 32 slots: spawned from the room's .ITM file, dropped
// by defeated enemies, collected on contact, drawn), 0x80083540-0x80084988, Items_SpawnRoom ..
// Room_EmptyStub in address order. One of the developers' original files, under their own name: its
// error text reads "item.c: sight_idx overflow". Recovered from the link layout: nop padding closes the
// text on both sides (2 words after Pause_DrawVolumeBar, 2 before Save_ClearCoins at 0x80084990), and
// its rodata starts with that string on a padded 16-byte boundary at D_800A6240_strItemSightOverflow; its data
// (D_800B2962_dropTables) and bss (D_800BF060_items) are its own.
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_RotTransPers
#include "ctx.h"
#include "game.h"
#include "player.h"
#include "rccar.h"
#include "gadget.h"
#include "collision.h"
#include "effect.h"
#include "matrix.h"
#include "roommodel.h"
#include "libc.h"
#include "libgte.h"
#include "card.h"
#include "hud.h"

// Declared as returning s32 and taking v0 as void *, sxy as s32 *, p as s32 * and flag as s32 * (Sony's declaration in
// libgte.h: s32 RotTransPers(SVECTOR *v0, s32 *sxy, s32 *p, s32 *flag)): the shipped code in this file needs it.
extern s32 RotTransPers(void *, s32 *, s32 *, s32 *);

// One record of the room's .ITM file.
typedef struct {
    u16 type;
    s16 x;
    s16 y;
    s16 z;
    u8 pad8[8];
} ItemFileRec;

// The room's .ITM file (Game.itemData).
typedef struct {
    u16 magic0;                         // ".I" (0x492E) of the ".ITM" header
    u16 magic1;                         // "TM" (0x4D54)
    u16 count;                          // records that follow
    u16 unk6;
    ItemFileRec recs[1];
} ItemFileHdr;

// A pickup: D_800BF060_items[32], 0x18 bytes each; D_800BF360_risingCoin, the slot after them, is the
// coin drawn rising over Spike after a coin is collected.
typedef struct Item {
    CollisionShape *obj;                // 0x00 collision shape (Collision_AllocShape) while Spike or the RC car is near
    s16 x;                              // 0x04
    s16 y;                              // 0x06
    s16 z;                              // 0x08
    u8 type;                            // 0x0A item type (ITEM_*); 0 = free slot; picks the model
    u8 rotY;                            // 0x0B Y rotation, << 6 in the draw (Matrix_RotateY_80014770)
    s16 vx;                             // 0x0C
    s16 vy;                             // 0x0E
    s16 vz;                             // 0x10
    s16 gy;                             // 0x12 ground height under it (Ground_GetHeight - 0x40) in ITEM_STATE_FALLING
    u8 state;                           // 0x14
    u8 age;                             // 0x15 frames since spawn
    u8 count;                           // 0x16 countdown of ITEM_STATE_COLLECTED and ITEM_STATE_VANISHING
    u8 timer;                           // 0x17 counts down from 0xF0 in ITEM_STATE_ON_GROUND; the item is removed at 0; blinks while 1..45
} Item;

// Item.state, seen on energy chips in Fossil Field room 0x01: two dropped by a type 0x03's defeat (its life written 1
// by hand, then one Stun Club hit, the club put in Spike's hand by a RAM write, cookies held at 5 by hand), and three
// placed ones (two single chips, one 5-chip) that Spike was placed 100 above by hand, one at a time (he dropped onto
// each: PLAYER_STATE_FALL, then 0x25). Seen in RAM only; the chip counter showed on screen after the first.
#define ITEM_STATE_FALLING 0            // dropped: from the defeat's row, 34 and 32 VSyncs: each rose 80 and 58 in y,
                                        // fell, bounced and moved 48 and 286 in x/z; from the code it lands when its
                                        // bounce is small or after 90 updates. Placed items skip it (from the code)
#define ITEM_STATE_ON_GROUND 1          // still; the dropped ones' timer 240 to 0, the slot freed 480 VSyncs after
                                        // they landed; the placed ones' timer stayed 0 (no time-out, from the code)
#define ITEM_STATE_COLLECTED 2          // from one or two rows after the chip counter rose, 18 VSyncs each: rose 308
                                        // in y and came back 20
#define ITEM_STATE_VANISHING 3          // 16 VSyncs each, unmoved (from the code it spins); then the slot freed

void Items_Spawn_80083914(s32 type, SVECTOR *pos, s32 mode, s32 slot);
void Items_DrawModel_800846B0(s32 model, Item *item);
void Items_DrawEnvModel_800847A8(s32 model, Item *item);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
Item D_800BF060_items[32];
Item D_800BF360_risingCoin;
u8 D_800BF398_itemFromRoom[32];
u32 D_800BF378_itemsCollected[8];
char D_800A6240_strItemSightOverflow[] = "item.c: sight_idx overflow\n";
u8 D_800B2970_lifeDropCooldown = 3;
u8 D_800B2971_itemsSpawningRoom = 0;
// set 0 by Items_SpawnRoom_80083540; nothing reads it
extern u8 D_800BF375;
// an index into D_800B2962_dropTables, not a table
u8 D_800BF3B8_dropTable;
u8 D_800B29E0_stageDropTable[] = {
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
extern u8 D_800B2962_dropTables[][5][5];
u8 D_800B2974_dropKinds[] = {
    3, 5, 1, 7, 2, 0, 0, 0, 0, 0, 15, 30, 50, 0, 0, 5, 6, 10, 100, 100, 77, 41, 17, 0, 0, 0, 20, 20, 0, 0, 3, 3, 3,
    40, 45, 50, 55, 60, 7, 7, 7, 7, 7, 30, 25, 20, 15, 10, 20, 20, 20, 20, 20, 3, 3, 3, 3, 3, 60, 65, 70, 70, 75,
    19, 19, 19, 19, 19, 15, 10, 5, 5, 0, 5, 5, 5, 5, 5, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 20, 25, 25, 30, 30, 40, 30,
    30, 25, 25, 20, 25, 25, 25, 25, 20, 20, 20, 20, 20,
};
extern s32 D_800EC088_fogStart;

// Data other files use too (declared in their headers), defined in the file that owns it.
u8 D_800B2972_coinRiseTimer = 0;

// Spawns the room's pickups (the developers' "item.c") from its item file
// D_800EC410_game+0x8250, whose header must read ".I" "TM". Items whose bit is set in
// D_800BF378_itemsCollected[sight_idx] are skipped. "sight_idx" (their error text:
// "item.c: sight_idx overflow") is the room's index within its level, room id -
// Stage_FirstRoom_8009772C(level), and must be < 8.
// A 3 x s16 position on the stack (6 bytes, not an 8-byte SVECTOR: the frame layout depends on it).
void Items_SpawnRoom_80083540(void) {
    Vec3s pos;
    ItemFileHdr *h;
    ItemFileRec *rec;
    s32 i;
    s32 idx;
    u32 bits;

    h = (ItemFileHdr *)D_800EC410_game.itemData;
    rec = h->recs;

    for (i = 0x1F; i >= 0; i--) {
        D_800BF060_items[i].type = 0;
        D_800BF398_itemFromRoom[i] = 0;
    }

    if (D_800EC410_game.itemData == (ItemFileHdr *)PSX_RAM_PTR(0x80154000)) {
        return;
    }

    if (h->magic0 != 0x492E) {
        return;
    }

    if (h->magic1 != 0x4D54) {
        return;
    }

    *(u8 *)h = 0x78;
    idx = D_800EC410_game.room - Stage_FirstRoom_8009772C(D_800EC410_game.stage);
    if (idx >= 8) {
        printf(D_800A6240_strItemSightOverflow);
        idx = 0;
    }

    bits = D_800BF378_itemsCollected[idx];
    D_800B2971_itemsSpawningRoom = 1;

    for (i = 0; i < h->count; i++, rec++) {
        if (rec->type == 0xFF) {
            break;
        }

        pos.x = rec->x;
        pos.y = rec->y;
        pos.z = rec->z;

        if (!(bits & 1)) {
            if (rec->type == 4) {
                if (Save_RoomCoinTaken_800849D4(D_800EC410_game.room) == 0) {
                    Items_Spawn_80083914(ITEM_COIN, (SVECTOR *)&pos, 0, i);
                    D_800BF398_itemFromRoom[i] = 1;
                }
            } else {
                Items_Spawn_80083914(rec->type, (SVECTOR *)&pos, 0, i);
                D_800BF398_itemFromRoom[i] = 1;
            }
        }

        bits >>= 1;
    }

    D_800BF3B8_dropTable = D_800B29E0_stageDropTable[D_800EC410_game.stage];
    if (D_800BF3B8_dropTable >= 5) {
        D_800BF3B8_dropTable = 4;
    }

    D_800B2970_lifeDropCooldown = 3;
    D_800B2972_coinRiseTimer = 0;
    D_800BF375 = 0;
    D_800B2971_itemsSpawningRoom = 0;
}

void Items_SetCollider_800837B0(Item *item) {
    item->obj->x = item->x;
    item->obj->y = item->y;
    item->obj->z = item->z;
    item->obj->attack = item->type;
    item->obj->flags = 0;
    item->obj->radius = 0x80;
}

// Items_Drop reroll for rolled kind 7: 3 unless the Slingshot is owned (gadgets+0xA4 = D_800F5284_gadgetsOwned & 8, bit 3), else Slingshot special ammo 6 or 7 at random (D_800AE9D0_rand1 LCG).
s32 Items_RollAmmoDrop_8008380C(void) {
    s32 ret;
    u32 val;
    u8 bit;

    ret = 7;
    val = (D_800AE9D0_rand1 * 5) + 1;
    bit = (val >> 8) & 1;
    D_800AE9D0_rand1 = val;

    if (!(D_800F5284_gadgetsOwned & 8)) {
        return 3;
    }

    if (bit != 0) {
        ret = 6;
    }

    return ret;
}

// Item-drop reroll for rolled kind 2: returns 5 while D_800B2970_lifeDropCooldown is nonzero (it is set to 9 on a fresh roll and Items_Drop counts it down); on a fresh roll returns 5 with a chance that grows with D_800EC410_game.lives (capped at 10), else 2.
s32 Items_RollLifeDrop_80083860(void) {
    s32 ret;
    u16 rnd;
    u8 count;
    s32 lvl;
    s32 hp;

    ret = 2;
    rnd = (D_800AE9D2_rand2 * 5) + 1;
    count = ((((u32)rnd >> 8) * 25) >> 6) + 1;
    D_800AE9D2_rand2 = rnd;
    hp = D_800EC410_game.lives;

    if (D_800B2970_lifeDropCooldown != 0) {
        return 5;
    }

    D_800B2970_lifeDropCooldown = 9;

    if (hp > 0) {
        lvl = 10;

        if (hp < 11) {
            lvl = hp;
        }
    } else {
        lvl = 1;
    }

    if (count < (lvl - 1) * 10) {
        ret = 5;
    }

    return ret;
}

void Items_Spawn_80083914(s32 type, SVECTOR *pos, s32 mode, s32 slot) {
    Item *e;
    s32 i;

    i = 0x1F;
    e = D_800BF060_items;
    for (; i >= 0; i--, e++) {
        if (slot >= 0) {
            e = &D_800BF060_items[slot];
        } else if (e->type != 0) {
            continue;
        }

        e->type = type;
        e->age = 0;
        e->obj = 0;
        e->rotY = ((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x1F;
        e->state = ITEM_STATE_FALLING;
        e->timer = 0;

        switch (mode) {
        case 0:
        default:
            e->x = pos->vx;
            e->y = pos->vy;
            e->z = pos->vz;
            e->vz = 0;
            e->vy = 0;
            e->vx = 0;
            e->state = ITEM_STATE_ON_GROUND;
            break;
        case 1:
            e->x = pos->vx + rcos(((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 4) & 0xFF0) / 16;
            e->y = pos->vy;
            e->z = pos->vz + rsin(((D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1) >> 4) & 0xFF0) / 16;
            e->vy = 0xC;
            e->vz = 0;
            e->vx = 0;
            break;
        case 2:
            e->x = pos->vx;
            e->y = pos->vy;
            e->z = pos->vz;
            e->vz = 0;
            e->vx = 0;
            e->vy = -0x3E;
            break;
        case 3:
            e->x = pos->vx;
            e->y = pos->vy;
            e->z = pos->vz;
            e->vx = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x1F) - 0x10;
            e->vz = (((D_800AE9D2_rand2 = D_800AE9D2_rand2 * 5 + 1) >> 8) & 0x1F) - 0x10;
            e->vy = -0x1F - (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 0x1F);
            break;
        }

        return;
    }
}

void Items_Drop_80083B78(s32 type, void *pos, s32 spawnMode, s32 mode) {
    u8 cum[5];
    s32 count;
    s32 i;
    u8 acc;
    u16 rnd;
    s32 kind;
    u8 *p;
    u8 *row;
    u8 *q;

    count = 1;

    if (mode == 0) {
        kind = type;

        if (D_800B2971_itemsSpawningRoom == 0 && Stage_IsTimed_80097758() != 0) {
            kind = 3;
        }
    } else {
        acc = 0;

        if (mode == 1) {
            mode = D_800BF3B8_dropTable;
        }

        i = 0;
        q = cum;
        row = D_800B2962_dropTables[mode][0];
        p = row + D_800EC388_playerCookies;

        for (; i < 5; i++) {
            acc = q[i] = acc + *p;
            p += sizeof D_800B2962_dropTables[0][0]; // the same column of the next row
        }

        kind = 1;
        rnd = D_800AE9D2_rand2 * 5 + 1;
        acc = ((((u32)rnd >> 8) * 25) >> 6) + 1;
        D_800AE9D2_rand2 = rnd;

        for (i = 0; i < 5; i++) {
            if (acc < cum[i]) {
                kind = D_800B2974_dropKinds[i];
                break;
            }
        }

        if (kind == 7) {
            kind = Items_RollAmmoDrop_8008380C();
        } else if (kind == 2) {
            kind = Items_RollLifeDrop_80083860();
        } else if (kind == 3) {
            count = (((D_800AE9D0_rand1 = D_800AE9D0_rand1 * 5 + 1) >> 8) & 1) + 2;
        }

        if (D_800B2970_lifeDropCooldown != 0) {
            D_800B2970_lifeDropCooldown--;
        }

        if (Stage_IsTimed_80097758() != 0) {
            kind = 3;
            count = 2;
        }
    }

    for (; count > 0; count--) {
        Items_Spawn_80083914(kind, pos, spawnMode, -1);
    }
}

#define ABSLT(a, b) (((d = (a) - (b)) >= 0) ? (d < 0x200) : ((b) - (a) < 0x200))

void Items_Update_80083D88(void) {
    Item *e;
    Player *pl;
    RCCar *p2;
    s32 i;
    s32 j;
    s32 near;
    s32 t;
    s32 yy;
    s32 d;

    i = 0x1F;
    e = D_800BF060_items;
    pl = &D_800EC2A0_player;
    p2 = &D_800F5AE0_rcCar;

    for (; i >= 0; i--, e++) {
        if (e->type == 0) {
            continue;
        }

        if (e->state < ITEM_STATE_COLLECTED) {
            near = 0;

            if (ABSLT(pl->posX, e->x) && ABSLT(pl->posZ, e->z) && ABSLT(pl->posY, (yy = e->y + 0x80))) {
                near = 1;
            }

            if (p2->active != 0 && !near) {
                if (ABSLT(p2->posX, e->x) && ABSLT(p2->posZ, e->z) && ABSLT(p2->posY, (yy = e->y + 0x80))) {
                    near = 1;
                }
            }

            if (e->obj == 0) {
                if (near) {
                    if ((e->obj = Collision_AllocShape_80072280()) != 0) {
                        Items_SetCollider_800837B0(e);

                        if (Collision_Set_80071EA4(COLLISION_ITEM, e->obj, 0) < 0) {
                            Collision_FreeShape_80072334(e->obj);
                            e->obj = 0;
                        }
                    }
                }
            } else if (!near) {
                Collision_FreeShape_80072334(e->obj);
                Collision_Remove_80072078(e->obj);
                e->obj = 0;
            }
        }

        if (e->obj != 0) {
            switch (e->obj->contact >> 28) {
            case 0:
                break;
            case CONTACT_PLAYER:
            case 2:
            case 3:
            case 4:
            case CONTACT_NET:
            case CONTACT_HIT_BY_ATTACK:
            case 12:
            case 13:
                Collision_FreeShape_80072334(e->obj);
                Collision_Remove_80072078(e->obj);
                e->obj = 0;
                t = e->type;
                e->state = ITEM_STATE_COLLECTED;
                e->vy = -0x50;
                e->count = 10;
                e->timer = 0;

                if (t == ITEM_LIFE || t == ITEM_COIN) {
                    Effect_SpawnGlow_8006EDD8((Bytes8 *)&e->x, 4, 0x200, 0);
                    Effect_Spawn_80069918(EFFECT_FLASH_YELLOW_2, &e->x);
                    Effect_Spawn_80069918(EFFECT_RAYS_2, &e->x);

                    for (j = 0; j < 0x14; j++) {
                        Effect_Spawn_80069918(0x25, &e->x);
                    }

                    if (e->type == ITEM_COIN) {
                        D_800B2972_coinRiseTimer = 0x20;
                        e->type = 0;
                        Countdown_SetCoin_80098478();
                    }
                } else {
                    Effect_Spawn_80069918(EFFECT_STAR_BURST, &e->x);
                }
                break;
            }
        }

        if (e->type == 0) {
            continue;
        }

        switch (e->state) {
        case ITEM_STATE_FALLING:
            e->x += e->vx;
            e->y += e->vy;
            e->z += e->vz;
            e->vy += 7;
            e->gy = Ground_GetHeight_80043420(e->x, e->y, e->z) - 0x40;
            if (e->y >= e->gy) {
                if (e->y - e->gy >= 0x81 && (e->vx | e->vz) != 0) {
                    e->x -= e->vx;
                    e->z -= e->vz;
                    e->vx = -e->vx / 2;
                    e->vz = -e->vz / 2;
                } else {
                    e->y = e->gy;
                    e->vy = -e->vy / 3;
                    if (e->vy >= -0xE) {
                        e->state = ITEM_STATE_ON_GROUND;
                        e->timer = 0xF0;
                    }
                }

                Effect_Spawn_80069918(EFFECT_PUFF_SMALL, &e->x);
            }

            if (e->age >= 0x5A) {
                e->state = ITEM_STATE_ON_GROUND;
                e->timer = 0xF0;
            }
            break;
        case ITEM_STATE_ON_GROUND:
            if (e->timer != 0) {
                if (--e->timer == 0) {
                    e->type = 0;

                    if (e->obj != 0) {
                        Collision_FreeShape_80072334(e->obj);
                        Collision_Remove_80072078(e->obj);
                        e->obj = 0;
                    }
                }
            }
            break;
        case ITEM_STATE_COLLECTED:
            e->y += e->vy;
            e->vy += 0xC;

            if (--e->count == 0) {
                e->state = ITEM_STATE_VANISHING;
                e->count = 8;
            }
            break;
        case ITEM_STATE_VANISHING:
            e->rotY += e->count;

            if (--e->count == 0) {
                e->type = 0;
                Effect_Spawn_80069918(EFFECT_STAR_BURST_2, &e->x);
            }
            break;
        }

        if (e->type == 0) {
            continue;
        }

        if (e->state < ITEM_STATE_COLLECTED && e->obj != 0) {
            e->obj->x = e->x;
            e->obj->y = e->y;
            e->obj->z = e->z;
        }

        e->age++;
        e->rotY++;
    }
}

void Items_Draw_8008442C(void) {
    #ifdef APE_NATIVE
    return; // TEMP: skip items draw (crashes on 64-bit) until model overlay is fixed
    #endif
    Vec3s pos;
    s32 sxy;
    s32 ignored;
    Item *e;
    Item *q;
    s32 max;
    s32 i;
    s32 depth;
    s32 n;
    s32 sx;
    s32 sy;

    max = 0x800;
    if (D_800EC088_fogStart < max) {
        max = D_800EC088_fogStart;
    }

    i = 0x1F;
    e = D_800BF060_items;
    for (; i >= 0; i--, e++) {
        if (e->type == 0) {
            continue;
        }

        if (e->timer >= 1 && e->timer <= 45 && !(e->timer & 1)) {
            continue;
        }

        SetRotMatrix(&D_800E7980_viewMatrix);
        SetTransMatrix(&D_800E7980_viewMatrix);
        depth = RotTransPers(&e->x, &sxy, &ignored, &ignored);
        if (depth > max || depth <= 0) {
            continue;
        }

        sy = sxy;
        sx = (s16)sy;
        if (sx < -0x20 || sx > 0x1A0) {
            continue;
        }

        sy >>= 16;

        if (sy < -0x20) {
            continue;
        }

        if (sy > 0x120) {
            continue;
        }

        switch (e->type) {
        case ITEM_COIN:
            Items_DrawEnvModel_800847A8(0xD, e);
            break;
        case ITEM_COOKIE:
            Items_DrawModel_800846B0(0xE, e);
            break;
        case ITEM_ENERGY_CHIP:
            Items_DrawEnvModel_800847A8(0xF, e);
            break;
        case ITEM_FLASH_BULLET:
            Items_DrawModel_800846B0(0x12, e);
            break;
        case ITEM_GUIDED_BULLET:
            Items_DrawModel_800846B0(0x13, e);
            break;
        case ITEM_LIFE:
            Items_DrawModel_800846B0(0x11, e);
            break;
        case ITEM_ENERGY_CHIP_5:
            Items_DrawEnvModel_800847A8(0x10, e);
            break;
        }
    }

    if (D_800B2972_coinRiseTimer != 0) {
        q = &D_800BF360_risingCoin;
        n = D_800B2972_coinRiseTimer;
        q->rotY = n * 4;
        pos.x = D_800EC2A0_player.posX;
        pos.y = D_800EC2A0_player.posY + (s16)(n * 8 - 0x200);
        pos.z = D_800EC2A0_player.posZ;

        if ((n & 7) == 0) {
            Effect_Spawn_80069918(EFFECT_STAR_BURST_2, &pos);
        }

        q->x = pos.x;
        q->y = pos.y;
        q->z = pos.z;
        Items_DrawEnvModel_800847A8(0xD, q);
        D_800B2972_coinRiseTimer--;
    }
}

void Items_UpdateAndDraw_80084668(void) {
    if (D_800EC410_game.freezeFlags == 0) {
        Items_Update_80083D88();
    }

    Items_Draw_8008442C();
}

void Items_DrawModel_800846B0(s32 model, Item *item) {
    MATRIX mtx;
    GadgetModel *entry;
    s32 *verts;

    Matrix_Identity_8004639C(&mtx);
    mtx.t[0] = item->x;
    mtx.t[1] = item->y;
    mtx.t[2] = item->z;
    Matrix_RotateY_80014770(item->rotY << 6, &mtx);
    CompMatrix(&D_800E7980_viewMatrix, &mtx, &mtx);
    entry = &D_800F4CF0_itemModels[model];
    if (entry->model->projToScratch != 0) {
        #ifdef APE_NATIVE
        verts = (s32 *)((uintptr_t)psx_scratchpad + 0x80);
        #else
        verts = (s32 *)0x1F800080;
        #endif
    } else {
        verts = D_800E7DC0_projVerts;
    }

    Model_ProjectRigid_800161E0(entry, &mtx, verts);
    Model_Draw_80017CF4(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, verts, (BoundModel *)entry);
}

// Items_Draw's second model path: like Items_DrawModel_800846B0 but draws through Model_EnvMapUVsRigid_80016D80 / Model_DrawEnvMap_8001CE74 (the path Pause_DrawWobbleModel_800829C0 uses); used for item types 3, 4, 5 and the rising coin D_800BF360_risingCoin.
void Items_DrawEnvModel_800847A8(s32 model, Item *item) {
    MATRIX mtx;
    GadgetModel *entry;
    void *verts;

    Matrix_Identity_8004639C(&mtx);
    mtx.t[0] = item->x;
    mtx.t[1] = item->y;
    mtx.t[2] = item->z;
    Matrix_RotateY_80014770(item->rotY << 6, &mtx);
    CompMatrix(&D_800E7980_viewMatrix, &mtx, &mtx);
    entry = &D_800F4CF0_itemModels[model];
    if (entry->model->projToScratch != 0) {
        #ifdef APE_NATIVE
        verts = (void *)((uintptr_t)psx_scratchpad + 0x80);
        #else
        verts = (void *)0x1F800080;
        #endif
    } else {
        verts = D_800E7DC0_projVerts;
    }

    Model_ProjectRigid_800161E0(entry, &mtx, verts);
    Model_EnvMapUVsRigid_80016D80(entry);
#ifdef APE_NATIVE
    *(u8 *)((uintptr_t)psx_scratchpad + 0x3F4) = 2;
#else
    *(u8 *)0x1F8003F4 = 2;
#endif
    Model_DrawEnvMap_8001CE74(D_800EC418_gameOt, verts, (BoundModel *)entry);
}

void Items_ClearCollected_80084894(void) {
    s32 i;

    i = 7;
    do {
        D_800BF378_itemsCollected[i] = 0;
        i -= 1;
    } while (i >= 0);
}

// On leaving a room (Room_StoreStateOnExit): stores a 32-bit mask in
// D_800BF378_itemsCollected[sight_idx] with bit i set when item slot i
// (D_800BF060_items) is empty or did not come from the room's item file.
void Items_StoreCollected_800848BC(void) {
    s32 idx;
    s32 i;
    s32 bits;

    idx = D_800EC410_game.room - Stage_FirstRoom_8009772C(D_800EC410_game.stage);
    if (idx >= 8) {
        printf(D_800A6240_strItemSightOverflow);
        idx = 0;
    }

    bits = 0;

    for (i = 0x1F; i >= 0; i--) {
        bits <<= 1;

        if ((D_800BF060_items[i].type == 0) || (D_800BF398_itemFromRoom[i] == 0)) {
            bits |= 1;
        }
    }

    D_800BF378_itemsCollected[idx] = bits;
}

// Empty stub; Room_RestoreStateOnEnter_800973C0 calls it.
void Room_EmptyStub_80084980(void) {
}
