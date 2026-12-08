// ground.c: the floor height queries (the floor grid's nodes, the room objects and the area boxes under a
// point, and the per-shape height tests of D_800AF260_groundShapes: flat, strips, slopes, diagonals, round,
// rings, ramps, curved ramps, half cylinders, lying tubes), 0x8004D8E0-0x8005059C, Ground_FindFloor ..
// Collision_OverlapsHeight in address order. One of the developers' original files, recovered from the
// link layout: nop padding closes the text on both sides (2 words after Camera_CallMotionHook, 1 before
// Zako_IsNotPlacedType at 0x800505A0), its data starts on a 16-byte boundary after 8 bytes of pad
// (D_800AF260_groundShapes) and its rodata (from 0x800A4EB0), data and bss (D_800B8DB0_groundGrid,
// D_800B8DB4_groundNodes) are its own.
// These functions are declared below with the call types this file's shipped code needs, not from their headers.
#define DECLARES_Collision_ShapeFilter_80079A88
#include "ctx.h"
#include "game.h"
#include "roomobj.h"
#include "collision.h"
#include "libc.h"
#include "libgte.h"
#include "matrix.h"

// Declared as taking shape as s16 (the definition takes s32): the shipped code in this file needs it.
s32 Collision_ShapeFilter_80079A88(s16 shape, s16 flagged);

#define ABS(x) ((x) < 0 ? -(x) : (x))

// A shape's half-size, as the shape tests take it (RoomObj.sizeX/Y/Z, GroundNode.box).
typedef struct GroundBox {
    s16 sizeX;                          // half-width (radius for round shapes)
    s16 sizeY;                          // height (size[1]); returned as the box top offset
    s16 sizeZ;                          // half-depth
} GroundBox;

// An x/z point (a curved ramp's corner).
typedef struct PointXZ {
    s32 x;
    s32 z;
} PointXZ;

// A node of the floor grid (D_800B8DB4_groundNodes = Game.floorNodes, 20 bytes each); a grid cell
// (D_800B8DB0_groundGrid) holds the index of its lowest node, and nodes chain upward through next.
typedef struct GroundNode {
    s16 x;                              // 0x00 x in 512-unit cells
    s16 y;                              // 0x02 y in 512-unit cells (the node's level)
    s16 z;                              // 0x04 z in 512-unit cells
    GroundBox box;                      // 0x06 the shape's half-size and height
    s16 colFlags;                       // 0x0C collision flags, COLFLAG_* (roomobj.h)
    s16 surface;                        // 0x0E surface code
    s16 next;                           // 0x10 the next node up in the cell, < 0 = none
    u8 type;                            // 0x12 low byte of the shape word: the groundShapes index
    u8 pad13;
} GroundNode;

// What the last floor query hit (D_800AF3C4_hitRecord).
typedef struct {
    s16 source;                         // 0x00 -1 no floor node or room object found (Ground_GetHeight_80043420 resets it; it is left as 0/1 when the heightmap beats the one found), 0 floor node, 1 room object (Ground_FindFloor_8004D8E0)
    s16 index;                          // 0x02 index of the room object or grid node
    u16 shape;                          // 0x04 shape word
    u16 kind;                           // 0x06 RoomObj.kind; 0 for a floor node or the heightmap
    u16 colFlags;                       // 0x08 colFlags of the room object / floor node; for source -1 the heightmap cell word >> 16, bits 0-4 cleared when the point is above the ground (Ground_GetHeight_80043420)
    u16 surface;                        // 0x0A surface code
    u16 slopeX;                         // 0x0C ground slope along x
    u16 slopeZ;                         // 0x0E ground slope along z
} GroundHit;

// Room_AreaAt_80079858's output box (D_800AF3C8_areaResult).
typedef struct {
    u8 pad[0xA];
    s16 y;                              // 0x0A the area box y
    u8 padC[4];
    s16 sizeY;                          // 0x10 the area box sizeY
} AreaResult;

// A shape test of D_800AF260_groundShapes: nonzero when the point is on the shape; *height in, the height out.
typedef s32 (*GroundShapeFn)(s16 shape, GroundBox *box, Vec3i *pos, s32 *height);

// D_800A4ED0_diagonalOrients: the orientation word of each diagonal sub-shape.
typedef struct {
    s32 unk0;
    s32 unk4;
    s32 unk8;
    s32 unkC;
} DiagonalOrients;

// Ground_TestShape_8004F8A4's result: the shape's vertical span.
typedef struct ShapeSpan {
    s32 y;                              // the shape's base y (obj y, minus out[1] for shapes 0x40-0x43)
    s32 height;                         // height of the shape
} ShapeSpan;

// Ground_TestShape_8004F8A4's arguments to the shape test, on the stack.
typedef struct {
    s16 unk00[3];
    u16 rot[3];
    s32 unk0C[3];
    s32 out[2];
    s32 pos[3];
} ShapeQuery;

s32 Ground_RoomObjHeight_8004DF58(RoomObj *o, s32 x, s32 y, s32 z);
s32 Ground_RingObjHeight_8004F458(RoomObj *obj, Vec3i *pos, s32 *height);
s32 Ground_RampObjTest_8004F534(RoomObj *obj, Vec3i *pos, s32 *height);
s32 Ground_CurvedRampQuadrant_8004FCAC(RoomObj *o, Vec3i *p, s32 m, s16 *out);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern GroundNode *D_800B8DB4_groundNodes;
s16 *D_800B8DB0_groundGrid;
s32 D_800AF3CC_groundSlopeX = 0;
s32 D_800AF3D0_groundSlopeZ = 0;
#ifdef APE_NATIVE
GroundHit *D_800AF3C4_hitRecord = NULL;
AreaResult *D_800AF3C8_areaResult = NULL;
#else
GroundHit *D_800AF3C4_hitRecord = (GroundHit *)0x1F8003F0;
AreaResult *D_800AF3C8_areaResult = (AreaResult *)0x1F8003D4;
#endif
extern GroundShapeFn D_800AF260_groundShapes[];
DiagonalOrients D_800A4ED0_diagonalOrients = { 0, 1024, 2048, 3072 };

