#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#==============================================================================

if(NOT TARGET vnexwin)
    return()
endif()

# Load the vne_add_example() helper
include(VneAddExample)

#------------------------------------------------------------------------------
# vne_example_gl - OpenGL on a vne::xwin window.
# The library owns no graphics context; only the examples need one. The shared
# sources hold the IGlContext interface, its factory and the cube renderer; each
# platform adds one backend module under common/gl/ and its VNE_EXAMPLE_GL_* define:
#   Linux   egl/     EGL + OpenGL 3.3 core, X11 and Wayland surfaces
#   macOS   cocoa/   NSOpenGLContext, OpenGL 3.2 core
#   iOS     uikit/   EAGL, OpenGL ES 3 on an overlay view (xwin keeps its CAMetalLayer)
#   Web     web/     WebGL2
#------------------------------------------------------------------------------
set(_VNE_EXAMPLE_GL_SHARED_SOURCES
    common/gl/cube_renderer.cpp
    common/gl/gl_context.cpp
    common/gl/gl_info.cpp
)

# Adds glad::glad for <API> (GL or GLES3) when deps/internal/glad is present.
function(_vne_example_use_glad API)
    if(API STREQUAL "GLES3")
        set(_enable_gl OFF)
        set(_enable_gles3 ON)
    else()
        set(_enable_gl ON)
        set(_enable_gles3 OFF)
    endif()
    include(VneUseDep)
    vne_use_dep(TARGET glad::glad SUBDIR "${VNE_DEPS_INTERNAL_DIR}/glad"
        BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/glad"
        CACHE_VARS GLAD_ENABLE_GL ${_enable_gl} GLAD_ENABLE_GLES3 ${_enable_gles3}
                   GLAD_ENABLE_EGL OFF GLAD_ENABLE_GLX OFF GLAD_INSTALL OFF)
    if(NOT TARGET glad::glad)
        message(STATUS "vne::xwin examples: deps/internal/glad missing - OpenGL examples skipped")
    endif()
endfunction()

if(VNE_TARGET_PLATFORM STREQUAL "Web")
    add_library(vne_example_gl STATIC
        ${_VNE_EXAMPLE_GL_SHARED_SOURCES}
        common/gl/web/webgl_context.cpp
    )
    target_compile_definitions(vne_example_gl PRIVATE VNE_EXAMPLE_GL_WEBGL)
    # The context code is a static library, so every executable that links it needs WebGL2.
    target_link_options(vne_example_gl INTERFACE "SHELL:-sMAX_WEBGL_VERSION=2" "SHELL:-sMIN_WEBGL_VERSION=2")
elseif(VNE_TARGET_PLATFORM MATCHES "^(macOS|iOS)$")
    if(VNE_TARGET_PLATFORM STREQUAL "macOS")
        set(_gl_api GL)
        set(_gl_context common/gl/cocoa/cocoa_gl_context.mm)
        set(_gl_definitions VNE_EXAMPLE_GL_COCOA)
        set(_gl_frameworks "-framework OpenGL" "-framework Cocoa")
    else()
        set(_gl_api GLES3)
        set(_gl_context common/gl/uikit/eagl_context.mm)
        set(_gl_definitions VNE_EXAMPLE_GL_EAGL GLES_SILENCE_DEPRECATION)
        set(_gl_frameworks "-framework OpenGLES" "-framework UIKit" "-framework QuartzCore")
    endif()
    _vne_example_use_glad(${_gl_api})
    if(TARGET glad::glad)
        enable_language(OBJCXX)
        add_library(vne_example_gl STATIC
            ${_VNE_EXAMPLE_GL_SHARED_SOURCES}
            common/gl/apple/main_thread.mm
            ${_gl_context}
        )
        set_source_files_properties(common/gl/apple/main_thread.mm PROPERTIES
            COMPILE_OPTIONS "-fobjc-arc")
        set_source_files_properties(${_gl_context} PROPERTIES
            COMPILE_OPTIONS "-fobjc-arc;-Wno-deprecated-declarations")
        target_compile_definitions(vne_example_gl PRIVATE ${_gl_definitions} GL_SILENCE_DEPRECATION)
        target_link_libraries(vne_example_gl PRIVATE glad::glad ${_gl_frameworks} "-framework CoreFoundation")
    endif()
