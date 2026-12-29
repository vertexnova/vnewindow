---
name: vne-testing
description: >
  Conventions for writing and organizing GoogleTest tests in vnewindow
  (unit tests, fake window system, per-backend tests). Use this skill when
  adding or changing tests, or when a behavior change needs test coverage.
---

# Testing Conventions

vnewindow uses GoogleTest. A feature or bug fix ships with a test unless there
is a clear reason not to. Tests must be deterministic and fast.

This is not vnegfx: there is no `tests/whitebox/`, `tests/blackbox/`, or
image-comparison suite. Do not invent that layout here.

## 1. Layout

Executables, listed in `tests/CMakeLists.txt`:

- `vnexwin_tests` - public API and exported classes, linked against `vnexwin`. No display.
- `vnexwin_internal_tests` - classes the shared library hides (`WindowController`, `WindowRegistry`).
  Compiles the platform-neutral sources itself. No display.
- `vnexwin_<backend>_tests` - one per native backend of the build (x11, wayland, win32, cocoa, uikit, wasm), CTest
  label `display-<backend>`. Each has `window_test.cpp` plus the files of that backend. Cocoa's and UIKit's files are
  Objective-C++ (`.mm`, ARC).
- The Android host path (`android_bridge.h`) is built everywhere, so `android_bridge_test.cpp` runs in
  `vnexwin_tests` on the null backend. Only the reference held on a real `ANativeWindow` needs a device.

Shared helpers live in `tests/common/`: `event_recorder.h`, `fake_platform.h`, `null_backend.h`,
`native_backend.h`. Do not put unit tests in `examples/common/`.

Which one to use:

- A rule in `WindowController` or `WindowRegistry` needs a test against `FakePlatform`.
- Behavior every backend must share goes into `window_test.cpp`; gate it with `WindowCapabilities`.
- Behavior of one backend goes into `<backend>_window_test.cpp`.
- Backend tests use hidden windows where possible and must not depend on a window manager, focus or an input device.
- Everything else uses the **null** backend.

## 2. File and case naming

- One test file per source file, with the same name: `window_registry.cpp` -> `window_registry_test.cpp`.
- The suite is the class name plus `Test`: `WindowRegistry` -> `WindowRegistryTest`. A file without a class
  uses its own name: `input_mapping.cpp` -> `InputMappingTest`.
- Follow project naming in test code too (PascalCase types, camelCase methods,
  snake_case locals); see [vne-coding-style](../vne-coding-style/SKILL.md).

### Lifetime tests of a backend

The native objects of a window (view, delegate, handler) point back at the C++ window. Test that they stop doing
so when it goes:

- Keep the native object alive past the window, remove the window, then send it every event. Nothing may be
  reported. Make the check of the back pointer fatal (`ASSERT_`), so that a regression fails and does not crash.
- Reach the object through `getNativeHandle()` and the runtime, never through backend headers. Guard each peek with
  `respondsToSelector:` so that a renamed member fails a test.
- To prove that objects are freed, open the window inside an `@autoreleasepool` of the test. The test has no run
  loop, so what AppKit autoreleases outside such a pool stays alive until the process ends.
- Cover the same for `manager_.reset()` while the application still holds the `Window`.
- Prove each test can fail: break the backend on purpose (leave out the clearing of the pointer), run, restore.

UIKit (`vnexwin_uikit_tests`) runs in the iOS Simulator: an iOS executable cannot run on the build machine, and a
UIKit window needs a running application. `tests/uikit/uikit_test_main.mm` is the app (it runs GoogleTest once the
scene is active and prints `VNE_XWIN_TEST_EXIT=<code>`), and `tests/uikit/run_in_simulator.py` boots a simulator,
installs the bundle and turns that line into the exit code; no line, for example after a crash, is a failure.
Configure with `-DVNE_XWIN_TEST_SIMULATOR=auto` (or a simulator name or UDID) to have CTest run them; without it the
bundles are only built. The other iOS test targets run there too, with `--spawn`. UIKit keeps a window that was on
screen alive for a while (a plain `UIWindow` too), so test what the backend does to the window, not its deallocation.

Tests that freeze the pointer or change the clipboard skip unless `VNE_XWIN_REQUIRE_BACKENDS` names the backend.

## 3. Structure

- Arrange, Act, Assert, with a blank line between phases.
- One behavior per `TEST` / `TEST_F`; give the case a name that states the behavior.
- Keep mocks minimal and assert on observable behavior, not implementation details.
- Construct managers through `WindowFactory::createWindowManager(WindowAPI::eNullWindow)`
  unless the test is specifically about factory selection.

## 4. Determinism

- No `sleep`, no timeouts, no wall-clock or ordering assumptions.
- Do not depend on a GPU or special hardware. Only the `vnexwin_<backend>_tests` may use a window server.
- Use `EventRecorder` when a test queues events or touches `vne::events::Input`; both are process-wide.
- Fix random seeds; avoid data races in threaded tests.

## 5. What not to copy from vnegfx

- No committed reference images or `image_compare.h` helpers.
- Unicode or binary fixtures (if ever added) are exempt from the ASCII rule
  (see [plain-ascii-authoring](../plain-ascii-authoring/SKILL.md)).

## 6. Running

```bash
ctest -C Debug --test-dir build/shared --output-on-failure
ctest -C Debug --test-dir build/shared -LE display
ctest -C Debug --test-dir build/shared -L x11
ctest -C Debug --test-dir build/shared -R <suite_or_name>
./scripts/build_macos.sh -a test
<test-binary> --gtest_filter=Suite.TestName
```

See [vne-build-verify](../vne-build-verify/SKILL.md) for building the test target.

Source of truth: the test-review section of
[.github/copilot-instructions.md](../../.github/copilot-instructions.md),
[examples/README.md](../../examples/README.md) for interactive coverage.