s32 Ground_FindFloor_8004D8E0(s32 x, s32 y, s32 z) {
    s32 out[2];
    Vec3i pos;
    s32 floor;
    s16 bestNode;
    s32 c38;
    s32 c3C;
    s32 c40;
    s32 c44;
    s32 hx;
    s32 hz;
    s32 gx;
    s32 gz;
    s32 ny;
    s32 k;
    s32 idx;
    s32 found;
    s32 dist;
    s32 prev;
    s32 best;
    s16 bestObj;
    s32 mask;
    s16 i;
    s16 t;
    s32 ty;
    RoomObj *o;
    s32 r;
    s32 d;
    s32 w;

    Ground_CountQuery_80071D80();
    bestNode = -1;
    hx = D_800EC410_game.gridHalfX;
    if (!(-hx < x && x < hx && -(hz = D_800EC410_game.gridHalfZ) < z && z < hz)) {
        D_800EC410_game.queryMode = GAME_QUERY_NORMAL;
        D_800EC410_game.skipAreaFloor = 0;
        return 0x7FFF;
    }

    floor = 0x7FFF;

    if (y <= 0) {
        D_800AF3D0_groundSlopeZ = 0;
        D_800AF3CC_groundSlopeX = 0;
        c3C = 0;
        c38 = 0;
        c44 = 0;
        c40 = 0;
        D_800B8DB4_groundNodes = (GroundNode *)D_800EC410_game.floorNodes;
        D_800B8DB0_groundGrid = D_800EC410_game.floorGrid;
        gx = (x + hx) / 512;
        gz = (z + hz) / 512;
        ny = -y / 512;
        pos.y = y;
        pos.x = (x + hx) - gx * 512 - 0x100;
        pos.z = (z + hz) - gz * 512 - 0x100;
        k = D_800B8DB0_groundGrid[D_800EC410_game.gridW * gz + gx];
        if (k >= 0) {
            idx = k;
            found = -1;
            dist = 0x200;

            if (D_800B8DB4_groundNodes[idx].y <= ny) {
                for (;;) {
                    for (;;) {
                        ty = D_800B8DB4_groundNodes[idx].type;
                        out[0] = -(D_800B8DB4_groundNodes[idx].y << 9);
                        if (D_800AF260_groundShapes[ty](ty, &D_800B8DB4_groundNodes[idx].box, &pos, out) == 0) {
                            if (D_800B8DB4_groundNodes[idx].y < ny) {
                                break;
                            }

                            // goto done leaves both node loops; a break plus a test after the outer loop adds a compare; needed for the byte match
                            goto done;
                        }

                        dist = out[0];
                        bestNode = idx;
                        found = D_800B8DB4_groundNodes[idx].y;

                        if (D_800B8DB4_groundNodes[idx].next < 0) {
                            break;
                        }

                        t = (dist < 0x200) ? 1 : dist / 512;
                        if (found + t != D_800B8DB4_groundNodes[D_800B8DB4_groundNodes[idx].next].y) {
                            break;
                        }

                        if (dist <= 0x100) {
                            break;
                        }

                        idx = D_800B8DB4_groundNodes[idx].next;
                    }

                    idx = D_800B8DB4_groundNodes[idx].next;
                    if (idx < 0) {
                        break;
                    }

                    if (ny < D_800B8DB4_groundNodes[idx].y) {
                        break;
                    }
                }
            }

        done:
            if (found >= 0) {
                floor = -(found << 9) - dist;
                c38 = D_800AF3CC_groundSlopeX;
                c3C = D_800AF3D0_groundSlopeZ;
            }
        }
    }

    prev = 0x7FFF;
    best = prev;

    if (found >= 0 && floor < y) {
        y = floor;
    }

    bestObj = -1;
    mask = RoomObj_QuadrantBit_80088A94(x, z);

    for (;;) {
        for (i = D_800EC410_game.roomObjCount - 1; i >= 0; i--) {
            o = (RoomObj *)(i * 0x38 + PTOI(s32, D_800EC410_game.roomObjs));
            if (!(o->areaMask & mask)) continue;

            if (D_800EC410_game.floorIgnoreObj == i) continue;

            if (o->flags & ROOMOBJ_FLAG_NO_COLLISION) continue;
            r = Ground_RoomObjHeight_8004DF58(o, x, y, z);
            if (r == 0) continue;
            d = D_800EC410_game.roomObjs[i].y - r;
            if (d < best) {
                c40 = D_800AF3CC_groundSlopeX;
                c44 = D_800AF3D0_groundSlopeZ;
                bestObj = i;
                best = d;
                if (best < y) {
                    y = best - 0x20;
                }
                break;
            }
        }

        if (best == prev) {
            break;
        }

        prev = best;
    }

    if (D_800EC410_game.skipAreaFloor == 0) {
        Room_AreaAt_80079858(x, y, z);

        if (D_800EC410_game.areaObj >= 0) {
            w = D_800EC410_game.roomObjs[D_800EC410_game.areaObj].kind & 0xF00;
            if (w == 0x400 || w == 0x500) {
                d = D_800AF3C8_areaResult->y - D_800AF3C8_areaResult->sizeY;
                if (d < best) {
                    bestObj = D_800EC410_game.areaObj;
                    best = d;
                    c40 = 0;
                    c44 = 0;
                }
            }
        }
    }

    D_800EC410_game.queryMode = GAME_QUERY_NORMAL;
    D_800EC410_game.skipAreaFloor = 0;

    if (best < floor && bestObj >= 0) {
        D_800AF3C4_hitRecord->source = 1;
        D_800AF3C4_hitRecord->index = bestObj;
        D_800AF3C4_hitRecord->shape = D_800EC410_game.roomObjs[bestObj].shape;
        D_800AF3C4_hitRecord->kind = D_800EC410_game.roomObjs[bestObj].kind;
        D_800AF3C4_hitRecord->colFlags = D_800EC410_game.roomObjs[bestObj].colFlags;
        D_800AF3C4_hitRecord->surface = D_800EC410_game.roomObjs[bestObj].surface;
        D_800AF3C4_hitRecord->slopeX = c40;
        D_800AF3C4_hitRecord->slopeZ = c44;
        return best;
    }

    if (best < floor || bestNode < 0) {
        return 0x7FFF;
    }

    D_800AF3C4_hitRecord->source = 0;
    D_800AF3C4_hitRecord->index = bestNode;
    D_800AF3C4_hitRecord->shape = *(u16 *)&D_800B8DB4_groundNodes[bestNode].type;
    D_800AF3C4_hitRecord->kind = 0;
    D_800AF3C4_hitRecord->colFlags = D_800B8DB4_groundNodes[bestNode].colFlags;
    D_800AF3C4_hitRecord->surface = D_800B8DB4_groundNodes[bestNode].surface;
    D_800AF3C4_hitRecord->slopeX = c38;
    D_800AF3C4_hitRecord->slopeZ = c3C;
    return floor;
}

