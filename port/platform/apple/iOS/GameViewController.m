/* GameViewController.m: iOS game view controller (T50).
 *
 * Mirrors the macOS GameViewController with iOS-specific lifecycle:
 * - MTKView with CADisplayLink (ProMotion up to 120 Hz)
 * - UIDocumentPickerViewController for disc import
 * - Pause/resume on backgrounding via notifications
 * - Audio session interruption handling
 * - Home indicator and system gesture deferral */

#import "GameViewController.h"
#import <Metal/Metal.h>
#import <MetalKit/MetalKit.h>
#import <AVFoundation/AVFoundation.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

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
#include "native/perf_signpost.h"
#include "native/mach_time_ns.h"
#include "metal_renderer.h"
#include "gpu_decode.h"
#include "vram.h"

extern void dispatch_set_overlay(int id);
extern void Game_Main_8005BDE0(void);

typedef struct { uint8_t minute; uint8_t second; uint8_t sector; uint8_t pad; } CdlLOC_h;
typedef struct { CdlLOC_h pos; uint32_t size; char name[16]; } CdlFILE_h;
extern void *CdSearchFile(void *fp, const char *name);
extern int CdPosToInt(void *p);
extern void CdIntToPos(int i, void *p);
extern int CdControl(uint8_t com, uint8_t *param, uint8_t *result);
extern int CdRead(int sectors, void *buf, int mode);
extern int CdReadSync(int mode, uint8_t *result);
extern int exe_load_mem(const void *buf, size_t size, uint32_t *pc, uint32_t *gp);
extern void hal_pad_write_vpad(void);

#include "input_gc.h"
#import "TouchHUD.h"

extern void hal_set_drawotag_callback(void (*cb)(uint32_t *ot));
extern void hal_set_drawenv_callback(void (*cb)(const void *env));
extern void hal_set_dispenv_callback(void (*cb)(const void *env));

static __weak GameViewController *s_activeVC = nil;
static GpuDrawEnv s_drawEnv;
static int16_t s_dispX, s_dispY, s_dispW = 320, s_dispH = 240;

@interface GameViewController () <UIDocumentPickerDelegate>
- (void)vblankCallback;
@end

static void ios_game_entry(void *arg) {
    (void)arg;
    Game_Main_8005BDE0();
}

static void ios_vblank_callback(void) {
    GameViewController *vc = s_activeVC;
    if (vc) [vc vblankCallback];
}

static void ios_gpu_cmd_cb(const GpuCmd *cmd, void *user) {
    MetalRenderer *r = (MetalRenderer *)user;
    metal_renderer_submit(r, cmd, &s_drawEnv);
}

static MetalRenderer *s_renderer = NULL;

static void ios_drawotag_callback(uint32_t *ot) {
    if (!s_renderer) return;
    if (s_drawEnv.clear) {
        GpuCmd clr;
        memset(&clr, 0, sizeof(clr));
        clr.kind = GPU_CMD_RECT;
        clr.n_verts = 1;
        clr.v[0].x = s_drawEnv.draw_x1;
        clr.v[0].y = s_drawEnv.draw_y1;
        clr.v[0].r = s_drawEnv.clear_r;
        clr.v[0].g = s_drawEnv.clear_g;
        clr.v[0].b = s_drawEnv.clear_b;
        clr.rect_w = s_drawEnv.draw_x2 - s_drawEnv.draw_x1;
        clr.rect_h = s_drawEnv.draw_y2 - s_drawEnv.draw_y1;
        metal_renderer_submit(s_renderer, &clr, &s_drawEnv);
    }
    gpu_walk_ot(ot, &s_drawEnv, ios_gpu_cmd_cb, s_renderer);
}

/* Sync the game's DRAWENV to the Metal renderer's GpuDrawEnv.
 * DRAWENV layout (from libgpu.h):
 *   offset 0:  clip RECT (x,y,w,h as s16)  — 8 bytes
 *   offset 8:  ofs[2] (s16)                 — 4 bytes
 *   offset 12: tw RECT                      — 8 bytes
 *   offset 20: tpage (u16)                  — 2 bytes
 *   offset 22: dtd (u8), dfe (u8), isbg (u8), r0 (u8), g0 (u8), b0 (u8) */
