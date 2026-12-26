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

#include "platform/linux/x11/x11_platform.h"

#include "platform/linux/x11/x11_window.h"

#include "common/window_controller.h"

#include <vertexnova/logging/logging.h>

#include <X11/XKBlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#if VNE_XWIN_HAS_XRANDR
#include <X11/extensions/Xrandr.h>
#endif
#if VNE_XWIN_HAS_X11_XCB
#include <X11/Xlib-xcb.h>
#endif
#if VNE_XWIN_HAS_XSYNC
#include <X11/extensions/sync.h>
#endif
#include <poll.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace vne::xwin {
namespace {
CREATE_VNE_LOGGER_CATEGORY("vne.xwin.x11");

constexpr float kDefaultDpi = 96.0F;
constexpr int kBitsPerByte = 8;
constexpr int kFormat32 = 32;
constexpr long kMaxPropertyLength = 0x1FFFFFFFL;
constexpr auto kClipboardTimeout = std::chrono::milliseconds(500);
constexpr int kClipboardPollMs = 10;

int ignoreXError(Display* /*display*/, XErrorEvent* /*event*/) {
    return 0;
}

/**
 * @brief Ignores X errors for requests aimed at windows we do not control. Xlib's default handler
 * would end the process, for example when a clipboard requestor exits mid-transfer.
 */
class ScopedXErrorTrap {
   public:
    explicit ScopedXErrorTrap(Display* display)
        : display_(display) {
        XSync(display_, False);
        previous_ = XSetErrorHandler(ignoreXError);
    }
    ~ScopedXErrorTrap() {
        XSync(display_, False);
        XSetErrorHandler(previous_);
    }
    ScopedXErrorTrap(const ScopedXErrorTrap&) = delete;
    ScopedXErrorTrap& operator=(const ScopedXErrorTrap&) = delete;
    ScopedXErrorTrap(ScopedXErrorTrap&&) = delete;
    ScopedXErrorTrap& operator=(ScopedXErrorTrap&&) = delete;

   private:
    Display* display_;
    XErrorHandler previous_ = nullptr;
};

std::string latin1FromUtf8(const std::string& utf8) {
    std::string out;
    out.reserve(utf8.size());
    for (std::size_t i = 0; i < utf8.size(); ++i) {
        const auto lead = static_cast<unsigned char>(utf8[i]);
        if (lead < 0x80U) {
            out.push_back(static_cast<char>(lead));
            continue;
        }
        // Only two-byte sequences starting with C2 or C3 fit in Latin-1.
        if ((lead == 0xC2U || lead == 0xC3U) && i + 1U < utf8.size()) {
            const auto next = static_cast<unsigned char>(utf8[++i]);
            out.push_back(static_cast<char>(((lead & 0x03U) << 6U) | (next & 0x3FU)));
            continue;
        }
        out.push_back('?');
        while (i + 1U < utf8.size() && (static_cast<unsigned char>(utf8[i + 1U]) & 0xC0U) == 0x80U) {
            ++i;
        }
    }
    return out;
}

}  // namespace

X11Platform::~X11Platform() {
    disconnect();
}

// -------------------------------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------------------------------

bool X11Platform::connect(std::string& error) {
    static std::once_flag s_x11_threads_init_once;
    std::call_once(s_x11_threads_init_once, []() { (void)XInitThreads(); });

    display_ = XOpenDisplay(nullptr);
    if (!display_) {
        const char* name = std::getenv("DISPLAY");
        error = std::string("Cannot open the X display (DISPLAY=") + (name ? name : "unset") + ").";
        return false;
    }
    screen_ = DefaultScreen(display_);
    root_ = RootWindow(display_, screen_);
    internAtoms();
#if VNE_XWIN_HAS_XSYNC
    int event_base = 0;
    int error_base = 0;
    int major = 0;
    int minor = 0;
    sync_available_ =
        XSyncQueryExtension(display_, &event_base, &error_base) != 0 && XSyncInitialize(display_, &major, &minor) != 0;
#endif

    // Holding a key then repeats KeyPress only, instead of faking release/press pairs.
    XkbSetDetectableAutoRepeat(display_, True, nullptr);
#if VNE_XWIN_HAS_X11_XCB
    xcb_connection_ = XGetXCBConnection(display_);
#endif

    helper_ = XCreateSimpleWindow(display_, root_, 0, 0, 1, 1, 0, 0, 0);
    XSelectInput(display_, root_, PropertyChangeMask);  // RESOURCE_MANAGER carries Xft.dpi
    readScale();
    return true;
}

