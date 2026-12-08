#ifndef CAMERA_H
#define CAMERA_H

// The camera system.
//
// D_800E6990_cameraCtl (CameraCtl, 0x7C bytes) picks which camera actor drives the
// view and blends between them. D_800B4E00_cameras is a POINTER to 12 camera actors
// (CameraActor, 0xB0 bytes each) that Camera_InitRoom_80047774 allocates with
// Mem_BumpAlloc_8008C298(0x840) when a room loads. Camera_Update_80047BF0 runs them on each non-exit frame of Game_InGame
// and writes Game.cameraEye / Game.cameraAt.
//
// Several CameraCtl fields also have their own alias symbols (D_800E6996_camCurType,
// D_800E69A0_camShift, D_800E69A8_camFollowCam, D_800E69C2_camLookMode, D_800E69C8_camRadarView, D_800E69D6_camSlingshotAim, ...). Keep those as
// they are: changing the symbol can change how the compiler shares address loads.

// A camera zone: an axis-aligned box in the room's camera data (0x30 bytes).
// Spike standing inside it (Camera_FindZone_8004BDB8) starts its camera script (Camera_UpdateZone_8004BF40).
typedef struct CameraZone {
    s16 script;             // 0x00 index into the script list whose name matches (Camera_InitRoom_80047774)
    u16 flags;              // 0x02 bits 0-3 camera actor, 8-9 once / once off, 13-14 mode, 15 entered (CAMZONE_*)
    s16 x, y, z;            // 0x04 box centre
    s16 w, h, d;            // 0x0A box size
    s32 name[8];            // 0x10 32-byte name, matched against CameraScriptRef.name
} CameraZone;

// CameraZone.flags. Seen in RAM in four rooms with Spike placed by hand into and out of zones (the zone search tests
// his position 0x80 above his feet, from the code), cookies held at 5 by hand, no input, camera not held: Dinosaur
// Valley room 0x05 (he went into PLAYER_STATE_DEATH 0x22 / 0x23 where he was placed, cookies held, cause not told
// apart, and the room restarted), Specter's Factory room 0x3C (placed above an orange floor: PLAYER_STATE_HURT twice
// and PLAYER_STATE_LAUNCHED three times, thrown up and down, cause not told apart), The Great Wall room 0x29 (he
// fell, landed and stood; after the second drop PLAYER_STATE_LAND_HURT 0x4B, cut at the end) and Raining Lake room
// 0x02 (he fell into water twice, PLAYER_STATE_SWIM_STILL; after the placement back, jump states 8 / 9 with no button,
// cause not told apart). Every entry and leaving below was made by a placement unless it says otherwise.
#define CAMZONE_CAMERA_MASK 0xF         // the camera actor the zone runs, 0 = none (from the code)
// Bits 8 and 9, from the code only: they come from the room file (the script list entry's flags, copied by
// Camera_InitRoom_80047774) and their one reader is Camera_FindZone_8004BDB8, which skips a zone whose bits 15, 9 and
// 8 read 1, 0 and 1: with ONCE and without ONCE_OFF the zone is found only until Spike has entered it once
// (CAMZONE_FLAG_ENTERED); ONCE_OFF does nothing without ONCE. No zone in the room scenes' load printouts had either
// bit (190 zones in 59 scenes), so neither was seen at work.
#define CAMZONE_FLAG_ONCE 0x0100
#define CAMZONE_FLAG_ONCE_OFF 0x0200
#define CAMZONE_MODE_MASK 0x6000        // bits 13-14, the zone's mode (from the code)
#define CAMZONE_MODE_ON_ENTRY 0x0000    // a camera actor made each time Spike enters (it becomes the view's script
                                        // camera) and freed each time he leaves (from the code): room 0x3C's zone
                                        // 1 read 0x8004 (actor 4, camera count 4 -> 5) from each of four entries'
                                        // rows (two of them when he was thrown up into it) and 0x8000 (count back
                                        // to 4) from each of four leaving rows (three when he dropped below it);
                                        // room 0x05's zone 1 the same once
#define CAMZONE_MODE_AT_LOAD 0x2000     // a type-5 camera actor made for it when the room loads (Camera_InitRoom,
                                        // from the code); each of the 63 such zones in 32 of 59 room scenes read
                                        // a type-5 actor in its low bits at load (load printouts)
#define CAMZONE_MODE_KEEP_VIEW 0x4000   // on each entry its script starts on a new camera actor that does not take the
                                        // view (Camera_StartScript_8004BB88 keepCur 1, from the code). Seen in RAM in
                                        // room 0x02 (placed by hand into zone 0 twice; he fell into water each time,
                                        // and after the placement back took jump states 8 / 9 with no button, cause
                                        // not told apart): the zone's script (load printout: op 3 eye height -1490,
                                        // op 4 distance 1360, op 2 end) made its actor and freed it in the same
                                        // VSync (exec watches on
                                        // Camera_Create_80047204 and Camera_Free_800472B0, called from the script
                                        // runner), so the camera count stayed 3; the follow camera's eye-height and
                                        // distance overrides read on (-1490, 1360) for the 12 rows he was inside and
                                        // off from the leaving row
