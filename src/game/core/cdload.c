// cdload.c: the CD loader and the room table around it: the actor reset and room lookups a room load
// starts from, the trigger zones that end a room, the load lists (Load_*), file and sector reads, the
// mini-game executables, the HED file table, XA streaming and the command ring Cd_Manage runs every
// frame, 0x80010B50-0x80012C70, Game_ResetActors .. Cd_FilePos in address order. One of the developers'
// original files, recovered from the link layout: nop padding opens its text (3 words after
// Card_Shutdown) and Sony's LIBGPU object follows it; its rodata (D_800A41B0_hedFileName ..), data
// (D_800A7200_loadTables ..) and bss (D_800B7710_exeHeader ..) start on 16-byte boundaries.
// These are declared below as this file's shipped code needs them, not from their headers.

#ifndef PSX_RAM_PTR
#define PSX_RAM_PTR(addr) (addr)
#endif
#define DECLARES_Exec
#define DECLARES_CdSearchFile
#define DECLARES_CdPosToInt
#define DECLARES_CdIntToPos
#define DECLARES_CdControl
#define DECLARES_CdControlB
#define DECLARES_CdRead
#define DECLARES_CdReadyCallback
#define DECLARES_CdGetSector
#include "ctx.h"
#include "game.h"
#include "cd.h"
#include "libcd.h"
#ifdef APE_NATIVE
#include <stdio.h>
#endif
#include "card.h"
#include "monkey.h"
#include "player.h"
#include "camera.h"
#include "gadget.h"
#include "zako.h"
#include "libgpu.h"                     // RECT (ClearImage)
#include "mem.h"
#include "roommodel.h"
#include "hud.h"
#include "libetc.h"
#include "libapi.h"
#include "libc.h"
#include "matrix.h"
#include "sound.h"
#include "pad.h"

// Declared as returning s32 and taking fp as void * and name as void * (Sony's declaration in libcd.h: CdlFILE
// *CdSearchFile(CdlFILE *fp, char *name)): the shipped code in this file needs it.
extern s32 CdSearchFile(void *, void *);

// Declared as taking p as void * (Sony's declaration in libcd.h: int CdPosToInt(CdlLOC *p)): the shipped code in this
// file needs it.
extern s32 CdPosToInt(void *);

// Declared as returning void * and taking p as void * (Sony's declaration in libcd.h: CdlLOC *CdIntToPos(int i, CdlLOC
// *p)): the shipped code in this file needs it.
extern void *CdIntToPos(s32, void *);

// Declared as taking com as s32, param as void * and result as void * (Sony's declaration in libcd.h: int CdControl(u8
// com, u8 *param, u8 *result)): the shipped code in this file needs it.
extern s32 CdControl(s32, void *, void *);

// Declared as taking com as s32, param as void * and result as void * (Sony's declaration in libcd.h: int CdControlB(u8
// com, u8 *param, u8 *result)): the shipped code in this file needs it.
extern s32 CdControlB(s32, void *, void *);

// Declared as taking buf as void * (Sony's declaration in libcd.h: int CdRead(int sectors, u32 *buf, int mode)): the
// shipped code in this file needs it.
extern s32 CdRead(s32, void *, s32);

// Declared as returning void and taking func as void * (Sony's declaration in libcd.h: CdlCB CdReadyCallback(CdlCB
// func)): the shipped code in this file needs it.
extern void CdReadyCallback(void *);

// Declared as returning void and taking madr as s32 (Sony's declaration in libcd.h: int CdGetSector(void *madr, int
// size)): the shipped code in this file needs it.
extern void CdGetSector(s32, s32);

#define ABSDIFF(a, b) (((a) - (b)) < 0 ? ((b) - (a)) : ((a) - (b)))

// An entrance record of the loaded stage data (Game.stageData), 0x24 bytes, copied whole.
typedef struct RoomEntrance {
    s32 unk0[9];
} RoomEntrance;

// A trigger zone of the room (Game.triggerZones, 0x28 bytes each).
typedef struct {
    s32 type;
    s32 x;
    s32 y;
    s32 z;
    u32 r;
    s32 hx;
    s32 hy;
    s32 hz;
    s32 room;                           // destination room
    s32 entrance;                       // entrance in the destination room
} TriggerZone;

// The parameter of a queued data read (command 0x20, CdCommand.data).
typedef struct {
    CdlLOC pos;                         // the CdlSetloc parameter
    s32 dest;                           // read destination
    u32 sectors;                        // sectors to read
} CdReadRequest;

// A PS-X EXE's exec info (Sony's struct EXEC): read from the file header, passed to Exec.
typedef struct {
    u32 pc0;                            // struct EXEC.pc0
    u32 gp0;                            // struct EXEC.gp0
    u32 t_addr;                         // struct EXEC.t_addr
    u32 t_size;                         // struct EXEC.t_size
    u32 unk10[4];
    void *s_addr;                       // EXEC stack address
    s32 s_size;                         // EXEC stack size
    u32 unk28[5];
} ExecInfo;

// The first sector of a PS-X EXE file (D_800B7710_exeHeader).
typedef struct {
    u8 unk0[0x10];
    ExecInfo exec;                      // XF_HDR.exec
} ExeHeader;

// An XA track (D_800A8610_xaTracks).
typedef struct {
    s32 start;                          // XA start sector (int; CdIntToPos turns it into the CdlReadS position)
    s32 length;                         // sectors played before it stops / loops
    u8 file;                            // CdlFILTER.file
    u8 chan;                            // CdlFILTER.chan
    u8 flags;                           // XA_TRACK_* (below)
    u8 unkB;
} XaTrack;

// XaTrack.flags (from the code; D_800A8610_xaTracks gives 2 to tracks 0-3, 1 to tracks 4-56 and 5 to track 57).
#define XA_TRACK_DOUBLE_SPEED 1         // Cd_PlayXA_80011F6C sets the CD mode 0xC8 instead of 0x48 (the 0x80 bit,
                                        // CdlModeSpeed)
#define XA_TRACK_LOOP 2                 // Cd_XAManage_80012110 plays the track again when it has passed its length,
                                        // and after a disk error while streaming
#define XA_TRACK_VOLUME_MASK 0xC        // the CD volume Cd_PlayXA sets through Sound_SetCDVolume_80086320:
#define XA_TRACK_VOLUME_BGM 4           // mode 0, D_800BF73E_soundBgmVolume * 127 / 75;
#define XA_TRACK_VOLUME_SFX 8           // mode 1, D_800BF740_soundSfxVolume (no track has it); neither, 127

// An entry of the HED file table D_800B7F10_fileTable (KKIIDDZZ.HED, made absolute by Cd_LoadFileTable_80011CF8).
typedef struct {
    u32 sector : 20;                    // first sector
    u32 sectors : 12;                   // length in sectors
} HedEntry;

s32 Load_HandleFile_80011970(s32 kind, s32 dest);
s32 Cd_LoadExe_80011C1C(s8 file, ExecInfo *exec);
void Cd_ReadyCallback_800128C8(s32 status);
s32 Cd_Issue_80012A0C(CdCommand *c);

// Declared as returning void and taking argument 1 as ExecInfo *, argument 2 as s32 and argument 3 as s32 (Sony's
// declaration in libapi.h: s32 Exec(struct EXEC *, s32, char **)): the shipped code in this file needs it.
extern void Exec(ExecInfo *, s32, s32);

// ---- Room setup ----------------------------------------------------------

