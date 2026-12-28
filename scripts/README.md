# VneCrossWindow scripts

Build scripts for each platform, and the format and documentation tools. Run them from the project root.

## Build scripts

These options are the same in every shell build script:

| Option | Meaning |
|--------|---------|
| `-t <type>` | `Debug` (default), `Release`, `RelWithDebInfo`, `MinSizeRel` |
| `-a <action>` | `configure`, `build`, `configure_and_build` (default); `test` except for the web |
| `-l <type>` | `shared` or `static`; the default is `shared`, on the web `static` |
| `-j <jobs>` | Parallel jobs (default 10) |
| `-clean` | Delete the build directory first |
| `-h` | Help |

The build directory is `build/<lib_type>/<build_type>/build-<platform>-<compiler>-<version>`, on the web
`build/wasm/<lib_type>/<build_type>`. The Linux, macOS and Windows scripts build the tests and the examples; the others
build the examples, and tests only on request.

### Linux (`build_linux.sh`)

```bash
./scripts/build_linux.sh -t Debug -a configure_and_build
./scripts/build_linux.sh -c clang -l static -a test
```

Also: `-c gcc|clang` selects the compiler, `-interactive` asks for each option.

### macOS (`build_macos.sh`)

```bash
./scripts/build_macos.sh -t Debug -a test
./scripts/build_macos.sh -xcode -t Release
```

Also: `-xcode` generates an Xcode project as well, `-xcode-only` generates only that, `-interactive`, and the actions
`xcode` and `xcode_build`.

### iOS (`build_ios.sh`) and visionOS (`build_visionos.sh`)

```bash
./scripts/build_ios.sh -t Debug -simulator
./scripts/build_ios.sh -t Release -l static -device
./scripts/build_visionos.sh -t Debug -simulator -xcode
```

| Option | Meaning |
|--------|---------|
| `-simulator`, `-device` | Target; the simulator is the default |
| `-deployment-target <version>` | Default 15.0 on iOS, 1.0 on visionOS |
| `--with-examples`, `--no-examples` | The examples are built by default |
| `--with-tests` | Also build the tests |
| `-xcode`, `-xcode-only` | As on macOS |

### Web (`build_wasm.sh`)

Activate Emscripten first (`source <emsdk>/emsdk_env.sh`).

```bash
./scripts/build_wasm.sh                 # library and examples
./scripts/build_wasm.sh --serve         # build, then serve on http://localhost:8080
./scripts/build_wasm.sh --no-examples
```

`--serve` (or `-a serve`) sends the cross-origin isolation headers that the threaded build needs. This script does not
build the tests; see [Testing](../README.md#testing).

### Windows

| Script | Run from | Options |
|--------|----------|---------|
| `build_windows.ps1` | PowerShell | `-BuildType`, `-LibType`, `-Action`, `-Jobs`, `-Clean` |
| `build_windows.sh` | Git Bash | The common options, and `-interactive` |
| `build_windows.py` | Visual Studio Developer Command Prompt | `-t`, `-a`, `-j`, `--clean`, `--interactive`; shared library only |

```powershell
.\scripts\build_windows.ps1 -BuildType Release -LibType static -Action test
python scripts/build_windows.py -t Debug -a configure_and_build
```

## Format

```bash
./scripts/format.sh           # format src, include, examples and tests
./scripts/format.sh -check    # only check, as CI does
```

`format.sh` calls `clang_formatter.py`, which can also format one folder or file (`--help`). Use clang-format 17 to match CI.

## Documentation (`generate-docs.sh`)

```bash
./scripts/generate-docs.sh --api-only    # Doxygen
./scripts/generate-docs.sh --validate    # links and documentation coverage
```

See [docs/README.md](../docs/README.md).
