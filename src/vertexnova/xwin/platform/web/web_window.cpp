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

#include "web_window.h"

#include "web_map_key.h"
#include "web_platform.h"

#include "common/window_controller.h"

#include "vertexnova/xwin/web_canvas_transfer.h"

#include <emscripten/em_js.h>
#include <emscripten/emscripten.h>

#include <algorithm>
#include <cmath>
#include <unordered_map>

// clang-format off
EM_JS(int, vne_xwin_has_element, (const char* selector), {
    return (typeof document != 'undefined' && document.querySelector(UTF8ToString(selector))) ? 1 : 0;
});

EM_JS(void, vne_xwin_set_cursor_css, (const char* selector, const char* cursor), {
    var canvas = (typeof document != 'undefined') ? document.querySelector(UTF8ToString(selector)) : null;
    if (canvas) {
        canvas.style.cursor = UTF8ToString(cursor);
    }
});

EM_JS(void, vne_xwin_focus_element, (const char* selector), {
    var canvas = (typeof document != 'undefined') ? document.querySelector(UTF8ToString(selector)) : null;
    if (canvas && canvas.focus) {
        canvas.focus();
    }
});

/** Width (or height) of the area a page without a shell offers its canvas, in CSS pixels. */
EM_JS(int, vne_xwin_viewport, (int want_height), {
    if (typeof document !== 'undefined') {
        var ids = ['canvas-wrap', 'vne-desktop'];
        for (var i = 0; i < ids.length; ++i) {
            var element = document.getElementById(ids[i]);
            var side = element ? (want_height ? element.clientHeight : element.clientWidth) : 0;
            if (side > 0) {
                return side | 0;
            }
        }
    }
    return (typeof window !== 'undefined') ? ((want_height ? window.innerHeight : window.innerWidth) | 0) : 0;
});

EM_JS(void, vne_xwin_shell_create_window, (int id, const char* title, int w, int h, int x, int y, int primary), {
    window.VneShell.createWindow(id, UTF8ToString(title), w, h, x, y, primary !== 0);
});
EM_JS(void, vne_xwin_shell_close_window, (int id), { window.VneShell.closeWindow(id); });
EM_JS(void, vne_xwin_shell_focus_window, (int id), { window.VneShell.focusWindow(id); });
EM_JS(void, vne_xwin_shell_set_title, (int id, const char* title), {
    window.VneShell.setTitle(id, UTF8ToString(title));
});
EM_JS(void, vne_xwin_shell_set_position, (int id, int x, int y), { window.VneShell.setPosition(id, x, y); });
EM_JS(void, vne_xwin_shell_set_size, (int id, int w, int h), { window.VneShell.setSize(id, w, h); });
EM_JS(int, vne_xwin_shell_content_side, (int id, int want_height), {
    if (!window.VneShell.getContentSize) {
        return 0;
    }
    var size = window.VneShell.getContentSize(id);
    return (want_height ? size.height : size.width) | 0;
});
// clang-format on

namespace vne::xwin {
namespace {

/** The shell lays windows out and reports each new size from JavaScript with only an id. */
std::unordered_map<int, WebNativeWindow*>& shellWindows() {
    static std::unordered_map<int, WebNativeWindow*> windows;
    return windows;
}

/** A browser reports the wheel in pixels, lines or pages; events carry wheel notches. */
float wheelNotches(double delta, unsigned long mode) {
    constexpr double kPixelsPerNotch = 100.0;
    constexpr double kLinesPerNotch = 3.0;
    const double per_notch = mode == DOM_DELTA_PIXEL ? kPixelsPerNotch : mode == DOM_DELTA_LINE ? kLinesPerNotch : 1.0;
    return static_cast<float>(delta / per_notch);
}

bool shellContentSize(int id, uint32_t& width, uint32_t& height) {
    const int w = vne_xwin_shell_content_side(id, 0);
    const int h = vne_xwin_shell_content_side(id, 1);
    if (w <= 0 || h <= 0) {
        return false;
    }
    width = static_cast<uint32_t>(w);
    height = static_cast<uint32_t>(h);
    return true;
}

}  // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void vne_xwin_on_shell_resize(int id, int width, int height) {
    const auto it = shellWindows().find(id);
    // Unknown ids are windows still being created, or already gone.
    if (it != shellWindows().end() && width > 0 && height > 0) {
        it->second->applySize(static_cast<uint32_t>(width), static_cast<uint32_t>(height));
    }
}

// -------------------------------------------------------------------------------------------------
// Browser events
// -------------------------------------------------------------------------------------------------

