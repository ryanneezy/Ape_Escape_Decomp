#ifndef ROOMMODEL_H
#define ROOMMODEL_H

// The head of a prim record of a model's prim list: the GPU code and the record's length in words,
// then two words of vertex indices.
typedef struct PrimHead {
    union { struct { u8 b0, len, b2, code; } b; u32 w; } w0;
    u32 w1;
    u32 w2;
} PrimHead;

// A prim record's head with its vertex indices as halfwords (the screen-space drawers).
typedef struct PrimIdx {
    u8 b0, len, b2, code;
    u16 unk4[4];                        // vertex indices
} PrimIdx;

// A room model header: the model data RoomModel.model points at.
typedef struct RoomModelHdr {
    u32 flags;                  // 0x00 low byte = model type; ROOMMODEL_* bits
    u16 nframes;                // 0x04 colour frames (RoomModel_Draw_80017F1C)
    u16 nkeys;                  // 0x06 morph keys (RoomModel_ProjectMorph_800168E8)
    u16 unk8;                   // 0x08 file data: no code reads it, in retail or the prototype
    u16 unkA;                   // 0x0A file data: no code reads it, in retail or the prototype
    u16 tblofs;                 // 0x0C word offset of the frame table (its first u16 is the frame count)
    u16 count;                  // 0x0E colour words per frame
    u16 vertsOfs;               // 0x10 word offset of the vertex array from the header
    u16 nverts;                 // 0x12 vertex count
    u16 primsOfs;               // 0x14 word offset of the primitive list from the header
    u16 unk16;                  // 0x16 file data: no code reads it, in retail or the prototype
    u32 colours[0];             // 0x18 the vertex colours follow the header
} RoomModelHdr;

// RoomModelHdr.flags. TYPE_OWN_MATRIX is a value of the model type (the low byte; the matrix readers test only its low
// nibble): such a model gets its own MATRIX, which Room_SetupModels_8003246C builds from the placement's rotation, and
// every reader that rotates, scales or tilts a model returns or skips unless the type is 3 (from the code: the draw
// loop's case 3, the room objects' path and spin steps, the swing door, the bouncers, the fans, the ride and the swing
// pair). Seen in RAM across the room library at load: every type-3 model's rotOrMtx held a pointer and every other
// model's an angle. The other bits, from the code: FRAME_BY_CODE stops the draw loop stepping the frame, and
// RoomModel_Draw_80017F1C and RoomModel_ProjectMorph_800168E8 then read RoomModel.frame directly as 4.12 instead of
// through the frame table (every mechanism that sets it also writes the frame; Room_SetupModels and the briefing, new
// gadget and results screens clear it after each bind, with the two BIND_ bits below); COLOR_ANIM blends two colour
// frames (RoomModel_Draw) and MORPH projects the vertices as morph keys (RoomModels_Draw_80016F54); either one makes
// the model animated (stepped unless FRAME_BY_CODE, and in the type-3 draw only with COLOR_ANIM; the bind resets its
// frame when the 0xF0 bits are clear). The 0xF00 / 0x1000 / 0xF0000 fields stay numbers.
#define ROOMMODEL_TYPE_OWN_MATRIX 3
#define ROOMMODEL_FRAME_BY_CODE 0x2000
#define ROOMMODEL_COLOR_ANIM 0x100000
#define ROOMMODEL_MORPH 0x200000

// The header's two bind bits and RoomModel.animFlags, from the code only. RoomModel_Bind_80015C54 reads the header
// bits only when the 0xF0 bits are clear and the model is COLOR_ANIM or MORPH: it then sets frame 0 and copies them
// into animFlags (0x4000 -> NO_STEP, 0x8000 -> HOLD_LAST). Room_SetupModels_8003246C and the briefing, new gadget and
// results screens clear both (with FRAME_BY_CODE) in the header after each bind, so a later bind of the same header
// reads them clear. animFlags' one reader is RoomModel_StepFrame_80016E88, called by the draw loops: NO_STEP leaves
// the frame where it is; HOLD_LAST keeps the last frame when the next one would pass the frame table's count, where the
// frame otherwise goes back to 1. Not seen at work.
#define ROOMMODEL_BIND_NO_STEP 0x4000
#define ROOMMODEL_BIND_HOLD_LAST 0x8000
#define ROOMMODEL_ANIM_NO_STEP 0x1
#define ROOMMODEL_ANIM_HOLD_LAST 0x2

