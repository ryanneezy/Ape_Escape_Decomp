/* mcard.c: PS1 memory card emulation over .mcr images (T42).
 *
 * .mcr format: 128 KB = 1024 frames of 128 bytes.
 *   Frame 0:     header ("MC", then 0x00 * 125, then 0x0E checksum)
 *   Frames 1-15: directory entries (one per file slot)
 *   Frame 16:    broken sector list (unused, zeroed)
 *   Frames 17-35: broken sector replacement data (unused, zeroed)
 *   Frame 36-62: unused
 *   Frame 63:    write test frame
 *   Frames 64-1023: data blocks (15 blocks of 64 frames each)
 *
 * Directory entry (128 bytes):
 *   [0x00-0x03] block state: 0x51=in use (first), 0x52=mid, 0x53=last,
 *               0xA0=free, 0xA1=free (freshly deleted), 0xFF=unusable
 *   [0x04-0x07] file size in bytes
 *   [0x08-0x09] next block (0xFFFF = last)
 *   [0x0A-0x14] filename (ASCII, null-terminated, 20 chars max)
 *   [0x15-0x7E] padding
 *   [0x7F]      XOR checksum of bytes 0x00-0x7E
 *
 * Data blocks start at frame 64. Block N = frames 64 + N*64.
 * File block N (from dir entry) is data block (dir_slot_index * 1 + 0).
 *
 * Actually: in the .mcr format, the directory entry at frame (1+slot)
 * describes block slot which starts at frame (1+slot)*64 = data offset.
 * Block 0 = frames 64-127, block 1 = frames 128-191, etc.
 */
#include "mcard.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* libmcrd constants, duplicated to avoid pulling game headers. */
#define McFuncExist    1
#define McFuncAccept   2
#define McFuncReadFile 3
#define McFuncWriteFile 4

#define McErrNone          0
#define McErrCardNotExist  1
#define McErrNewCard       3
#define McErrNotFormat     4
#define McErrFileNotExist  5
#define McErrAlreadyExist  6
#define McErrBlockFull     7

typedef void (*MemCB_t)(int cmds, int rslt);

/* ---- State ---- */
static char g_dir[512];
static uint8_t g_card[MCARD_SIZE];
static int g_card_loaded;
static int g_card_started;
static MemCB_t g_callback;
static int g_last_cmd;
static int g_last_result;
static int g_pending;    /* 1 if an async op completed and callback not yet fired */

/* ---- .mcr file I/O ---- */

static void mcard_path(char *out, size_t sz) {
    snprintf(out, sz, "%s/card1.mcr", g_dir);
}

static uint8_t dir_checksum(const uint8_t *entry) {
    uint8_t xor = 0;
    for (int i = 0; i < 127; i++) xor ^= entry[i];
    return xor;
}

static void format_card(void) {
    memset(g_card, 0, MCARD_SIZE);
    /* Header frame: "MC" */
    g_card[0] = 'M';
    g_card[1] = 'C';
    g_card[127] = 0x0E; /* standard header checksum */

    /* Directory entries: all free */
    for (int i = 0; i < MCARD_MAX_FILES; i++) {
        uint8_t *entry = &g_card[(1 + i) * MCARD_FRAME_SIZE];
        entry[0] = 0xA0; /* free */
        entry[1] = 0x00;
        entry[2] = 0x00;
        entry[3] = 0x00;
        entry[8] = 0xFF;
        entry[9] = 0xFF;
        entry[127] = dir_checksum(entry);
    }
}

static int load_card(void) {
    char path[600];
    mcard_path(path, sizeof(path));
    FILE *fp = fopen(path, "rb");
    if (!fp) return -1;
    size_t n = fread(g_card, 1, MCARD_SIZE, fp);
    fclose(fp);
    if (n != MCARD_SIZE) return -1;
    return 0;
}

static int save_card(void) {
    char path[600];
    mcard_path(path, sizeof(path));
    FILE *fp = fopen(path, "wb");
    if (!fp) return -1;
    fwrite(g_card, 1, MCARD_SIZE, fp);
    fclose(fp);
    return 0;
}

static void complete_op(int cmd, int result) {
    g_last_cmd = cmd;
    g_last_result = result;
    g_pending = 1;
    if (g_callback) {
        g_pending = 0;
        g_callback(cmd, result);
    }
}

/* ---- Directory operations ---- */

