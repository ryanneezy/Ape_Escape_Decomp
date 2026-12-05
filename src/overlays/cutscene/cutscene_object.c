// cutscene_object.c: the cutscene's object table: binding models to the scene's objects, their flags,
// 0x80139930-0x8013A01C, Cutscene_GetMaxCounts_80139930 .. Cutscene_PrimListSpan_80139FEC in address order (13
// functions). One of the developers' original files, recovered from the link layout: 2 nop words of padding after
// Cutscene_ComposeBoneMatrices_80139888 end the object before it; 1 nop word pad it out to a 16-byte boundary,
// ending the object. Every object starts 16-aligned here, so only 3 of its function starts
// could begin an object unseen (16-aligned, no padding before them); none of them shows anything either way, so it
// is one file as far as the layout shows. The file name is ours: no string in the overlay names a source file. One
// setting builds the whole file: GCC 2.8.1 -O2 -G0 -mhard-float with gas, pinned for each of its functions
// (tools/data/compiler_assignments.json).
// These functions are declared below with the call types this file's shipped code needs, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Mem_Smalloc_8008C17C
#define DECLARES_Model_Bind_80015AE0
#define DECLARES_RoomModel_Bind_80015C54
#include "ctx.h"
#include "cutscene.h"
#include "mem.h"
#include "roommodel.h"

// Declared as unprototyped (no argument conversions) (the definition takes s32): the shipped code in this file needs
// it.
u8 *Mem_Smalloc_8008C17C();

// Declared as taking no arguments (the definition takes 2): the shipped code in this file needs it.
void Model_Bind_80015AE0(void);

// Declared as taking 1 argument (the definition takes 2): the shipped code in this file needs it.
void RoomModel_Bind_80015C54(RoomModel *rm);

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
u32 D_8013C5DC_maxVertCount = 0;
u32 D_8013C5E0_maxColourCount = 0;
s32 *D_8013C5D4_objects = 0;
CutObjEntry *D_8013C5D0_objectEntries = 0;
u32 D_8013C5D8_objectCount = 0;
u8 *D_8013C5E4_objectFlags = 0;

typedef struct {
    s16 unk0;
    u16 primCount;                      // boned header: number of prims in the polygon list
    s16 unk4;
    u16 vertCount;                      // boned header vertex count
    u16 colourCount;                    // boned header colour count (room headers get it from roomColourCount)
    s16 unkA;
    s16 unkC;
    u16 roomColourCount;                // room-model header colour count
    s16 unk10;
    u16 roomVertCount;                  // room-model header vertex count
    s16 unk14;
    u16 roomPrimWords;                  // room-model header: polygon list length in words
} Sub;

typedef struct {
    Sub *model;                         // model header
    u8 *colours;                        // CVECTOR colours
    u8 *prims;                          // polygon list
    s32 unkC;
    s32 unk10;
    s32 unk14;
    u8 *srcColours;                     // DpqColor input colours (Cutscene_CmdDepthCueObject: DpqColor(srcColours -> colours)); Cutscene_BindModel/BindRoomModel set it equal to colours, and Cutscene_BindObjects gives flag-0x10 copies (CutObjEntry.flags bit 4) private colours and srcColours buffers
} Obj;

typedef struct {
    u8 semiTrans;                       // value for GPU code bit 1 (setSemiTrans)
    u8 shadeTex;                        // value for GPU code bit 0 (setShadeTex)
    u8 abr;                             // semi-transparency rate: tpage bits 5-6 (and prim byte 2 bits 3-4)
    u8 mask;                            // which fields to set: 1 = semiTrans, 2 = abr, 4 = shadeTex
} PrimSet;

typedef struct BindRoomModelSub {
    s16 unk0;
    s16 unk2;
    s16 unk4;
    s16 unk6;
    s16 colourCount;                    // the colour count Cutscene_DrawModel reads; set from roomColourCount
    s16 unkA;
    s16 unkC;
    u16 roomColourCount;                // room-model header colour count
} BindRoomModelSub;

typedef struct BindRoomModelObj {
    BindRoomModelSub *model;                         // model header (RoomModel.model)
    s32 colours;                        // vertex colours, header + 0x18 (RoomModel.colors)
    s32 prims;                          // primitive list (RoomModel.prims)
    s32 verts;                          // vertex array (RoomModel.verts)
    s32 unk10;
    s32 unk14;
    s32 srcColours;                     // DpqColor input colours (Cutscene_CmdDepthCueObject: DpqColor(srcColours -> colours)); Cutscene_BindModel/BindRoomModel set it equal to colours, and Cutscene_BindObjects gives flag-0x10 copies (CutObjEntry.flags bit 4) private colours and srcColours buffers (overwrites RoomModel.frame/animFlags)
} BindRoomModelObj;

