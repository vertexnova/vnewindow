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

/** @file android_bridge.h Lets an Android host hand its input and window callbacks to a Window. */

#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/xwin_export.h"
#include "vertexnova/xwin/xwin_types.h"

#include <vertexnova/events/types.h>

#include <cstdint>

/**
 * @brief Event injection for Android.
 *
 * On Android the activity (NativeActivity, GameActivity, JNI) owns the event loop and the
 * ANativeWindow, so the library cannot read events itself. Open the window with
 * WindowDescriptor::platform_data set to the ANativeWindow*, then forward each callback here, on
 * the thread that created the WindowManager. Events then arrive through vne::events as on every
 * other platform.
 *
 * Coordinates are pixels of the native window. Pause, resume and low-memory go through
 * WindowManager::notifyApplicationLifecycle().
 */
namespace vne::xwin::android_bridge {

/** @brief Call once per finger for each motion event. */
VNE_XWIN_API void injectTouch(
    Window& window, uint32_t touch_id, double x, double y, TouchPhase phase, uint8_t modifiers = 0);

/** @brief Call for each key event. A second press without a release is reported as a repeat. */
VNE_XWIN_API void injectKey(Window& window, vne::events::KeyCode key, bool pressed, uint8_t modifiers = 0);

/** @brief Committed UTF-8 text from the IME / InputConnection. */
VNE_XWIN_API void injectText(Window& window, const char* utf8_text);

/** @brief Call on APP_CMD_WINDOW_RESIZED or when ANativeWindow_getWidth/Height change. */
VNE_XWIN_API void injectResize(Window& window, uint32_t width, uint32_t height);

/** @brief Call on APP_CMD_GAINED_FOCUS and APP_CMD_LOST_FOCUS. */
VNE_XWIN_API void injectFocus(Window& window, bool focused);

/** @brief Display density relative to 160 dpi. Call after opening and on APP_CMD_CONFIG_CHANGED. */
VNE_XWIN_API void injectDpiScale(Window& window, float scale);

/** @brief Insets covered by system bars and cutouts, from WindowInsets. */
VNE_XWIN_API void injectSafeArea(Window& window, float top, float left, float bottom, float right);

}  // namespace vne::xwin::android_bridge
