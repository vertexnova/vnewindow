#pragma once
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
 * @file scene_delegate.h
 *
 * Window scene delegate for iOS and visionOS. Owns the ExampleRunner and the CADisplayLink that
 * ticks it, and adopts the UIWindow the window library creates in scene:willConnectToSession:.
 */

#import <UIKit/UIKit.h>

@interface ExampleSceneDelegate : UIResponder <UIWindowSceneDelegate>

@property(strong, nonatomic) UIWindow* window;

@end