#define CAMZONE_MODE_OFF 0x6000         // never found by the zone search (from the code): room 0x29's zone 0 read
                                        // 0x6000 and the zone in use read none on all 280 rows Spike was inside it
#define CAMZONE_FLAG_ENTERED 0x8000     // set the first time Spike enters, kept after he leaves: from the entry
                                        // row in rooms 0x3C, 0x05 and 0x02 (room 0x02's zone 0x4000 -> 0xC000);
                                        // clear again after room 0x05's restart (the room's zones reloaded)

// CameraActor.zoneMode, from the code. Only Camera_SetScript_8004BAF8 writes it: Camera_InitRoom_80047774 passes the
// zone's mode bits >> 13 for a CAMZONE_MODE_AT_LOAD zone only, so its camera reads 1, and Camera_StartScript_8004BB88
// passes 0. Its one reader, Camera_Select_80046E08, takes a zone camera reading 1 as kind 5 (a camera made at load:
// cut to when its snap is set, else not taken while its lookDir points away from Spike as seen from the current eye).
#define CAMERA_ZONEMODE_AT_LOAD 1

// A camera script list entry (0x28 bytes). A script's address is the list's
// base plus `offset` (Camera_SetScript_8004BAF8).
typedef struct CameraScriptRef {
    u16 flags;              // 0x00 copied into the matching zone's flags (Camera_InitRoom_80047774)
    u16 offset;             // 0x02 script offset from the list base
    u8 pad4[4];             // 0x04 file data: no code reads it, in retail or the prototype
    s32 name[8];            // 0x08 32-byte name
} CameraScriptRef;

// The table scripts' list (Game.cameraTable): two words, then the script list.
typedef struct CameraTable {
    u32 unk0;                  // 0x00 file data: no code reads it, in retail or the prototype
    u32 unk4;                  // 0x04 file data: no code reads it, in retail or the prototype
    CameraScriptRef unk8[0];   // 0x08 the script list (CameraCtl.tblList)
} CameraTable;

