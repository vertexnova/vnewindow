#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#==============================================================================

if(NOT TARGET vnexwin)
    return()
endif()

# Load the vne_add_example() helper
include(${PROJECT_SOURCE_DIR}/cmake/VneAddExample.cmake)

#------------------------------------------------------------------------------
# vne_example_gl - OpenGL 3.3 (Linux, EGL) or ES 3.0 (web) on a vne::xwin window.
# The library owns no graphics context; only the examples need this.
#------------------------------------------------------------------------------
if(VNE_TARGET_PLATFORM STREQUAL "Web")
    add_library(vne_example_gl STATIC
        common/gl/cube_renderer.cpp
        common/gl/webgl_context.cpp
    )
    # The context code is a static library, so every executable that links it needs WebGL2.
    target_link_options(vne_example_gl INTERFACE "SHELL:-sMAX_WEBGL_VERSION=2" "SHELL:-sMIN_WEBGL_VERSION=2")
elseif(VNE_TARGET_PLATFORM STREQUAL "Linux")
    find_package(OpenGL QUIET COMPONENTS EGL)
    if(TARGET OpenGL::EGL)
        include(VneUseDep)
        vne_use_dep(TARGET glad::glad SUBDIR "${VNE_DEPS_INTERNAL_DIR}/glad"
            BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/glad"
            CACHE_VARS GLAD_ENABLE_GL ON GLAD_ENABLE_EGL OFF GLAD_ENABLE_GLX OFF GLAD_INSTALL OFF)
    endif()
    if(TARGET glad::glad)
        add_library(vne_example_gl STATIC
            common/gl/cube_renderer.cpp
            common/gl/egl_context.cpp
        )
        target_link_libraries(vne_example_gl PRIVATE glad::glad OpenGL::EGL)

        find_package(X11 QUIET)
        if(VNE_XWIN_ENABLE_X11 AND X11_FOUND)
            target_compile_definitions(vne_example_gl PRIVATE VNE_EXAMPLE_HAS_X11_EGL)
            target_link_libraries(vne_example_gl PRIVATE X11::X11)
        else()
            target_compile_definitions(vne_example_gl PRIVATE EGL_NO_X11)
        endif()

        if(VNE_XWIN_ENABLE_WAYLAND)
            find_package(PkgConfig QUIET)
            if(PKG_CONFIG_FOUND)
                pkg_check_modules(WAYLAND_EGL QUIET IMPORTED_TARGET wayland-egl wayland-client)
            endif()
            if(TARGET PkgConfig::WAYLAND_EGL)
                target_compile_definitions(vne_example_gl PRIVATE VNE_EXAMPLE_HAS_WAYLAND_EGL)
                target_link_libraries(vne_example_gl PRIVATE PkgConfig::WAYLAND_EGL)
            else()
                message(STATUS "vne::xwin examples: wayland-egl not found - no OpenGL on Wayland")
            endif()
        endif()
    else()
        message(STATUS "vne::xwin examples: EGL or deps/internal/glad missing - OpenGL examples skipped")
    endif()
endif()

if(TARGET vne_example_gl)
    target_link_libraries(vne_example_gl PUBLIC vne::xwin vne::logging)
    target_include_directories(vne_example_gl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    if(TARGET glad::glad)
        # cube_renderer.cpp and window_painter.cpp include the loader's header.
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
    common/window_painter.cpp
)

target_link_libraries(vne_example_common PUBLIC
    vne::xwin
    vne::logging
    vne::events
)
if(TARGET vne_example_gl)
    target_link_libraries(vne_example_common PUBLIC vne_example_gl)
endif()

# examples/ is the include root so #include "common/example_base.h" works
target_include_directories(vne_example_common PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(MSVC AND TARGET vnexwin)
    get_target_property(_vx_rt_type vnexwin TYPE)
    if(_vx_rt_type STREQUAL "SHARED_LIBRARY")
        target_compile_options(vne_example_common PRIVATE /wd4251 /wd4275)
    endif()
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
# Rendering with OpenGL
if(TARGET vne_example_gl)
    add_subdirectory(08_gl_cube)
    add_subdirectory(09_gl_multi_viewport)
    add_subdirectory(10_gl_multi_window)
    add_subdirectory(11_gl_transparent)
endif()
add_subdirectory(12_window_icon)
# On mobile the system decides the size of the window, so there is nothing to resize.
if(NOT VNE_TARGET_PLATFORM MATCHES "^(iOS|visionOS|Android)$")
    add_subdirectory(13_window_resize)
endif()
add_subdirectory(14_window_options)
# On the web, WebGL on another thread needs the canvas handed over to it, which this example does not do.
if(TARGET vne_example_gl AND NOT VNE_TARGET_PLATFORM STREQUAL "Web")
    add_subdirectory(15_gl_render_thread)
endif()
