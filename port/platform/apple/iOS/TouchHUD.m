/* TouchHUD.m: basic touch controls overlay for iOS (T51).
 *
 * UIKit-drawn controls (CAShapeLayer) independent of the Metal pipeline.
 * Multi-touch tracked per-control. Floating sticks appear at touch-down
 * point and produce PS1 analog values (0x00-0xFF, center 0x80). */

#import "TouchHUD.h"
#include "native/port_settings.h"
#include "padbuttons.h"
#import <GameController/GameController.h>

/* ---- Constants ---- */

static const CGFloat kStickRadius     = 50.0;
static const CGFloat kStickDeadzone   = 8.0;
static const CGFloat kButtonSize      = 54.0;
static const CGFloat kSmallButtonSize = 40.0;
static const CGFloat kIdleAlpha       = 0.35;
static const CGFloat kActiveAlpha     = 0.65;

/* ---- Touch zone identifiers ---- */
typedef NS_ENUM(NSInteger, TouchZone) {
    TouchZoneNone = 0,
    TouchZoneLeftStick,
    TouchZoneRightStick,
    TouchZoneJump,
    TouchZoneCrouch,
    TouchZoneL1,
    TouchZoneR1,
    TouchZoneL2,
    TouchZoneR2,
    TouchZoneStart,
    TouchZoneSelect,
};

/* ---- Per-touch tracking ---- */
@interface TouchTracker : NSObject
@property (nonatomic, weak) UITouch *touch;
@property (nonatomic, assign) TouchZone zone;
@property (nonatomic, assign) CGPoint origin; /* stick touch-down point */
@property (nonatomic, assign) CGPoint current;
@end

@implementation TouchTracker
@end

/* ---- TouchHUD ---- */

@interface TouchHUD ()
@end

@implementation TouchHUD {
    NSMutableArray<TouchTracker *> *_trackers;

    /* Visual layers */
    CAShapeLayer *_leftStickBase;
    CAShapeLayer *_leftStickThumb;
    CAShapeLayer *_rightStickBase;
    CAShapeLayer *_rightStickThumb;
    CAShapeLayer *_jumpBtn;
    CAShapeLayer *_crouchBtn;
    CAShapeLayer *_l1Btn;
    CAShapeLayer *_r1Btn;
    CAShapeLayer *_l2Btn;
    CAShapeLayer *_r2Btn;
    CAShapeLayer *_startBtn;
    CAShapeLayer *_selectBtn;

    CATextLayer *_jumpLabel;
    CATextLayer *_crouchLabel;
    CATextLayer *_l1Label;
    CATextLayer *_r1Label;
    CATextLayer *_l2Label;
    CATextLayer *_r2Label;
    CATextLayer *_startLabel;
    CATextLayer *_selectLabel;

    /* Hit-test rects (in view coords). Sticks use the full half-screen. */
    CGRect _leftStickZone;
    CGRect _rightStickZone;
    CGRect _jumpRect;
    CGRect _crouchRect;
    CGRect _l1Rect;
    CGRect _r1Rect;
    CGRect _l2Rect;
    CGRect _r2Rect;
    CGRect _startRect;
    CGRect _selectRect;

    /* Current analog state */
    uint8_t _lx, _ly, _rx, _ry;
    uint16_t _buttons;

    /* Controller connection state */
    BOOL _controllerConnected;
    id _connectObs;
    id _disconnectObs;
}

- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    if (!self) return nil;

    self.multipleTouchEnabled = YES;
    self.userInteractionEnabled = YES;
    self.backgroundColor = [UIColor clearColor];

    _trackers = [NSMutableArray new];
    _buttons = 0xFFFF;
    _lx = _ly = _rx = _ry = 0x80;

    [self setupLayers];
    [self registerControllerNotifications];

    return self;
}

- (void)dealloc {
    if (_connectObs)
        [[NSNotificationCenter defaultCenter] removeObserver:_connectObs];
    if (_disconnectObs)
        [[NSNotificationCenter defaultCenter] removeObserver:_disconnectObs];
}

/* ---- Visual setup ---- */

static CAShapeLayer *makeCircle(CGFloat radius, UIColor *fill, CGFloat alpha) {
    CAShapeLayer *layer = [CAShapeLayer layer];
    CGRect r = CGRectMake(-radius, -radius, radius * 2, radius * 2);
    layer.path = [UIBezierPath bezierPathWithOvalInRect:r].CGPath;
    layer.fillColor = fill.CGColor;
    layer.opacity = (float)alpha;
    return layer;
}