// Data only this file uses. A definition here is placed at its original address; what is still extern
// lives in the image's disassembly.
extern RoomDef D_800A8290_rooms[];
LoadEntry D_800A7CD8_room46Files[5] = {
    { 245, 2, 0x80146000 }, { 246, 1, 0x80154000 }, { 0x1A0, 0, 0x8013D000 }, { 247, 0, 0x80154000 }, { 0, -1, 0 },
};
LoadEntry D_800A7D00_room46FilesAlt[] = {
    { 242, 2, 0x80146000 }, { 246, 1, 0x80154000 }, { 0x1A0, 0, 0x8013D000 }, { 247, 0, 0x80154000 }, { 0, -1, 0 },
    { 248, 2, 0x80146000 }, { 249, 1, 0x80154000 }, { 0x1A1, 0, 0x8013D000 }, { 250, 0, 0x80154000 }, { 0, -1, 0 },
    { 251, 2, 0x80146000 }, { 252, 1, 0x80154000 }, { 0x1A2, 0, 0x8013D000 }, { 253, 0, 0x80154000 }, { 0, -1, 0 },
    { 251, 2, 0x80146000 }, { 254, 1, 0x80154000 }, { 0x1A2, 0, 0x8013D000 }, { 255, 0, 0x80154000 }, { 0, -1, 0 },
    { 251, 2, 0x80146000 }, { 0x100, 1, 0x80154000 }, { 0x1A2, 0, 0x8013D000 }, { 0x101, 0, 0x80154000 },
    { 0, -1, 0 }, { 0x102, 2, 0x80146000 }, { 0x103, 1, 0x80154000 }, { 0x1A2, 0, 0x8013D000 },
    { 0x104, 0, 0x80154000 }, { 0, -1, 0 }, { 0x102, 2, 0x80146000 }, { 0x105, 1, 0x80154000 },
    { 0x1A2, 0, 0x8013D000 }, { 0x106, 0, 0x80154000 }, { 0, -1, 0 }, { 0x107, 2, 0x80146000 },
    { 0x108, 1, 0x80154000 }, { 0x1A3, 0, 0x8013D000 }, { 0x109, 0, 0x80154000 }, { 0, -1, 0 },
    { 0x10A, 2, 0x80146000 }, { 0x10B, 1, 0x80154000 }, { 0x1A4, 0, 0x8013D000 }, { 0x10C, 0, 0x80154000 },
    { 0, -1, 0 }, { 0x10A, 2, 0x80146000 }, { 0x10D, 1, 0x80154000 }, { 0x1A4, 0, 0x8013D000 },
    { 0x10E, 0, 0x80154000 }, { 0, -1, 0 }, { 0x10A, 2, 0x80146000 }, { 0x10F, 1, 0x80154000 },
    { 0x1A4, 0, 0x8013D000 }, { 0x110, 0, 0x80154000 }, { 0, -1, 0 }, { 0x10A, 2, 0x80146000 },
    { 0x111, 1, 0x80154000 }, { 0x1A7, 0, 0x8013D000 }, { 0x112, 0, 0x80154000 }, { 0, -1, 0 },
    { 0x10A, 2, 0x80146000 }, { 0x113, 1, 0x80154000 }, { 0x1A4, 0, 0x8013D000 }, { 0x114, 0, 0x80154000 },
    { 0, -1, 0 }, { 0x115, 2, 0x80146000 }, { 0x116, 1, 0x80154000 }, { 0x1A5, 0, 0x8013D000 },
    { 0x117, 0, 0x80154000 }, { 0, -1, 0 }, { 0x10A, 2, 0x80146000 }, { 0x118, 1, 0x80154000 },
    { 0x1A4, 0, 0x8013D000 }, { 0x119, 0, 0x80154000 }, { 0, -1, 0 }, { 0x10A, 2, 0x80146000 },
    { 0x11A, 1, 0x80154000 }, { 0x1A4, 0, 0x8013D000 }, { 0x11B, 0, 0x80154000 }, { 0, -1, 0 },
    { 0x115, 2, 0x80146000 }, { 0x11C, 1, 0x80154000 }, { 0x1A6, 0, 0x8013D000 }, { 0x11D, 0, 0x80154000 },
    { 0, -1, 0 }, { 0x11F, 1, 0x80154000 }, { 0x1A9, 0, 0x8013D000 }, { 0x120, 0, 0x80154000 }, { 0, -1, 0 },
    { 0x122, 1, 0x80154000 }, { 0x1A9, 0, 0x8013D000 }, { 0x123, 0, 0x80154000 }, { 0, -1, 0 },
    { 0x124, 2, 0x80146000 }, { 0x125, 1, 0x80154000 }, { 0x1A8, 0, 0x8013D000 }, { 0x126, 0, 0x80154000 },
    { 0, -1, 0 }, { 0x136, 2, 0x80146000 }, { 0x137, 1, 0x80154000 }, { 0x1AA, 0, 0x8013D000 },
    { 0x138, 0, 0x80154000 }, { 0, -1, 0 }, { 0x136, 2, 0x80146000 }, { 0x139, 1, 0x80154000 },
    { 0x1AA, 0, 0x8013D000 }, { 0x13A, 0, 0x80154000 }, { 0, -1, 0 }, { 0x136, 2, 0x80146000 },
    { 0x13B, 1, 0x80154000 }, { 0x1AA, 0, 0x8013D000 }, { 0x13C, 0, 0x80154000 }, { 0, -1, 0 },
    { 0x136, 2, 0x80146000 }, { 0x13D, 1, 0x80154000 }, { 0x1AA, 0, 0x8013D000 }, { 0x13E, 0, 0x80154000 },
    { 0, -1, 0 }, { 0x136, 2, 0x80146000 }, { 0x13F, 1, 0x80154000 }, { 0x1AA, 0, 0x8013D000 },
    { 0x140, 0, 0x80154000 }, { 0, -1, 0 }, { 0x136, 2, 0x80146000 }, { 0x141, 1, 0x80154000 },
    { 0x1AA, 0, 0x8013D000 }, { 0x142, 0, 0x80154000 }, { 0, -1, 0 }, { 0x136, 2, 0x80146000 },
    { 0x143, 1, 0x80154000 }, { 0x1AA, 0, 0x8013D000 }, { 0x144, 0, 0x80154000 }, { 0, -1, 0 },
    { 0x136, 2, 0x80146000 }, { 0x145, 1, 0x80154000 }, { 0x1AA, 0, 0x8013D000 }, { 0x146, 0, 0x80154000 },
    { 0, -1, 0 }, { 0x136, 2, 0x80146000 }, { 0x147, 1, 0x80154000 }, { 0x1AA, 0, 0x8013D000 },
    { 0x148, 0, 0x80154000 }, { 0, -1, 0 }, { 0x136, 2, 0x80146000 }, { 0x149, 1, 0x80154000 },
    { 0x1AA, 0, 0x8013D000 }, { 0x14A, 0, 0x80154000 }, { 0, -1, 0 }, { 98, 2, 0x80146000 }, { 99, 1, 0x80154000 },
    { 0x18D, 0, 0x8013D000 }, { 0x128, 0, 0x801A0800 }, { 0x129, 0, 0x80154000 }, { 0, -1, 0 },
    { 108, 2, 0x80146000 }, { 109, 1, 0x80154000 }, { 0x18E, 0, 0x8013D000 }, { 0x12B, 0, 0x801A0800 },
    { 0x12C, 0, 0x80154000 }, { 0, -1, 0 }, { 124, 2, 0x80146000 }, { 125, 1, 0x80154000 },
    { 0x190, 0, 0x8013D000 }, { 0x12E, 0, 0x801A0800 }, { 0x12F, 0, 0x80154000 }, { 0, -1, 0 },
    { 133, 2, 0x80146000 }, { 134, 1, 0x80154000 }, { 0x191, 0, 0x8013D000 }, { 0x131, 0, 0x801A0800 },
    { 0x132, 0, 0x80154000 }, { 0, -1, 0 }, { 206, 2, 0x80146000 }, { 211, 1, 0x80154000 },
    { 0x19A, 0, 0x8013D000 }, { 0x134, 0, 0x801A0800 }, { 0x135, 0, 0x80154000 }, { 0, -1, 0 },
};
extern void *D_800A84C0_room46FilesPtr;
LoadEntry D_800A7200_loadTables[] = {
    { 17, 1, 0x80154000 }, { 11, 0, 0x80100000 }, { 10, 3, 0x80154000 }, { 22, 0, 0x80102400 },
    { 0, 0, 0x80102800 }, { 0, -1, 0 }, { 18, 1, 0x80154000 }, { 8, 0, 0x80103000 }, { 1, 1, 0x80154000 },
    { 2, 1, 0x80154000 }, { 4, 1, 0x80154000 }, { 0, -1, 0 }, { 3, 1, 0x80154000 }, { 5, 1, 0x80154000 },
    { 2, 1, 0x80154000 }, { 9, 1, 0x80154000 }, { 6, 1, 0x80154000 }, { 0, -1, 0 }, { 89, 2, 0x80146000 },
    { 90, 1, 0x80154000 }, { 91, 0, 0x80154000 }, { 0, -1, 0 }, { 92, 2, 0x80146000 }, { 93, 1, 0x80154000 },
    { 0x18C, 0, 0x8013D000 }, { 94, 0, 0x80154000 }, { 0, -1, 0 }, { 95, 2, 0x80146000 }, { 96, 1, 0x80154000 },
    { 0x18D, 0, 0x8013D000 }, { 97, 0, 0x80154000 }, { 0, -1, 0 }, { 98, 2, 0x80146000 }, { 99, 1, 0x80154000 },
    { 0x18D, 0, 0x8013D000 }, { 100, 0, 0x80154000 }, { 0, -1, 0 }, { 95, 2, 0x80146000 }, { 101, 1, 0x80154000 },
    { 0x18D, 0, 0x8013D000 }, { 102, 0, 0x80154000 }, { 0, -1, 0 }, { 103, 2, 0x80146000 }, { 104, 1, 0x80154000 },
    { 0x18E, 0, 0x8013D000 }, { 105, 0, 0x80154000 }, { 0, -1, 0 }, { 103, 2, 0x80146000 }, { 106, 1, 0x80154000 },
    { 0x18E, 0, 0x8013D000 }, { 107, 0, 0x80154000 }, { 0, -1, 0 }, { 108, 2, 0x80146000 }, { 109, 1, 0x80154000 },
    { 0x18E, 0, 0x8013D000 }, { 110, 0, 0x80154000 }, { 0, -1, 0 }, { 108, 2, 0x80146000 }, { 111, 1, 0x80154000 },
    { 0x18E, 0, 0x8013D000 }, { 112, 0, 0x80154000 }, { 0, -1, 0 }, { 103, 2, 0x80146000 }, { 113, 1, 0x80154000 },
    { 0x18E, 0, 0x8013D000 }, { 114, 0, 0x80154000 }, { 0, -1, 0 }, { 115, 2, 0x80146000 }, { 116, 1, 0x80154000 },
    { 0x18F, 0, 0x8013D000 }, { 117, 0, 0x80154000 }, { 0, -1, 0 }, { 115, 2, 0x80146000 }, { 118, 1, 0x80154000 },
    { 0x18F, 0, 0x8013D000 }, { 119, 0, 0x80154000 }, { 0, -1, 0 }, { 115, 2, 0x80146000 }, { 120, 1, 0x80154000 },
    { 0x18F, 0, 0x8013D000 }, { 121, 0, 0x80154000 }, { 0, -1, 0 }, { 115, 2, 0x80146000 }, { 122, 1, 0x80154000 },
    { 0x18F, 0, 0x8013D000 }, { 123, 0, 0x80154000 }, { 0, -1, 0 }, { 124, 2, 0x80146000 }, { 125, 1, 0x80154000 },
    { 0x190, 0, 0x8013D000 }, { 126, 0, 0x80154000 }, { 0, -1, 0 }, { 124, 2, 0x80146000 }, { 127, 1, 0x80154000 },
    { 0x190, 0, 0x8013D000 }, { 128, 0, 0x80154000 }, { 0, -1, 0 }, { 124, 2, 0x80146000 }, { 129, 1, 0x80154000 },
    { 0x190, 0, 0x8013D000 }, { 130, 0, 0x80154000 }, { 0, -1, 0 }, { 124, 2, 0x80146000 }, { 131, 1, 0x80154000 },
    { 0x190, 0, 0x8013D000 }, { 132, 0, 0x80154000 }, { 0, -1, 0 }, { 133, 2, 0x80146000 }, { 134, 1, 0x80154000 },
    { 0x191, 0, 0x8013D000 }, { 135, 0, 0x80154000 }, { 0, -1, 0 }, { 133, 2, 0x80146000 }, { 136, 1, 0x80154000 },
    { 0x191, 0, 0x8013D000 }, { 137, 0, 0x80154000 }, { 0, -1, 0 }, { 138, 2, 0x80146000 }, { 139, 1, 0x80154000 },
    { 0x192, 0, 0x8013D000 }, { 140, 0, 0x80154000 }, { 0, -1, 0 }, { 138, 2, 0x80146000 }, { 141, 1, 0x80154000 },
    { 0x192, 0, 0x8013D000 }, { 142, 0, 0x80154000 }, { 0, -1, 0 }, { 143, 2, 0x80146000 }, { 144, 1, 0x80154000 },
    { 0x199, 0, 0x8013D000 }, { 145, 0, 0x80154000 }, { 0, -1, 0 }, { 143, 2, 0x80146000 }, { 146, 1, 0x80154000 },
    { 0x199, 0, 0x8013D000 }, { 147, 0, 0x80154000 }, { 0, -1, 0 }, { 143, 2, 0x80146000 }, { 148, 1, 0x80154000 },
    { 0x199, 0, 0x8013D000 }, { 149, 0, 0x80154000 }, { 0, -1, 0 }, { 143, 2, 0x80146000 }, { 150, 1, 0x80154000 },
    { 0x199, 0, 0x8013D000 }, { 151, 0, 0x80154000 }, { 0, -1, 0 }, { 143, 2, 0x80146000 }, { 152, 1, 0x80154000 },
    { 0x199, 0, 0x8013D000 }, { 153, 0, 0x80154000 }, { 0, -1, 0 }, { 154, 2, 0x80146000 }, { 155, 1, 0x80154000 },
    { 0x193, 0, 0x8013D000 }, { 156, 0, 0x80154000 }, { 0, -1, 0 }, { 157, 2, 0x80146000 }, { 158, 1, 0x80154000 },
    { 0x194, 0, 0x8013D000 }, { 159, 0, 0x80154000 }, { 0, -1, 0 }, { 160, 2, 0x80146000 }, { 161, 1, 0x80154000 },
    { 0x194, 0, 0x8013D000 }, { 162, 0, 0x80154000 }, { 0, -1, 0 }, { 160, 2, 0x80146000 }, { 163, 1, 0x80154000 },
    { 0x194, 0, 0x8013D000 }, { 164, 0, 0x80154000 }, { 0, -1, 0 }, { 165, 2, 0x80146000 }, { 166, 1, 0x80154000 },
    { 0x195, 0, 0x8013D000 }, { 167, 0, 0x80154000 }, { 0, -1, 0 }, { 168, 2, 0x80146000 }, { 169, 1, 0x80154000 },
    { 0x195, 0, 0x8013D000 }, { 170, 0, 0x80154000 }, { 0, -1, 0 }, { 165, 2, 0x80146000 }, { 171, 1, 0x80154000 },
    { 0x195, 0, 0x8013D000 }, { 172, 0, 0x80154000 }, { 0, -1, 0 }, { 173, 2, 0x80146000 }, { 174, 1, 0x80154000 },
    { 0x196, 0, 0x8013D000 }, { 175, 0, 0x80154000 }, { 0, -1, 0 }, { 173, 2, 0x80146000 }, { 176, 1, 0x80154000 },
    { 0x196, 0, 0x8013D000 }, { 177, 0, 0x80154000 }, { 0, -1, 0 }, { 173, 2, 0x80146000 }, { 178, 1, 0x80154000 },
    { 0x196, 0, 0x8013D000 }, { 179, 0, 0x80154000 }, { 0, -1, 0 }, { 180, 2, 0x80146000 }, { 181, 1, 0x80154000 },
    { 0x197, 0, 0x8013D000 }, { 182, 0, 0x80154000 }, { 0, -1, 0 }, { 180, 2, 0x80146000 }, { 183, 1, 0x80154000 },
    { 0x197, 0, 0x8013D000 }, { 184, 0, 0x80154000 }, { 0, -1, 0 }, { 180, 2, 0x80146000 }, { 185, 1, 0x80154000 },
    { 0x197, 0, 0x8013D000 }, { 186, 0, 0x80154000 }, { 0, -1, 0 }, { 180, 2, 0x80146000 }, { 187, 1, 0x80154000 },
    { 0x197, 0, 0x8013D000 }, { 188, 0, 0x80154000 }, { 0, -1, 0 }, { 180, 2, 0x80146000 }, { 189, 1, 0x80154000 },
    { 0x197, 0, 0x8013D000 }, { 190, 0, 0x80154000 }, { 0, -1, 0 }, { 191, 2, 0x80146000 }, { 192, 1, 0x80154000 },
    { 0x198, 0, 0x8013D000 }, { 193, 0, 0x80154000 }, { 0, -1, 0 }, { 191, 2, 0x80146000 }, { 194, 1, 0x80154000 },
    { 0x198, 0, 0x8013D000 }, { 195, 0, 0x80154000 }, { 0, -1, 0 }, { 191, 2, 0x80146000 }, { 196, 1, 0x80154000 },
    { 0x198, 0, 0x8013D000 }, { 197, 0, 0x80154000 }, { 0, -1, 0 }, { 191, 2, 0x80146000 }, { 198, 1, 0x80154000 },
    { 0x198, 0, 0x8013D000 }, { 199, 0, 0x80154000 }, { 0, -1, 0 }, { 191, 2, 0x80146000 }, { 200, 1, 0x80154000 },
    { 0x198, 0, 0x8013D000 }, { 201, 0, 0x80154000 }, { 0, -1, 0 }, { 191, 2, 0x80146000 }, { 202, 1, 0x80154000 },
    { 0x198, 0, 0x8013D000 }, { 203, 0, 0x80154000 }, { 0, -1, 0 }, { 191, 2, 0x80146000 }, { 205, 1, 0x80154000 },
    { 0x198, 0, 0x8013D000 }, { 204, 0, 0x80154000 }, { 0, -1, 0 }, { 206, 2, 0x80146000 }, { 207, 1, 0x80154000 },
    { 0x19A, 0, 0x8013D000 }, { 208, 0, 0x80154000 }, { 0, -1, 0 }, { 206, 2, 0x80146000 }, { 209, 1, 0x80154000 },
    { 0x19A, 0, 0x8013D000 }, { 210, 0, 0x80154000 }, { 0, -1, 0 }, { 206, 2, 0x80146000 }, { 211, 1, 0x80154000 },
    { 0x19A, 0, 0x8013D000 }, { 212, 0, 0x80154000 }, { 0, -1, 0 }, { 213, 2, 0x80146000 }, { 214, 1, 0x80154000 },
    { 0x19B, 0, 0x8013D000 }, { 215, 0, 0x80154000 }, { 0, -1, 0 }, { 216, 2, 0x80146000 }, { 217, 1, 0x80154000 },
    { 0x19B, 0, 0x8013D000 }, { 218, 0, 0x80154000 }, { 0, -1, 0 }, { 216, 2, 0x80146000 }, { 219, 1, 0x80154000 },
    { 0x19B, 0, 0x8013D000 }, { 220, 0, 0x80154000 }, { 0, -1, 0 }, { 216, 2, 0x80146000 }, { 221, 1, 0x80154000 },
    { 0x19C, 0, 0x8013D000 }, { 222, 0, 0x80154000 }, { 0, -1, 0 }, { 216, 2, 0x80146000 }, { 223, 1, 0x80154000 },
    { 0x19C, 0, 0x8013D000 }, { 224, 0, 0x80154000 }, { 0, -1, 0 }, { 216, 2, 0x80146000 }, { 225, 1, 0x80154000 },
    { 0x19C, 0, 0x8013D000 }, { 226, 0, 0x80154000 }, { 0, -1, 0 }, { 216, 2, 0x80146000 }, { 227, 1, 0x80154000 },
    { 0x19C, 0, 0x8013D000 }, { 228, 0, 0x80154000 }, { 0, -1, 0 }, { 229, 2, 0x80146000 }, { 230, 1, 0x80154000 },
    { 0x19D, 0, 0x8013D000 }, { 231, 0, 0x80154000 }, { 0, -1, 0 }, { 229, 2, 0x80146000 }, { 232, 1, 0x80154000 },
    { 0x19D, 0, 0x8013D000 }, { 233, 0, 0x80154000 }, { 0, -1, 0 }, { 229, 2, 0x80146000 }, { 234, 1, 0x80154000 },
    { 0x19D, 0, 0x8013D000 }, { 235, 0, 0x80154000 }, { 0, -1, 0 }, { 229, 2, 0x80146000 }, { 236, 1, 0x80154000 },
    { 0x19D, 0, 0x8013D000 }, { 237, 0, 0x80154000 }, { 0, -1, 0 }, { 229, 2, 0x80146000 }, { 238, 1, 0x80154000 },
    { 0x19D, 0, 0x8013D000 }, { 239, 0, 0x80154000 }, { 0, -1, 0 }, { 229, 2, 0x80146000 }, { 240, 1, 0x80154000 },
    { 0x19E, 0, 0x8013D000 }, { 241, 0, 0x80154000 }, { 0, -1, 0 }, { 242, 2, 0x80146000 }, { 243, 1, 0x80154000 },
    { 0x19F, 0, 0x8013D000 }, { 244, 0, 0x80154000 }, { 0, -1, 0 },
};
u8 D_800A85FC_firstFileRooms[] = { 69, 70, 71, 72, 77, 78, 56, 57, 80, 83, 255, 0 };
s16 D_800A8608_nowLoadingTables[] = { 1, 7, 12, -1 };
u8 D_800A85EC_strNowLoading[] = "\035>F\377\033>038=6\254\254\254";
s8 D_800A85E8_minigameFiles[] = { 85, 86, 0, 0 };
ExeHeader D_800B7710_exeHeader;
// 0x3A tracks: the code below sets the start sector of tracks 4 to 0x39 from six XA files.
// Pointed into: Sony's LIBGTE rcos (0x8002FC40, tools/data/psyq_names.json) reaches its sine table as 0x800A8690 + 2 *
// angle for large angles, so the dump's label at 0x800A8690, inside this table, is a folded base address, not an
// object.
// Ends here: the 0x10 bytes after it (zeros, then 0x00077350, 0x00450000) are not part of it; no name, pointer or
// relocation in any image reaches them.
XaTrack D_800A8610_xaTracks[0x3A] = {
    { 0, 14400, 1, 0, 2, 0 }, { 0, 5850, 1, 1, 2, 0 }, { 0, 7875, 1, 2, 2, 0 }, { 0, 7875, 1, 3, 2, 0 },
    { 0, 300, 1, 0, 1, 0 }, { 0, 300, 1, 1, 1, 0 }, { 0, 300, 1, 0, 1, 0 }, { 0, 300, 1, 1, 1, 0 },
    { 0, 300, 1, 4, 1, 0 }, { 0, 1200, 1, 5, 1, 0 }, { 0, 1200, 1, 6, 1, 0 }, { 0, 1200, 1, 7, 1, 0 },
    { 0, 300, 1, 8, 1, 0 }, { 0, 300, 1, 9, 1, 0 }, { 0, 600, 1, 10, 1, 0 }, { 0, 300, 1, 8, 1, 0 },
    { 0, 9150, 1, 0, 1, 0 }, { 0, 7350, 1, 1, 1, 0 }, { 0, 1950, 1, 2, 1, 0 }, { 0, 3000, 1, 3, 1, 0 },
    { 0, 2850, 1, 4, 1, 0 }, { 0, 9150, 1, 5, 1, 0 }, { 0, 5850, 1, 6, 1, 0 }, { 0, 2250, 1, 7, 1, 0 },
    { 0, 3150, 1, 0, 1, 0 }, { 0, 3150, 1, 1, 1, 0 }, { 0, 3150, 1, 2, 1, 0 }, { 0, 3150, 1, 3, 1, 0 },
    { 0, 3150, 1, 4, 1, 0 }, { 0, 3150, 1, 5, 1, 0 }, { 0, 3150, 1, 6, 1, 0 }, { 0, 300, 1, 0, 1, 0 },
    { 0, 300, 1, 1, 1, 0 }, { 0, 300, 1, 2, 1, 0 }, { 0, 300, 1, 3, 1, 0 }, { 0, 300, 1, 4, 1, 0 },
    { 0, 300, 1, 5, 1, 0 }, { 0, 300, 1, 6, 1, 0 }, { 0, 300, 1, 7, 1, 0 }, { 0, 300, 1, 8, 1, 0 },
    { 0, 900, 1, 9, 1, 0 }, { 0, 600, 1, 10, 1, 0 }, { 0, 450, 1, 11, 1, 0 }, { 0, 1425, 1, 0, 1, 0 },
    { 0, 1425, 1, 1, 1, 0 }, { 0, 1425, 1, 2, 1, 0 }, { 0, 1425, 1, 3, 1, 0 }, { 0, 1425, 1, 4, 1, 0 },
    { 0, 1425, 1, 5, 1, 0 }, { 0, 1425, 1, 6, 1, 0 }, { 0, 1425, 1, 7, 1, 0 }, { 0, 1425, 1, 0, 1, 0 },
    { 0, 1425, 1, 1, 1, 0 }, { 0, 1425, 1, 2, 1, 0 }, { 0, 1425, 1, 3, 1, 0 }, { 0, 1425, 1, 4, 1, 0 },
    { 0, 1425, 1, 5, 1, 0 }, { 0, 1275, 1, 6, 5, 0 },
};
HedEntry D_800B7F10_fileTable[792];
u8 D_800A41B0_hedFileName[] = "\\KKIIDDZZ.HED;1";
char D_800A41C0_strGetLocPError[] = "Cdlib:GetLocP Error\n";
char D_800A41D8_strXaManageResult[] = "XAmanage: result %x\n";
char D_800A41F0_strXaManageNoIntr[] = "XAmanage CdlNoIntr\n";
char D_800A4204_strCdDiskErrorStatus[] = "Cdlib:diskError status=%x\n";
u8 D_800A4220_strCdCurFlowWarning[] = "Cdlib: Warning: cur flow\n";
u8 D_800A423C_strCdReadRetryRd[] = "Cd ReadRetry started(RD)...\n";
u8 D_800A425C_strCdManageReadRetry[] = "CdManage: Read Retry\n";
u8 D_800A4274_strCdManageDiskError[] = "Cdlib:DiskError(cd manage)\n";
u8 D_800A4290_strCdReadRetryEr[] = "Cd ReadRetry started(ER)...\n";
u8 D_800A42B0_strCdGetSectorError[] = "CDlib: CdGetSector Error\n";

