# VneWindow Examples

Cross-platform example programs for `vne::xwin`. Each example is a single
`example.cpp` file that works unchanged on every supported platform.

For architecture, the event loop contract, and platform notes, see
[docs/vertexnova/xwin/xwin.md](../docs/vertexnova/xwin/xwin.md).

## How it works

`vne_add_example()` (defined in `cmake/VneAddExample.cmake`) injects the
correct platform entry point automatically:

<!-- markdownlint-disable MD060 -->
| Platform | Entry point injected |
|----------|----------------------|
| macOS | `common/platform/desktop/main.cpp` (Cocoa backend) |
| iOS | `common/platform/ios/main.mm` + `app_delegate.mm` (UIKit + CADisplayLink) |
| visionOS | `common/platform/visionos/main.mm` + `app_delegate.mm` + `scene_delegate.mm` (UIKit) |
| Linux | `common/platform/desktop/main.cpp` (X11 or Wayland) |
| Windows | `common/platform/desktop/main.cpp` (Win32) |
| Web | `common/platform/wasm/main.cpp` (driven by the browser) |

The shared `ExampleRunner` (`common/example_runner.h`) manages window creation,
the event loop, and lifecycle. Example source files only implement `ExampleBase`:

```cpp
class MyExample : public vne::xwin::examples::ExampleBase {
    ExampleConfig configure() override { return {"My Window", 800, 600}; }
    bool onInit(Window& w, WindowManager& mgr) override { return true; /* false = abort */ }
    bool onFrame(float dt) override { return true; /* false = close */ }
};

std::unique_ptr<ExampleBase> createExample() {
    return std::make_unique<MyExample>();
}
```

## Building

```bash
# macOS (Cocoa window)
cmake -B build/shared -DVNE_XWIN_EXAMPLES=ON && cmake --build build/shared

# iOS simulator (UIKit window via Xcode)
scripts/build_ios.sh -t Debug -simulator --with-examples -xcode

# visionOS simulator (UIKit window via Xcode)
scripts/build_visionos.sh -t Debug -simulator --with-examples -xcode

# Linux (X11 / Wayland)
cmake -B build/shared -DVNE_XWIN_EXAMPLES=ON && cmake --build build/shared

# Dev mode (tests + examples)
cmake -B build/shared -DVNE_XWIN_DEV=ON && cmake --build build/shared
```

Executables land in `build/<lib_type>/bin/examples/`.

## Available Examples

**Window features** (01-07, 12-14)

| Example | Description |
|---------|-------------|
| `example_01_hello_xwin` | Open a native window; log build and version info. |
| `example_02_xwin_events` | Log key, mouse, touch, window and lifecycle events from `vne::events`. |
| `example_03_window_state` | Drive every window-state setter; log the events each one emits. |
| `example_04_multi_window` | Open, focus and close windows; route events by window id. |
| `example_05_monitors` | List displays; go fullscreen or borderless on each. |
| `example_06_clipboard` | Copy and paste text between the window and other applications. |
| `example_07_native_handle` | Inspect `NativeWindowHandle`, DPI, framebuffer size and capabilities. |
| `example_12_window_icon` | Change the window icon; the title names its color, and on Linux and the web the window takes it too. |
| `example_13_window_resize` | Resize, maximize, fullscreen, minimize, hide and more, checked without a user: logs PASS, FAIL or SKIP. Not built for mobile. |
| `example_14_window_options` | Open windows with one start option each: undecorated, fixed size, limits, maximized, on top, unfocused. |

**Rendering with OpenGL** (08-11, 15)

| Example | Description |
|---------|-------------|
| `example_08_gl_cube` | A renderer on top of xwin: spinning cube, input, resize, vsync. |
| `example_09_gl_multi_viewport` | Perspective, from-above, front and side views of one scene in one window. |
| `example_10_gl_multi_window` | One GL context per window; close windows while others render. |
| `example_11_gl_transparent` | A transparent window with the cube over the desktop. |
| `example_15_gl_render_thread` | Window and events on the main thread, rendering on another; in a browser a Web Worker that owns the canvas. |

