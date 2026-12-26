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

#include "android_window.h"

#include "common/window_controller.h"

#include <android/native_window.h>

#include <cstdint>

namespace vne::xwin {

void AndroidNativeWindow::Release::operator()(ANativeWindow* window) const noexcept {
    ANativeWindow_release(window);
}

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

AndroidNativeWindow::AndroidNativeWindow(WindowController& controller) noexcept
    : controller_(controller) {}

bool AndroidNativeWindow::create(const WindowDescriptor& descriptor, std::string& error) {
    auto* window = static_cast<ANativeWindow*>(descriptor.platform_data);
    if (window == nullptr) {
        error = "Android needs WindowDescriptor::platform_data set to the ANativeWindow*.";
        return false;
    }
    ANativeWindow_acquire(window);
    surface_.reset(window);

    const int32_t width = ANativeWindow_getWidth(window);
    const int32_t height = ANativeWindow_getHeight(window);
    if (width > 0 && height > 0) {
        const WindowSize size{static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
        controller_.notifyResize(size, size);
    }
    controller_.notifyMode(WindowMode::eFullscreen);
    return true;
}

void AndroidNativeWindow::destroy() {
    surface_.reset();
}

// -------------------------------------------------------------------------------------------------
// Getters
// -------------------------------------------------------------------------------------------------

NativeWindowHandle AndroidNativeWindow::nativeHandle() const {
    NativeWindowHandle handle{};
    handle.api = WindowAPI::eAndroidSurfaceWindow;
    handle.a_native_window = surface_.get();
    return handle;
}

}  // namespace vne::xwin
