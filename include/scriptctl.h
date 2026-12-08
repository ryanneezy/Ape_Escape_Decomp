#ifndef SCRIPTCTL_H
#define SCRIPTCTL_H

// The control block of the scripted screens: one per overlay,
// D_80139B70_scriptCtl (results, bns.01D800), D_8013B9D8_scriptCtl (briefing,
// bns.021800) and D_80138CE0_scriptCtl (new gadget, bns.02D000). 0x60 bytes: the
// next symbol (the five animated models, e.g. D_80139BD0_models / D_80138D40_models)
// starts at +0x60. The first 0x10 bytes are the glyph cursor read by *_DrawText
// (x, y, clut, tpage, ot, scale); the rest is the script, camera and wipe state
// of *_RunScript, *_Update and *_Main. The results overlay also reaches `clut`
// through the absolute alias D_80139B74_scriptCtlClut, which stays as it is.
typedef struct ScriptCtl {
    s16 x;                  // 0x00 text position; *_DrawText advances it; *_RunScript sets it from each text event
    s16 y;                  // 0x02
    u16 clut;               // 0x04 glyph CLUT (0x3FDF, or 0x1B in the race and briefing screens)
    u16 tpage;              // 0x06 glyph texture page (0x26; 6 in the era intro)
    u32 *ot;                // 0x08 OT slot for the text: &game.db[bufIdx].otTerm (Game + 0x4080), set every frame, so it draws after ot[0]
    s32 scale;              // 0x0C glyph size (0x10 or 0x20)
    SVECTOR eye;            // 0x10 camera eye (script op 0x40 n=17), first argument of *_LookAt
    SVECTOR target;         // 0x18 camera target (script op 0x40 n=16), second argument of *_LookAt
    u16 *pc;                // 0x20 script program counter; *pc == 0x3FC0 is the end
    u16 *loopPc;            // 0x24 loop mark (op 0x240 sets it, op 0x280 jumps back)
    s16 wipePhase;          // 0x28 open/close wipe, SCRIPT_WIPE_*
    s16 wipeStep;           // 0x2A wipe frame, 0..11 opening, 10..0 closing
    s16 wipeBuf;            // 0x2C draw buffer frozen on screen during the wipe; picks tpage 0x180/0x190
    void *counterLimits;            // 0x30 a section of the file at 0x80154000 (results: entry 12, Results_Update_801368FC; new gadget:
                            //      the section at +0x1C, NewGadget_SetCounterLimits_801383B4). Only NewGadget_RunScript_801374CC reads it, as
                            //      {count; {u16, u16} ents[]}: once `counter` passes every entry's second halfword it sets
                            //      SCRIPT_COUNTER_RELEASE. What the entries mean is not known
    s16 eyeToX;             // 0x34 camera eye lerp destination (op 0x40 n=19) ...
    s16 eyeToY;             // 0x36
    s16 eyeToZ;             // 0x38
    s16 eyeSteps;           // 0x3A ... and the frames left
    s16 targetToX;          // 0x3C camera target lerp destination (op 0x40 n=18) ...
    s16 targetToY;          // 0x3E
    s16 targetToZ;          // 0x40
    s16 targetSteps;        // 0x42 ... and the frames left
    s32 wait;               // 0x44 script wait count (op 0x1C0 sets it, op 0x200 counts it down)
    union {                 // per screen (seen in game)
        struct {
            s32 hideModels;     // 0x48 bit i: Results_UpdateModels skips model i (Results_SelectVoiceAndRank sets bits 0/1 in
                                //      modes 0xC / 0x14 from progress bytes 4 / 5; with both set the girl and the professor
                                //      are missing from the results room, and bit 1 also drops the XA line)
        } results;
        struct {
            s32 extraModel;     // 0x48 1 in the amusement-park (Room_Kind 11, Specter Land) era intro: binds room model 4 and
                                //      draws it on the presenter's bone 1 (in game: a wooden frame behind him and a striped
                                //      spring with a green ball in front, gone when this is held at 0)
        } briefing;
        struct {
            s32 gadgetId;       // 0x48 the gadget the screen hands over (include/gadget.h ids; room 6 -> 2, the Monkey Radar,
                                //      room 0xF -> 3, the Slingshot, as NewGadget_DrawGadget spins it); alias D_80138D28_gadgetId
        } newGadget;
    } u;                    // 0x48
    s32 xaTrack;            // 0x4C XA voice line played by op 0x3C0 (results, new gadget)
    s32 resultLoopAnim;              // 0x50 results only (Results_SelectVoiceAndRank_80138F8C): 0, or for time attack 4 = slower than
                            //      the rank-time table's first entry, 5-7 = this run's rank 1-3 when it beats the best time's
                            //      rank, else 3 = new best time, 8 = not; script op 0x400 copies it into models[n].unk70, the
                            //      animation entry Results_UpdateModels_80137F48 loops back to
    u8 pad54[4];            // 0x54 no access in retail or the prototype
    u32 counterFlags;       // 0x58 SCRIPT_COUNTER_*
    s32 counter;            // 0x5C frame counter for ops 0x340 / 0x380
} ScriptCtl;