static void ios_drawenv_callback(const void *env) {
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

static void ios_dispenv_callback(const void *env) {
    const uint8_t *p = (const uint8_t *)env;
    int16_t disp_x, disp_y, disp_w, disp_h;
    memcpy(&disp_x, p + 0, 2);
    memcpy(&disp_y, p + 2, 2);
    memcpy(&disp_w, p + 4, 2);
    memcpy(&disp_h, p + 6, 2);
    s_dispX = disp_x;
    s_dispY = disp_y;
    if (disp_w > 0) s_dispW = disp_w;
    if (disp_h > 0) s_dispH = disp_h;
}

static void ios_rumble_cb(const InputRumble *rumble, void *user) {
    (void)user;
    gc_input_set_rumble(rumble->small_motor, rumble->big_motor);
}

/* Inline blit shader: fullscreen triangle that samples the display texture, aspect-fitted. */
static NSString *const kBlitShaderSrc = @""
"#include <metal_stdlib>\n"
"using namespace metal;\n"
"struct V { float4 pos [[position]]; float2 uv; };\n"
"vertex V blit_vs(uint vid [[vertex_id]], constant float4 &crop [[buffer(0)]]) {\n"
"    float2 p = float2((vid == 1) ? 2.0 : 0.0, (vid == 2) ? 2.0 : 0.0);\n"
"    V o;\n"
"    o.pos = float4(p * 2.0 - 1.0, 0.0, 1.0);\n"
"    o.uv = float2(crop.x + p.x * crop.z, crop.y + (1.0 - p.y) * crop.w);\n"
"    return o;\n"
"}\n"
"fragment float4 blit_fs(V in [[stage_in]], texture2d<float> tex [[texture(0)]]) {\n"
"    constexpr sampler s(filter::linear);\n"
"    return tex.sample(s, in.uv);\n"
"}\n";

@implementation GameViewController {
    MTKView *_mtkView;
    id<MTLDevice> _device;
    id<MTLCommandQueue> _queue;
    id<MTLRenderPipelineState> _blitPipeline;
    MetalRenderer *_renderer;
    BOOL _gameRunning;
    BOOL _paused;
    UIButton *_loadButton;
    TouchHUD *_touchHUD;
}

- (void)viewDidLoad {
    [super viewDidLoad];

    _device = MTLCreateSystemDefaultDevice();
    _mtkView = [[MTKView alloc] initWithFrame:self.view.bounds device:_device];
    _mtkView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    _mtkView.delegate = self;
    _mtkView.colorPixelFormat = MTLPixelFormatBGRA8Unorm;
    _mtkView.preferredFramesPerSecond = 60;
    [self.view addSubview:_mtkView];

    _queue = [_device newCommandQueue];

    /* Build blit pipeline for scaled display. */
    {
        NSError *err = nil;
        id<MTLLibrary> lib = [_device newLibraryWithSource:kBlitShaderSrc options:nil error:&err];
        if (!lib) NSLog(@"ApeEscape: blit shader error: %@", err);
        MTLRenderPipelineDescriptor *pd = [[MTLRenderPipelineDescriptor alloc] init];
        pd.vertexFunction = [lib newFunctionWithName:@"blit_vs"];
        pd.fragmentFunction = [lib newFunctionWithName:@"blit_fs"];
        pd.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
        _blitPipeline = [_device newRenderPipelineStateWithDescriptor:pd error:&err];
        if (!_blitPipeline) NSLog(@"ApeEscape: blit pipeline error: %@", err);
    }

    /* ProMotion: request up to 120 Hz if available. */
    if (@available(iOS 15.0, *)) {
        CADisplayLink *dl = [_mtkView valueForKey:@"_displayLink"];
        if (dl) {
            dl.preferredFrameRateRange = CAFrameRateRangeMake(50, 120, 50);
        }
    }

    /* "Load Disc" button. */
    _loadButton = [UIButton buttonWithType:UIButtonTypeSystem];
    _loadButton.translatesAutoresizingMaskIntoConstraints = NO;
    [_loadButton setTitle:@"Open Disc Image" forState:UIControlStateNormal];
    _loadButton.titleLabel.font = [UIFont systemFontOfSize:20 weight:UIFontWeightMedium];
    [_loadButton addTarget:self action:@selector(openDiscPicker)
          forControlEvents:UIControlEventTouchUpInside];
    [self.view addSubview:_loadButton];
    [NSLayoutConstraint activateConstraints:@[
        [_loadButton.centerXAnchor constraintEqualToAnchor:self.view.centerXAnchor],
        [_loadButton.centerYAnchor constraintEqualToAnchor:self.view.centerYAnchor],
    ]];

    /* Touch HUD: auto-hides when a controller connects. */
    _touchHUD = [[TouchHUD alloc] initWithFrame:self.view.bounds];
    _touchHUD.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    [self.view addSubview:_touchHUD];
    _touchHUD.hidden = YES; /* Hidden until game starts; button needs taps. */

    /* Auto-detect disc image: search Documents, then app container root. */
    {
        NSFileManager *fm = [NSFileManager defaultManager];
        NSString *docsDir = [NSSearchPathForDirectoriesInDomains(
            NSDocumentDirectory, NSUserDomainMask, YES) firstObject];
        /* Ensure Documents directory exists. */
        [fm createDirectoryAtPath:docsDir withIntermediateDirectories:YES attributes:nil error:nil];
        NSString *containerRoot = [docsDir stringByDeletingLastPathComponent];

        NSString *tmpDir = NSTemporaryDirectory();
        NSString *libDir = [containerRoot stringByAppendingPathComponent:@"Library"];
        NSArray *searchDirs = @[docsDir, tmpDir, libDir, containerRoot];
        NSString *foundDisc = nil;
        for (NSString *dir in searchDirs) {
            NSArray *files = [fm contentsOfDirectoryAtPath:dir error:nil];
            NSLog(@"ApeEscape: searching %@ (%lu items)", dir, (unsigned long)files.count);
            for (NSString *f in files) {
                if ([[f pathExtension] caseInsensitiveCompare:@"cue"] == NSOrderedSame) {
                    foundDisc = [dir stringByAppendingPathComponent:f];
                    break;
                }
            }
            if (foundDisc) break;
        }
        if (foundDisc) {
            NSLog(@"ApeEscape: auto-detected disc: %@", foundDisc);
            _loadButton.hidden = YES;
            [self loadDiscAtPath:foundDisc];
        } else {
            NSLog(@"ApeEscape: no disc found, showing picker");
        }
    }

    /* Lifecycle notifications. */
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(didPause)
                                                 name:@"ApeEscapePause" object:nil];
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(didResume)
                                                 name:@"ApeEscapeResume" object:nil];
    [[NSNotificationCenter defaultCenter] addObserver:self
                                             selector:@selector(audioInterruption:)
                                                 name:AVAudioSessionInterruptionNotification
                                               object:nil];
}

