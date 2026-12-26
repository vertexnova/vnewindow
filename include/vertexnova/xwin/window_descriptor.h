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

/** @file window_descriptor.h Creation-time settings for a window. */

#include "vertexnova/xwin/input_mapping.h"
#include "vertexnova/xwin/monitor_info.h"
#include "vertexnova/xwin/xwin_types.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>

namespace vne::xwin {

inline constexpr uint32_t kDefaultWindowWidth = 800U;
inline constexpr uint32_t kDefaultWindowHeight = 600U;
inline constexpr int32_t kDefaultWindowPosX = 100;
inline constexpr int32_t kDefaultWindowPosY = 100;

struct WindowDescriptor {
    std::string title = "VneXWin";
    WindowSize size = {kDefaultWindowWidth, kDefaultWindowHeight};
    WindowPosition position = {kDefaultWindowPosX, kDefaultWindowPosY};
    WindowMode mode = WindowMode::eWindowed;
    uint32_t monitor = kCurrentMonitor;  ///< Monitor to cover when `mode` is eFullscreen or eBorderless
    bool resizable = true;
    bool decorated = true;
    bool always_on_top = false;
    bool visible = true;
    bool focused = true;
    bool transparent = false;  ///< Show the desktop where the renderer writes alpha < 1; fixed at creation
    WindowCursor cursor = WindowCursor::eNormal;
    WindowLimits limits;

    /** Native object supplied by the host: ANativeWindow* on Android, UIWindowScene* on iOS and
     *  visionOS. Unused elsewhere. */
    void* platform_data = nullptr;

    bool enable_events = true;  ///< Push this window's events to vne::events::EventManager
    bool enable_input = true;   ///< Mirror this window's input into vne::events::Input

    /** Optional per-window native -> vne::events mapping. Shared, so copies of the descriptor stay valid. */
    std::shared_ptr<WindowInputMapping> input_mapping;

    /**
     * Called on the window-owning thread from inside the OS's modal live-resize loop: after each
     * size change while the user drags an edge, and at display rate while they hold still.
     *
     * The application's own event pump does not run during that loop (AppKit's tracking loop,
     * Win32's size/move loop), so without this hook nothing can react until the mouse is released
     * and the frame then snaps to the new size. Hosts use it to publish the new size and, when
     * rendering on that same thread, to draw a frame.
     *
     * May open, close and remove windows. Must not call WindowManager::processEvents(). Optional;
     * macOS and Win32 call it, other platforms have no modal resize loop.
     */
    std::function<void()> on_live_resize;

    WindowDescriptor() = default;

    WindowDescriptor(std::string in_title, uint32_t width, uint32_t height)
        : title(std::move(in_title))
        , size({width, height}) {}

    WindowDescriptor(std::string in_title,
                     const WindowSize& in_size,
                     WindowMode in_mode = WindowMode::eWindowed,
                     bool in_resizable = true,
                     bool in_decorated = true)
        : title(std::move(in_title))
        , size(in_size)
        , mode(in_mode)
        , resizable(in_resizable)
        , decorated(in_decorated) {}
};

}  // namespace vne::xwin
