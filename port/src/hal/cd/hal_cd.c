/* hal_cd.c: Psy-Q libcd HAL implementation over CUE/BIN images (T15).
 *
 * Implements the Cd* calls the game uses. All reads complete instantly
 * (ae.qol.instant_loads = true, the default). */
#include "hal_cd.h"
#include "cd_image.h"
#include "iso9660.h"
#include "xa_stream.h"

#include "native/psx_mem.h"
#include "hal_callbacks.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Pull in game types for CdlLOC, CdlFILE, CdlCB, the command constants. */
#include "ctx.h"
#include "libcd.h"

/* Check if a pointer needs PS1→host translation.
 * On 64-bit, game code stores pointers in s32 fields. An s32 value like 0x80100000
 * sign-extends to 0xFFFFFFFF80100000 as a pointer. We detect both cases:
 * - Low 32-bit values (truncated host pointers or small PS1 addresses)
 * - Sign-extended PS1 KSEG0 addresses (0xFFFFFFFF8xxxxxxx) */
static inline void *hal_cd_fix_ptr(void *p) {
    if (!p) return NULL;
    uintptr_t a = (uintptr_t)p;
    uint32_t v = (uint32_t)a;

    if (a < 0x100000000ULL || (a >> 32) == 0xFFFFFFFFu) {
        uint32_t phys = v & 0x1FFFFFFFu;
        if (phys < PSX_RAM_SIZE)
            return psx_to_host((psx_addr_t)v);
        /* Recover a host arena pointer that was truncated to 32 bits by
         * PTOI → s32 parameter passing.  Reconstruct by combining the
         * arena base's upper bits with the truncated lower 32 bits. */
        uintptr_t hi = (uintptr_t)psx_arena & ~(uintptr_t)0xFFFFFFFFu;
        uintptr_t candidate = hi | (uintptr_t)v;
        if (candidate >= (uintptr_t)psx_arena &&
            candidate <  (uintptr_t)psx_arena + PSX_ARENA_SIZE)
            return (void *)candidate;
        return NULL;
    }
    return p;
}

/* ---- State ---- */

static CdImage *disc;
static uint32_t seek_lba;       /* current seek position (absolute LBA) */
static uint32_t read_lba;       /* next sector to read */
static int      read_mode;      /* CdlMode* bits */
static uint8_t  last_result[8]; /* last CdControl result */
static uint8_t  last_status;
static int      last_com;
static uint8_t  sector_buf[CD_SECTOR_RAW]; /* one-sector buffer for CdGetSector */

/* Deferred read: CdlReadN/S prepares sector data, callbacks fire on next vblank. */
static int      pending_read_sectors;    /* sectors left to deliver via callback */
static uint32_t pending_read_lba;        /* next LBA to deliver */

/* XA filter stored from CdlSetfilter. */
static uint8_t  xa_filter_file;
static uint8_t  xa_filter_chan;

/* ---- BCD conversion (matches the macros in libcd.h) ---- */

static uint8_t to_bcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
static int from_bcd(uint8_t b) { return (b >> 4) * 10 + (b & 0x0F); }

/* Convert LBA (0-based) to MSF (the 150-sector pregap offset applies). */
static void lba_to_msf(uint32_t lba, uint8_t *m, uint8_t *s, uint8_t *f) {
    lba += CD_PREGAP_SECTORS;
    *f = to_bcd(lba % 75);
    lba /= 75;
    *s = to_bcd(lba % 60);
    *m = to_bcd(lba / 60);
}

/* Convert BCD MSF to LBA. */
static uint32_t msf_to_lba(uint8_t m, uint8_t s, uint8_t f) {
    return (uint32_t)(from_bcd(m) * 75 * 60 + from_bcd(s) * 75 + from_bcd(f))
           - CD_PREGAP_SECTORS;
}

/* ---- Mount / unmount ---- */

int hal_cd_mount(const char *path) {
    if (disc) cd_image_close(disc);
    disc = cd_image_open(path);
    if (!disc) return -1;
    if (iso_init(disc) != 0) {
        cd_image_close(disc);
        disc = NULL;
        return -1;
    }
    seek_lba = 0;
    read_lba = 0;
    read_mode = 0;
    last_status = CdlStatStandby;
    memset(last_result, 0, sizeof(last_result));
    return 0;
}

