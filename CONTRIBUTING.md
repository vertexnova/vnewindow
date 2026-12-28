# Contributing to VneCrossWindow

Thank you for your interest in contributing. This document explains how to build, test, and format the project so your contributions fit the repository standards.

## Building

- **Prerequisites:** CMake 3.19+, C++20 compiler. See [README.md](README.md#requirements).
- **Dependencies:** Initialize submodules from the project root:
  ```bash
  git submodule update --init --recursive
  ```
- **Configure and build:**
  ```bash
  cmake -B build/shared -DCMAKE_BUILD_TYPE=Debug -DVNE_XWIN_TESTS=ON -DVNE_XWIN_EXAMPLES=ON
  cmake --build build/shared
  ```
- **Tests and examples:** built by default in a top-level build. To choose them separately, set `-DVNE_XWIN_DEV=OFF` with `-DVNE_XWIN_TESTS` and `-DVNE_XWIN_EXAMPLES`.
- **Platform scripts:** See [scripts/README.md](scripts/README.md) for the scripts of each platform.

## Testing

- Run tests:
  ```bash
  ctest --test-dir build/shared -C Debug --output-on-failure
  ```
- Or use the script test action, e.g. `./scripts/build_macos.sh -a test`.
- Test labels, the web tests and the CI coverage are described in [README.md](README.md#testing).
- CI does not build the examples. If you touch them, build them and run the [manual checklist](examples/README.md#manual-test-checklist).

## Code style and formatting

- **Formatting** is enforced in CI. Before pushing, run the formatter (same as [pre-commit](.pre-commit-config.yaml); CI uses `clang-format-17`):
  ```bash
  python3 scripts/clang_formatter.py all --dry-run   # check only
  python3 scripts/clang_formatter.py all            # apply
  ```
  Optional wrapper: `./scripts/format.sh` (check: `./scripts/format.sh -check`). CI checks `src/`, `include/`, `tests/` and `examples/` (see [.github/workflows/ci.yml](.github/workflows/ci.yml)).
- **Style and naming** are defined in [CODING_GUIDELINES.md](CODING_GUIDELINES.md). Formatting is enforced by [.clang-format](.clang-format) and static analysis by [.clang-tidy](.clang-tidy). Please follow these so reviews can focus on design and logic.
- **Task playbooks** for agents and reviewers live in [skills/](skills/README.md) (coding style, headers, build/verify, tests, platform backends, ASCII authoring).

## Pull requests

- Ensure the project builds and tests pass (locally or via CI).
- Keep changes focused.
- Write commit messages as [Conventional Commits](https://www.conventionalcommits.org/) (`feat:`, `fix:`, `docs:`, ...). release-please derives the version and CHANGELOG.md from them, so do not edit CHANGELOG.md or VERSION (see [README.md](README.md#releases)).
- If you add or change behavior, add or update tests as appropriate.

## Code review

- Reviews follow the repository [Copilot PR review instructions](.github/copilot-instructions.md) and [CODING_GUIDELINES.md](CODING_GUIDELINES.md). Addressing feedback on correctness, API design, and test quality will speed up merging.
