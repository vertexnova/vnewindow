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

/** @file android_window.h One ANativeWindow, supplied by the host. */

#include "common/native_window.h"

#include <memory>
#include <string>

struct ANativeWindow;

namespace vne::xwin {

class WindowController;

/**
 * @brief The render surface passed in WindowDescriptor::platform_data.
 *
 * A reference is held until destroy(), so the handle stays valid while a renderer shuts down. Sizes
 * are pixels of the surface.
 */
class AndroidNativeWindow final : public INativeWindow {
   public:
    explicit AndroidNativeWindow(WindowController& controller) noexcept;
    ~AndroidNativeWindow() override = default;

    [[nodiscard]] bool create(const WindowDescriptor& descriptor, std::string& error) override;
    void destroy() override;
    void show() override {}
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

   private:
    struct Release {
        void operator()(ANativeWindow* window) const noexcept;
    };

    WindowController& controller_;
    std::unique_ptr<ANativeWindow, Release> surface_;
};

}  // namespace vne::xwin