void hal_cd_unmount(void) {
    if (disc) { cd_image_close(disc); disc = NULL; }
}

int hal_cd_is_mounted(void) { return disc != NULL; }

CdImage *hal_cd_get_image(void) { return disc; }

/* ---- Psy-Q CD function implementations ---- */

int CdInit(void) {
    last_status = CdlStatStandby;
    return 1;
}

int CdSetDebug(int level) {
    (void)level;
    return 0;
}

int CdLastCom(void) {
    return last_com;
}

/* CdReadyCallback is wired through the HAL callback system (T13, psyq_stubs.cpp).
 * CdSyncCallback is not used by the game. */

CdlLOC *CdIntToPos(int i, CdlLOC *p) {
    uint32_t lba = (uint32_t)i + CD_PREGAP_SECTORS;
    p->sector = to_bcd(lba % 75); lba /= 75;
    p->second = to_bcd(lba % 60);
    p->minute = to_bcd(lba / 60);
    p->track = 0;
    return p;
}

int CdPosToInt(CdlLOC *p) {
    return (int)((uint32_t)(from_bcd(p->minute) * 75 * 60 +
                            from_bcd(p->second) * 75 +
                            from_bcd(p->sector))
                 - CD_PREGAP_SECTORS);
}

CdlFILE *CdSearchFile(CdlFILE *fp, char *name) {
    if (!disc || !fp || !name) return NULL;

    uint32_t lba, size;
    if (iso_search_file(disc, name, &lba, &size) != 0) return NULL;

    lba_to_msf(lba, &fp->pos.minute, &fp->pos.second, &fp->pos.sector);
    fp->pos.track = 0;
    fp->size = size;

    /* Copy the filename (strip path, up to 16 chars) */
    const char *basename = name;
    for (const char *p = name; *p; p++) {
        if (*p == '\\' || *p == '/') basename = p + 1;
    }
    memset(fp->name, 0, sizeof(fp->name));
    strncpy(fp->name, basename, sizeof(fp->name) - 1);

    return fp;
}

int CdControl(u8 com, u8 *param, u8 *result) {
    last_com = com;
    last_result[0] = last_status;

    /* The game's CdCommand stores param/result as s32 (PS1 addresses) and casts
     * to pointers. On 64-bit, those low addresses are unmapped. Redirect through
     * the arena when they look like PS1 RAM addresses. */
    param  = (u8 *)hal_cd_fix_ptr(param);
    result = (u8 *)hal_cd_fix_ptr(result);

    switch (com) {
    case CdlNop:
        break;
    case CdlSetloc:
        if (param) {
            CdlLOC *loc = (CdlLOC *)param;
            seek_lba = msf_to_lba(loc->minute, loc->second, loc->sector);
        }
        break;
    case CdlSetmode:
        if (param) read_mode = param[0];
        break;
    case CdlReadN:
    case CdlReadS:
        if (param) {
            CdlLOC *loc = (CdlLOC *)param;
            seek_lba = msf_to_lba(loc->minute, loc->second, loc->sector);
        }
        read_lba = seek_lba;
        last_status |= CdlStatRead;
        pending_read_lba = seek_lba;
        pending_read_sectors = 0x7FFFFFFF;
        /* If mode has ADPCM filter bit (0x08), start XA streaming. */
        if (com == CdlReadS && (read_mode & 0x08)) {
            xa_stream_start(seek_lba, xa_filter_file, xa_filter_chan);
        }
        break;
    case CdlPause:
        last_status &= ~(CdlStatRead | CdlStatPlay);
        pending_read_sectors = 0;
        xa_stream_stop();
        break;
    case CdlStop:
        last_status = 0;
        xa_stream_stop();
        break;
    case CdlMute:
        xa_stream_set_mute(1);
        break;
    case CdlDemute:
        xa_stream_set_mute(0);
        break;
    case CdlSetfilter:
        if (param) {
            xa_filter_file = param[0];
            xa_filter_chan = param[1];
        }
        break;
    case CdlSeekL:
    case CdlSeekP:
        read_lba = seek_lba;
        break;
    case CdlGetTN:
        if (result) { result[1] = 1; result[2] = 1; }
        break;
    case CdlGetTD:
        if (result) {
            uint32_t total = cd_image_sector_count(disc);
            uint8_t m, s, f;
            lba_to_msf(total, &m, &s, &f);
            result[1] = m; result[2] = s;
        }
        break;
    case CdlGetlocL:
        if (result) {
            lba_to_msf(read_lba, &result[0], &result[1], &result[2]);
            result[3] = 0x02; /* MODE2 */
            result[4] = 0; result[5] = 0; result[6] = 0; result[7] = 0;
        }
        break;
    case CdlGetlocP:
        if (result) {
            result[0] = 1; /* track */
            result[1] = 1; /* index */
            lba_to_msf(read_lba, &result[2], &result[3], &result[4]);
            lba_to_msf(read_lba, &result[5], &result[6], &result[7]);
        }
        break;
    case CdlGetparam:
        if (result) {
            result[0] = last_status;
            result[1] = (uint8_t)read_mode;
        }
        break;
    default:
        break;
    }

    if (result) memcpy(result, last_result, 8);
    return 1;
}

