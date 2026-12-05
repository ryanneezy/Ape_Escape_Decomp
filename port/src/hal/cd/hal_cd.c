/* hal_cd.c: Psy-Q libcd HAL implementation over CUE/BIN images (T15).
 *
 * Implements the Cd* calls the game uses. All reads complete instantly
 * (ae.qol.instant_loads = true, the default). */
#include "hal_cd.h"
#include "cd_image.h"
#include "iso9660.h"

#include "native/psx_mem.h"
#include "hal_callbacks.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Pull in game types for CdlLOC, CdlFILE, CdlCB, the command constants. */
#include "ctx.h"
#include "libcd.h"

/* ---- State ---- */

static CdImage *disc;
static uint32_t seek_lba;       /* current seek position (absolute LBA) */
static uint32_t read_lba;       /* next sector to read */
static int      read_mode;      /* CdlMode* bits */
static uint8_t  last_result[8]; /* last CdControl result */
static uint8_t  last_status;
static int      last_com;
static uint8_t  sector_buf[CD_SECTOR_RAW]; /* one-sector buffer for CdGetSector */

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
        read_lba = seek_lba;
        last_status |= CdlStatRead;
        break;
    case CdlPause:
        last_status &= ~(CdlStatRead | CdlStatPlay);
        break;
    case CdlStop:
        last_status = 0;
        break;
    case CdlMute:
    case CdlDemute:
    case CdlSetfilter:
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
    read_mode = mode;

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

int CdGetSector(void *madr, int size) {
    /* On hardware, CdGetSector copies `size` words from the CD buffer to memory.
     * In our instant-read model the data was already copied by CdRead, but some
     * code paths use CdGetSector with the ready callback. Copy from sector_buf. */
    if (!disc) return 0;

    if (cd_image_read_sector_raw(disc, read_lba > 0 ? read_lba - 1 : 0, sector_buf) != 0)
        return 0;

    /* size is in words (u32), data starts at offset 12 (past sync) */
    size_t bytes = (size_t)size * 4;
    if (bytes > CD_SECTOR_MODE2) bytes = CD_SECTOR_MODE2;
    memcpy(madr, sector_buf + 12, bytes);
    return 1;
}

/* STR streaming stubs — not needed for boot but the game's init calls StSetRing. */
void StSetRing(u32 *ring_addr, u32 ring_size) {
    (void)ring_addr; (void)ring_size;
}

void StUnSetRing(void) {}

u32 StFreeRing(u32 *base) {
    (void)base;
    return 0;
}

u32 StGetNext(u32 **addr, u32 **header) {
    if (addr) *addr = NULL;
    if (header) *header = NULL;
    return 0;
}

void StRingStatus(s16 *free_sectors, s16 *over_sectors) {
    if (free_sectors) *free_sectors = 0;
    if (over_sectors) *over_sectors = 0;
}

void StCdInterrupt(void) {}

int StGetBackloc(CdlLOC *loc) {
    if (loc) memset(loc, 0, sizeof(*loc));
    return 0;
}

void StSetStream(u32 mode, u32 start_frame, u32 end_frame,
                 void (*func1)(), void (*func2)()) {
    (void)mode; (void)start_frame; (void)end_frame;
    (void)func1; (void)func2;
}