// Data other files use too (declared in their headers), defined in the file that owns it.
CdManager D_800E3950_cd;

// One entry per room id, to the { 0, -1, -1 } end; room 0x46's files word is also D_800A84C0_room46FilesPtr.
RoomDef D_800A8290_rooms[] = {
    { 0 }, { &D_800A7200_loadTables[18], 1, 1 },
    { &D_800A7200_loadTables[22], 2, 1 },
    { &D_800A7200_loadTables[27], 3, 1 },
    { &D_800A7200_loadTables[32], 3, 1 },
    { &D_800A7200_loadTables[37], 3, 1 },
    { &D_800A7200_loadTables[42], 4, 2 },
    { &D_800A7200_loadTables[47], 4, 2 },
    { &D_800A7200_loadTables[52], 4, 2 },
    { &D_800A7200_loadTables[57], 4, 2 },
    { &D_800A7200_loadTables[62], 4, 2 },
    { &D_800A7200_loadTables[67], 5, 2 },
    { &D_800A7200_loadTables[72], 5, 2 },
    { &D_800A7200_loadTables[77], 5, 2 },
    { &D_800A7200_loadTables[82], 5, 2 },
    { &D_800A7200_loadTables[87], 6, 2 },
    { &D_800A7200_loadTables[92], 6, 2 },
    { &D_800A7200_loadTables[97], 6, 2 },
    { &D_800A7200_loadTables[102], 6, 2 },
    { &D_800A7D00_room46FilesAlt[85], 7, 3 },
    { &D_800A7200_loadTables[107], 8, 4 },
    { &D_800A7200_loadTables[112], 8, 4 },
    { &D_800A7200_loadTables[117], 9, 4 },
    { &D_800A7200_loadTables[122], 9, 4 },
    { &D_800A7200_loadTables[127], 10, 4 },
    { &D_800A7200_loadTables[132], 10, 4 },
    { &D_800A7200_loadTables[137], 10, 4 },
    { &D_800A7200_loadTables[142], 10, 4 },
    { &D_800A7200_loadTables[147], 10, 4 },
    { &D_800A7200_loadTables[152], 11, 5 },
    { &D_800A7200_loadTables[157], 12, 5 },
    { &D_800A7200_loadTables[162], 12, 5 },
    { &D_800A7200_loadTables[167], 12, 5 },
    { &D_800A7200_loadTables[172], 13, 5 },
    { &D_800A7200_loadTables[177], 13, 5 },
    { &D_800A7200_loadTables[182], 13, 5 },
    { &D_800A7D00_room46FilesAlt[89], 14, 3 },
    { &D_800A7200_loadTables[187], 15, 7 },
    { &D_800A7200_loadTables[192], 15, 7 },
    { &D_800A7200_loadTables[197], 15, 7 },
    { &D_800A7200_loadTables[202], 16, 7 },
    { &D_800A7200_loadTables[207], 16, 7 },
    { &D_800A7200_loadTables[212], 16, 7 },
    { &D_800A7200_loadTables[217], 16, 7 },
    { &D_800A7200_loadTables[222], 16, 7 },
    { &D_800A7200_loadTables[227], 17, 7 },
    { &D_800A7200_loadTables[232], 17, 7 },
    { &D_800A7200_loadTables[237], 17, 7 },
    { &D_800A7200_loadTables[242], 17, 7 },
    { &D_800A7200_loadTables[247], 17, 7 },
    { &D_800A7200_loadTables[252], 17, 7 },
    { &D_800A7200_loadTables[257], 17, 7 }, { 0, 19, 9 },
    { &D_800A7200_loadTables[262], 20, 10 },
    { &D_800A7200_loadTables[267], 20, 10 },
    { &D_800A7200_loadTables[272], 20, 10 },
    { &D_800A7200_loadTables[277], 21, 10 },
    { &D_800A7200_loadTables[282], 21, 10 },
    { &D_800A7200_loadTables[287], 21, 10 },
    { &D_800A7200_loadTables[292], 21, 10 },
    { &D_800A7200_loadTables[297], 21, 10 },
    { &D_800A7200_loadTables[302], 21, 10 },
    { &D_800A7200_loadTables[307], 21, 10 },
    { &D_800A7200_loadTables[312], 22, 10 },
    { &D_800A7200_loadTables[317], 22, 10 },
    { &D_800A7200_loadTables[322], 22, 10 },
    { &D_800A7200_loadTables[327], 22, 10 },
    { &D_800A7200_loadTables[332], 22, 10 },
    { &D_800A7200_loadTables[337], 22, 10 },
    { &D_800A7200_loadTables[342], 24, 11 },
    { D_800A7CD8_room46Files, 25, 11 },
    { &D_800A7D00_room46FilesAlt[5], 26, 11 },
    { &D_800A7D00_room46FilesAlt[10], 27, 11 },
    { &D_800A7D00_room46FilesAlt[15], 27, 11 },
    { &D_800A7D00_room46FilesAlt[20], 27, 11 },
    { &D_800A7D00_room46FilesAlt[25], 27, 11 },
    { &D_800A7D00_room46FilesAlt[30], 27, 11 },
    { &D_800A7D00_room46FilesAlt[35], 28, 11 },
    { &D_800A7D00_room46FilesAlt[40], 29, 11 },
    { &D_800A7D00_room46FilesAlt[45], 29, 11 },
    { &D_800A7D00_room46FilesAlt[50], 29, 11 },
    { &D_800A7D00_room46FilesAlt[55], 29, 11 },
    { &D_800A7D00_room46FilesAlt[60], 29, 11 },
    { &D_800A7D00_room46FilesAlt[65], 29, 11 },
    { &D_800A7D00_room46FilesAlt[70], 29, 11 },
    { &D_800A7D00_room46FilesAlt[75], 29, 11 },
    { &D_800A7D00_room46FilesAlt[80], 29, 11 },
    { &D_800A7D00_room46FilesAlt[93], 30, 12 },
    { &D_800A7D00_room46FilesAlt[98], 31, 13 }, { 0, 31, 13 },
    { &D_800A7D00_room46FilesAlt[103], 31, 13 },
    { &D_800A7D00_room46FilesAlt[108], 31, 13 },
    { &D_800A7D00_room46FilesAlt[113], 32, 15 },
    { &D_800A7D00_room46FilesAlt[118], 32, 15 },
    { &D_800A7D00_room46FilesAlt[123], 32, 15 },
    { &D_800A7D00_room46FilesAlt[128], 32, 15 },
    { &D_800A7D00_room46FilesAlt[133], 32, 15 },
    { &D_800A7D00_room46FilesAlt[138], 32, 15 },
    { &D_800A7D00_room46FilesAlt[143], 32, 15 },
    { &D_800A7D00_room46FilesAlt[148], 33, 14 },
    { &D_800A7D00_room46FilesAlt[154], 33, 14 },
    { &D_800A7D00_room46FilesAlt[160], 33, 14 },
    { &D_800A7D00_room46FilesAlt[166], 33, 14 },
    { &D_800A7D00_room46FilesAlt[172], 33, 14 }, { 0, 33, 14 }, { 0, 34, 15 }, { 0, -1, -1 },
};

