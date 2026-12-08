/* GameViewController.m: MTKView + game thread integration (T22, T41).
 *
 * Runs the game on a background thread. Each vblank callback renders
 * via the Metal renderer. The MTKView display link drives presentation.
 *
 * Input is handled via GameController framework (input_gc): DualSense,
 * Xbox, MFi controllers and keyboard are all supported. */

#import "GameViewController.h"
#import <Metal/Metal.h>
#import <MetalKit/MetalKit.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <signal.h>
#include <execinfo.h>

/* C API from the port. */
#include "native/psx_mem.h"
#include "native/gamethread.h"
#include "native/port_settings.h"
#include "hal_callbacks.h"
#include "hal_cd.h"
#include "overlay_mgr.h"
#include "input.h"
#include "mcard.h"
#include "spu.h"
#include "xa_stream.h"
#include "audio_out.h"
#include "mdec.h"
#include "frame_pacer.h"
#include "interp_state.h"
#include "native/mach_time_ns.h"
#include "native/perf_signpost.h"
#include "metal_renderer.h"
#include "gpu_decode.h"
#include "gpu_types.h"
#include "vram.h"

/* From generated dispatch.cpp */
extern void dispatch_set_overlay(int id);
extern void Game_Main_8005BDE0(void);

/* CD functions. */
typedef struct { uint8_t minute; uint8_t second; uint8_t sector; uint8_t pad; } CdlLOC_h;
typedef struct { CdlLOC_h pos; uint32_t size; char name[16]; } CdlFILE_h;
extern void *CdSearchFile(void *fp, const char *name);
extern int CdPosToInt(void *p);
extern void CdIntToPos(int i, void *p);
extern int CdControl(uint8_t com, uint8_t *param, uint8_t *result);
extern int CdRead(int sectors, void *buf, int mode);
extern int CdReadSync(int mode, uint8_t *result);

/* From exe_loader. */
extern int exe_load_mem(const void *buf, size_t size, uint32_t *pc, uint32_t *gp);

/* Pad write. */
extern void hal_pad_write_vpad(void);

/* GameController integration (T41). */
#include "input_gc.h"

/* DrawOTag callback registration (psyq_stubs). */
extern void hal_set_drawotag_callback(void (*cb)(uint32_t *ot));
/* DrawEnv callback registration (psyq_stubs). */
extern void hal_set_drawenv_callback(void (*cb)(const void *env));
/* DrawEnv/DispEnv accessors (psyq_stubs). */
extern void hal_get_drawenv_clear(int *isbg, int *r, int *g, int *b,
                                  int *cx, int *cy, int *cw, int *ch);
extern void hal_get_dispenv_rect(int *dx, int *dy, int *dw, int *dh);

static void crash_handler(int sig) {
    void *bt[32];
    int n = backtrace(bt, 32);
    fprintf(stderr, "\n=== CRASH: signal %d ===\n", sig);
    backtrace_symbols_fd(bt, n, STDERR_FILENO);
    _exit(128 + sig);
}

__attribute__((constructor)) static void install_crash_handler(void) {
    signal(SIGSEGV, crash_handler);
    signal(SIGBUS, crash_handler);
    signal(SIGABRT, crash_handler);
}

static __weak GameViewController *s_activeVC = nil;
static GpuDrawEnv s_drawEnv;

static void mac_drawenv_callback(const void *env) {
    const uint8_t *p = (const uint8_t *)env;
    int16_t clip_x, clip_y, clip_w, clip_h;
    memcpy(&clip_x, p + 0, 2);
    memcpy(&clip_y, p + 2, 2);
    memcpy(&clip_w, p + 4, 2);
    memcpy(&clip_h, p + 6, 2);
    s_drawEnv.draw_x1 = clip_x;
    s_drawEnv.draw_y1 = clip_y;
    s_drawEnv.draw_x2 = clip_x + clip_w;
    s_drawEnv.draw_y2 = clip_y + clip_h;
    memcpy(&s_drawEnv.ofs_x, p + 8, 2);
    memcpy(&s_drawEnv.ofs_y, p + 10, 2);
    uint8_t isbg = p[24];
    s_drawEnv.clear = isbg;
    s_drawEnv.clear_r = p[25];
    s_drawEnv.clear_g = p[26];
    s_drawEnv.clear_b = p[27];
}

@interface GameViewController ()
- (void)vblankCallback;
@end

static void mac_game_entry(void *arg) {
    (void)arg;
    extern uintptr_t _tag24_base, _tag24_lo, _tag24_hi;
    extern char D_800EC410_game;
    extern char native_prim_buf;
    _tag24_base = (uintptr_t)&D_800EC410_game & ~(uintptr_t)0xFFFFFFFF;
    _tag24_lo = (uintptr_t)&D_800EC410_game;
    _tag24_hi = (uintptr_t)&native_prim_buf + 2 * 0x30000;
    Game_Main_8005BDE0();
}