// RoomObj fields as Ground_RoomObjHeight_8004DF58, Ground_RampObjTest_8004F534, Ground_RampObjHeight_8004F568, Ground_CurvedRampHeight_8004F9A4, Ground_CurvedRampQuadrant_8004FCAC, Ground_CurvedRampCentre_8004FE68 and Ground_HalfPlaneGate_8004FF40 use them:
//   sizeX: the ramp half-length (along x for 0x4A/0x4C, along z otherwise); the curved ramp's radius
//   sizeY: height at the high end; the curved ramp's end height
//   sizeZ: half the height at the low end (sizeZ * 2)
//   shape: its low byte is the sub-shape
//   baseX (+0x24): band parameter of the curved ramp: the band test uses sizeX - baseX as half-width around radius sizeX + baseX from the corner (so it spans 2*baseX .. 2*sizeX); a per-shape use of the slot
//   baseY (+0x26): ramp height at the start (ang[0]) of the quarter turn: the height is baseY + (sizeY - baseY) * (angle % 0x400) / 0x400, and min(baseY, sizeY) is the band's thickness
//   The Vec3i query point the tests take is absolute, or relative to the object's centre, per test.
//   unk2C: compared with 0 (sub-shapes 0x4A/0x4C) or 0x5A (0x4B/0x4D) to pick which end of the ramp is high (a facing in degrees: unverified); RoomObj +0x2C is the per-kind unk2C
s32 Ground_RoomObjHeight_8004DF58(RoomObj *o, s32 x, s32 y, s32 z) {
    Vec3i v;
    s32 out[2];
    Vec3i n;
    SVECTOR sv;
    s16 k;
    s32 r;

    if (Collision_ShapeFilter_80079A88(o->shape, o->colFlags & COLFLAG_SHAPE_FILTER) == 0) {
        return 0;
    }

    switch (o->shape & 0xF000) {
    case ROOMOBJ_SHAPE_CYLINDER:
    case 0x9000:
        k = o->shape & 0xFF;
        if (k == 0x36 || k == 0x44 || (k >= 0x4E && k < 0x52)) {
            if (k != 0x44) {
                return 0;
            }

            v.x = x;
            v.y = y;
            v.z = z;

            if ((k >= 0x4E && k < 0x52) && Ground_HalfPlaneGate_8004FF40(o, &v) == 0) {
                return 0;
            }

            if (Ground_RingObjHeight_8004F458(o, &v, out) == 0) {
                return 0;
            }

            D_800AF3CC_groundSlopeX = 0;
            D_800AF3D0_groundSlopeZ = 0;
            return out[0];
        }

        if ((k >= 0x46 && k < 0x4A)) {
            v.x = x;
            v.y = y;
            v.z = z;
            n.x = 0;
            n.y = 0;
            n.z = 0;
            r = Ground_CurvedRampHeight_8004F9A4(o, &v, &n, (s16 *)&sv);
            if (r < 0) {
                return 0;
            }

            D_800AF3CC_groundSlopeX = sv.vx;
            D_800AF3D0_groundSlopeZ = sv.vy;
            return r;
        }

        if ((k >= 0x24 && k < 0x26)) {
            v.x = x - o->x;
            v.z = z - o->z;
            v.y = y - o->y;

            if (Ground_ShapeHalfCylinder_8004FFE8(k, (GroundBox *)&o->sizeX, &v, out) == 0) {
                return 0;
            }

            return out[0];
        }

        if ((k >= 0x53 && k < 0x55)) {
            v.x = x - o->x;
            v.z = z - o->z;
            v.y = y - o->y;

            if (Ground_LyingTubeHeight_800500F8(k, (GroundBox *)&o->sizeX, &v, out) == 0) {
                return 0;
            }

            return out[0];
        }

        if (k == 0x52) {
            return 0;
        }

        if (Vec_Length_80046638(o->x - x, 0, o->z - z) >= o->sizeX || o->y < y) {
            return 0;
        }

        D_800AF3CC_groundSlopeX = 0;
        D_800AF3D0_groundSlopeZ = 0;
        return o->sizeY;
    case ROOMOBJ_SHAPE_RAMP_WALL:
        if ((u32)((o->shape & 0xFF) - 0x4A) < 4) {
            v.x = x;
            v.y = y;
            v.z = z;

            if (Ground_RampObjTest_8004F534(o, &v, out) == 0) {
                return 0;
            }

            D_800AF3CC_groundSlopeX = 0;
            D_800AF3D0_groundSlopeZ = 0;
            return out[0];
        }

        return 0;
    case ROOMOBJ_SHAPE_PROFILED_BOX:
    case ROOMOBJ_SHAPE_DIAGONAL:
        if (o->x + o->sizeX < x || x < o->x - o->sizeX ||
            o->z + o->sizeZ < z || z < o->z - o->sizeZ || o->y < y) {
            return 0;
        }

        v.x = x - o->x;
        v.z = z - o->z;
        v.y = y;
        k = o->shape & 0xFF;
        out[0] = o->y;
        if (D_800AF260_groundShapes[k](k, (GroundBox *)&o->sizeX, &v, out) == 0) {
            return 0;
        }

        return out[0];
    default:
        if (o->x + o->sizeX < x || x < o->x - o->sizeX ||
            o->z + o->sizeZ < z || z < o->z - o->sizeZ) {
            return 0;
        }

        if (o->y < y) {
            return 0;
        }

        D_800AF3CC_groundSlopeX = 0;
        D_800AF3D0_groundSlopeZ = 0;
        return o->sizeY;
    }
}

s32 Ground_ShapeFlat_8004E35C(s16 shape, GroundBox *box, Vec3i *pos, s32 *height) {
    s16 x;
    s16 y;

    *height = 0;

    switch (shape) {
    case 0x3C:
        x = 0;
        y = -box->sizeZ;
        break;
    case 0x3D:
        x = -box->sizeX;
        y = 0;
        break;
    case 0x3E:
        x = 0;
        y = box->sizeZ;
        break;
    case 0x3F:
        x = box->sizeX;
        y = 0;
        break;
    default:
        x = 0;
        y = 0;
        break;
    }

    if ((pos->x < x - box->sizeX) || (x + box->sizeX < pos->x) ||
        (pos->z < y - box->sizeZ) || (y + box->sizeZ < pos->z) ||
        (box->sizeX == 0) || (box->sizeZ == 0)) {
        return 0;
    }

    *height = box->sizeY;
    D_800AF3D0_groundSlopeZ = 0;
    D_800AF3CC_groundSlopeX = 0;
    return 1;
}

// D_800AF260_groundShapes shapes 3-6, 0x2A-0x2D (0x4A-0x4D fall through): 0x80-wide strips along x or z (or both near the centre) at height size[1]; solid only while Game.queryMode == 1 (probe)
s32 Ground_ShapeProbeStrip_8004E464(s16 shape, GroundBox *size, Vec3i *pos, s32 *out) {
    s16 dir;
    s32 x;
    s32 z;

    *out = 0;

    if (D_800EC410_game.queryMode != GAME_QUERY_PROBE) {
        return 0;
    }

    if (shape == 3 || shape == 5) {
        dir = 2;
    } else if (shape == 6 || shape == 4) {
        dir = 1;
    } else {
        x = pos->x;
        if (x < 0) {
            x = -x;
        }

        if (x < 0x41) {
            z = pos->z;
            if (z < 0) {
                z = -z;
            }

            if (z < 0x41) {
                dir = 3;
                goto check; // skips the switch; an if/else around it computes z early (byte match)
            }
        }

        switch (shape) {
        case 0x2A:
            dir = (pos->z > pos->x) ? 1 : 2;
            break;
        case 0x2B:
            dir = (-pos->x < pos->z) ? 2 : 1;
            break;
        case 0x2C:
            dir = (pos->z > pos->x) ? 2 : 1;
            break;
        case 0x2D:
            dir = (-pos->x < pos->z) ? 1 : 2;
            break;
        }
    }
check:
    if (dir == 1) {
        if ((pos->x + 0x40) >= 0x81U || size->sizeZ < pos->z || pos->z < -size->sizeZ) {
            return 0;
        }
    } else if (dir == 2) {
        if ((pos->z + 0x40) >= 0x81U || size->sizeX < pos->x || pos->x < -size->sizeX) {
            return 0;
        }
    }

    *out = size->sizeY;
    return 1;
}

