# Internal dependencies

VertexNova internal libraries go here. CMake modules (vnecmake) are in **cmake/vnecmake** at the project root.

- **vnecommon** - Common utilities and build helpers.  
  Clone or add as submodule into `deps/internal/vnecommon`.

- **vnelogging** - Logging library (e.g. spdlog-based).  
  Clone or add as submodule into `deps/internal/vnelogging`.

- **vneevents** - Event queue and input polling (private repository).  
  Clone or add as submodule into `deps/internal/vneevents`.

- **glad** - OpenGL loader, used by the examples only.  
  Clone or add as submodule into `deps/internal/glad`.

`vne::xwin` needs the first three. Without glad, the OpenGL examples are skipped.

See each subdirectory's README (once the repo is present) for recommended branch/tag and build options.