// Takes the 0x7800 bytes just below &D_800DF858_bumpPtr (Mem_GetBufBelowBumpPtrVar_8008C0E0, which does not move the bump pointer) as the room buffer and stores it in D_800A8B30_demoInput and D_800A8290_rooms[room].files[3].dest, then zeroes the 8 monkeys, the player, 16 zako slots, CameraCtl, D_800E6980_camZoneBox and the gadgets. Callers: Title_Main, DebugMinigameMenu_Main.
s32 Game_ResetActors_80010B50(s32 room) {
    void *buf;
    s32 i;
    Monkey *m;
    Zako *zako;

    buf = (void *)Mem_GetBufBelowBumpPtrVar_8008C0E0(0x7800);
    D_800A8B30_demoInput = buf;
    D_800A8290_rooms[room].files[3].dest = PTOI(s32, buf);
    i = 0;
    m = D_800E55C0_monkeys;

    while (i < 8) {
#ifdef APE_NATIVE
        Mem_ZeroWords_80032728((int *)m, sizeof(Monkey) / 4);
#else
        Mem_ZeroWords_80032728((int *)m, 0x94);
#endif
        i++;
        m++;
    }

#ifdef APE_NATIVE
    Mem_ZeroWords_80032728((int *)&D_800EC2A0_player, sizeof(Player) / 4);
#else
    Mem_ZeroWords_80032728((int *)&D_800EC2A0_player, 0x53);
#endif
    i = 0;
    zako = D_800E6A20_zako;

    while (i < 0x10) {
#ifdef APE_NATIVE
        Mem_ZeroWords_80032728((int *)zako, sizeof(Zako) / 4);
#else
        Mem_ZeroWords_80032728((int *)zako, 0x39);
#endif
        i++;
        zako++;
    }

#ifdef APE_NATIVE
    Mem_ZeroWords_80032728((int *)&D_800E6990_cameraCtl, sizeof(CameraCtl) / 4);
#else
    Mem_ZeroWords_80032728((int *)&D_800E6990_cameraCtl, 0x1F);
#endif
    Mem_ZeroWords_80032728((int *)&D_800E6980_camZoneBox, 4);
#ifdef APE_NATIVE
    Mem_ZeroWords_80032728((int *)&D_800F51E0_gadgets, sizeof(Gadgets) / 4);
#else
    Mem_ZeroWords_80032728((int *)&D_800F51E0_gadgets, 0x2A);
#endif
    return 0;
}