// The two type masks, from the code. TYPE_MASK (the low byte) is the type as Room_SetupModels_8003246C's area switch (4
// and 5 get every area) and RoomModels_Draw_80016F54's per-type draw loops read it (cases 4 / 5, 0 and default, 7, 1,
// 8, 3, 16). MATRIX_TYPE_MASK (the low nibble) is the type as every matrix reader reads it: each compares it with
// ROOMMODEL_TYPE_OWN_MATRIX, or the swing pair compares one model's with the other's after that test (the setup's
// matrix build, the room objects' path and spin steps, the swing door, the bouncers, RotateByDir, Dark Ruins' fan, the
// ride, the Great Wall's raise-tilt, the swing pair).
#define ROOMMODEL_TYPE_MASK 0xFF
#define ROOMMODEL_MATRIX_TYPE_MASK 0xF

// Model types 4 and 5, from the code (both readers: Room_SetupModels_8003246C gives them every area, areaMask -1;
// RoomModels_Draw_80016F54 draws a run of them in one loop). The draw sets the translation to 0 under the view
// rotation and adds an offset vector instead of the placed position, so the vertices are measured from the camera:
// CAMERA (5) with the offset 0 is drawn round the camera's eye, CAMERA_XZ (4) with the offset's y -eye.y round its x
// and z at the vertices' own height. Both with the fog scale 0, into the OT's last entry (ot + 0xFFF). In the saved
// room library (seen in RAM at load): 67 type-4 and 5 type-5 models.
#define ROOMMODEL_TYPE_CAMERA_XZ 4
#define ROOMMODEL_TYPE_CAMERA 5

// A room model vertex, or the two words it makes (RoomModel_Project_8001610C loads them that way).
typedef union RoomVert {
    SVECTOR v;
    struct { u32 xy; u32 z; } w;
} RoomVert;

// One placed room model: D_800B4E24_roomModels[D_800EC410_game.modelCount], 0x20 bytes each,
// allocated by Room_SetupModels_8003246C and filled from the room's
// placement records (D_800EC410_game.modelPlacements) by RoomModel_Bind_80015C54. The first 0x10 bytes
// are the same model words the object header starts with (include/player.h).
typedef struct RoomModel {
    RoomModelHdr *model;        // 0x00 model header; flags low byte = model type (ROOMMODEL_TYPE_*); flags 0x2000 =
                                //      frame set by code, not stepped (Room_SetupModels clears 0xE000)
    u32 *colors;                // 0x04 vertex colours (model + 0x18), header count words per frame; RoomModel_Draw blends two frames of them for colour-animated (0x100000) headers
    PrimHead *prims;            // 0x08 primitive list (model + primsOfs words), passed to Model_EmitPrims
    RoomVert *verts;            // 0x0C vertex array (model + vertsOfs words), 8 bytes per vertex; the morph keys for 0x200000 headers
    s16 posX;               // 0x10
    s16 posY;               // 0x12
    s16 posZ;               // 0x14
    u16 areaMask;           // 0x16 areas it is drawn in (Room_AreaMaskAt_8004628C); 0 = hidden, 0xFFFF = always
    u16 frame;                  // 0x18 animation frame: RoomModels_Draw_80016F54 steps it each frame (RoomModel_StepFrame) unless the header has 0x2000, in which case the code writes it directly as 4.12 (key << 12 | blend)
    u16 animFlags;              // 0x1A ROOMMODEL_ANIM_* (from the header's ROOMMODEL_BIND_* bits at the bind)
#ifdef APE_NATIVE
    uintptr_t rotOrMtx;            // 0x1C MATRIX * for type 3, else rotation (widened for 64-bit)
#else
    s32 rotOrMtx;               // 0x1C MATRIX * for model type 3, else the placement's rotation word (an angle, 0x1000 = full turn; seen in game)
#endif
} RoomModel;

