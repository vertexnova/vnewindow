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
- `vnexwin_<backend>_tests` - one per native backend of the build (x11, wayland, win32, cocoa, wasm), CTest
  label `display-<backend>`. Each has `window_test.cpp` plus the files of that backend.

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