typedef struct Unk80139F08 {
    s32 model;                          // model header (Model_Bind_80015AE0)
    s32 colours;                        // CVECTOR colours, header + 0xC
    s32 prims;                          // polygon list (Model_Bind_80015AE0)
    s32 bones;                          // bone records (Model_Bind_80015AE0)
    s32 verts;                          // vertex array (Model_Bind_80015AE0)
    MATRIX *boneMats;                       // bone matrices (Model_Bind_80015AE0)
    s32 srcColours;                     // DpqColor input colours (Cutscene_CmdDepthCueObject: DpqColor(srcColours -> colours)); Cutscene_BindModel/BindRoomModel set it equal to colours, and Cutscene_BindObjects gives flag-0x10 copies (CutObjEntry.flags bit 4) private colours and srcColours buffers
} Unk80139F08;

typedef struct Unk80139F44 {
    s16 object;                         // object index
    u8 flags;                           // flag byte stored for that object
} Unk80139F44;

typedef struct {
    u8 unk0;
    u8 words;                           // prim length in words
    u8 unk2;
    u8 unk3;
} UnkEntry;

// Called through a cast where the bytes need it: calls that pass 2 arguments.
void Cutscene_BindRoomModel_80139EC4(BindRoomModelObj *obj);
void Cutscene_BindModel_80139F08(Unk80139F08 *obj, s32 model);
// Called through a cast where the bytes need it: calls that pass 1 argument.
void Cutscene_AllocObjectFlags_80139F8C(void);
s32 Cutscene_PrimListSize_80139FB8(UnkEntry *list, s32 n);
u32 Cutscene_PrimListSpan_80139FEC(UnkEntry *list, u32 words);

void Cutscene_GetMaxCounts_80139930(s32 *vertCount, s32 *colourCount) {
    *vertCount = D_8013C5DC_maxVertCount;
    *colourCount = D_8013C5E0_maxColourCount;
}

s32 Cutscene_GetObject_80139950(s16 idx) {
    return D_8013C5D4_objects[idx];
}

u8 Cutscene_GetObjectType_80139970(s32 idx) {
    return D_8013C5D0_objectEntries[idx].type;
}

void Cutscene_BindObjects_8013998C(u32 *data) {
    PrimSet ps;
    u8 *buf;
    CutObjEntry *e;
    u32 n;
    u32 i;
    s32 size;
    Obj *o;
    Obj *src;
    Obj ***pp;
    s32 m;
    s32 len;
    u32 v;

    n = *data;
    buf = (u8 *)PSX_RAM_PTR(0x80193800);
    e = (CutObjEntry *)(data + 1);
    size = 0;
    D_8013C5D0_objectEntries = e;
    D_8013C5D8_objectCount = n;
    for (i = 0; i < D_8013C5D8_objectCount; i++) {
        switch (e[i].type & 0xF) {
        case 2:
            size += 0x1C;
            break;
        case 3:
        case 4:
            size += 0x1C;
            break;
        }
    }

    pp = ((Obj ***)&D_8013C5D4_objects);
    *pp = (Obj **)Mem_Smalloc_8008C17C(D_8013C5D8_objectCount * 4 + size);
    o = (Obj *)((*(Obj ***)&D_8013C5D4_objects) + D_8013C5D8_objectCount);

    for (i = 0; i < D_8013C5D8_objectCount; i++, e++) {
        (*(Obj ***)&D_8013C5D4_objects)[i] = o;

        switch (e->type) {
        case 2:
            ((void (*)(Obj *, void *))Cutscene_BindRoomModel_80139EC4)(o, data + (*(u32 *)e & 0xFFFFFF));
            o++;
            v = (*(Obj ***)&D_8013C5D4_objects)[i]->model->roomVertCount;
            if (D_8013C5DC_maxVertCount < v) {
                D_8013C5DC_maxVertCount = v;
            }

            v = (*(Obj ***)&D_8013C5D4_objects)[i]->model->roomColourCount;
            if (D_8013C5E0_maxColourCount < v) {
                D_8013C5E0_maxColourCount = v;
            }
            break;
        case 3:
            Cutscene_BindModel_80139F08((Unk80139F08 *)o, PTOI(s32, (data + (*(u32 *)e & 0xFFFFFF))));
            o++;
            v = (*(Obj ***)&D_8013C5D4_objects)[i]->model->vertCount;
            if (D_8013C5DC_maxVertCount < v) {
                D_8013C5DC_maxVertCount = v;
            }

            v = (*(Obj ***)&D_8013C5D4_objects)[i]->model->colourCount;
            if (D_8013C5E0_maxColourCount < v) {
                D_8013C5E0_maxColourCount = v;
            }
            break;
        case 4: {
            CutObjEntry *f = e;
            s32 c;
            u8 *b;
            u8 *d;
            u8 *a;

            switch (D_8013C5D0_objectEntries[e->ref].type) {
            case 2:
                src = (*(Obj ***)&D_8013C5D4_objects)[e->ref];
                ((void (*)(Obj *, void *))Cutscene_BindRoomModel_80139EC4)(o, src->model);
                a = src->colours;
                b = src->prims;
                c = src->model->roomColourCount;
                o++;
                size = src->model->roomPrimWords;
                (*(Obj ***)&D_8013C5D4_objects)[i]->prims = buf;
                m = Cutscene_PrimListSpan_80139FEC((UnkEntry *)b, size);
                d = buf;
                break;
            case 3:
                src = (*(Obj ***)&D_8013C5D4_objects)[e->ref];
                Cutscene_BindModel_80139F08((Unk80139F08 *)o, PTOI(s32, src->model));
                a = src->colours;
                b = src->prims;
                c = src->model->colourCount;
                o++;
                m = src->model->primCount;
                (*(Obj ***)&D_8013C5D4_objects)[i]->prims = buf;
                size = Cutscene_PrimListSize_80139FB8((UnkEntry *)b, m);
                d = buf;
                break;
            }

            len = size * 4;
            memcpy(d, b, len);
            buf += len;

            if (f->flags & CUTOBJ_COPY_SEMI_TRANS) {
                ps.mask = 3;
                ps.semiTrans = 1;
                ps.abr = (f->flags >> 1) & 3;
                Cutscene_SetPrimFlags_8013B940((struct Prim *)d, m, (struct PrimSet *)&ps);
            }

            if (f->flags & CUTOBJ_COPY_TEX_SHADED) {
                ps.mask = 4;
                ps.shadeTex = 0;
                Cutscene_SetPrimFlags_8013B940((struct Prim *)d, m, (struct PrimSet *)&ps);
            }

            if (f->flags & CUTOBJ_COPY_OWN_COLOURS) {
                f = (CutObjEntry *)(*(Obj ***)&D_8013C5D4_objects)[i];
                ((Obj *)f)->colours = buf;
                memcpy(buf, a, c * 4);
                buf += c * 4;
                ((Obj *)f)->srcColours = buf;
                memcpy(buf, a, c * 4);
                buf += c * 4;
            }
            break;
        }
        }
    }

    ((void (*)(s32))Cutscene_AllocObjectFlags_80139F8C)(D_8013C5D8_objectCount);
}