#ifdef APE_NATIVE
#define ROOMMODEL_STRIDE ((s32)sizeof(RoomModel))
#else
#define ROOMMODEL_STRIDE 0x20
#endif

extern RoomModel *D_800B4E24_roomModels;
extern void RoomModels_Draw_80016F54(void);

// A model header (the zako, player, gadget and object models of the model files): the bone count (for a rigid model,
// the bone it hangs on), the vertex and colour counts, then the colour words.
typedef struct ModelHdr {
    s32 unk0;               // 0x0 file data: no code reads it, in retail or the prototype
    u16 boneCount;          // 0x4 bone count (bone records, boneAngles, matrices); Model_BindRigid_80015D30: the bone the model hangs on
    u16 vertCount;          // 0x6 vertex count (8-byte verts; 16-byte in Model_BindWide / BindAuto with +0xA set)
    u16 colourCount;        // 0x8 CVECTOR colour words after the header (+0xC)
    u16 unkA;               // 0xA nonzero: Model_DrawEnvOrLit_80016EDC picks Model_EnvMapUVs + Model_DrawEnvMap, 0 Model_Draw;
                            //     Model_BindAuto: 16-byte verts when set (see vertCount)
    u32 colours[1];         // 0xC the colour words (CVECTOR words, colourCount of them)
} ModelHdr;

// The model words every bound model starts with: SkinnedModel, a rigid model (GadgetModel's layout,
// Model_BindRigid_80015D30) and the scripted screens' models. The draw functions that read only these take one.
typedef struct BoundModel {
    ModelHdr *model;        // 0x00 model header
    CVECTOR *colours;       // 0x04 the header's colour words, lit by Model_Draw_80017CF4
    PrimHead *prims;        // 0x08 polygon list, walked by Model_EmitPrims
} BoundModel;

// A bone record of a skinned model (12 bytes, after the header's colour words; Model_Bind_80015AE0): the bone's
// vertex group and its offset from the parent bone.
typedef struct ModelBone {
    u16 vertCount;          // 0x0 vertices of the bone (Model_ProjectVerts_80016A80 projects vertStart .. + vertCount
                            //     with the bone's matrix)
    u16 vertStart;          // 0x2 first vertex of the bone
    s16 x;                  // 0x4 offset from the parent bone (Model_BuildBoneMats_80015524; bone 0's is the root
                            //     translation Anim_DecodeFrame_80014D90 writes)
    s16 y;                  // 0x6
    s16 z;                  // 0x8
    u16 parent;             // 0xA parent bone index
} ModelBone;

// A frame word of an animation (the anim data of a skinned model): three packed angles or a translation.
typedef struct PackedXYZ {
    s32 x : 10;
    s32 y : 12;
    s32 z : 10;
} PackedXYZ;

// A key of a pose animation (Model_PoseBones_800157A0): which bone and what it sets.
typedef struct PoseKey {
    u8 bone;                // 0x0
    u8 pad1;                // 0x01 file data: no code reads it, in retail or the prototype
    u8 type;                // 0x2 1 rotation, 2 translation, 3 scale
    u8 pad3;                // 0x03 file data: no code reads it, in retail or the prototype
} PoseKey;

// A pose animation: count keys, then count PackedXYZ words per frame.
typedef struct PoseKeys {
    s32 count;              // 0x0
    PoseKey keys[1];        // 0x4
} PoseKeys;