// room is unused: entrance idx is read from the loaded stage data
s32 Room_GetEntrance_80010C3C(s32 room, s32 idx, RoomEntrance *dst) {
    *dst = ((RoomEntrance *)D_800EC410_game.stageData)[idx];
    return 0;
}

// Kind of `room` (D_800A8290_rooms[room] +6), stored at D_800EC410_game+0x812A:
// 3 makes the stage timed (Stage_IsTimed); 0xD makes the pause STATUS page use Pause_HubStatusScreen_80082ACC.
s32 Room_Kind_80010CA4(s32 room) {
    return D_800A8290_rooms[room].kind;
}

// Level number of `room` (D_800A8290_rooms[room] +4): room 1 -> 1 (Ancient
// Plain), 6 -> 4 (Jungle River), 19 -> 7 and 36 -> 14 (the Buzz Attack races).
s32 Room_Stage_80010CC0(s32 room) {
    return D_800A8290_rooms[room].stage;
}

// Points D_800A84C0_room46FilesPtr at table D_800A7CD8_room46Files (which == 0) or D_800A7D00_room46FilesAlt. Called by Mechanism_PickRoom46FilesInit_8013D66C (bns 092000): 1 when Save_ProgressByte(8) == 5, else 0.
s32 Room_SetRoom46Files_80010CDC(s32 which) {
    if (which == 0) {
        D_800A84C0_room46FilesPtr = D_800A7CD8_room46Files;
    } else {
        D_800A84C0_room46FilesPtr = D_800A7D00_room46FilesAlt;
    }

    return 0;
}

// CdPosToInt of the first file Load_SeekRoom would read for the given room (entry +0 when Load_StartsAtFirstFile_800115F4, else +8); the value is returned in v0 and Game_UpdateExit compares it with D_800E3950_cd.seekSector.
void Load_RoomStartSector_80010D04(s32 room) {
    CdlFILE filePos;
    u16 file;
    LoadEntry *files;

    files = D_800A8290_rooms[room].files;

    if (Load_StartsAtFirstFile_800115F4(D_800EC410_game.room, room) != 0) {
        file = files[0].file;
    } else {
        file = files[1].file;
    }

    Cd_FilePos_80012C0C(&filePos, file);
    CdPosToInt(&filePos);
}

s32 Room_CheckTriggerZones_80010D80(s32 mode) {
    TriggerZone *z;
    TriggerZone *zones;
    s32 i;
    u32 d;
    s32 zx, zy, zz;

    if (D_800EC410_game.triggerZones == 0) {
        return -1;
    }

    if (D_800EC410_game.gameMode == GAME_MODE_ATTRACT_DEMO) {
        return -1;
    }

    zones = (TriggerZone *)D_800EC410_game.triggerZones;
    // dead store (the loop sets z first); it changes the register allocation; needed for the byte match
    z = zones;

    for (i = 0; i < D_800EC410_game.triggerZoneCount; i++) {
        z = zones + i;

        if (mode == 0) {
            if (z->type == 2 && D_800EC410_game.gameMode == GAME_MODE_TRAINING) {
                if (ABSDIFF(D_800EC2A0_player.posX, z->x) < z->hx && ABSDIFF(D_800EC2A0_player.posY, z->y) < z->hy &&
                    ABSDIFF(D_800EC2A0_player.posZ, z->z) < z->hz) {
                    Game_Transition_8005D130(TRANSITION_TRAINING_DONE, D_800EC410_game.room, D_800EC410_game.entrance);
                    return -1;
                }
            } else {
                zx = z->x;
                zy = z->y;
                zz = z->z;
                d = Vec_Length_80046638(D_800EC2A0_player.posX - zx, D_800EC2A0_player.posY - zy, D_800EC2A0_player.posZ - zz);
            }

            if (d < z->r) {
                return (z->room << 8) | z->entrance;
            }
        } else if (z->type == 0) {
            zx = z->x;
                zy = z->y;
                zz = z->z;
                d = Vec_Length_80046638(D_800EC2A0_player.posX - zx, D_800EC2A0_player.posY - zy, D_800EC2A0_player.posZ - zz);
            if (d < z->hx) {
                return (z->room << 8) | z->entrance;
            }
        } else if (z->type == 3) {
            return -1;
        } else if (ABSDIFF(D_800EC2A0_player.posX, z->x) < z->hx && ABSDIFF(D_800EC2A0_player.posY, z->y) < z->hy &&
                   ABSDIFF(D_800EC2A0_player.posZ, z->z) < z->hz) {
            if (z->type == 4) {
                Game_Transition_8005D130(0x1B, D_800EC410_game.room, D_800EC410_game.entrance);
                return -1;
            }

            return (z->room << 8) | z->entrance;
        }
    }

    return -1;
}

// ---- Load lists and file reads -------------------------------------------

s32 Cd_InitManager_800110B0(void) {
    D_800E3950_cd.state = CD_STATE_PENDING;
    D_800E3950_cd.exitPending = -1;
    D_800E3950_cd.seekSector = -1;
    D_800E3950_cd.exitZone = -1;
    D_800E3950_cd.room = -1;
    D_800E3950_cd.loadPhase = CD_LOAD_PHASE_WAIT;
    D_800E3950_cd.exitDest = 0;
    D_800E3950_cd.list = 0;
    D_800E3950_cd.listIdx = 0;
    D_800E3950_cd.tail = 0;
    D_800E3950_cd.head = 0;
    D_800E3950_cd.ticks = 0;
    D_800E3950_cd.wait = 0;
    D_800E3950_cd.mode = CdlModeSpeed;
    return 0;
}

