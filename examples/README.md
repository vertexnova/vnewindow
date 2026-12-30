# VneCrossWindow Examples

Cross-platform example programs for `vne::xwin`. Each example is a single
`example.cpp` file that works unchanged on every supported platform.

For architecture, the event loop contract, and platform notes, see
[docs/vertexnova/xwin/xwin.md](../docs/vertexnova/xwin/xwin.md).

## How it works

`vne_add_example()` (defined in `cmake/VneAddExample.cmake`) adds the platform
entry point for the target platform:

<!-- markdownlint-disable MD060 -->
| Platform | Entry point added |
|----------|----------------------|
| macOS | `common/platform/desktop/main.cpp` (Cocoa backend) |
| iOS | `common/platform/uikit/main.mm` + `app_delegate.mm` + `scene_delegate.mm` (UIKit + CADisplayLink) |
| visionOS | Same `common/platform/uikit/` sources; only `Info.plist.in` differs (`uikit/ios/`, `uikit/visionos/`) |
| Linux | `common/platform/desktop/main.cpp` (X11 or Wayland) |
| Windows | `common/platform/desktop/main.cpp` (Win32) |
| Web | `common/platform/web/main.cpp` (driven by the browser) |

The shared `ExampleRunner` (`common/example_runner.h`) manages window creation,
the event loop, and lifecycle. Example source files only implement `IExample`
(`common/example.h`):

```cpp
namespace {

class MyExample final : public vne::xwin::examples::IExample {
   public:
    vne::xwin::examples::ExampleConfig configure() override {
        return {.title = "My Window", .width = 800U, .height = 600U};
    }
    bool onInit(vne::xwin::Window& window, vne::xwin::WindowManager& manager) override {
        return true;  // false stops the example
    }
    bool onFrame(float dt_seconds) override { return true; /* false closes it */ }
};

}  // namespace

std::unique_ptr<vne::xwin::examples::IExample> createExample() {
    return std::make_unique<MyExample>();
}
```

### Shared code in `common/`

| File | Role |
|------|------|
| `example.h` | `IExample` lifecycle and `ExampleConfig` |
| `example_runner.h` | Opens the main window, pumps events, calls the example each frame |
| `clear_pass.h` | Clears a window's framebuffer and presents it, for examples that draw nothing |
| `window_controls.h` | Keys that drive every window-state setter (03, 10) |
| `describe.h` | Readable text for modes, sizes, capabilities, monitors, keys |
| `perf_stats.h` | Frame-time statistics logged once a second |
| `gl/gl_context.h` | `IGlContext` interface and `createGlContext()`, which picks the backend from the window's `WindowAPI` |
| `gl/egl/`, `gl/cocoa/`, `gl/uikit/`, `gl/web/` | One OpenGL context backend each; only the target platform's is compiled |
| `gl/cube_view.h`, `gl/cube_renderer.h`, `gl/cube_animation.h` | The cube that examples 10 to 16 draw |

## Building

```bash
# Linux, macOS, Windows: a top-level build includes the examples
cmake -B build/shared -DCMAKE_BUILD_TYPE=Debug && cmake --build build/shared

# iOS simulator (UIKit window via Xcode)
scripts/build_ios.sh -t Debug -simulator -xcode

# visionOS simulator (UIKit window via Xcode)
scripts/build_visionos.sh -t Debug -simulator --with-examples -xcode

# Linux with the Wayland backend
cmake -B build/shared -DVNE_XWIN_ENABLE_WAYLAND=ON && cmake --build build/shared

# Web (Emscripten), served on http://localhost:8080
scripts/build_wasm.sh --serve

# Without the tests
cmake -B build/shared -DVNE_XWIN_DEV=OFF -DVNE_XWIN_TESTS=OFF -DVNE_XWIN_EXAMPLES=ON
cmake --build build/shared
```

Executables land in `build/<lib_type>/bin/examples/`.

## Available Examples

**Window features** (01-09)

| Example | Description |
|---------|-------------|
| `example_01_hello_xwin` | Open a native window; log build and version info. |
| `example_02_xwin_events` | Log key, mouse, touch, window and lifecycle events from `vne::events`. |
| `example_03_window_state` | Drive every window-state setter; log the events each one emits. |
| `example_04_multi_window` | Open, focus and close windows; route events by window id. |
| `example_05_monitors` | List displays; go fullscreen or borderless on each. |
| `example_06_clipboard` | Copy and paste text between the window and other applications. |
| `example_07_native_handle` | Inspect `NativeWindowHandle`, DPI, framebuffer size and capabilities. |
| `example_08_window_icon` | Change the window icon; the title names its color, and on Linux and the web the window takes it too. |
| `example_09_window_options` | Open windows with one start option each: undecorated, fixed size, limits, maximized, on top, unfocused. |

