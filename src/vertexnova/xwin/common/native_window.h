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

/** @file native_window.h The OS half of one window. */

#include "vertexnova/xwin/native_window_handle.h"
#include "vertexnova/xwin/window_descriptor.h"
#include "vertexnova/xwin/xwin_types.h"

#include <cstdint>
#include <span>
#include <string>

namespace vne::xwin {

/**
 * @brief Operating-system calls for one window. Every rule lives in WindowController.
 *
 * A backend reports what the window system did through the WindowController it was constructed with and
 * keeps no second copy of window state. WindowController only calls a setter when the platform's
 * WindowCapabilities claims the feature, so the others stay empty. The destructor calls destroy().
 */
class INativeWindow {
   public:
    INativeWindow() = default;
    virtual ~INativeWindow() = default;

    INativeWindow(const INativeWindow&) = delete;
    INativeWindow& operator=(const INativeWindow&) = delete;
    INativeWindow(INativeWindow&&) = delete;
    INativeWindow& operator=(INativeWindow&&) = delete;

    // -- Lifecycle --------------------------------------------------------------------------------

    /**
     * @brief Creates the OS window without showing it, and reports its geometry to the controller.
     *
     * Reads title, size, position, decorated, transparent, focused and platform_data; the controller
     * applies everything else through the setters afterwards.
     */
    [[nodiscard]] virtual bool create(const WindowDescriptor& descriptor, std::string& error) = 0;
    /** @brief Releases the OS window. May be called again. The object itself stays alive. */
    virtual void destroy() = 0;
    virtual void show() = 0;
    virtual void hide() = 0;

    // -- Setters ----------------------------------------------------------------------------------

    virtual void setTitle(const std::string& utf8_title) = 0;
    /** @brief Handles every WindowMode; report the result with WindowController::notifyMode(). */
    virtual void setMode(WindowMode mode, uint32_t monitor) = 0;
    virtual void setPosition(int32_t x, int32_t y) = 0;
    virtual void setSize(uint32_t width, uint32_t height) = 0;
    virtual void setLimits(const WindowLimits& limits) = 0;
    virtual void setResizable(bool enabled) = 0;
    virtual void setAlwaysOnTop(bool enabled) = 0;
    virtual void setCursor(WindowCursor cursor) = 0;
    /** @brief @p rgba holds exactly width * height * 4 bytes. */
    virtual void setIcon(std::span<const uint8_t> rgba, uint32_t width, uint32_t height) = 0;
    virtual void minimize() = 0;
    /** @brief Undoes minimize(). Leaving other modes goes through setMode(). */
    virtual void restore() = 0;

    // -- Getters ----------------------------------------------------------------------------------

    [[nodiscard]] virtual NativeWindowHandle nativeHandle() const = 0;
};

}  // namespace vne::xwin