EM_BOOL WebNativeWindow::mouseCallback(int event_type, const EmscriptenMouseEvent* event, void* user_data) {
    auto* window = static_cast<WebNativeWindow*>(user_data);
    if (window == nullptr || event == nullptr) {
        return EM_FALSE;
    }
    WindowController& controller = window->controller_;
    const uint8_t modifiers = mapWebModifiers(event->shiftKey, event->ctrlKey, event->altKey, event->metaKey);

    EmscriptenPointerlockChangeEvent lock{};
    if (window->is_pointer_disabled_ && emscripten_get_pointerlock_status(&lock) == EMSCRIPTEN_RESULT_SUCCESS
        && lock.isActive) {
        // A locked pointer only reports movement; keep it inside the window.
        if (event_type == EMSCRIPTEN_EVENT_MOUSEMOVE) {
            window->pointer_x_ = std::clamp(window->pointer_x_ + event->movementX, 0.0, window->width_ - 1.0);
            window->pointer_y_ = std::clamp(window->pointer_y_ + event->movementY, 0.0, window->height_ - 1.0);
        }
    } else {
        window->pointer_x_ = event->targetX;
        window->pointer_y_ = event->targetY;
    }

    if (event_type == EMSCRIPTEN_EVENT_MOUSEMOVE) {
        controller.dispatchMouseMove(window->pointer_x_, window->pointer_y_, modifiers);
        return EM_TRUE;
    }

    const bool pressed = event_type == EMSCRIPTEN_EVENT_MOUSEDOWN;
    if (pressed) {
        window->platform_.focus(*window);
        // The browser drops the lock on Escape; the next click takes it again.
        if (window->is_pointer_disabled_) {
            emscripten_request_pointerlock(window->selector_.c_str(), 1);
        }
    }
    const vne::events::MouseButton button = mapWebMouseButton(event->button);
    if (static_cast<uint8_t>(button) > static_cast<uint8_t>(vne::events::MouseButton::eLast)) {
        return EM_FALSE;
    }
    controller.dispatchMouseButton(button, pressed, window->pointer_x_, window->pointer_y_, modifiers);
    return EM_TRUE;
}

EM_BOOL WebNativeWindow::wheelCallback(int /*event_type*/, const EmscriptenWheelEvent* event, void* user_data) {
    auto* window = static_cast<WebNativeWindow*>(user_data);
    if (window == nullptr || event == nullptr) {
        return EM_FALSE;
    }
    const auto& mouse = event->mouse;
    window->controller_.dispatchScroll(-wheelNotches(event->deltaX, event->deltaMode),
                                       -wheelNotches(event->deltaY, event->deltaMode),
                                       mouse.targetX,
                                       mouse.targetY,
                                       mapWebModifiers(mouse.shiftKey, mouse.ctrlKey, mouse.altKey, mouse.metaKey));
    return EM_TRUE;
}

EM_BOOL WebNativeWindow::touchCallback(int event_type, const EmscriptenTouchEvent* event, void* user_data) {
    auto* window = static_cast<WebNativeWindow*>(user_data);
    if (window == nullptr || event == nullptr) {
        return EM_FALSE;
    }
    const TouchPhase phase = event_type == EMSCRIPTEN_EVENT_TOUCHSTART  ? TouchPhase::eDown
                             : event_type == EMSCRIPTEN_EVENT_TOUCHMOVE ? TouchPhase::eMove
                                                                        : TouchPhase::eUp;
    const uint8_t modifiers = mapWebModifiers(event->shiftKey, event->ctrlKey, event->altKey, event->metaKey);
    for (int i = 0; i < event->numTouches; ++i) {
        const EmscriptenTouchPoint& point = event->touches[i];
        if (point.isChanged) {
            window->controller_.dispatchTouch(static_cast<uint32_t>(point.identifier),
                                              point.targetX,
                                              point.targetY,
                                              phase,
                                              modifiers);
        }
    }
    return EM_TRUE;
}

