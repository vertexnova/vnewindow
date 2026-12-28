#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   April 2026
#
# Autodoc:   yes
#==============================================================================

# vne::xwin - native window surfaces.
# This file lists the sources every platform shares and creates the vnexwin target. Everything that belongs to one
# native backend (packages, sources, link libraries, flags) is in cmake/VneXwinBackends.cmake.

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

#==============================================================================
# Sources and headers
#==============================================================================
set(XWIN_SOURCES
    xwin_version.cpp
    window.cpp
    window_manager.cpp
    window_factory.cpp
    time_step.cpp
    event_emitter.cpp
    input_mapping.cpp
    wasm_canvas_transfer.cpp
    common/window_controller.cpp
    common/window_registry.cpp
    platform/android/android_bridge.cpp  # built everywhere: it only reports to WindowController
    platform/null/null_window.cpp
    platform/null/null_platform.cpp
)

set(XWIN_PUBLIC_HEADERS
    ${VNE_INCLUDE_DIR}/vertexnova/xwin/android/android_bridge.h
    ${VNE_INCLUDE_DIR}/vertexnova/xwin/input_mapping.h
    ${VNE_INCLUDE_DIR}/vertexnova/xwin/monitor_info.h
    ${VNE_INCLUDE_DIR}/vertexnova/xwin/native_window_handle.h
    ${VNE_INCLUDE_DIR}/vertexnova/xwin/time_step.h
    ${VNE_INCLUDE_DIR}/vertexnova/xwin/wasm_canvas_transfer.h
    ${VNE_INCLUDE_DIR}/vertexnova/xwin/window.h
    ${VNE_INCLUDE_DIR}/vertexnova/xwin/window_capabilities.h
    ${VNE_INCLUDE_DIR}/vertexnova/xwin/window_descriptor.h
    ${VNE_INCLUDE_DIR}/vertexnova/xwin/window_factory.h
    ${VNE_INCLUDE_DIR}/vertexnova/xwin/window_manager.h
    ${VNE_INCLUDE_DIR}/vertexnova/xwin/xwin_export.h
    ${VNE_INCLUDE_DIR}/vertexnova/xwin/xwin_types.h
    ${VNE_INCLUDE_DIR}/vertexnova/xwin/xwin_version.h
)

# Private headers are listed even when the matching backend is off so IDEs show the full layout.
set(XWIN_PRIVATE_HEADERS
    event_emitter.h
    common/last_error.h
    common/window_registry.h
    common/native_platform.h
    common/native_window.h
    common/window_controller.h
    platform/android/android_window.h
    platform/android/android_platform.h
    platform/cocoa/cocoa_map_key.h
    platform/cocoa/cocoa_window.h
    platform/cocoa/cocoa_platform.h
    platform/linux/wayland/wayland_map_key.h
    platform/linux/wayland/wayland_window.h
    platform/linux/wayland/wayland_platform.h
    platform/linux/x11/x11_map_key.h
    platform/linux/x11/x11_text.h
    platform/linux/x11/x11_window.h
    platform/linux/x11/x11_platform.h
    platform/null/null_window.h
    platform/null/null_platform.h
    platform/uikit/uikit_main_sync.h
    platform/uikit/uikit_window.h
    platform/uikit/uikit_platform.h
    platform/wasm/wasm_map_key.h
    platform/wasm/wasm_window.h
    platform/wasm/wasm_platform.h
    platform/win32/win32_map_key.h
    platform/win32/win32_system_function.h
    platform/win32/win32_window.h
    platform/win32/win32_platform.h
)

set_source_files_properties(${XWIN_PUBLIC_HEADERS} ${XWIN_PRIVATE_HEADERS} PROPERTIES HEADER_FILE_ONLY TRUE)

#==============================================================================
# Library
#==============================================================================
string(TOUPPER "${VNE_XWIN_LIB_TYPE}" _vnexwin_lib_kind)
add_library(vnexwin ${_vnexwin_lib_kind} ${XWIN_SOURCES} ${XWIN_PUBLIC_HEADERS} ${XWIN_PRIVATE_HEADERS})
add_library(vne::xwin ALIAS vnexwin)

set_target_properties(vnexwin PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    EXPORT_NAME xwin
    OUTPUT_NAME "vnexwin"
)
target_compile_features(vnexwin PUBLIC cxx_std_20)
target_include_directories(vnexwin
    PUBLIC
        $<BUILD_INTERFACE:${VNE_INCLUDE_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${VNE_XWIN_GENERATED_DIR}
)
target_link_libraries(vnexwin
    PUBLIC
        vne::common
        vne::logging
        vne::events
    PRIVATE
        vne::xwin::BuildSettings
)

# Shared library ABI aligned with vneio (export/import macros, visibility, MSVC STL in exported types).
if(VNE_XWIN_LIB_TYPE STREQUAL "shared")
    target_compile_definitions(vnexwin
        PRIVATE VNE_XWIN_BUILDING_DLL
        INTERFACE VNE_XWIN_DLL
    )
    if(MSVC)
        target_compile_options(vnexwin PRIVATE /wd4251 /wd4275)
    else()
        set_target_properties(vnexwin PROPERTIES
            CXX_VISIBILITY_PRESET hidden
            VISIBILITY_INLINES_HIDDEN ON
        )
    endif()
endif()

#==============================================================================
# Native backends
#==============================================================================
include(VneXwinBackends)

#==============================================================================
# IDE / Source Groups
#==============================================================================
source_group(TREE "${VNE_INCLUDE_DIR}/vertexnova/xwin" PREFIX "Header Files" FILES ${XWIN_PUBLIC_HEADERS})
get_target_property(_xwin_grouped_sources vnexwin SOURCES)
list(FILTER _xwin_grouped_sources EXCLUDE REGEX "TARGET_OBJECTS")
list(REMOVE_ITEM _xwin_grouped_sources ${XWIN_PUBLIC_HEADERS})
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" PREFIX "Source Files" FILES ${_xwin_grouped_sources})