void Cutscene_FreeObjects_80139E2C(void) {
    Mem_Sfree_8008C144(D_8013C5E4_objectFlags);
    Mem_Sfree_8008C144(D_8013C5D4_objects);
}

u8 Cutscene_GetObjectFlags_80139E64(s32 idx) {
    return D_8013C5E4_objectFlags[idx];
}

void Cutscene_ClearObjectFlags_80139E80(void) {
    u32 i;

    for (i = 0; i < D_8013C5D8_objectCount; i++) {
        D_8013C5E4_objectFlags[i] = 0;
    }
}

void Cutscene_BindRoomModel_80139EC4(BindRoomModelObj *obj) {
    BindRoomModelSub *sub;

    RoomModel_Bind_80015C54((RoomModel *)obj);
    sub = obj->model;
    sub->colourCount = sub->roomColourCount;
    obj->srcColours = obj->colours;
}

void Cutscene_BindModel_80139F08(Unk80139F08 *obj, s32 model) {
    s32 data;

    Model_Bind_80015AE0();
    data = model + 0xC;
    obj->colours = data;
    obj->srcColours = data;
}

void Cutscene_CmdSetObjectFlags_80139F44(u16 *cmd, Unk80139F44 *args) {
    s32 i;
    s32 count;

    count = (u32)(*cmd - 2) >> 1;
    for (i = 0; i < count; i++) {
        D_8013C5E4_objectFlags[args[i].object] = args[i].flags;
    }
}

void Cutscene_AllocObjectFlags_80139F8C(void) {
    u8 **p = &D_8013C5E4_objectFlags;
    *p = Mem_Smalloc_8008C17C(); // size = Cutscene_BindObjects' object count, passed in a0 and never touched here
    Cutscene_ClearObjectFlags_80139E80();
}

s32 Cutscene_PrimListSize_80139FB8(UnkEntry *list, s32 n) {
    s32 i;
    s32 total;
    u8 count;

    i = 0;
    total = 0;

    if (n > 0) {
        do {
            count = list->words;
            i++;
            total += count;
            list += count;
        } while (i < n);
    }

    return total;
}

// Walks a prim list (byte 1 = words per prim) until the running word total reaches words and returns that total; Cutscene_BindObjects_8013998C uses it for copies of type-2 objects and passes this word total to Cutscene_SetPrimFlags_8013B940 as the prim count.
u32 Cutscene_PrimListSpan_80139FEC(UnkEntry *list, u32 words) {
    UnkEntry *p;
    u32 total;
    u8 count;

    p = list;
    total = 0;

    if (words != 0) {
        do {
            count = p->words;
            total += count;
            p += count;
        } while (total < words);
    }

    return total;
}
