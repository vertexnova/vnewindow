/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   April 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

#include "uikit_platform.h"

#include "uikit_main_sync.h"
#include "uikit_window.h"

#include "event_emitter.h"

#import <UIKit/UIKit.h>

namespace vne::xwin {

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

UIKitPlatform::~UIKitPlatform() {
    disconnect();
}

bool UIKitPlatform::connect(std::string& /*error*/) {
    // Lifecycle belongs to the process, so it is watched here and goes out once. A renderer needs
    // eResume in particular: its drawable does not survive the background.
    NSNotificationCenter* center = NSNotificationCenter.defaultCenter;
    const auto observe = ^id(NSNotificationName name, ApplicationLifecycle transition) {
      return [center addObserverForName:name
                                 object:nil
                                  queue:NSOperationQueue.mainQueue
                             usingBlock:^(NSNotification* note) {
                               (void)note;
                               EventEmitter::applicationLifecycle(transition);
                             }];
    };
    NSArray* observers = @[
        observe(UIApplicationDidEnterBackgroundNotification, ApplicationLifecycle::ePause),
        observe(UIApplicationWillEnterForegroundNotification, ApplicationLifecycle::eResume),
        observe(UIApplicationDidReceiveMemoryWarningNotification, ApplicationLifecycle::eLowMemory)
    ];
    observers_ = (__bridge_retained void*)observers;
    return true;
}

void UIKitPlatform::disconnect() {
    if (observers_ == nullptr) {
        return;
    }
    NSArray* observers = (__bridge_transfer NSArray*)observers_;
    observers_ = nullptr;
    for (id observer in observers) {
        [NSNotificationCenter.defaultCenter removeObserver:observer];
    }
}

std::unique_ptr<INativeWindow> UIKitPlatform::createWindow(WindowController& controller) {
    return std::make_unique<UIKitNativeWindow>(controller);
}

// -------------------------------------------------------------------------------------------------
// Setters
// -------------------------------------------------------------------------------------------------

void UIKitPlatform::focusWindow(INativeWindow& window) {
    static_cast<UIKitNativeWindow&>(window).show();
}

// -------------------------------------------------------------------------------------------------
// Getters
// -------------------------------------------------------------------------------------------------

WindowAPI UIKitPlatform::api() const noexcept {
    return WindowAPI::eIosUikitWindow;
}

std::string UIKitPlatform::info() const {
    return "iOS / UIKit";
}

WindowCapabilities UIKitPlatform::capabilities() const {
    // The app has one window, and the system decides its size and place.
    WindowCapabilities capabilities;
#if !defined(VNE_PLATFORM_VISIONOS)
    capabilities.monitors = true;
#endif
    return capabilities;
}

std::vector<MonitorInfo> UIKitPlatform::monitors() const {
    std::vector<MonitorInfo> monitors;
#if !defined(VNE_PLATFORM_VISIONOS)
    __block MonitorInfo monitor;
    uikitRunOnMainSync(^{
      UIScreen* screen = UIScreen.mainScreen;
      monitor.name = "screen";
      monitor.bounds.size = {static_cast<uint32_t>(screen.bounds.size.width),
                             static_cast<uint32_t>(screen.bounds.size.height)};
      monitor.work_area = monitor.bounds;
      monitor.dpi_scale = static_cast<float>(screen.scale);
      monitor.refresh_rate_hz = static_cast<uint32_t>(screen.maximumFramesPerSecond);
      monitor.is_primary = true;
    });
    monitors.push_back(monitor);
#endif
    return monitors;
}

}  // namespace vne::xwin