int CdControlB(u8 com, u8 *param, u8 *result) {
    return CdControl(com, param, result);
}

int CdRead(int sectors, u32 *buf, int mode) {
    if (!disc) return 0;
    buf = (u32 *)hal_cd_fix_ptr(buf);
    read_mode = mode;
    read_lba = seek_lba;

    /* Instant read: copy sectors directly. */
    for (int i = 0; i < sectors; i++) {
        if (read_mode & CdlModeSize1) {
            /* 2340-byte mode: skip 12-byte sync, deliver 2340 */
            uint8_t raw[CD_SECTOR_RAW];
            if (cd_image_read_sector_raw(disc, read_lba, raw) != 0) return 0;
            memcpy((uint8_t *)buf + i * 2340, raw + 12, 2340);
        } else if (read_mode & CdlModeSize0) {
            /* 2328-byte mode */
            uint8_t raw[CD_SECTOR_RAW];
            if (cd_image_read_sector_raw(disc, read_lba, raw) != 0) return 0;
            memcpy((uint8_t *)buf + i * 2328, raw + 24, 2328);
        } else {
            /* 2048-byte mode (default) */
            if (cd_image_read_sector_data(disc, read_lba, (uint8_t *)buf + i * CD_SECTOR_DATA) != 0)
                return 0;
        }
        read_lba++;
    }

    /* Signal completion through the HAL callback system (T13). */
    last_status &= ~CdlStatRead;
    uint8_t res[8] = { last_status };
    hal_fire_cdready(CdlComplete, res);

    return 1;
}

int CdRead2(s32 mode) {
    (void)mode;
    return 1;
}

int CdReadSync(int mode, u8 *result) {
    /* Instant: always complete. */
    if (result) result[0] = last_status;
    if (mode == 0) return 0; /* blocking: return 0 = complete */
    return 0; /* non-blocking: 0 = complete, >0 = pending */
}

int CdReady(int mode, u8 *result) {
    if (result) result[0] = last_status;
    (void)mode;
    return CdlComplete;
}

int CdSync(int mode, u8 *result) {
    if (result) result[0] = last_status;
    (void)mode;
    return CdlComplete;
}

void hal_cd_pump(void) {
    xa_stream_pump();

    while (pending_read_sectors > 0 && disc && hal_has_cdready_callback()) {
        if (cd_image_read_sector_raw(disc, pending_read_lba, sector_buf) != 0) {
            pending_read_sectors = 0;
            break;
        }
        pending_read_lba++;
        read_lba = pending_read_lba;

        uint8_t res[8] = { last_status };
        hal_fire_cdready(CdlDataReady, res);
    }
}