void X11Platform::disconnect() {
    if (!display_) {
        return;
    }
    windows_.clear();
    if (helper_) {
        XDestroyWindow(display_, helper_);
        helper_ = 0;
    }
    XSync(display_, False);
    XCloseDisplay(display_);
    display_ = nullptr;
    xcb_connection_ = nullptr;
    screen_ = 0;
    root_ = 0;
    clipboard_.clear();
}

std::unique_ptr<INativeWindow> X11Platform::createWindow(WindowController& controller) {
    return std::make_unique<X11NativeWindow>(controller, *this);
}

void X11Platform::addWindow(::Window id, X11NativeWindow* window) {
    windows_[id] = window;
}

void X11Platform::removeWindow(::Window id) noexcept {
    windows_.erase(id);
}

// -------------------------------------------------------------------------------------------------
// Events
// -------------------------------------------------------------------------------------------------

void X11Platform::pumpEvents() {
    if (!display_) {
        return;
    }
    // The application has had a frame since the last resize was handed to it: tell the compositor.
    for (const auto& [id, window] : windows_) {
        window->acknowledgeResize();
    }
    XEvent event{};
    while (XPending(display_) > 0) {
        XNextEvent(display_, &event);
        if (event.type == SelectionRequest) {
            handleSelectionRequest(event.xselectionrequest);
        } else if (event.type == SelectionClear) {
            clipboard_.clear();
        } else if (event.type == MappingNotify) {
            XRefreshKeyboardMapping(&event.xmapping);
        } else if (event.type == PropertyNotify && event.xproperty.window == root_) {
            if (event.xproperty.atom == XA_RESOURCE_MANAGER) {
                readScale();
                // A live-resize callback may open or remove windows, so walk a copy.
                const auto windows = windows_;
                for (const auto& [id, window] : windows) {
                    window->scaleChanged();
                }
            }
        } else {
            const auto found = windows_.find(event.xany.window);
            if (found != windows_.end()) {
                found->second->handleEvent(event);
            }
        }
    }
}

void X11Platform::focusWindow(INativeWindow& window) {
    static_cast<X11NativeWindow&>(window).activate();
}

void X11Platform::sendRootMessage(::Window window, Atom type, long data0, long data1, long data2, long data3) const {
    XEvent event{};
    event.type = ClientMessage;
    event.xclient.window = window;
    event.xclient.message_type = type;
    event.xclient.format = kFormat32;
    event.xclient.data.l[0] = data0;
    event.xclient.data.l[1] = data1;
    event.xclient.data.l[2] = data2;
    event.xclient.data.l[3] = data3;
    XSendEvent(display_, root_, False, SubstructureRedirectMask | SubstructureNotifyMask, &event);
    XFlush(display_);
}

// -------------------------------------------------------------------------------------------------
// Clipboard
// -------------------------------------------------------------------------------------------------

void X11Platform::setClipboardText(const std::string& utf8_text) {
    if (!display_) {
        return;
    }
    clipboard_ = utf8_text;
    XSetSelectionOwner(display_, atoms_.clipboard, helper_, CurrentTime);
    XFlush(display_);
}

