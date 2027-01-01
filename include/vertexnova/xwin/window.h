#pragma once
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

/** @file window.h One native window (vne::xwin::Window). */

#include "vertexnova/xwin/monitor_info.h"
#include "vertexnova/xwin/native_window_handle.h"
#include "vertexnova/xwin/xwin_export.h"
#include "vertexnova/xwin/xwin_types.h"

#include <vertexnova/events/types.h>

#include <cstdint>
#include <memory>
#include <span>
#include <string>

namespace vne::xwin {

class WindowRegistry;
class WindowController;

/**
 * @brief A native window, created by WindowManager::openWindow().
 *
 * **Units.** Window size and mouse coordinates share one unit: logical points on macOS, iOS,
 * Wayland and the web, pixels on Win32, X11 and Android. Framebuffer size is always real pixels;
 * size a swapchain or viewport from it, never from `width * scale`. Scroll offsets are in wheel
 * notches: positive y is wheel up, positive x is wheel left, as in GLFW and Dear ImGui.
 *
 * **Input.** A press of a held key is a repeat. When the window loses focus, held keys and mouse
 * buttons are released, so polling through vne::events::Input never sticks. With
 * WindowCursor::eDisabled the mouse position counts movement without limits: turn a camera by the
 * difference between two positions, and start over from the next position when the cursor mode or
 * the focus changes. In a browser this starts after the user's next click.
 *
 * **Lifetime.** When the user closes the window, one eWindowClose event is queued, isOpen()
 * becomes false and the window is hidden. The native handle stays valid so the renderer can be
 * shut down first; close(), WindowManager::removeWindow() and WindowManager::shutdown() destroy
 * it. A Window that outlives its manager is closed and safe to call, but does nothing.
 *
 * **Threads.** Call from the thread that created the manager (the main thread on Apple platforms).
 * isOpen(), getSize(), getFramebufferSize(), their width/height forms, getDpiScale(), getId() and
 * getNativeHandle() may also be called from a render thread.
 *
 * **Timing.** Setters send a request to the window system. Where that answers later (X11, Wayland,
 * macOS fullscreen), the getters change when WindowManager::processEvents() receives the answer.
 */
class VNE_XWIN_API Window final {
   public:
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    Window(Window&&) = delete;
    Window& operator=(Window&&) = delete;

    // -- Identity ---------------------------------------------------------------------------------

    /** @brief Process-unique id carried by every event of this window. Never reused. */
    [[nodiscard]] vne::events::WindowId getId() const noexcept;
    [[nodiscard]] WindowAPI getWindowAPI() const noexcept;
    /** @brief Handles for surface creation. Valid from openWindow() until the window is destroyed. */
    [[nodiscard]] NativeWindowHandle getNativeHandle() const noexcept;

    // -- Lifetime ---------------------------------------------------------------------------------

    /** @brief False once the user or the application closed the window. */
    [[nodiscard]] bool isOpen() const noexcept;
    /** @brief Destroys the native window. Queues no close event; may be called again. */
    void close();

    // -- Geometry ---------------------------------------------------------------------------------

    [[nodiscard]] WindowSize getSize() const noexcept;
    [[nodiscard]] uint32_t getWidth() const noexcept;
    [[nodiscard]] uint32_t getHeight() const noexcept;
    /** @brief Drawable size in real pixels. */
    [[nodiscard]] WindowSize getFramebufferSize() const noexcept;
    [[nodiscard]] uint32_t getFramebufferWidth() const noexcept;
    [[nodiscard]] uint32_t getFramebufferHeight() const noexcept;
    /** @brief UI scale chosen by the user or the display: 1.0 is normal, 2.0 is double size. */
    [[nodiscard]] float getDpiScale() const noexcept;
    /** @brief Sets the size of the drawable area, without title bar and borders. */
    void resize(uint32_t width, uint32_t height);
    /**
     * @brief The renderer presented a frame of @p width x @p height pixels. Safe from any thread.
     *
     * Once called, X11 normally answers a window manager resize (_NET_WM_SYNC_REQUEST) only after a
     * frame of the new size was presented, so the compositor does not show the window grown but
     * unpainted. If no such frame arrives within 30 event polls of a pending resize, X11 answers
     * anyway so the window manager keeps synchronizing. Windows whose renderer never calls this
     * keep answering on the next event poll.
     */
    void notifyFramePresented(uint32_t width, uint32_t height) noexcept;
    void setWindowLimits(const WindowLimits& limits);
    /** @brief Top-left corner of the window frame, title bar included, y down. */
    [[nodiscard]] WindowPosition getPosition() const noexcept;
    void setPosition(int32_t x, int32_t y);

    // -- State ------------------------------------------------------------------------------------

    /**
     * @brief Switches between windowed, maximized, fullscreen and borderless.
     *
     * eWindowed returns to the size and position the window had before.
     * @param monitor Index in WindowManager::getMonitors() to cover; used by eFullscreen and eBorderless.
     */
    void setWindowMode(WindowMode mode, uint32_t monitor = kCurrentMonitor);
    [[nodiscard]] WindowMode getWindowMode() const noexcept;
    /** @brief Shorthand for setWindowMode(eFullscreen) and setWindowMode(eWindowed). */
    void setFullscreen(bool enabled);
    [[nodiscard]] bool isFullscreen() const noexcept;
    void minimize();
    void maximize();
    /** @brief Brings a minimized window back; otherwise returns to eWindowed. */
    void restore();
    [[nodiscard]] bool isMinimized() const noexcept;
    void show();
    void hide();
    [[nodiscard]] bool isVisible() const noexcept;
    [[nodiscard]] bool isFocused() const noexcept;

    // -- Appearance and behaviour -----------------------------------------------------------------

    void setTitle(const std::string& title);
    [[nodiscard]] const std::string& getTitle() const noexcept;
    /** @brief Whether the user may resize the window. resize() keeps working either way. */
    void setResizable(bool enabled);
    [[nodiscard]] bool isResizable() const noexcept;
    void setAlwaysOnTop(bool enabled);
    [[nodiscard]] bool isAlwaysOnTop() const noexcept;
    /** @brief True when WindowDescriptor::transparent was requested and the backend supports it. */
    [[nodiscard]] bool isTransparent() const noexcept;
    void setCursor(WindowCursor cursor);
    [[nodiscard]] WindowCursor getCursor() const noexcept;
    /**
     * @brief Sets the icon from tightly packed RGBA8 rows, top row first.
     *
     * Where it shows is up to the desktop. GNOME ignores it and uses the application's .desktop file.
     */
    void setWindowIcon(std::span<const uint8_t> rgba_pixels, uint32_t width, uint32_t height);

   private:
    friend class WindowRegistry;
    friend class WindowController;

    explicit Window(std::unique_ptr<WindowController> controller) noexcept;

    std::unique_ptr<WindowController> controller_;
};

}  // namespace vne::xwin
