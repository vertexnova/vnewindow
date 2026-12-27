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

/**
 * @file cube_view.h
 *
 * One window that shows the cube: its context and its renderer, destroyed in order.
 */

#include "common/gl/cube_renderer.h"
#include "common/gl/gl_context.h"
#include "common/perf_stats.h"

#include "vertexnova/xwin/window.h"

#include <chrono>
#include <memory>
#include <span>
#include <utility>

namespace vne::xwin::examples {

/** @brief One part of a window and what the cube shows there. */
struct CubePane {
    PaneArea area;
    CubeFrame frame;
};

/**
 * @brief Converts a pointer position from window units to framebuffer pixels, the units of
 *        everything drawn.
 */
[[nodiscard]] inline CubeFrame::Point toFramebuffer(const vne::xwin::Window& window, float x, float y) {
    const vne::xwin::WindowSize size = window.getSize();
    const vne::xwin::WindowSize pixels = window.getFramebufferSize();
    if (size.width == 0U || size.height == 0U) {
        return {x, y};
    }
    return {x * static_cast<float>(pixels.width) / static_cast<float>(size.width),
            y * static_cast<float>(pixels.height) / static_cast<float>(size.height)};
}

/**
 * @brief The cube in one window.
 *
 * @warning Not thread-safe. Create, use and destroy it on one thread, before the window is removed;
 *          see IGlContext.
 */
class CubeView {
   public:
    /** @return nullptr with the reason logged. */
    [[nodiscard]] static std::unique_ptr<CubeView> create(std::shared_ptr<vne::xwin::Window> window) {
        std::unique_ptr<IGlContext> context = createGlContext(window);
        if (!context) {
            return nullptr;
        }
        std::unique_ptr<CubeRenderer> renderer = CubeRenderer::create();
        if (!renderer) {
            return nullptr;
        }
        std::unique_ptr<CubeView> view(new CubeView());
        view->window_ = std::move(window);
        view->context_ = std::move(context);
        view->renderer_ = std::move(renderer);
        return view;
    }

    ~CubeView() {
        // GL objects are deleted only while their context is current. When it cannot be bound,
        // destroying the context frees them instead.
        if (renderer_ && !context_->bind()) {
            renderer_->abandonGlObjects();
        }
        renderer_.reset();
    }

    CubeView(const CubeView&) = delete;
    CubeView& operator=(const CubeView&) = delete;
    CubeView(CubeView&&) = delete;
    CubeView& operator=(CubeView&&) = delete;

    /** @brief Draws @p frame over the whole framebuffer and presents it. */
    FrameTiming render(const CubeFrame& frame) {
        if (!context_->makeCurrent()) {
            return {};
        }
        // Read after makeCurrent(), which follows a size change, so the pane covers the drawable.
        const vne::xwin::WindowSize size = window_->getFramebufferSize();
        const CubePane pane{{0U, 0U, size.width, size.height}, frame};
        return present(size, std::span<const CubePane>(&pane, 1U));
    }

    /** @brief Draws every pane and presents once. */
    FrameTiming render(std::span<const CubePane> panes) {
        if (!context_->makeCurrent()) {
            return {};
        }
        return present(window_->getFramebufferSize(), panes);
    }

    /**
     * @brief Waits until the GPU has carried out every frame drawn so far.
     * @return False when the context cannot be bound, so the wait did not run.
     */
    [[nodiscard]] bool finish() {
        if (!context_->bind()) {
            return false;
        }
        renderer_->finish();
        return true;
    }

    /** @copydoc IGlContext::setVSync */
    bool setVSync(bool is_enabled) { return context_->setVSync(is_enabled); }
    [[nodiscard]] const std::shared_ptr<vne::xwin::Window>& window() const noexcept { return window_; }

   private:
    CubeView() = default;

    /** Draws @p panes into a framebuffer of @p size with the context current, then presents. */
    FrameTiming present(vne::xwin::WindowSize size, std::span<const CubePane> panes) {
        using Clock = std::chrono::steady_clock;
        using Milliseconds = std::chrono::duration<float, std::milli>;
        const Clock::time_point start = Clock::now();
        if (panes.size() > 1U) {
            // What no pane covers shows as the dividing lines.
            renderer_->clear(size);
        }
        for (const CubePane& pane : panes) {
            renderer_->draw(size, pane.area, pane.frame);
        }
        const Clock::time_point drawn = Clock::now();
        context_->swapBuffers();
        return {Milliseconds(drawn - start).count(), Milliseconds(Clock::now() - drawn).count()};
    }

    std::shared_ptr<vne::xwin::Window> window_;
    std::unique_ptr<IGlContext> context_;
    std::unique_ptr<CubeRenderer> renderer_;
};

}  // namespace vne::xwin::examples
