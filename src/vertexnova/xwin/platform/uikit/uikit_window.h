#pragma once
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

/** @file uikit_window.h One UIWindow. Plain C++, so that the objects are held as bridge pointers. */

#include "common/native_window.h"

#include <string>

namespace vne::xwin {

class WindowController;

/**
 * @brief A UIWindow whose root view is the render surface (CAMetalLayer), sized by UIKit.
 *
 * Hosts may adopt handle.ui_window into their scene delegate.
 */
class UIKitNativeWindow final : public INativeWindow {
   public:
    explicit UIKitNativeWindow(WindowController& controller) noexcept;
    ~UIKitNativeWindow() override;

    [[nodiscard]] bool create(const WindowDescriptor& descriptor, std::string& error) override;
    void destroy() override;
    void show() override;
    void hide() override {}

    void setTitle(const std::string& /*utf8_title*/) override {}
    void setMode(WindowMode /*mode*/, uint32_t /*monitor*/) override {}
    void setPosition(int32_t /*x*/, int32_t /*y*/) override {}
    void setSize(uint32_t /*width*/, uint32_t /*height*/) override {}
    void setLimits(const WindowLimits& /*limits*/) override {}
    void setResizable(bool /*enabled*/) override {}
    void setAlwaysOnTop(bool /*enabled*/) override {}
    void setCursor(WindowCursor /*cursor*/) override {}
    void setIcon(std::span<const uint8_t> /*rgba*/, uint32_t /*width*/, uint32_t /*height*/) override {}
    void minimize() override {}
    void restore() override {}

    [[nodiscard]] NativeWindowHandle nativeHandle() const override;

    // Used by the UIKit view
    [[nodiscard]] WindowController& controller() const noexcept { return controller_; }

   private:
    WindowController& controller_;
    void* ui_view_ = nullptr;
    void* ui_window_ = nullptr;
};

}  // namespace vne::xwin
