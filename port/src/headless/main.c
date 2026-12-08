/* ape_headless: headless game runner for testing and CI.
 * Boots the game from a disc image with no window and no audio. */
#include "native/psx_mem.h"
#include "native/gamethread.h"
#include "native/port_settings.h"
#include "exe_loader.h"
#include "hal_callbacks.h"
#include "hal_cd.h"
#include "overlay_mgr.h"
#include "state_trace.h"
#include "spu.h"
#include "xa_stream.h"
#include "mdec.h"
#include "input.h"
#include "mcard.h"
#include "native/perf_signpost.h"
#include "bench.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <signal.h>
#include <execinfo.h>

/* From generated dispatch.cpp */
extern void dispatch_set_overlay(int id);

/* The game's entry point. */
extern void Game_Main_8005BDE0(void);

/* Psy-Q CD functions (implemented in hal_cd.c) */
typedef struct { uint8_t minute; uint8_t second; uint8_t sector; uint8_t pad; } CdlLOC_h;
typedef struct { CdlLOC_h pos; uint32_t size; char name[16]; } CdlFILE_h;
extern void *CdSearchFile(void *fp, const char *name);
extern int CdPosToInt(void *p);
extern void CdIntToPos(int i, void *p);
extern int CdControl(uint8_t com, uint8_t *param, uint8_t *result);
extern int CdRead(int sectors, void *buf, int mode);
extern int CdReadSync(int mode, uint8_t *result);

static void crash_handler(int sig, siginfo_t *si, void *ctx) {
    void *frames[32];
    int n = backtrace(frames, 32);
    fprintf(stderr, "\nSIGNAL %d — fault addr=%p — backtrace:\n", sig,
            si ? si->si_addr : NULL);
    backtrace_symbols_fd(frames, n, 2);
    _exit(128 + sig);
}

static struct {
    const char *disc_path;
    const char *trace_path;
    uint64_t ticks;
    int print_mode;
    int vanilla;
} opts;

static void usage(const char *argv0) {
    fprintf(stderr,
        "Usage: %s --disc <path.cue> [options]\n"
        "  --disc PATH     Path to .cue file (required)\n"
        "  --ticks N       Run for N game ticks then exit (default: unlimited)\n"
        "  --trace PATH    Write per-tick state trace (JSONL) to PATH\n"
        "  --print-mode    Print game mode transitions\n"
        "  --vanilla       Vanilla mode (no QoL changes)\n",
        argv0);
    exit(1);
}

static void parse_args(int argc, char **argv) {
    static struct option long_opts[] = {
        { "disc",       required_argument, NULL, 'd' },
        { "ticks",      required_argument, NULL, 't' },
        { "trace",      required_argument, NULL, 'T' },
        { "print-mode", no_argument,       NULL, 'p' },
        { "vanilla",    no_argument,       NULL, 'v' },
        { "help",       no_argument,       NULL, 'h' },
        { NULL, 0, NULL, 0 }
    };

    int c;
    while ((c = getopt_long(argc, argv, "d:t:T:pvh", long_opts, NULL)) != -1) {
        switch (c) {
        case 'd': opts.disc_path = optarg; break;
        case 't': opts.ticks = (uint64_t)atoll(optarg); break;
        case 'T': opts.trace_path = optarg; break;
        case 'p': opts.print_mode = 1; break;
        case 'v': opts.vanilla = 1; break;
        default:  usage(argv[0]); break;
        }
    }

    if (!opts.disc_path) {
        fprintf(stderr, "error: --disc is required\n");
        usage(argv[0]);
    }
}

static int exe_load_from_disc(void) {
    CdlFILE_h cdfile;
    memset(&cdfile, 0, sizeof(cdfile));

    if (!CdSearchFile(&cdfile, "\\SCES_015.64;1")) {
        fprintf(stderr, "exe_loader: SCES_015.64 not found on disc\n");
        return -1;
    }

    size_t size = cdfile.size;
    void *buf = malloc(size);
    if (!buf) return -1;

    int lba = CdPosToInt(&cdfile.pos);
    CdlLOC_h loc;
    CdIntToPos(lba, &loc);

    uint8_t result[8];
    CdControl(0x02, (uint8_t *)&loc, result); /* CdlSetloc */

    int sectors = (int)((size + 2047) / 2048);
    CdRead(sectors, buf, 0x80);
    CdReadSync(0, NULL);

    psx_addr_t pc, gp;
    int ret = exe_load_mem(buf, size, &pc, &gp);
    free(buf);

    if (ret == 0) {
        printf("exe_loader: loaded SCES_015.64 (pc=0x%08X, gp=0x%08X, %zu bytes)\n",
               (unsigned)pc, (unsigned)gp, size);
    }

    return ret;
}

