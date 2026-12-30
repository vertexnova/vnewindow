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

#include "vertexnova/xwin/window_host.h"

#include "common/window_controller.h"

#include <atomic>

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
#endif

/* Built on every platform: the notify functions only report to the controller, so hosts can exercise
 * their event handling on a desktop with the Null backend. */
namespace vne::xwin::host {
namespace {

/// Lives in wasm linear memory, which -pthread builds share, so every thread sees one value.
std::atomic<bool> g_canvas_control_transferred{false};

}  // namespace

void notifyTouch(Window& window, uint32_t touch_id, double x, double y, TouchPhase phase, uint8_t modifiers) {
    WindowController::from(window).dispatchTouch(touch_id, x, y, phase, modifiers);
}

void notifyKey(Window& window, vne::events::KeyCode key, bool pressed, uint8_t modifiers) {
    WindowController::from(window).dispatchKey(key, pressed, modifiers);
}

void notifyText(Window& window, const char* utf8_text) {
    WindowController::from(window).dispatchText(utf8_text);
}

void notifyResize(Window& window, uint32_t width, uint32_t height) {
    WindowController::from(window).notifyResize({width, height}, {width, height});
}

void notifyFocus(Window& window, bool focused) {
    WindowController::from(window).notifyFocus(focused);
}

void notifyDpiScale(Window& window, float scale) {
    WindowController::from(window).notifyScale(scale);
}

void notifySafeArea(Window& window, float top, float left, float bottom, float right) {
    WindowController::from(window).notifySafeArea(top, left, bottom, right);
}

void markCanvasControlTransferred() noexcept {
#if defined(__EMSCRIPTEN__)
    g_canvas_control_transferred.store(true, std::memory_order_release);
    // Mirror to the main thread's Module so the HTML shell sees the same fact. The shell reads
    // this before touching canvas.width / canvas.height.
    //
    // Loose `!=` is deliberate. clang-format lexes JS `!==` as C++ `!=` followed by `=` and
    // reflows them apart into the invalid `!= =`, silently breaking the block at runtime. Against
    // `typeof`, which always yields a string, `!=` and `!==` are equivalent, so this sidesteps the
    // formatter instead of relying on a guard comment that is easy to disturb.
    EM_ASM({ if (typeof Module != 'undefined') { Module.vneCanvasTransferred = true; } });
#endif
}

bool canvasControlTransferred() noexcept {
    return g_canvas_control_transferred.load(std::memory_order_acquire);
}

}  // namespace vne::xwin::host
