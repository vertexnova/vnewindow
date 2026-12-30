#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Native backends of vnexwin, one section each: platform check, packages, sources, link libraries and flags.
# To add a backend, add its option to VneXwinOptions.cmake, a section here, and its name to the list at the end.
#
# Included from src/vertexnova/xwin/CMakeLists.txt after the target is created, so that relative paths start there and
# imported targets and source-file properties stay in that directory scope. The null backend is always built and
# listed there with the shared sources.
#
# Reads:  the vnexwin target, VNE_TARGET_PLATFORM, VNE_XWIN_ENABLE_*
# Sets:   VNE_XWIN_HAS_<feature>=0|1 as private compile definitions of vnexwin

# =============================================================================
# Win32
# =============================================================================
if(WIN32 AND VNE_XWIN_ENABLE_WIN32)
    set(_vnexwin_has_WIN32 1)
    target_sources(vnexwin PRIVATE
        platform/win32/win32_window.cpp
        platform/win32/win32_platform.cpp
        platform/win32/win32_map_key.cpp
    )
    target_link_libraries(vnexwin PRIVATE user32 gdi32)
endif()

# =============================================================================
# Cocoa (macOS) and UIKit (iOS, visionOS)
# =============================================================================
set(_vnexwin_objc_sources "")
if(APPLE)
    if(IOS OR CMAKE_SYSTEM_NAME MATCHES "^(iOS|visionOS)$")
        if(VNE_XWIN_ENABLE_UIKIT)
            set(_vnexwin_has_UIKIT 1)
            set(_vnexwin_objc_sources
                platform/uikit/uikit_window.mm
                platform/uikit/uikit_platform.mm
                platform/cocoa/cocoa_map_key.mm
            )
            target_include_directories(vnexwin PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/platform/uikit)
            target_link_libraries(vnexwin PRIVATE
                "-framework UIKit" "-framework QuartzCore" "-framework CoreGraphics")
        endif()
    elseif(VNE_XWIN_ENABLE_COCOA)
        set(_vnexwin_has_COCOA 1)
        set(_vnexwin_objc_sources
            platform/cocoa/cocoa_window.mm
            platform/cocoa/cocoa_platform.mm
            platform/cocoa/cocoa_map_key.mm
        )
        target_link_libraries(vnexwin PRIVATE "-framework Cocoa" "-framework QuartzCore")
    endif()
