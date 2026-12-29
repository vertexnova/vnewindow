/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   December 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

/* The host of vnexwin_uikit_tests. UIKit windows need a running application with a window scene, so GoogleTest runs
 * on the main thread once the scene is active. The result is printed as VNE_XWIN_TEST_EXIT=<code>: the simulator
 * does not hand the exit code of an app back, and tests/uikit/run_in_simulator.py reads it from the output. */

#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#import <UIKit/UIKit.h>

@interface VneXWinTestAppDelegate : UIResponder <UIApplicationDelegate>
@end

@implementation VneXWinTestAppDelegate
- (UISceneConfiguration*)application:(UIApplication*)application
    configurationForConnectingSceneSession:(UISceneSession*)session
                                   options:(UISceneConnectionOptions*)options {
    (void)application;
    (void)options;
    return [[UISceneConfiguration alloc] initWithName:@"Default Configuration" sessionRole:session.role];
}
@end

@interface VneXWinTestSceneDelegate : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow* window;
@end

@implementation VneXWinTestSceneDelegate {
    BOOL _hasRun;
}

- (void)sceneDidBecomeActive:(UIScene*)scene {
    (void)scene;
    if (_hasRun) {
        return;
    }
    _hasRun = YES;
    // Not inside the callback: the tests make windows in this scene and run the run loop.
    dispatch_async(dispatch_get_main_queue(), ^{
      std::vector<std::string> arguments;
      for (NSString* argument in NSProcessInfo.processInfo.arguments) {
          arguments.emplace_back(argument.UTF8String);
      }
      std::vector<char*> argv;
      for (std::string& argument : arguments) {
          argv.push_back(argument.data());
      }
      int argc = static_cast<int>(argv.size());
      testing::InitGoogleTest(&argc, argv.data());
      const int result = RUN_ALL_TESTS();
      std::printf("VNE_XWIN_TEST_EXIT=%d\n", result);
      std::fflush(stdout);
      std::exit(result);
    });
}
@end

int main(int argc, char* argv[]) {
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil, NSStringFromClass([VneXWinTestAppDelegate class]));
    }
}
