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

#include "common/gl/egl/wayland_frame_pacer.h"

#include <poll.h>

namespace vne::xwin::examples {

const wl_callback_listener WaylandFramePacer::kFrameListener{&WaylandFramePacer::frameDone};

std::unique_ptr<WaylandFramePacer> WaylandFramePacer::create(wl_display* display, wl_surface* surface) {
    wl_event_queue* queue = wl_display_create_queue(display);
    if (queue == nullptr) {
        return nullptr;
    }
    auto* wrapper = static_cast<wl_surface*>(wl_proxy_create_wrapper(surface));
    if (wrapper == nullptr) {
        wl_event_queue_destroy(queue);
        return nullptr;
    }
    wl_proxy_set_queue(reinterpret_cast<wl_proxy*>(wrapper), queue);
    return std::unique_ptr<WaylandFramePacer>(new WaylandFramePacer(display, queue, wrapper));
}

WaylandFramePacer::WaylandFramePacer(wl_display* display, wl_event_queue* queue, wl_surface* surface_wrapper) noexcept
    : display_{display}
    , queue_{queue}
    , surface_{surface_wrapper} {}

WaylandFramePacer::~WaylandFramePacer() {
    if (callback_ != nullptr) {
        wl_callback_destroy(callback_);
    }
    wl_proxy_wrapper_destroy(surface_);
    wl_event_queue_destroy(queue_);
}

void WaylandFramePacer::pace() {
    waitForFrame();
    if (callback_ == nullptr) {
        callback_ = wl_surface_frame(surface_);
        wl_callback_add_listener(callback_, &kFrameListener, this);
    }
}

void WaylandFramePacer::frameDone(void* data, wl_callback* callback, std::uint32_t /*time*/) {
    wl_callback_destroy(callback);
    static_cast<WaylandFramePacer*>(data)->callback_ = nullptr;
}

void WaylandFramePacer::waitForFrame() {
    using std::chrono::steady_clock;
    const steady_clock::time_point deadline = steady_clock::now() + kLongestWait;
    while (callback_ != nullptr) {
        if (wl_display_prepare_read_queue(display_, queue_) != 0) {
            if (wl_display_dispatch_queue_pending(display_, queue_) < 0) {
                return;
            }
            continue;
        }
        wl_display_flush(display_);
        const auto remaining_ms =
            std::chrono::duration_cast<std::chrono::milliseconds>(deadline - steady_clock::now()).count();
        pollfd descriptor{wl_display_get_fd(display_), POLLIN, 0};
        if (remaining_ms <= 0 || poll(&descriptor, 1, static_cast<int>(remaining_ms)) <= 0) {
            wl_display_cancel_read(display_);
            return;
        }
        if (wl_display_read_events(display_) < 0 || wl_display_dispatch_queue_pending(display_, queue_) < 0) {
            return;
        }
    }
}

}  // namespace vne::xwin::examples
