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

#include "cocoa_platform.h"

#include "cocoa_window.h"

#import <Cocoa/Cocoa.h>

namespace vne::xwin {
namespace {

/** AppKit's y grows upwards from the bottom of the primary screen; ours grows down from its top. */
WindowBounds toBounds(NSRect rect, CGFloat primary_height) {
    WindowBounds bounds;
    bounds.position = {static_cast<int32_t>(rect.origin.x), static_cast<int32_t>(primary_height - NSMaxY(rect))};
    bounds.size = {static_cast<uint32_t>(rect.size.width), static_cast<uint32_t>(rect.size.height)};
    return bounds;
}

}  // namespace

// -------------------------------------------------------------------------------------------------
// Events
// -------------------------------------------------------------------------------------------------

void CocoaPlatform::pumpEvents() {
    @autoreleasepool {
        for (;;) {
            NSEvent* event = [NSApp nextEventMatchingMask:NSEventMaskAny
                                                untilDate:[NSDate distantPast]
                                                   inMode:NSDefaultRunLoopMode
                                                  dequeue:YES];
            if (event == nil) {
                break;
            }
            [NSApp sendEvent:event];
        }
    }
}

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

bool CocoaPlatform::connect(std::string& error) {
    if (![NSThread isMainThread]) {
        error = "AppKit windows must be managed from the main thread.";
        return false;
    }
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    return true;
}

void CocoaPlatform::disconnect() {}

std::unique_ptr<INativeWindow> CocoaPlatform::createWindow(WindowController& controller) {
    return std::make_unique<CocoaNativeWindow>(controller);
}

// -------------------------------------------------------------------------------------------------
// Setters
// -------------------------------------------------------------------------------------------------

void CocoaPlatform::focusWindow(INativeWindow& window) {
    static_cast<CocoaNativeWindow&>(window).activate();
}

void CocoaPlatform::setClipboardText(const std::string& utf8_text) {
    NSPasteboard* pasteboard = [NSPasteboard generalPasteboard];
    [pasteboard clearContents];
    NSString* text = [NSString stringWithUTF8String:utf8_text.c_str()];
    if (text != nil) {  // nil for text that is not valid UTF-8
        [pasteboard setString:text forType:NSPasteboardTypeString];
    }
}

std::string CocoaPlatform::clipboardText() {
    NSString* text = [[NSPasteboard generalPasteboard] stringForType:NSPasteboardTypeString];
    const char* utf8 = text.UTF8String;
    return utf8 != nullptr ? std::string(utf8) : std::string{};
}

// -------------------------------------------------------------------------------------------------
// Getters
// -------------------------------------------------------------------------------------------------

WindowAPI CocoaPlatform::api() const noexcept {
    return WindowAPI::eCocoaWindow;
}

std::string CocoaPlatform::info() const {
    return "macOS / AppKit";
}

WindowCapabilities CocoaPlatform::capabilities() const {
    WindowCapabilities capabilities;
    capabilities.multiple_windows = true;
    capabilities.monitors = true;
    capabilities.position = true;
    capabilities.resize = true;
    capabilities.resizable = true;
    capabilities.decorations = true;
    capabilities.hide = true;
    capabilities.minimize = true;
    capabilities.maximize = true;
    capabilities.fullscreen = true;
    capabilities.always_on_top = true;
    capabilities.transparency = true;
    capabilities.cursor = true;
    capabilities.clipboard = true;
    capabilities.text_input = true;
    return capabilities;  // no icon: macOS windows have none of their own
}

std::vector<MonitorInfo> CocoaPlatform::monitors() const {
    std::vector<MonitorInfo> monitors;
    NSArray<NSScreen*>* screens = NSScreen.screens;
    const CGFloat primary_height = screens.count > 0 ? screens[0].frame.size.height : 0.0;
    for (NSScreen* screen in screens) {
        MonitorInfo monitor;
        if (@available(macOS 10.15, *)) {
            const char* name = screen.localizedName.UTF8String;
            monitor.name = name != nullptr ? name : "";
        }
        if (@available(macOS 12.0, *)) {
            monitor.refresh_rate_hz = static_cast<uint32_t>(screen.maximumFramesPerSecond);
        }
        monitor.bounds = toBounds(screen.frame, primary_height);
        monitor.work_area = toBounds(screen.visibleFrame, primary_height);
        monitor.dpi_scale = static_cast<float>(screen.backingScaleFactor);
        monitor.index = static_cast<uint32_t>(monitors.size());
        monitor.is_primary = monitor.index == 0U;
        monitors.push_back(std::move(monitor));
    }
    return monitors;
}

}  // namespace vne::xwin
