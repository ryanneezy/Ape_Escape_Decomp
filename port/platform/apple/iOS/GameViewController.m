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
#include "native/perf_signpost.h"
#include "native/mach_time_ns.h"
#include "metal_renderer.h"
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

static __weak GameViewController *s_activeVC = nil;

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

static void ios_rumble_cb(const InputRumble *rumble, void *user) {
    (void)user;
    gc_input_set_rumble(rumble->small_motor, rumble->big_motor);
}

@implementation GameViewController {
    MTKView *_mtkView;
    id<MTLDevice> _device;
    id<MTLCommandQueue> _queue;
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
    [_touchHUD updateVisibilityForController:gc_input_has_controller()];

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

- (void)loadDiscAtPath:(NSString *)path {
    if (_gameRunning) return;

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

    _renderer = metal_renderer_create(_device);
    if (_renderer) {
        metal_renderer_upload_vram_full(_renderer);
    }

    _gameRunning = YES;
    s_activeVC = self;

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
            rt_step_vblank();
            if (rt_finished()) break;
        }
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

- (void)drawInMTKView:(MTKView *)view {
    if (!_renderer) return;

    metal_renderer_flush(_renderer);
    metal_renderer_post_process(_renderer);

    id<CAMetalDrawable> drawable = view.currentDrawable;
    if (!drawable) return;

    id<MTLCommandBuffer> cmdBuf = [_queue commandBuffer];
    id<MTLTexture> rt = (__bridge id<MTLTexture>)metal_renderer_display_texture(_renderer);

    id<MTLBlitCommandEncoder> blit = [cmdBuf blitCommandEncoder];
    [blit copyFromTexture:rt
              sourceSlice:0 sourceLevel:0
             sourceOrigin:MTLOriginMake(0, 0, 0)
               sourceSize:MTLSizeMake(MIN(rt.width, drawable.texture.width),
                                      MIN(rt.height, drawable.texture.height), 1)
                toTexture:drawable.texture
         destinationSlice:0 destinationLevel:0
        destinationOrigin:MTLOriginMake(0, 0, 0)];
    [blit endEncoding];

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