// The model words a skinned object starts with (Model_Bind_80015AE0 fills them): Zako, Player, Monkey and the other
// objects with this header name the same words in their own types. The model and anim functions take any of them
// as one of these.
typedef struct SkinnedModel {
    ModelHdr *model;        // 0x00 model header
    CVECTOR *colours;       // 0x04 the header's colour words, lit by Model_Draw_80017CF4
    PrimHead *prims;        // 0x08 polygon list (after the vertices), walked by Model_EmitPrims
    ModelBone *bones;       // 0x0C bone records
    SVECTOR *verts;         // 0x10 vertex array (8 bytes per vertex; 16 for Model_BindWide_80015B50); env-mapped
                            //      models have one normal per vertex after them
    MATRIX *boneMats;       // 0x14 matrix per bone (D_800E9D20_boneMats)
    union {
        PackedXYZ *frames;  // 0x18 animation frames (Anim_DecodeFrame_80014D90 .. Anim_BlendFramePtrs_8001528C)
        PoseKeys *pose;     // 0x18 pose animation (Model_PoseBones_800157A0)
    } anim;                 // 0x18 animation data
    s16 rootTrans[3];       // 0x1C root-bone translation (Model_BuildBoneMats_80015524 copies D_800F47F0_poseMats[1].t)
    u16 pad22;              // 0x22 copied with rootTrans as one 8-byte value (lwl/lwr) by Model_GetRootTrans_800154FC
    s32 posX;               // 0x24 position (bone 0's matrix translation)
    s32 posY;               // 0x28
    s32 posZ;               // 0x2C
    u8 pad30[0x2C];         // 0x30 no access in retail or the prototype
    u16 animFrame;          // 0x5C current animation frame
    u16 animId;             // 0x5E animation id (Player.state for the player)
} SkinnedModel;

// A model placement record of the room file: D_800EC410_game.modelPlacements[i] places D_800B4E24_roomModels[i].
typedef struct ModelPlacement {
    u16 model;              // 0x0 entry of Game.modelTable (ModelTableEntry) the model is bound from
    u16 rot;                // 0x2 placement Y rotation: RotMatrixY (RotMatrixY, SDK) builds the type-3 model matrix from it; other types keep it in RoomModel.rotOrMtx
    u16 x;                  // 0x4 position, copied into RoomModel.posX
    u16 y;                  // 0x6
    u16 z;                  // 0x8
    u16 padA;               // 0x0A file data: no code reads it, in retail or the prototype
} ModelPlacement;

// An entry of D_800EC410_game.modelTable as RoomModel_BindFromTable_80015CE8 and Room_SetupModels_8003246C read
// it: they step the table by entry * 4 and read the halfword 4 bytes on, past the table's first word.
typedef struct ModelTableEntry {
    u8 pad0[4];             // 0x00 file data: no code reads it, in retail or the prototype
    u16 hdrOfs;             // 0x4 word offset of the model header in Game.modelTable
} ModelTableEntry;

// defined elsewhere; declared here for the prototypes below
struct AnimModel;
struct GadgetModel;
struct MonkeyAnim;
struct ProjVert;
struct ProjVertS16;
struct ProjVertXY;
struct RainbowModel;
struct RainbowVert;
struct RigidModelHdr;
struct ScreenVert;
struct SubdivQuadGT4;
struct VramMoveEntry;
union ModelPrims;

// src/game/graphics/anim.c
extern void Anim_DecodeFrame_80014D90(SkinnedModel *anim);
#ifndef DECLARES_Anim_SampleTable_80014E54
extern void Anim_SampleTable_80014E54(struct AnimModel *anim);
#endif
extern void Anim_SampleEntry_80014F10(SkinnedModel *anim, struct MonkeyAnim *e);
extern void Anim_BlendFrames_80014FC0(SkinnedModel *anim, s32 frameA, s32 frameB, s32 t);
extern int *Anim_FramePtr_80015260(void **obj, int i);
extern void Anim_BlendFramePtrs_8001528C(SkinnedModel *anim, PackedXYZ *p1, PackedXYZ *p2, s32 t);
extern void Model_GetRootTrans_800154FC(SkinnedModel *mdl, Bytes8 *out);
extern void Model_BuildBoneMats_80015524(SkinnedModel *mdl, s32 flags);
extern void Model_PoseBones_800157A0(SkinnedModel *mdl, s32 flags);
#ifndef DECLARES_Model_Bind_80015AE0
extern void Model_Bind_80015AE0(SkinnedModel *o, u8 *p);
#endif
extern void Model_BindWide_80015B50(SkinnedModel *o, u8 *p);
extern void Model_BindAuto_80015BC0(SkinnedModel *o, u8 *p);
#ifndef DECLARES_RoomModel_Bind_80015C54
extern void RoomModel_Bind_80015C54(RoomModel *rm, RoomModelHdr *hdr);
#endif
#ifndef DECLARES_RoomModel_BindFromTable_80015CE8
extern void RoomModel_BindFromTable_80015CE8(RoomModel *rm, s32 idx);
#endif
extern void Model_BindRigid_80015D30(struct GadgetModel *out, struct RigidModelHdr *hdr);
#ifndef DECLARES_Light_SetMode_80015D78
extern void Light_SetMode_80015D78(s32 mode, s16 r, s16 g, s16 b);
#endif

