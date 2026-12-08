// radar.c: the Monkey Radar gadget (the right stick turns it, Radar_SignalStrength scores the monkeys
// it points at and picks a target; the signal colour, blip and sounds follow the strength),
// 0x80099E00-0x8009A8DC, Radar_ResetGadget .. Radar_DrawGadgetModel in address order. One of the
// developers' original files, recovered from the link layout: nop padding closes the text on both
// sides (1 word after RCCar_DrawRemote, 1 before StunClub_Update at 0x8009A8E0); no data of its own.
// These are declared below as this file's shipped code needs them, not from their headers.
#define DECLARES_Model_EmitPrims_800180D8
#define DECLARES_Model_SetFlatColour_80020A40
#define DECLARES_Sound_SetSEPitch_80087D00
#define DECLARES_RotTransSV
#define DECLARES_D_800F49D0_gadgetPoseMat
#include "ctx.h"
#include "pad.h"
#include "tag24.h"
#include "player.h"
#include "monkey.h"
#include "game.h"
#include "gadget.h"
#include "roommodel.h"
#include "sound.h"
#include "card.h"
#include "matrix.h"
#include "libgte.h"

// Declared as taking p as void * (the definition takes union ModelPrims): the shipped code in this file needs it.
void Model_EmitPrims_800180D8(void *ot, void *p, void *verts);

// Declared as taking uvOffset, clut and flags as s32 (the definition takes u16, u16 and u8): the shipped code in this
// file needs it.
void Model_SetFlatColour_80020A40(ModelHdr **mdl, s32 uvOffset, s32 clut, s32 flags, u32 colour);

// Declared as taking pitch as s32 (the definition takes s16): the shipped code in this file needs it.
s32 Sound_SetSEPitch_80087D00(s32 unused, s16 handle, s32 pitch);

// Declared as taking flag as SVECTOR * (Sony's declaration in libgte.h: void RotTransSV(SVECTOR *v0, SVECTOR *v1, s32
// *flag)): the shipped code in this file needs it.
extern void RotTransSV(SVECTOR *, SVECTOR *, SVECTOR *);

// Declared as `MATRIX D_800F49D0_gadgetPoseMat[]` (roommodel.h declares `MATRIX D_800F49D0_gadgetPoseMat`): the shipped
// code in this file needs it.
extern MATRIX D_800F49D0_gadgetPoseMat[];

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
#ifndef APE_NATIVE
extern GadgetModel D_800EC230_radarSignalModel; // D_800EC120_gadgetModels[17]
extern GadgetModel D_800EC140_radarModel[];
#endif

typedef struct {
    s32 a;
    s32 b;
} __attribute__((packed)) UnalignedPair;

// Player.dir (+0x60), read as an unaligned pair of words
typedef struct {
    u8 pad[0x60];
    UnalignedPair dir;
} PlayerDirView;

// u.radar.dir, copied as an unaligned pair of words
typedef struct {
    u8 pad0[4];
    UnalignedPair dir;
} RadarDir;

// The projected-vertex buffer read at +0x140 (the screen point the radar's blip is drawn at).
typedef struct ProjVertsView {
    u8 pad0[0x140];
    u16 unk140;
    u16 unk142;
} ProjVertsView;

// The radar blip: a sprite with a draw-mode word in front of it.
typedef struct Sprt {
    u8 tag[3];
    u8 len;
    u32 code;
    u8 pad8[3];
    u8 code2;
    s16 x;
    s16 y;
    u32 uvclut;
    u32 wh;
} Sprt;

// A trigger zone: Game.triggerZones, 0x28 bytes each.
typedef struct TriggerZone {
    u8 pad0[4];
    u16 x;                              // trigger zone x (low half)
    u8 pad6[6];
    u16 z;                              // trigger zone z (low half)
    u8 padE[0x20 - 0xE];
    s32 room;                           // trigger zone destination room
    u8 pad24[4];
} TriggerZone;

void Radar_DrawGadget_8009A5C8(MATRIX *mat, MATRIX *poseMat, SVECTOR *dir, s32 angle);
s32 Radar_SignalStrength_8009A284(void);