endif()
if(_vnexwin_objc_sources)
    enable_language(OBJCXX)
    target_sources(vnexwin PRIVATE ${_vnexwin_objc_sources})
    set_source_files_properties(${_vnexwin_objc_sources} PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
endif()

# =============================================================================
# X11 (Linux)
# =============================================================================
set(_vnexwin_is_linux OFF)
if(UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN)
    set(_vnexwin_is_linux ON)
endif()

if(_vnexwin_is_linux AND VNE_XWIN_ENABLE_X11)
    find_package(X11 QUIET)
    if(NOT X11_FOUND)
        message(STATUS "vne::xwin: X11 not found - X11 backend disabled")
    endif()
endif()

if(_vnexwin_is_linux AND VNE_XWIN_ENABLE_X11 AND X11_FOUND)
    set(_vnexwin_has_X11 1)
    target_sources(vnexwin PRIVATE
        platform/linux/x11/x11_window.cpp
        platform/linux/x11/x11_platform.cpp
        platform/linux/x11/x11_map_key.cpp
        platform/linux/x11/x11_text.cpp
    )
    target_link_libraries(vnexwin PRIVATE X11::X11)

    if(TARGET X11::Xrandr)
        set(_vnexwin_has_XRANDR 1)
        target_link_libraries(vnexwin PRIVATE X11::Xrandr)
    else()
        message(STATUS "vne::xwin: XRandR not found - X11 reports a single monitor")
    endif()

    if(TARGET X11::Xext)
        set(_vnexwin_has_XSYNC 1)
        target_link_libraries(vnexwin PRIVATE X11::Xext)
    else()
        message(STATUS "vne::xwin: Xext not found - X11 windows resize without compositor synchronization")
    endif()

    if(VNE_XWIN_ENABLE_XCB)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(X11_XCB QUIET x11-xcb)
        endif()
        if(PkgConfig_FOUND AND X11_XCB_FOUND)
            set(_vnexwin_has_X11_XCB 1)
            target_link_libraries(vnexwin PRIVATE ${X11_XCB_LIBRARIES})
            target_include_directories(vnexwin PRIVATE ${X11_XCB_INCLUDE_DIRS})
        endif()
    endif()
endif()

# =============================================================================
# Wayland (Linux, opt-in)
# =============================================================================
if(_vnexwin_is_linux AND VNE_XWIN_ENABLE_WAYLAND)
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
            set(_vnexwin_has_WAYLAND 1)
        else()
            message(STATUS "vne::xwin: wayland-client or xkbcommon not found - Wayland backend disabled")
        endif()
    else()
        message(STATUS "vne::xwin: wayland-protocols or wayland-scanner missing - Wayland backend disabled")
    endif()
endif()

if(_vnexwin_has_WAYLAND)
    # Client header and glue for each protocol, named after its XML file.
    set(_wl_gen "${CMAKE_CURRENT_BINARY_DIR}/generated/wayland")
    set(_wl_protocol_files "")
    foreach(_wl_xml
            stable/xdg-shell/xdg-shell.xml
            unstable/pointer-constraints/pointer-constraints-unstable-v1.xml
            unstable/relative-pointer/relative-pointer-unstable-v1.xml)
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
    endforeach()
    # The generated code is C and gets a target of its own, away from the project's C++ warnings.
    add_library(vnexwin_wayland_protocols OBJECT ${_wl_protocol_files})
    set_target_properties(vnexwin_wayland_protocols PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(vnexwin_wayland_protocols PRIVATE ${WAYLAND_CLIENT_INCLUDE_DIRS})

    target_sources(vnexwin PRIVATE
        platform/linux/wayland/wayland_window.cpp
        platform/linux/wayland/wayland_platform.cpp
        platform/linux/wayland/wayland_map_key.cpp
        $<TARGET_OBJECTS:vnexwin_wayland_protocols>
    )
    add_dependencies(vnexwin vnexwin_wayland_protocols)
    # Generated protocol: treat as system includes so project clang-tidy header filter skips them.
    target_include_directories(vnexwin SYSTEM PRIVATE ${_wl_gen})
    target_include_directories(vnexwin PRIVATE ${WAYLAND_CLIENT_INCLUDE_DIRS} ${XKBCOMMON_INCLUDE_DIRS})
    target_link_libraries(vnexwin PRIVATE ${WAYLAND_CLIENT_LIBRARIES} ${XKBCOMMON_LIBRARIES})
    # wayland-scanner emits C-style casts in generated headers; -Werror -Wold-style-cast otherwise breaks CI.
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU|AppleClang")
        set_source_files_properties(
            platform/linux/wayland/wayland_window.cpp
            platform/linux/wayland/wayland_platform.cpp
            PROPERTIES COMPILE_OPTIONS "-Wno-old-style-cast"
        )
    endif()

    pkg_check_modules(WAYLAND_CURSOR QUIET wayland-cursor)
    if(WAYLAND_CURSOR_FOUND)
        set(_vnexwin_has_WAYLAND_CURSOR 1)
        target_link_libraries(vnexwin PRIVATE ${WAYLAND_CURSOR_LIBRARIES})
        target_include_directories(vnexwin PRIVATE ${WAYLAND_CURSOR_INCLUDE_DIRS})
    else()
        message(STATUS "vne::xwin: wayland-cursor not found - no cursor control on Wayland")
    endif()
endif()

# =============================================================================
# Web (Emscripten)
# =============================================================================
if(CMAKE_SYSTEM_NAME STREQUAL "Emscripten" AND VNE_XWIN_ENABLE_WEB)
    set(_vnexwin_has_WEB 1)
    target_sources(vnexwin PRIVATE
        platform/web/web_window.cpp
        platform/web/web_map_key.cpp
        platform/web/web_platform.cpp
    )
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

# =============================================================================
# Android
# =============================================================================
if(ANDROID AND VNE_XWIN_ENABLE_ANDROID)
    set(_vnexwin_has_ANDROID 1)
    target_sources(vnexwin PRIVATE
        platform/android/android_window.cpp
        platform/android/android_platform.cpp
    )
    target_link_libraries(vnexwin PRIVATE android log)
endif()

# =============================================================================
# VNE_XWIN_HAS_* definitions
# =============================================================================
if(VNE_XWIN_ENABLE_NULL)
    set(_vnexwin_has_NULL 1)
endif()
foreach(_vnexwin_feature IN ITEMS
        NULL WIN32 COCOA UIKIT X11 XRANDR X11_XCB XSYNC WAYLAND WAYLAND_CURSOR WEB ANDROID)
    if(NOT _vnexwin_has_${_vnexwin_feature})
        set(_vnexwin_has_${_vnexwin_feature} 0)
    endif()
    target_compile_definitions(vnexwin PRIVATE
        VNE_XWIN_HAS_${_vnexwin_feature}=${_vnexwin_has_${_vnexwin_feature}})
endforeach()
