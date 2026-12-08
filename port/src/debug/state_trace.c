/* state_trace.c: per-tick state tracer matching redux_trace.lua's JSONL schema.
 *
 * On native, C struct layouts differ from PS1 (64-bit pointers shift field
 * offsets). Fields are read through C symbol access, not PS1 addresses.
 * Arena addresses are used only for the FNV-1a RAM hashes.
 *
 * Tick detection mirrors the Redux Lua:
 *   - Method 1: flip-pending transition (1 -> 0) in D_800B9880_vsyncFlip
 *   - Method 2: fallback every 2 vblanks when the vsync callback is inactive
 * This gives the same tick boundaries as Redux, not one-per-rt_vsync. */
#include "state_trace.h"
#include "native/psx_mem.h"

#include <stdio.h>
#include <string.h>
#include <inttypes.h>

/* Game symbols for field reads.  Include the game's headers for struct defs. */
#include "ctx.h"
#include "game.h"
#include "player.h"

extern Game D_800EC410_game;
extern Player D_800EC2A0_player;

/* Access to D_800B9880_vsyncFlip's first two u16 fields (vsyncCount, pending).
 * The full FlipQueue typedef is local to game.c; we only need the leading 4
 * bytes which have the same layout on PS1 and native.  We read them through a
 * byte pointer cast, so the extern type doesn't matter. */
extern uint8_t D_800B9880_vsyncFlip[];
static inline uint16_t flip_vsync_count(void) { uint16_t v; memcpy(&v, &D_800B9880_vsyncFlip[0], 2); return v; }
static inline uint16_t flip_pending(void)     { uint16_t v; memcpy(&v, &D_800B9880_vsyncFlip[2], 2); return v; }

/* ---- trace field table (matches trace_fields.json) ---- */

typedef struct {
    const char *name;
    int64_t (*read)(void);
} NativeField;

static int64_t f_gameMode(void)     { return (uint16_t)D_800EC410_game.gameMode; }
static int64_t f_stage(void)        { return (uint16_t)D_800EC410_game.stage; }
static int64_t f_room(void)         { return (uint16_t)D_800EC410_game.room; }
static int64_t f_lives(void)        { return (uint16_t)D_800EC410_game.lives; }
static int64_t f_stageClock(void)   { return (int32_t)D_800EC410_game.stageClock; }
static int64_t f_freezeFlags(void)  { return (int32_t)D_800EC410_game.freezeFlags; }
static int64_t f_playerMode(void)   { return (uint16_t)D_800EC410_game.playerMode; }
static int64_t f_posX(void)         { return (int32_t)D_800EC2A0_player.posX; }
static int64_t f_posY(void)         { return (int32_t)D_800EC2A0_player.posY; }
static int64_t f_posZ(void)         { return (int32_t)D_800EC2A0_player.posZ; }
static int64_t f_playerState(void)  { return D_800EC2FE_playerState; }

static const NativeField native_fields[] = {
    { "game.gameMode",    f_gameMode },
    { "game.stage",       f_stage },
    { "game.room",        f_room },
    { "game.lives",       f_lives },
    { "game.stageClock",  f_stageClock },
    { "game.freezeFlags", f_freezeFlags },
    { "game.playerMode",  f_playerMode },
    { "player.posX",      f_posX },
    { "player.posY",      f_posY },
    { "player.posZ",      f_posZ },
    { "player.state",     f_playerState },
};
#define N_FIELDS (sizeof(native_fields) / sizeof(native_fields[0]))

/* ---- hash ranges (from trace_fields.json, over arena memory) ---- */

typedef struct {
    const char *name;
    uint32_t from;
    uint32_t to;
} TraceHash;

static const TraceHash hash_ranges[] = {
    { "main_bss_data", 0x800A5000, 0x80100000 },
    { "overlay_slot",  0x80136000, 0x80180000 },
};
#define N_HASHES (sizeof(hash_ranges) / sizeof(hash_ranges[0]))

static FILE *out;
static uint64_t trace_tick;
static uint64_t max_ticks;
static int done;

