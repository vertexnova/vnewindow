#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   April 2026
#
# Autodoc:   yes
#==============================================================================

# vne::xwin - native window surfaces (no GLFW).
# Sources compile per enabled backend; headers are always listed so IDEs show
# the full public API and private backend layout (HEADER_FILE_ONLY).

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

#==============================================================================
# Backend options (defaults: native desktop/mobile for current OS; Wayland opt-in)
#==============================================================================

option(VNE_XWIN_ENABLE_NULL "Build null/headless backend (tests)" ON)
option(VNE_XWIN_ENABLE_WIN32 "Build Win32 backend" ON)
option(VNE_XWIN_ENABLE_COCOA "Build macOS Cocoa backend" ON)
option(VNE_XWIN_ENABLE_X11 "Build Linux X11 backend" ON)
option(VNE_XWIN_ENABLE_XCB "Enable X11/XCB native handle bridge" ON)
option(VNE_XWIN_ENABLE_WAYLAND "Build Linux Wayland (xdg-shell) backend" OFF)
option(VNE_XWIN_ENABLE_WASM "Build Emscripten wasm backend" ON)
option(VNE_XWIN_ENABLE_UIKIT "Build iOS UIKit backend" ON)
option(VNE_XWIN_ENABLE_ANDROID "Build Android ANativeWindow backend" ON)

set(_vx_win32 0)
set(_vx_cocoa 0)
set(_vx_x11 0)
set(_vx_wayland 0)
set(_vx_wayland_cursor 0)
set(_vx_wasm 0)
set(_vx_uikit 0)
set(_vx_android 0)
set(_vx_null 0)
set(_vx_xrandr 0)
set(_vx_x11_xcb 0)
set(_vx_xsync 0)

if(VNE_XWIN_ENABLE_NULL)
    set(_vx_null 1)
endif()

if(WIN32 AND VNE_XWIN_ENABLE_WIN32)
    set(_vx_win32 1)
endif()