typedef struct CameraCtl {
    u16 zoneCount;          // 0x00 number of CameraZones
    u16 camCount;               // 0x02 live camera actors (Camera_Create ++, Camera_Free --)
    u16 curIdx;                 // 0x04 camera actor driving the view (Camera_SetCurrent_80046DCC)
    u16 curType;            // 0x06 its type (D_800E6996_camCurType)
    struct CameraActor *cur;    // 0x08 &D_800B4E00_cameras[curIdx]; Camera_Blend reads its eye/at
    u8 zoneDelay;               // 0x0C zone-change countdown (Camera_UpdateZone_8004BF40); only 0 and 1 are written, so a change is
                                //      taken the same frame
    u8 zone;                // 0x0D zone Spike is in, 0xFF = none (D_800E699D_camZone)
    u8 selIdx;                  // 0x0E camera chosen by Camera_Select_80046E08
    u8 selKind;             // 0x0F its kind (1 follow, 2 look, 3 radar, 4/5 zone camera)
    SVECTOR shift;          // 0x10 added to eye and at once, then cleared (Camera_Update; D_800E69A0_camShift)
    u8 followCam;           // 0x18 type-1 follow camera (D_800E69A8_camFollowCam)
    u8 lookCam;             // 0x19 type-2 camera for lookMode / slingshotAim
    u8 radarCam;            // 0x1A type-3 camera for radarView
    u8 scriptCam;           // 0x1B the active script camera, 0xFF = none: set by Camera_UpdateZone for a camera zone and by
                                //      Camera_StartScript when the started script takes the view (keepCur 0) (seen in game: the stage-exit sequence sets 4 with no zone)
                                //      (D_800E69AB_camScriptCam)
    SVECTOR fromEye;        // 0x1C eye when the camera switched (blend start)
    SVECTOR fromAt;         // 0x24 at when the camera switched
    s16 geomScreen;             // 0x2C passed to SetGeomScreen (Camera_SetGeomScreen_80046DA0; 0x148)
    u8 blendMode;               // 0x2E CAMERA_BLEND_*: how blend decays (Camera_Blend_80048010)
    u8 denyBlink;           // 0x2F 12 when a view change is refused; HUD blinks while it counts down
    u16 blend;                  // 0x30 0x80 = all fromEye/fromAt, 0 = all the camera (Camera_Blend_80048010)
    u8 lookMode;                // 0x32 CAMERA_LOOK_*: CAMERA_LOOK_ON = look view (Camera_EnterLook_800483B8, L2; D_800E69C2_camLookMode). The game's help text calls it the "Moveable Camera" / "Look Around camera" (PAL .bin 0x2A0FF9 / 0x2ABEF1), and the follow camera the "Normal Camera" (0x2A1077)
    u8 unk33;                   // 0x33 cleared by Camera_InitRoom and every frame by Camera_FirstPerson; nothing reads it
    s16 eyeYOverride;       // 0x34 replaces the follow camera's eyeOfsY when useEyeY
    s16 distOverride;       // 0x36 replaces the follow camera's baseDist when useDist
    u8 radarView;               // 0x38 1 = Monkey Radar close-up (Camera_UpdateRadar_8004877C; D_800E69C8_camRadarView). The game's help text calls it the "Monkey Camera" (PAL .bin 0x2A192E) and the radar's "close-up view" (0xC9D5C)
    u8 pad39;                   // 0x39 only Game_ResetActors_80010B50's clear of the whole block touches it; no other
                                //      access in retail or the prototype
    u8 darkenCount;              // 0x3A frames of screen darken left (Camera_StartDarkenFade / Camera_UpdateDarkenFade)
    u8 darkenLevel;              // 0x3B passed to Screen_Darken_800469B0 (subtractive full-screen TILE)
    s8 darkenStep;           // 0x3C added to darkenLevel each frame
    u8 pad3D;                // 0x3D only Game_ResetActors_80010B50's clear of the whole block touches it; no other
                             //      access in retail or the prototype
    u8 locked;                  // 0x3E 1 = stage-clear shot: skips the zone check, and refuses look mode and recenter (Camera_StartStageClearShot_8004BC10 sets it; Camera_InitRoom clears)
    u8 useEyeY;             // 0x3F eyeYOverride is active (camera script op 3)
    u8 useDist;             // 0x40 distOverride is active (camera script op 4)
    u8 forced;              // 0x41 a scripted camera was forced (Camera_StartStageClearShot_8004BC10/BC7C/BCBC)
    u8 forceFollow;             // 0x42 1 = select the follow camera over the zone camera (Camera_ForceFollow_8004B5A0, stage camera hooks); Camera_UpdateZone clears (D_800E69D2_camForceFollow)
    u8 unk43;                   // 0x43 only cleared (Camera_InitRoom); nothing reads it
    u8 unk44;                   // 0x44 only cleared (Camera_InitRoom); nothing reads it
    u8 pad45;                   // 0x45 only Game_ResetActors_80010B50's clear of the whole block touches it; no other
                                //      access in retail or the prototype
    u8 slingshotAim;            // 0x46 1 = Slingshot targeting view (Camera_StartSlingshotAim_8004B4D8; D_800E69D6_camSlingshotAim), toggled by L2 with the Slingshot held (Camera_UpdateLook_80048474); the game calls it the "target view" (PAL .bin 0x297D4E, "Press L2 button for targeting" 0xC9DF4)
    u8 followDone;              // 0x47 the follow camera already ran this frame (Camera_FollowStep_80049614; Camera_Update clears)
    u8 radarHeightNeg;          // 0x48 1 = the radar target's height (Monkey.height, +0x46) is negative: Camera_FocusRadarTarget lowers its focus by 0x180 and Camera_FollowStep (mode != 0) uses eye offset 0 / look-at offset -0x8C; reset only while a target is set
    CameraZone *zones;      // 0x4C
#ifdef APE_NATIVE
    uintptr_t tblBase;
#else
    s32 tblBase;            // 0x50 Game.cameraTable: base of the table scripts
#endif
    u16 *dataBase;          // 0x54 cameraData + hdr+0xE: u16 count, then dataList (base of the data scripts)
    CameraScriptRef *tblList;  // 0x58 Game.cameraTable + 8
    CameraScriptRef *dataList; // 0x5C dataBase + 8 bytes
    u8 *eventCams;          // 0x60 32-byte event cameras (EventCam_Start)
    u8 *seqCams;                // 0x64 32-byte entries played in order (EventCam_StartSequence / EventCam_UpdateSequence; D_800E69F4_camSeqCams)
    u16 eventCamCount;      // 0x68
    u16 seqCamCount;        // 0x6A
    SVECTOR focus;              // 0x6C point the cameras track (Spike, or the radar target: Camera_FocusSpike / Camera_FocusRadarTarget)
    SVECTOR focusDir;       // 0x74 facing of that point
} CameraCtl;                // 0x7C: Game_ResetActors_80010B50 clears 0x1F words; D_800E6A10_camShake is at +0x80

// CameraCtl.lookMode, seen in Fossil Field room 0x01 with Spike standing (PLAYER_STATE_IDLE) and cookies held at 5 by
// hand: L2 pressed at VSyncs 40, 160 and 220, L1 at 300. From the code L2 enters it only with Spike standing or
// swimming still and neither the Radar nor the Slingshot in his hand, and L2 or L1 ends it.
#define CAMERA_LOOK_OFF 0               // the camera behind Spike, Spike in the shots (seen in game); back on row 164
                                        // (the L2 press at 160) and row 304 (the L1 press at 300)
