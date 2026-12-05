/* AppDelegate.m: macOS app delegate — window, game lifecycle, disc picker (T22). */
#import "AppDelegate.h"
#import "GameViewController.h"
#import <Cocoa/Cocoa.h>

@implementation ApeEscapeAppDelegate {
    NSWindow *_window;
    GameViewController *_gameVC;
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    /* Create window: 4:3 at 2x (640x512 for PAL). */
    NSRect frame = NSMakeRect(100, 100, 640, 512);
    NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                              NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
    _window = [[NSWindow alloc] initWithContentRect:frame
                                          styleMask:style
                                            backing:NSBackingStoreBuffered
                                              defer:NO];
    _window.title = @"Ape Escape";
    _window.minSize = NSMakeSize(320, 256);

    _gameVC = [[GameViewController alloc] init];
    _window.contentViewController = _gameVC;
    [_window makeKeyAndOrderFront:nil];

    /* Prompt for disc image. */
    [self openDiscImage:nil];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    return YES;
}

- (IBAction)openDiscImage:(id)sender {
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    panel.allowedContentTypes = @[];
    panel.allowsOtherFileTypes = YES;
    panel.title = @"Select Ape Escape disc image (.cue)";
    panel.message = @"Choose the .cue file for the PAL disc (SCES-01564).";

    [panel beginWithCompletionHandler:^(NSModalResponse result) {
        if (result == NSModalResponseOK && panel.URL) {
            [self->_gameVC loadDiscAtPath:panel.URL.path];
        }
    }];
}

@end
