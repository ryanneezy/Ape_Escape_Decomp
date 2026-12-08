// event_cam.c: the event cameras (scripted eye/direction moves from the room's camera table, chained
// or played as the room's camera sequence), 0x8004D110-0x8004D894, EventCam_Clear .. EventCam_UpdateSequence
// in address order. One of the developers' original files, recovered from the link layout: nop padding
// closes the text on both sides (1 word after Camera_DrawZoomBlur, 3 before Camera_CallMotionHook at
// 0x8004D8A0); its rodata (D_800A4E90_strIllegalEventCam, "Illegal EventCam ID.") and bss
// (D_800B8D80_eventCam) are its own.
#include "ctx.h"
#include "camera.h"
#include "player.h"
#include "game.h"
#include "pad.h"
#include "libgte.h"
#include "libc.h"

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
EventCam D_800B8D80_eventCam;
extern short D_800B8DA0_eventCamFramesLeft;
u8 D_800A4E90_strIllegalEventCam[] = "Illegal EventCam ID.\n";
#ifndef APE_NATIVE
extern u8 *D_800E69F4_camSeqCams;
#endif

// What EventCam_GetStatus_8004D134 reports.
typedef struct {
    s32 framesLeft;                     // EventCam.framesLeft
    s32 id;                             // EventCam.id
} EventCamStatus;

void EventCam_Clear_8004D110(void) {
    D_800B8D80_eventCam.framesLeft = 0;
    D_800B8D80_eventCam.seqLeft = 0;
}

int EventCam_IsPlaying_8004D124(void) {
    return D_800B8DA0_eventCamFramesLeft != 0;
}

void EventCam_GetStatus_8004D134(EventCamStatus *out) {
    out->framesLeft = D_800B8D80_eventCam.framesLeft;
    out->id = D_800B8D80_eventCam.id;
}

void EventCam_Load_8004D154(EventCamEntry *src) {
#ifdef APE_NATIVE
    if (!src) return;
#endif
    SVECTOR dir;
    MATRIX mat;
    SVECTOR *p0;
    SVECTOR *p1;
    SVECTOR *p2;
    s32 n;

    n = src->frames;
    if (n == 0) {
        n = 1;
    }

    D_800B8D80_eventCam.framesLeft = n + 1;
    D_800B8D80_eventCam.eye = src->eye;
    p0 = &D_800B8D80_eventCam.eyeStep;
    p0->vx = (src->endX - D_800B8D80_eventCam.eye.vx) / n;
    p0->vy = (src->endY - D_800B8D80_eventCam.eye.vy) / n;
    p0->vz = (src->endZ - D_800B8D80_eventCam.eye.vz) / n;

    RotMatrixZYX((SVECTOR *)src->angles, &mat);
    p1 = &D_800B8D80_eventCam.dir;
    p1->vx = mat.m[0][2];
    p1->vy = mat.m[1][2];
    p1->vz = mat.m[2][2];

    RotMatrixZYX((SVECTOR *)src->endAngles, &mat);
    dir.vx = mat.m[0][2];
    dir.vy = mat.m[1][2];
    dir.vz = mat.m[2][2];
    p2 = &D_800B8D80_eventCam.dirStep;
    p2->vx = (dir.vx - D_800B8D80_eventCam.dir.vx) / n;
    p2->vy = (dir.vy - D_800B8D80_eventCam.dir.vy) / n;
    p2->vz = (dir.vz - D_800B8D80_eventCam.dir.vz) / n;
    D_800B8D80_eventCam.next = src->next;
    D_800B8D80_eventCam.fade = 4;
}

// Starts event camera `id` from the room's table (32-byte entries at
// D_800E6990_cameraCtl+0x60, count +0x68); a bad id prints "Illegal EventCam ID.".
void EventCam_Start_8004D3BC(s32 id) {
    if (id >= D_800E6990_cameraCtl.eventCamCount) {
        printf(D_800A4E90_strIllegalEventCam);
        return;
    }

    D_800E6990_cameraCtl.slingshotAim = 0;
    EventCam_Load_8004D154((EventCamEntry *)(D_800E6990_cameraCtl.eventCams + (id * 32)));
    D_800B8D80_eventCam.inSequence = 0;
    D_800B8D80_eventCam.id = id;
    StageClock_Stop_8005DD58();
}

