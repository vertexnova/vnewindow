<p align="center">
  <img src="icons/vertexnova_logo_medallion_with_text.svg" alt="VertexNova VneCrossWindow" width="320"/>
</p>

<p align="center">
  <strong>Cross-platform native windows, input and monitors in C++20</strong>
</p>

<p align="center">
  <a href="https://github.com/vertexnova/vnewindow/actions/workflows/ci.yml">
    <img src="https://github.com/vertexnova/vnewindow/actions/workflows/ci.yml/badge.svg?branch=main" alt="CI"/>
  </a>
  <a href="https://codecov.io/gh/vertexnova/vnewindow">
    <img src="https://codecov.io/gh/vertexnova/vnewindow/branch/main/graph/badge.svg" alt="Coverage"/>
  </a>
  <img src="https://img.shields.io/badge/C%2B%2B-20-blue.svg" alt="C++ Standard"/>
  <img src="https://img.shields.io/badge/license-Apache%202.0-green.svg" alt="License"/>
</p>

---

# VneCrossWindow

## About

**VneCrossWindow** (repository `vnewindow`, namespace and CMake target `vne::xwin`) is a C++20 windowing library that
creates native windows and handles their events. One API covers Win32, Cocoa, X11, Wayland, UIKit, Android and the web,
plus a Null backend for headless tests.

The library creates no graphics context and presents nothing. A renderer takes the native handle of a window and
creates its own Vulkan, Metal, DirectX, WebGPU or OpenGL surface from it.

## Features