// D_800AF260_groundShapes shapes 0x2E-0x35: like Ground_ShapeProbeStrip_8004E464 but the strip or corner is offset 0x100 from the centre; solid only while Game.queryMode == 1 (probe)
s32 Ground_ShapeProbeStripOffset_8004E65C(s16 shape, GroundBox *box, Vec3i *pos, s32 *height) {
    s16 dir;
    s16 offx;
    s16 offz;

    *height = 0;

    if (D_800EC410_game.queryMode != GAME_QUERY_PROBE) {
        return 0;
    }

    switch (shape) {
    case 0x2E:
        offx = -0x100;
        dir = 2;
        break;
    case 0x2F:
        offz = -0x100;
        dir = 1;
        break;
    case 0x30:
        offx = 0x100;
        dir = 2;
        break;
    case 0x31:
        offz = 0x100;
        dir = 1;
        break;
    case 0x32:
        offx = offz = -0x100;
        if (offz + 0x40 >= pos->x && pos->x >= offz - 0x40 && offx + 0x40 >= pos->z && pos->z >= offx - 0x40) {
            dir = 3;
        } else {
            dir = (pos->z > pos->x) ? 1 : 2;
        }
        break;
    case 0x33:
        offz = -0x100;
        offx = 0x100;
        if (offz + 0x40 >= pos->x && pos->x >= offz - 0x40 && offx + 0x40 >= pos->z && pos->z >= offx - 0x40) {
            dir = 3;
        } else {
            dir = (-pos->x < pos->z) ? 2 : 1;
        }
        break;
    case 0x34:
        offx = offz = 0x100;
        if (offz + 0x40 >= pos->x && pos->x >= offz - 0x40 && offx + 0x40 >= pos->z && pos->z >= offx - 0x40) {
            dir = 3;
        } else {
            dir = (pos->z > pos->x) ? 2 : 1;
        }
        break;
    case 0x35:
        offz = 0x100;
        offx = -0x100;
        if (offz + 0x40 >= pos->x && pos->x >= offz - 0x40 && offx + 0x40 >= pos->z && pos->z >= offx - 0x40) {
            dir = 3;
        } else {
            dir = (-pos->x < pos->z) ? 1 : 2;
        }
        break;
    }

    if (dir == 1) {
        if (offz + 0x40 < pos->x || pos->x < offz - 0x40 || box->sizeZ < pos->z || pos->z < -box->sizeZ) {
            return 0;
        }
    } else if (dir == 2) {
        if (offx + 0x40 < pos->z || pos->z < offx - 0x40 || box->sizeX < pos->x || pos->x < -box->sizeX) {
            return 0;
        }
    }

    *height = box->sizeY;
    return 1;
}

// D_800AF260_groundShapes shapes 0x37-0x3A: inside the box and |Collision_DiagonalDistance(shape | D_800A4ED0_diagonalOrients[shape - 0x37])| <= 0x40 -> height size[1]; only while Game.queryMode == 1 (probe)
s32 Ground_ShapeProbeDiagonal_8004E918(s16 shape, GroundBox *box, VECTOR *pos, s32 *height) {
    s32 orients[4];
    u8 foot[16];
    SVECTOR origin;
    u8 *p;
    s32 dist;

    *(DiagonalOrients *)orients = D_800A4ED0_diagonalOrients;
    p = (u8 *)orients;
    *height = 0;

    if (D_800EC410_game.queryMode == GAME_QUERY_PROBE) {
        if (pos->vx < -box->sizeX) {
            return 0;
        }

        if (box->sizeX < pos->vx) {
            return 0;
        }

        if (pos->vz < -box->sizeZ) {
            return 0;
        }

        if (box->sizeZ < pos->vz) {
            return 0;
        }

        {
            s32 a;
            s32 idx;
            s32 *q;
            a = shape << 16;

            if (pos) {
                a >>= 16;
            } else {
                a >>= 16;
            }

            idx = a - 0x37;
            q = (s32 *)(p + idx * 4);
            origin.vz = 0;
            origin.vy = 0;
            origin.vx = 0;
            dist = Collision_DiagonalDistance_80077518(a | *q, pos, &origin, (VECTOR *)foot);
        }

        if (dist < 0) {
            dist = -dist;
        }

        if (dist < 0x41) {
            *height = box->sizeY;
            return 1;
        }
    }

    return 0;
}

s32 Ground_ShapeSlope45_8004EA3C(s16 shape, GroundBox *size, Vec3i *pos, s32 *out) {
    s32 old;
    s32 t;

    old = *out;
    *out = 0;

    if (pos->x < -size->sizeX || size->sizeX < pos->x ||
        pos->z < -size->sizeZ || size->sizeZ < pos->z) {
        return 0;
    }

    switch (shape) {
    case 7:
        *out = pos->z + 0x100;
        D_800AF3D0_groundSlopeZ = -0x200;
        D_800AF3CC_groundSlopeX = 0;
        break;
    case 9:
        *out = -pos->z + 0x100;
        D_800AF3D0_groundSlopeZ = 0x200;
        D_800AF3CC_groundSlopeX = 0;
        break;
    case 10:
        *out = pos->x + 0x100;
        D_800AF3CC_groundSlopeX = -0x200;
        D_800AF3D0_groundSlopeZ = 0;
        break;
    case 8:
        *out = -pos->x + 0x100;
        D_800AF3CC_groundSlopeX = 0x200;
        D_800AF3D0_groundSlopeZ = 0;
        break;
    case 64:
        if (pos->y < old - (pos->z + 0x100)) {
            *out = size->sizeY;
            D_800AF3CC_groundSlopeX = 0;
            D_800AF3D0_groundSlopeZ = 0;
            out[1] = pos->z + 0x100;
            return 1;
        }

        return 0;
    case 66:
        if (pos->y < old - (0x100 - pos->z)) {
            *out = size->sizeY;
            D_800AF3CC_groundSlopeX = 0;
            D_800AF3D0_groundSlopeZ = 0;
            out[1] = -pos->z + 0x100;
            return 1;
        }

        return 0;
    case 67:
        if (pos->y < old - (pos->x + 0x100)) {
            *out = size->sizeY;
            t = pos->x;
            D_800AF3CC_groundSlopeX = 0;
            D_800AF3D0_groundSlopeZ = 0;
            t += 0x100;
            out[1] = t;
            return 1;
        }

        return 0;
    case 65:
        if (pos->y < old - (0x100 - pos->x)) {
            *out = size->sizeY;
            t = -pos->x;
            D_800AF3CC_groundSlopeX = 0;
            D_800AF3D0_groundSlopeZ = 0;
            t += 0x100;
            out[1] = t;
            return 1;
        }

        return 0;
    }

    return 1;
}