- (void)dealloc {
    [[NSNotificationCenter defaultCenter] removeObserver:self];
}

/* ---- Disc picker ---- */

- (void)openDiscPicker {
    NSArray<UTType *> *types = @[
        [UTType typeWithFilenameExtension:@"cue"],
        [UTType typeWithFilenameExtension:@"bin"],
        [UTType typeWithFilenameExtension:@"img"],
    ];
    UIDocumentPickerViewController *picker =
        [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:types];
    picker.delegate = self;
    picker.allowsMultipleSelection = NO;
    [self presentViewController:picker animated:YES completion:nil];
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller
    didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    NSURL *url = urls.firstObject;
    if (!url) return;

    /* Secure-scoped access for Files app / iCloud. */
    [url startAccessingSecurityScopedResource];

    /* Copy to sandbox Documents/ so we keep access after picker closes. */
    NSString *docsDir = [NSSearchPathForDirectoriesInDomains(
        NSDocumentDirectory, NSUserDomainMask, YES) firstObject];
    NSString *destPath = [docsDir stringByAppendingPathComponent:url.lastPathComponent];

    NSError *err = nil;
    NSFileManager *fm = [NSFileManager defaultManager];
    if ([fm fileExistsAtPath:destPath]) {
        [fm removeItemAtPath:destPath error:nil];
    }
    [fm copyItemAtURL:url toURL:[NSURL fileURLWithPath:destPath] error:&err];
    [url stopAccessingSecurityScopedResource];

    if (err) {
        NSLog(@"ApeEscape: failed to copy disc: %@", err);
        /* Try opening in-place as fallback. */
        [self loadDiscAtPath:url.path];
    } else {
        /* If it's a .cue, also copy the .bin alongside it. */
        if ([[destPath pathExtension] caseInsensitiveCompare:@"cue"] == NSOrderedSame) {
            [self copyCompanionBinForCue:url toDirectory:docsDir];
        }
        [self loadDiscAtPath:destPath];
    }
}