void Radar_ResetGadget_80099E00(void) {
    ((RadarDir *)&D_800F51E0_gadgets)->dir = ((PlayerDirView *)&D_800EC2A0_player)->dir;
    D_800F51E0_gadgets.u.radar.unkC = 0;
    D_800F51E0_gadgets.u.radar.unk10 = 0;
    D_800F51E0_gadgets.u.radar.voiceSearch = -1;
    D_800F51E0_gadgets.u.radar.voiceSignal = -1;
    D_800F51E0_gadgets.u.radar.target = 0;
    D_800F51E0_gadgets.u.radar.hasTarget = 0;
}

static inline void addp(u32 *ot, void *p) { u32 t = getaddr24(ot); setaddr24m(ot, PTOI(u32, p)<< 8); setaddr24(p, t); }

void Radar_UpdateGadget_80099E50(void) {
    s32 n;
    u32 *ot;
    u32 c;
    Sprt *p;
    Game *g;

    if (D_800EC410_game.freezeFlags & FREEZE_PLAYER) {
        Radar_DrawGadget_8009A5C8(&D_800E9F00_gadgetBoneMat, D_800F49D0_gadgetPoseMat, &D_800F51E0_gadgets.u.radar.dir, D_800EC410_game.frame << 7);
        return;
    }

    if (Gadget_CanUse_8007CAA8(2) != 0 && D_800E53E0_pad.state.s.right != PAD_RIGHT_IDLE &&
        D_800EC388_playerCookies > 0) {
        Vec_TurnTowardXZ_80066CF0(&D_800E53E0_pad.rightWorld, &D_800F51E0_gadgets.u.radar.dir, 0x155);
        n = Radar_SignalStrength_8009A284();
        Radar_DrawGadget_8009A5C8(&D_800E9F00_gadgetBoneMat, D_800F49D0_gadgetPoseMat, &D_800F51E0_gadgets.u.radar.dir, D_800EC410_game.frame << 7);

        if (n > 0) {
            g = &D_800EC410_game;
            { OtBuf *e = (OtBuf *)g->db[0].ot; ot = (e + g->bufIdx)->ot + 1; }

            if (n < 0x15) {
                c = n * 8 + 0x20;
            } else {
                c = 0xFF;
            }

            c = c | (((c >> 1) << 16) | ((c >> 1) << 8));
            Model_SetFlatColour_80020A40((ModelHdr **)&D_800EC230_radarSignalModel, (D_800EC410_game.frame & 0x1F) << 8, 0, 6, c);
            Model_EmitPrims_800180D8(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800EC230_radarSignalModel.prims, D_800E7DC0_projVerts);
            p = (Sprt *)D_800EC410_game.prim;

            if (D_800EC410_game.frame % (0x28 - n) < 10) {
                p->len = 5;
                p->code = _get_mode(0, 1, getTPage(0, 1, 832, 256));
                p->code2 = 0x67;
                p->x = ((ProjVertsView *)D_800E7DC0_projVerts)->unk140 - 0xF;
                p->y = ((ProjVertsView *)D_800E7DC0_projVerts)->unk142 - 0x22;
                p->uvclut = 0x713740A0;
                p->wh = 0x200020;
                addp(ot, p);
                p++;
            }

            D_800EC410_game.prim = p;

            if (D_800F51E0_gadgets.u.radar.voiceSearch != -1) {
                Sound_StopSE_80088144(SE_RADAR_NO_SIGNAL, D_800F51E0_gadgets.u.radar.voiceSearch);
                D_800F51E0_gadgets.u.radar.voiceSearch = -1;
            }

            if (D_800F51E0_gadgets.u.radar.voiceSignal == -1) {
                D_800F51E0_gadgets.u.radar.voiceSignal = Sound_PlayLooped_800879B8(0, SE_RADAR_SIGNAL);
            } else {
                Sound_SetSEPitch_80087D00(SE_RADAR_SIGNAL, D_800F51E0_gadgets.u.radar.voiceSignal, n * 80 + 0x1000);
                Pad_Vibrate_8001418C(PAD_MOTOR_LEVEL, n * 4 + 0x28, 2);
            }
        } else {
            Model_SetFlatColour_80020A40((ModelHdr **)&D_800EC230_radarSignalModel, ((D_800EC410_game.frame & 0x1F) << 8) | 0x20, 0, 6, 0x202020);
            Model_EmitPrims_800180D8(D_800EC410_game.db[D_800EC410_game.bufIdx].ot, D_800EC230_radarSignalModel.prims, D_800E7DC0_projVerts);

            if (D_800F51E0_gadgets.u.radar.voiceSignal != -1) {
                Sound_StopSE_80088144(SE_RADAR_SIGNAL, D_800F51E0_gadgets.u.radar.voiceSignal);
                D_800F51E0_gadgets.u.radar.voiceSignal = -1;
            }

            if (D_800F51E0_gadgets.u.radar.voiceSearch == -1) {
                D_800F51E0_gadgets.u.radar.voiceSearch = Sound_PlayLooped_800879B8(0, SE_RADAR_NO_SIGNAL);
            }
        }
    } else {
        Vec_TurnTowardXZ_80066CF0((SVECTOR *)D_800EC300_playerDir, &D_800F51E0_gadgets.u.radar.dir, 0x155);
        Radar_DrawGadget_8009A5C8(&D_800E9F00_gadgetBoneMat, D_800F49D0_gadgetPoseMat, &D_800F51E0_gadgets.u.radar.dir, 0);

        if (D_800F51E0_gadgets.u.radar.voiceSearch != -1) {
            Sound_StopSE_80088144(SE_RADAR_NO_SIGNAL, D_800F51E0_gadgets.u.radar.voiceSearch);
            D_800F51E0_gadgets.u.radar.voiceSearch = -1;
        }

        if (D_800F51E0_gadgets.u.radar.voiceSignal != -1) {
            Sound_StopSE_80088144(SE_RADAR_SIGNAL, D_800F51E0_gadgets.u.radar.voiceSignal);
            D_800F51E0_gadgets.u.radar.voiceSignal = -1;
        }
    }

    if (D_800F51E0_gadgets.u.radar.hasTarget != 0 && Radar_CanTrackMonkey_8009A25C(D_800F51E0_gadgets.u.radar.target) == 0) {
        D_800F51E0_gadgets.u.radar.hasTarget = 0;
    }
}

