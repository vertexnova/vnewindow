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

#include "vertexnova/xwin/window_factory.h"

#include "vertexnova/xwin/xwin_version.h"

#include "common/last_error.h"
#include "common/window_registry.h"
#include "platform/null/null_platform.h"

#if VNE_XWIN_HAS_WIN32
#include "platform/win32/win32_platform.h"
#endif
#if VNE_XWIN_HAS_COCOA
#include "platform/cocoa/cocoa_platform.h"
#endif
#if VNE_XWIN_HAS_X11
#include "platform/linux/x11/x11_platform.h"
#endif
#if VNE_XWIN_HAS_WAYLAND
#include "platform/linux/wayland/wayland_platform.h"
#endif
#if VNE_XWIN_HAS_WASM
#include "platform/wasm/wasm_platform.h"
#endif
#if VNE_XWIN_HAS_UIKIT
#include "platform/uikit/uikit_platform.h"
#endif
#if VNE_XWIN_HAS_ANDROID
#include "platform/android/android_platform.h"
#endif

#include "xwin_config.h"

#include <vertexnova/logging/logging.h>

#include <cstdlib>
#include <sstream>

namespace vne::xwin {
namespace {
CREATE_VNE_LOGGER_CATEGORY("vne.xwin");

/* thread_local in .cpp only: MSVC C2492 forbids thread_local static data on DLL-exported classes. */
thread_local std::string g_last_error;

std::unique_ptr<INativePlatform> makePlatform(WindowAPI window_api) {
    switch (window_api) {
        case WindowAPI::eNullWindow:
            return std::make_unique<NullPlatform>();
#if VNE_XWIN_HAS_WIN32
        case WindowAPI::eWin32Window:
            return std::make_unique<Win32Platform>();
#endif
#if VNE_XWIN_HAS_COCOA
        case WindowAPI::eCocoaWindow:
            return std::make_unique<CocoaPlatform>();
#endif
#if VNE_XWIN_HAS_X11
        case WindowAPI::eX11Window:
            return std::make_unique<X11Platform>();
#endif
#if VNE_XWIN_HAS_WAYLAND
        case WindowAPI::eWaylandWindow:
            return std::make_unique<WaylandPlatform>();
#endif
#if VNE_XWIN_HAS_WASM
        case WindowAPI::eWasmWindow:
            return std::make_unique<WasmPlatform>();
#endif
#if VNE_XWIN_HAS_UIKIT
        case WindowAPI::eIosUikitWindow:
            return std::make_unique<UIKitPlatform>();
#endif
#if VNE_XWIN_HAS_ANDROID
        case WindowAPI::eAndroidSurfaceWindow:
            return std::make_unique<AndroidPlatform>();
#endif
        default:
            return nullptr;
    }
}

#if VNE_XWIN_HAS_WAYLAND
bool hasEnvironment(const char* name) {
    const char* value = std::getenv(name);
    return value != nullptr && value[0] != '\0';
}
#endif

}  // namespace

void setLastError(std::string message) {
    g_last_error = std::move(message);
}

std::shared_ptr<WindowManager> WindowFactory::createWindowManager(WindowAPI window_api) {
    g_last_error.clear();
    std::unique_ptr<INativePlatform> platform = makePlatform(window_api);
    if (!platform) {
        g_last_error = std::string(toString(window_api)) + " is not built into this library.";
        return nullptr;
    }
    auto registry = std::make_unique<WindowRegistry>(std::move(platform));
    std::string error;
    if (!registry->connect(error)) {
        g_last_error = error;
        VNE_LOG_ERROR << "vne::xwin: " << toString(window_api) << ": " << error;
        return nullptr;
    }
    return std::shared_ptr<WindowManager>(new WindowManager(std::move(registry)));
}

std::shared_ptr<WindowManager> WindowFactory::createWindowManager() {
    return createWindowManager(getDefaultWindowAPI());
}

WindowAPI WindowFactory::getDefaultWindowAPI() {
#if VNE_XWIN_HAS_WASM
    return WindowAPI::eWasmWindow;
#elif VNE_XWIN_HAS_WIN32
    return WindowAPI::eWin32Window;
#elif VNE_XWIN_HAS_ANDROID
    return WindowAPI::eAndroidSurfaceWindow;
#elif VNE_XWIN_HAS_UIKIT
    return WindowAPI::eIosUikitWindow;
#elif VNE_XWIN_HAS_COCOA
    return WindowAPI::eCocoaWindow;
#elif VNE_XWIN_HAS_WAYLAND && VNE_XWIN_HAS_X11
    return hasEnvironment("WAYLAND_DISPLAY") ? WindowAPI::eWaylandWindow : WindowAPI::eX11Window;
#elif VNE_XWIN_HAS_WAYLAND
    return WindowAPI::eWaylandWindow;
#elif VNE_XWIN_HAS_X11
    return WindowAPI::eX11Window;
#else
    return WindowAPI::eNullWindow;
#endif
}

std::vector<WindowAPI> WindowFactory::getAvailableWindowAPIs() {
    std::vector<WindowAPI> apis = {WindowAPI::eNullWindow};
#if VNE_XWIN_HAS_WIN32
    apis.push_back(WindowAPI::eWin32Window);
#endif
#if VNE_XWIN_HAS_COCOA
    apis.push_back(WindowAPI::eCocoaWindow);
#endif
#if VNE_XWIN_HAS_X11
    apis.push_back(WindowAPI::eX11Window);
#endif
#if VNE_XWIN_HAS_WAYLAND
    apis.push_back(WindowAPI::eWaylandWindow);
#endif
#if VNE_XWIN_HAS_WASM
    apis.push_back(WindowAPI::eWasmWindow);
#endif
#if VNE_XWIN_HAS_UIKIT
    apis.push_back(WindowAPI::eIosUikitWindow);
#endif
#if VNE_XWIN_HAS_ANDROID
    apis.push_back(WindowAPI::eAndroidSurfaceWindow);
#endif
    return apis;
}

std::string WindowFactory::getVersion() {
    return libraryVersion() ? std::string(libraryVersion()) : std::string();
}

std::string WindowFactory::getBuildInfo() {
    std::ostringstream o;
    o << PROJECT_NAME << " " << PROJECT_VERSION << " | APIs: ";
    bool first = true;
    for (const WindowAPI api : getAvailableWindowAPIs()) {
        o << (first ? "" : ", ") << toString(api);
        first = false;
    }
    return o.str();
}

std::string WindowFactory::getLastError() {
    return g_last_error;
}

const char* toString(WindowAPI window_api) noexcept {
    switch (window_api) {
        case WindowAPI::eNullWindow:
            return "eNullWindow";
        case WindowAPI::eWin32Window:
            return "eWin32Window";
        case WindowAPI::eCocoaWindow:
            return "eCocoaWindow";
        case WindowAPI::eX11Window:
            return "eX11Window";
        case WindowAPI::eWaylandWindow:
            return "eWaylandWindow";
        case WindowAPI::eIosUikitWindow:
            return "eIosUikitWindow";
        case WindowAPI::eAndroidSurfaceWindow:
            return "eAndroidSurfaceWindow";
        case WindowAPI::eWasmWindow:
            return "eWasmWindow";
    }
    return "Unknown";
}

}  // namespace vne::xwin
