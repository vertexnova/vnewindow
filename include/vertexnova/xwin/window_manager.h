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

/** @file window_manager.h Owns the windows of an application and pumps their events. */

#include "vertexnova/xwin/monitor_info.h"
#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_capabilities.h"
#include "vertexnova/xwin/window_descriptor.h"
#include "vertexnova/xwin/xwin_export.h"
#include "vertexnova/xwin/xwin_types.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace vne::xwin {

class WindowRegistry;

/**
 * @brief Connection to the window system, and owner of every window opened through it.
 *
 * Created ready to use by WindowFactory::createWindowManager(). Call from one thread, the one that
 * created it; on Apple platforms that must be the main thread.
 *
 * @code
 * auto manager = WindowFactory::createWindowManager();
 * auto window = manager->openWindow("Demo", 1280, 720);
 * while (window->isOpen()) {
 *     manager->processEvents();                                   // OS -> event queue
 *     vne::events::EventManager::instance().processEvents();      // event queue -> listeners
 *     render(*window);
 *     vne::events::Input::nextFrame();
 * }
 * destroySurface();                                               // native handle is still valid here
 * manager->shutdown();
 * @endcode
 */
class VNE_XWIN_API WindowManager final {
   public:
    ~WindowManager();

    WindowManager(const WindowManager&) = delete;
    WindowManager& operator=(const WindowManager&) = delete;
    WindowManager(WindowManager&&) = delete;
    WindowManager& operator=(WindowManager&&) = delete;

    // -- Lifetime ---------------------------------------------------------------------------------

    /** @brief Destroys all windows and disconnects. Runs from the destructor; may be called again. */
    void shutdown();
    /** @brief True until shutdown(). */
    [[nodiscard]] bool isInitialized() const noexcept;

    // -- Windows ----------------------------------------------------------------------------------

    /** @return The window, or nullptr with the reason in WindowFactory::getLastError(). */
    [[nodiscard]] std::shared_ptr<Window> openWindow(const WindowDescriptor& descriptor);
    [[nodiscard]] std::shared_ptr<Window> openWindow(const std::string& title, uint32_t width, uint32_t height);
    /** @brief Destroys the window and forgets it. Ignores windows of other managers. */
    void removeWindow(const std::shared_ptr<Window>& window);
    void destroyAllWindows();

    [[nodiscard]] std::size_t getWindowCount() const noexcept;
    [[nodiscard]] std::vector<std::shared_ptr<Window>> getWindows() const;
    /** @brief The first window opened, unless setPrimaryWindow() chose another one. */
    [[nodiscard]] std::shared_ptr<Window> getPrimaryWindow() const noexcept;
    void setPrimaryWindow(const std::shared_ptr<Window>& window);
    /** @brief The window that has keyboard focus, or nullptr when none of ours has it. */
    [[nodiscard]] std::shared_ptr<Window> getFocusedWindow() const noexcept;
    /** @brief Asks the window system to raise and focus the window. It may refuse. */
    void focusWindow(const std::shared_ptr<Window>& window);
    /** @brief Resolves the window an event came from. @return nullptr if it has been removed. */
    [[nodiscard]] std::shared_ptr<Window> findWindow(vne::events::WindowId id) const;

    // -- Events -----------------------------------------------------------------------------------

    /**
     * @brief Receives pending OS events and queues them on vne::events::EventManager. Never blocks.
     *
     * This only fills the queue. Each frame the application then calls
     * vne::events::EventManager::instance().processEvents() to dispatch it, and
     * vne::events::Input::nextFrame() once after its simulation step. xwin calls neither.
     */
    void processEvents();
    /** @brief True if any window is closed and waiting for removeWindow(). */
    [[nodiscard]] bool shouldClose() const noexcept;
    /** @brief True if there are windows and none of them is open. */
    [[nodiscard]] bool shouldCloseAll() const noexcept;

    /**
     * @brief Queues a process-wide lifecycle event.
     *
     * For hosts that see transitions the library cannot: the Android activity and custom iOS scene
     * delegates. It carries no window id. On eLowMemory, release what you can; mobile systems
     * terminate apps that ignore it.
     */
    static void notifyApplicationLifecycle(ApplicationLifecycle transition);

    // -- System -----------------------------------------------------------------------------------

    [[nodiscard]] WindowAPI getWindowAPI() const noexcept;
    [[nodiscard]] std::string getPlatformInfo() const;
    [[nodiscard]] WindowCapabilities getCapabilities() const;
    /** @brief Connected displays, freshly queried. Empty where WindowCapabilities::monitors is false. */
    [[nodiscard]] std::vector<MonitorInfo> getMonitors() const;
    /** @brief Clipboard content as UTF-8; empty if there is no text. */
    [[nodiscard]] std::string getClipboardText() const;
    void setClipboardText(const std::string& utf8_text);

   private:
    friend class WindowFactory;

    explicit WindowManager(std::unique_ptr<WindowRegistry> registry) noexcept;

    std::unique_ptr<WindowRegistry> registry_;
};

}  // namespace vne::xwin