- (void)copyCompanionBinForCue:(NSURL *)cueURL toDirectory:(NSString *)destDir {
    NSString *stem = [[cueURL lastPathComponent] stringByDeletingPathExtension];
    NSString *binName = [stem stringByAppendingPathExtension:@"bin"];
    NSURL *binURL = [[cueURL URLByDeletingLastPathComponent]
                     URLByAppendingPathComponent:binName];
    NSString *destBin = [destDir stringByAppendingPathComponent:binName];

    NSFileManager *fm = [NSFileManager defaultManager];
    if ([fm fileExistsAtPath:destBin]) return;

    [binURL startAccessingSecurityScopedResource];
    [fm copyItemAtURL:binURL toURL:[NSURL fileURLWithPath:destBin] error:nil];
    [binURL stopAccessingSecurityScopedResource];
}

/* ---- Game startup ---- */

static BOOL s_gameStartedGlobally = NO;

- (void)loadDiscAtPath:(NSString *)path {
    if (_gameRunning) return;
    if (s_gameStartedGlobally) return;
    s_gameStartedGlobally = YES;

    _loadButton.hidden = YES;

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

    hal_callbacks_init();
    overlay_mgr_init();
    input_init();
    gc_input_init();
    input_set_rumble_cb(ios_rumble_cb, NULL);

    /* Memory card: app's Documents directory. */
    NSString *docsDir = [NSSearchPathForDirectoriesInDomains(
        NSDocumentDirectory, NSUserDomainMask, YES) firstObject];
    NSString *mcardDir = [docsDir stringByAppendingPathComponent:@"MemoryCards"];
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

    _renderer = metal_renderer_create(_device);
    if (_renderer) {
        metal_renderer_set_queue(_renderer, _queue);
        metal_renderer_upload_vram_full(_renderer);

        /* Clear the render target to black so the first blit frames aren't
           undefined/pink before the game thread starts drawing. */
        {
            id<MTLTexture> initRT = (__bridge id<MTLTexture>)metal_renderer_display_texture(_renderer);
            if (initRT) {
                id<MTLCommandBuffer> initCB = [_queue commandBuffer];
                MTLRenderPassDescriptor *rpd = [MTLRenderPassDescriptor renderPassDescriptor];
                rpd.colorAttachments[0].texture = initRT;
                rpd.colorAttachments[0].loadAction = MTLLoadActionClear;
                rpd.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 1);
                rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
                id<MTLRenderCommandEncoder> enc = [initCB renderCommandEncoderWithDescriptor:rpd];
                [enc endEncoding];
                [initCB commit];
                [initCB waitUntilCompleted];
            }
        }

        s_renderer = _renderer;
        memset(&s_drawEnv, 0, sizeof(s_drawEnv));
        hal_set_drawotag_callback(ios_drawotag_callback);
        hal_set_drawenv_callback(ios_drawenv_callback);
        hal_set_dispenv_callback(ios_dispenv_callback);
    }

    _gameRunning = YES;
    s_activeVC = self;

    /* Show touch controls now that game is starting. */
    dispatch_async(dispatch_get_main_queue(), ^{
        self->_touchHUD.hidden = NO;
        [self->_touchHUD updateVisibilityForController:gc_input_has_controller()];
    });

    rt_set_vblank_callback(ios_vblank_callback);
    rt_start(ios_game_entry, NULL);

    NSLog(@"ApeEscape: game thread started");

    while (!rt_finished()) {
        if (_paused) {
            [NSThread sleepForTimeInterval:0.05];
            continue;
        }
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
    audio_out_stop();
    _gameRunning = NO;
    s_activeVC = nil;
}

- (void)vblankCallback {
    hal_clock_tick();
    hal_cd_pump();

    if (gc_input_has_controller()) {
        gc_input_sample();
    } else if (_touchHUD && !_touchHUD.hidden) {
        InputFrame tf = [_touchHUD currentFrame];
        input_set_frame(&tf);
    } else {
        gc_input_sample();
    }
    input_poll();
    hal_pad_write_vpad();

    spu_tick();

    if (_renderer) {
        metal_renderer_upload_vram_full(_renderer);
    }

    hal_fire_vsync();
}

