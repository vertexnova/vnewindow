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

/**
 * @file example.cpp
 *
 * 01_hello_xwin - The smallest vne::xwin example.
 *
 * Opens a native window for the current platform (Cocoa on macOS, UIKit on iOS, X11 or Wayland on
 * Linux, Win32 on Windows) and logs build and version information. With the null backend on CI the
 * runner completes one smoke cycle and exits.
 */

#include "common/example.h"
#include "common/example_log.h"

#include "vertexnova/xwin/window_factory.h"
#include "vertexnova/xwin/xwin_types.h"
#include "vertexnova/xwin/xwin_version.h"

#include <memory>

namespace {

class HelloXwinExample final : public vne::xwin::examples::IExample {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        return {.title = "01 Hello VneXWin", .width = 800U, .height = 600U};
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& /*manager*/) override {
        VNE_LOG_INFO << "vne::xwin build: " << vne::xwin::WindowFactory::getBuildInfo();
        VNE_LOG_INFO << "Version        : " << vne::xwin::libraryVersion();
        VNE_LOG_INFO << "Selected API   : " << vne::xwin::toString(window.getWindowAPI());
        VNE_LOG_INFO << "Window size    : " << window.getWidth() << "x" << window.getHeight();
        VNE_LOG_INFO << "DPI scale      : " << window.getDpiScale();
        VNE_LOG_INFO << "Press ESC or close the window to exit.";
        return true;
    }
};

}  // namespace

std::unique_ptr<vne::xwin::examples::IExample> createExample() {
    return std::make_unique<HelloXwinExample>();
}