- **Windows** - Size, position, limits, title, cursor and icon; windowed, maximized, fullscreen and borderless modes; always on top, transparent and undecorated windows.
- **Multiple windows** - Every event carries the id of its window, and `WindowManager::findWindow()` resolves it.
- **Input** - Keyboard, mouse, touch and UTF-8 text through [vneevents](https://github.com/vertexnova/vneevents), as queued events and as `vne::events::Input` polling. Held keys are released when a window loses focus.
- **Input mapping** - `WindowInputMapping` overrides the translation of native keys, buttons and modifiers for one window.
- **Monitors and DPI** - Bounds, work area, scale and refresh rate of each display; framebuffer size in real pixels.
- **Clipboard** - UTF-8 text through `WindowManager`.
- **Capabilities** - `WindowManager::getCapabilities()` says what the running backend can do.
- **Native handles** - `NativeWindowHandle` holds what a renderer needs to create a surface.
- **No hidden fallback** - If the chosen window system cannot be used, creation fails with a reason.
- **Frame timing** - `TimeStep` measures frame time and can limit the frame rate.

Which backend supports what is listed in [Platforms and capabilities](docs/vertexnova/xwin/xwin.md#platforms-and-capabilities).

## Installation

### Option 1: Git submodule (recommended)

```bash
git submodule add https://github.com/vertexnova/vnewindow.git deps/vnewindow
git submodule update --init --recursive deps/vnewindow
```

In your `CMakeLists.txt`:

```cmake
set(VNE_XWIN_TESTS OFF CACHE BOOL "" FORCE)      # ON by default, also in a subproject
add_subdirectory(deps/vnewindow)
target_link_libraries(your_target PRIVATE vne::xwin)
```

`vne::common`, `vne::logging` and `vne::events` targets that already exist in the parent project are reused.

The vneevents submodule is a private repository. Cloning recursively, with either option, needs access to it.

### Option 2: FetchContent

```cmake
include(FetchContent)
FetchContent_Declare(
    vnewindow
    GIT_REPOSITORY https://github.com/vertexnova/vnewindow.git
    GIT_TAG main
)
set(VNE_XWIN_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(vnewindow)
target_link_libraries(your_target PRIVATE vne::xwin)
```

### Install tree

```bash
cmake --install build/shared --prefix <dir> --component vnexwin
```

This installs vnexwin with the libraries its headers need (vneevents, vnelogging, vnecommon) and their CMake packages.
The release archives have the same contents. Add `<dir>` to `CMAKE_PREFIX_PATH`:

```cmake
find_package(VneXwin CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE vne::xwin)
```

Use the same compiler and build type as the installed library.

## Building

```bash
git clone --recursive https://github.com/vertexnova/vnewindow.git
cd vnewindow
cmake -B build/shared -DCMAKE_BUILD_TYPE=Debug
cmake --build build/shared
```

A top-level build is a development build (`VNE_XWIN_DEV=ON`) and always includes the tests and examples. For the
library alone:

```bash
cmake -B build/shared -DCMAKE_BUILD_TYPE=Release -DVNE_XWIN_DEV=OFF -DVNE_XWIN_TESTS=OFF -DVNE_XWIN_EXAMPLES=OFF
```

### Build scripts

| Script | Platform |
|--------|----------|
| `build_linux.sh` | Linux, GCC or Clang |
| `build_macos.sh` | macOS, optionally with an Xcode project |
| `build_windows.ps1`, `build_windows.py`, `build_windows.sh` | Windows, MSVC |
| `build_ios.sh`, `build_visionos.sh` | iOS and visionOS, simulator or device |
| `build_wasm.sh` | Web (Emscripten) |

```bash
./scripts/build_linux.sh -t Debug -a test                # configure, build, run the tests
./scripts/build_macos.sh -t Release -l static
./scripts/build_wasm.sh --serve                          # build the web examples and serve them
```

Every option is described in [scripts/README.md](scripts/README.md).

### CMake options

| Option | Default | Description |
|--------|---------|-------------|
| `VNE_XWIN_LIB_TYPE` | `shared` | `shared` or `static`; web builds are always static |
| `VNE_XWIN_DEV` | `ON` at top level, else `OFF` | Development build: forces tests and examples ON |
| `VNE_XWIN_CI` | `OFF` | CI build: turns `VNE_XWIN_DEV` and the examples OFF |
| `VNE_XWIN_TESTS` | `ON` | Build the tests |
| `VNE_XWIN_EXAMPLES` | `OFF` | Build the examples |
| `VNE_XWIN_ENABLE_WAYLAND` | `OFF` | Build the Wayland backend next to X11 |
| `VNE_XWIN_ENABLE_X11` | `ON` | Build the X11 backend |
| `VNE_XWIN_ENABLE_XCB` | `ON` | Also fill the XCB fields of the native handle, if `x11-xcb` is found |
| `VNE_XWIN_ENABLE_WIN32`, `_COCOA`, `_UIKIT`, `_ANDROID`, `_WEB` | `ON` | Build that backend on its own platform; no effect elsewhere |
| `VNE_XWIN_TEST_BROWSER` | empty | Chrome or Chromium executable that runs the web backend tests |
| `ENABLE_DOXYGEN` | `OFF` | Add the `vnexwin_doc_doxygen` target (top-level builds); see [docs/README.md](docs/README.md#api-reference-doxygen) |
| `ENABLE_COVERAGE` | `OFF` | Coverage instrumentation (GCC, Clang) |
| `ENABLE_ASAN` | `OFF` | AddressSanitizer and UBSan (GCC or Clang on Linux and macOS); not with coverage |
| `WARNINGS_AS_ERRORS` | `OFF` | Treat compiler warnings as errors |

The CMake code is split into modules, described in [cmake/README.md](cmake/README.md).

### Library type

vneevents and vnelogging are always built with the same library type as `vne::xwin`. In a shared build the event queue
and `Input` therefore exist once per process.

## Using vnewindow from vnerhi and other VertexNova libraries

A library that embeds vnewindow sets `VNE_XWIN_LIB_TYPE` to its own library type and turns `VNE_XWIN_DEV`,
`VNE_XWIN_CI`, `VNE_XWIN_TESTS` and `VNE_XWIN_EXAMPLES` OFF, as vnerhi does. The API changed after 1.13; the
[migration table](docs/vertexnova/xwin/xwin.md#migrating-from-113-and-earlier) lists the main changes.

## Quick Start

### Open a window

This blocking loop is for desktop platforms:

```cpp
#include <vertexnova/events/events.h>
#include <vertexnova/xwin/window_factory.h>

#include <iostream>

int main() {
    auto manager = vne::xwin::WindowFactory::createWindowManager();
    auto window = manager ? manager->openWindow("Hello xwin", 1280, 720) : nullptr;
    if (!window) {
        std::cerr << vne::xwin::WindowFactory::getLastError() << "\n";
        return 1;
    }

    while (window->isOpen()) {
        manager->processEvents();                               // OS -> event queue
        vne::events::EventManager::instance().processEvents();  // event queue -> listeners
        // update and render here
        vne::events::Input::nextFrame();
    }

    // Shut the renderer down here, while the native handle is still valid.
    manager->shutdown();
    return 0;
}
```

On the web a blocking loop stops the browser from delivering input and showing frames. Let the browser call one frame at
a time instead:

```cpp
#include <vertexnova/events/events.h>
#include <vertexnova/xwin/window_factory.h>

#include <emscripten/emscripten.h>

#include <memory>

std::shared_ptr<vne::xwin::WindowManager> s_manager;
std::shared_ptr<vne::xwin::Window> s_window;

void frame() {
    s_manager->processEvents();
    vne::events::EventManager::instance().processEvents();
    if (!s_window->isOpen()) {
        emscripten_cancel_main_loop();
        s_manager->shutdown();
        return;
    }
    // update and render here
    vne::events::Input::nextFrame();
}

int main() {
    s_manager = vne::xwin::WindowFactory::createWindowManager();
    s_window = s_manager ? s_manager->openWindow("Hello xwin", 1280, 720) : nullptr;
    if (!s_window) {
        return 1;
    }
    emscripten_set_main_loop(frame, 0, 1);  // 0: once per animation frame; 1: main() does not return
    return 0;
}
```

The [web entry point of the examples](examples/common/platform/web/main.cpp) works the same way.

### Receive events

```cpp
class ResizeListener final : public vne::events::EventListener {
   public:
    void onEvent(const vne::events::Event& event) override {
        const auto& resize = static_cast<const vne::events::WindowResizeEvent&>(event);
        std::cout << "window " << event.windowId() << ": " << resize.width() << " x " << resize.height() << "\n";
    }
};

vne::events::EventManager::instance().registerListener(vne::events::EventType::eWindowResize,
                                                       std::make_shared<ResizeListener>());
```

### Create a surface

```cpp
const vne::xwin::NativeWindowHandle handle = window->getNativeHandle();
switch (handle.api) {
    case vne::xwin::WindowAPI::eWin32Window:
        createSurface(handle.hwnd);
        break;
    case vne::xwin::WindowAPI::eX11Window:
        createSurface(handle.x11_display, handle.x11_window_id);
        break;
    case vne::xwin::WindowAPI::eWaylandWindow:
        createSurface(handle.wl_display, handle.wl_surface);
        break;
    default:
        break;  // every backend: see "Native handles" in the guide
}
const vne::xwin::WindowSize pixels = window->getFramebufferSize();  // the swapchain size
```

`createSurface()` stands for the code of your renderer. Lifetime, threads, units and events are described in the
[Window System guide](docs/vertexnova/xwin/xwin.md).

## Examples

| Example | Shows |
|---------|-------|
| [01_hello_xwin](examples/01_hello_xwin/example.cpp) | Opening a window |
| [02_xwin_events](examples/02_xwin_events/example.cpp) | Every event, logged |
| [03_window_state](examples/03_window_state/example.cpp) | Window modes and setters |
| [04_multi_window](examples/04_multi_window/example.cpp) | Several windows |
| [05_monitors](examples/05_monitors/example.cpp) | Displays and fullscreen on each |
| [06_clipboard](examples/06_clipboard/example.cpp) | Copy and paste |
| [07_native_handle](examples/07_native_handle/example.cpp) | Native handle, DPI and capabilities |
| [08_window_icon](examples/08_window_icon/example.cpp) | Window icon |
| [09_window_options](examples/09_window_options/example.cpp) | Creation options |
| [10_gl_cube](examples/10_gl_cube/example.cpp) | An OpenGL renderer on a window |
| [11_gl_multi_viewport](examples/11_gl_multi_viewport/example.cpp) | Four views in one window |
| [12_gl_multi_window](examples/12_gl_multi_window/example.cpp) | One GL context per window |
| [13_gl_transparent](examples/13_gl_transparent/example.cpp) | Transparent window |
| [14_gl_render_thread](examples/14_gl_render_thread/example.cpp) | Rendering on another thread |
| [15_gl_resize_canvas](examples/15_gl_resize_canvas/example.cpp) | Continuous resizing |
| [16_gl_mouse_look](examples/16_gl_mouse_look/example.cpp) | Mouse-look with a disabled cursor |

Building, keys and a manual test checklist are in [examples/README.md](examples/README.md).

## Testing

```bash
cmake -B build/shared -DCMAKE_BUILD_TYPE=Debug -DVNE_XWIN_TESTS=ON
cmake --build build/shared
ctest -C Debug --test-dir build/shared --output-on-failure
ctest -C Debug --test-dir build/shared -LE display    # only tests that need no display
ctest -C Debug --test-dir build/shared -L x11         # one backend: x11, wayland, win32, cocoa, web
```

| Program | Covers |
|---------|--------|
| `vnexwin_tests` | Public API on the Null backend |
| `vnexwin_internal_tests` | Shared window rules against a fake window system |
| `vnexwin_<backend>_tests` | One native backend; skipped when its window system cannot be reached |
| `vnexwin_package_test` | Installs the library and builds a project against it with `find_package(VneXwin)` |

- Set the environment variable `VNE_XWIN_REQUIRE_BACKENDS=x11,wayland` to make an unreachable backend fail instead of skip.
- In a web build the unit tests run under Node.js. `vnexwin_web_tests` needs a browser: configure with `-DVNE_XWIN_TEST_BROWSER=<path to Chrome or Chromium>` on a Linux or macOS host.
- CI builds and tests Linux (GCC, Clang, static, Wayland, ASan with UBSan), macOS, Windows and the web. iOS and Android are only compiled, and the examples are not built.

How to write a test is described in [skills/vne-testing](skills/vne-testing/SKILL.md).

## Documentation

- [Window System guide](docs/vertexnova/xwin/xwin.md) - Design, lifetime, threads, events, capabilities and platform notes.
- [Documentation index](docs/README.md) - Diagrams and Doxygen API documentation.
- [Scripts](scripts/README.md) - Build, format and documentation scripts.
- [CHANGELOG.md](CHANGELOG.md) - Released changes.

## Prebuilt binaries (GitHub Releases)

Each release has archives named `vnexwin-v{VERSION}-{platform}.tar.gz` for `linux-gcc`, `macos` and `windows`. They hold
the shared Release library and the [install tree](#install-tree) described above, without the dependencies.

## Platform support

| Platform | Backend | CI |
|----------|---------|----|
| Windows | Win32 | Built and tested |
| macOS | Cocoa | Built and tested |
| Linux | X11 by default, Wayland with `VNE_XWIN_ENABLE_WAYLAND=ON` | Built and tested |
| Web | Emscripten canvas | Built and tested in headless Chrome |
| iOS | UIKit | Built |
| visionOS | UIKit | Not in CI |
| Android | `ANativeWindow` supplied by the host | Built (arm64-v8a) |

## Requirements

- **CMake** 3.19 or newer and a **C++20** compiler
- **vnecommon**, **vnelogging**, **vneevents** and **vnecmake**, included as submodules
- **Linux, X11:** `libx11-dev`; `libxrandr-dev` for more than one monitor, `libxext-dev` for smooth resizing
- **Linux, Wayland:** `pkg-config libwayland-dev wayland-protocols libwayland-bin libxkbcommon-dev`
- **Tests:** GoogleTest (submodule; a system copy or a download is used if it is missing)
- **OpenGL examples:** glad (submodule), and EGL on Linux
- **Optional:** clang-format 17 for formatting, Doxygen and Graphviz for the API documentation

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md), [CODING_GUIDELINES.md](CODING_GUIDELINES.md) and
[CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md).

## Releases

[release-please](https://github.com/googleapis/release-please) reads the Conventional Commits on `main` and keeps a
release pull request open. Merging it updates [VERSION](VERSION) and [CHANGELOG.md](CHANGELOG.md), tags the release and
publishes the archives. Do not edit those two files by hand. `WindowFactory::getVersion()` returns the version at run time.

## License

Apache License 2.0 - see [LICENSE](LICENSE).

---

<p align="center">
  Part of the <a href="https://github.com/vertexnova">VertexNova</a> project
</p>
