# Window System

## Overview

VneCrossWindow (`vne::xwin`) creates native windows on desktop, mobile and the web, manages their lifetime and handles
their events. It gives the renderer the native handle and framebuffer size of each window. From these, the renderer
creates its Vulkan, Metal, DirectX, WebGPU or OpenGL surface and controls the graphics context, swapchain, vsync and
presentation.

![System Context](diagrams/context.svg)

**Figure 1: Context diagram**

| Element | Description |
|---------|-------------|
| C++ Application | Creates a manager with `WindowFactory`, opens windows, drains `vne::events` and polls `Input` |
| VneCrossWindow (`vne::xwin`) | `WindowFactory`, `WindowManager` and `Window` over one backend |
| Platform backends | Win32, Cocoa, X11, Wayland, UIKit, Android, Web, Null |
| VneEvents (`vne::events`) | Typed event queue and `Input` polling; xwin fills them, the application drains them |

## Architecture

`WindowManager` and `Window` are the concrete public classes. The rules that every platform shares are written once, and
a backend only makes the operating-system calls.

![Components](diagrams/components.svg)

**Figure 2: Main components**

| Layer | Types | Responsibility |
|-------|-------|----------------|
| Public API | `WindowFactory`, `WindowManager`, `Window` | Pick a backend, open and find windows, query and change them |
| Shared rules | `WindowRegistry`, `WindowController`, `EventEmitter` | Window list and focus, window state, one event per real change |
| Backends | `INativePlatform`, `INativeWindow` | Calls to one window system; hold no copy of window state |

![Class diagram](diagrams/class_diagram.svg)

**Figure 3: Classes**

![Backend classes](diagrams/backend_classes.svg)

**Figure 4: One platform and window pair per backend**

To add a backend, follow the [platform backend conventions](../../../skills/vne-xwin-platforms/SKILL.md).

## Event loop