// ScriptCtl.counterFlags, from the code, per screen (the results, briefing and new-gadget overlays each have a copy of
// the script runner). RUN: op 0x300 writes it alone (RELEASE cleared); while it is set the runner adds 1 to `counter`
// before each pass (up to 0xFFFF). RELEASE: read only by op 0x340, in the briefing and new-gadget runners: until it is
// set the op holds the script there and counts `wait` down. The new-gadget runner sets it once `counter` is past the
// second halfword of every `counterLimits` entry; the briefing and results runners on every counted pass (the results
// runner has no op 0x340, so nothing reads it there and its write stays a number).
#define SCRIPT_COUNTER_RUN 0x1
#define SCRIPT_COUNTER_RELEASE 0x2

// ScriptCtl.wipePhase, seen on the results screen after Raining Lake (room 0x02), cookies held at 5 by hand, Cross
// pressed once with the picture shown. The new-gadget screen's copy and Briefing_Screen_801375B4's run the same steps
// (from the code); Briefing_Intro_80136A1C uses the same values, but its one wipe block serves both ways and its
// closing ends the screen at the last step without SCRIPT_WIPE_DONE (from the code). Each step of the screen loop is
// two VSyncs.
#define SCRIPT_WIPE_START 0             // the wipe's first step: one row at the closing's start; before opening it read
                                        // 0 from the overlay's load on, 153 VSyncs, the last of them the opening's
                                        // start (from the code it sets 0 there) (seen in RAM)
#define SCRIPT_WIPE_RUNNING 1           // 20 VSyncs each way (wipeStep 1 to 10 opening, 9 to 0 closing): opening, a
                                        // band of the picture grew up and down from a thin line across the middle;
                                        // closing, the picture shrank to a band, then to a short line (seen in game)
#define SCRIPT_WIPE_DONE 2              // opened: the whole picture shown until the Cross press, 175 VSyncs; closed:
                                        // black but for a short line on the first shot, 22 VSyncs, then the block read
                                        // 0 (seen in game)

// One of the scripted screens' five animated models (0x88 bytes): D_80139BD0_models (results), D_8013B730_models
// (briefing), D_80138D40_models (new gadget). The head is a model object's (the Zako layout, include/zako.h);
// *_UpdateModels advances the animation and runs the facing / position lerps the script ops start.
typedef struct ScriptModel {
    struct ModelHdr *model; // 0x00 model header
#ifdef APE_NATIVE
    void *colours;          // SkinnedModel.colours
    void *prims;            // SkinnedModel.prims
    void *bones;            // SkinnedModel.bones
    void *verts;            // SkinnedModel.verts
#else
    u8 pad04[0x10];         // 0x04 same bytes as the model slots SkinnedModel.bones/colours/prims/verts
                            //      (Model_Bind_80015AE0, Model_DrawWireframe_8001C938 get this object as its model)
#endif
    MATRIX *boneMats;           // 0x14 MATRIX * per bone
    u32 *animData;          // 0x18 animation data (after the anim table)
#ifdef APE_NATIVE
    s16 rootTrans[3];       // SkinnedModel.rootTrans
    u16 rootPad;
#else
    u8 pad1C[8];            // 0x1C the shared object layout's SkinnedModel slot (rootTrans); no access in retail or the
                            //      prototype
#endif
    s32 posX;               // 0x24 position
    s32 posY;               // 0x28
    s32 posZ;               // 0x2C
    u8 pad30[0x2C];         // 0x30 the shared object layout's CollisionShape slots (moveX .. floorObj); no access in
                            //      retail or the prototype
    u16 animFrame;          // 0x5C current animation frame
    s16 anim;               // 0x5E current animation (index into anims)
    s16 dirX;               // 0x60 facing direction
    s16 dirY;               // 0x62
    s16 dirZ;               // 0x64
    u8 pad66[0xA];          // 0x66 no access in retail or the prototype
    s16 loopAnim;           // 0x70 animation started when the current one passes its end; -1 holds the last frame
    u16 flags;              // 0x72 SCRIPT_MODEL_*
    struct AnimRange *anims; // 0x74 {start, end} per animation
    s16 dirToX;             // 0x78 facing lerp destination
    s16 dirToY;             // 0x7A
    s16 dirToZ;             // 0x7C
    s16 dirSteps;           // 0x7E frames left in the facing lerp
    s16 posToX;             // 0x80 position lerp destination
    s16 posToY;             // 0x82
    s16 posToZ;             // 0x84
    s16 posSteps;           // 0x86 frames left in the position lerp
} ScriptModel;

// ScriptModel.flags, from the code: written whole by script op 0x000 + n (the value from the script) and cleared as
// each screen binds its models. ACTIVE: Results_UpdateModels_80137F48, Briefing_UpdateModels_801399DC and
// NewGadget_UpdateModels_80137DEC skip a model without it (no facing or position lerp, no animation step, no draw).
// SPLIT_DRAW, read by the briefing's only: the model is drawn solid above a screen row (Briefing_ClampVertsY_80139F18
// mode 1) and as a wireframe below it (mode 0), the row moving with a sine of the frame counter, and
// Briefing_CopySplitRow_80139E44 copies that row; in GAME_MODE_RACE_BRIEFING such a model is posed but not drawn. The
// results and new-gadget screens test bit 0 only; the game-over screen only clears the field.
#define SCRIPT_MODEL_ACTIVE 0x1
#define SCRIPT_MODEL_SPLIT_DRAW 0x2

#endif
