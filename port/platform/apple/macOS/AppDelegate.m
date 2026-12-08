/* AppDelegate.m: macOS app delegate — window, game lifecycle, disc picker (T22). */
#import "AppDelegate.h"
#import "GameViewController.h"
#import <Cocoa/Cocoa.h>

@implementation ApeEscapeAppDelegate {
    NSWindow *_window;
    GameViewController *_gameVC;
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    /* Create window: 3:2 at 2x (768x512 for PAL 384x256). */
    NSRect frame = NSMakeRect(100, 100, 768, 512);
    NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                              NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
    _window = [[NSWindow alloc] initWithContentRect:frame
                                          styleMask:style
                                            backing:NSBackingStoreBuffered
                                              defer:NO];
    _window.title = @"Ape Escape";
    _window.minSize = NSMakeSize(384, 256);

    _window.restorable = NO;

    _gameVC = [[GameViewController alloc] init];
    _window.contentViewController = _gameVC;
    [_window center];
    [_window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];

    /* Auto-detect disc image, fall back to file picker. */
    NSString *disc = [self findDiscImage];
    fprintf(stderr, "ApeEscape: findDiscImage returned: %s\n",
            disc ? [disc UTF8String] : "(nil)");
    if (disc) {
        [_gameVC loadDiscAtPath:disc];
    } else {
        [self openDiscImage:nil];
    }
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    return YES;
}

- (NSString *)findDiscImage {
    NSFileManager *fm = [NSFileManager defaultManager];
    NSString *exe = [[NSBundle mainBundle] executablePath];
    /* .app/Contents/MacOS/ApeEscape → .app → build/native → build → repo root */
    NSString *appDir = [[[exe stringByDeletingLastPathComponent]
                          stringByDeletingLastPathComponent]
                         stringByDeletingLastPathComponent];
    NSString *repoRoot = [[[appDir stringByDeletingLastPathComponent]
                             stringByDeletingLastPathComponent]
                            stringByDeletingLastPathComponent];
    NSString *parentDir = [repoRoot stringByDeletingLastPathComponent];

    NSArray<NSString *> *candidates = @[
        [repoRoot stringByAppendingPathComponent:@"Ape Escape (Europe)/Ape Escape (Europe).cue"],
        [repoRoot stringByAppendingPathComponent:@"Ape Escape (Europe).cue"],
        [parentDir stringByAppendingPathComponent:@"Ape Escape (Europe).cue"],
        [parentDir stringByAppendingPathComponent:@"Ape Escape (Europe)/Ape Escape (Europe).cue"],
        @"Ape Escape (Europe)/Ape Escape (Europe).cue",
        @"Ape Escape (Europe).cue",
    ];

    for (NSString *path in candidates) {
        if ([fm fileExistsAtPath:path]) return path;
    }
    return nil;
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
