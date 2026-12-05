/* GameViewController.h: iOS game view controller (T50). */
#import <UIKit/UIKit.h>
#import <MetalKit/MetalKit.h>

@interface GameViewController : UIViewController <MTKViewDelegate>
- (void)loadDiscAtPath:(NSString *)path;
@end