std::string X11Platform::clipboardText() {
    if (!display_) {
        return {};
    }
    const ::Window owner = XGetSelectionOwner(display_, atoms_.clipboard);
    if (owner == None) {
        return {};
    }
    if (owner == helper_) {
        return clipboard_;
    }

    // Another application owns it: ask for a copy and wait a little for the answer.
    XDeleteProperty(display_, helper_, atoms_.clipboard_property);
    XConvertSelection(display_, atoms_.clipboard, atoms_.utf8_string, atoms_.clipboard_property, helper_, CurrentTime);
    XFlush(display_);

    XEvent event{};
    const auto deadline = std::chrono::steady_clock::now() + kClipboardTimeout;
    while (!XCheckTypedWindowEvent(display_, helper_, SelectionNotify, &event)) {
        if (std::chrono::steady_clock::now() >= deadline) {
            return {};
        }
        pollfd connection{ConnectionNumber(display_), POLLIN, 0};
        poll(&connection, 1, kClipboardPollMs);
    }
    if (event.xselection.property == None) {
        return {};
    }

    Atom type = None;
    int format = 0;
    unsigned long count = 0;
    unsigned long remaining = 0;
    unsigned char* data = nullptr;
    std::string text;
    if (XGetWindowProperty(display_,
                           helper_,
                           atoms_.clipboard_property,
                           0,
                           kMaxPropertyLength,
                           True,
                           AnyPropertyType,
                           &type,
                           &format,
                           &count,
                           &remaining,
                           &data)
        == Success) {
        // INCR (incremental transfer of very large text) is not supported.
        if (data != nullptr && type != atoms_.incr && format == kBitsPerByte) {
            text.assign(reinterpret_cast<const char*>(data), count);
        }
        if (data != nullptr) {
            XFree(data);
        }
    }
    return text;
}

void X11Platform::handleSelectionRequest(const XSelectionRequestEvent& request) {
    XSelectionEvent reply{};
    reply.type = SelectionNotify;
    reply.send_event = True;
    reply.display = request.display;
    reply.requestor = request.requestor;
    reply.selection = request.selection;
    reply.target = request.target;
    reply.property = None;
    reply.time = request.time;

    const ScopedXErrorTrap trap(display_);
    const auto max_bytes = static_cast<std::size_t>(XMaxRequestSize(display_)) * 3U;
    const auto put = [&](Atom type, int format, const void* data, std::size_t count) {
        XChangeProperty(display_,
                        request.requestor,
                        request.property,
                        type,
                        format,
                        PropModeReplace,
                        static_cast<const unsigned char*>(data),
                        static_cast<int>(count));
        reply.property = request.property;
    };

    if (request.selection == atoms_.clipboard && request.property != None) {
        if (request.target == atoms_.targets) {
            const Atom offered[] = {atoms_.targets, atoms_.utf8_string, XA_STRING};
            put(XA_ATOM, kFormat32, offered, sizeof(offered) / sizeof(offered[0]));
        } else if (request.target == atoms_.utf8_string && clipboard_.size() <= max_bytes) {
            put(atoms_.utf8_string, kBitsPerByte, clipboard_.data(), clipboard_.size());
        } else if (request.target == XA_STRING && clipboard_.size() <= max_bytes) {
            const std::string latin1 = latin1FromUtf8(clipboard_);
            put(XA_STRING, kBitsPerByte, latin1.data(), latin1.size());
        }
    }
    XSendEvent(display_, request.requestor, False, NoEventMask, reinterpret_cast<XEvent*>(&reply));
}

// -------------------------------------------------------------------------------------------------
// System
// -------------------------------------------------------------------------------------------------

void X11Platform::internAtoms() {
    const auto atom = [this](const char* name) { return XInternAtom(display_, name, False); };
    atoms_.wm_delete_window = atom("WM_DELETE_WINDOW");
    atoms_.net_wm_sync_request = atom("_NET_WM_SYNC_REQUEST");
    atoms_.net_wm_sync_request_counter = atom("_NET_WM_SYNC_REQUEST_COUNTER");
    atoms_.wm_state = atom("WM_STATE");
    atoms_.net_wm_name = atom("_NET_WM_NAME");
    atoms_.net_wm_icon = atom("_NET_WM_ICON");
    atoms_.net_wm_state = atom("_NET_WM_STATE");
    atoms_.net_wm_state_fullscreen = atom("_NET_WM_STATE_FULLSCREEN");
    atoms_.net_wm_state_maximized_vert = atom("_NET_WM_STATE_MAXIMIZED_VERT");
    atoms_.net_wm_state_maximized_horz = atom("_NET_WM_STATE_MAXIMIZED_HORZ");
    atoms_.net_wm_state_above = atom("_NET_WM_STATE_ABOVE");
    atoms_.net_wm_state_hidden = atom("_NET_WM_STATE_HIDDEN");
    atoms_.net_frame_extents = atom("_NET_FRAME_EXTENTS");
    atoms_.net_active_window = atom("_NET_ACTIVE_WINDOW");
    atoms_.net_wm_user_time = atom("_NET_WM_USER_TIME");
    atoms_.net_workarea = atom("_NET_WORKAREA");
    atoms_.net_current_desktop = atom("_NET_CURRENT_DESKTOP");
    atoms_.motif_wm_hints = atom("_MOTIF_WM_HINTS");
    atoms_.utf8_string = atom("UTF8_STRING");
    atoms_.targets = atom("TARGETS");
    atoms_.clipboard = atom("CLIPBOARD");
    atoms_.incr = atom("INCR");
    atoms_.clipboard_property = atom("VNE_XWIN_CLIPBOARD");
}

