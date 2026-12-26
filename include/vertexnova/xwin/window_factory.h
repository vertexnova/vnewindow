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

/** @file window_factory.h Entry point: creates a connected WindowManager. */

#include "vertexnova/xwin/window_manager.h"
#include "vertexnova/xwin/xwin_export.h"
#include "vertexnova/xwin/xwin_types.h"

#include <memory>
#include <string>
#include <vector>

namespace vne::xwin {

class VNE_XWIN_API WindowFactory {
   public:
    /**
     * @brief Connects to the given window system.
     *
     * The manager is ready to use. There is no fallback to another window system: if this one
     * cannot be used the result is nullptr and getLastError() says why.
     */
    [[nodiscard]] static std::shared_ptr<WindowManager> createWindowManager(WindowAPI window_api);
    /** @brief Same, with getDefaultWindowAPI(). */
    [[nodiscard]] static std::shared_ptr<WindowManager> createWindowManager();

    /**
     * @brief The window system this process should use.
     *
     * One per platform, except on Linux: Wayland when WAYLAND_DISPLAY is set and the backend is
     * built in, otherwise X11. eNullWindow only if nothing else was built in.
     */
    [[nodiscard]] static WindowAPI getDefaultWindowAPI();
    /** @brief Window systems compiled into this library. */
    [[nodiscard]] static std::vector<WindowAPI> getAvailableWindowAPIs();

    [[nodiscard]] static std::string getVersion();
    [[nodiscard]] static std::string getBuildInfo();

    /** @brief Why the last createWindowManager() or openWindow() on this thread failed; empty if it did not. */
    [[nodiscard]] static std::string getLastError();
};

/** @brief Enumerator name, e.g. "eX11Window". */
[[nodiscard]] VNE_XWIN_API const char* toString(WindowAPI window_api) noexcept;

}  // namespace vne::xwin
