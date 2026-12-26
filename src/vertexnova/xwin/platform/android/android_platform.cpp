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

#include "android_platform.h"

#include "android_window.h"

namespace vne::xwin {

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

std::unique_ptr<INativeWindow> AndroidPlatform::createWindow(WindowController& controller) {
    return std::make_unique<AndroidNativeWindow>(controller);
}

// -------------------------------------------------------------------------------------------------
// Getters
// -------------------------------------------------------------------------------------------------

WindowAPI AndroidPlatform::api() const noexcept {
    return WindowAPI::eAndroidSurfaceWindow;
}

std::string AndroidPlatform::info() const {
    return "Android / ANativeWindow";
}

WindowCapabilities AndroidPlatform::capabilities() const {
    // One surface; the system decides its size and place.
    return WindowCapabilities{};
}

}  // namespace vne::xwin