static CAShapeLayer *makeRoundedRect(CGSize size, CGFloat corner, UIColor *fill, CGFloat alpha) {
    CAShapeLayer *layer = [CAShapeLayer layer];
    CGRect r = CGRectMake(-size.width / 2, -size.height / 2, size.width, size.height);
    layer.path = [UIBezierPath bezierPathWithRoundedRect:r cornerRadius:corner].CGPath;
    layer.fillColor = fill.CGColor;
    layer.opacity = (float)alpha;
    return layer;
}

static CATextLayer *makeLabel(NSString *text, CGFloat fontSize) {
    CATextLayer *layer = [CATextLayer layer];
    layer.string = text;
    layer.fontSize = fontSize;
    layer.alignmentMode = kCAAlignmentCenter;
    layer.foregroundColor = [UIColor whiteColor].CGColor;
    layer.contentsScale = [UIScreen mainScreen].scale;
    layer.frame = CGRectMake(-30, -fontSize / 2 - 2, 60, fontSize + 4);
    return layer;
}

- (void)setupLayers {
    UIColor *stickBase = [UIColor colorWithWhite:1.0 alpha:0.2];
    UIColor *stickThumb = [UIColor colorWithWhite:1.0 alpha:0.5];
    UIColor *btnColor = [UIColor colorWithWhite:1.0 alpha:0.3];

    _leftStickBase = makeCircle(kStickRadius, stickBase, 0);
    _leftStickThumb = makeCircle(kStickRadius * 0.5, stickThumb, 0);
    _rightStickBase = makeCircle(kStickRadius, stickBase, 0);
    _rightStickThumb = makeCircle(kStickRadius * 0.5, stickThumb, 0);

    _jumpBtn = makeCircle(kButtonSize / 2, btnColor, kIdleAlpha);
    _crouchBtn = makeCircle(kSmallButtonSize / 2, btnColor, kIdleAlpha);
    _l1Btn = makeRoundedRect(CGSizeMake(kSmallButtonSize, kSmallButtonSize * 0.7), 6, btnColor, kIdleAlpha);
    _r1Btn = makeRoundedRect(CGSizeMake(kSmallButtonSize, kSmallButtonSize * 0.7), 6, btnColor, kIdleAlpha);
    _l2Btn = makeRoundedRect(CGSizeMake(kSmallButtonSize, kSmallButtonSize * 0.7), 6, btnColor, kIdleAlpha);
    _r2Btn = makeRoundedRect(CGSizeMake(kSmallButtonSize, kSmallButtonSize * 0.7), 6, btnColor, kIdleAlpha);
    _startBtn = makeRoundedRect(CGSizeMake(50, 26), 8, btnColor, kIdleAlpha);
    _selectBtn = makeRoundedRect(CGSizeMake(50, 26), 8, btnColor, kIdleAlpha);

    _jumpLabel = makeLabel(@"X", 18);
    _crouchLabel = makeLabel(@"□", 16);
    _l1Label = makeLabel(@"L1", 12);
    _r1Label = makeLabel(@"R1", 12);
    _l2Label = makeLabel(@"L2", 12);
    _r2Label = makeLabel(@"R2", 12);
    _startLabel = makeLabel(@"START", 10);
    _selectLabel = makeLabel(@"SEL", 10);

    for (CAShapeLayer *l in @[_leftStickBase, _leftStickThumb, _rightStickBase, _rightStickThumb,
                               _jumpBtn, _crouchBtn, _l1Btn, _r1Btn, _l2Btn, _r2Btn,
                               _startBtn, _selectBtn]) {
        [self.layer addSublayer:l];
    }
    [_jumpBtn addSublayer:_jumpLabel];
    [_crouchBtn addSublayer:_crouchLabel];
    [_l1Btn addSublayer:_l1Label];
    [_r1Btn addSublayer:_r1Label];
    [_l2Btn addSublayer:_l2Label];
    [_r2Btn addSublayer:_r2Label];
    [_startBtn addSublayer:_startLabel];
    [_selectBtn addSublayer:_selectLabel];
}

