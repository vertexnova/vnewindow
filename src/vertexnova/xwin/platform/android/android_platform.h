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

#include "common/native_platform.h"

#include <string>
#include <vector>

namespace vne::xwin {

/**
 * @brief The Android activity: one window on the surface the host supplies.
 *
 * The activity owns the event loop, so there is nothing to pump. The host hands input and window
 * callbacks to the Window through vertexnova/xwin/android/android_bridge.h, and application lifecycle
 * through WindowManager::notifyApplicationLifecycle().
 */
class AndroidPlatform final : public INativePlatform {
   public:
    [[nodiscard]] bool connect(std::string& /*error*/) override { return true; }
    void disconnect() override {}
    [[nodiscard]] std::unique_ptr<INativeWindow> createWindow(WindowController& controller) override;
    void pumpEvents() override {}
    void focusWindow(INativeWindow& /*window*/) override {}

    void setClipboardText(const std::string& /*utf8_text*/) override {}
    [[nodiscard]] std::string clipboardText() override { return {}; }

    [[nodiscard]] WindowAPI api() const noexcept override;
    [[nodiscard]] std::string info() const override;
    [[nodiscard]] WindowCapabilities capabilities() const override;
    [[nodiscard]] std::vector<MonitorInfo> monitors() const override { return {}; }
};

}  // namespace vne::xwin