std::vector<unsigned long> X11Platform::property(::Window window, Atom name, Atom type) const {
    std::vector<unsigned long> values;
    Atom actual_type = None;
    int format = 0;
    unsigned long count = 0;
    unsigned long remaining = 0;
    unsigned char* data = nullptr;
    if (XGetWindowProperty(display_,
                           window,
                           name,
                           0,
                           kMaxPropertyLength,
                           False,
                           type,
                           &actual_type,
                           &format,
                           &count,
                           &remaining,
                           &data)
        == Success) {
        // Xlib returns format-32 items as long, whatever the size of long is.
        if (data != nullptr && format == kFormat32) {
            const auto* items = reinterpret_cast<const unsigned long*>(data);
            values.assign(items, items + count);
        }
        if (data != nullptr) {
            XFree(data);
        }
    }
    return values;
}

void X11Platform::readScale() {
    scale_ = 1.0F;
    Atom type = None;
    int format = 0;
    unsigned long count = 0;
    unsigned long remaining = 0;
    unsigned char* data = nullptr;
    if (XGetWindowProperty(display_,
                           root_,
                           XA_RESOURCE_MANAGER,
                           0,
                           kMaxPropertyLength,
                           False,
                           XA_STRING,
                           &type,
                           &format,
                           &count,
                           &remaining,
                           &data)
            != Success
        || data == nullptr) {
        return;
    }
    const std::string resources(reinterpret_cast<const char*>(data), count);
    XFree(data);
    constexpr const char* kKey = "Xft.dpi:";
    std::size_t at = resources.find(kKey);
    while (at != std::string::npos && at != 0U && resources[at - 1U] != '\n') {
        at = resources.find(kKey, at + 1U);
    }
    if (at != std::string::npos) {
        const float dpi = std::strtof(resources.c_str() + at + std::strlen(kKey), nullptr);
        if (dpi > 0.0F) {
            scale_ = dpi / kDefaultDpi;
        }
    }
}

bool X11Platform::compositorActive() const {
    const std::string name = "_NET_WM_CM_S" + std::to_string(screen_);
    return XGetSelectionOwner(display_, XInternAtom(display_, name.c_str(), False)) != None;
}

WindowAPI X11Platform::api() const noexcept {
    return WindowAPI::eX11Window;
}

std::string X11Platform::info() const {
    return "Linux X11 (Xlib)";
}

WindowCapabilities X11Platform::capabilities() const {
    WindowCapabilities capabilities;
    capabilities.multiple_windows = true;
    capabilities.monitors = true;
    capabilities.position = true;
    capabilities.resize = true;
    capabilities.resizable = true;
    capabilities.decorations = true;
    capabilities.hide = true;
    capabilities.minimize = true;
    capabilities.maximize = true;
    capabilities.fullscreen = true;
    capabilities.always_on_top = true;
    XVisualInfo visual{};
    capabilities.transparency =
        display_ && compositorActive() && XMatchVisualInfo(display_, screen_, 32, TrueColor, &visual) != 0;
    capabilities.cursor = true;
    capabilities.icon = true;
    capabilities.clipboard = true;
    capabilities.text_input = true;
    return capabilities;
}