// Starts loading a predefined file list: kind 0 -> D_800A7200_loadTables from entry n,
// kind 1 -> the list for room n (D_800A8290_rooms[n]). Each entry is {file id, kind,
// destination} (LoadEntry); the load then proceeds through Load_Poll_800116C0.
s32 Load_StartTable_80011104(s32 kind, s32 n) {
    LoadEntry *p;
    u16 file;
    s32 dest;

    if (kind == LOAD_FROM_TABLE) {
        p = D_800A7200_loadTables;
        file = p[n].file;
        dest = p[n].dest;
        D_800E3950_cd.list = p;
        D_800E3950_cd.listIdx = n;
        D_800E3950_cd.room = -1;
    } else {
        p = D_800A8290_rooms[n].files;
        file = p->file;
        dest = p->dest;
        D_800E3950_cd.list = p;
        D_800E3950_cd.listIdx = 0;
        D_800E3950_cd.room = n;
    }

    D_800E3950_cd.unk28 = 0;
    Cd_ReadFile_800112E4(file, dest);
    return 0;
}

// Starts loading a caller-supplied list of {file id, kind, destination} entries
// (LoadEntry); finish it by polling Load_Poll_800116C0.
s32 Load_StartList_80011194(LoadEntry *list) {
    if (D_800E3950_cd.state & 0x10000) {
        D_800E3950_cd.state = CD_STATE_PENDING;
        Cd_Flush_80012964(0);
    }

    D_800E3950_cd.list = list;
    D_800E3950_cd.listIdx = 0;
    D_800E3950_cd.room = -1;
    Cd_ReadFile_800112E4(list->file, list->dest);
    return 0;
}

s32 Load_ReadCurrent_80011208(void) {
    CdlFILE filePos;
    CdReadRequest req;

    Cd_FilePos_80012C0C(&filePos, D_800E3950_cd.list[D_800E3950_cd.listIdx].file);
    req.pos = filePos.pos;
    req.dest = D_800E3950_cd.list[D_800E3950_cd.listIdx].dest;
    req.sectors = filePos.size >> 11;
    Cd_Queue_80012360(CdlSetmode, &D_800E3950_cd.mode, D_800E3950_cd.result, 0);
    Cd_Queue_80012360(CdlSetloc, &req, D_800E3950_cd.result, 0);
    Cd_Queue_80012360(CdlNop, 0, D_800E3950_cd.result, 0);
    Cd_Queue_80012360(CD_QUEUE_READ, &req, D_800E3950_cd.result, 0);
    return 0;
}

// Queues a CD read of file `file` (an index into the KKIIDDZZ.HED sector
// table built by Cd_LoadFileTable_80011CF8) to address `dst`. Returns immediately;
// callers wait with Cd_Sync_8001256C(0) or poll for the idle state (Load_Poll_800116C0).
s32 Cd_ReadFile_800112E4(s32 file, s32 dst) {
    CdlFILE pos;
    CdReadRequest req;

    if (D_800E3950_cd.state & 0x10000) {
        Cd_StopXA_8001231C();
        Cd_Flush_80012964(0);
    }

    Cd_FilePos_80012C0C(&pos, file);
    req.pos = pos.pos;
    req.dest = dst;
    req.sectors = pos.size >> 11;
    Cd_Queue_80012360(CdlSetmode, &D_800E3950_cd.mode, D_800E3950_cd.result, 0);
    Cd_Queue_80012360(CdlSetloc, &req, D_800E3950_cd.result, 0);
    Cd_Queue_80012360(CdlNop, 0, D_800E3950_cd.result, 0);
    Cd_Queue_80012360(CD_QUEUE_READ, &req, D_800E3950_cd.result, 0);
    return 0;
}

s32 Cd_ReadSectors_800113CC(s32 file, s32 sector, u32 count, void *dst) {
    CdlFILE pos;
    CdReadRequest req;

    if (D_800E3950_cd.state & 0x10000) {
        Cd_StopXA_8001231C();
        Cd_Flush_80012964(0);
    }

    Cd_FilePos_80012C0C(&pos, file);
    CdIntToPos(CdPosToInt(&pos) + sector, &pos);
    req.pos = pos.pos;
    req.dest = PTOI(s32, dst);
    req.sectors = count;
    Cd_Queue_80012360(CdlSetmode, &D_800E3950_cd.mode, D_800E3950_cd.result, 0);
    Cd_Queue_80012360(CdlSetloc, &req, D_800E3950_cd.result, 0);
    Cd_Queue_80012360(CdlNop, 0, D_800E3950_cd.result, 0);
    Cd_Queue_80012360(CD_QUEUE_READ, &req, D_800E3950_cd.result, 0);
    return 0;
}

s32 Load_SeekRoom_800114D8(s32 room) {
    CdlFILE filePos;
    u8 mode;
    LoadEntry *files;
    Game *c;
    CdManager *cd;

    c = &D_800EC410_game;
    cd = &D_800E3950_cd;
    files = D_800A8290_rooms[room].files;
    cd->room = room;
    cd->list = files;

    if (Load_StartsAtFirstFile_800115F4(c->room, room) != 0) {
        cd->listIdx = 0;
        Cd_FilePos_80012C0C(&filePos, files[0].file);
    } else {
        cd->listIdx = 1;
        Cd_FilePos_80012C0C(&filePos, files[1].file);
    }

    mode = 0x80;
    D_800E3950_cd.seekPos = CdPosToInt(&filePos);
    Cd_Queue_80012360(CdlSetmode, &mode, D_800E3950_cd.result, 0);
    Cd_Queue_80012360(CdlSetloc, &filePos, D_800E3950_cd.result, 0);
    Cd_Queue_80012360(CdlNop, 0, D_800E3950_cd.result, 0);
    Cd_Queue_80012360(CdlSeekL, 0, D_800E3950_cd.result, 0);
    Cd_Queue_80012360(CdlNop, 0, D_800E3950_cd.result, 0);
    return 0;
}

// True when transitionReq != 0xB and rooms from and to are both in the 0xFF-terminated list D_800A85FC_firstFileRooms: the room load then starts at file-list entry 0 (+0) instead of entry 1 (+8), and Game_Transition unloads sound bank 1 first.
s32 Load_StartsAtFirstFile_800115F4(s16 from, s16 to) {
    s32 count;
    s32 i;

    if (D_800EC410_game.transitionReq.b == TRANSITION_RESPAWN) {
        return 0;
    }

    count = 0;
    i = 0;
    while (D_800A85FC_firstFileRooms[i] != 0xFF) {
        if (D_800A85FC_firstFileRooms[i] == from) {
            count++;
            break;
        }

        i++;
    }

    if (count == 0) {
        return 0;
    }

    i = 0;
    while (D_800A85FC_firstFileRooms[i] != 0xFF) {
        if (D_800A85FC_firstFileRooms[i] == to) {
            return 1;
        }

        i++;
    }

    return 0;
}

// Polled every frame during a load: when the CD is idle it finishes the entry
// that arrived (Load_HandleFile_80011970) and starts the next one. Returns -1 once the list
// is done, else 0, so callers loop on `Load_Poll() >= 0` or `== 0` while
// calling Cd_Manage, or test `< 0` / `!= 0` once per frame.
s32 Load_Poll_800116C0(void) {
    LoadEntry *e;
    LoadEntry *e2;

    if (D_800E3950_cd.state == CD_STATE_IDLE) {
        e = (LoadEntry *)((D_800E3950_cd.listIdx * 8) + PTOI(u32, D_800E3950_cd.list));
        Load_HandleFile_80011970(e->kind, e->dest);
        e2 = (LoadEntry *)((++D_800E3950_cd.listIdx * 8) + PTOI(u32, D_800E3950_cd.list));
        if (e2->kind < 0) {
            D_800E3950_cd.loadEnd = D_800E3950_cd.readPtr;
            return -1;
        }

        Cd_ReadFile_800112E4(e2->file, e2->dest);
    }

    return 0;
}

s32 Load_NowLoading_80011754(void) {
    RECT rect;
    OtBuf *entry;
    s32 i;

    rect.x = 0;
    rect.y = 0;
    rect.w = 0x180;
    rect.h = 0x100;
    ClearImage(&rect, 0, 0, 0);
    rect.x = 0;
    rect.y = 0x100;
    rect.w = 0x180;
    rect.h = 0x100;
    ClearImage(&rect, 0, 0, 0);
    DrawSync(0);
    Cd_ReadFile_800112E4(6, 0x80154000);
    Cd_Sync_8001256C(0);
    Tim_LoadList_80068D70((u32 *)PSX_RAM_PTR(0x80154000));
    DrawSync(0);
    Gfx_InitBuffers_8005D00C();
    ResetGraph(1);

    D_800EC410_game.db[1].draw.isbg = 1;
    D_800EC410_game.db[0].draw.isbg = 1;
    D_800EC410_game.bufIdx = 0;
    i = 0;
    Load_StartTable_80011104(LOAD_FROM_TABLE, D_800A8608_nowLoadingTables[i]);

    while (1) {
        Gfx_SwapBuffers_8005DF78();

        if (Load_Poll_800116C0() < 0) {
            i++;
            if (D_800A8608_nowLoadingTables[i] < 0) {
                return 0;
            }

            Load_StartTable_80011104(LOAD_FROM_TABLE, D_800A8608_nowLoadingTables[i]);
        }

        if (D_800EC410_game.frame % 40 >= 0x15U) {
            Text_SetPos_8008DE90(0x6E, 0xB4);
            Text_Print_8008DEA8(D_800A85EC_strNowLoading);
        }

        Cd_Manage_800125B8();
        DrawSync(0);
        VSync(0);
        D_800EC410_game.frame++;
        PutDispEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].disp);
        PutDrawEnv(&D_800EC410_game.db[D_800EC410_game.bufIdx].draw);
        entry = (OtBuf *)D_800EC410_game.db[D_800EC410_game.bufIdx].ot;
        DrawOTag(&entry->ot[0xFFF]);
    }
}

