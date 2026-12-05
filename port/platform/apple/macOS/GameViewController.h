/* GameViewController.h: game view controller with MTKView (T22). */
#import <Cocoa/Cocoa.h>
#import <MetalKit/MetalKit.h>

@interface GameViewController : NSViewController <MTKViewDelegate>
- (void)loadDiscAtPath:(NSString *)path;
@end
