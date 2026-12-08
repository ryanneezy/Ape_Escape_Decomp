/* input_gc.m: GameController framework integration (T41).
 *
 * Supports:
 *  - GCDualSenseGamepad (PS5 DualSense, USB + BT)
 *  - GCExtendedGamepad (Xbox, MFi, generic)
 *  - GCKeyboard (macOS: arrow keys, WASD, etc.)
 *
 * Controller priority: most recently connected gamepad wins.
 * Keyboard is used only when no gamepad is present.
 *
 * Rumble uses CHHapticEngine via GCDeviceHaptics on DualSense,
 * or falls back to no-op on unsupported controllers. */

#import <GameController/GameController.h>
#import <CoreHaptics/CoreHaptics.h>
#include "input_gc.h"
#include "input.h"
#include "padbuttons.h"

static GCController *s_controller = nil;
static GCKeyboard   *s_keyboard   = nil;
static CHHapticEngine *s_hapticEngine = nil;
static id<CHHapticPatternPlayer> s_hapticPlayer = nil;
static id s_connectObserver = nil;
static id s_disconnectObserver = nil;

static void pick_controller(void);
static void setup_haptics(GCController *ctrl);
static void teardown_haptics(void);

/* ---- Lifecycle ---- */

static void gc_input_init_on_main(void) {
    s_connectObserver = [[NSNotificationCenter defaultCenter]
        addObserverForName:GCControllerDidConnectNotification
                    object:nil queue:[NSOperationQueue mainQueue]
                usingBlock:^(NSNotification *note) {
        (void)note;
        pick_controller();
    }];

    s_disconnectObserver = [[NSNotificationCenter defaultCenter]
        addObserverForName:GCControllerDidDisconnectNotification
                    object:nil queue:[NSOperationQueue mainQueue]
                usingBlock:^(NSNotification *note) {
        if (note.object == s_controller) {
            teardown_haptics();
            s_controller = nil;
            pick_controller();
        }
    }];

    s_keyboard = GCKeyboard.coalescedKeyboard;
    pick_controller();
}

void gc_input_init(void) {
    if ([NSThread isMainThread]) {
        gc_input_init_on_main();
    } else {
        dispatch_sync(dispatch_get_main_queue(), ^{
            gc_input_init_on_main();
        });
    }
}

void gc_input_shutdown(void) {
    teardown_haptics();
    if (s_connectObserver) {
        [[NSNotificationCenter defaultCenter] removeObserver:s_connectObserver];
        s_connectObserver = nil;
    }
    if (s_disconnectObserver) {
        [[NSNotificationCenter defaultCenter] removeObserver:s_disconnectObserver];
        s_disconnectObserver = nil;
    }
    s_controller = nil;
    s_keyboard = nil;
}

static void pick_controller(void) {
    NSArray<GCController *> *controllers = [GCController controllers];

    /* Prefer DualSense, then any extended gamepad. */
    GCController *best = nil;
    for (GCController *c in controllers) {
        if (c.extendedGamepad) {
            best = c;
            if ([c.productCategory isEqualToString:@"DualSense"]) break;
        }
    }
    if (best && best != s_controller) {
        teardown_haptics();
        s_controller = best;
        s_controller.playerIndex = GCControllerPlayerIndex1;
        setup_haptics(best);
    }
}

int gc_input_has_controller(void) {
    return s_controller && s_controller.extendedGamepad ? 1 : 0;
}

/* ---- Sampling ---- */

static uint8_t axis_to_u8(float v) {
    float mapped = (v + 1.0f) * 0.5f * 255.0f;
    if (mapped < 0.0f) mapped = 0.0f;
    if (mapped > 255.0f) mapped = 255.0f;
    return (uint8_t)mapped;
}