#define CAMERA_LOOK_ON 1                // the help text's "Look Around camera": rows 44-163 and 224-303 (the L2
                                        // presses at 40 and 220), 120 and 80 VSyncs; Spike not in the shots and the
                                        // white box ahead of him nearer in the view (seen in game)

// CameraCtl.blendMode: how Camera_Blend_80048010 steps `blend` (0x80 all the old view, 0 all the new camera's) down
// on each update after Camera_Select_80046E08 switched cameras, from the code; STEP_EASE and EASE also seen in RAM (one
// row per VSync, the game updating every second VSync). Camera_Select writes only when the chosen camera changes: EASE
// when lookCam (the look view's and the Slingshot aim's camera) is taken or left, CUT when the radar camera is taken
// or left or a zone camera of kind 5 with `snap` set is taken, STEP_EASE when the follow camera is taken from a zone
// camera (kind 4 / 5), else STEP; a kind-5 camera without `snap` is not taken while its lookDir points away from Spike
// as seen from the old camera's eye, and a forced script camera gets blend 0 at once. Camera_InitRoom_80047774 writes
// STEP.
#define CAMERA_BLEND_STEP 0      // 3 a step from 0x20 up, 1 below (from the code)
#define CAMERA_BLEND_STEP_EASE 1 // 8 a step from 0x30 up, then 7/8 a step: seen in Urban City room 0x36 as Spike,
                                 // placed by hand in a camera zone (where he fell 428 in y with no input), walked out
                                 // of it with the left stick held (also held for 120 VSyncs before the placement),
                                 // cookies held at 5 by hand: 120 on its first row, 0 from the 57th VSync on
#define CAMERA_BLEND_EASE 2      // 3/4 a step: seen in Fossil Field room 0x01 when L2 took the look camera, Spike
                                 // standing, cookies held at 5 by hand (an L2 press 80 VSyncs earlier was not taken;
                                 // later the Radar was written into his hand by hand and the record stopped at the
                                 // next L2 press): 96 on its first row, 0 from the 29th VSync on
#define CAMERA_BLEND_CUT 3       // blend 0 at once (from the code)

