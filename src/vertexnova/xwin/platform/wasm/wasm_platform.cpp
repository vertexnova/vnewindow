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

#include "wasm_platform.h"

#include "wasm_map_key.h"
#include "wasm_window.h"

#include "common/window_controller.h"
#include "event_emitter.h"

#include <emscripten/em_js.h>
#include <emscripten/emscripten.h>

#include <algorithm>
#include <cstdlib>
#include <string_view>

// clang-format off
EM_JS(int, vne_xwin_has_shell, (), { return (typeof window != 'undefined' && window.VneShell) ? 1 : 0; });
EM_JS(int, vne_xwin_screen_width, (), { return (typeof screen != 'undefined') ? (screen.width | 0) : 0; });
EM_JS(int, vne_xwin_screen_height, (), { return (typeof screen != 'undefined') ? (screen.height | 0) : 0; });

/*
 * A page may only read the system clipboard asynchronously, or synchronously inside a paste event.
 * So the text is kept here: every paste into the page (Ctrl+V or Cmd+V) and every write by the
 * program replace it, and a copy event (Ctrl+C or Cmd+C) on a canvas hands it to the system. Empty
 * text counts once set; until then a copy keeps the browser's own behavior.
 */
EM_JS(void, vne_xwin_clipboard_connect, (), {
    if (typeof document == 'undefined' || Module.vneClipboard) {
        return;
    }
    var clipboard = { text: "", hasText: false };
    clipboard.onPaste = function(event) {
        // A paste without text, such as an image, clears the text and leaves none to copy.
        if (event.clipboardData) {
            var types = Array.prototype.slice.call(event.clipboardData.types || []);
            clipboard.text = event.clipboardData.getData('text/plain');
            clipboard.hasText = types.indexOf('text/plain') >= 0;
        }
    };
    clipboard.onCopy = function(event) {
        var target = document.activeElement;
        if (clipboard.hasText && event.clipboardData && target && target.tagName == 'CANVAS') {
            event.clipboardData.setData('text/plain', clipboard.text);
            event.preventDefault();
        }
    };
    document.addEventListener('paste', clipboard.onPaste);
    document.addEventListener('copy', clipboard.onCopy);
    Module.vneClipboard = clipboard;
});
EM_JS(void, vne_xwin_clipboard_disconnect, (), {
    var clipboard = Module.vneClipboard;
    if (clipboard) {
        document.removeEventListener('paste', clipboard.onPaste);
        document.removeEventListener('copy', clipboard.onCopy);
        Module.vneClipboard = undefined;
    }
});
EM_JS(void, vne_xwin_clipboard_set, (const char* utf8), {
    var text = UTF8ToString(utf8);
    if (Module.vneClipboard) {
        Module.vneClipboard.text = text;
        Module.vneClipboard.hasText = true;
    }
    // Works while the page has the focus; Safari also wants a key press or click just before.
    if (typeof navigator != 'undefined' && navigator.clipboard && navigator.clipboard.writeText) {
        navigator.clipboard.writeText(text).catch(function(error) {
            console.warn('vne::xwin: the browser refused the clipboard (' + error + '); Ctrl+C copies it.');
        });
    }
});
EM_JS_DEPS(vne_xwin_clipboard, "$stringToNewUTF8");
EM_JS(char*, vne_xwin_clipboard_get, (), {
    return stringToNewUTF8(Module.vneClipboard ? Module.vneClipboard.text : "");
});
// clang-format on

namespace {

/** Ctrl or Cmd with C, V or X: the browser has to see these to raise its copy and paste events. */
bool isClipboardShortcut(const EmscriptenKeyboardEvent& event) {
    const std::string_view code(event.code);
    return (event.ctrlKey || event.metaKey) && (code == "KeyC" || code == "KeyV" || code == "KeyX");
}

}  // namespace