static void mac_vblank_callback(void) {
    GameViewController *vc = s_activeVC;
    if (vc) [vc vblankCallback];
}

static void mac_gpu_cmd_cb(const GpuCmd *cmd, void *user) {
    MetalRenderer *r = (MetalRenderer *)user;
    metal_renderer_submit(r, cmd, &s_drawEnv);
}

static MetalRenderer *s_renderer = NULL;

static void mac_drawotag_callback(uint32_t *ot) {
    if (!s_renderer) return;

    /* If isbg is set, synthesize a FILL to clear the draw area before drawing. */
    {
        int isbg = 0, cr = 0, cg = 0, cb = 0, cx = 0, cy = 0, cw = 0, ch = 0;
        hal_get_drawenv_clear(&isbg, &cr, &cg, &cb, &cx, &cy, &cw, &ch);
        if (isbg && s_renderer) {
            GpuCmd fill = {0};
            fill.kind = GPU_CMD_FILL;
            fill.v[0].r = cr;
            fill.v[0].g = cg;
            fill.v[0].b = cb;
            fill.v[0].x = cx;
            fill.v[0].y = cy;
            fill.rect_w = cw;
            fill.rect_h = ch;
            metal_renderer_submit(s_renderer, &fill, &s_drawEnv);
        }

    }
    gpu_walk_ot(ot, &s_drawEnv, mac_gpu_cmd_cb, s_renderer);
}

static void mac_rumble_cb(const InputRumble *rumble, void *user) {
    (void)user;
    gc_input_set_rumble(rumble->small_motor, rumble->big_motor);
}

@implementation GameViewController {
    MTKView *_mtkView;
    id<MTLDevice> _device;
    id<MTLCommandQueue> _queue;
    MetalRenderer *_renderer;
    BOOL _gameRunning;
    NSTimer *_drawTimer;
}

- (void)loadView {
    _device = MTLCreateSystemDefaultDevice();
    _mtkView = [[MTKView alloc] initWithFrame:NSMakeRect(0, 0, 640, 512) device:_device];
    _mtkView.delegate = self;
    _mtkView.preferredFramesPerSecond = 50; /* PAL */
    _mtkView.colorPixelFormat = MTLPixelFormatBGRA8Unorm;
    _mtkView.paused = YES;
    _mtkView.enableSetNeedsDisplay = NO;
    self.view = _mtkView;

    _queue = [_device newCommandQueue];

    _drawTimer = [NSTimer scheduledTimerWithTimeInterval:1.0/50.0
                                                 target:self
                                               selector:@selector(timerDraw:)
                                               userInfo:nil
                                                repeats:YES];
}

- (void)timerDraw:(NSTimer *)timer {
    [self drawInMTKView:_mtkView];
}

- (void)loadDiscAtPath:(NSString *)path {
    if (_gameRunning) return;

    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        [self startGameWithDisc:path];
    });
}