// A camera actor: D_800B4E00_cameras points at 12 of them (0x840 bytes from Camera_InitRoom_80047774), 0xB0 bytes each.
// Types: 1 follow (Camera_UpdateFollow_800482E0), 2 look/aim (Camera_UpdateLook_80048474), 3 radar close-up
// (Camera_UpdateRadar_8004877C), 4/5 zone and event cameras that run camera scripts
// (CameraScript_Run_8004C338, moved by Camera_MoveScripted_8004CA90).
typedef struct CameraActor {
    u8 type;                // 0x00 0 = free
    u8 unk1;                // 0x01 no access in retail or the prototype
    u8 slot;                    // 0x02 own index (Camera_Create_80047204); script op 2 frees it
    u8 motionHook;              // 0x03 nonzero: Camera_MoveScripted calls D_800AF220_camMotionHooks[motionHook](cam) instead of its own motion (script op 23)
    s16 baseDist;           // 0x04 default distance (0x460)
    s16 eyeOfsY;            // 0x06 eye height above the focus (-0x172)
    s16 atOfsY;             // 0x08 look-at height above the focus (-0x6E)
    SVECTOR eye;            // 0x0A camera position
    SVECTOR at;             // 0x12 look-at point
    s16 lastFocusX;             // 0x1A focus x at the last follow step; stillFrames counts while unchanged
    s16 lastPosY;             // 0x1C Spike's (or the radar target's) y at the last follow step, not the focus point's (that is 0x80 higher):
                                //      equal to Spike's posY on every frame of a walk and two jumps (seen in game)
    s16 lastFocusZ;             // 0x1E focus z at the last follow step
    u8 pad20[0xC];              // 0x20 no access in retail or the prototype
    s32 roll;                   // 0x2C view roll passed to Camera_LookAt_80046690 each frame (rotation about the view Z axis when nonzero); 0 from Camera_InitActor, written by bns.0AB000's room 0x53 boss camera hook (bossCtl.roll degrees * 4096 / 360) and bns.09C000's ride follow camera (eased turn term, clamped +-0x2BC)
    u8 stillFrames;             // 0x30 frames the focus hasn't moved (Camera_TrackFocus vs lastFocus; radar: target velocity zero)
    u8 moveFrames;              // 0x31 frames the focus is moving (follow: left stick leftMag > 0x64; radar: target velocity nonzero); gates the auto swing-behind
    u8 recenterTimer;           // 0x32 frames of the swing behind Spike (0x18, Camera_StartRecenter on an L1 press; the game's help text calls it the "Back Camera", PAL .bin 0x2A10A9); ends early when within 0xB of the target
    u8 snap;                    // 0x33 nonzero = switch to this camera with a cut (Camera_Select); the follow step then places eye/at directly and clears it
    u8 swingTimer;              // 0x34 frames (5 or 8) after the eye hits terrain: yawDiff decays 15/16 per frame, and d-pad yaw, the baseDist restore and the velocity lead are held off
    u8 blockHold;               // 0x35 frames (6) left after the ground between the eye and the eye target rose over 0x100 above the eye target; while nonzero the follow camera re-probes and pulls in
    u8 blockFrames;             // 0x36 frames the eye-to-eye-target ground probe was blocked (capped 0xFF); >= 5 pulls dist in by 0x30 to 0x180 and copies it to baseDist
    u8 clearFrames;             // 0x37 frames the probe found no block while the focus moves (capped 0xFF); >= 0xD eases baseDist back to 0x460
    s32 dist;               // 0x38 distance from the focus (orbit radius in script mode 5)
    s32 unk3C;              // 0x3C no access in retail or the prototype
    s32 yaw;                // 0x40 heading around the focus (Math_AngleXZ)
    s32 prevYaw;                // 0x44 yaw at the end of the last follow step; a blocked second probe restores it
    s32 behindYaw;              // 0x48 the yaw that puts the camera behind the focus direction (Camera_TrackFocus_80048DF0); the L1 Back
                                //      Camera swings yaw onto it (seen in game)
    s32 yawDiff;            // 0x4C yaw - facing, wrapped to +-0x800
    u8 pad50[2];            // 0x50 no access in retail or the prototype
    s16 eyeNudgeY;              // 0x52 eye y added each follow step, decaying 7/8 (set from Spike's step up/down, or 8 when pulled in close)
    u8 pad54[6];                // 0x54 no access in retail or the prototype
    s16 atNudgeY;               // 0x5A look-at y added each follow step, decaying 7/8, capped 0x60
    u8 pad5C[4];                // 0x5C no access in retail or the prototype
    s32 turnRate;               // 0x60 cross product of focusDir with last frame's (>>12): how fast the focus turns; the auto swing-behind needs |turnRate| < 0x640
    SVECTOR prevFocusDir;       // 0x64 focusDir as of the last Camera_TrackFocus
    s16 inputEyeY;                // 0x6C eye y added per frame from d-pad up/down or the radar left stick (+-0x30, clamped to the focus y band)
    s16 inputYaw;                 // 0x6E yaw added per frame from d-pad left/right or the radar left stick (+-0x22)
    s32 recenterYaw;            // 0x70 yaw during a recenter, eased 7/8 toward recenterTo each frame
    s32 recenterTo;             // 0x74 recenter target yaw (facing when it started)
    u8 pad78[8];                // 0x78 no access in retail or the prototype
    u8 rcSwing;                 // 0x80 RC Car view: how fast the follow camera swings behind (0, or 0x10-0x28 from the car's screen depth)
    u8 rcAim;                   // 0x81 1 = RC Car view turns focusDir toward the car (set on gadget switch / rightMag > 20, cleared by recenter)
    s16 *script;            // 0x84 camera script program counter (CameraScript_Run)
    s16 timer;              // 0x88 frames left; nonzero pauses the script
    s16 duration;           // 0x8A timer's start value
    s16 orbitSpeed;         // 0x8C angle step in script mode 5
    u8 zoneMode;                // 0x8E zone flags bits 13-14 (Camera_SetScript_8004BAF8); CAMERA_ZONEMODE_*
    u8 unk8F;               // 0x8F no access in retail or the prototype
    u8 mode;                    // 0x90 script motion mode (Camera_MoveScripted_8004CA90: 2, 5, 7, CAMERA_SCRIPT_MODE_*)
    u8 aim;                     // 0x91 focus source for Camera_GetAimPoint_8004B914 (0 Spike, 1 none, 2 zone point)
    u8 unk92;                   // 0x92 script op 14 = 0, op 15 = 1; Camera_InitScripted clears; nothing reads it
    u8 zoneIdx;             // 0x93 zone that owns this camera, 0xFF = none
    SVECTOR lookDir;        // 0x94 a unit look direction for script modes 7-9 (eye -> aim point, or toward Spike); in the
                            //      stage-exit script it stays length 0x1000 while it turns (seen in game)
    SVECTOR vel;            // 0x9C per-frame step (mode 7; mode 5 uses vx for dist, vy for height)
    s16 aimFwd;                 // 0xA4 aim distance ahead of Spike (Camera_GetAimPoint_8004B914; script op 13)
    s16 aimOfsY;              // 0xA6 y offset added to the aim point (y grows down)
    SVECTOR anchor;         // 0xA8 fixed point for modes 8/9
} CameraActor;

