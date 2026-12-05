/* GameViewController.m: MTKView + game thread integration (T22).
 *
 * Runs the game on a background thread. Each vblank callback renders
 * via the Metal renderer. The MTKView display link drives presentation.
 *
 * Keyboard input is mapped to the virtual pad (temporary until T41
 * wires GameController framework). */

#import "GameViewController.h"
#import <Metal/Metal.h>
#import <MetalKit/MetalKit.h>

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
#include "metal_renderer.h"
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

/* Keyboard -> virtual pad mapping. */
#include "padbuttons.h"

static __weak GameViewController *s_activeVC = nil;

@interface GameViewController ()
- (void)vblankCallback;
@end

static void mac_game_entry(void *arg) {
    (void)arg;
    Game_Main_8005BDE0();
}

static void mac_vblank_callback(void) {
    GameViewController *vc = s_activeVC;
    if (vc) [vc vblankCallback];
}

@implementation GameViewController {
    MTKView *_mtkView;
    id<MTLDevice> _device;
    id<MTLCommandQueue> _queue;
    MetalRenderer *_renderer;
    BOOL _gameRunning;
    uint16_t _keyButtons; /* active-low bitmap */
    uint8_t _keyLX, _keyLY, _keyRX, _keyRY;
}

- (void)loadView {
    _device = MTLCreateSystemDefaultDevice();
    _mtkView = [[MTKView alloc] initWithFrame:NSMakeRect(0, 0, 640, 512) device:_device];
    _mtkView.delegate = self;
    _mtkView.preferredFramesPerSecond = 50; /* PAL */
    _mtkView.colorPixelFormat = MTLPixelFormatBGRA8Unorm;
    self.view = _mtkView;

    _queue = [_device newCommandQueue];
    _keyButtons = 0xFFFF;
    _keyLX = _keyLY = _keyRX = _keyRY = 0x80;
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

    /* Memory card: use app support directory. */
    NSString *appSupport = [NSSearchPathForDirectoriesInDomains(
        NSApplicationSupportDirectory, NSUserDomainMask, YES) firstObject];
    NSString *mcardDir = [appSupport stringByAppendingPathComponent:@"ApeEscape"];
    [[NSFileManager defaultManager] createDirectoryAtPath:mcardDir
                              withIntermediateDirectories:YES attributes:nil error:nil];
    mcard_set_dir([mcardDir UTF8String]);
    mcard_init();

    spu_init();
    ae_set_vanilla_mode(0);

    /* Create Metal renderer. */
    _renderer = metal_renderer_create(_device);
    if (_renderer) {
        metal_renderer_upload_vram_full(_renderer);
    }

    _gameRunning = YES;

    /* Store self in a global for the C callbacks. */
    s_activeVC = self;

    rt_set_vblank_callback(mac_vblank_callback);
    rt_start(mac_game_entry, NULL);

    NSLog(@"ApeEscape: game thread started");

    while (!rt_finished()) {
        rt_step_vblank();
    }

    NSLog(@"ApeEscape: game finished");
    _gameRunning = NO;
    s_activeVC = nil;
}

- (void)vblankCallback {
    hal_clock_tick();
    hal_cd_pump();

    /* Push keyboard state to virtual pad. */
    InputFrame f;
    f.buttons = _keyButtons;
    f.lx = _keyLX; f.ly = _keyLY;
    f.rx = _keyRX; f.ry = _keyRY;
    f._pad[0] = 0; f._pad[1] = 0;
    input_set_frame(&f);
    input_poll();
    hal_pad_write_vpad();

    spu_tick();

    /* Upload dirty VRAM regions to Metal texture. */
    if (_renderer) {
        metal_renderer_upload_vram_full(_renderer);
    }

    hal_fire_vsync();
}

/* ---- MTKViewDelegate ---- */

- (void)mtkView:(MTKView *)view drawableSizeWillChange:(CGSize)size {
    /* Handle resize if needed. */
}

- (void)drawInMTKView:(MTKView *)view {
    if (!_renderer) return;

    /* Flush any pending draws to the render target. */
    metal_renderer_flush(_renderer);

    /* Present: blit the render target's display area to the drawable. */
    id<CAMetalDrawable> drawable = view.currentDrawable;
    if (!drawable) return;

    id<MTLCommandBuffer> cmdBuf = [_queue commandBuffer];
    id<MTLTexture> rt = (__bridge id<MTLTexture>)metal_renderer_display_texture(_renderer);

    /* Simple full-texture blit (TODO: crop to display area, aspect correct). */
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

/* ---- Keyboard input ---- */

- (BOOL)acceptsFirstResponder { return YES; }

- (void)keyDown:(NSEvent *)event {
    [self handleKey:event pressed:YES];
}

- (void)keyUp:(NSEvent *)event {
    [self handleKey:event pressed:NO];
}

- (void)handleKey:(NSEvent *)event pressed:(BOOL)pressed {
    uint16_t bit = 0;
    uint16_t keyCode = event.keyCode;

    /* Arrow keys -> D-pad. */
    switch (keyCode) {
    case 126: bit = PAD_UP;       break; /* up arrow */
    case 125: bit = PAD_DOWN;     break; /* down arrow */
    case 123: bit = PAD_LEFT;     break; /* left arrow */
    case 124: bit = PAD_RIGHT;    break; /* right arrow */
    case 0:   bit = PAD_CROSS;    break; /* A -> cross */
    case 1:   bit = PAD_CIRCLE;   break; /* S -> circle */
    case 2:   bit = PAD_SQUARE;   break; /* D -> square */
    case 13:  bit = PAD_TRIANGLE; break; /* W -> triangle */
    case 36:  bit = PAD_START;    break; /* return -> start */
    case 48:  bit = PAD_SELECT;   break; /* tab -> select */
    case 12:  bit = PAD_L1;       break; /* Q -> L1 */
    case 14:  bit = PAD_R1;       break; /* E -> R1 */
    case 15:  bit = PAD_L2;       break; /* R -> L2 */
    case 17:  bit = PAD_R2;       break; /* T -> R2 */
    default: break;
    }

    if (bit) {
        if (pressed)
            _keyButtons &= ~bit; /* active-low: 0 = pressed */
        else
            _keyButtons |= bit;
    }

    /* IJKL -> right stick (for gadgets). */
    switch (keyCode) {
    case 34: _keyRY = pressed ? 0x00 : 0x80; break; /* I -> up */
    case 40: _keyRY = pressed ? 0xFF : 0x80; break; /* K -> down */
    case 38: _keyRX = pressed ? 0x00 : 0x80; break; /* J -> left */
    case 37: _keyRX = pressed ? 0xFF : 0x80; break; /* L -> right */
    default: break;
    }
}

@end