The backend turns operating-system messages into `vne::events`. The application dispatches the queue and advances
`Input` once per frame; the [Quick Start](../../../README.md#quick-start) shows the code.

![Event Loop](diagrams/event_loop.svg)

**Figure 5: One frame of the event loop**

## Behavior

| Topic | Rule |
|-------|------|
| Backend choice | The platform's backend by default. On Linux, a build with only X11 or only Wayland uses that one; a build with both uses Wayland if `WAYLAND_DISPLAY` is set, otherwise X11. There is no fallback: creation returns `nullptr` and `WindowFactory::getLastError()` gives the reason |
| Closing | When the user closes a window, `isOpen()` becomes false and the window is hidden if the backend has the `hide` capability; otherwise it stays on screen. The native handle stays valid so that the renderer can shut down first. `close()`, `removeWindow()` and `shutdown()` destroy the native window |
| Threads | Call from the thread that created the manager; on Apple platforms, the main thread. `isOpen()`, `getId()`, `getNativeHandle()` and the size and DPI getters may also be read from a render thread |
| Units | Window size and mouse position share one unit: points on macOS, iOS, Wayland and the web, pixels elsewhere. Framebuffer size is always in pixels; use it for swapchains and viewports |
| Setters | Requests to the window system. The getters change when `processEvents()` receives the answer |
| Several windows | Every event has a `windowId()`, and `findWindow()` resolves it |
| Live resize | On macOS and Win32 the system runs its own loop during an edge drag. `WindowDescriptor::on_live_resize` lets the application draw meanwhile; it must not call `processEvents()` |
| Frame rate | `TimeStep` is an optional frame limiter and delta-time clock |

## Events and input

| Group | Events |
|-------|--------|
| Keyboard and text | `eKeyPressed`, `eKeyRepeat`, `eKeyReleased`, `eTextInput` (UTF-8) |
| Mouse | `eMouseButtonPressed`, `eMouseButtonReleased`, `eMouseMoved`, `eMouseScrolled` |
| Touch | `eTouchPress`, `eTouchMove`, `eTouchRelease` |
| Window | `eWindowResize`, `eWindowMove`, `eWindowFocus`, `eWindowMinimize`, `eWindowRestore`, `eWindowDpiChanged`, `eWindowSafeAreaChanged`, `eWindowClose` |
| Application | `eApplicationPause`, `eApplicationResume`, `eApplicationLowMemory`; these belong to no window |

- Held keys and buttons are released when a window loses focus.
- Opening a window sends no resize or move event, and `close()` called by the application sends no `eWindowClose`.
- `WindowCursor::eDisabled` is for mouse-look. The pointer is hidden and held while the window has the keyboard, and the
  position in `eMouseMoved` keeps counting past the window edges. Use the difference between two positions, and start
  over when the cursor mode or the focus changes. On Wayland this needs the pointer-constraints and relative-pointer
  protocols; without them the cursor is only hidden.
- `WindowDescriptor::enable_events` and `enable_input` turn queued events and `Input` polling off for one window.
- `WindowDescriptor::input_mapping` overrides the native key, button and modifier translation, except on the web and
  Android.

## Native handles

`Window::getNativeHandle()` returns borrowed pointers that are valid until the native window is destroyed. Only the
fields of `api` are set:

| `api` | Fields |
|-------|--------|
| `eWin32Window` | `hwnd` |
| `eCocoaWindow` | `ns_window`, `ns_view` |
| `eX11Window` | `x11_display`, `x11_window_id`, `xcb_window_id`; `xcb_connection` when built with XCB |
| `eWaylandWindow` | `wl_display`, `wl_surface` |
| `eIosUikitWindow` | `ui_window`, `ui_view`, `ca_layer` (a `CAMetalLayer`) |
| `eAndroidSurfaceWindow` | `a_native_window` |
| `eWebWindow` | `canvas_id`, a CSS selector such as `#canvas` |
| `eNullWindow` | None |

## Platforms and capabilities

`WindowManager::getCapabilities()` reports what the running backend can do. A call for a feature that is `no` does
nothing.

| Capability | Win32 | Cocoa | X11 | Wayland | Web | UIKit | Android | Null |
|------------|-------|-------|-----|---------|-----|-------|---------|------|
| multiple_windows | yes | yes | yes | yes | with shell | no | no | yes |
| monitors | yes | yes | yes | yes | yes | not visionOS | no | no |
| position | yes | yes | yes | no | with shell | no | no | yes |
| resize | yes | yes | yes | yes | yes | no | no | yes |
| resizable | yes | yes | yes | yes | no | no | no | yes |
| decorations | yes | yes | yes | no | no | no | no | yes |
| hide | yes | yes | yes | no | no | no | no | yes |
| minimize, maximize | yes | yes | yes | yes | no | no | no | yes |
| fullscreen | yes | yes | yes | yes | yes | no | no | yes |
| always_on_top | yes | yes | yes | no | no | no | no | yes |
| transparency | yes | yes | with a compositor | yes | yes | no | no | yes |
| cursor | yes | yes | yes | with a cursor theme | yes | no | no | yes |
| icon | yes | no | yes | no | no | no | no | yes |
| clipboard | yes | yes | yes | no | yes | no | no | yes |
| text_input | yes | yes | yes | yes | no | no | no | no |

### Platform notes

| Platform | Notes |
|----------|-------|
| Linux | Wayland is opt-in (`VNE_XWIN_ENABLE_WAYLAND`). A Wayland renderer must limit its vsync wait, which blocks while the window is hidden |
| Web | Built with `-pthread`, so the server must send the cross-origin isolation headers (COOP and COEP). Several windows need a page shell (`window.VneShell`). An application that moves its canvas to a worker calls `host::markCanvasControlTransferred()` (`window_host.h`) first |
| iOS, visionOS | One window. `platform_data` takes an optional `UIWindowScene*`. Mouse and trackpad need `UIApplicationSupportsIndirectInputEvents` in `Info.plist` |
| Android | The host activity owns the event loop. `platform_data` takes the `ANativeWindow*`, and the host forwards its callbacks through the `host::notify...()` functions of `window_host.h` and `WindowManager::notifyApplicationLifecycle()` |

## Build configuration

`vne::xwin` links `vne::common`, `vne::logging` and `vne::events` publicly. The Null backend and those of the target
platform are compiled in; on Linux, one whose development packages are missing is left out with a CMake message. All
options are listed in [README.md](../../../README.md#cmake-options).

## Migrating from 1.13 and earlier

| Before | Now |
|--------|-----|
| `IWindow`, `IWindowManager` | `Window`, `WindowManager` |
| `manager->initialize()`, `IWindow::create()` and `initialize()` | The factory returns a ready manager; `manager->openWindow()` |
| `swapBuffers()`, `setVSync()`, `GraphicsBackend` | Removed: the renderer's job |
| `desc.state`, `desc.visibility`, `desc.transparency` | `desc.mode`, `desc.visible`, `desc.transparent` |
| `supportsMultipleWindows()`, `isFeatureSupported()` | `getCapabilities()` |
| `getBestWindowAPIForPlatform()`, `getSupportedWindowAPIs()`, `isWindowAPISupported()` | `getDefaultWindowAPI()`, `getAvailableWindowAPIs()` |
| `setMonitor()`, `getMonitorCount()`, `getMonitorInfo()` | `setWindowMode(mode, monitor)`, `getMonitors()` |
| `window->setClipboardText()` | `manager->setClipboardText()` |
| `AndroidWindow::inject...()` | `host::notify...()` in `window_host.h` |
| `wasm_canvas_transfer.h` | `window_host.h`; the functions are in `vne::xwin::host` |
| `packWin32NativeKey()` and the other packing helpers | Internal. The layouts are listed at `WindowInputMapping` |

## Related documentation

- [Examples guide](../../../examples/README.md)
- [Event System](../../../deps/internal/vneevents/docs/events/events.md)
- [Input System](../../../deps/internal/vneevents/docs/input/input.md)
- [Diagram sources](diagrams/README.md)