static void sample_gamepad(InputFrame *f) {
    GCExtendedGamepad *gp = s_controller.extendedGamepad;
    if (!gp) return;

    uint16_t btn = 0xFFFF; /* active-low: start all released */

    if (gp.dpad.up.pressed)    btn &= ~PAD_UP;
    if (gp.dpad.down.pressed)  btn &= ~PAD_DOWN;
    if (gp.dpad.left.pressed)  btn &= ~PAD_LEFT;
    if (gp.dpad.right.pressed) btn &= ~PAD_RIGHT;

    if (gp.buttonA.pressed)    btn &= ~PAD_CROSS;
    if (gp.buttonB.pressed)    btn &= ~PAD_CIRCLE;
    if (gp.buttonX.pressed)    btn &= ~PAD_SQUARE;
    if (gp.buttonY.pressed)    btn &= ~PAD_TRIANGLE;

    if (gp.leftShoulder.pressed)  btn &= ~PAD_L1;
    if (gp.rightShoulder.pressed) btn &= ~PAD_R1;
    if (gp.leftTrigger.pressed)   btn &= ~PAD_L2;
    if (gp.rightTrigger.pressed)  btn &= ~PAD_R2;

    if (gp.leftThumbstickButton && gp.leftThumbstickButton.pressed)  btn &= ~PAD_L3;
    if (gp.rightThumbstickButton && gp.rightThumbstickButton.pressed) btn &= ~PAD_R3;

    if (gp.buttonMenu.pressed)    btn &= ~PAD_START;
    if (gp.buttonOptions && gp.buttonOptions.pressed) btn &= ~PAD_SELECT;

    f->buttons = btn;
    f->lx = axis_to_u8(gp.leftThumbstick.xAxis.value);
    f->ly = axis_to_u8(-gp.leftThumbstick.yAxis.value); /* PS1: Y down = 0xFF */
    f->rx = axis_to_u8(gp.rightThumbstick.xAxis.value);
    f->ry = axis_to_u8(-gp.rightThumbstick.yAxis.value);
}

static void sample_keyboard(InputFrame *f) {
    GCKeyboardInput *kb = s_keyboard.keyboardInput;
    if (!kb) return;

    uint16_t btn = 0xFFFF;

    if ([kb buttonForKeyCode:GCKeyCodeUpArrow].pressed)    btn &= ~PAD_UP;
    if ([kb buttonForKeyCode:GCKeyCodeDownArrow].pressed)  btn &= ~PAD_DOWN;
    if ([kb buttonForKeyCode:GCKeyCodeLeftArrow].pressed)  btn &= ~PAD_LEFT;
    if ([kb buttonForKeyCode:GCKeyCodeRightArrow].pressed) btn &= ~PAD_RIGHT;

    if ([kb buttonForKeyCode:GCKeyCodeKeyA].pressed)    btn &= ~PAD_CROSS;
    if ([kb buttonForKeyCode:GCKeyCodeKeyS].pressed)    btn &= ~PAD_CIRCLE;
    if ([kb buttonForKeyCode:GCKeyCodeKeyD].pressed)    btn &= ~PAD_SQUARE;
    if ([kb buttonForKeyCode:GCKeyCodeKeyW].pressed)    btn &= ~PAD_TRIANGLE;

    if ([kb buttonForKeyCode:GCKeyCodeKeyQ].pressed)    btn &= ~PAD_L1;
    if ([kb buttonForKeyCode:GCKeyCodeKeyE].pressed)    btn &= ~PAD_R1;
    if ([kb buttonForKeyCode:GCKeyCodeKeyR].pressed)    btn &= ~PAD_L2;
    if ([kb buttonForKeyCode:GCKeyCodeKeyT].pressed)    btn &= ~PAD_R2;

    if ([kb buttonForKeyCode:GCKeyCodeReturnOrEnter].pressed) btn &= ~PAD_START;
    if ([kb buttonForKeyCode:GCKeyCodeTab].pressed)           btn &= ~PAD_SELECT;

    f->buttons = btn;

    /* IJKL -> right stick. */
    uint8_t rx = 0x80, ry = 0x80;
    if ([kb buttonForKeyCode:GCKeyCodeKeyJ].pressed) rx = 0x00;
    if ([kb buttonForKeyCode:GCKeyCodeKeyL].pressed) rx = 0xFF;
    if ([kb buttonForKeyCode:GCKeyCodeKeyI].pressed) ry = 0x00;
    if ([kb buttonForKeyCode:GCKeyCodeKeyK].pressed) ry = 0xFF;
    f->rx = rx;
    f->ry = ry;

    f->lx = 0x80;
    f->ly = 0x80;
}

