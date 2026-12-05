/* TouchHUD.h: basic touch controls overlay for iOS (T51).
 *
 * Classic bring-up layout: left floating stick, right gadget stick,
 * jump/crouch, four gadget slots, start/select. Auto-hides when a
 * physical GameController connects (configurable via ae_touch_hud). */
#import <UIKit/UIKit.h>
#include "input_types.h"

@interface TouchHUD : UIView

/* Current touch-derived input state. The game loop reads this each
 * frame and merges it via input_set_frame when no controller present. */
- (InputFrame)currentFrame;

/* Call when controller connection state changes. */
- (void)updateVisibilityForController:(BOOL)controllerConnected;

@end