s32 Load_HandleFile_80011970(s32 kind, s32 dest) {
    switch (kind) {
    case 1:
        Tim_LoadList_80068D70((u32 *)PSX_RAM_PTR(dest));
        DrawSync(0);
        break;
    case 2:
        Sound_LoadBank_80086D84(2);
        break;
    case 3:
        Sound_LoadBank_80086D84(1);
        break;
    case 4:
        Sound_LoadBank_80086D84(3);
        break;
    }

    return 0;
}

// ---- Mini-games ----------------------------------------------------------

u16 *Save_MinigameData_800119F4(s32 idx) {
    CardSlot *slot;

    slot = Save_GetBlock_8009636C();
    return (u16 *)((u8 *)slot + (idx * 0x84 + 0x168));
}

// Runs mini-game `id` as a separate executable and comes back: loads HED file
// D_800A85E8_minigameFiles[id] (0x55 = a copy of MINI1.EXE, ski; 0x56 = MINI2.EXE,
// boxing; both byte-identical to the disc's EXE files) with Cd_LoadExe, then
// Exec()s it with its stack at 0x801EFFF0. Passes the stereo (+0x8142) and
// vibration (+0x8140) flags and 0x40 halfwords of that game's save data
// (Save_MinigameData_800119F4) through the scratchpad, and copies them back afterwards.
// Callers: the in-game loop on exit reason 21 (index +0x8166, the arcade room
// 0x5B), the debug MINI GAME menu (mode 6), and mode 2 (always 1, boxing).
s32 Minigame_Run_80011A2C(s32 id) {
    ExecInfo exe;
    u16 *buf;
    u16 *src;
    s16 i;

    src = Save_MinigameData_800119F4(id);
    #ifdef APE_NATIVE
    buf = (u16 *)(uintptr_t)psx_scratchpad;
    #else
    buf = (u16 *)0x1F800000;
    #endif
    buf[0] = 0;

    if (D_800EC410_game.stereo != 0) {
        buf[0] = 1;
    }

    if (D_800EC410_game.vibration != 0) {
        buf[0] |= 2;
    }

    for (i = 0; i < 0x40; i++) {
        buf[i + 1] = src[i];
    }

    Sound_SaveVolume_800865B4();
    Cd_LoadExe_80011C1C(D_800A85E8_minigameFiles[id], &exe);
    Game_ShutdownSystem_8005CEE0();
    exe.s_addr = (void *)PSX_RAM_PTR(0x801EFFF0);
    exe.s_size = 0;
    EnterCriticalSection();
    Exec(&exe, 1, 0);
    ResetGraph(0);
    SetGraphDebug(0);
    Game_InitSystem_8005CD70();

    if (buf[0] & 1) {
        D_800EC410_game.stereo = 1;
    } else {
        D_800EC410_game.stereo = 0;
    }

    if (buf[0] & 2) {
        D_800EC410_game.vibration = 1;
    } else {
        D_800EC410_game.vibration = 0;
    }

    src = Save_MinigameData_800119F4(id);

    for (i = 0; i < 0x40; i++) {
        src[i] = buf[i + 1];
    }

    Sound_RestoreVolume_800865D4();
    Load_NowLoading_80011754();
    D_800EC410_game.gameMode = GAME_MODE_TITLE;
    return 0;
}

// ---- Executables and the HED file table ----------------------------------

// Reads the PS-X EXE header from HED file `file` (its first sector), copies the
// exec info (+0x10) to *exec, then reads the body to its load address.
s32 Cd_LoadExe_80011C1C(s8 file, ExecInfo *exec) {
    Cd_ReadSectors_800113CC(file, 0, 1, &D_800B7710_exeHeader);
    Cd_Sync_8001256C(0);
    *exec = D_800B7710_exeHeader.exec;
    Cd_ReadSectors_800113CC(file, 1, (exec->t_size + 0x7FF) >> 11, (void *)exec->t_addr);
    Cd_Sync_8001256C(0);
    return 0;
}

s32 Cd_LoadFileTable_80011CF8(void) {
    u8 pos[0x18];
    u8 param[8];
    u8 result[8];
    s32 base;
    s32 i;
    u32 next;

    while (CdSearchFile(pos, D_800A41B0_hedFileName) == 0) {
    }

    base = CdPosToInt(pos);

    while (CdControl(CdlSetloc, pos, 0) == 0) {
    }
    while (CdRead(1, D_800B7F10_fileTable, CdlModeSpeed) == 0) {
    }

    CdReadSync(0, result);

    for (i = 0; i < 0x1C0; i++) {
        next = D_800B7F10_fileTable[i].sector + 1;
        D_800B7F10_fileTable[i].sector = next + base;
    }

    Cd_FilePos_80012C0C((CdlFILE *)pos, 0x1C5);
    base = CdPosToInt(pos);

    for (i = 4; i < 0x10; i++) {
        D_800A8610_xaTracks[i].start = base;
    }

    Cd_FilePos_80012C0C((CdlFILE *)pos, 0x1C4);
    base = CdPosToInt(pos);

    for (i = 0x10; i < 0x18; i++) {
        D_800A8610_xaTracks[i].start = base;
    }

    Cd_FilePos_80012C0C((CdlFILE *)pos, 0x1C1);
    base = CdPosToInt(pos);

    for (i = 0x18; i < 0x1F; i++) {
        D_800A8610_xaTracks[i].start = base;
    }

    Cd_FilePos_80012C0C((CdlFILE *)pos, 0x1C0);
    base = CdPosToInt(pos);

    for (i = 0x1F; i < 0x2B; i++) {
        D_800A8610_xaTracks[i].start = base;
    }

    Cd_FilePos_80012C0C((CdlFILE *)pos, 0x1C2);
    base = CdPosToInt(pos);

    for (i = 0x2B; i < 0x33; i++) {
        D_800A8610_xaTracks[i].start = base;
    }

    Cd_FilePos_80012C0C((CdlFILE *)pos, 0x1C3);
    base = CdPosToInt(pos);

    for (i = 0x33; i < 0x3A; i++) {
        D_800A8610_xaTracks[i].start = base;
    }

    param[0] = 0xC8;
    while (CdControlB(CdlSetmode, param, 0) == 0) {
    }
    while (CdControlB(CdlDemute, 0, 0) == 0) {
    }

    return 0;
}

// ---- XA streaming --------------------------------------------------------

s32 Cd_PlayXA_80011F6C(s32 track) {
    u8 filter[8];
    u8 pos[8];
    u8 mode[8];
    s32 vol;
    CdManager *c;

    switch (D_800A8610_xaTracks[track].flags & XA_TRACK_VOLUME_MASK) {
    case XA_TRACK_VOLUME_BGM:
        vol = 0;
        break;
    case XA_TRACK_VOLUME_SFX:
        vol = 1;
        break;
    default:
        vol = -1;
        break;
    }

    Sound_SetCDVolume_80086320(vol);
    Cd_Queue_80012360(CdlMute, 0, D_800E3994_cdResult, 0);
    filter[0] = D_800A8610_xaTracks[track].file;
    filter[1] = D_800A8610_xaTracks[track].chan;
    Cd_Queue_80012360(CdlSetfilter, filter, D_800E3994_cdResult, 0);
    mode[0] = 0x48;

    if (D_800A8610_xaTracks[track].flags & XA_TRACK_DOUBLE_SPEED) {
        mode[0] = 0xC8;
    }

    Cd_Queue_80012360(CdlSetmode, mode, D_800E3994_cdResult, 0);
    CdIntToPos(D_800A8610_xaTracks[track].start, pos);
    Cd_Queue_80012360(CdlDemute, 0, D_800E3994_cdResult, 0);
    Cd_Queue_80012360(CdlNop, 0, D_800E3994_cdResult, 0);
    Cd_Queue_80012360(CdlReadS, pos, D_800E3994_cdResult, 0);
    Cd_Queue_80012360(CdlMute, 0, D_800E3994_cdResult, 0);
    Cd_Queue_80012360(CdlPause, 0, D_800E3994_cdResult, 0);
    c = (CdManager *)(D_800E3994_cdResult - offsetof(CdManager, result));
    c->xaTrack = track;
    c->xaSector = D_800A8610_xaTracks[track].start;
    return 0;
}

// XA audio stream manager, called from Cd_Manage on every 5th call while streaming;
// its messages call it "XAmanage".
s32 Cd_XAManage_80012110(void) {
    u8 result[8];
    s32 ret;
    s32 mode;
    s32 sector;

    ret = CdSync(1, 0);
    mode = ret;
    switch (mode) {
    case CdlComplete:
        if (D_800E3950_cd.wait == 0) {
            if (D_800E3950_cd.ticks % 10 != 0) {
                if (CdControl(CdlGetlocP, 0, result) != 0) {
                    sector = CdPosToInt(&result[5]);
                    D_800E3950_cd.xaSector = sector;

                    if (D_800A8610_xaTracks[D_800E3950_cd.xaTrack].length < sector - D_800A8610_xaTracks[D_800E3950_cd.xaTrack].start) {
                        if (D_800A8610_xaTracks[D_800E3950_cd.xaTrack].flags & XA_TRACK_LOOP) {
                            Cd_PlayXA_80011F6C(D_800E3950_cd.xaTrack);
                        }

                        D_800E3950_cd.state = CD_STATE_PENDING;
                    }
                } else {
                    printf(D_800A41C0_strGetLocPError);
                }
            } else {
                CdControl(CdlNop, 0, result);

                if (result[0] & 5) {
                    printf(D_800A41D8_strXaManageResult, result[0]);
                }
            }
        } else {
            D_800E3950_cd.wait--;
        }
        break;
    case CdlNoIntr:
        printf(D_800A41F0_strXaManageNoIntr);
        break;
    case CdlDiskError:
        CdControl(CdlNop, 0, result);
        printf(D_800A4204_strCdDiskErrorStatus, result[0]);

        if (D_800E3950_cd.state & 0x10000) {
            D_800E3950_cd.state = CD_STATE_DISK_ERROR;

            if (D_800A8610_xaTracks[D_800E3950_cd.xaTrack].flags & XA_TRACK_LOOP) {
                Cd_PlayXA_80011F6C(D_800E3950_cd.xaTrack);
            }
        }
        break;
    }

    return 0;
}