void gc_input_sample(void) {
    InputFrame f;
    f.buttons = 0xFFFF;
    f.lx = f.ly = f.rx = f.ry = 0x80;
    f._pad[0] = f._pad[1] = 0;

    if (s_controller && s_controller.extendedGamepad) {
        sample_gamepad(&f);
    } else {
        if (!s_keyboard)
            s_keyboard = GCKeyboard.coalescedKeyboard;
        if (s_keyboard)
            sample_keyboard(&f);
    }

    input_set_frame(&f);
}

/* ---- Haptics / Rumble ---- */

static void setup_haptics(GCController *ctrl) {
    teardown_haptics();

    if (!ctrl.haptics) return;

    CHHapticEngine *engine = [ctrl.haptics createEngineWithLocality:GCHapticsLocalityDefault];
    if (!engine) return;

    NSError *err = nil;
    [engine startAndReturnError:&err];
    if (err) {
        NSLog(@"input_gc: haptic engine start failed: %@", err);
        return;
    }

    engine.stoppedHandler = ^(CHHapticEngineStoppedReason reason) {
        (void)reason;
        s_hapticEngine = nil;
        s_hapticPlayer = nil;
    };
    engine.resetHandler = ^{
        NSError *e = nil;
        [s_hapticEngine startAndReturnError:&e];
    };

    s_hapticEngine = engine;
}

static void teardown_haptics(void) {
    if (s_hapticPlayer) {
        NSError *err = nil;
        [s_hapticPlayer stopAtTime:0 error:&err];
        s_hapticPlayer = nil;
    }
    if (s_hapticEngine) {
        [s_hapticEngine stopWithCompletionHandler:^(NSError *e) { (void)e; }];
        s_hapticEngine = nil;
    }
}

void gc_input_set_rumble(uint8_t small_motor, uint8_t big_motor) {
    if (!s_hapticEngine) return;

    float intensity = (float)big_motor / 255.0f;
    float sharpness = small_motor ? 1.0f : 0.0f;

    if (intensity < 0.01f && sharpness < 0.01f) {
        if (s_hapticPlayer) {
            NSError *err = nil;
            [s_hapticPlayer stopAtTime:0 error:&err];
            s_hapticPlayer = nil;
        }
        return;
    }

    NSError *err = nil;

    CHHapticEventParameter *intParam = [[CHHapticEventParameter alloc]
        initWithParameterID:CHHapticEventParameterIDHapticIntensity value:intensity];
    CHHapticEventParameter *sharpParam = [[CHHapticEventParameter alloc]
        initWithParameterID:CHHapticEventParameterIDHapticSharpness value:sharpness];

    CHHapticEvent *event = [[CHHapticEvent alloc]
        initWithEventType:CHHapticEventTypeHapticContinuous
               parameters:@[intParam, sharpParam]
             relativeTime:0
                 duration:0.25];

    CHHapticPattern *pattern = [[CHHapticPattern alloc]
        initWithEvents:@[event] parameters:@[] error:&err];
    if (err) return;

    if (s_hapticPlayer) {
        [s_hapticPlayer stopAtTime:0 error:nil];
        s_hapticPlayer = nil;
    }

    s_hapticPlayer = [s_hapticEngine createPlayerWithPattern:pattern error:&err];
    if (err || !s_hapticPlayer) return;

    [s_hapticPlayer startAtTime:0 error:&err];
}