namespace vne::xwin {

// -------------------------------------------------------------------------------------------------
// Browser events
// -------------------------------------------------------------------------------------------------

EM_BOOL WasmPlatform::keyCallback(int event_type, const EmscriptenKeyboardEvent* event, void* user_data) {
    auto* platform = static_cast<WasmPlatform*>(user_data);
    if (platform == nullptr || event == nullptr || platform->focused_ == nullptr) {
        return EM_FALSE;
    }
    // DOM key codes are strings, so a custom WindowInputMapping does not apply to web keys.
    platform->focused_->controller().dispatchKey(
        mapEmscriptenKey(event->code),
        event_type == EMSCRIPTEN_EVENT_KEYDOWN,
        mapEmscriptenModifiers(event->shiftKey, event->ctrlKey, event->altKey, event->metaKey));
    return isClipboardShortcut(*event) ? EM_FALSE : EM_TRUE;
}

EM_BOOL WasmPlatform::visibilityCallback(int /*event_type*/,
                                         const EmscriptenVisibilityChangeEvent* event,
                                         void* /*user_data*/) {
    if (event == nullptr) {
        return EM_FALSE;
    }
    EventEmitter::applicationLifecycle(event->hidden ? ApplicationLifecycle::ePause : ApplicationLifecycle::eResume);
    return EM_TRUE;
}

EM_BOOL WasmPlatform::resizeCallback(int /*event_type*/, const EmscriptenUiEvent* /*event*/, void* user_data) {
    auto* platform = static_cast<WasmPlatform*>(user_data);
    if (platform == nullptr) {
        return EM_FALSE;
    }
    for (WasmNativeWindow* window : platform->windows_) {
        window->pageResized();
    }
    return EM_TRUE;
}

void WasmPlatform::pumpEvents() {
    // Moving the tab to another display changes the pixel ratio without any event of its own.
    const std::vector<WasmNativeWindow*> windows = windows_;
    for (WasmNativeWindow* window : windows) {
        window->checkPixelRatio();
    }
}

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

WasmPlatform::~WasmPlatform() {
    disconnect();
}

bool WasmPlatform::connect(std::string& /*error*/) {
    emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, this, 1, &WasmPlatform::keyCallback);
    emscripten_set_keyup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, this, 1, &WasmPlatform::keyCallback);
    emscripten_set_visibilitychange_callback(this, 1, &WasmPlatform::visibilityCallback);
    emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, this, 1, &WasmPlatform::resizeCallback);
    vne_xwin_clipboard_connect();
    is_connected_ = true;
    return true;
}

void WasmPlatform::disconnect() {
    if (!is_connected_) {
        return;
    }
    emscripten_set_keydown_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, 0, nullptr);
    emscripten_set_keyup_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, 0, nullptr);
    emscripten_set_visibilitychange_callback(nullptr, 0, nullptr);
    emscripten_set_resize_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, 0, nullptr);
    vne_xwin_clipboard_disconnect();
    is_connected_ = false;
}

std::unique_ptr<INativeWindow> WasmPlatform::createWindow(WindowController& controller) {
    return std::make_unique<WasmNativeWindow>(controller, *this);
}

void WasmPlatform::addWindow(WasmNativeWindow* window) {
    windows_.push_back(window);
}

void WasmPlatform::removeWindow(WasmNativeWindow* window) noexcept {
    std::erase(windows_, window);
    if (focused_ != window) {
        return;
    }
    focused_ = nullptr;
    // A page has no window manager to move the focus on, so the oldest window takes it.
    if (!windows_.empty()) {
        focus(*windows_.front());
    }
}

// -------------------------------------------------------------------------------------------------
// Setters
// -------------------------------------------------------------------------------------------------

void WasmPlatform::focusWindow(INativeWindow& window) {
    focus(static_cast<WasmNativeWindow&>(window));
}

void WasmPlatform::focus(WasmNativeWindow& window) {
    if (focused_ == &window) {
        return;
    }
    if (focused_ != nullptr) {
        focused_->controller().notifyFocus(false);
    }
    focused_ = &window;
    window.focusElement();
    window.controller().notifyFocus(true);
}

void WasmPlatform::setClipboardText(const std::string& utf8_text) {
    vne_xwin_clipboard_set(utf8_text.c_str());
}

std::string WasmPlatform::clipboardText() {
    char* text = vne_xwin_clipboard_get();
    std::string result(text != nullptr ? text : "");
    std::free(text);
    return result;
}

// -------------------------------------------------------------------------------------------------
// Getters
// -------------------------------------------------------------------------------------------------

bool WasmPlatform::hasPrimary() const noexcept {
    return std::any_of(windows_.begin(), windows_.end(), [](const auto* window) { return window->isPrimary(); });
}

WindowAPI WasmPlatform::api() const noexcept {
    return WindowAPI::eWasmWindow;
}

std::string WasmPlatform::info() const {
    return "WebAssembly / Emscripten";
}

WindowCapabilities WasmPlatform::capabilities() const {
    const bool shell = vne_xwin_has_shell() != 0;
    WindowCapabilities capabilities;
    capabilities.multiple_windows = shell;
    capabilities.position = shell;
    capabilities.monitors = true;
    capabilities.resize = true;
    capabilities.fullscreen = true;
    capabilities.transparency = true;
    capabilities.cursor = true;
    capabilities.clipboard = true;
    return capabilities;
}

std::vector<MonitorInfo> WasmPlatform::monitors() const {
    // A page only learns about the screen it is on.
    MonitorInfo monitor;
    monitor.name = "screen";
    monitor.bounds.size = {static_cast<uint32_t>(vne_xwin_screen_width()),
                           static_cast<uint32_t>(vne_xwin_screen_height())};
    monitor.work_area = monitor.bounds;
    monitor.dpi_scale = static_cast<float>(emscripten_get_device_pixel_ratio());
    monitor.is_primary = true;
    return {monitor};
}

}  // namespace vne::xwin