// CameraActor.mode values; 8 and 9 seen in game. From the code script ops 20 and 25 write them
// (CameraScript_Run_8004C338) and Camera_MoveScripted_8004CA90 moves by them; a room's zone cameras (type 5) run their
// scripts as the room loads and keep the mode with timer -1. Load printouts of 81 saved room scenes: 63 rooms have
// camera zones; 33 of them have mode-8 zone cameras (63 cameras) and 6 have mode-9 ones (8 cameras); no other mode was
// on a zone camera. Seen with Spike in the zone (the zone's camera the active script camera, CameraCtl.scriptCam), no
// camera hold, cookies held at 5 by hand. The follow, look and radar cameras read 238, 223, 173, 51 or 255 there. ORBIT
// and GLIDE from the code (Camera_MoveScripted_8004CA90 is the only reader; it returns while the camera's timer is 0,
// and with a motion hook set it calls the hook instead of reading the mode): ORBIT (script op 19) puts the eye on a
// circle round the aim point, the angle stepping by orbitSpeed, dist changing by vel's x and the eye's y by vel's y on
// each update; GLIDE (op 18) adds vel, a speed along the unit eye-to-aim direction taken at the op, to the eye on each
// update. GLIDE also seen in RAM: the leave-stage camera script, started in Fossil Field room 0x01 by a call made by
// hand (CameraScript_Event_8004BA2C(2), the call a camera script's op 22 with 2 makes), cookies held at 5 by hand,
// read it for 28 VSyncs, then 3 to the record's end; the view's eye (read in one of the two records) moved in both
// modes (what moved it not told apart: the motion hook was not read). 0, 1 and 3 have no case there (the switch leaves
// the eye where it is) and stay numbers, as does 2 (the eye set to the aim point, as the look-at is).
#define CAMERA_SCRIPT_MODE_QUARTER_FOLLOW 8 // Urban City room 0x36's zones 2 and 3 (Spike placed by hand in one,
                                            // the stick held in both): the view's eye moved about a quarter of
                                            // Spike's x / z movement (40 of 151 and 243 of 967; 236 of 970 and 144
                                            // of 595), its y unchanged (seen in RAM); Spike small in the view from
                                            // high above in zone 3 (seen in game). From the code the eye is the
                                            // script's point plus a quarter of Spike's x / z offset from it
#define CAMERA_SCRIPT_MODE_FIXED_EYE 9      // Dark Ruins room 0x0D's zone 0 (Spike placed by hand above its slope;
                                            // he dropped onto it and slid, 1,836 down in y in the zone): the view's
                                            // eye unchanged for the 110 VSyncs he was in it (seen in RAM); Spike far
                                            // down a lit corridor (seen in game). From the code the eye is held at
                                            // the script's point for as long as the mode runs
#define CAMERA_SCRIPT_MODE_ORBIT 5
#define CAMERA_SCRIPT_MODE_GLIDE 7

// A vehicle camera hook of the stage overlays (D_80141390_specterFactoryTankCams, D_8014440C_tvTowerTankCams).
typedef void (*VehicleCamFn)(int);

// One event camera (0x20 bytes): an entry of CameraCtl.eventCams (EventCam_Start_8004D3BC)
// or CameraCtl.seqCams (EventCam_UpdateSequence_8004D7C0). EventCam_Load_8004D154 turns it
// into the per-frame steps of D_800B8D80_eventCam.
typedef struct EventCamEntry {
    SVECTOR eye;            // 0x00 start eye
    s16 endX;               // 0x08 end eye
    s16 endY;               // 0x0A
    s16 endZ;               // 0x0C
    s16 frames;             // 0x0E length in frames (0 -> 1)
    s16 angles[3];          // 0x10 start view angles; the view direction is column 2 of their rotation matrix
    u8 next;                // 0x16 event camera to chain to + 1 (0 = none)
    u8 unk17;               // 0x17 file data: no code reads it, in retail or the prototype
    s16 endAngles[3];       // 0x18 end view angles
    s16 unk1E;              // 0x1E file data: no code reads it, in retail or the prototype
} EventCamEntry;

