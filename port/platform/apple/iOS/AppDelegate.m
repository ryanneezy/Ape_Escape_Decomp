/* AppDelegate.m: iOS app delegate (T50). */
#import "AppDelegate.h"
#import "GameViewController.h"
#import <AVFoundation/AVFoundation.h>

@implementation AppDelegate

- (BOOL)application:(UIApplication *)application
    didFinishLaunchingWithOptions:(NSDictionary *)launchOptions {

    /* Audio session: playback category so game audio continues alongside
     * other apps if the user wants, and survives interruptions. */
    NSError *err = nil;
    [[AVAudioSession sharedInstance] setCategory:AVAudioSessionCategoryPlayback
                                           error:&err];
    if (err) NSLog(@"ApeEscape: audio session category error: %@", err);
    [[AVAudioSession sharedInstance] setActive:YES error:&err];
    if (err) NSLog(@"ApeEscape: audio session activate error: %@", err);

    self.window = [[UIWindow alloc] initWithFrame:[UIScreen mainScreen].bounds];
    GameViewController *gvc = [[GameViewController alloc] init];
    UINavigationController *nav = [[UINavigationController alloc]
                                   initWithRootViewController:gvc];
    nav.navigationBarHidden = YES;
    self.window.rootViewController = nav;
    [self.window makeKeyAndVisible];

    return YES;
}

- (void)applicationWillResignActive:(UIApplication *)application {
    [[NSNotificationCenter defaultCenter]
     postNotificationName:@"ApeEscapePause" object:nil];
}

- (void)applicationDidBecomeActive:(UIApplication *)application {
    [[NSNotificationCenter defaultCenter]
     postNotificationName:@"ApeEscapeResume" object:nil];
}

@end