- (void)layoutSubviews {
    [super layoutSubviews];

    CGRect bounds = self.bounds;
    UIEdgeInsets safe = UIEdgeInsetsZero;
    if (@available(iOS 11.0, *)) {
        safe = self.safeAreaInsets;
    }

    CGFloat w = bounds.size.width;
    CGFloat h = bounds.size.height;
    CGFloat midX = w / 2;

    /* Stick zones: left half and right half of the screen. */
    _leftStickZone = CGRectMake(0, 0, midX, h);
    /* Right stick zone is the right half but excluding the button area at bottom-right. */
    _rightStickZone = CGRectMake(midX, 0, midX - 120, h);

    /* Button positions: bottom-right cluster. */
    CGFloat rightEdge = w - safe.right - 24;
    CGFloat bottomEdge = h - safe.bottom - 24;

    CGPoint jumpPos = CGPointMake(rightEdge - kButtonSize / 2, bottomEdge - kButtonSize / 2 - 50);
    CGPoint crouchPos = CGPointMake(jumpPos.x - kButtonSize - 10, jumpPos.y + 30);

    _jumpBtn.position = jumpPos;
    _crouchBtn.position = crouchPos;
    _jumpRect = CGRectMake(jumpPos.x - kButtonSize, jumpPos.y - kButtonSize,
                           kButtonSize * 2, kButtonSize * 2);
    _crouchRect = CGRectMake(crouchPos.x - kSmallButtonSize, crouchPos.y - kSmallButtonSize,
                             kSmallButtonSize * 2, kSmallButtonSize * 2);

    /* Gadget slots: top-right, two rows. */
    CGFloat gadgetY1 = safe.top + 30;
    CGFloat gadgetY2 = gadgetY1 + kSmallButtonSize + 8;
    CGFloat gadgetX1 = rightEdge - kSmallButtonSize - 10;
    CGFloat gadgetX2 = rightEdge;

    _l1Btn.position = CGPointMake(gadgetX1, gadgetY1);
    _r1Btn.position = CGPointMake(gadgetX2, gadgetY1);
    _l2Btn.position = CGPointMake(gadgetX1, gadgetY2);
    _r2Btn.position = CGPointMake(gadgetX2, gadgetY2);

    _l1Rect = CGRectMake(gadgetX1 - kSmallButtonSize / 2, gadgetY1 - kSmallButtonSize / 2,
                         kSmallButtonSize, kSmallButtonSize);
    _r1Rect = CGRectMake(gadgetX2 - kSmallButtonSize / 2, gadgetY1 - kSmallButtonSize / 2,
                         kSmallButtonSize, kSmallButtonSize);
    _l2Rect = CGRectMake(gadgetX1 - kSmallButtonSize / 2, gadgetY2 - kSmallButtonSize / 2,
                         kSmallButtonSize, kSmallButtonSize);
    _r2Rect = CGRectMake(gadgetX2 - kSmallButtonSize / 2, gadgetY2 - kSmallButtonSize / 2,
                         kSmallButtonSize, kSmallButtonSize);

    /* Start/Select: top center. */
    CGFloat menuY = safe.top + 20;
    _startBtn.position = CGPointMake(midX + 35, menuY);
    _selectBtn.position = CGPointMake(midX - 35, menuY);
    _startRect = CGRectMake(midX + 10, menuY - 15, 50, 30);
    _selectRect = CGRectMake(midX - 60, menuY - 15, 50, 30);

    /* Hide stick visuals until touched. */
    _leftStickBase.hidden = YES;
    _leftStickThumb.hidden = YES;
    _rightStickBase.hidden = YES;
    _rightStickThumb.hidden = YES;
}

/* ---- Controller auto-hide ---- */

- (void)registerControllerNotifications {
    __weak TouchHUD *weakSelf = self;

    _connectObs = [[NSNotificationCenter defaultCenter]
        addObserverForName:GCControllerDidConnectNotification
                    object:nil queue:[NSOperationQueue mainQueue]
                usingBlock:^(NSNotification *n) {
        (void)n;
        [weakSelf updateVisibilityForController:YES];
    }];

    _disconnectObs = [[NSNotificationCenter defaultCenter]
        addObserverForName:GCControllerDidDisconnectNotification
                    object:nil queue:[NSOperationQueue mainQueue]
                usingBlock:^(NSNotification *n) {
        (void)n;
        BOOL any = [GCController controllers].count > 0;
        [weakSelf updateVisibilityForController:any];
    }];

    _controllerConnected = [GCController controllers].count > 0;
    [self applyVisibility];
}

