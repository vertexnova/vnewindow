# Window System

## Overview

VneCrossWindow (`vne::xwin`) provides cross-platform **native window surfaces** for the VertexNova ecosystem without GLFW. It owns window lifecycle, platform event pumping, and native handles for an external renderer (Vulkan, Metal, DirectX, WebGPU, OpenGL). xwin creates no graphics context and presents nothing: swapping, vsync and swapchains belong to the renderer.

![System Context](diagrams/context.svg)

**Figure 1: Context Diagram**

| Element | Description |
|---------|-------------|
| C++ Application | Creates a ready manager via `WindowFactory`, opens windows, drains `vne::events` / polls `Input` |
| VneCrossWindow (`vne::xwin`) | Factory, `WindowManager` and `Window` over OS backends |
| Platform backends | Win32, Cocoa, X11, Wayland, UIKit, Android, WASM, Null |
| VneEvents (`vne::events` / `Input`) | Typed event queue and input polling; xwin emits, the app drains |

## Architecture

xwin is built by composition. The public classes are concrete and `final`; the rules every platform
shares are written once; each backend only makes operating-system calls.

```mermaid
flowchart TD
    F[WindowFactory] --> M[WindowManager]
    M -->|owns| W[Window]
    M --> MC[WindowRegistry<br/>list, primary, focus, pump]
    W --> WC[WindowController<br/>state, rules, events]
    MC --> P[INativePlatform<br/>X11Platform, ...]
    WC --> N[INativeWindow<br/>X11NativeWindow, ...]
    P --> OS[Window system]
    N --> OS
```

| Layer | Types | Where |
|-------|-------|-------|
| Public | `WindowFactory`, `WindowManager`, `Window`, `WindowDescriptor`, `WindowCapabilities`, `NativeWindowHandle` | `include/vertexnova/xwin/` |
| Shared rules | `WindowRegistry`, `WindowController` (`common/`), `EventEmitter` | `src/vertexnova/xwin/` |
| Backends | `INativePlatform`, `INativeWindow` | `src/vertexnova/xwin/platform/` |

A backend reports what the window system did (`notifyResize`, `notifyFocus`, `requestClose`,
`dispatchKey`, ...) and keeps no copy of window state. `WindowController` drops duplicates, updates the getters and
emits one event per real change.

## Using the library

### Lifetime

- `WindowFactory::createWindowManager()` returns a manager that is ready to use, or `nullptr` with
  the reason in `WindowFactory::getLastError()`. There is no `initialize()` and no silent switch to
  the Null backend or from Wayland to X11; choosing another API is up to the application.
- When the user closes a window, one `eWindowClose` event is queued, `isOpen()` becomes false and the
  window is hidden. The native handle stays valid so that the renderer can be shut down first;
  `close()`, `removeWindow()` and `shutdown()` destroy it. Wayland cannot hide a window that a
  renderer is presenting to, so there it stays visible until destroyed.
- A `Window` that outlives its manager is closed and safe to call, but does nothing.

### Threads

Call from the thread that created the manager (the main thread on Apple platforms); debug builds
check this. `isOpen()`, the size and framebuffer getters, `getDpiScale()`, `getId()` and
`getNativeHandle()` may also be read from a render thread.

### Units

| Value | Unit |
|-------|------|
| Window size, mouse position | The same unit: logical points on macOS, iOS, Wayland and the web; pixels on Win32, X11 and Android |
| Framebuffer size | Real pixels. Size swapchains and viewports from it, never from `width * scale` |
| Window position | Top-left of the frame, y down |
| Scroll | Wheel notches: positive y is wheel up, positive x is wheel left |

### Minimal loop

```cpp
#include <vertexnova/xwin/window_factory.h>
#include <vertexnova/events/events.h>

int main() {
    auto manager = vne::xwin::WindowFactory::createWindowManager();
    if (!manager) {
        return 1;  // WindowFactory::getLastError() says why
    }
    auto window = manager->openWindow("Hello xwin", 800, 600);
    if (!window) {
        return 1;
    }

    while (window->isOpen()) {
        manager->processEvents();                               // OS -> event queue
        vne::events::EventManager::instance().processEvents();  // event queue -> listeners
        // render using window->getNativeHandle() and window->getFramebufferSize()
        vne::events::Input::nextFrame();
    }

    // shut the renderer down here, while the native handle is still valid
    manager->shutdown();
    return 0;
}
```

xwin only fills the event queue. The application dispatches it and advances `Input`; forgetting
either is the usual cause of "events never fire" or stuck keys.

![Event Loop](diagrams/event_loop.svg)

With X11 headers in the same file, `using namespace vne::xwin;` makes `Window` ambiguous with
Xlib's `::Window`. Write `vne::xwin::Window` there.

### Multiple windows

Ask `manager->getCapabilities().multiple_windows` before offering them, and route events with
`manager->findWindow(event.windowId())`.

### Mobile hosts

