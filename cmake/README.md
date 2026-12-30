# vnewindow CMake modules

These are the project-specific CMake modules for [vnewindow](../README.md). The shared VertexNova modules (`VneUseDep`,
`ProjectWarnings`, `FindCoverage`, ...) come from the [vnecmake](vnecmake/README.md) submodule, in
`cmake/vnecmake/modules/`.

## Include order

The root `CMakeLists.txt` sets up the project and paths, then loads the modules in this order. Each module uses only what
the modules before it set.

```text
project(vnewindow), paths, ProjectSetup (vnecmake), GNUInstallDirs
  -> VneXwinPlatform         VNE_TARGET_PLATFORM
  -> VneXwinOptions          library type, options, presets
  -> VneXwinTargetHelpers    XwinWarnings, XwinBuildSettings, wasm memory model
  -> VneXwinDeps             vnecommon, vnelogging, vneevents
  -> VneXwinInstrumentation  coverage and sanitizers
  -> xwin_config.h
  -> src/                    vnexwin
       -> VneXwinBackends    native backends
  -> tests/                  test programs (VNE_XWIN_TESTS only)
       -> VneXwinTestHelpers
  -> examples/               example programs (VNE_XWIN_EXAMPLES only)
       -> VneAddExample
  -> VneXwinDocs             vnexwin_doc_doxygen
  -> VneXwinInstall          install rules
```

Two positions matter. `VneXwinOptions` comes before the dependencies, because they use the library type. And
`VneXwinInstrumentation` comes after them, so that its flags apply to the code of this project only.

## Modules

| Module | Role |
|--------|------|
| `VneXwinPlatform.cmake` | Sets `VNE_TARGET_PLATFORM` (`Web`, `Windows`, `visionOS`, `iOS`, `macOS`, `Linux`, `Android`) unless a parent project already set it, and defines the matching `VNE_PLATFORM_*` macro. |
| `VneXwinOptions.cmake` | `VNE_XWIN_LIB_TYPE`, every option and the `VNE_XWIN_DEV` / `VNE_XWIN_CI` presets. |
| `VneXwinTargetHelpers.cmake` | The interface targets `XwinWarnings` and `XwinBuildSettings`, and `vne_xwin_align_wasm_memory_model(<target>...)`. |
| `VneXwinDeps.cmake` | Takes each internal dependency from the parent project if it defines the target, otherwise from `deps/internal/`. |
| `VneXwinInstrumentation.cmake` | `ENABLE_COVERAGE` and `ENABLE_ASAN` flags. |
| `VneXwinBackends.cmake` | One section per native backend: platform check, packages, sources, link libraries and flags. Sets the `VNE_XWIN_HAS_*` definitions. |
| `VneXwinTestHelpers.cmake` | Finds GoogleTest and defines `vne_xwin_add_tests(<target> [BACKEND <name>])`. |
| `VneAddExample.cmake` | `vne_add_example(<target> SOURCES ...)`, which adds the entry point of the platform. |
| `VneXwinDocs.cmake` | The `vnexwin_doc_doxygen` target, built from `docs/doxyfile.in`. Top-level only. |
| `VneXwinInstall.cmake` | Installs the library, its public headers and the CMake package `VneXwin` (`VneXwinConfig.cmake.in`) as the component `vnexwin`. A top-level build adds the internal dependencies to it. |

[src/vertexnova/xwin/CMakeLists.txt](../src/vertexnova/xwin/CMakeLists.txt) creates the `vnexwin` target from the shared
sources and then includes `VneXwinBackends`.

## Adding files

- **Shared source or header:** the lists in `src/vertexnova/xwin/CMakeLists.txt`.
- **Backend source:** the section of that backend in `VneXwinBackends.cmake`. Its private headers go in the list in
  `src/vertexnova/xwin/CMakeLists.txt`, so that IDEs show them on every platform.
- **New backend:** an option in `VneXwinOptions.cmake`, a section in `VneXwinBackends.cmake`, and its name in the feature
  list at the end of that file.
- **Test:** the program it belongs to in `tests/CMakeLists.txt`.

## Cache options

The options and their defaults are listed in [README.md](../README.md#cmake-options). `VNE_XWIN_ENABLE_NULL` has no
effect: the null backend is always built.

## Stable names

vnerhi (`cmake/VneRhiDeps.cmake`) and vnegfx (`cmake/VneGfxDeps.cmake`) add vnewindow as a subproject. They set
`VNE_XWIN_LIB_TYPE`, `VNE_XWIN_DEV`, `VNE_XWIN_CI`, `VNE_XWIN_TESTS` and `VNE_XWIN_EXAMPLES`, and use the targets
`vnexwin` and `vne::xwin`. Keep these names unchanged.
