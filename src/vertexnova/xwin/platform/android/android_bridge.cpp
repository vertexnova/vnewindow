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

#include "vertexnova/xwin/android/android_bridge.h"

#include "common/window_controller.h"

/* Built on every platform: the functions only report to the controller, so hosts can exercise their
 * event handling on a desktop with the Null backend. */
namespace vne::xwin::android_bridge {

void injectTouch(Window& window, uint32_t touch_id, double x, double y, TouchPhase phase, uint8_t modifiers) {
    WindowController::from(window).dispatchTouch(touch_id, x, y, phase, modifiers);
}

void injectKey(Window& window, vne::events::KeyCode key, bool pressed, uint8_t modifiers) {
    WindowController::from(window).dispatchKey(key, pressed, modifiers);
}

void injectText(Window& window, const char* utf8_text) {
    WindowController::from(window).dispatchText(utf8_text);
}

void injectResize(Window& window, uint32_t width, uint32_t height) {
    WindowController::from(window).notifyResize({width, height}, {width, height});
}

void injectFocus(Window& window, bool focused) {
    WindowController::from(window).notifyFocus(focused);
}

void injectDpiScale(Window& window, float scale) {
    WindowController::from(window).notifyScale(scale);
}

void injectSafeArea(Window& window, float top, float left, float bottom, float right) {
    WindowController::from(window).notifySafeArea(top, left, bottom, right);
}

}  // namespace vne::xwin::android_bridge
