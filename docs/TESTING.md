# Testing Strategy

How `vne::xwin` is tested in this repository and what belongs in interactive desktop validation.

## Layers

| Layer | Where | What it covers |
|-------|--------|----------------|
| **Unit tests** | `vnexwin_tests` | Public API and exported classes on the null backend; no display |
| **Internal unit tests** | `vnexwin_internal_tests` | `WindowController` and `WindowRegistry` rules against a fake window system; no display |
| **Display tests** | `vnexwin_display_tests` | Every real backend of the build, with hidden windows; skipped without a display |
| **Examples** | `examples/` | Run by hand on a real window system; CI does not build them |
| **Desktop / device validation** | Manual examples + **`vnetestbed`** | Real backends (Cocoa, Win32, X11/Wayland, UIKit, WASM shell): multi-window, DPI, focus, input |

Automated tests do not substitute for clicking through a real window on each platform.

## Automated tests

A test file is named after the source file it covers, and its suite after the class: `window_registry.cpp`
is covered by `window_registry_test.cpp` with the suite `WindowRegistryTest`. `tests/CMakeLists.txt` lists
which executable each file belongs to. Shared helpers are in `tests/common/`:

- `event_recorder.h` - records dispatched events with their payload and resets the global input state
- `fake_platform.h` - a window system the test controls, with a log of the calls that reached it
- `null_backend.h`, `real_backend.h` - fixtures with a connected manager

Enable and run:

```bash
cmake -B build/shared -DCMAKE_BUILD_TYPE=Debug -DVNE_XWIN_TESTS=ON
cmake --build build/shared
ctest -C Debug --test-dir build/shared --output-on-failure
ctest -C Debug --test-dir build/shared -LE display    # only the tests that need no display
```

Or with platform scripts, e.g. `./scripts/build_macos.sh -a test`.

Dev builds can turn on tests and examples together: `-DVNE_XWIN_DEV=ON`.

## CI

Pipelines pass `-DVNE_XWIN_CI=ON`, which enables the test suite appropriate for the agent OS. On Linux the tests run under Xvfb, and the Wayland job also starts a headless Weston. `VNE_XWIN_REQUIRE_BACKENDS=x11,wayland` makes a backend that cannot connect fail instead of skip. Format and clang-tidy jobs also run on `src/`, `include/`, and `tests/` (see `.github/workflows/ci.yml`).

## Examples vs vnetestbed

- **Examples** (`example_01` ... `example_15`) are the in-repo demos and the first place to reproduce API regressions. They need a real window system and are not part of CI. See [examples/README.md](../examples/README.md) (including the multi-window checklist).
- **`vnetestbed`** is the broader interactive host for longer-lived desktop/device scenarios (input, lifecycle, multi-window stress) that are awkward as one-shot CI processes. Use it after unit tests pass when validating platform-specific behavior.

## Guidance

- Add or update a **unit test** with every behavior change. A rule in `WindowController` or `WindowRegistry` gets a test against `FakePlatform`.
- Add a **display test** to `window_test.cpp` for behavior that every backend must share.
- Add or extend an **example** when documenting a new user-facing workflow.
- Use **desktop / vnetestbed** for focus, DPI, clipboard, multi-window, and mobile/web lifecycle checks that unit tests cannot cover.
