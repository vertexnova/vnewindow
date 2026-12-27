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

#import "scene_delegate.h"

#include "common/example.h"
#include "common/example_log.h"
#include "common/example_runner.h"

#include "vertexnova/xwin/native_window_handle.h"

#include <memory>

#import <QuartzCore/QuartzCore.h>

@implementation ExampleSceneDelegate {
    std::unique_ptr<vne::xwin::examples::ExampleRunner> _runner;
    CADisplayLink* _displayLink;
    BOOL _isShutDown;
}

- (void)scene:(UIScene*)scene
    willConnectToSession:(UISceneSession*)session
                 options:(UISceneConnectionOptions*)connectionOptions {
    (void)session;
    (void)connectionOptions;
    _isShutDown = NO;

    _runner = std::make_unique<vne::xwin::examples::ExampleRunner>(createExample());
    if ([scene isKindOfClass:[UIWindowScene class]]) {
        _runner->setPlatformData((__bridge void*)static_cast<UIWindowScene*>(scene));
    }

    if (!_runner->initialize()) {
        VNE_LOG_ERROR << "[UIKit] ExampleRunner::initialize() failed";
        _runner.reset();
        return;
    }

    // The window library created the UIWindow and bound it to this scene already.
    if (vne::xwin::Window* xwin_window = _runner->window(); xwin_window != nullptr) {
        const vne::xwin::NativeWindowHandle handle = xwin_window->getNativeHandle();
        UIWindow* window = (__bridge UIWindow*)handle.ui_window;
        if (window != nil) {
            self.window = window;
            [self.window makeKeyAndVisible];
        }
    }

    _displayLink = [CADisplayLink displayLinkWithTarget:self selector:@selector(onDisplayLink:)];
    [_displayLink addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

- (void)onDisplayLink:(CADisplayLink*)displayLink {
    (void)displayLink;
    if (_isShutDown || !_runner) {
        return;
    }
    @autoreleasepool {
        if (!_runner->tick()) {
            [self shutdownRunner];
        }
    }
}

- (void)sceneDidDisconnect:(UIScene*)scene {
    (void)scene;
    [self shutdownRunner];
}

- (void)sceneWillResignActive:(UIScene*)scene {
    (void)scene;
    _displayLink.paused = YES;
    // Directly, not through the event queue: ticks stop now, so a queued event would arrive late.
    if (_runner) {
        _runner->pause();
    }
}

- (void)sceneDidBecomeActive:(UIScene*)scene {
    (void)scene;
    if (_runner) {
        _runner->resume();
    }
    _displayLink.paused = NO;
}

- (void)shutdownRunner {
    if (_isShutDown) {
        return;
    }
    _isShutDown = YES;
    [_displayLink invalidate];
    _displayLink = nil;
    if (_runner) {
        _runner->shutdown();
        _runner.reset();
    }
}

@end
