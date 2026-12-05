/* state_trace.c: per-tick state tracer matching redux_trace.lua's JSONL schema.
 *
 * On native, C struct layouts differ from PS1 (64-bit pointers shift field
 * offsets). Fields are read through C symbol access, not PS1 addresses.
 * Arena addresses are used only for the FNV-1a RAM hashes. */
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
extern uint16_t D_800EC2FE_playerState;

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
static int tick;
static uint64_t max_ticks;
static int done;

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
    out = fopen(out_path, "w");
    if (!out) {
        fprintf(stderr, "state_trace: cannot open %s for writing\n", out_path);
        return;
    }
}

void trace_on_vblank(uint64_t vblank) {
    (void)vblank;
}

void trace_on_tick(uint64_t tick_num, uint64_t vblank) {
    if (!out) return;
    tick++;
    record((uint64_t)tick, vblank);
    if (max_ticks > 0 && (uint64_t)tick >= max_ticks) done = 1;
}

int trace_done(void) { return done; }

void trace_close(void) {
    if (out) { fclose(out); out = NULL; }
}