static void game_entry(void *arg) {
    (void)arg;
    Game_Main_8005BDE0();
}

static uint64_t vbl_counter;

extern void hal_pad_write_vpad(void);

static void vblank_callback(void) {
    bench_frame_begin();
    hal_clock_tick();
    hal_cd_pump();
    input_poll();
    hal_pad_write_vpad();
    spu_tick();
    hal_fire_vsync();
    vbl_counter++;
    trace_on_vblank(vbl_counter);
    bench_frame_end();
}

static void tick_callback(uint64_t tick_num, uint64_t vblank) {
    trace_on_tick(tick_num, vblank);
}

int main(int argc, char **argv) {
    {
        struct sigaction sa = {0};
        sa.sa_sigaction = crash_handler;
        sa.sa_flags = SA_SIGINFO;
        sigaction(SIGSEGV, &sa, NULL);
        sigaction(SIGBUS, &sa, NULL);
        sigaction(SIGABRT, &sa, NULL);
    }
    parse_args(argc, argv);

    printf("ape_headless: mounting %s\n", opts.disc_path);

    /* Mount the disc image */
    if (hal_cd_mount(opts.disc_path) != 0) {
        fprintf(stderr, "error: failed to mount disc image\n");
        return 1;
    }

    /* Initialise the arena */
    if (psx_arena_init() != 0) {
        fprintf(stderr, "error: failed to initialise PSX arena\n");
        return 1;
    }

    /* Load the EXE into the arena */
    if (exe_load_from_disc() != 0) {
        fprintf(stderr, "error: failed to load EXE from disc\n");
        return 1;
    }

    printf("ape_headless: EXE loaded, initialising subsystems\n");

    /* Initialise the HAL */
    hal_callbacks_init();
    overlay_mgr_init();
    input_init();
    mcard_set_dir(".");
    mcard_init();
    spu_init();
    xa_stream_init();
    mdec_init();
    perf_signpost_init();
    bench_init();
    ae_set_vanilla_mode(opts.vanilla);

    /* Initialise the state tracer (before the game thread starts) */
    if (opts.trace_path)
        trace_init(opts.trace_path, "tools/harness/trace/trace_fields.json", opts.ticks);

    /* Set up the game thread */
    rt_set_vblank_callback(vblank_callback);
    if (opts.trace_path)
        rt_set_tick_callback(tick_callback);
    rt_start(game_entry, NULL);

    printf("ape_headless: game thread started, running");
    if (opts.ticks > 0) printf(" for %llu ticks", (unsigned long long)opts.ticks);
    printf("\n");

    /* Run the game.  When tracing, run until the tracer has enough ticks
     * (trace_done uses the flip-based tick counter, not rt_vsync count).
     * Without tracing, run until the game-thread tick limit. */
    if (opts.trace_path && opts.ticks > 0) {
        while (!trace_done() && !rt_finished())
            rt_step_vblank();
    } else if (opts.ticks > 0) {
        rt_run_until_tick(opts.ticks);
    } else {
        while (!rt_finished()) {
            rt_step_vblank();
        }
    }

    printf("ape_headless: finished after %llu ticks, %llu vblanks\n",
           (unsigned long long)rt_tick_count(),
           (unsigned long long)rt_vblank_count());

    BenchReport br;
    bench_report(&br);
    if (br.frames > 0) {
        printf("ape_headless: bench — avg=%.2fms  p95=%.2fms  p99=%.2fms  max=%.2fms  frames=%u\n",
               br.avg_ms, br.p95_ms, br.p99_ms, br.max_ms, br.frames);
    }

    trace_close();
    rt_shutdown();
    hal_cd_unmount();

    return 0;
}
