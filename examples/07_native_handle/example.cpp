/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   August 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

/**
 * @file example.cpp
 *
 * 07_native_handle - Inspect what vne::xwin hands to a renderer.
 *
 * A graphics backend consumes NativeWindowHandle plus the DPI and framebuffer geometry, and nothing
 * else. This example prints exactly that, so the handoff can be checked on a device without a
 * renderer: when the pointer a platform needs is null here, RHI surface creation fails too, and
 * this says so in one line instead of in a swapchain error.
 *
 * It also reports the manager's capabilities and monitors, since those decide what an application
 * may attempt.
 */

#include "common/describe.h"
#include "common/example.h"
#include "common/example_log.h"

#include "vertexnova/events/events.h"
#include "vertexnova/xwin/native_window_handle.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_factory.h"
#include "vertexnova/xwin/window_manager.h"
#include "vertexnova/xwin/xwin_types.h"

#include <cstdint>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>

namespace {

namespace events = vne::events;

[[nodiscard]] std::string formatPointer(const void* pointer) {
    if (pointer == nullptr) {
        return "(null)";
    }
    std::ostringstream stream;
    stream << pointer;
    return stream.str();
}

/** Logs a field only when it is set, so each platform's output shows just its own handle. */
void logField(std::string_view name, const void* value) {
    if (value != nullptr) {
        VNE_LOG_INFO << "  " << name << " = " << formatPointer(value);
    }
}

void logField(std::string_view name, std::uint32_t value) {
    if (value != 0U) {
        VNE_LOG_INFO << "  " << name << " = " << value;
    }
}

class NativeHandleExample final : public vne::xwin::examples::IExample {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        return {.title = "07 Native Handle Inspector", .width = 800U, .height = 600U};
    }

    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& manager) override {
        window_ = &window;
        manager_ = &manager;
        logPlatform();
        logHandle();
        logGeometry();
        logCapabilities();
        VNE_LOG_INFO << "Press [H] to log the handle again (values change on resize, move or display switch), "
                        "[ESC] to quit.";
        return true;
    }

    void onEvent(const events::Event& event) override {
        using events::EventType;
        if (window_ == nullptr) {
            return;
        }
        if (event.type() == EventType::eKeyPressed) {
            const auto& key = static_cast<const events::KeyPressedEvent&>(event);
            if (key.keyCode() == events::KeyCode::eH) {
                logHandle();
                logGeometry();
            }
            return;
        }
        // The geometry a renderer depends on changed; report it instead of leaving the reader to
        // guess the new drawable size.
        if (event.type() == EventType::eWindowResize || event.type() == EventType::eWindowDpiChanged) {
            logGeometry();
        }
    }

    void onShutdown() override {
        window_ = nullptr;
        manager_ = nullptr;
    }

   private:
    void logPlatform() const {
        VNE_LOG_INFO << "--- platform ---";
        VNE_LOG_INFO << "  api          = " << vne::xwin::toString(window_->getWindowAPI());
        VNE_LOG_INFO << "  platform     = " << manager_->getPlatformInfo();
        VNE_LOG_INFO << "  build        = " << vne::xwin::WindowFactory::getBuildInfo();
    }

    void logHandle() const {
        const vne::xwin::NativeWindowHandle handle = window_->getNativeHandle();
        VNE_LOG_INFO << "--- native handle (fields that are set) ---";
        VNE_LOG_INFO << "  api          = " << vne::xwin::toString(handle.api);
        logField("hwnd", handle.hwnd);
        logField("ns_view", handle.ns_view);
        logField("ns_window", handle.ns_window);
        logField("ca_layer", handle.ca_layer);
        logField("ui_view", handle.ui_view);
        logField("ui_window", handle.ui_window);
        logField("x11_window_id", handle.x11_window_id);
        logField("x11_display", handle.x11_display);
        logField("xcb_connection", handle.xcb_connection);
        logField("xcb_window_id", handle.xcb_window_id);
        logField("wl_display", handle.wl_display);
        logField("wl_surface", handle.wl_surface);
        logField("a_native_window", handle.a_native_window);
        if (handle.canvas_id != nullptr) {
            VNE_LOG_INFO << "  canvas_id    = " << handle.canvas_id;
        }
    }

    void logGeometry() const {
        using vne::xwin::examples::describe;
        const vne::xwin::WindowPosition position = window_->getPosition();
        VNE_LOG_INFO << "--- geometry (what a swapchain is sized from) ---";
        VNE_LOG_INFO << "  window id    = " << static_cast<std::uint32_t>(window_->getId());
        VNE_LOG_INFO << "  logical      = " << describe(window_->getSize());
        VNE_LOG_INFO << "  framebuffer  = " << describe(window_->getFramebufferSize());
        VNE_LOG_INFO << "  dpi_scale    = " << window_->getDpiScale();
        VNE_LOG_INFO << "  position     = (" << position.x << ", " << position.y << ")";
    }

    void logCapabilities() const {
        VNE_LOG_INFO << "--- capabilities ---";
        VNE_LOG_INFO << "  " << vne::xwin::examples::describe(manager_->getCapabilities());
        VNE_LOG_INFO << "--- monitors ---";
        for (const auto& monitor : manager_->getMonitors()) {
            VNE_LOG_INFO << "  " << vne::xwin::examples::describe(monitor);
        }
    }

    vne::xwin::Window* window_{nullptr};
    vne::xwin::WindowManager* manager_{nullptr};
};

}  // namespace

std::unique_ptr<vne::xwin::examples::IExample> createExample() {
    return std::make_unique<NativeHandleExample>();
}
