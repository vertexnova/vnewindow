# Dependencies

This directory holds external and internal dependencies for VneCrossWindow.

## Layout

- **external/** - Third-party dependencies (e.g. Google Test).
- **internal/** - VertexNova internal libraries (vnecommon, vnelogging, vneevents, glad).

CMake modules (vnecmake) live in **cmake/vnecmake** at the project root; see main [README](../README.md).

## Getting dependencies

VneCrossWindow's `.gitmodules` already defines these submodules:

| Submodule | Path | URL |
|-----------|------|-----|
| vnecmake | `cmake/vnecmake` | https://github.com/vertexnova/vnecmake.git |
| googletest | `deps/external/googletest` | https://github.com/google/googletest.git |
| vnecommon | `deps/internal/vnecommon` | https://github.com/vertexnova/vnecommon.git |
| vnelogging | `deps/internal/vnelogging` | https://github.com/vertexnova/vnelogging.git |
| vneevents | `deps/internal/vneevents` | https://github.com/vertexnova/vneevents.git (private) |
| glad | `deps/internal/glad` | https://github.com/vertexnova/opengl-glad.git |

After cloning, initialize and update them from the project root:

```bash
git submodule update --init --recursive
```

The sections below give per-dependency details and optional `git submodule add` commands for repos that don't yet have these entries.

### vnecmake (required)

CMake modules come from the **vnecmake** submodule at `cmake/vnecmake`. From the project root:

```bash
git submodule add <vnecmake-repo-url> cmake/vnecmake
git submodule update --init --recursive
```

If already in `.gitmodules`, run `git submodule update --init --recursive`.

### External: Google Test

Tests use Google Test from `deps/external/googletest`. Either:

1. **Git submodule (recommended)**  
   From the project root:
   ```bash
   git submodule add https://github.com/google/googletest.git deps/external/googletest
   git submodule update --init --recursive
   ```
   Use tag `v1.17.0` (or later) if you pin:  
   `cd deps/external/googletest && git checkout v1.17.0`

2. **FetchContent fallback**  
   If `deps/external/googletest` is not present, the CMake configuration for tests will use FetchContent to download googletest (v1.17.0) at configure time.

### Internal: vnecommon, vnelogging, and vneevents

The `vne::xwin` library links these VertexNova libraries, and does not build without them:

- **deps/internal/vnecommon** - Common utilities.
- **deps/internal/vnelogging** - Logging (e.g. spdlog-based).
- **deps/internal/vneevents** - Thread-safe event bus / input types (`vne::events`), linked into `vnexwin` for shared event vocabulary with other VertexNova libraries.

**In this repo:** `.gitmodules` already lists these paths. Just run from the project root:

```bash
git submodule update --init --recursive
```

**In a downstream repo** that does not yet have these submodules in `.gitmodules`, add them from the project root (omit any that already exist):

```bash
git submodule add https://github.com/vertexnova/vnecommon.git deps/internal/vnecommon
git submodule add https://github.com/vertexnova/vnelogging.git deps/internal/vnelogging
git submodule add https://github.com/vertexnova/vneevents.git deps/internal/vneevents
git submodule update --init --recursive
```

### Internal: glad (examples only)

**deps/internal/glad** is the OpenGL loader of the examples on Linux, macOS and iOS. The library does not use it. If the
directory is missing, CMake skips the OpenGL examples.

See the README in each internal dependency directory for recommended branch/tag and build options.