// The prim emitters' flags byte (scratchpad 0x1F8003F4), set by each draw before Model_EmitPrims_800180D8 and read by
// Model_EmitG3 / G4 / F3 / F4 / FT3 / GT3 / FT4 / GT4 and the subdividers; for the room's models
// RoomModels_Draw_80016F54 passes RoomModel_Draw_80017F1C bits 24-27 of RoomModelHdr.flags ORed with the room header's
// ROOMFILE_NO_FOG_BLEND (roomgrid.h; one of its branches the room header bit alone). Two bits named from the code, each
// with one meaning in every reader: NO_SUBDIV (read by Model_EmitFT4 and Model_EmitGT4 only): when clear, a quad that
// is not in the fog band and not semi-transparent, whose first GTE NCLIP value is above 0 and second below 0 and whose
// difference is 0x1388 or more, is split by Model_SubdivFT4_8001E848 / Model_SubdivGT4_8001DB94 (one level, two from an
// opz of 0x4E21); when set it is drawn as one prim. Those are the emitters' only calls into the subdividers.
// NO_FOG_BLEND (read by the G3 / G4 / FT3 / GT3 / FT4 / GT4 emitters): when clear, a face past the fog start is made
// semi-transparent (G3 / G4: past fogStart, with the blend bits from the face's data byte; FT3 / GT3 / FT4 / GT4: in
// the fog band, with blend mode 1 when that byte is nonzero and 0 when it is zero, FT3 instead choosing 0 with bit 8
// set and 1 without), and FT3 / GT3 / FT4 / GT4 also draw a fog polygon over a fog-band face that was not already
// semi-transparent and has a nonzero data byte (EMIT_FOG_OVERLAY); when set, neither happens. Bit 1 stays a number: it
// has several effects, a different set per emitter (the OT entry, the cull past the fog, the fog band); bit 8 (FT3's
// blend choice, set only through the room model bits) stays a number too.
#define EMIT_FLAG_NO_SUBDIV 0x2
#define EMIT_FLAG_NO_FOG_BLEND 0x4

// src/game/graphics/model.c
extern void RoomModel_Project_8001610C(RoomModel *model, MATRIX *m, s32 *out);
extern void Model_ProjectRigid_800161E0(struct GadgetModel *mdl, MATRIX *m, s32 *out);
extern void RoomModel_ProjectTurned_800162B4(RoomModel *o, struct ProjVert *out);
extern void Model_ProjectVerts_80016A80(SkinnedModel *mdl);
extern void Model_EnvMapUVs_80016BB4(SkinnedModel *mdl);
extern void Model_EnvMapUVsRigid_80016D80(struct GadgetModel *mdl);
extern void Model_DrawEnvOrLit_80016EDC(void *ot, void *verts, SkinnedModel *mdl);
extern void Model_Draw_80017CF4(void *ot, void *verts, BoundModel *mdl);
extern void Model_DrawWithClut_80017DB4(void *ot, void *verts, BoundModel *mdl, s32 clut);
extern void Model_DrawFlags0_80017E7C(void *ot, MATRIX *verts, RoomModel *model);
extern void RoomModel_Draw_80017F1C(void *ot, void *verts, RoomModel *m, s32 emitFlags);
#ifndef DECLARES_Model_EmitPrims_800180D8
extern void Model_EmitPrims_800180D8(void *ot, union ModelPrims p, void *verts);
#endif
extern void Model_DrawFlags7_8001A434(void *ot, void *verts, RoomModel *model);
extern void Model_DrawWireframe_8001C938(u32 *ot, struct ProjVertS16 *v, BoundModel *m);
extern void Model_DrawEnvMap_8001CE74(u32 *ot, struct ProjVertXY *v, BoundModel *m);
extern void Model_RainbowColours_8001D4C8(struct RainbowVert *vtx, s32 count);
extern void Model_DrawRainbow_8001D550(u32 *ot, struct ProjVertS16 *v, struct RainbowModel *obj);
extern void *Model_SubdivGT4_8001DB94(u32 *ot, void *prim, struct SubdivQuadGT4 *p, s32 depth);