// Returns bit 18 of the monkey's flags (MONKEY_FLAG_RADAR_TRACKABLE, +0x248; Monkey_SetEdge clears it on MONKEY_EDGE_NO_RADAR edges) when its state is 4 (active), else 0; Camera_UpdateRadar ends the radar close-up and Radar_UpdateGadget drops its target when it is 0.
s32 Radar_CanTrackMonkey_8009A25C(Monkey *m) {
    s32 ok;

    ok = 0;

    if (m->state == MONKEY_STATE_ACTIVE) {
        ok = (m->flags.w >> 18) & 1;
    }

    return ok;
}

s32 Radar_SignalStrength_8009A284(void) {
    SVECTOR v;
    s32 n;
    Monkey *m;
    TriggerZone *o;
    TriggerZone *list;
    u8 *p;
    s32 total;
    s32 cnt;
    s32 best;
    s32 i;
    s32 j;
    s32 k;
    s32 d;
    s32 dot;

    total = 0;
    cnt = 0;
    best = 0;

    for (i = 0; i < 8; i++) {
        m = &D_800E55C0_monkeys[i];
        if ((u32)(m->state - 2) < 2 || m->state == MONKEY_STATE_NOT_YET_NEAR) {
            continue;
        }

        v.vx = m->posX - D_800EC2A0_player.posX + (D_800EC2A0_player.dir.vx >> 5);
        v.vy = 0;
        v.vz = m->posZ - D_800EC2A0_player.posZ + (D_800EC2A0_player.dir.vz >> 5);
        d = Math_Sqrt_800465A4(VectorNormalSS(&v, &v));
        dot = (v.vx * D_800F51E0_gadgets.u.radar.dir.vx + v.vz * D_800F51E0_gadgets.u.radar.dir.vz) >> 12;
        cnt++;

        if (dot < 0xDDC) {
            continue;
        }

        if (d > 0x200) {
            dot -= 0xDDB;
            dot = (dot << 12) / (d * 0x225 / 4 + 1) + 2;
        } else {
            dot = 0x1000 / (d / 4 + 1) + 2;
        }

        total += dot;

        if (best < dot) {
            best = dot;
            D_800F51E0_gadgets.u.radar.hasTarget = 1;
            D_800F51E0_gadgets.u.radar.target = m;
        }
    }

    if (cnt == 0) {
        list = (TriggerZone *)D_800EC410_game.triggerZones;

        for (i = 0; i < D_800EC410_game.triggerZoneCount; i++) {
            o = &list[i];
            p = (u8 *)Room_MonkeyStates_80097F68(o->room, &n);
            if (p == 0) {
                break;
            }

            k = 0;

            for (j = 0; j < 8; j++) {
                if ((u32)(p[j] - 2) < 2) {
                    k++;
                }
            }

            if (k < n) {
                v.vx = o->x - D_800EC2A0_player.posX;
                v.vy = 0;
                v.vz = o->z - D_800EC2A0_player.posZ;
                // d is not used here (same as the block above); dropping the
                // assignment changes the register allocation; needed for the byte match
                d = Math_Sqrt_800465A4(VectorNormalSS(&v, &v));
                dot = (v.vx * D_800F51E0_gadgets.u.radar.dir.vx + v.vz * D_800F51E0_gadgets.u.radar.dir.vz) >> 12;
                if (dot >= 0xDDC) {
                    total = 1;
                }
            }
        }
    }

    if (total > 0x20) {
        total = 0x20;
    }

    return total;
}