/* ---- Lifecycle ---- */

- (void)didPause {
    _paused = YES;
    _mtkView.paused = YES;
    audio_out_set_mute(1);
}

- (void)didResume {
    _paused = NO;
    _mtkView.paused = NO;
    frame_pacer_reset();
    audio_out_set_mute(0);

    NSError *err = nil;
    [[AVAudioSession sharedInstance] setActive:YES error:&err];
    if (err) NSLog(@"ApeEscape: audio reactivation error: %@", err);
}

- (void)audioInterruption:(NSNotification *)note {
    NSUInteger type = [note.userInfo[AVAudioSessionInterruptionTypeKey] unsignedIntegerValue];
    if (type == AVAudioSessionInterruptionTypeBegan) {
        [self didPause];
    } else {
        [self didResume];
    }
}

/* ---- MTKViewDelegate ---- */

- (void)mtkView:(MTKView *)view drawableSizeWillChange:(CGSize)size {
    (void)size;
}

static void submit_test_rect_ios(MetalRenderer *r, GpuDrawEnv *env,
                                 int16_t x, int16_t y, int16_t w, int16_t h,
                                 uint8_t cr, uint8_t cg, uint8_t cb) {
    GpuCmd cmd;
    memset(&cmd, 0, sizeof(cmd));
    cmd.kind = GPU_CMD_RECT;
    cmd.n_verts = 1;
    cmd.v[0].x = x;
    cmd.v[0].y = y;
    cmd.v[0].r = cr;
    cmd.v[0].g = cg;
    cmd.v[0].b = cb;
    cmd.rect_w = w;
    cmd.rect_h = h;
    metal_renderer_submit(r, &cmd, env);
}

- (void)drawInMTKView:(MTKView *)view {
    if (!_renderer) return;

    id<CAMetalDrawable> drawable = view.currentDrawable;
    if (!drawable || !_blitPipeline) return;

    id<MTLTexture> rt = (__bridge id<MTLTexture>)metal_renderer_display_texture(_renderer);
    if (!rt) return;

    id<MTLCommandBuffer> cmdBuf = [_queue commandBuffer];

    /* Flush any pending game-thread vertices into the render target.
       Doing this on the main thread in the same CB ensures the render
       completes before the blit reads the texture. */
    /* Flush game-thread vertices (clear rect + primitives) into the render
       target.  Uses MTLLoadActionLoad to preserve the other double-buffer
       half that the blit is about to read. */
    metal_renderer_flush_to_cmdbuf(_renderer, cmdBuf);

    /* Blit the render target to the drawable with UV crop. */
    float dispW = (float)s_dispW;
    float dispH = (float)s_dispH;
    float uvX = (float)s_dispX / (float)rt.width;
    float uvY = (float)s_dispY / (float)rt.height;
    float uvW = dispW / (float)rt.width;
    float uvH = dispH / (float)rt.height;
    simd_float4 crop = {uvX, uvY, uvW, uvH};

    MTLRenderPassDescriptor *rpd = [MTLRenderPassDescriptor renderPassDescriptor];
    rpd.colorAttachments[0].texture = drawable.texture;
    rpd.colorAttachments[0].loadAction = MTLLoadActionClear;
    rpd.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 1);
    rpd.colorAttachments[0].storeAction = MTLStoreActionStore;

    id<MTLRenderCommandEncoder> enc = [cmdBuf renderCommandEncoderWithDescriptor:rpd];
    [enc setRenderPipelineState:_blitPipeline];
    [enc setVertexBytes:&crop length:sizeof(crop) atIndex:0];
    [enc setFragmentTexture:rt atIndex:0];
    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    [enc endEncoding];

    [cmdBuf presentDrawable:drawable];
    [cmdBuf commit];
}

/* ---- Status bar / home indicator ---- */

- (BOOL)prefersStatusBarHidden { return YES; }
- (BOOL)prefersHomeIndicatorAutoHidden { return _gameRunning; }

- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures {
    return UIRectEdgeAll;
}

@end