set(_vx_is_ios 0)
if(IOS OR CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set(_vx_is_ios 1)
endif()

set(_vx_is_visionos 0)
if(CMAKE_SYSTEM_NAME STREQUAL "visionOS")
    set(_vx_is_visionos 1)
endif()

if(APPLE AND NOT _vx_is_ios AND NOT CMAKE_SYSTEM_NAME STREQUAL "visionOS" AND VNE_XWIN_ENABLE_COCOA)
    set(_vx_cocoa 1)
endif()

if(APPLE AND (_vx_is_ios OR _vx_is_visionos) AND VNE_XWIN_ENABLE_UIKIT)
    set(_vx_uikit 1)
endif()

if(ANDROID AND VNE_XWIN_ENABLE_ANDROID)
    set(_vx_android 1)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Emscripten" AND VNE_XWIN_ENABLE_WASM)
    set(_vx_wasm 1)
endif()

if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    if(VNE_XWIN_ENABLE_X11)
        find_package(X11 QUIET)
        if(X11_FOUND)
            set(_vx_x11 1)
        else()
            message(STATUS "vne::xwin: X11 not found - X11 backend disabled")
        endif()
    endif()

    if(VNE_XWIN_ENABLE_WAYLAND)
        find_package(PkgConfig QUIET)
        set(_wl_proto_dir "")
        if(PkgConfig_FOUND)
            pkg_get_variable(_wl_proto_dir wayland-protocols pkgdatadir)
        endif()
        find_program(WAYLAND_SCANNER_EXECUTABLE wayland-scanner)
        if(_wl_proto_dir AND EXISTS "${_wl_proto_dir}/stable/xdg-shell/xdg-shell.xml" AND WAYLAND_SCANNER_EXECUTABLE)
            pkg_check_modules(WAYLAND_CLIENT QUIET wayland-client)
            pkg_check_modules(XKBCOMMON QUIET xkbcommon)
            if(WAYLAND_CLIENT_FOUND AND XKBCOMMON_FOUND)
                set(_vx_wayland 1)
                pkg_check_modules(WAYLAND_CURSOR QUIET wayland-cursor)
                if(WAYLAND_CURSOR_FOUND)
                    set(_vx_wayland_cursor 1)
                else()
                    message(STATUS "vne::xwin: wayland-cursor not found - no cursor control on Wayland")
                endif()
            else()
                message(STATUS "vne::xwin: wayland-client or xkbcommon not found - Wayland backend disabled")
            endif()
        else()
            message(STATUS "vne::xwin: wayland-protocols or wayland-scanner missing - Wayland backend disabled")
        endif()
    endif()
endif()

#==============================================================================
# Source and Headers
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
list(TRANSFORM XWIN_SOURCES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")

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

# Private headers are listed even when the matching backend is off so IDEs show
# the full layout. They are HEADER_FILE_ONLY and do not compile.
set(XWIN_PRIVATE_HEADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/event_emitter.h
    ${CMAKE_CURRENT_SOURCE_DIR}/common/last_error.h
    ${CMAKE_CURRENT_SOURCE_DIR}/common/window_registry.h
    ${CMAKE_CURRENT_SOURCE_DIR}/common/native_platform.h
    ${CMAKE_CURRENT_SOURCE_DIR}/common/native_window.h
    ${CMAKE_CURRENT_SOURCE_DIR}/common/window_controller.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/android/android_window.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/android/android_platform.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/cocoa/cocoa_map_key.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/cocoa/cocoa_window.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/cocoa/cocoa_platform.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/wayland/wayland_map_key.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/wayland/wayland_window.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/wayland/wayland_platform.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/x11/x11_map_key.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/x11/x11_text.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/x11/x11_window.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/x11/x11_platform.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/null/null_window.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/null/null_platform.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/uikit/uikit_main_sync.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/uikit/uikit_window.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/uikit/uikit_platform.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/wasm/wasm_map_key.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/wasm/wasm_window.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/wasm/wasm_platform.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/win32_map_key.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/win32_system_function.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/win32_window.h
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/win32_platform.h
)

if(_vx_win32)
    list(APPEND XWIN_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/win32_window.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/win32_platform.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/win32_map_key.cpp
    )
endif()

if(_vx_cocoa OR _vx_uikit)
    enable_language(OBJCXX)
endif()

if(_vx_cocoa)
    list(APPEND XWIN_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/cocoa/cocoa_window.mm
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/cocoa/cocoa_platform.mm
    )
endif()

if(_vx_cocoa OR _vx_uikit)
    list(APPEND XWIN_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/platform/cocoa/cocoa_map_key.mm)
endif()

if(_vx_uikit)
    list(APPEND XWIN_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/uikit/uikit_window.mm
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/uikit/uikit_platform.mm
    )
endif()

if(_vx_x11)
    list(APPEND XWIN_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/x11/x11_window.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/x11/x11_platform.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/x11/x11_map_key.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/x11/x11_text.cpp
    )
endif()

if(_vx_wayland)
    set(_wl_gen "${CMAKE_CURRENT_BINARY_DIR}/generated/wayland")
    set(_wl_protocol_files "")
    set(_wl_protocol_code "")
    # Client header and glue for each protocol, named after its XML file.
    foreach(_wl_xml
            stable/xdg-shell/xdg-shell.xml
            unstable/pointer-constraints/pointer-constraints-unstable-v1.xml)
        get_filename_component(_wl_name "${_wl_xml}" NAME_WE)
        set(_wl_header "${_wl_gen}/${_wl_name}-client-protocol.h")
        set(_wl_code "${_wl_gen}/${_wl_name}-protocol.c")
        add_custom_command(
            OUTPUT "${_wl_header}" "${_wl_code}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${_wl_gen}"
            COMMAND "${WAYLAND_SCANNER_EXECUTABLE}" client-header "${_wl_proto_dir}/${_wl_xml}" "${_wl_header}"
            COMMAND "${WAYLAND_SCANNER_EXECUTABLE}" private-code "${_wl_proto_dir}/${_wl_xml}" "${_wl_code}"
            DEPENDS "${_wl_proto_dir}/${_wl_xml}"
            VERBATIM
        )
        list(APPEND _wl_protocol_files "${_wl_header}" "${_wl_code}")
        list(APPEND _wl_protocol_code "${_wl_code}")
    endforeach()
    # The generated code is C and gets a target of its own, away from the project's C++ warnings.
    add_library(vnexwin_wayland_protocols OBJECT ${_wl_protocol_code} ${_wl_protocol_files})
    set_target_properties(vnexwin_wayland_protocols PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(vnexwin_wayland_protocols PRIVATE ${WAYLAND_CLIENT_INCLUDE_DIRS})
    list(APPEND XWIN_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/wayland/wayland_window.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/wayland/wayland_platform.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/wayland/wayland_map_key.cpp
        $<TARGET_OBJECTS:vnexwin_wayland_protocols>
    )
endif()

if(_vx_wasm)
    list(APPEND XWIN_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/wasm/wasm_window.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/wasm/wasm_map_key.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/wasm/wasm_platform.cpp
    )
endif()

if(_vx_android)
    list(APPEND XWIN_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/android/android_window.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/android/android_platform.cpp
    )
endif()

#==============================================================================
# Library
#==============================================================================

if(VNE_XWIN_LIB_TYPE STREQUAL "static")
    add_library(vnexwin STATIC ${XWIN_SOURCES} ${XWIN_PUBLIC_HEADERS} ${XWIN_PRIVATE_HEADERS})
else()
    add_library(vnexwin SHARED ${XWIN_SOURCES} ${XWIN_PUBLIC_HEADERS} ${XWIN_PRIVATE_HEADERS})
endif()

add_library(vne::xwin ALIAS vnexwin)

set_source_files_properties(${XWIN_PUBLIC_HEADERS} ${XWIN_PRIVATE_HEADERS} PROPERTIES HEADER_FILE_ONLY TRUE)

# Shared library ABI aligned with vneio (export/import macros, visibility, MSVC STL in exported types).
get_target_property(_vnexwin_lib_type vnexwin TYPE)
if(_vnexwin_lib_type STREQUAL "SHARED_LIBRARY")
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

set_target_properties(vnexwin PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    EXPORT_NAME xwin
    OUTPUT_NAME "vnexwin"
)

if(_vx_cocoa)
    set_source_files_properties(
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/cocoa/cocoa_window.mm
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/cocoa/cocoa_map_key.mm
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/cocoa/cocoa_platform.mm
        PROPERTIES COMPILE_OPTIONS "-fobjc-arc"
    )
endif()

if(_vx_uikit)
    set_source_files_properties(
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/cocoa/cocoa_map_key.mm
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/uikit/uikit_window.mm
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/uikit/uikit_platform.mm
        PROPERTIES COMPILE_OPTIONS "-fobjc-arc"
    )
endif()

if(_vx_wayland)
    add_dependencies(vnexwin vnexwin_wayland_protocols)
    # wayland-scanner emits C-style casts in generated headers; -Werror -Wold-style-cast otherwise breaks CI.
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU|AppleClang")
        set_source_files_properties(
            ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/wayland/wayland_window.cpp
            ${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/wayland/wayland_platform.cpp
            PROPERTIES COMPILE_OPTIONS "-Wno-old-style-cast"
        )
    endif()
endif()

#==============================================================================
# Includes
#==============================================================================

target_include_directories(vnexwin
    PUBLIC
        $<BUILD_INTERFACE:${VNE_INCLUDE_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)
if(_vx_wayland)
    # Generated protocol: treat as system includes so project clang-tidy header filter skips them.
    target_include_directories(vnexwin SYSTEM PRIVATE ${_wl_gen})
endif()

target_compile_features(vnexwin PUBLIC cxx_std_20)

#==============================================================================
# Dependencies
#==============================================================================

target_link_libraries(vnexwin
    PUBLIC
        vne::common
        vne::logging
    PRIVATE
        vne::xwin::BuildSettings
)
if(TARGET vne::events)
    target_link_libraries(vnexwin PUBLIC vne::events)
endif()

if(_vx_win32)
    target_link_libraries(vnexwin PRIVATE user32 gdi32)
endif()

if(_vx_cocoa)
    target_link_libraries(vnexwin PRIVATE "-framework Cocoa" "-framework QuartzCore")
endif()

if(_vx_uikit)
    target_include_directories(vnexwin PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/platform/uikit)
    target_link_libraries(vnexwin PRIVATE "-framework UIKit" "-framework QuartzCore" "-framework CoreGraphics")
endif()

if(_vx_x11)
    target_link_libraries(vnexwin PRIVATE X11::X11)
    if(TARGET X11::Xrandr)
        target_link_libraries(vnexwin PRIVATE X11::Xrandr)
        set(_vx_xrandr 1)
    else()
        message(STATUS "vne::xwin: XRandR not found - X11 reports a single monitor")
    endif()
    if(TARGET X11::Xext)
        target_link_libraries(vnexwin PRIVATE X11::Xext)
        set(_vx_xsync 1)
    else()
        message(STATUS "vne::xwin: Xext not found - X11 windows resize without compositor synchronization")
    endif()
    if(VNE_XWIN_ENABLE_XCB)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(X11_XCB QUIET x11-xcb)
            if(X11_XCB_FOUND)
                target_link_libraries(vnexwin PRIVATE ${X11_XCB_LIBRARIES})
                target_include_directories(vnexwin PRIVATE ${X11_XCB_INCLUDE_DIRS})
                set(_vx_x11_xcb 1)
            endif()
        endif()
    endif()
endif()

if(_vx_wayland)
    target_link_libraries(vnexwin PRIVATE ${WAYLAND_CLIENT_LIBRARIES} ${XKBCOMMON_LIBRARIES})
    target_include_directories(vnexwin PRIVATE ${WAYLAND_CLIENT_INCLUDE_DIRS} ${XKBCOMMON_INCLUDE_DIRS})
    if(_vx_wayland_cursor)
        target_link_libraries(vnexwin PRIVATE ${WAYLAND_CURSOR_LIBRARIES})
        target_include_directories(vnexwin PRIVATE ${WAYLAND_CURSOR_INCLUDE_DIRS})
    endif()
endif()

if(_vx_wasm)
    if(TARGET emhtml5)
        target_link_libraries(vnexwin PUBLIC emhtml5)
    endif()
    # Emscripten links the whole program with one memory model. A consumer that builds with
    # -pthread gets --shared-memory, and wasm-ld then rejects every object compiled without
    # atomics/bulk-memory. PUBLIC so anything linking vne::xwin agrees on the model rather than
    # failing at link with "--shared-memory is disallowed by <our>.o".
    target_compile_options(vnexwin PUBLIC "SHELL:-pthread")
    target_link_options(vnexwin PUBLIC "SHELL:-pthread")
endif()

if(_vx_android)
    target_link_libraries(vnexwin PRIVATE android log)
endif()

#==============================================================================
# Compile Definitions
#==============================================================================

target_compile_definitions(vnexwin
    PRIVATE
        VNE_XWIN_HAS_NULL=${_vx_null}
        VNE_XWIN_HAS_WIN32=${_vx_win32}
        VNE_XWIN_HAS_COCOA=${_vx_cocoa}
        VNE_XWIN_HAS_X11=${_vx_x11}
        VNE_XWIN_HAS_XRANDR=${_vx_xrandr}
        VNE_XWIN_HAS_X11_XCB=${_vx_x11_xcb}
        VNE_XWIN_HAS_XSYNC=${_vx_xsync}
        VNE_XWIN_HAS_WAYLAND=${_vx_wayland}
        VNE_XWIN_HAS_WAYLAND_CURSOR=${_vx_wayland_cursor}
        VNE_XWIN_HAS_WASM=${_vx_wasm}
        VNE_XWIN_HAS_UIKIT=${_vx_uikit}
        VNE_XWIN_HAS_ANDROID=${_vx_android}
)

#==============================================================================
# IDE / Source Groups
#==============================================================================

source_group(TREE "${VNE_INCLUDE_DIR}/vertexnova/xwin" PREFIX "Header Files"
    FILES ${XWIN_PUBLIC_HEADERS})
set(_xwin_grouped_sources ${XWIN_SOURCES})
list(FILTER _xwin_grouped_sources EXCLUDE REGEX "TARGET_OBJECTS")
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" PREFIX "Source Files"
    FILES ${_xwin_grouped_sources} ${XWIN_PRIVATE_HEADERS})