void Radar_DrawGadget_8009A5C8(MATRIX *mat, MATRIX *poseMat, SVECTOR *dir, s32 angle) {
    s32 temp = D_800EC2FE_playerState;

    if (temp < 0x3D) {
        if (temp >= 0x38) {
            Gadget_SetShown_8007CD6C(0);
            return;
        }
    }

    Gadget_SetShown_8007CD6C(1);
    Radar_DrawGadgetModel_8009A654(mat, poseMat, dir, angle);
}

void Radar_DrawGadgetModel_8009A654(MATRIX *mat, MATRIX *poseMat, SVECTOR *dir, s32 angle) {
    SVECTOR pos;
    MATRIX m;
    VECTOR scale;
    VECTOR tmp;
    SVECTOR flag;
    u32 *entry;
    s32 x;
    s32 y;
    s32 z;

    entry = D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
    Model_ProjectRigid_800161E0(&D_800EC140_radarModel[0], mat, D_800E7DC0_projVerts);
    Model_Draw_80017CF4(entry, D_800E7DC0_projVerts, (BoundModel *)&D_800EC140_radarModel[0]);
    SetRotMatrix(poseMat);
    SetTransMatrix(poseMat);
    RotTransSV(&D_800EC140_radarModel[0].verts[0x28], &pos, &flag);
    Matrix_Identity_8004639C(&m);
    m.t[0] = 4;
    m.t[1] = 0x80;
    m.t[2] = 4;
    RotMatrixX(angle, &m);
    RotMatrixY(0x400, &m);
    CompMatrix(mat, &m, &m);
    Model_ProjectRigid_800161E0(&D_800EC140_radarModel[14], &m, D_800E7DC0_projVerts);
    Model_Draw_80017CF4(entry, D_800E7DC0_projVerts, (BoundModel *)&D_800EC140_radarModel[14]);
    Matrix_Identity_8004639C(&m);
    m.t[0] = 4;
    m.t[1] = 0x80;
    m.t[2] = -0x40;
    RotMatrixX(angle, &m);
    RotMatrixY(-0x400, &m);
    CompMatrix(mat, &m, &m);
    Model_ProjectRigid_800161E0(&D_800EC140_radarModel[14], &m, D_800E7DC0_projVerts);
    Model_Draw_80017CF4(entry, D_800E7DC0_projVerts, (BoundModel *)&D_800EC140_radarModel[14]);
    x = pos.vx;
    y = pos.vy;
    z = pos.vz;
    Matrix_FromDirXZ_80014824((u16 *)dir, (u16 *)&m);
    // dir->vy: u.radar.dir's vy from Radar_UpdateGadget via Radar_DrawGadget (Pause_Run passes 0 or 0x800;
    // bns.02D000 NewGadget_DrawGadget also calls it); > 0 scales the model at radarModel + 12 by it

    if (dir->vy > 0) {
        memset(&tmp, 0, 0x10);
        tmp.vx = dir->vy;
        tmp.vy = dir->vy;
        tmp.vz = dir->vy;
        scale = tmp;
        ScaleMatrix(&m, &scale);
    }

    m.t[0] = x;
    m.t[1] = y;
    m.t[2] = z;
    CompMatrix(&D_800E7980_viewMatrix, &m, &m);
    Model_ProjectRigid_800161E0(&D_800EC140_radarModel[13], &m, D_800E7DC0_projVerts);
    Model_Draw_80017CF4(entry, D_800E7DC0_projVerts, (BoundModel *)&D_800EC140_radarModel[13]);
    // part 14 is projected but never drawn
    Model_ProjectRigid_800161E0(&D_800EC140_radarModel[15], &m, D_800E7DC0_projVerts);
}