/* Flip-pending tick detection state (mirrors redux_trace.lua).
 * Native skips the PSX boot sequence (starts at Game_Main, not the EXE
 * entry point), so the vsync callback is active from the first vblank.
 * On PSX the callback isn't installed until ~628 vblanks in, so the Lua
 * falls back to ticking every 2 vblanks during boot.  We replicate that
 * by staying in fallback mode until pending has been observed non-zero,
 * which means the game has started using the flip queue (gameplay). */
static uint16_t last_pending;
static uint16_t last_flip_count;
static int      fallback_accum;
static int      flip_ever_queued;  /* set once pending is seen != 0 */

/* ---- FNV-1a over 32-bit words (must match redux_trace.lua) ---- */

static uint32_t fnv_words(uint32_t from, uint32_t to) {
    uint32_t h = 0x811C9DC5u;
    const uint32_t *p = (const uint32_t *)psx_to_host(from);
    uint32_t count = (to - from) / 4;
    for (uint32_t i = 0; i < count; i++) {
        h ^= p[i];
        h *= 0x01000193u;
    }
    return h;
}

/* ---- record emission ---- */

static void record(uint64_t tick_num, uint64_t vblank) {
    fprintf(out, "{\"tick\":%" PRIu64 ",\"vblank\":%" PRIu64 ",\"f\":{", tick_num, vblank);
    for (int i = 0; i < (int)N_FIELDS; i++) {
        if (i > 0) fputc(',', out);
        fprintf(out, "\"%s\":%" PRId64, native_fields[i].name, native_fields[i].read());
    }
    fputs("},\"h\":{", out);
    for (int i = 0; i < (int)N_HASHES; i++) {
        if (i > 0) fputc(',', out);
        fprintf(out, "\"%s\":\"%08x\"", hash_ranges[i].name,
                fnv_words(hash_ranges[i].from, hash_ranges[i].to));
    }
    fputs("}}\n", out);
    fflush(out);
}

/* ---- public API ---- */

void trace_init(const char *out_path, const char *spec_path, uint64_t max) {
    (void)spec_path;
    if (!out_path) return;
    max_ticks = max;
    trace_tick = 0;
    last_pending = 0;
    last_flip_count = 0;
    fallback_accum = 0;
    flip_ever_queued = 0;
    out = fopen(out_path, "w");
    if (!out) {
        fprintf(stderr, "state_trace: cannot open %s for writing\n", out_path);
        return;
    }
}

/* Called after each vblank callback has run (game thread blocked).
 * Mirrors the Redux Lua tick detection exactly:
 *   method 1: flip-pending transition (non-zero -> 0) when vsync callback active
 *   method 2: fallback every 2 vblanks when vsync callback inactive */
void trace_on_vblank(uint64_t vblank) {
    if (!out || done) return;

    uint16_t pending    = flip_pending();
    uint16_t flip_count = flip_vsync_count();

    if (pending != 0)
        flip_ever_queued = 1;

    if (flip_ever_queued) {
        /* Gameplay / loading: match Redux method 1 (pending transition). */
        if (last_pending != 0 && pending == 0) {
            trace_tick++;
            record(trace_tick, vblank);
            if (max_ticks > 0 && trace_tick >= max_ticks) done = 1;
        }
        fallback_accum = 0;
    } else {
        /* Boot: callback may be active but no flips queued yet.
         * On Redux, the callback isn't installed during boot so the Lua
         * falls back to ticking every 2 vblanks. We do the same. */
        fallback_accum++;
        if (fallback_accum >= 2) {
            fallback_accum = 0;
            trace_tick++;
            record(trace_tick, vblank);
            if (max_ticks > 0 && trace_tick >= max_ticks) done = 1;
        }
    }

    last_pending    = pending;
    last_flip_count = flip_count;
}

/* Called by the game thread's tick callback.  With flip-based tick detection,
 * we no longer use this as the primary record trigger — trace_on_vblank
 * handles it.  Kept as a no-op so the callback interface stays stable. */
void trace_on_tick(uint64_t tick_num, uint64_t vblank) {
    (void)tick_num;
    (void)vblank;
}

int trace_done(void) { return done; }

void trace_close(void) {
    if (out) { fclose(out); out = NULL; }
}