- (void)updateVisibilityForController:(BOOL)controllerConnected {
    _controllerConnected = controllerConnected;
    [self applyVisibility];
}

- (void)applyVisibility {
    AeTouchHudMode mode = ae_touch_hud();
    BOOL show;
    switch (mode) {
        case AE_TOUCH_ALWAYS: show = YES; break;
        case AE_TOUCH_NEVER:  show = NO;  break;
        default:              show = !_controllerConnected; break;
    }
    self.hidden = !show;
    self.userInteractionEnabled = show;
}

/* ---- Touch tracking ---- */

- (TouchZone)zoneForPoint:(CGPoint)pt {
    if (CGRectContainsPoint(_jumpRect, pt))    return TouchZoneJump;
    if (CGRectContainsPoint(_crouchRect, pt))  return TouchZoneCrouch;
    if (CGRectContainsPoint(_l1Rect, pt))      return TouchZoneL1;
    if (CGRectContainsPoint(_r1Rect, pt))      return TouchZoneR1;
    if (CGRectContainsPoint(_l2Rect, pt))      return TouchZoneL2;
    if (CGRectContainsPoint(_r2Rect, pt))      return TouchZoneR2;
    if (CGRectContainsPoint(_startRect, pt))   return TouchZoneStart;
    if (CGRectContainsPoint(_selectRect, pt))  return TouchZoneSelect;
    if (CGRectContainsPoint(_leftStickZone, pt))  return TouchZoneLeftStick;
    if (CGRectContainsPoint(_rightStickZone, pt)) return TouchZoneRightStick;
    return TouchZoneNone;
}

- (TouchTracker *)trackerForTouch:(UITouch *)touch {
    for (TouchTracker *t in _trackers) {
        if (t.touch == touch) return t;
    }
    return nil;
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event;
    for (UITouch *touch in touches) {
        CGPoint pt = [touch locationInView:self];
        TouchZone zone = [self zoneForPoint:pt];
        if (zone == TouchZoneNone) continue;

        TouchTracker *t = [TouchTracker new];
        t.touch = touch;
        t.zone = zone;
        t.origin = pt;
        t.current = pt;
        [_trackers addObject:t];

        if (zone == TouchZoneLeftStick) {
            _leftStickBase.position = pt;
            _leftStickThumb.position = pt;
            _leftStickBase.hidden = NO;
            _leftStickThumb.hidden = NO;
            _leftStickBase.opacity = (float)kActiveAlpha;
            _leftStickThumb.opacity = (float)kActiveAlpha;
        } else if (zone == TouchZoneRightStick) {
            _rightStickBase.position = pt;
            _rightStickThumb.position = pt;
            _rightStickBase.hidden = NO;
            _rightStickThumb.hidden = NO;
            _rightStickBase.opacity = (float)kActiveAlpha;
            _rightStickThumb.opacity = (float)kActiveAlpha;
        }
    }

    [self updateState];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event;
    for (UITouch *touch in touches) {
        TouchTracker *t = [self trackerForTouch:touch];
        if (!t) continue;
        t.current = [touch locationInView:self];

        if (t.zone == TouchZoneLeftStick) {
            [self updateStickVisual:_leftStickThumb base:_leftStickBase origin:t.origin current:t.current];
        } else if (t.zone == TouchZoneRightStick) {
            [self updateStickVisual:_rightStickThumb base:_rightStickBase origin:t.origin current:t.current];
        }
    }

    [self updateState];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self removeTouches:touches];
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    [self removeTouches:touches];
}

- (void)removeTouches:(NSSet<UITouch *> *)touches {
    for (UITouch *touch in touches) {
        TouchTracker *t = [self trackerForTouch:touch];
        if (!t) continue;

        if (t.zone == TouchZoneLeftStick) {
            _leftStickBase.hidden = YES;
            _leftStickThumb.hidden = YES;
        } else if (t.zone == TouchZoneRightStick) {
            _rightStickBase.hidden = YES;
            _rightStickThumb.hidden = YES;
        }

        [_trackers removeObject:t];
    }

    [self updateState];
}

