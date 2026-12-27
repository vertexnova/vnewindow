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

/** @file wayland_frame_pacer.h Vsync for one Wayland surface, with a limit on the wait. */

#include <chrono>
#include <cstdint>
#include <memory>

#include <wayland-client.h>

namespace vne::xwin::examples {

/**
 * @brief Waits for the compositor's frame callback before a swap, at most kLongestWait.
 *
 * Mesa's own vsync waits for a frame callback, and a hidden or minimized window gets none: the swap
 * would then stop the whole loop, events included. So EGL stays at swap interval 0 and the wait is
 * done here, on an event queue of its own that leaves the window library's events alone.
 *
 * @warning Not thread-safe. Use it from the thread that swaps the surface.
 */
class WaylandFramePacer {
   public:
    /** @return nullptr when the event queue or the surface wrapper cannot be created. */
    [[nodiscard]] static std::unique_ptr<WaylandFramePacer> create(wl_display* display, wl_surface* surface);

    ~WaylandFramePacer();

    WaylandFramePacer(const WaylandFramePacer&) = delete;
    WaylandFramePacer& operator=(const WaylandFramePacer&) = delete;
    WaylandFramePacer(WaylandFramePacer&&) = delete;
    WaylandFramePacer& operator=(WaylandFramePacer&&) = delete;

    /** @brief Call before the swap: waits for the previous frame and asks to be told about this one. */
    void pace();

   private:
    /** Longer than any refresh interval; a hidden window draws at this pace. */
    static constexpr std::chrono::milliseconds kLongestWait{100};

    static const wl_callback_listener kFrameListener;

    WaylandFramePacer(wl_display* display, wl_event_queue* queue, wl_surface* surface_wrapper) noexcept;

    static void frameDone(void* data, wl_callback* callback, std::uint32_t time);
    void waitForFrame();

    wl_display* display_;
    wl_event_queue* queue_;
    wl_surface* surface_;  ///< Wrapper of the window's surface, so callbacks land in queue_
    wl_callback* callback_{nullptr};
};

}  // namespace vne::xwin::examples
