/* main.m: macOS app entry point (T22).
 * Programmatic app launch — no xib needed. */
#import <Cocoa/Cocoa.h>
#import "AppDelegate.h"

static void createMainMenu(void) {
    NSMenu *mainMenu = [[NSMenu alloc] init];
    NSMenuItem *appMenuItem = [[NSMenuItem alloc] init];
    [mainMenu addItem:appMenuItem];

    NSMenu *appMenu = [[NSMenu alloc] init];
    [appMenu addItemWithTitle:@"About Ape Escape" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
    [appMenu addItem:[NSMenuItem separatorItem]];
    [appMenu addItemWithTitle:@"Quit Ape Escape" action:@selector(terminate:) keyEquivalent:@"q"];
    appMenuItem.submenu = appMenu;

    NSMenuItem *fileMenuItem = [[NSMenuItem alloc] init];
    [mainMenu addItem:fileMenuItem];
    NSMenu *fileMenu = [[NSMenu alloc] initWithTitle:@"File"];
    [fileMenu addItemWithTitle:@"Open Disc Image…" action:@selector(openDiscImage:) keyEquivalent:@"o"];
    fileMenuItem.submenu = fileMenu;

    [NSApp setMainMenu:mainMenu];
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        NSApplication *app = [NSApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];

        ApeEscapeAppDelegate *delegate = [[ApeEscapeAppDelegate alloc] init];
        app.delegate = delegate;

        createMainMenu();

        [app run];
        return 0;
    }
}