void EventCam_Update_8004D42C(void) {
    SVECTOR at;
    SVECTOR pos;
    SVECTOR playerPos;

    memset(&playerPos, 0, 8);
    playerPos.vx = D_800EC2A0_player.posX;
    playerPos.vy = D_800EC2A0_player.posY;
    playerPos.vz = D_800EC2A0_player.posZ;
    pos = playerPos;

    if (D_800B8D80_eventCam.framesLeft != 0) {
        D_800B8D80_eventCam.framesLeft--;
        if (D_800B8D80_eventCam.framesLeft == 0) {
            if (D_800B8D80_eventCam.inSequence == 0) {
                if (D_800B8D80_eventCam.next != 0) {
                    EventCam_Start_8004D3BC(D_800B8D80_eventCam.next - 1);
                    D_800B8D80_eventCam.fade = 0;
                } else {
                    D_800EC410_game.freezeFlags = 0;
                    Camera_PlaceBehindSpike_80048D30(&D_800B4E00_cameras[D_800E69A8_camFollowCam], &pos, 0x333);
                    StageClock_Start_8005DD48();
                    return;
                }
            } else if (D_800B8D80_eventCam.seqLeft == 0) {
                D_800EC410_game.freezeFlags = 0;
                Camera_PlaceBehindSpike_80048D30(&D_800B4E00_cameras[D_800E69A8_camFollowCam], &pos, 0x333);
                return;
            }
        }

        if (D_800B8D80_eventCam.next == 0) {
            if (D_800B8D80_eventCam.framesLeft < 5 || D_800B8D80_eventCam.fade != 0) {
                s32 darkness;

                if (D_800B8D80_eventCam.fade != 0) {
                    darkness = D_800B8D80_eventCam.fade * 31;
                    D_800B8D80_eventCam.fade--;
                } else {
                    darkness = (4 - D_800B8D80_eventCam.framesLeft) * 31;
                }

                Screen_Darken_800469B0(darkness);
            }
        }

        at.vx = D_800B8D80_eventCam.eye.vx + D_800B8D80_eventCam.dir.vx;
        at.vy = D_800B8D80_eventCam.eye.vy + D_800B8D80_eventCam.dir.vy;
        at.vz = D_800B8D80_eventCam.eye.vz + D_800B8D80_eventCam.dir.vz;
        D_800EC410_game.cameraEye = D_800B8D80_eventCam.eye;
        D_800EC410_game.cameraAt = at;

        {
            SVECTOR *p0 = &D_800B8D80_eventCam.eye;
            SVECTOR *p1 = &D_800B8D80_eventCam.eyeStep;
            SVECTOR *p2 = &D_800B8D80_eventCam.dir;
            SVECTOR *p3 = &D_800B8D80_eventCam.dirStep;

            p0->vx += p1->vx;
            p0->vy += p1->vy;
            p0->vz += p1->vz;
            p2->vx += p3->vx;
            p2->vy += p3->vy;
            p2->vz += p3->vz;
        }
    }
}

void EventCam_EndSequence_8004D714(void) {
    D_800B8D80_eventCam.seqLeft = 0;
    D_800B8D80_eventCam.framesLeft = 0;
    Game_Transition_8005D130(TRANSITION_STAGE_START, D_800EC410_game.room, D_800EC410_game.entrance);
}

void EventCam_StartSequence_8004D75C(void) {
    if (D_800E6990_cameraCtl.seqCamCount == 0) {
        EventCam_EndSequence_8004D714();
        return;
    }

    D_800B8D80_eventCam.seqIndex = 0;
    D_800B8D80_eventCam.id = 0;
    D_800B8D80_eventCam.framesLeft = 0;
    D_800B8D80_eventCam.inSequence = 1;
    D_800B8D80_eventCam.seqLeft = D_800E6990_cameraCtl.seqCamCount + 1;
}

void EventCam_UpdateSequence_8004D7C0(void) {
    if (D_800B8D80_eventCam.seqLeft != 0) {
        if (D_800B8D80_eventCam.framesLeft == 0) {
            if (--D_800B8D80_eventCam.seqLeft == 0) {
                EventCam_EndSequence_8004D714();
            } else {
                EventCam_Load_8004D154((EventCamEntry *)(D_800E69F4_camSeqCams + D_800B8D80_eventCam.seqIndex * 32));

                if (D_800B8D80_eventCam.next != 0) {
                    D_800B8D80_eventCam.fade = 0;
                    D_800B8D80_eventCam.next = 0;
                }

                D_800B8D80_eventCam.seqIndex++;
                D_800B8D80_eventCam.id = D_800B8D80_eventCam.seqIndex;
            }
        }

        if ((D_800E53E0_pad.held & D_800E53E0_pad.changed) & (PAD_CIRCLE | PAD_CROSS | PAD_SQUARE | PAD_START)) {
            EventCam_EndSequence_8004D714();
        }
    }
}