- (void)startGameWithDisc:(NSString *)discPath {
    NSLog(@"ApeEscape: mounting %@", discPath);

    if (hal_cd_mount([discPath UTF8String]) != 0) {
        NSLog(@"ApeEscape: failed to mount disc");
        return;
    }

    if (psx_arena_init() != 0) {
        NSLog(@"ApeEscape: failed to init arena");
        return;
    }
    psx_arena_fixup_scratchpad_globals();

    /* Load EXE from disc. */
    CdlFILE_h cdfile;
    memset(&cdfile, 0, sizeof(cdfile));
    if (!CdSearchFile(&cdfile, "\\SCES_015.64;1")) {
        NSLog(@"ApeEscape: EXE not found on disc");
        return;
    }

    size_t size = cdfile.size;
    void *buf = malloc(size);
    if (!buf) return;

    int lba = CdPosToInt(&cdfile.pos);
    CdlLOC_h loc;
    CdIntToPos(lba, &loc);
    uint8_t result[8];
    CdControl(0x02, (uint8_t *)&loc, result);

    int sectors = (int)((size + 2047) / 2048);
    CdRead(sectors, buf, 0x80);
    CdReadSync(0, NULL);

    uint32_t pc, gp;
    if (exe_load_mem(buf, size, &pc, &gp) != 0) {
        NSLog(@"ApeEscape: failed to load EXE");
        free(buf);
        return;
    }
    free(buf);
    NSLog(@"ApeEscape: EXE loaded (pc=0x%08X)", pc);

    /* Init subsystems. */
    hal_callbacks_init();
    overlay_mgr_init();
    input_init();
    gc_input_init();
    input_set_rumble_cb(mac_rumble_cb, NULL);

    /* Memory card: use app support directory. */
    NSString *appSupport = [NSSearchPathForDirectoriesInDomains(
        NSApplicationSupportDirectory, NSUserDomainMask, YES) firstObject];
    NSString *mcardDir = [appSupport stringByAppendingPathComponent:@"ApeEscape"];
    [[NSFileManager defaultManager] createDirectoryAtPath:mcardDir
                              withIntermediateDirectories:YES attributes:nil error:nil];
    mcard_set_dir([mcardDir UTF8String]);
    mcard_init();

    spu_init();
    xa_stream_init();
    mdec_init();
    audio_out_start();
    ae_set_vanilla_mode(0);
    perf_signpost_init();
    frame_pacer_init(50);
    interp_state_init();

    /* Create Metal renderer and wire DrawOTag to feed it. */
    _renderer = metal_renderer_create(_device);
    if (_renderer) {
        metal_renderer_set_queue(_renderer, _queue);
        metal_renderer_upload_vram_full(_renderer);
        s_renderer = _renderer;
        memset(&s_drawEnv, 0, sizeof(s_drawEnv));
        hal_set_drawotag_callback(mac_drawotag_callback);
        hal_set_drawenv_callback(mac_drawenv_callback);
    }

    _gameRunning = YES;

    /* Store self in a global for the C callbacks. */
    s_activeVC = self;

    rt_set_vblank_callback(mac_vblank_callback);
    rt_start(mac_game_entry, NULL);

    NSLog(@"ApeEscape: game thread started");

    /* Run the frame pacer on a background queue so the main thread's
     * run loop stays free for the NSTimer that drives drawInMTKView. */
    __weak GameViewController *weakSelf = self;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE, 0), ^{
        while (!rt_finished()) {
            uint64_t now = mach_time_ns();
            FramePacerResult r = frame_pacer_advance(now);
            for (int i = 0; i < r.vblanks_to_step; i++) {
                interp_state_begin_tick();
                rt_step_vblank();
                interp_state_end_tick();
                if (rt_finished()) break;
            }
            interp_state_set_t(r.interp);
            if (r.vblanks_to_step == 0) {
                usleep(1000);
            }
        }

        NSLog(@"ApeEscape: game finished");
        dispatch_async(dispatch_get_main_queue(), ^{
            GameViewController *vc = weakSelf;
            if (vc) {
                vc->_gameRunning = NO;
            }
            s_activeVC = nil;
        });
    });
}

- (void)vblankCallback {
    hal_clock_tick();
    hal_cd_pump();

    gc_input_sample();
    input_poll();
    hal_pad_write_vpad();

    spu_tick();

    /* Upload dirty VRAM regions to Metal texture. */
    if (_renderer) {
        metal_renderer_upload_vram_full(_renderer);

        /* Sync display rect from DispEnv. */
        int dx = 0, dy = 0, dw = 0, dh = 0;
        hal_get_dispenv_rect(&dx, &dy, &dw, &dh);
        if (dw > 0 && dh > 0)
            metal_renderer_set_display_rect(_renderer, dx, dy, dw, dh);
    }

    hal_fire_vsync();
}

/* ---- MTKViewDelegate ---- */

- (void)mtkView:(MTKView *)view drawableSizeWillChange:(CGSize)size {
    /* Handle resize if needed. */
}

- (void)drawInMTKView:(MTKView *)view {
    id<CAMetalDrawable> drawable = view.currentDrawable;
    if (!drawable) return;

    id<MTLCommandBuffer> cmdBuf = [_queue commandBuffer];

    /* Flush any pending game draws into the shared queue's command buffer. */
    if (_renderer && metal_renderer_pending_batches(_renderer) > 0)
        metal_renderer_flush_to_cmdbuf(_renderer, cmdBuf);

    id<MTLTexture> rt = _renderer ? (__bridge id<MTLTexture>)metal_renderer_display_texture(_renderer) : nil;

    if (rt) {
        metal_renderer_present(_renderer, cmdBuf, drawable.texture);
    } else {
        MTLRenderPassDescriptor *rpd = [MTLRenderPassDescriptor renderPassDescriptor];
        rpd.colorAttachments[0].texture = drawable.texture;
        rpd.colorAttachments[0].loadAction = MTLLoadActionClear;
        rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
        rpd.colorAttachments[0].clearColor = MTLClearColorMake(0.1, 0.1, 0.4, 1.0);
        id<MTLRenderCommandEncoder> enc = [cmdBuf renderCommandEncoderWithDescriptor:rpd];
        [enc endEncoding];
    }

    [cmdBuf presentDrawable:drawable];
    [cmdBuf commit];
}

@end