std::vector<MonitorInfo> X11Platform::monitors() const {
    std::vector<MonitorInfo> result;
    if (!display_) {
        return result;
    }
#if VNE_XWIN_HAS_XRANDR
    int count = 0;
    XRRMonitorInfo* monitors = XRRGetMonitors(display_, root_, True, &count);
    XRRScreenResources* resources = XRRGetScreenResourcesCurrent(display_, root_);
    for (int i = 0; monitors != nullptr && i < count; ++i) {
        const XRRMonitorInfo& monitor = monitors[i];
        MonitorInfo info;
        if (char* name = XGetAtomName(display_, monitor.name)) {
            info.name = name;
            XFree(name);
        }
        info.bounds = {{monitor.x, monitor.y},
                       {static_cast<uint32_t>(monitor.width), static_cast<uint32_t>(monitor.height)}};
        info.is_primary = monitor.primary != 0;
        if (resources != nullptr && monitor.noutput > 0) {
            if (XRROutputInfo* output = XRRGetOutputInfo(display_, resources, monitor.outputs[0])) {
                XRRCrtcInfo* crtc = output->crtc ? XRRGetCrtcInfo(display_, resources, output->crtc) : nullptr;
                for (int m = 0; crtc != nullptr && m < resources->nmode; ++m) {
                    const XRRModeInfo& mode = resources->modes[m];
                    if (mode.id == crtc->mode && mode.hTotal != 0U && mode.vTotal != 0U) {
                        info.refresh_rate_hz = static_cast<uint32_t>(std::lround(
                            static_cast<double>(mode.dotClock) / (static_cast<double>(mode.hTotal) * mode.vTotal)));
                    }
                }
                if (crtc != nullptr) {
                    XRRFreeCrtcInfo(crtc);
                }
                XRRFreeOutputInfo(output);
            }
        }
        result.push_back(std::move(info));
    }
    if (resources != nullptr) {
        XRRFreeScreenResources(resources);
    }
    if (monitors != nullptr) {
        XRRFreeMonitors(monitors);
    }
#endif
    if (result.empty()) {
        MonitorInfo info;
        info.name = "X11 screen";
        info.bounds.size = {static_cast<uint32_t>(DisplayWidth(display_, screen_)),
                            static_cast<uint32_t>(DisplayHeight(display_, screen_))};
        info.is_primary = true;
        result.push_back(std::move(info));
    }

    // XRandR may name no primary output. Callers can rely on exactly one.
    if (std::none_of(result.begin(), result.end(), [](const MonitorInfo& m) { return m.is_primary; })) {
        result.front().is_primary = true;
    }

    // The window manager publishes one work area per desktop, for the whole screen.
    const std::vector<unsigned long> desktop = property(root_, atoms_.net_current_desktop, XA_CARDINAL);
    const std::vector<unsigned long> areas = property(root_, atoms_.net_workarea, XA_CARDINAL);
    const std::size_t first = (desktop.empty() ? 0U : static_cast<std::size_t>(desktop[0])) * 4U;
    for (std::size_t i = 0; i < result.size(); ++i) {
        MonitorInfo& info = result[i];
        info.index = static_cast<uint32_t>(i);
        info.dpi_scale = scale_;
        info.work_area = info.bounds;
        if (first + 3U < areas.size()) {
            const auto x0 = std::max<long>(info.bounds.position.x, static_cast<long>(areas[first]));
            const auto y0 = std::max<long>(info.bounds.position.y, static_cast<long>(areas[first + 1U]));
            const auto x1 = std::min<long>(info.bounds.position.x + static_cast<long>(info.bounds.size.width),
                                           static_cast<long>(areas[first] + areas[first + 2U]));
            const auto y1 = std::min<long>(info.bounds.position.y + static_cast<long>(info.bounds.size.height),
                                           static_cast<long>(areas[first + 1U] + areas[first + 3U]));
            if (x1 > x0 && y1 > y0) {
                info.work_area = {{static_cast<int32_t>(x0), static_cast<int32_t>(y0)},
                                  {static_cast<uint32_t>(x1 - x0), static_cast<uint32_t>(y1 - y0)}};
            }
        }
    }
    return result;
}

}  // namespace vne::xwin
