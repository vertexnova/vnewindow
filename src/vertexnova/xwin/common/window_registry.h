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

/** @file window_registry.h Window list, focus and lifetime rules, shared by every backend. */

#include "vertexnova/xwin/window.h"
#include "vertexnova/xwin/window_capabilities.h"
#include "vertexnova/xwin/window_descriptor.h"

#include "common/native_platform.h"

#include <vertexnova/events/types.h>

#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace vne::xwin {

class WindowController;

class WindowRegistry final {
   public:
    explicit WindowRegistry(std::unique_ptr<INativePlatform> platform);
    ~WindowRegistry();

    WindowRegistry(const WindowRegistry&) = delete;
    WindowRegistry& operator=(const WindowRegistry&) = delete;
    WindowRegistry(WindowRegistry&&) = delete;
    WindowRegistry& operator=(WindowRegistry&&) = delete;

    // -- Lifetime ---------------------------------------------------------------------------------

    [[nodiscard]] bool connect(std::string& error);
    void shutdown();
    [[nodiscard]] bool isConnected() const noexcept { return is_connected_ && !is_shutdown_requested_; }

    // -- Windows ----------------------------------------------------------------------------------

    [[nodiscard]] std::shared_ptr<Window> openWindow(const WindowDescriptor& descriptor);
    void removeWindow(const std::shared_ptr<Window>& window);
    void destroyAllWindows();
    [[nodiscard]] const std::vector<std::shared_ptr<Window>>& windows() const noexcept { return windows_; }
    [[nodiscard]] std::shared_ptr<Window> primaryWindow() const noexcept { return primary_; }
    void setPrimaryWindow(const std::shared_ptr<Window>& window);
    [[nodiscard]] std::shared_ptr<Window> focusedWindow() const noexcept;
    void focusWindow(const std::shared_ptr<Window>& window);

    // -- Events -----------------------------------------------------------------------------------

    void pumpEvents();

    // -- System -----------------------------------------------------------------------------------

    [[nodiscard]] const INativePlatform& platform() const noexcept { return *platform_; }
    [[nodiscard]] std::vector<MonitorInfo> monitors() const;
    [[nodiscard]] std::string clipboardText();
    void setClipboardText(const std::string& utf8_text);

    // -- Called by WindowController ---------------------------------------------------------------------

    void onWindowFocusChanged(const WindowController& window, bool focused) noexcept;
    /** @brief Runs application code from inside an OS loop; windows stay alive until it returns. */
    void invokeCallback(const std::function<void()>& callback);
    /** @brief Logs and asserts, in debug builds, when not on the thread that created the manager. */
    void checkThread(const char* function) const;

   private:
    /** @brief Holds back window destruction while backend or application code is on the stack. */
    class DispatchScope {
       public:
        explicit DispatchScope(int& depth) noexcept
            : depth_(depth) {
            ++depth_;
        }
        ~DispatchScope() { --depth_; }
        DispatchScope(const DispatchScope&) = delete;
        DispatchScope& operator=(const DispatchScope&) = delete;
        DispatchScope(DispatchScope&&) = delete;
        DispatchScope& operator=(DispatchScope&&) = delete;

       private:
        int& depth_;
    };

    [[nodiscard]] bool owns(const std::shared_ptr<Window>& window) const noexcept;
    void deferDestroy(std::shared_ptr<Window> window);
    void destroyDeferred();
    void teardown();

    // Declared first so it outlives every window.
    std::unique_ptr<INativePlatform> platform_;
    std::vector<std::shared_ptr<Window>> windows_;
    /** Removed while busy: closed, but not freed until the stack has unwound. */
    std::vector<std::shared_ptr<Window>> deferred_;
    std::shared_ptr<Window> primary_;
    const WindowController* focused_ = nullptr;
    const std::thread::id owner_thread_ = std::this_thread::get_id();
    int dispatch_depth_ = 0;
    bool is_connected_ = false;
    bool is_shutdown_requested_ = false;
};

}  // namespace vne::xwin
