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

/** @file native_platform.h The OS half of a window manager. */

#include "vertexnova/xwin/monitor_info.h"
#include "vertexnova/xwin/window_capabilities.h"
#include "vertexnova/xwin/xwin_types.h"

#include "common/native_window.h"

#include <memory>
#include <string>
#include <vector>

namespace vne::xwin {

class WindowController;

/** @brief Connection to one window system. */
class INativePlatform {
   public:
    INativePlatform() = default;
    virtual ~INativePlatform() = default;

    INativePlatform(const INativePlatform&) = delete;
    INativePlatform& operator=(const INativePlatform&) = delete;
    INativePlatform(INativePlatform&&) = delete;
    INativePlatform& operator=(INativePlatform&&) = delete;

    // -- Lifecycle --------------------------------------------------------------------------------

    [[nodiscard]] virtual bool connect(std::string& error) = 0;
    /** @brief Every window has been destroyed before this. May be called again. */
    virtual void disconnect() = 0;
    [[nodiscard]] virtual std::unique_ptr<INativeWindow> createWindow(WindowController& controller) = 0;
    /** @brief Dispatches pending OS events to the windows. Never blocks. */
    virtual void pumpEvents() = 0;
    virtual void focusWindow(INativeWindow& window) = 0;

    // -- System -----------------------------------------------------------------------------------

    virtual void setClipboardText(const std::string& utf8_text) = 0;
    [[nodiscard]] virtual std::string clipboardText() = 0;

    // -- Getters ----------------------------------------------------------------------------------

    [[nodiscard]] virtual WindowAPI api() const noexcept = 0;
    [[nodiscard]] virtual std::string info() const = 0;
    [[nodiscard]] virtual WindowCapabilities capabilities() const = 0;
    [[nodiscard]] virtual std::vector<MonitorInfo> monitors() const = 0;
};

}  // namespace vne::xwin
