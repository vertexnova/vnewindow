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

/** @file window_capabilities.h What the active window system can really do. */

namespace vne::xwin {

/**
 * @brief Features of the running backend. A false entry means the matching call does nothing.
 *
 * Ask WindowManager::getCapabilities() before offering a feature to the user. Values can depend
 * on the running system and not only on the platform: X11 transparency needs a compositor, and
 * the web needs a page shell for more than one window.
 */
struct WindowCapabilities {
    bool multiple_windows = false;  ///< openWindow() works more than once
    bool monitors = false;          ///< getMonitors() describes the real displays
    bool position = false;          ///< Windows can be placed, and moves are reported
    bool resize = false;            ///< Window::resize() works
    bool resizable = false;         ///< Window::setResizable() and size limits are enforced
    bool decorations = false;       ///< The window system draws a title bar when `decorated` is set
    bool hide = false;              ///< Window::hide() and WindowDescriptor::visible work
    bool minimize = false;          ///< Window::minimize() works
    bool maximize = false;          ///< Window::maximize() works
    bool fullscreen = false;        ///< eFullscreen and eBorderless work
    bool always_on_top = false;     ///< Window::setAlwaysOnTop() works
    bool transparency = false;      ///< WindowDescriptor::transparent is honoured
    bool cursor = false;            ///< Window::setCursor() works
    bool icon = false;              ///< Window::setWindowIcon() works
    bool clipboard = false;         ///< The clipboard calls of WindowManager work
    bool text_input = false;        ///< Typed text arrives as eTextInput events
};

}  // namespace vne::xwin