// Event camera playback: the single object D_800B8D80_eventCam, 0x30 bytes (the next
// symbol, D_800B8DB0_groundGrid, starts at +0x30; nothing past 0x29 is touched).
// EventCam_Load_8004D154 fills it from an EventCamEntry and EventCam_Update_8004D42C plays
// it each frame: Game.cameraEye = eye, Game.cameraAt = eye + dir, then both step.
// framesLeft has the absolute alias D_800B8DA0_eventCamFramesLeft, which stays as it is.
typedef struct EventCam {
    SVECTOR eye;            // 0x00 eye position
    SVECTOR eyeStep;        // 0x08 added to eye each frame ((end - start) / frames)
    SVECTOR dir;            // 0x10 view direction; Game.cameraAt = eye + dir
    SVECTOR dirStep;        // 0x18 added to dir each frame
    s16 framesLeft;         // 0x20 frames + 1 at load, counts down; 0 = not playing (EventCam_IsPlaying_8004D124)
    s16 fade;               // 0x22 fade-in counter (4 at load): Screen_Darken(fade * 31) while it runs
    s8 seqLeft;             // 0x24 sequence cameras left + 1 (EventCam_StartSequence_8004D75C); 0 = no sequence
    s8 seqIndex;            // 0x25 next seqCams index
    s8 id;                  // 0x26 current camera id (EventCam_GetStatus_8004D134)
    s8 unk27;               // 0x27 no access in retail or the prototype
    u8 next;                // 0x28 EventCamEntry.next: chained event camera + 1
    u8 inSequence;          // 0x29 1 = playing the seqCams sequence, 0 = a single event camera
    u8 unk2A;               // 0x2A no access in retail or the prototype
    u8 unk2B;               // 0x2B no access in retail or the prototype
    u8 pad2C[4];            // 0x2C no access in retail or the prototype
} EventCam;

// D_800E6980_camZoneBox: the current camera zone's box (0x10 bytes; D_800E6990_cameraCtl follows).
// Camera_UpdateZone_8004BF40 copies it from the zone Spike is in (centre, half size);
// Camera_GetAimPoint_8004B914 aim 2 returns `centre`, and the stage camera hooks at 0x8013D000
// (PrimitiveBeach_CameraHook_8013D000, GreatWall_CameraArcHook_8013D000, SpecterFactory_CameraHook_8013D000) use
// the half sizes. Game_ResetActors_80010B50 clears its 4 words.
typedef struct CamZoneBox {
    SVECTOR centre;         // 0x00 CameraZone x, y, z (pad unused)
    SVECTOR half;           // 0x08 CameraZone w / 2, h / 2, d / 2 (pad unused)
} CamZoneBox;

extern CamZoneBox D_800E6980_camZoneBox;
extern CameraCtl D_800E6990_cameraCtl;
extern void Camera_EndSlingshotAim_8004B530(void);
extern void Camera_ClearFollowTimers_8004B85C(void);
#ifndef DECLARES_Camera_SetAllZonesPersistent_8004BD2C
extern void Camera_SetAllZonesPersistent_8004BD2C(void);
#endif
extern void Camera_Shake_80048A20(s32 level);
#ifndef DECLARES_EventCam_Start_8004D3BC
extern void EventCam_Start_8004D3BC(s32 id);
#endif

// defined elsewhere; declared here for the prototypes below
struct AtWords;
struct FollowInitView;

// src/game/camera/camera.c
extern void Camera_LookAt_80046690(SVECTOR *eye, SVECTOR *at, MATRIX *m, MATRIX *m2, s16 roll);
extern s32 Camera_Create_80047204(s32 kind, SVECTOR *pos);
extern void Camera_EaseEye_80047484(CameraActor *cam, s32 nx, s32 ny, s32 nz);
extern void Camera_EaseAt_80047578(CameraActor *cam, s32 nx, s32 ny, s32 nz);
extern void Screen_Darken_800469B0(s32 shade);
extern void Hud_DrawButtonHints_80046BE4(void);
extern void Camera_SetCurrent_80046DCC(s32 idx);
extern void Camera_Select_80046E08(void);
extern void Camera_Free_800472B0(s32 idx);
extern s32 Camera_FocusFacing_80047380(CameraActor *cam);
extern void Camera_MoveCurrent_800476B0(s32 dx, s32 dy, s32 dz);
extern void Camera_AddShift_80047740(s32 dx, s32 dy, s32 dz);
extern void Camera_InitRoom_80047774(void);
extern void Camera_Update_80047BF0(void);
extern void Camera_ExitLook_80048450(void);
extern void Camera_EndRadarView_80048768(void);
extern void Camera_PlaceBehindSpike_80048D30(CameraActor *cam, SVECTOR *focus, s32 dist);

