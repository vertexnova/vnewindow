#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Interface targets and helpers.
#
# Defines:
#   XwinWarnings (alias vne::xwin::Warnings)            the VertexNova warning flags
#   XwinBuildSettings (alias vne::xwin::BuildSettings)  C++20, build type and platform macros
#   vne_xwin_align_wasm_memory_model(<target>...)       gives dependencies the -pthread flag on the web
#
# Reads:  _vnexwin_platform_define (VneXwinPlatform.cmake)

add_library(XwinWarnings INTERFACE)
include(ProjectWarnings)
set_project_warnings(XwinWarnings)
add_library(vne::xwin::Warnings ALIAS XwinWarnings)

add_library(XwinBuildSettings INTERFACE)
target_compile_features(XwinBuildSettings INTERFACE cxx_std_20)
target_compile_definitions(XwinBuildSettings INTERFACE ${_vnexwin_platform_define})
if(CMAKE_BUILD_TYPE MATCHES Debug)
    target_compile_definitions(XwinBuildSettings INTERFACE VNE_BUILD_TYPE_DEBUG VNE_DEVELOPER_BUILD)
elseif(CMAKE_BUILD_TYPE MATCHES "^(Release|RelWithDebInfo|MinSizeRel)$")
    string(TOUPPER "${CMAKE_BUILD_TYPE}" _vnexwin_build_type)
    target_compile_definitions(XwinBuildSettings INTERFACE VNE_BUILD_TYPE_${_vnexwin_build_type})
endif()
add_library(vne::xwin::BuildSettings ALIAS XwinBuildSettings)

# vne::xwin declares "SHELL:-pthread" PUBLIC on the web, so the final link uses --shared-memory and wasm-ld rejects
# any object built without atomics/bulk-memory ("--shared-memory is disallowed by <dep>.o"). Dependencies added as
# subdirectories do not know that, so they get the same flag here. Missing targets are skipped.
function(vne_xwin_align_wasm_memory_model)
    if(NOT (EMSCRIPTEN OR CMAKE_SYSTEM_NAME STREQUAL "Emscripten"))
        return()
    endif()
    foreach(_target ${ARGN})
        if(TARGET ${_target})
            # vnecommon is header-only, and an INTERFACE target accepts only INTERFACE scope.
            get_target_property(_type ${_target} TYPE)
            if(_type STREQUAL "INTERFACE_LIBRARY")
                set(_scope INTERFACE)
            else()
                set(_scope PUBLIC)
            endif()
            target_compile_options(${_target} ${_scope} "SHELL:-pthread")
            target_link_options(${_target} ${_scope} "SHELL:-pthread")
        endif()
    endforeach()
endfunction()