`08` to `11` and `15` need OpenGL: EGL with OpenGL 3.3 core on X11 and Wayland, WebGL2 on the web.
They are not built for other platforms yet. `08` and `09` log a `[perf]` line once a second: frame
rate, average and worst frame time, and how it splits between drawing and presenting.

<!-- markdownlint-enable MD060 -->

## Manual test checklist

Run these on each desktop platform. A key that needs a missing capability does nothing;
`example_03` prints the capabilities at start. `ESC` quits every example, and every example must
exit cleanly. CI does not build the examples, so build and run them before a pull request that
touches them.

| Example | Do | Expect |
|---------|----|--------|
| `01` | Start, then close with the title-bar button | Version info logged; clean exit |
| `02` | Type, click, drag, scroll, resize, change focus | One event per action; scroll up is positive y; no stuck keys after switching away |
| `03` | `F` `B` `W` `M` `N` `R` `H` | Each mode is entered and left; size and position come back after `W`; `H` returns after 2 seconds |
| `03` | `A` `Z` `C` `T` `L`, arrows, `+` `-`, `S` | On top, resizable, cursor, title, limits, move and resize work; `S` matches what you see |
| `04` | `N` twice; click each; `F`; `C` on a child; close the main window | Events carry the right window id; only the focused child closes; closing main ends the app |
| `05` | `L`, `1`..`9`, `B`, `W` | Each monitor listed; window covers the chosen one and returns |
| `06` | `C`, paste in a text editor; copy there, `V` (in a browser `Ctrl+V` or `Cmd+V`) | Text crosses applications and browser windows (not on Wayland); the window title shows it |
| `07` | Resize, move to another display, `H` | Framebuffer size and scale match the display |
| `08` | Drag, scroll, resize, `V`, the `03` keys | White frame stays on the window edge; cross stays under the pointer; `V` changes the frame time |
| `09` | Move over each view, scroll, drag the top-left one, `1`..`4`, `0`, resize | Views keep their places and aspect; the frame and cross follow the pointer |
| `10` | `N` twice; `C` on a child; minimize one | Others keep rendering |
| `11` | `Up`, `Down` | Desktop visible through the background |
| `12` | `I` | The title says orange, green, blue (on Linux the window turns that color too); the title bar or taskbar shows a disc of that color (not on macOS, Wayland or GNOME) |
| `13` | Copy a word first, start, do not touch anything | The last line reports 0 failed; minimize is skipped on Wayland, fullscreen in a browser |
| `14` | `1` to `6`; `C` or the title bar closes a window | Each window behaves as its title says. Known issue: on GNOME with X11, `4` opens at normal size |
| `15` | Drag, resize; `S`, then click and resize; close while slow | White frame stays on the window edge; clicks are logged at once and the event loop gap stays short; clean exit |

**Web:** run `./scripts/build_wasm.sh --serve` and open an example's `.html`. Multiple windows appear
as panels inside the page desktop (`#vne-desktop`); click a panel before typing. Panels are tiled
until the program moves or resizes a window; from then on each keeps the place and size it is given.
The server sends the cross-origin isolation headers that threads need, so `15` only runs when served
this way or by a server that does the same.

**iOS, visionOS:** rotate, background and return, touch with two fingers.

### Icon in the GNOME dock

GNOME ignores icons that a window sets. It takes the dock icon from an installed `.desktop` file
whose name and `StartupWMClass` match the window, on X11 and Wayland alike:

```bash
examples/12_window_icon/install_desktop_entry.sh <path-to>/example_12_window_icon
examples/12_window_icon/install_desktop_entry.sh --remove
```

## Adding a New Example

1. Create `examples/16_my_example/example.cpp` implementing `ExampleBase`.
2. Add to `examples/16_my_example/CMakeLists.txt`:

   ```cmake
   vne_add_example(example_16_my_example SOURCES example.cpp)
   ```

3. Add `add_subdirectory(16_my_example)` to `examples/CMakeLists.txt`.

No platform-specific code needed in `example.cpp`.
