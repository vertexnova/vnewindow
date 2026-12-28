---
name: vne-xwin-platforms
description: >
  Conventions for vnewindow platform backends (Win32, Cocoa, X11, Wayland,
  UIKit, Android, WASM, null), native handles, and thread rules. Use this skill
  when editing src/vertexnova/xwin/platform/, public window APIs, or
  NativeWindowHandle.
---

# vne::xwin Platform Backends

vnewindow provides native window surfaces (`vne::xwin`) without GLFW. Rendering
is external: the library creates no GL, Metal or Vulkan context and presents
nothing.

## 1. Layout

| Path | Role |
|------|------|
| `include/vertexnova/xwin/` | Public C++ API |
| `src/vertexnova/xwin/` | Shared types, factory, event emitter |
| `src/vertexnova/xwin/common/` | Rules shared by all backends |
| `src/vertexnova/xwin/platform/null/` | Headless backend for tests |
| `.../platform/win32/` | Win32 |
| `.../platform/cocoa/` | macOS AppKit (`.mm`) |
| `.../platform/linux/x11/` | X11 (optional XCB handle bridge) |
| `.../platform/linux/wayland/` | Wayland xdg-shell (optional) |
| `.../platform/uikit/` | iOS / visionOS UIKit (`.mm`) |
| `.../platform/android/` | `ANativeWindow` |
| `.../platform/wasm/` | Emscripten canvas |
| `examples/` | Cross-platform `IExample` programs |

The backend options (`VNE_XWIN_ENABLE_*`) are in `cmake/VneXwinOptions.cmake`. Packages, sources and
flags of each backend are in its section of `cmake/VneXwinBackends.cmake`. Do not enable a backend on the wrong OS.

## 2. Public types

- `Window` and `WindowManager` are concrete, `final`, non-virtual and pimpl.
  Backend classes stay in `src/` and are not installed.
- Construct managers with `WindowFactory`. Tests use `WindowAPI::eNullWindow`.
- `NativeWindowHandle` fields are **non-owning**. Do not `release` or
  `DestroyWindow` through the handle; the window owns the native object.
- Fill only the fields that match `handle.api`. Leave others defaulted.
- After January 2027 avoid breaking the public API: add methods and fields.

## 3. Backend shape

Each backend is two `final` classes, `XxxPlatform : INativePlatform` and
`XxxNativeWindow : INativeWindow`, in `xxx_platform.*` and `xxx_window.*`.

- Rules, state and events live in `WindowController` / `WindowRegistry`. A backend keeps
  no second copy of window state; it reports facts (`controller.notifyResize`,
  `notifyFocus`, `requestClose`, `dispatchKey`, `dispatchMouseMove`, ...).
- Claim a feature in `capabilities()` only if the setter works. The controller never
  calls the setter otherwise.
- Implement a similar thing the same way as the other backends.
- File order: helpers, native event handler, lifecycle, setters, getters.
- A loop that can reach application callbacks or destroy windows must iterate a
  **copy** of the window list: `removeWindow()` destroys the native window at once.
- Report `notifyResize` in window units and real pixels; do not derive one from
  the other when the OS gives both.
- Key, button and modifier mapping goes through `controller.mapKey` and friends.

## 4. Threading and lifecycle

- Calls come from the thread that created the manager (main thread on Apple).
- `destroy()` may be called again; the object stays alive afterwards.
- A user close only calls `requestClose()`. Keep the native window.
- Multi-window is desktop-oriented. UIKit and Android have one window and say so
  through `capabilities().multiple_windows`.

## 5. Events

- All events go through `WindowController` and `event_emitter`; do not add a second path.
- Honor the descriptor flags that disable events or input.

## 6. When adding a backend change

1. Put behavior every platform shares in the controller or registry, not in one backend.
2. Update the null backend and its tests if the contract changes.
3. If only a real window can show the behavior, extend an example under
   `examples/` and the checklist in `examples/README.md`.
4. Do not add GLFW or other windowing libraries.

See [vne-coding-style](../vne-coding-style/SKILL.md) and
[vne-testing](../vne-testing/SKILL.md).