**Rendering with OpenGL** (10-15)

| Example | Description |
|---------|-------------|
| `example_10_gl_cube` | A renderer on top of xwin: spinning cube, input, resize, vsync. |
| `example_11_gl_multi_viewport` | Perspective, from-above, front and side views of one scene in one window. |
| `example_12_gl_multi_window` | One GL context per window; close windows while others render. |
| `example_13_gl_transparent` | A transparent window with the cube over the desktop. |
| `example_14_gl_render_thread` | Window and events on the main thread, rendering on another; in a browser a Web Worker that owns the canvas. |
| `example_15_gl_resize_canvas` | The window width animates from 10 pixels to full and back while the cube renders, like webgpu-samples/resizeCanvas. Not built for mobile. |
| `example_16_gl_mouse_look` | The mouse turns the view with `WindowCursor::eDisabled`; the position counts past the window edges. Not built for mobile. |

`10` to `16` need OpenGL: EGL with OpenGL 3.3 core on X11 and Wayland, OpenGL 3.2 core on macOS,
WebGL2 on the web, and OpenGL ES 3 on iOS. On iOS the examples draw into a GLES overlay so the
window library still exposes `CAMetalLayer` for Metal hosts. iOS has one window and no desktop
transparency, so `12` keeps a single window and `13` draws opaque. `15` and `16` are not built for mobile.
`10`, `11`, `14` and `15` log a `[perf]` line once a second: frame rate, average and worst frame
time, and how it splits between drawing and presenting. visionOS has no OpenGL ES, so `10` to `16`
are not built there.

Notes for renderers, with the code that handles them:

- `common/gl/egl/wayland_frame_pacer.h` limits the vsync wait on Wayland, so a hidden window does not stop the event loop.
- `common/gl/egl/x11_egl_surface.cpp` finds an EGL config with alpha for a transparent X11 window.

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
| `08` | `I` | The title says orange, green, blue (on Linux the window turns that color too); the title bar or taskbar shows a disc of that color (not on macOS, Wayland or GNOME) |
| `09` | `1` to `6`; `C` or the title bar closes a window | Each window behaves as its title says. Known issue: on GNOME with X11, `4` opens at normal size |
| `10` | Drag, scroll, resize, `V`, the `03` keys | White frame stays on the window edge; cross stays under the pointer; `V` changes the frame time |
| `11` | Move over each view, scroll, drag the top-left one, `1`..`4`, `0`, resize | Views keep their places and aspect; the frame and cross follow the pointer |
| `12` | `N` twice; `C` on a child; minimize one | Others keep rendering |
| `13` | `Up`, `Down` | Desktop visible through the background |
| `14` | Drag, resize; `S`, then click and resize; close while slow | White frame stays on the window edge; clicks are logged at once and the event loop gap stays short; clean exit |
| `15` | Watch; `Space` pauses | White frame stays on the window edge at every width; `[perf]` counts a size change per frame |
| `16` | Click, turn many times in one direction, scroll; `C`; click, then switch to another window | The view never stops at an edge and does not jump; the pointer returns to where it was, and is free in the other window |

**Web:** run `./scripts/build_wasm.sh --serve` and open an example's `.html`. Multiple windows appear
as panels inside the page desktop (`#vne-desktop`); click a panel before typing. Panels are tiled
until the program moves or resizes a window; from then on each keeps the place and size it is given.
The server sends the cross-origin isolation headers that threads need, so `14` only runs when served
this way or by a server that does the same.

**iOS, visionOS:** rotate, background and return, touch with two fingers.

### Icon in the GNOME dock

GNOME ignores icons that a window sets. It takes the dock icon from an installed `.desktop` file
whose name and `StartupWMClass` match the window, on X11 and Wayland alike:

```bash
examples/08_window_icon/install_desktop_entry.sh <path-to>/example_08_window_icon
examples/08_window_icon/install_desktop_entry.sh --remove
```

## Adding a New Example

1. Create `examples/16_my_example/example.cpp` implementing `IExample`.
2. Add to `examples/16_my_example/CMakeLists.txt`:

   ```cmake
   vne_add_example(example_16_my_example SOURCES example.cpp)
   ```

3. Add `add_subdirectory(16_my_example)` to `examples/CMakeLists.txt`.

No platform-specific code needed in `example.cpp`.
