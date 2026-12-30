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

/** @file xwin_types.h Shared enums and plain structs for windows, geometry and input. */

#include <cstdint>

namespace vne::xwin {

/**
 * @brief Window system behind a WindowManager.
 *
 * Enumerators use `e` + PascalCase with explicit underlying values (VertexNova coding guidelines).
 */
enum class WindowAPI {
    eNullWindow = 0,  // Headless; always available for tests and CI

    eWin32Window = 20,
    eCocoaWindow = 21,
    eX11Window = 30,
    eWaylandWindow = 31,

    eIosUikitWindow = 40,  // iOS, visionOS, and tvOS (UIKit)
    eAndroidSurfaceWindow = 50,

    eWebWindow = 60,  // Browser canvas (Emscripten)
};

/** @brief How a window occupies the screen. */
enum class WindowMode {
    eWindowed = 0,    // Normal window with a restorable size and position
    eFullscreen = 1,  // The window system's own fullscreen mode
    eBorderless = 2,  // Undecorated and covering one monitor, without entering native fullscreen
    eMaximized = 3
};

enum class WindowCursor {
    eNormal = 0,
    eHidden = 1,  // Invisible while over the window
    /** Invisible and held still while the window has the keyboard, for mouse-look. The reported mouse
     *  position keeps counting the movement: it may be negative or beyond the window size. */
    eDisabled = 2
};

/**
 * @brief Phase of a touch point.
 *
 * Platform "cancelled" phases (UIKit touchesCancelled, browser touchcancel) collapse to eUp:
 * consumers must release the touch either way.
 */
enum class TouchPhase : std::uint8_t { eDown = 0, eUp = 1, eMove = 2 };

/** @brief Process-wide application lifecycle transitions, injected by the platform host. */
enum class ApplicationLifecycle : std::uint8_t { ePause = 0, eResume = 1, eLowMemory = 2 };

/** @brief Top-left corner in screen coordinates; x grows right, y grows down, on every platform. */
struct WindowPosition {
    int32_t x = 0;
    int32_t y = 0;

    [[nodiscard]] bool operator==(const WindowPosition&) const = default;
};

struct WindowSize {
    uint32_t width = 0;
    uint32_t height = 0;

    [[nodiscard]] bool operator==(const WindowSize&) const = default;
};

struct WindowBounds {
    WindowPosition position;
    WindowSize size;

    [[nodiscard]] bool operator==(const WindowBounds&) const = default;
};

/** @brief Size limits for the drawable area, in the same unit as Window::getSize(). */
struct WindowLimits {
    WindowSize min_size;
    WindowSize max_size;
    bool has_min_size = false;
    bool has_max_size = false;
};

}  // namespace vne::xwin
