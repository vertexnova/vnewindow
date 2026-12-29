#pragma once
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

/** @file native_backend.h Connects to a native window system. Only for the per-backend test executables. */

#include "vertexnova/xwin/window_factory.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>

namespace vne::xwin::test {

/** @brief Short name used in VNE_XWIN_REQUIRE_BACKENDS. */
inline std::string backendName(WindowAPI api) {
    switch (api) {
        case WindowAPI::eNullWindow:
            return "null";
        case WindowAPI::eWin32Window:
            return "win32";
        case WindowAPI::eCocoaWindow:
            return "cocoa";
        case WindowAPI::eX11Window:
            return "x11";
        case WindowAPI::eWaylandWindow:
            return "wayland";
        case WindowAPI::eWasmWindow:
            return "wasm";
        case WindowAPI::eIosUikitWindow:
            return "uikit";
        case WindowAPI::eAndroidSurfaceWindow:
            return "android";
        default:
            return "other";
    }
}

/**
 * @brief True when VNE_XWIN_REQUIRE_BACKENDS (comma separated, e.g. "x11,wayland") names the backend.
 *
 * CI sets it, so that a display that failed to start is an error and not a skipped test.
 */
inline bool isBackendRequired(WindowAPI api) {
    const char* value = std::getenv("VNE_XWIN_REQUIRE_BACKENDS");
    const std::string list = "," + std::string(value != nullptr ? value : "") + ",";
    return list.find("," + backendName(api) + ",") != std::string::npos;
}

/** @brief Fixture base with a connected manager; skips, or fails if required, without a display. */
class NativeBackendTest : public ::testing::Test {
   protected:
    void connect(WindowAPI api) {
        manager_ = WindowFactory::createWindowManager(api);
        if (!manager_ && isBackendRequired(api)) {
            FAIL() << backendName(api) << " is required: " << WindowFactory::getLastError();
        }
        if (!manager_) {
            GTEST_SKIP() << WindowFactory::getLastError();
        }
    }

    /** Hidden windows, so that running the tests on a desktop does not disturb it. */
    [[nodiscard]] static WindowDescriptor hiddenWindow(const std::string& title = "vnexwin-test") {
        WindowDescriptor descriptor(title, 64U, 48U);
        descriptor.visible = false;
        descriptor.focused = false;
        return descriptor;
    }

    std::shared_ptr<WindowManager> manager_;
};

}  // namespace vne::xwin::test
