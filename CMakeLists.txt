#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   February 2026
#
# Autodoc:   yes
#==============================================================================

# VneCrossWindow - native windows, input and monitors (vne::xwin).
#
# This file only sets the project up and includes the cmake/ modules in order; cmake/README.md describes each module
# and every cache option.
#   1. Project, version, paths
#   2. cmake/VneXwinPlatform.cmake         VNE_TARGET_PLATFORM
#   3. cmake/VneXwinOptions.cmake          library type, options, presets
#   4. cmake/VneXwinTargetHelpers.cmake    warnings, build settings, wasm memory model
#   5. cmake/VneXwinDeps.cmake             vnecommon, vnelogging, vneevents
#   6. cmake/VneXwinInstrumentation.cmake  coverage and sanitizers, for this project only
#   7. src/                                vnexwin; its backends are in cmake/VneXwinBackends.cmake
#   8. tests/ and examples/
#   9. cmake/VneXwinDocs.cmake             vnexwin_doc_doxygen
#  10. cmake/VneXwinInstall.cmake          install rules
#
# Used as a subproject by vnerhi (cmake/VneRhiDeps.cmake) and vnegfx (cmake/VneGfxDeps.cmake). Keep the VNE_XWIN_*
# options and the target names vnexwin and vne::xwin stable: those projects use them.

cmake_minimum_required(VERSION 3.19)

# Single source of truth for the version (updated by release-please on release).
file(READ "${CMAKE_CURRENT_LIST_DIR}/VERSION" _vnexwin_version)
string(STRIP "${_vnexwin_version}" _vnexwin_version)
# Root enables C so nested gtest project(LANGUAGES CXX C) does not leave C half-configured
# (Clang CI: missing CMAKE_C_COMPILE_OBJECT when parent was CXX-only).
project(vnewindow VERSION ${_vnexwin_version} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# =============================================================================
# Paths and CMake module path
# =============================================================================
set(VNE_INCLUDE_DIR ${PROJECT_SOURCE_DIR}/include)
set(VNE_SRC_DIR ${PROJECT_SOURCE_DIR}/src)
set(VNE_DEPS_INTERNAL_DIR ${PROJECT_SOURCE_DIR}/deps/internal)
set(VNE_DEPS_EXTERNAL_DIR ${PROJECT_SOURCE_DIR}/deps/external)
set(VNE_XWIN_GENERATED_DIR ${PROJECT_BINARY_DIR}/generated)

if(NOT EXISTS "${PROJECT_SOURCE_DIR}/cmake/vnecmake/modules/VneUseDep.cmake")
    message(FATAL_ERROR "vnecmake not found at cmake/vnecmake. Run: git submodule update --init --recursive")
endif()
list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake/vnecmake/modules" "${PROJECT_SOURCE_DIR}/cmake")

include(ProjectSetup)
include(GNUInstallDirs)

# =============================================================================
# Platform, options, helpers, dependencies
# =============================================================================
include(VneXwinPlatform)
include(VneXwinOptions)
include(VneXwinTargetHelpers)
include(VneXwinDeps)
include(VneXwinInstrumentation)

# Project name and version for the library. It has its own name and directory, because other VertexNova projects
# write ${CMAKE_BINARY_DIR}/config.h.
configure_file(${PROJECT_SOURCE_DIR}/configs/config.h.in ${VNE_XWIN_GENERATED_DIR}/xwin_config.h)

# =============================================================================
# Library, tests, examples
# =============================================================================
add_subdirectory(src)

if(VNE_XWIN_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
if(VNE_XWIN_EXAMPLES)
    add_subdirectory(examples)
endif()

# =============================================================================
# Documentation and install
# =============================================================================
include(VneXwinDocs)
include(VneXwinInstall)