s32 Ground_ShapeRound_8004EC5C(s16 shape, GroundBox *size, Vec3i *pos, s32 *out) {
    s32 height;

    *out = 0;

    if (((u16) (shape - 0x46)) < 4U) {
        return 0;
    }

    if (((u16) (shape - 0x24)) < 2U) {
        if (Ground_ShapeHalfCylinder_8004FFE8(shape, size, pos, &height) != 0) {
            *out = height;
            return 1;
        }

        // jumps into the radius check below; written as early returns the 0x52 and 0x53/0x54
        // tests merge into one range test. Needed for the byte match
        goto check;
    } else if (((u16) (shape - 0x53)) >= 2U) {
        if (shape != 0x52) {
        check:
            if (Vec_Length_80046638(pos->x, 0, pos->z) < size->sizeX) {
                D_800AF3D0_groundSlopeZ = 0;
                D_800AF3CC_groundSlopeX = 0;
                *out = size->sizeY;
                return 1;
            }
        }
    }

    return 0;
}

s32 Ground_ShapeSlopeHalf_8004ED50(s16 shape, GroundBox *size, Vec3i *pos, s32 *out) {

    if (pos->x < -size->sizeX || size->sizeX < pos->x ||
        pos->z < -size->sizeZ || size->sizeZ < pos->z) {
        return 0;
    }

    *out = 0;

    switch (shape) {
    case 0xB:
    case 0xC:
        *out = pos->z / 2 - 0xA80 + (shape << 8);
        D_800AF3D0_groundSlopeZ = -0x100;
        D_800AF3CC_groundSlopeX = 0;
        break;
    case 0xF:
    case 0x10:
        *out = (shape << 8) - (pos->z / 2 + 0xE80);
        D_800AF3D0_groundSlopeZ = 0x100;
        D_800AF3CC_groundSlopeX = 0;
        break;
    case 0x11:
    case 0x12:
        *out = pos->x / 2 - 0x1080 + (shape << 8);
        D_800AF3CC_groundSlopeX = -0x100;
        D_800AF3D0_groundSlopeZ = 0;
        break;
    case 0xD:
    case 0xE:
        *out = (shape << 8) - (pos->x / 2 + 0xC80);
        D_800AF3CC_groundSlopeX = 0x100;
        D_800AF3D0_groundSlopeZ = 0;
        break;
    }

    return 1;
}

s32 Ground_ShapeSlopeQuarter_8004EEB4(s16 shape, GroundBox *size, Vec3i *pos, s32 *out) {
    *out = 0;

    if (pos->x < -size->sizeX || size->sizeX < pos->x ||
        pos->z < -size->sizeZ || size->sizeZ < pos->z) {
        return 0;
    }

    switch (shape) {
    case 0x13:
    case 0x14:
    case 0x15:
    case 0x16:
        *out = pos->z / 4 - 0x940 + (shape << 7);
        D_800AF3D0_groundSlopeZ = -0x80;
        D_800AF3CC_groundSlopeX = 0;
        break;
    case 0x1B:
    case 0x1C:
    case 0x1D:
    case 0x1E:
        *out = (shape << 7) - (pos->z / 4 + 0xD40);
        D_800AF3D0_groundSlopeZ = 0x80;
        D_800AF3CC_groundSlopeX = 0;
        break;
    case 0x1F:
    case 0x20:
    case 0x21:
    case 0x22:
        *out = pos->x / 4 - 0xF40 + (shape << 7);
        D_800AF3CC_groundSlopeX = -0x80;
        D_800AF3D0_groundSlopeZ = 0;
        break;
    case 0x17:
    case 0x18:
    case 0x19:
    case 0x1A:
        *out = (shape << 7) - (pos->x / 4 + 0xB40);
        D_800AF3CC_groundSlopeX = 0x80;
        D_800AF3D0_groundSlopeZ = 0;
        break;
    }

    return 1;
}

s32 Ground_ShapeSlopeBox_8004F020(s16 shape, GroundBox *size, Vec3i *pos, s32 *out) {
    s16 h;

    if (pos->x < -size->sizeX || size->sizeX < pos->x ||
        pos->z < -size->sizeZ || size->sizeZ < pos->z) {
        return 0;
    }

    *out = 0;

    if (size->sizeX < 0x41 || size->sizeZ < 0x41) {
        *out = size->sizeY;
        D_800AF3CC_groundSlopeX = 0;
        D_800AF3D0_groundSlopeZ = 0;
        return 1;
    }

    switch (shape) {
    case 0x55:
        h = size->sizeY / 2;
        *out = h + h * pos->z / size->sizeZ;
        D_800AF3CC_groundSlopeX = 0;
        D_800AF3D0_groundSlopeZ = (-size->sizeY << 9) / (size->sizeZ * 2);
        break;
    case 0x57:
        h = size->sizeY / 2;
        *out = h - h * pos->z / size->sizeZ;
        D_800AF3CC_groundSlopeX = 0;
        D_800AF3D0_groundSlopeZ = (size->sizeY << 9) / (size->sizeZ * 2);
        break;
    case 0x58:
        h = size->sizeY / 2;
        *out = h + h * pos->x / size->sizeX;
        D_800AF3D0_groundSlopeZ = 0;
        D_800AF3CC_groundSlopeX = (-size->sizeY << 9) / (size->sizeX * 2);
        break;
    case 0x56:
        h = size->sizeY / 2;
        *out = h - h * pos->x / size->sizeX;
        D_800AF3D0_groundSlopeZ = 0;
        D_800AF3CC_groundSlopeX = (size->sizeY << 9) / (size->sizeX * 2);
        break;
    }

    return 1;
}

// D_800AF260_groundShapes shapes 0x26-0x29: inside the box and Collision_DiagonalDistance_80077518(shape | D_800A4ED0_diagonalOrients[shape - 0x26]) <= 0 -> height box[1], slope 0: the part of the box on one side of a diagonal
s32 Ground_ShapeDiagonalHalf_8004F350(s16 shape, GroundBox *box, VECTOR *pos, s32 *height) {
    DiagonalOrients orients;
    u8 foot[16];
    SVECTOR origin;
    u8 *p;

    orients = D_800A4ED0_diagonalOrients;
    p = (u8 *)&orients;
    *height = 0;

    if (pos->vx < -box->sizeX) {
        return 0;
    }

    if (pos->vx > box->sizeX) {
        return 0;
    }

    if (pos->vz < -box->sizeZ) {
        return 0;
    }

    if (pos->vz > box->sizeZ) {
        return 0;
    }

    origin.vz = 0;
    origin.vy = 0;
    origin.vx = 0;

    if (Collision_DiagonalDistance_80077518(shape | *(s32 *)(p + ((shape - 0x26) << 2)), pos, &origin, (VECTOR *)foot) > 0) {
        return 0;
    }

    D_800AF3CC_groundSlopeX = 0;
    D_800AF3D0_groundSlopeZ = 0;
    *height = box->sizeY;
    return 1;
}