static int find_file(const char *name) {
    for (int i = 0; i < MCARD_MAX_FILES; i++) {
        uint8_t *entry = &g_card[(1 + i) * MCARD_FRAME_SIZE];
        uint8_t state = entry[0];
        if (state != 0x51) continue; /* only first-link entries */
        if (strncmp((char *)&entry[0x0A], name, MCARD_FNAME_LEN) == 0)
            return i;
    }
    return -1;
}

static int find_free_slots(int count) {
    int found = 0;
    for (int i = 0; i < MCARD_MAX_FILES && found < count; i++) {
        uint8_t state = g_card[(1 + i) * MCARD_FRAME_SIZE];
        if (state == 0xA0 || state == 0xA1) found++;
    }
    return found >= count;
}

static int allocate_file(const char *name, int blocks) {
    if (blocks < 1 || blocks > MCARD_MAX_FILES) return -1;

    int slots[15];
    int found = 0;
    for (int i = 0; i < MCARD_MAX_FILES && found < blocks; i++) {
        uint8_t state = g_card[(1 + i) * MCARD_FRAME_SIZE];
        if (state == 0xA0 || state == 0xA1)
            slots[found++] = i;
    }
    if (found < blocks) return -1;

    /* Fill directory entries. */
    for (int j = 0; j < blocks; j++) {
        uint8_t *entry = &g_card[(1 + slots[j]) * MCARD_FRAME_SIZE];
        memset(entry, 0, MCARD_FRAME_SIZE);

        if (j == 0) {
            entry[0] = 0x51; /* first link */
            uint32_t sz = (uint32_t)(blocks * MCARD_BLOCK_SIZE);
            entry[4] = (uint8_t)(sz & 0xFF);
            entry[5] = (uint8_t)((sz >> 8) & 0xFF);
            entry[6] = (uint8_t)((sz >> 16) & 0xFF);
            entry[7] = (uint8_t)((sz >> 24) & 0xFF);
            strncpy((char *)&entry[0x0A], name, MCARD_FNAME_LEN);
        } else if (j < blocks - 1) {
            entry[0] = 0x52; /* middle link */
        } else {
            entry[0] = 0x53; /* last link */
        }

        if (j < blocks - 1) {
            entry[8] = (uint8_t)(slots[j + 1] & 0xFF);
            entry[9] = (uint8_t)((slots[j + 1] >> 8) & 0xFF);
        } else {
            entry[8] = 0xFF;
            entry[9] = 0xFF;
        }
        entry[127] = dir_checksum(entry);
    }

    return slots[0];
}

/* Get the data offset for a directory slot. */
static int slot_data_offset(int slot) {
    return (1 + slot) * MCARD_BLOCK_SIZE;
}

/* Follow the chain from the first slot, collecting all data offsets. */
static int chain_offsets(int first_slot, int *offsets, int max) {
    int count = 0;
    int slot = first_slot;
    while (slot >= 0 && slot < MCARD_MAX_FILES && count < max) {
        offsets[count++] = slot_data_offset(slot);
        uint8_t *entry = &g_card[(1 + slot) * MCARD_FRAME_SIZE];
        int next = entry[8] | (entry[9] << 8);
        if (next == 0xFFFF) break;
        slot = next;
    }
    return count;
}

/* ---- Public API (called from psyq_stubs.cpp) ---- */

void mcard_set_dir(const char *dir) {
    strncpy(g_dir, dir, sizeof(g_dir) - 1);
    g_dir[sizeof(g_dir) - 1] = '\0';
}

int mcard_init(void) {
    g_callback = NULL;
    g_last_cmd = 0;
    g_last_result = 0;
    g_pending = 0;

    if (load_card() != 0) {
        format_card();
        save_card();
        g_card_loaded = 1;
        return 0;
    }
    g_card_loaded = 1;
    return 0;
}

void mcard_shutdown(void) {
    if (g_card_loaded) save_card();
    g_card_loaded = 0;
    g_card_started = 0;
}

/* ---- libmcrd implementations ---- */

void mcard_MemCardInit(int val) {
    (void)val;
    if (!g_card_loaded) mcard_init();
}

void mcard_MemCardStart(void) {
    g_card_started = 1;
}

void mcard_MemCardStop(void) {
    g_card_started = 0;
}

void mcard_MemCardEnd(void) {
    g_card_started = 0;
}

int mcard_MemCardExist(int chan) {
    (void)chan;
    if (!g_card_loaded) {
        complete_op(McFuncExist, McErrCardNotExist);
        return McErrCardNotExist;
    }
    /* Check if card is formatted (header = "MC"). */
    if (g_card[0] != 'M' || g_card[1] != 'C') {
        complete_op(McFuncExist, McErrNotFormat);
        return McErrNotFormat;
    }
    complete_op(McFuncExist, McErrNone);
    return McErrNone;
}

