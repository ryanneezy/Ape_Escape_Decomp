/* main.m: iOS app entry point (T50). */
#import <UIKit/UIKit.h>
#import "AppDelegate.h"

int main(int argc, char *argv[]) {
    @autoreleasepool {
        NSLog(@"ApeEscape: main() entered");
        int r = UIApplicationMain(argc, argv, nil, NSStringFromClass([AppDelegate class]));
        NSLog(@"ApeEscape: UIApplicationMain returned %d", r);
        return r;
    }
}