s32 Cd_StopXA_8001231C(void) {
    if (D_800E3950_cd.state & 0x10000) {
        D_800E3950_cd.state = CD_STATE_PENDING;
        Cd_Flush_80012964(0);
    }

    return 0;
}

// Empty (returns 0); no callers.
int Unused_ReturnZero_80012358(void) { return 0; }

// ---- The command ring ----------------------------------------------------

s32 Cd_Queue_80012360(u8 cmd, void *args, void *result, u8 *flag) {
    s32 n;
    CdCommand *c;

    { s32 t; s32 q; t = D_800E3950_cd.head + 1; q = t / 16; n = t - q * 16; }
    if (n == D_800E3950_cd.tail) {
        c = &D_800E3950_cd.q[n];
        printf(D_800A4220_strCdCurFlowWarning);

        while (Cd_Issue_80012A0C(c) == 0) {
        }
    }

    D_800E3950_cd.q[D_800E3950_cd.head].com = cmd;

    if (args == 0) {
        D_800E3950_cd.q[D_800E3950_cd.head].param = 0;
    } else {
        D_800E3950_cd.q[D_800E3950_cd.head].param = D_800E3950_cd.q[D_800E3950_cd.head].data;
        *D_800E3950_cd.q[D_800E3950_cd.head].data = ((s32 *)args)[0];

        if (cmd == CD_QUEUE_READ) {
            (&D_800E3950_cd.q[D_800E3950_cd.head])->data[1] = ((s32 *)args)[1];
            * &(&D_800E3950_cd.q[D_800E3950_cd.head])->data[2] = ((s32 *)args)[2];
        }
    }

    D_800E3950_cd.q[D_800E3950_cd.head].result = PTOI(s32, result);
    D_800E3950_cd.q[D_800E3950_cd.head].flag = flag;
    D_800E3950_cd.head = (D_800E3950_cd.head + 1) % 16;

    if (flag != 0) {
        *flag = 0;
    }

    if (D_800E3950_cd.state == CD_STATE_IDLE) {
        D_800E3950_cd.state = CD_STATE_PENDING;
    }

    return 1;
}

void Cd_Sync_8001256C(s32 unused) {
    while (D_800E3950_cd.state != CD_STATE_IDLE) {
        Cd_Manage_800125B8();
        VSync(2);
    }
}

// CD command state machine in D_800E3950_cd, called from the per-frame loops and
// from the Cd_Sync_8001256C / Cd_Flush_80012964 wait loops: issues queued commands,
// times out and retries data reads, and runs Cd_XAManage every 5th call while XA
// streams. Its debug messages name it: "CdManage: Read Retry",
// "Cd ReadRetry started(RD)...".
void Cd_Manage_800125B8(void) {
    CdManager *p;
    u8 f;
    CdCommand *e;

    p = &D_800E3950_cd;
    p->ticks++;

    switch (D_800E3950_cd.state) {
    case CD_STATE_XA_STREAM:
        if (p->ticks % 5 == 0) {
            Cd_XAManage_80012110();
        }
        break;
    case CD_STATE_READING:
        if (VSync(-1) - p->issueTime >= 0x259) {
            D_800E3950_cd.state = CD_STATE_READ_RETRY;
            printf(D_800A423C_strCdReadRetryRd);
            CdReadyCallback(0);
        }
        break;
    case CD_STATE_READ_RETRY:
        while (CdControlB(CdlSetmode, &D_800E3950_cd.mode, D_800E3950_cd.result) == 0) {
        }

        D_800E3950_cd.readPtr = D_800E3950_cd.readDst;
        e = &D_800E3950_cd.q[D_800E3950_cd.tail];
        D_800E3950_cd.readLeft = D_800E3950_cd.readCount;

        if (CdControlB(CdlReadN, e->param, (void *)e->result) == 1) {
            D_800E3950_cd.issueTime = VSync(-1);
            D_800E3950_cd.state = CD_STATE_READING;
            CdReadyCallback(Cd_ReadyCallback_800128C8);
            printf(D_800A425C_strCdManageReadRetry);
        }
        break;
    case CD_STATE_DISK_ERROR:
        if (CdSync(1, 0) == CdlComplete && CdLastCom() == 1) {
            f = p->result[0];
            if (f & 0x10) {
                CdControl(CdlNop, 0, D_800E3950_cd.result);
            } else if (f & 2) {
                D_800E3950_cd.state = CD_STATE_PENDING;
            } else {
                while (CdControlB(CdlStandby, 0, D_800E3950_cd.result) == 0) {
                }
                while (CdControlB(CdlSetmode, &D_800E3950_cd.mode, D_800E3950_cd.result) == 0) {
                }
            }
        } else {
            CdControl(CdlNop, 0, D_800E3950_cd.result);
        }
        break;
    default:
        switch (CdSync(1, 0)) {
        case CdlComplete:
            if (D_800E3950_cd.tail != D_800E3950_cd.head) {
                Cd_Issue_80012A0C(&D_800E3950_cd.q[D_800E3950_cd.tail]);
            } else {
                if (D_800E3950_cd.state == CD_STATE_SEEKING) {
                    D_800E3950_cd.pos = D_800E3950_cd.setlocPos;
                }

                D_800E3950_cd.state = CD_STATE_IDLE;
            }
            break;
        case CdlDiskError:
            printf(D_800A4274_strCdManageDiskError);

            if (D_800E3950_cd.state == CD_STATE_READING) {
                D_800E3950_cd.state = CD_STATE_READ_RETRY;
                printf(D_800A4290_strCdReadRetryEr);
            } else {
                D_800E3950_cd.state = CD_STATE_DISK_ERROR;
                CdControl(CdlNop, 0, D_800E3950_cd.result);
            }
            break;
        }
        break;
    }
}

void Cd_ReadyCallback_800128C8(s32 status) {
    s32 left;
    s32 mode;

    mode = status & 0xFF;
    if (mode == 1) {
        CdGetSector(D_800E3950_cd.readPtr, 0x200);
        left = D_800E3950_cd.readLeft - 1;
        D_800E3950_cd.readPtr += 0x800;
        D_800E3950_cd.readLeft = left;

        if (left <= 0) {
            CdReadyCallback(0);

            if (D_800E3950_cd.readFlag != 0) {
                *D_800E3950_cd.readFlag = mode;
            }

            D_800E3950_cd.state = CD_STATE_PENDING;
        }
    } else {
        printf(D_800A42B0_strCdGetSectorError);
    }
}

void Cd_Flush_80012964(s32 mode) {
    if (D_800E3950_cd.tail != D_800E3950_cd.head) {
        if (mode == -1) {
            D_800E3950_cd.tail = D_800E3950_cd.head;
            return;
        }
        while (D_800E3950_cd.state != CD_STATE_IDLE) {
            Cd_Manage_800125B8();

            if (D_800E3950_cd.state & 0x10000) {
                D_800E3950_cd.state = CD_STATE_PENDING;
            }

            VSync(2);
        }
    }
}

s32 Cd_Issue_80012A0C(CdCommand *c) {
    CdManager *p;

    if (c->com == CD_QUEUE_READ) {
        p = &D_800E3950_cd;
        p->readDst = p->readPtr = c->data[1];
        p->readCount = p->readLeft = c->data[2];
        p->readFlag = c->flag;

        if (CdControl(CdlReadN, c->param, (void *)c->result) == 1) {
#ifdef APE_NATIVE
            D_800E3950_cd.state = CD_STATE_READING;
            CdReadyCallback(Cd_ReadyCallback_800128C8);
#else
            CdReadyCallback(Cd_ReadyCallback_800128C8);
            D_800E3950_cd.state = CD_STATE_READING;
#endif
            c->com = CdlPause;
            p->issueTime = VSync(-1);
            return 1;
        }
    } else {
        D_800E3950_cd.wait = 0;

        if (CdControl(c->com, c->param, (void *)c->result) == 1) {
            switch (c->com) {
            case CdlSetloc:
                D_800E3950_cd.pos = -1;
                D_800E3950_cd.setlocPos = CdPosToInt(c->param);
                break;
            case CdlReadN:
                D_800E3950_cd.state = CD_STATE_READING;
                D_800E3950_cd.wait = 2;
                break;
            case CdlReadS:
                D_800E3950_cd.state = CD_STATE_XA_STREAM;
                D_800E3950_cd.wait = 0x14;
                D_800E3950_cd.ticks = 0;
                break;
            case CdlPause:
                D_800E3950_cd.state = CD_STATE_PENDING;
                break;
            case CdlSeekL:
            case CdlSeekP:
                D_800E3950_cd.state = CD_STATE_SEEKING;
                D_800E3950_cd.wait = 2;
                break;
            case CdlSetmode:
                D_800E3950_cd.modeTail = D_800E3950_cd.tail;
                break;
            }

            p = &D_800E3950_cd;
            p->lastCom = c->com;

            if (c->flag != 0) {
                *c->flag = 1;
            }

            p->tail = (p->tail + 1) % 16;
            p->issueTime = VSync(-1);
            return 1;
        }
    }

    return 0;
}

// Fills the pos and size of a CdlFILE (its callers' 0x18-byte buffer; the name is left alone) from HED file table
// entry `file`, the game's stand-in for CdSearchFile.
CdlFILE *Cd_FilePos_80012C0C(CdlFILE *pos, s32 file) {
    CdIntToPos(D_800B7F10_fileTable[file].sector, pos);
    pos->size = D_800B7F10_fileTable[file].sectors << 11;
    return pos;
}