GroundShapeFn D_800AF260_groundShapes[] = {
    Ground_ShapeFlat_8004E35C, Ground_ShapeFlat_8004E35C, Ground_ShapeFlat_8004E35C,
    Ground_ShapeProbeStrip_8004E464, Ground_ShapeProbeStrip_8004E464, Ground_ShapeProbeStrip_8004E464,
    Ground_ShapeProbeStrip_8004E464, Ground_ShapeSlope45_8004EA3C, Ground_ShapeSlope45_8004EA3C,
    Ground_ShapeSlope45_8004EA3C, Ground_ShapeSlope45_8004EA3C, Ground_ShapeSlopeHalf_8004ED50,
    Ground_ShapeSlopeHalf_8004ED50, Ground_ShapeSlopeHalf_8004ED50, Ground_ShapeSlopeHalf_8004ED50,
    Ground_ShapeSlopeHalf_8004ED50, Ground_ShapeSlopeHalf_8004ED50, Ground_ShapeSlopeHalf_8004ED50,
    Ground_ShapeSlopeHalf_8004ED50, Ground_ShapeSlopeQuarter_8004EEB4, Ground_ShapeSlopeQuarter_8004EEB4,
    Ground_ShapeSlopeQuarter_8004EEB4, Ground_ShapeSlopeQuarter_8004EEB4, Ground_ShapeSlopeQuarter_8004EEB4,
    Ground_ShapeSlopeQuarter_8004EEB4, Ground_ShapeSlopeQuarter_8004EEB4, Ground_ShapeSlopeQuarter_8004EEB4,
    Ground_ShapeSlopeQuarter_8004EEB4, Ground_ShapeSlopeQuarter_8004EEB4, Ground_ShapeSlopeQuarter_8004EEB4,
    Ground_ShapeSlopeQuarter_8004EEB4, Ground_ShapeSlopeQuarter_8004EEB4, Ground_ShapeSlopeQuarter_8004EEB4,
    Ground_ShapeSlopeQuarter_8004EEB4, Ground_ShapeSlopeQuarter_8004EEB4, Ground_ShapeRound_8004EC5C,
    Ground_ShapeRound_8004EC5C, Ground_ShapeRound_8004EC5C, (GroundShapeFn)Ground_ShapeDiagonalHalf_8004F350,
    (GroundShapeFn)Ground_ShapeDiagonalHalf_8004F350, (GroundShapeFn)Ground_ShapeDiagonalHalf_8004F350,
    (GroundShapeFn)Ground_ShapeDiagonalHalf_8004F350, Ground_ShapeProbeStrip_8004E464,
    Ground_ShapeProbeStrip_8004E464, Ground_ShapeProbeStrip_8004E464, Ground_ShapeProbeStrip_8004E464,
    Ground_ShapeProbeStripOffset_8004E65C, Ground_ShapeProbeStripOffset_8004E65C,
    Ground_ShapeProbeStripOffset_8004E65C, Ground_ShapeProbeStripOffset_8004E65C,
    Ground_ShapeProbeStripOffset_8004E65C, Ground_ShapeProbeStripOffset_8004E65C,
    Ground_ShapeProbeStripOffset_8004E65C, Ground_ShapeProbeStripOffset_8004E65C, Ground_ShapeFlat_8004E35C,
    (GroundShapeFn)Ground_ShapeProbeDiagonal_8004E918, (GroundShapeFn)Ground_ShapeProbeDiagonal_8004E918,
    (GroundShapeFn)Ground_ShapeProbeDiagonal_8004E918, (GroundShapeFn)Ground_ShapeProbeDiagonal_8004E918,
    Ground_ShapeRound_8004EC5C, Ground_ShapeFlat_8004E35C, Ground_ShapeFlat_8004E35C, Ground_ShapeFlat_8004E35C,
    Ground_ShapeFlat_8004E35C, Ground_ShapeSlope45_8004EA3C, Ground_ShapeSlope45_8004EA3C,
    Ground_ShapeSlope45_8004EA3C, Ground_ShapeSlope45_8004EA3C, Ground_ShapeFlat_8004E35C,
    Ground_ShapeRound_8004EC5C, Ground_ShapeRound_8004EC5C, Ground_ShapeRound_8004EC5C, Ground_ShapeRound_8004EC5C,
    Ground_ShapeRound_8004EC5C, Ground_ShapeProbeStrip_8004E464, Ground_ShapeProbeStrip_8004E464,
    Ground_ShapeProbeStrip_8004E464, Ground_ShapeProbeStrip_8004E464, Ground_ShapeFlat_8004E35C,
    Ground_ShapeFlat_8004E35C, Ground_ShapeFlat_8004E35C, Ground_ShapeFlat_8004E35C, Ground_ShapeRound_8004EC5C,
    Ground_ShapeRound_8004EC5C, Ground_ShapeRound_8004EC5C, Ground_ShapeSlopeBox_8004F020,
    Ground_ShapeSlopeBox_8004F020, Ground_ShapeSlopeBox_8004F020, Ground_ShapeSlopeBox_8004F020,
};

s32 Ground_RingObjHeight_8004F458(RoomObj *obj, Vec3i *pos, s32 *height) {
    s32 range;
    s32 half;
    s32 dist;
    s16 base;

    *height = 0;
    range = (obj->sizeX * 75) / 1000;
    if (range < 0x40) {
        range = 0x40;
    }

    dist = Vec_Length_80046638(obj->x - pos->x, 0, obj->z - pos->z);
    base = obj->sizeX;
    half = range / 2;
    if ((base - half) >= dist || dist >= (base + half)) {
        return 0;
    }

    *height = obj->sizeY;
    return 1;
}

s32 Ground_RampObjTest_8004F534(RoomObj *obj, Vec3i *pos, s32 *height) {
    s32 h;

    *height = 0;
    h = Ground_RampObjHeight_8004F568(obj, pos);
    *height = h;
    return h != 0;
}

