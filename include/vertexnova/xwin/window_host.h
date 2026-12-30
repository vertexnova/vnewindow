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

/** @file window_host.h Lets the program that owns the native surface tell xwin what happened to it. */

#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/xwin_export.h"
#include "vertexnova/xwin/xwin_types.h"

#include <vertexnova/events/types.h>

#include <cstdint>

/**
 * @brief Reports from the host: the program that owns the native window or canvas.
 *
 * Most backends read the window system themselves and need none of this. Use it where the host
 * learns of a change first:
 *
 * - Android: the activity (NativeActivity, GameActivity, JNI) owns the event loop and the
 *   ANativeWindow. Open the window with WindowDescriptor::platform_data set to the ANativeWindow*,
 *   then forward each callback here. Pause, resume and low-memory go through
 *   WindowManager::notifyApplicationLifecycle().
 * - Web: an application that renders in a worker reports that the canvas moved there.
 *
 * The functions exist on every platform, so a host needs no platform checks to include or test them.
 * Call the notify functions on the thread that created the WindowManager. Their events arrive through
 * vne::events like those of any other window, and calls for a closed window are ignored.
 */
namespace vne::xwin::host {

// -- Input ----------------------------------------------------------------------------------------

/** @brief Call once per finger for each motion event. Coordinates are in the unit of Window::getSize(). */
VNE_XWIN_API void notifyTouch(
    Window& window, uint32_t touch_id, double x, double y, TouchPhase phase, uint8_t modifiers = 0);

/** @brief Call for each key event. A second press without a release is reported as a repeat. */
VNE_XWIN_API void notifyKey(Window& window, vne::events::KeyCode key, bool pressed, uint8_t modifiers = 0);

/** @brief Committed UTF-8 text, on Android from the IME / InputConnection. */
VNE_XWIN_API void notifyText(Window& window, const char* utf8_text);

// -- Window ---------------------------------------------------------------------------------------

/**
 * @brief The surface has a new size, in pixels.
 *
 * This reports a change that has happened. Window::resize() asks the window system for one, and does
 * nothing where the system alone decides the size.
 *
 * Android: call on APP_CMD_WINDOW_RESIZED or when ANativeWindow_getWidth/Height change.
 */
VNE_XWIN_API void notifyResize(Window& window, uint32_t width, uint32_t height);

/** @brief Android: call on APP_CMD_GAINED_FOCUS and APP_CMD_LOST_FOCUS. */
VNE_XWIN_API void notifyFocus(Window& window, bool focused);

/**
 * @brief The UI scale changed: 1.0 is normal, 2.0 is double size.
 *
 * Android: the display density relative to 160 dpi. Call after opening and on APP_CMD_CONFIG_CHANGED.
 */
VNE_XWIN_API void notifyDpiScale(Window& window, float scale);

/** @brief Insets covered by system bars and cutouts, on Android from WindowInsets. */
VNE_XWIN_API void notifySafeArea(Window& window, float top, float left, float bottom, float right);

// -- Canvas ---------------------------------------------------------------------------------------

/**
 * @brief Records that the page canvas has been transferred to a worker. Does nothing off the web.
 *
 * Call once, on the main thread, immediately before creating the thread that receives the canvas
 * (the @c emscripten_pthread_attr_settransferredcanvases call). May be called again.
 *
 * After @c canvas.transferControlToOffscreen() the HTML canvas becomes a placeholder. Reading or
 * writing its @c width / @c height throws @c InvalidStateError on Safari, and writing it through
 * @c emscripten_set_canvas_element_size re-enters the canvas-size path until the JS stack
 * overflows. Every writer of canvas geometry therefore has to know whether the transfer has
 * happened.
 *
 * That fact is *published by whoever performs the transfer*, never sniffed, because every
 * feature probe fails in at least one place that matters:
 *
 * - @c document does not exist in the worker realm, which is precisely the realm that renders.
 * - @c GL.offscreenCanvases only exists when the GL library is linked; WebGPU builds do not.
 * - A URL or sample-name heuristic is wrong for every sample it was not written for.
 *
 * The flag lives in wasm linear memory, which @c -pthread builds share across every thread, so
 * the host thread and the render worker read the same value. This function also mirrors it onto the
 * main thread's @c Module.vneCanvasTransferred so the HTML shell agrees: each pthread worker gets
 * its own JS @c Module object, so a JS-side flag alone would be invisible to exactly the thread
 * that needs it.
 */
VNE_XWIN_API void markCanvasControlTransferred() noexcept;

/**
 * @brief Whether the page canvas has been transferred to a worker. Always false off the web.
 *
 * Safe from any thread. Code that writes the canvas CSS or drawing-buffer size must check this
 * first and skip the write when it returns true.
 */
[[nodiscard]] VNE_XWIN_API bool canvasControlTransferred() noexcept;

}  // namespace vne::xwin::host
