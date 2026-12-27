/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   May 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

/**
 * @file main.mm
 *
 * UIKit entry point for iOS and visionOS. vne_add_example() adds this file on those platforms.
 * UIApplicationMain() runs the event loop; ExampleSceneDelegate ticks each frame from a
 * CADisplayLink.
 */

#import "app_delegate.h"

#import <UIKit/UIKit.h>

int main(int argc, char* argv[]) {
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil, NSStringFromClass([ExampleAppDelegate class]));
    }
}