int CdGetSector(void *madr, int size) {
    /* hal_cd_pump already loaded the current sector into sector_buf. */
    madr = hal_cd_fix_ptr(madr);
    if (!madr) return 0;
    size_t bytes = (size_t)size * 4;
    /* Offset into the raw sector: mode SIZE1 (0x20) starts after the
     * 12-byte sync; default data mode starts after sync+header+sub-header. */
    size_t off = (read_mode & CdlModeSize1) ? 12 : 24;
    size_t cap = (read_mode & CdlModeSize1) ? CD_SECTOR_MODE2 : CD_SECTOR_DATA;
    if (bytes == 0 || bytes > cap) bytes = cap;
    memcpy(madr, sector_buf + off, bytes);
    pending_read_sectors--;
    return 1;
}

/* ---- STR streaming ring (T24) ----
 *
 * PS1 STR streaming: CD reads raw sectors into a ring buffer.
 * StCdInterrupt (called from the CdReady callback) pushes the
 * current sector_buf into the ring. StGetNext returns the next
 * unconsumed sector. StFreeRing releases a consumed sector.
 *
 * Ring layout: each slot is 2048 / 4 = 512 u32 words. The ring
 * has ring_size slots (typically 32). Sony's convention: slot 0
 * holds a status word, slot 1+ are data. We simplify: just track
 * read/write indices into the ring. */

#define STR_SECTOR_WORDS (2048 / 4)
static u32 *str_ring = NULL;
static u32  str_ring_size = 0;
static u32  str_ring_write = 0;
static u32  str_ring_read  = 0;
static int  str_streaming = 0;
static u32  str_start_frame = 0;
static u32  str_end_frame = 0;
static u32  str_mode = 0;

void StSetRing(u32 *ring_addr, u32 ring_size) {
    str_ring = (u32 *)hal_cd_fix_ptr(ring_addr);
    str_ring_size = ring_size;
    str_ring_write = 0;
    str_ring_read = 0;
}

void StUnSetRing(void) {
    str_ring = NULL;
    str_ring_size = 0;
    str_streaming = 0;
}

u32 StFreeRing(u32 *base) {
    (void)base;
    if (str_ring_read < str_ring_write) {
        str_ring_read++;
    }
    return 0;
}

u32 StGetNext(u32 **addr, u32 **header) {
    if (str_ring_read >= str_ring_write) {
        if (addr) *addr = NULL;
        if (header) *header = NULL;
        return 1; /* ring empty */
    }

    u32 slot = str_ring_read % str_ring_size;
    u32 *sector_data = str_ring + slot * STR_SECTOR_WORDS;

    if (addr) *addr = sector_data;
    /* The STR header starts at the beginning of the data area
     * (after the 8-byte subheader the game strips out via CdGetSector
     * in 2048-byte mode: the StHEADER is at offset 0 of the data). */
    if (header) *header = sector_data;

    return 0;
}

void StRingStatus(s16 *free_sectors, s16 *over_sectors) {
    u32 used = str_ring_write - str_ring_read;
    if (free_sectors) *free_sectors = (s16)(str_ring_size - used);
    if (over_sectors) *over_sectors = 0;
}

void StCdInterrupt(void) {
    if (!str_ring || !str_streaming) return;

    u32 used = str_ring_write - str_ring_read;
    if (used >= str_ring_size) return; /* ring full, drop sector */

    /* Copy the current sector_buf (data portion) into the ring. */
    u32 slot = str_ring_write % str_ring_size;
    u32 *dst = str_ring + slot * STR_SECTOR_WORDS;

    /* sector_buf is 2352 bytes raw; data at offset 24 (Mode 2 Form 1). */
    memcpy(dst, sector_buf + 24, 2048);
    str_ring_write++;
}

int StGetBackloc(CdlLOC *loc) {
    if (str_ring_read >= str_ring_write) {
        if (loc) memset(loc, 0, sizeof(*loc));
        return -1;
    }

    u32 slot = (str_ring_write > 0) ? (str_ring_write - 1) % str_ring_size : 0;
    u32 *sector_data = str_ring + slot * STR_SECTOR_WORDS;
    StHEADER *hdr = (StHEADER *)sector_data;

    if (loc) *loc = hdr->loc;
    return (int)hdr->frameCount;
}

void StSetStream(u32 mode, u32 start_frame, u32 end_frame,
                 void (*func1)(), void (*func2)()) {
    (void)func1; (void)func2;
    str_mode = mode;
    str_start_frame = start_frame;
    str_end_frame = end_frame;
    str_streaming = 1;
}
