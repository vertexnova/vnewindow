#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Library type, cache options and the VNE_XWIN_DEV / VNE_XWIN_CI presets. cmake/README.md lists every option.
# Included before the dependencies: they take the library type, and static ones linked into libvnexwin.so need -fPIC.
#
# Sets:   VNE_XWIN_LIB_TYPE, CMAKE_POSITION_INDEPENDENT_CODE (shared builds), VNE_XWIN_*, ENABLE_*,
#         WARNINGS_AS_ERRORS

# =============================================================================
# Library type
# =============================================================================
set(VNE_XWIN_LIB_TYPE "shared" CACHE STRING "Library type for vne::xwin: static or shared (one per build)")
set_property(CACHE VNE_XWIN_LIB_TYPE PROPERTY STRINGS "static" "shared")
if(NOT VNE_XWIN_LIB_TYPE STREQUAL "static" AND NOT VNE_XWIN_LIB_TYPE STREQUAL "shared")
    message(FATAL_ERROR "VNE_XWIN_LIB_TYPE must be 'static' or 'shared'. Got: ${VNE_XWIN_LIB_TYPE}")
endif()
# A web page loads one wasm module, so the libraries are linked into it as .a files (as vnelogging does).
# Older Emscripten versions did this silently; newer ones build real .so files, and linking them fails.
if(EMSCRIPTEN AND VNE_XWIN_LIB_TYPE STREQUAL "shared")
    message(STATUS "VneCrossWindow: Emscripten builds are always static; using VNE_XWIN_LIB_TYPE=static")
    set(VNE_XWIN_LIB_TYPE "static" CACHE STRING "Library type for vne::xwin: static or shared (one per build)" FORCE)
endif()
if(VNE_XWIN_LIB_TYPE STREQUAL "shared")
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()
message(STATUS "VneCrossWindow ${PROJECT_VERSION}: VNE_XWIN_LIB_TYPE=${VNE_XWIN_LIB_TYPE}")

# =============================================================================
# Options
# =============================================================================
# VNE_XWIN_* options belong to this project. The others are shared by every VertexNova library in the build tree.
if(CMAKE_PROJECT_NAME STREQUAL "vnewindow")
    set(_vnexwin_dev_default ON)
else()
    set(_vnexwin_dev_default OFF)
endif()
option(VNE_XWIN_DEV "Dev build: tests and examples ON (local development)" ${_vnexwin_dev_default})
option(VNE_XWIN_CI "CI build: enable tests (e.g. -DVNE_XWIN_CI=ON in pipelines)" OFF)
option(VNE_XWIN_TESTS "Build vne::xwin test suite (turn OFF when used as submodule)" ON)
option(VNE_XWIN_EXAMPLES "Build vne::xwin example programs (turn OFF when used as submodule)" OFF)

# Backends. Each is built only on its own platform; Wayland is opt-in.
option(VNE_XWIN_ENABLE_NULL "Build null/headless backend (tests)" ON)
option(VNE_XWIN_ENABLE_WIN32 "Build Win32 backend" ON)
option(VNE_XWIN_ENABLE_COCOA "Build macOS Cocoa backend" ON)
option(VNE_XWIN_ENABLE_X11 "Build Linux X11 backend" ON)
option(VNE_XWIN_ENABLE_XCB "Enable X11/XCB native handle bridge" ON)
option(VNE_XWIN_ENABLE_WAYLAND "Build Linux Wayland (xdg-shell) backend" OFF)
option(VNE_XWIN_ENABLE_WASM "Build Emscripten wasm backend" ON)
option(VNE_XWIN_ENABLE_UIKIT "Build iOS UIKit backend" ON)
option(VNE_XWIN_ENABLE_ANDROID "Build Android ANativeWindow backend" ON)

option(ENABLE_DOXYGEN "Enable Doxygen documentation builds" OFF)
option(ENABLE_COVERAGE "Enable code coverage reporting" OFF)
option(ENABLE_ASAN "Enable AddressSanitizer + UndefinedBehaviorSanitizer (Clang/GCC, Linux/macOS only)" OFF)
option(WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

# =============================================================================
# Presets
# =============================================================================
# VNE_XWIN_CI wins over VNE_XWIN_DEV. It leaves VNE_XWIN_TESTS alone, so that the iOS and Android jobs can turn the
# tests off (Xcode requires a bundle ID for test targets).
if(VNE_XWIN_CI)
    set(VNE_XWIN_DEV OFF CACHE BOOL "" FORCE)
    set(VNE_XWIN_EXAMPLES OFF CACHE BOOL "" FORCE)
    message(STATUS "VneCrossWindow: CI build -> VNE_XWIN_TESTS=${VNE_XWIN_TESTS}, VNE_XWIN_EXAMPLES=OFF")
elseif(VNE_XWIN_DEV)
    set(VNE_XWIN_TESTS ON CACHE BOOL "" FORCE)
    set(VNE_XWIN_EXAMPLES ON CACHE BOOL "" FORCE)
    message(STATUS "VneCrossWindow: DEV build -> VNE_XWIN_TESTS=ON, VNE_XWIN_EXAMPLES=ON")
endif()