s32 Ground_RampObjHeight_8004F568(RoomObj *obj, Vec3i *pos) {
    s32 limit = 0x48;
    s32 x = obj->x;
    s32 px = pos->x;
    s32 z = obj->z;
    s32 pz = pos->z;
    s32 dx = px - x;
    s32 dz = pz - z;
    s32 h;
    s32 h2;
    s32 d;

    if ((*(u8 *)&obj->shape == 0x4A) || (*(u8 *)&obj->shape == 0x4C)) {
        h = obj->sizeX;
        if ((abs(dx) > h) || (abs(dz) > limit)) {
            return 0;
        }

        if (obj->unk2C == 0) {
            d = (x + h) - px;
        } else {
            d = px - (x - h);
        }

        return (obj->sizeZ * 2) + (((obj->sizeY - (obj->sizeZ * 2)) * d) / (obj->sizeX * 2));
    } else {
        h2 = obj->sizeX;
        if ((abs(dz) > h2) || (abs(dx) > limit)) {
            return 0;
        }

        if (obj->unk2C == 0x5A) {
            d = (z + h2) - pz;
        } else {
            d = pz - (z - h2);
        }

        return (obj->sizeZ * 2) + (((obj->sizeY - (obj->sizeZ * 2)) * d) / (obj->sizeX * 2));
    }
}

GroundNode *Ground_FindNode_8004F708(s16 *p) {
    s32 hx;
    s32 hz;
    s32 gx;
    s32 gz;
    s32 y;
    s32 idx;
    GroundNode *res;
    GroundNode *n;
    s32 k;
    s32 t;

    // goto start: puts the shared return 0 between the range tests and the lookup; an early
    // return flips the last test and moves it. Needed for the byte match
    hx = D_800EC410_game.gridHalfX;
    if (-hx < p[0] && p[0] < hx) {
        hz = D_800EC410_game.gridHalfZ;
        if (-hz < p[2] && p[2] < hz) {
            if (p[1] <= 0) {
                goto start;
            }
        }
    }

    return 0;
start:
    D_800B8DB4_groundNodes = (GroundNode *)D_800EC410_game.floorNodes;
    D_800B8DB0_groundGrid = D_800EC410_game.floorGrid;
    gx = (p[0] + hx) / 512;
    gz = (p[2] + hz) / 512;
    y = -p[1] / 512;
    k = D_800B8DB0_groundGrid[D_800EC410_game.gridW * gz + gx];
    if (k < 0) {
        return 0;
    }

    idx = k;
    n = (GroundNode *)(idx * 20 + PTOI(s32, D_800B8DB4_groundNodes));
    t = n->y;
    res = 0;
    // goto loop entered at its test: a while/for loop gets rotated and loop.c hoists the
    // groundNodes load; needed for the byte match
    goto test;
body:
    if (y < D_800B8DB4_groundNodes[idx].y) {
        goto done;
    }

    n = &D_800B8DB4_groundNodes[idx];
    if (n->y + n->box.sizeY / 512 - 1 >= y) {
        goto found;
    }

    idx = n->next;
    if (idx < 0) {
        goto done;
    }

    n = (GroundNode *)(idx * 20 + PTOI(s32, D_800B8DB4_groundNodes));
    t = n->y;
test:
    if (y != t) {
        goto body;
    }
found:
    res = n;
done:
    return res;
}

s32 Ground_TestShape_8004F8A4(s32 shape, RoomObj *obj, Vec3i *pos, ShapeSpan *out) {
    ShapeQuery work;
    s32 ret;

    work.pos[0] = pos->x - obj->x;
    work.pos[1] = pos->y;
    work.pos[2] = pos->z - obj->z;
    work.rot[0] = obj->sizeX;
    work.rot[1] = obj->sizeY;
    work.rot[2] = obj->sizeZ;
    work.out[0] = obj->y;
    ret = D_800AF260_groundShapes[shape](shape, (GroundBox *)work.rot, (Vec3i *)work.pos, work.out);

    if ((shape - 0x40) < 4U) {
        out->y = obj->y - work.out[1];
        out->height = work.out[0] - work.out[1];
    } else {
        out->y = obj->y;
        out->height = work.out[0];
    }

    return ret;
}

s32 Ground_CurvedRampHeight_8004F9A4(RoomObj *o, Vec3i *p, Vec3i *q, s16 *out) {
    VECTOR v;
    SVECTOR sv;
    PointXZ c;
    s16 ang[2];
    s32 m;
    s32 r;
    s32 s;
    s32 d;
    s32 t;
    s32 a;
    s32 k;
    s32 res;

    m = q->x;

    if (o->y < -q->z + p->y) return -1;
    Ground_CurvedRampCentre_8004FE68(o, &c);
    s = o->sizeX - o->baseX;
    r = o->baseX + o->sizeX;
    if (r == 0) r = 1;
    d = Vec_Length_80046638(c.x - p->x, 0, c.z - p->z);
    if (s + m < ABS(r - d)) {
        return -2;
    }

    if (Ground_CurvedRampQuadrant_8004FCAC(o, p, m, ang) < 0) {
        return -3;
    }

    v.vx = p->x - c.x;
    v.vy = 0;
    v.vz = p->z - c.z;
    VectorNormalS(&v, &sv);
    a = ratan2(sv.vz, sv.vx);
    if (a < 0) {
        a += 0x1000;
    }

    if ((a & 0x3FF) == 0) {
        if (a == ang[0]) {
            a++;
        } else if (a == ang[1]) {
            a--;
        }

        if (a < 0) {
            a += 0x1000;
        }
    }

    k = o->baseY;
    t = (o->sizeY - k) * (a % 0x400);
    res = k + t / 0x400;
    v.vx = p->z - c.z;
    v.vy = 0;
    v.vz = p->x - c.x;
    VectorNormalS(&v, &sv);
    out[0] = ((((o->sizeY - o->baseY) * sv.vx) / 4096) * 204800) / (r * 628);
    out[1] = ((((o->baseY - o->sizeY) * sv.vz) / 4096) * 204800) / (r * 628);
    return res;
}

s32 Ground_CurvedRampQuadrant_8004FCAC(RoomObj *o, Vec3i *p, s32 m, s16 *out) {
    s32 w = o->sizeX;
    s32 d = o->sizeZ;
    s32 w2 = w + m;
    s32 d2 = d + m;

    switch (*(u8 *)&o->shape) {
    case 0x46:
        if (o->x + w < p->x || p->x < o->x - w2 || o->z + d < p->z || p->z < o->z - d2) {
            return -1;
        }

        out[0] = 0x800;
        out[1] = 0xC00;
        break;
    case 0x47:
        if (o->x + w < p->x || p->x < o->x - w2 || o->z + d2 < p->z || p->z < o->z - d) {
            return -1;
        }

        out[0] = 0x400;
        out[1] = 0x800;
        break;
    case 0x48:
        if (o->x + w2 < p->x || p->x < o->x - w || o->z + d2 < p->z || p->z < o->z - d) {
            return -1;
        }

        out[0] = 0;
        out[1] = 0x400;
        break;
    case 0x49:
        if (o->x + w2 < p->x || p->x < o->x - w || o->z + d < p->z || p->z < o->z - d2) {
            return -1;
        }

        out[0] = 0xC00;
        out[1] = 0;
        break;
    default:
        return 0;
    }

    return 0;
}