elseif(VNE_TARGET_PLATFORM STREQUAL "Linux")
    find_package(OpenGL QUIET COMPONENTS EGL)
    if(TARGET OpenGL::EGL)
        _vne_example_use_glad(GL)
    else()
        message(STATUS "vne::xwin examples: EGL missing - OpenGL examples skipped")
    endif()
    if(TARGET OpenGL::EGL AND TARGET glad::glad)
        add_library(vne_example_gl STATIC
            ${_VNE_EXAMPLE_GL_SHARED_SOURCES}
            common/gl/egl/egl_context.cpp
        )
        # EGL's headers never pull in Xlib; only x11_egl_surface.cpp includes it, last.
        target_compile_definitions(vne_example_gl PRIVATE VNE_EXAMPLE_GL_EGL EGL_NO_X11)
        target_link_libraries(vne_example_gl PRIVATE glad::glad OpenGL::EGL)

        find_package(X11 QUIET)
        if(VNE_XWIN_ENABLE_X11 AND X11_FOUND)
            target_sources(vne_example_gl PRIVATE common/gl/egl/x11_egl_surface.cpp)
            target_compile_definitions(vne_example_gl PRIVATE VNE_EXAMPLE_HAS_X11_EGL)
            target_link_libraries(vne_example_gl PRIVATE X11::X11)
        endif()

        if(VNE_XWIN_ENABLE_WAYLAND)
            find_package(PkgConfig QUIET)
            if(PKG_CONFIG_FOUND)
                pkg_check_modules(WAYLAND_EGL QUIET IMPORTED_TARGET wayland-egl wayland-client)
            endif()
            if(TARGET PkgConfig::WAYLAND_EGL)
                target_sources(vne_example_gl PRIVATE
                    common/gl/egl/wayland_egl_surface.cpp
                    common/gl/egl/wayland_frame_pacer.cpp
                )
                target_compile_definitions(vne_example_gl PRIVATE VNE_EXAMPLE_HAS_WAYLAND_EGL)
                target_link_libraries(vne_example_gl PRIVATE PkgConfig::WAYLAND_EGL)
            else()
                message(STATUS "vne::xwin examples: wayland-egl not found - no OpenGL on Wayland")
            endif()
        endif()
    endif()
endif()

if(TARGET vne_example_gl)
    target_link_libraries(vne_example_gl PUBLIC vne::xwin vne::logging)
    target_include_directories(vne_example_gl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    if(TARGET glad::glad)
        # cube_renderer.cpp and clear_pass.cpp include the loader's header.
        target_include_directories(vne_example_gl PUBLIC $<TARGET_PROPERTY:glad::glad,INTERFACE_INCLUDE_DIRECTORIES>)
    endif()
    target_compile_definitions(vne_example_gl PUBLIC VNE_EXAMPLE_HAS_GL)
endif()

#------------------------------------------------------------------------------
# vne_example_common - shared runner runtime compiled once, linked by all examples
#------------------------------------------------------------------------------
add_library(vne_example_common STATIC
    common/example_runner.cpp
    common/window_controls.cpp
    common/clear_pass.cpp
)

target_link_libraries(vne_example_common PUBLIC
    vne::xwin
    vne::logging
    vne::events
)
if(TARGET vne_example_gl)
    target_link_libraries(vne_example_common PUBLIC vne_example_gl)
endif()

# examples/ is the include root, so #include "common/example.h" resolves
target_include_directories(vne_example_common PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(MSVC AND VNE_XWIN_LIB_TYPE STREQUAL "shared")
    target_compile_options(vne_example_common PRIVATE /wd4251 /wd4275)
endif()

#------------------------------------------------------------------------------
# Examples
#------------------------------------------------------------------------------
# Window features
add_subdirectory(01_hello_xwin)
add_subdirectory(02_xwin_events)
add_subdirectory(03_window_state)
add_subdirectory(04_multi_window)
add_subdirectory(05_monitors)
add_subdirectory(06_clipboard)
add_subdirectory(07_native_handle)
add_subdirectory(08_window_icon)
add_subdirectory(09_window_options)
# Rendering with OpenGL
if(TARGET vne_example_gl)
    add_subdirectory(10_gl_cube)
    add_subdirectory(11_gl_multi_viewport)
    add_subdirectory(12_gl_multi_window)
    add_subdirectory(13_gl_transparent)
    add_subdirectory(14_gl_render_thread)
    # On mobile the system decides the size of the window, and there is no cursor to disable.
    if(NOT VNE_TARGET_PLATFORM MATCHES "^(iOS|visionOS|Android)$")
        add_subdirectory(15_gl_resize_canvas)
        add_subdirectory(16_gl_mouse_look)
    endif()
endif()