EM_BOOL WebNativeWindow::fullscreenCallback(int /*event_type*/,
                                            const EmscriptenFullscreenChangeEvent* event,
                                            void* user_data) {
    auto* window = static_cast<WebNativeWindow*>(user_data);
    if (window == nullptr || event == nullptr || static_cast<bool>(event->isFullscreen) == window->is_fullscreen_) {
        return EM_FALSE;
    }
    if (event->isFullscreen && window->requested_mode_ == WindowMode::eWindowed) {
        // A deferred request went through after the program had asked for a window again.
        emscripten_exit_fullscreen();
        return EM_TRUE;
    }
    window->is_fullscreen_ = event->isFullscreen;
    if (window->is_fullscreen_) {
        window->controller_.notifyMode(window->requested_mode_ == WindowMode::eBorderless ? WindowMode::eBorderless
                                                                                          : WindowMode::eFullscreen);
        window->windowed_width_ = window->width_;
        window->windowed_height_ = window->height_;
        window->applySize(static_cast<uint32_t>(event->screenWidth), static_cast<uint32_t>(event->screenHeight));
    } else {
        window->requested_mode_ = WindowMode::eWindowed;
        window->controller_.notifyMode(WindowMode::eWindowed);
        window->applySize(window->windowed_width_, window->windowed_height_);
    }
    return EM_TRUE;
}

void WebNativeWindow::pageResized() {
    // A shell lays its own panels out; fullscreen covers the screen whatever the page does.
    if (is_created_ && !is_in_shell_ && is_primary_ && !is_fullscreen_) {
        applySize(static_cast<uint32_t>(vne_xwin_viewport(0)), static_cast<uint32_t>(vne_xwin_viewport(1)));
    }
}

void WebNativeWindow::checkPixelRatio() {
    if (is_created_ && static_cast<float>(emscripten_get_device_pixel_ratio()) != pixel_ratio_) {
        applySize(width_, height_);
    }
}

void WebNativeWindow::applySize(uint32_t width, uint32_t height) {
    if (!is_created_ || width == 0U || height == 0U) {
        return;
    }
    const double ratio = emscripten_get_device_pixel_ratio();
    width_ = width;
    height_ = height;
    pixel_ratio_ = static_cast<float>(ratio);

    // Round, as the page and renderers do; truncating lands a pixel short at fractional ratios and
    // the canvas and the swapchain then reconfigure every frame.
    const auto pixels_wide = static_cast<uint32_t>(std::lround(width * ratio));
    const auto pixels_high = static_cast<uint32_t>(std::lround(height * ratio));

    // Once a worker owns the canvas, writing its size here throws.
    if (!vne::xwin::canvasControlTransferred()) {
        if (!is_in_shell_ && !is_fullscreen_) {
            emscripten_set_element_css_size(selector_.c_str(), width, height);
        }
        emscripten_set_canvas_element_size(selector_.c_str(),
                                           static_cast<int>(pixels_wide),
                                           static_cast<int>(pixels_high));
    }

    controller_.notifyScale(pixel_ratio_);
    controller_.notifyResize({width, height}, {pixels_wide, pixels_high});
}

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

WebNativeWindow::WebNativeWindow(WindowController& controller, WebPlatform& platform) noexcept
    : controller_(controller)
    , platform_(platform) {}

WebNativeWindow::~WebNativeWindow() {
    destroy();
}

bool WebNativeWindow::create(const WindowDescriptor& descriptor, std::string& error) {
    shell_id_ = static_cast<int>(controller_.id());
    is_primary_ = !platform_.hasPrimary();
    const bool has_shell = platform_.capabilities().multiple_windows;
    // A page that already has its `#canvas` keeps its own layout.
    is_in_shell_ = has_shell && !(is_primary_ && vne_xwin_has_element("#canvas") != 0);
    selector_ = is_primary_ ? "#canvas" : "#canvas-" + std::to_string(shell_id_);

    if (!is_primary_ && !has_shell) {
        error = "A second window needs a page that provides window.VneShell to create canvases.";
        return false;
    }
    if (is_in_shell_) {
        vne_xwin_shell_create_window(shell_id_,
                                     descriptor.title.c_str(),
                                     static_cast<int>(descriptor.size.width),
                                     static_cast<int>(descriptor.size.height),
                                     descriptor.position.x,
                                     descriptor.position.y,
                                     is_primary_ ? 1 : 0);
    }
    if (vne_xwin_has_element(selector_.c_str()) == 0) {
        error = "The page has no canvas " + selector_ + ".";
        return false;
    }

    is_created_ = true;
    platform_.addWindow(this);
    if (is_in_shell_) {
        shellWindows()[shell_id_] = this;
        controller_.notifyMove(descriptor.position);
    }
    setCallbacks(true);

    uint32_t width = descriptor.size.width;
    uint32_t height = descriptor.size.height;
    if (!is_in_shell_ || !shellContentSize(shell_id_, width, height)) {
        // Not larger than the page offers.
        if (const int side = vne_xwin_viewport(0); side > 0) {
            width = std::min(width, static_cast<uint32_t>(side));
        }
        if (const int side = vne_xwin_viewport(1); side > 0) {
            height = std::min(height, static_cast<uint32_t>(side));
        }
    }
    applySize(width, height);

    if (descriptor.focused) {
        platform_.focus(*this);
    }
    return true;
}