// src/game/camera/camera_follow.c
extern void Camera_ForceFollow_8004B5A0(void);
#ifndef DECLARES_Camera_InitFollow_800493F4
extern void Camera_InitFollow_800493F4(struct FollowInitView *cam);
#endif
#ifndef DECLARES_Camera_ResetFollowToEye_80049534
extern void Camera_ResetFollowToEye_80049534(void);
#endif
extern void Camera_FollowStep_80049614(CameraActor *cam, s32 mode);
extern void Slingshot_AimMarker_8004AF98(CameraActor *o);
extern void Camera_StartSlingshotAim_8004B4D8(void);
extern void Camera_GetCurrentAt_8004B56C(struct AtWords *out);
#ifndef DECLARES_Camera_CallVehicleHook_8004B5B0
extern void Camera_CallVehicleHook_8004B5B0(int idx, int arg, VehicleCamFn *tbl);
#endif
#ifndef DECLARES_Camera_FollowBoat_8004B61C
extern void Camera_FollowBoat_8004B61C(CameraActor *cam);
#endif
extern void Camera_TrackFocus_80048DF0(CameraActor *cam);
extern void Camera_KeepEyeAboveGround_80048F8C(CameraActor *cam);
extern void Camera_ReadDpad_8004925C(CameraActor *cam);
extern s32 Camera_IsSpecterLandRide_8004A960(void);
extern s32 RCCar_UseAimCamera_8004A998(void);
extern void Camera_AimAtRCCar_8004AA44(void);
extern void Camera_FollowAimRCCar_8004AA78(CameraActor *a);
extern void Camera_FirstPerson_8004ACA4(CameraActor *actor);

// src/game/camera/camera_hook.c
extern void Camera_CallMotionHook_8004D8A0(s32 cam, s32 index);

// src/game/camera/camera_script.c
extern void Camera_GetAimPoint_8004B914(CameraActor *cam, s32 mode, SVECTOR *out);
#ifndef DECLARES_Camera_InitScripted_8004C304
extern void Camera_InitScripted_8004C304(CameraActor *cam);
#endif
extern void Camera_SetScript_8004BAF8(s32 idx, s32 id, s8 mode, s32 fromData);
extern void Camera_StartStageClearShot_8004BC10(void);
extern void Camera_StartLeaveStageShot_8004BC7C(void);
extern void Camera_StartCaptureShot_8004BCBC(void);
extern void Camera_UpdateZone_8004BF40(void);
extern void CameraScript_Run_8004C338(CameraActor *o);
extern void Camera_MoveScripted_8004CA90(CameraActor *o);
extern void Camera_StartZoomBlur_8004CEC8(u8 count);
extern void Camera_DrawZoomBlur_8004CED4(void);

// src/game/camera/event_cam.c
extern void EventCam_Clear_8004D110(void);
extern int EventCam_IsPlaying_8004D124(void);
extern void EventCam_Update_8004D42C(void);
extern void EventCam_StartSequence_8004D75C(void);
extern void EventCam_UpdateSequence_8004D7C0(void);

// Globals other files use too. One defined in C is defined in the file that owns it; the rest live in the image's disassembly.
extern CameraActor *D_800B4E00_cameras;
#ifndef DECLARES_D_800B4E04_radarTarget
extern void *D_800B4E04_radarTarget;
#endif
#ifdef APE_NATIVE
#define D_800E6996_camCurType      (D_800E6990_cameraCtl.curType)
#define D_800E6998_camCur          (D_800E6990_cameraCtl.cur)
#define D_800E699D_camZone         (D_800E6990_cameraCtl.zone)
#define D_800E69A0_camShift        (D_800E6990_cameraCtl.shift)
#define D_800E69A8_camFollowCam    (D_800E6990_cameraCtl.followCam)
#define D_800E69AB_camScriptCam    (D_800E6990_cameraCtl.scriptCam)
#define D_800E69C2_camLookMode     (D_800E6990_cameraCtl.lookMode)
#define D_800E69C8_camRadarView    (D_800E6990_cameraCtl.radarView)
#define D_800E69D2_camForceFollow  (D_800E6990_cameraCtl.forceFollow)
#define D_800E69D6_camSlingshotAim (D_800E6990_cameraCtl.slingshotAim)
#define D_800E69F4_camSeqCams      (D_800E6990_cameraCtl.seqCams)
#else
extern u8 D_800E69A8_camFollowCam;
extern u8 D_800E69C2_camLookMode;
extern u8 D_800E69C8_camRadarView;
extern u8 D_800E69D6_camSlingshotAim;
#endif
extern MATRIX D_800EC3F0_cameraRot;
#ifdef APE_NATIVE
#define D_800F4670_cameraEye  (*(SVECTOR (*)[2])&D_800EC410_game.cameraEye)
#define D_800F4678_cameraAt   (*(u8 (*)[8])&D_800EC410_game.cameraAt)
#else
#ifndef DECLARES_D_800F4670_cameraEye
extern SVECTOR D_800F4670_cameraEye[2];
#endif
extern u8 D_800F4678_cameraAt[];
#endif

// Camera_Shake_80048A20's level (also Zako_ShakeCamera_800553EC's, passed straight on). From the code (camera.c): level 0
// shakes 10 frames by +-2 (x/z) / +-4 (y), level 1 11 frames by +-4 / +-8, level 2 12 frames by +-8 / +-16, and a
// higher level replaces a running lower one. Level 0 at a hit was seen in game.
#define CAMERA_SHAKE_SMALL 0
#define CAMERA_SHAKE_MEDIUM 1
#define CAMERA_SHAKE_LARGE 2

#endif