- (void)updateStickVisual:(CAShapeLayer *)thumb base:(CAShapeLayer *)base
                   origin:(CGPoint)origin current:(CGPoint)current {
    [CATransaction begin];
    [CATransaction setDisableActions:YES];

    CGFloat dx = current.x - origin.x;
    CGFloat dy = current.y - origin.y;
    CGFloat dist = sqrt(dx * dx + dy * dy);
    CGFloat maxDist = kStickRadius;

    if (dist > maxDist) {
        dx = dx / dist * maxDist;
        dy = dy / dist * maxDist;
    }

    thumb.position = CGPointMake(origin.x + dx, origin.y + dy);

    [CATransaction commit];
}

/* ---- State computation ---- */

static uint8_t stickAxisValue(CGFloat delta, CGFloat maxRange) {
    CGFloat norm = delta / maxRange;
    if (norm < -1.0) norm = -1.0;
    if (norm > 1.0) norm = 1.0;
    CGFloat mapped = (norm + 1.0) * 0.5 * 255.0;
    return (uint8_t)mapped;
}

- (void)updateState {
    uint16_t btn = 0xFFFF;
    uint8_t lx = 0x80, ly = 0x80, rx = 0x80, ry = 0x80;

    for (TouchTracker *t in _trackers) {
        switch (t.zone) {
        case TouchZoneLeftStick: {
            CGFloat dx = t.current.x - t.origin.x;
            CGFloat dy = t.current.y - t.origin.y;
            CGFloat dist = sqrt(dx * dx + dy * dy);
            if (dist > kStickDeadzone) {
                lx = stickAxisValue(dx, kStickRadius);
                ly = stickAxisValue(dy, kStickRadius);
            }
            break;
        }
        case TouchZoneRightStick: {
            CGFloat dx = t.current.x - t.origin.x;
            CGFloat dy = t.current.y - t.origin.y;
            CGFloat dist = sqrt(dx * dx + dy * dy);
            if (dist > kStickDeadzone) {
                rx = stickAxisValue(dx, kStickRadius);
                ry = stickAxisValue(dy, kStickRadius);
            }
            break;
        }
        case TouchZoneJump:   btn &= ~PAD_CROSS;    break;
        case TouchZoneCrouch: btn &= ~PAD_SQUARE;   break;
        case TouchZoneL1:     btn &= ~PAD_L1;       break;
        case TouchZoneR1:     btn &= ~PAD_R1;       break;
        case TouchZoneL2:     btn &= ~PAD_L2;       break;
        case TouchZoneR2:     btn &= ~PAD_R2;       break;
        case TouchZoneStart:  btn &= ~PAD_START;    break;
        case TouchZoneSelect: btn &= ~PAD_SELECT;   break;
        default: break;
        }
    }

    _buttons = btn;
    _lx = lx; _ly = ly;
    _rx = rx; _ry = ry;

    [self updateButtonVisuals];
}

- (void)updateButtonVisuals {
    [CATransaction begin];
    [CATransaction setDisableActions:YES];

    _jumpBtn.opacity   = (_buttons & PAD_CROSS)  ? (float)kIdleAlpha : (float)kActiveAlpha;
    _crouchBtn.opacity = (_buttons & PAD_SQUARE)  ? (float)kIdleAlpha : (float)kActiveAlpha;
    _l1Btn.opacity     = (_buttons & PAD_L1)      ? (float)kIdleAlpha : (float)kActiveAlpha;
    _r1Btn.opacity     = (_buttons & PAD_R1)      ? (float)kIdleAlpha : (float)kActiveAlpha;
    _l2Btn.opacity     = (_buttons & PAD_L2)      ? (float)kIdleAlpha : (float)kActiveAlpha;
    _r2Btn.opacity     = (_buttons & PAD_R2)      ? (float)kIdleAlpha : (float)kActiveAlpha;
    _startBtn.opacity  = (_buttons & PAD_START)   ? (float)kIdleAlpha : (float)kActiveAlpha;
    _selectBtn.opacity = (_buttons & PAD_SELECT)  ? (float)kIdleAlpha : (float)kActiveAlpha;

    [CATransaction commit];
}

/* ---- Public API ---- */

- (InputFrame)currentFrame {
    InputFrame f;
    f.buttons = _buttons;
    f.lx = _lx;
    f.ly = _ly;
    f.rx = _rx;
    f.ry = _ry;
    f._pad[0] = 0;
    f._pad[1] = 0;
    return f;
}

@end