s32 Ground_CurvedRampCentre_8004FE68(RoomObj *obj, PointXZ *out) {
    switch (*(u8 *)&obj->shape) {
    case 0x46:
        out->x = obj->x + obj->sizeX;
        out->z = obj->z + obj->sizeZ;
        break;
    case 0x47:
        out->x = obj->x + obj->sizeX;
        out->z = obj->z - obj->sizeZ;
        break;
    case 0x48:
        out->x = obj->x - obj->sizeX;
        out->z = obj->z - obj->sizeZ;
        break;
    case 0x49:
        out->x = obj->x - obj->sizeX;
        out->z = obj->z + obj->sizeZ;
        break;
    }

    return 0;
}

// room object sub-shapes 0x4E-0x51: true when the point is on one side (z <, x <, z >, x >) of the object's centre line
s32 Ground_HalfPlaneGate_8004FF40(RoomObj *obj, Vec3i *pos) {
    switch (*(u8 *)&obj->shape) {
    case 0x4E:
        if (pos->z < obj->z) {
            return 1;
        }
        break;
    case 0x4F:
        if (pos->x < obj->x) {
            return 1;
        }
        break;
    case 0x50:
        if (obj->z < pos->z) {
            return 1;
        }
        break;
    case 0x51:
        if (obj->x < pos->x) {
            return 1;
        }
        break;
    }

    return 0;
}

s32 Ground_ShapeHalfCylinder_8004FFE8(s16 shape, GroundBox *box, Vec3i *pos, s32 *height) {
    s32 dz;
    s32 dx;
    s32 rz;
    s32 rx;
    s32 h;

    *height = 0;
    // every failure jumps to the one `return 0` inside the else; separate returns
    // lay the exits out differently -- the gotos are needed for the byte match
    dz = pos->z;
    rz = box->sizeZ;
    if (rz < abs(dz)) {
        goto fail;
    }

    dx = pos->x;
    rx = box->sizeX;
    if (rx < abs(dx)) {
        goto fail;
    }

    if (shape == 0x24) {
        h = SquareRoot0((rz * rz) - (dz * dz));
        if (h < pos->y) {
            goto fail;
        }

        *height = h;
        D_800AF3CC_groundSlopeX = 0;
    } else {
        h = SquareRoot0((rx * rx) - (dx * dx));
        if (h < pos->y) {
        fail:
            return 0;
        }

        *height = h;
        D_800AF3D0_groundSlopeZ = 0;
    }

    return 1;
}

// Sub-shapes 0x53 (axis x) / 0x54 (axis z): height on a lying tube of radius size[0|2] with a 0x200-thick wall, +-sqrt((r+-0x100)^2 - d^2), and the slope in D_800AF3CC_groundSlopeX/D_800AF3D0_groundSlopeZ
s32 Ground_LyingTubeHeight_800500F8(s16 shape, GroundBox *box, Vec3i *pos, s32 *height) {
    s32 d;
    s32 r;

    *height = 0;

    if (shape == 0x53) {
        if (abs(pos->z) > box->sizeZ + 0x100) {
            return 0;
        }

        if (abs(pos->x) > box->sizeX) {
            return 0;
        }

        d = Vec_Length_80046638(pos->y, 0, pos->z);

        if (pos->y < 0) {
            r = box->sizeZ;
            if (r - 0x100 < d) {
                *height = SquareRoot0((r + 0x100) * (r + 0x100) - pos->z * pos->z);
            } else {
                *height = -SquareRoot0((r - 0x100) * (r - 0x100) - pos->z * pos->z);
            }
        } else {
            r = box->sizeZ;
            if (r + 0x100 < d) {
                *height = 0;
            } else if (d < r - 0xC0) {
                *height = -SquareRoot0((r - 0x100) * (r - 0x100) - pos->z * pos->z);
            } else {
                *height = -SquareRoot0((r + 0x100) * (r + 0x100) - pos->z * pos->z);
            }
        }

        D_800AF3CC_groundSlopeX = 0;

        if (*height < 0) {
            D_800AF3D0_groundSlopeZ = ((-(abs(*height) + 0x100) + box->sizeZ) * 3072) / (box->sizeZ - 0x100);

            if (pos->z > 0) {
                D_800AF3D0_groundSlopeZ = -D_800AF3D0_groundSlopeZ;
            }

            if (abs(D_800AF3D0_groundSlopeZ) < 0x80) {
                D_800AF3D0_groundSlopeZ = 0;
            }
        } else {
            D_800AF3D0_groundSlopeZ = 0;
        }
    } else {
        if (abs(pos->x) > box->sizeX + 0x100) {
            return 0;
        }

        if (abs(pos->z) > box->sizeZ) {
            return 0;
        }

        d = Vec_Length_80046638(pos->y, 0, pos->x);

        if (pos->y < 0) {
            r = box->sizeX;
            if (r - 0x100 < d) {
                *height = SquareRoot0((r + 0x100) * (r + 0x100) - pos->x * pos->x);
            } else {
                *height = -SquareRoot0((r - 0x100) * (r - 0x100) - pos->x * pos->x);
            }
        } else {
            r = box->sizeX;
            if (r + 0x100 < d) {
                *height = 0;
            } else if (d < r - 0xC0) {
                *height = -SquareRoot0((r - 0x100) * (r - 0x100) - pos->x * pos->x);
            } else {
                *height = -SquareRoot0((r + 0x100) * (r + 0x100) - pos->x * pos->x);
            }
        }

        D_800AF3D0_groundSlopeZ = 0;

        if (*height < 0) {
            D_800AF3CC_groundSlopeX = ((-(abs(*height) + 0x100) + box->sizeX) * 3072) / (box->sizeX - 0x100);

            if (*(s32 *)pos > 0) {
                D_800AF3CC_groundSlopeX = -D_800AF3CC_groundSlopeX;
            }

            if (abs(D_800AF3CC_groundSlopeX) < 0x80) {
                D_800AF3CC_groundSlopeX = 0;
            }
        } else {
            D_800AF3CC_groundSlopeX = 0;
        }
    }

    return *height != 0;
}

// Height overlap for the Collision_Shape* handlers: (mover y, mover height, shape y, shape height); true when sample heights of one span fall inside the other
s32 Collision_OverlapsHeight_800504B0(s32 y, s32 height, s32 shapeY, s32 shapeHeight) {
    if (y - 0x60 > shapeY - shapeHeight && y - 0x60 < shapeY) {
        return 1;
    }

    if (height < 0x60) {
        return 0;
    }

    if (y - height / 2 > shapeY - shapeHeight && y - height / 2 < shapeY) {
        return 1;
    }

    if (y - height > shapeY - shapeHeight && y - height < shapeY) {
        return 1;
    }

    if (y - 0x60 > shapeY - shapeHeight && y - height < shapeY - shapeHeight) {
        return 1;
    }

    if (y - 0x60 > shapeY - shapeHeight / 2 && y - height < shapeY - shapeHeight / 2) {
        return 1;
    }

    if (y - 0x60 > shapeY && y - height < shapeY) {
        return 1;
    }

    return 0;
}
