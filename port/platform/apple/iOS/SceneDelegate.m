/* SceneDelegate.m: iOS scene delegate (T50). */
#import "SceneDelegate.h"
#import "GameViewController.h"
#import <AVFoundation/AVFoundation.h>

@implementation SceneDelegate

- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session
      options:(UISceneConnectionOptions *)connectionOptions {
    NSLog(@"ApeEscape: scene willConnectToSession");

    UIWindowScene *windowScene = (UIWindowScene *)scene;
    self.window = [[UIWindow alloc] initWithWindowScene:windowScene];

    GameViewController *gvc = [[GameViewController alloc] init];
    UINavigationController *nav = [[UINavigationController alloc]
                                   initWithRootViewController:gvc];
    nav.navigationBarHidden = YES;
    self.window.rootViewController = nav;
    [self.window makeKeyAndVisible];

    NSLog(@"ApeEscape: scene ready, window visible");
}

- (void)sceneWillResignActive:(UIScene *)scene {
    [[NSNotificationCenter defaultCenter]
     postNotificationName:@"ApeEscapePause" object:nil];
}

- (void)sceneDidBecomeActive:(UIScene *)scene {
    [[NSNotificationCenter defaultCenter]
     postNotificationName:@"ApeEscapeResume" object:nil];
}

@end