void WebNativeWindow::destroy() {
    if (!is_created_) {
        return;
    }
    is_created_ = false;
    // While the canvas is still in the page, or the handlers cannot be found.
    setCallbacks(false);
    if (is_in_shell_) {
        shellWindows().erase(shell_id_);
        vne_xwin_shell_close_window(shell_id_);
    }
    platform_.removeWindow(this);
}

void WebNativeWindow::setCallbacks(bool enabled) {
    const char* target = selector_.c_str();
    void* data = enabled ? this : nullptr;
    emscripten_set_mousedown_callback(target, data, 1, enabled ? &mouseCallback : nullptr);
    emscripten_set_mouseup_callback(target, data, 1, enabled ? &mouseCallback : nullptr);
    emscripten_set_mousemove_callback(target, data, 1, enabled ? &mouseCallback : nullptr);
    emscripten_set_wheel_callback(target, data, 1, enabled ? &wheelCallback : nullptr);
    emscripten_set_touchstart_callback(target, data, 1, enabled ? &touchCallback : nullptr);
    emscripten_set_touchmove_callback(target, data, 1, enabled ? &touchCallback : nullptr);
    emscripten_set_touchend_callback(target, data, 1, enabled ? &touchCallback : nullptr);
    emscripten_set_touchcancel_callback(target, data, 1, enabled ? &touchCallback : nullptr);
    emscripten_set_fullscreenchange_callback(target, data, 1, enabled ? &fullscreenCallback : nullptr);
}

// -------------------------------------------------------------------------------------------------
// Setters
// -------------------------------------------------------------------------------------------------

void WebNativeWindow::setTitle(const std::string& utf8_title) {
    if (is_in_shell_) {
        vne_xwin_shell_set_title(shell_id_, utf8_title.c_str());
    } else {
        emscripten_set_window_title(utf8_title.c_str());
    }
}

void WebNativeWindow::setMode(WindowMode mode, uint32_t /*monitor*/) {
    // The browser only grants fullscreen from a user gesture, so the request may be deferred and
    // the new mode is reported when it happens.
    requested_mode_ = mode;
    if (mode == WindowMode::eFullscreen || mode == WindowMode::eBorderless) {
        emscripten_request_fullscreen(selector_.c_str(), 1);
    } else if (is_fullscreen_) {
        emscripten_exit_fullscreen();
    }
}

void WebNativeWindow::setPosition(int32_t x, int32_t y) {
    if (is_in_shell_) {
        vne_xwin_shell_set_position(shell_id_, x, y);
        controller_.notifyMove({x, y});
    }
}

void WebNativeWindow::setSize(uint32_t width, uint32_t height) {
    if (is_fullscreen_) {
        return;
    }
    if (is_in_shell_ && !vne::xwin::canvasControlTransferred()) {
        vne_xwin_shell_set_size(shell_id_, static_cast<int>(width), static_cast<int>(height));
        // A shell may keep its own layout; report what the panel really became.
        shellContentSize(shell_id_, width, height);
    }
    applySize(width, height);
}

void WebNativeWindow::setCursor(WindowCursor cursor) {
    vne_xwin_set_cursor_css(selector_.c_str(), cursor == WindowCursor::eNormal ? "auto" : "none");
    const bool disable = cursor == WindowCursor::eDisabled;
    if (disable && !is_pointer_disabled_) {
        emscripten_request_pointerlock(selector_.c_str(), 1);
    } else if (!disable && is_pointer_disabled_) {
        emscripten_exit_pointerlock();
    }
    is_pointer_disabled_ = disable;
}

void WebNativeWindow::focusElement() const {
    if (is_in_shell_) {
        vne_xwin_shell_focus_window(shell_id_);
    } else {
        vne_xwin_focus_element(selector_.c_str());
    }
}

// -------------------------------------------------------------------------------------------------
// Getters
// -------------------------------------------------------------------------------------------------

NativeWindowHandle WebNativeWindow::nativeHandle() const {
    NativeWindowHandle handle{};
    handle.api = WindowAPI::eWebWindow;
    handle.canvas_id = selector_.c_str();
    return handle;
}

}  // namespace vne::xwin
