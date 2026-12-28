# VneCrossWindow documentation

This directory holds the guide to `vne::xwin`, its diagrams and the Doxygen template. The public API is in
`include/vertexnova/xwin/`, and its headers are documented in place.

## Guide

| Resource | Description |
|----------|-------------|
| [vertexnova/xwin/xwin.md](vertexnova/xwin/xwin.md) | Design, lifetime, threads, units, events, capabilities, platform notes, build options and migration. Start here. |

## Diagrams

The draw.io sources and their exports are in [vertexnova/xwin/diagrams/](vertexnova/xwin/diagrams/README.md). Its README
lists each file and the export commands.

## API reference (Doxygen)

Install [Doxygen](https://www.doxygen.nl/) 1.8.13 or newer, and [Graphviz](https://graphviz.org/) for the graphs. Then run:

```bash
./scripts/generate-docs.sh --api-only
```

Or build the target yourself:

```bash
cmake -B build/shared -DENABLE_DOXYGEN=ON
cmake --build build/shared --target vnexwin_doc_doxygen
```

**Known issue:** both ways currently fail with "No rule to make target". The root `CMakeLists.txt` turns `ENABLE_DOXYGEN`
off when it adds vneevents and does not restore it, so the target is never created.

Both are meant to write `build/shared/docs/html/index.html`. The settings are in [doxyfile.in](doxyfile.in), which CMake fills in.
Without options, the script also checks the Markdown links (if `markdown-link-check` is installed) and prints how many
source files have Doxygen comments.

## See also

- [README.md](../README.md) - overview, installation, quick start and testing
- [examples/README.md](../examples/README.md) - the example programs
- [CONTRIBUTING.md](../CONTRIBUTING.md) and [CODING_GUIDELINES.md](../CODING_GUIDELINES.md)