// src/game/graphics/tim.c
extern void Tim_LoadList_80068D70(u32 *p);
extern void Vram_MoveList_80069148(struct VramMoveEntry *p);
extern void Vram_AnimateTextures_80069258(void);

// src/game/graphics/trail.c
extern void Ot_SkipEmptyRuns_8001F3C0(u32 ot);
extern void Model_WobbleBelowWater_8001F454(struct ScreenVert *verts, s32 count, s32 waterY);
extern void Shadow_Draw_8001F624(s32 *pos, s32 floorY, s32 size, s32 rot);
extern void Effect_DrawGlowLine_8002022C(SVECTOR *a, SVECTOR *b, s32 w, u32 color);
extern void Model_DrawScreen_800207D4(struct GadgetModel *m, SVECTOR *pos, SVECTOR *rot, VECTOR *scale);
// Model_DrawScreen_800207D4's draw mode, the scratchpad word its callers write before the call (from the code; its
// switch is the one reader). COLOURS copies the model's colours; DIM copies each one at a quarter (masked 0xFCFCFC,
// then >> 2), written by Pause_DrawRingButton for a button Pause_ButtonEnabled reports disabled; ENV_MAP draws the
// model env-mapped instead (Model_DrawEnvMap_8001CE74), written by the HUD's chip count and freeze gauge models. Not
// seen at work.
#define SCREEN_DRAW_COLOURS 0
#define SCREEN_DRAW_DIM 1
#define SCREEN_DRAW_ENV_MAP 2
#ifndef DECLARES_Model_SetFlatColour_80020A40
extern void Model_SetFlatColour_80020A40(ModelHdr **mdl, u16 uvOffset, u16 clut, u8 flags, u32 colour);
#endif
extern void Trail_Clear_8001F8A4(void);
extern void Trail_Push_8001F8D0(void);
extern void Trail_Draw_8001F974(void);
extern void Gte_SetProjection_80020AA8(void);

// Globals other files use too. One defined in C is defined in the file that owns it; the rest live in the image's disassembly.
extern MATRIX D_800AE920_identityMatrix;
extern MATRIX D_800AF180_aspectMatrix;
extern MATRIX D_800B1C90_rotX90Matrix;
#ifndef DECLARES_D_800E7980_viewMatrix
extern MATRIX D_800E7980_viewMatrix;
#endif
extern s16 D_800E798E_viewMatrixM21;
#ifndef DECLARES_D_800E7DC0_projVerts
extern s32 D_800E7DC0_projVerts[];
#endif
extern MATRIX D_800E9D20_boneMats[32];
#ifndef DECLARES_D_800E9D40_boneMat1
extern s32 D_800E9D40_boneMat1;
#endif
extern MATRIX D_800E9F00_gadgetBoneMat;
#ifndef DECLARES_D_800EA120_vertWork
extern s32 D_800EA120_vertWork;
#endif
extern s32 D_800EC084_fogScale;
extern MATRIX D_800EC090_viewCameraRotMatrix;
#ifndef DECLARES_D_800F47F0_poseMats
extern MATRIX D_800F47F0_poseMats[32];
#endif
#ifndef DECLARES_D_800F4810_poseMat1
extern MATRIX D_800F4810_poseMat1;
#endif
#ifndef DECLARES_D_800F49D0_gadgetPoseMat
extern MATRIX D_800F49D0_gadgetPoseMat;
#endif
extern SVECTOR D_800F4BF0_boneAngles[32];

#endif