- **Android:** open the window with `WindowDescriptor::platform_data` set to the `ANativeWindow*`,
  then forward input, resize, focus, density and safe-area callbacks through
  `vertexnova/xwin/android/android_bridge.h`. `Window::resize()` does nothing there; report the system's
  size with `android_bridge::injectResize()`. Lifecycle goes through
  `WindowManager::notifyApplicationLifecycle()`.
- **iOS / visionOS:** pass the `UIWindowScene*` as `platform_data`. The library watches application
  lifecycle itself.

## Platforms and capabilities

`WindowManager::getCapabilities()` reports what the running backend can do. A call for a feature
that is `no` does nothing.

| Capability | Win32 | Cocoa | X11 | Wayland | Web | UIKit | Android | Null |
|------------|-------|-------|-----|---------|-----|-------|---------|------|
| multiple_windows | yes | yes | yes | yes | with shell | no | no | yes |
| monitors | yes | yes | yes | yes | yes | not visionOS | no | no |
| position | yes | yes | yes | no | with shell | no | no | yes |
| resize | yes | yes | yes | yes | yes | no | no | yes |
| resizable | yes | yes | yes | yes | no | no | no | yes |
| decorations, hide | yes | yes | yes | no | no | no | no | yes |
| minimize, maximize | yes | yes | yes | yes | no | no | no | yes |
| fullscreen | yes | yes | yes | yes | yes | no | no | yes |
| always_on_top | yes | yes | yes | no | no | no | no | yes |
| transparency | yes | yes | with a compositor | yes | yes | no | no | yes |
| cursor | yes | yes | yes | with a cursor theme | yes | no | no | yes |
| icon | yes | no | yes | no | no | no | no | yes |
| clipboard | yes | yes | yes | no | no | no | no | yes |
| text_input | yes | yes | yes | yes | no | no | no | no |

Known gaps: Wayland has no key repeat, window decorations or clipboard; the web and UIKit backends
deliver no text input (Android hosts inject it).

`createWindowManager()` picks Web, Win32, Android, UIKit or Cocoa by platform. On Linux it picks
Wayland when that backend is built and `WAYLAND_DISPLAY` is set, otherwise X11. Wayland is opt-in
(`VNE_XWIN_ENABLE_WAYLAND`); CMake toggles live in `src/vertexnova/xwin/CMakeLists.txt`.

### Renderer notes

- While a window is being resized, presenting can stall because the driver reallocates its buffers.
  On an NVIDIA GB10 (driver 580, GNOME on X11) frames averaged about 24 ms with spikes over 100 ms,
  against 16.7 ms at rest, the same in a bare Xlib and EGL program. `example_08_gl_cube` logs it.
- On X11 the window takes part in `_NET_WM_SYNC_REQUEST` (needs `libXext`): the compositor waits for
  the frame of each new size during an edge drag. The library answers on the `processEvents()` after
  the one that delivered the resize, so render once per pump.
- A renderer that waits for vsync on Wayland blocks while its window is hidden or minimized, because
  no frame callback arrives. Limit the wait, as `examples/common/gl/egl_context.cpp` does.
- A transparent X11 window uses a 32-bit visual. With EGL, NVIDIA may offer no config with alpha for
  that visual's id; a config of another visual with the same layout works (same file).

## Migrating from 1.x

| Before | Now |
|--------|-----|
| `IWindow`, `IWindowManager` | `Window`, `WindowManager` |
| `manager->initialize()` | Removed: the factory returns a ready manager |
| `IWindow::create()`, `IWindow::initialize()` | `manager->openWindow()` |
| `getWidth()`, `getHeight()` return `int` | `uint32_t` |
| `swapBuffers()`, `setVSync()` | The renderer's job |
| `GraphicsBackend`, `desc.graphics_backend`, `desc.vsync_enabled` | Removed |
| `desc.state`, `desc.visibility` | `desc.mode`, `desc.visible` |
| `desc.transparency` | `desc.transparent` |
| `desc.platform_data_size` | Removed |
| `supportsMultipleWindows()`, `isFeatureSupported()` | `getCapabilities()` |
| `window->setClipboardText()` | `manager->setClipboardText()` |
| `setMonitor()` | `setWindowMode(mode, monitor)` |
| `getMonitorCount()`, `getMonitorInfo()` | `getMonitors()` |
| `AndroidWindow::inject...()` | `android_bridge::inject...()` |
| `WindowFactory::getBestWindowAPIForPlatform()` | `getDefaultWindowAPI()` |
| `WindowFactory::isWindowAPISupported()`, `getSupportedWindowAPIs()` | `getAvailableWindowAPIs()` |
| Manager clock and `sleep()`, `get/setProperties()` | Removed; `TimeStep` stays |

## Related documentation

- [Examples guide](../../../examples/README.md) - build, run and check by hand
- [Testing strategy](../../TESTING.md)
- [Event System](../../../deps/internal/vneevents/docs/events/events.md)
- [Input System](../../../deps/internal/vneevents/docs/input/input.md)
- Public headers under `include/vertexnova/xwin/`