int mcard_MemCardAccept(int chan) {
    (void)chan;
    if (!g_card_loaded) {
        complete_op(McFuncAccept, McErrCardNotExist);
        return McErrCardNotExist;
    }
    if (g_card[0] != 'M' || g_card[1] != 'C') {
        complete_op(McFuncAccept, McErrNotFormat);
        return McErrNotFormat;
    }
    complete_op(McFuncAccept, McErrNewCard);
    return McErrNewCard;
}

void mcard_MemCardClose(void) {
    /* Flush to disk. */
    if (g_card_loaded) save_card();
}

int mcard_MemCardReadFile(int chan, const char *file, void *adrs, int ofs, int bytes) {
    (void)chan;
    int slot = find_file(file);
    if (slot < 0) {
        complete_op(McFuncReadFile, McErrFileNotExist);
        return McErrFileNotExist;
    }

    int offsets[15];
    int nblocks = chain_offsets(slot, offsets, 15);

    uint8_t *dst = (uint8_t *)adrs;
    int remaining = bytes;
    int skip = ofs;

    for (int i = 0; i < nblocks && remaining > 0; i++) {
        int block_start = offsets[i];
        int block_avail = MCARD_BLOCK_SIZE;

        if (skip >= block_avail) {
            skip -= block_avail;
            continue;
        }

        int src_off = block_start + skip;
        int to_copy = block_avail - skip;
        if (to_copy > remaining) to_copy = remaining;

        memcpy(dst, &g_card[src_off], to_copy);
        dst += to_copy;
        remaining -= to_copy;
        skip = 0;
    }

    complete_op(McFuncReadFile, McErrNone);
    return McErrNone;
}

int mcard_MemCardWriteFile(int chan, const char *file, const void *adrs, int ofs, int bytes) {
    (void)chan;
    int slot = find_file(file);
    if (slot < 0) {
        complete_op(McFuncWriteFile, McErrFileNotExist);
        return McErrFileNotExist;
    }

    int offsets[15];
    int nblocks = chain_offsets(slot, offsets, 15);

    const uint8_t *src = (const uint8_t *)adrs;
    int remaining = bytes;
    int skip = ofs;

    for (int i = 0; i < nblocks && remaining > 0; i++) {
        int block_start = offsets[i];
        int block_avail = MCARD_BLOCK_SIZE;

        if (skip >= block_avail) {
            skip -= block_avail;
            continue;
        }

        int dst_off = block_start + skip;
        int to_copy = block_avail - skip;
        if (to_copy > remaining) to_copy = remaining;

        memcpy(&g_card[dst_off], src, to_copy);
        src += to_copy;
        remaining -= to_copy;
        skip = 0;
    }

    save_card();
    complete_op(McFuncWriteFile, McErrNone);
    return McErrNone;
}

int mcard_MemCardCreateFile(int chan, const char *file, int blocks) {
    (void)chan;
    if (!g_card_loaded) return McErrCardNotExist;

    if (find_file(file) >= 0) return McErrAlreadyExist;
    if (!find_free_slots(blocks)) return McErrBlockFull;

    int slot = allocate_file(file, blocks);
    if (slot < 0) return McErrBlockFull;

    /* Zero the data area. */
    int offsets[15];
    int n = chain_offsets(slot, offsets, 15);
    for (int i = 0; i < n; i++) {
        memset(&g_card[offsets[i]], 0, MCARD_BLOCK_SIZE);
    }

    save_card();
    return McErrNone;
}

int mcard_MemCardFormat(int chan) {
    (void)chan;
    format_card();
    save_card();
    return McErrNone;
}

int mcard_MemCardSync(int mode, int *cmds, int *rslt) {
    /* mode 0: blocking wait (always done since we're synchronous).
     * mode 1: poll, return -1 if busy, 0 if done.
     * Either way, fill cmds/rslt from last op. */
    if (cmds) *cmds = g_last_cmd;
    if (rslt) *rslt = g_last_result;

    if (g_pending && g_callback) {
        g_pending = 0;
        g_callback(g_last_cmd, g_last_result);
    }

    return 0; /* done */
}

MemCB_t mcard_MemCardCallback(MemCB_t func) {
    MemCB_t prev = g_callback;
    g_callback = func;
    return prev;
}
