#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   February 2026
#
# Autodoc:   yes
#==============================================================================

if(NOT TARGET vnexwin)
    return()
endif()

include(VneXwinTestHelpers)

# The Cocoa tests are Objective-C++. The language is enabled for the library in its own directory only.
if(APPLE)
    enable_language(OBJCXX)
endif()

#==============================================================================
# Test executables
#==============================================================================
# A test file is named after the source file it covers, and its suite after the class.
#
#   vnexwin_tests           public API and exported classes, linked against vnexwin. No display. Includes the
#                           window_host.h functions, which are built on every platform.
#   vnexwin_internal_tests  classes the shared library does not export. No display.
#   vnexwin_<backend>_tests one per native backend of this build (x11, wayland, win32, cocoa, uikit, web).
#                           CTest label "display-<backend>": ctest -L x11 runs one, ctest -LE display none.

get_target_property(_vnexwin_defs vnexwin COMPILE_DEFINITIONS)
set(_vx_test_x11 OFF)
if("VNE_XWIN_HAS_X11=1" IN_LIST _vnexwin_defs)
    find_package(X11 REQUIRED)
    set(_vx_test_x11 ON)
endif()

#------------------------------------------------------------------------------
# vnexwin_tests
#------------------------------------------------------------------------------
add_executable(vnexwin_tests
    event_emitter_test.cpp
    input_mapping_test.cpp
    null_platform_test.cpp
    null_window_test.cpp
    window_test.cpp
    time_step_test.cpp
    window_factory_test.cpp
    window_host_test.cpp
    window_manager_test.cpp
)
# Tests call vne::events directly; link the same vneevents module vnexwin uses so that the
# EventManager / Input singletons are not duplicated inside the test exe on Windows DLL builds.
target_link_libraries(vnexwin_tests PRIVATE vne::xwin vne::events)
target_compile_definitions(vnexwin_tests PRIVATE VNE_TEST_BACKEND=eNullWindow)
vne_xwin_add_tests(vnexwin_tests)

#------------------------------------------------------------------------------
# vnexwin_internal_tests
#------------------------------------------------------------------------------
# Compiles the platform-neutral sources itself instead of linking vnexwin, which hides these classes.
# No VNE_XWIN_HAS_* is defined here, so WindowFactory offers the null backend only.
set(_vx_src ${VNE_SRC_DIR}/vertexnova/xwin)
add_executable(vnexwin_internal_tests
    input_mapping_utils_test.cpp
    web_map_key_test.cpp
    window_controller_test.cpp
    window_registry_test.cpp
    ${_vx_src}/common/window_controller.cpp
    ${_vx_src}/common/window_registry.cpp
    ${_vx_src}/event_emitter.cpp
    ${_vx_src}/input_mapping.cpp
    ${_vx_src}/platform/null/null_platform.cpp
    ${_vx_src}/platform/null/null_window.cpp
    ${_vx_src}/platform/web/web_map_key.cpp
    ${_vx_src}/window.cpp
    ${_vx_src}/window_factory.cpp
    ${_vx_src}/window_manager.cpp
    ${_vx_src}/xwin_version.cpp
)
if(_vx_test_x11)
    target_sources(vnexwin_internal_tests PRIVATE
        x11_text_test.cpp
        ${_vx_src}/platform/linux/x11/x11_text.cpp
    )
endif()
target_include_directories(vnexwin_internal_tests PRIVATE ${_vx_src} ${VNE_XWIN_GENERATED_DIR})
target_link_libraries(vnexwin_internal_tests PRIVATE vne::common vne::logging vne::events)
vne_xwin_add_tests(vnexwin_internal_tests)

#------------------------------------------------------------------------------
# vnexwin_<backend>_tests
#------------------------------------------------------------------------------
# The shared contract in window_test.cpp, plus the tests of that backend alone.
# CUSTOM_MAIN: the sources include their own main() (the iOS test host).
function(vne_xwin_add_backend_tests backend api)
    cmake_parse_arguments(ARG "CUSTOM_MAIN" "" "" ${ARGN})
    if(NOT "VNE_XWIN_HAS_${backend}=1" IN_LIST _vnexwin_defs)
        return()
    endif()
    string(TOLOWER ${backend} _name)
    set(_target vnexwin_${_name}_tests)
    add_executable(${_target} window_test.cpp ${ARG_UNPARSED_ARGUMENTS})
    target_compile_definitions(${_target} PRIVATE VNE_TEST_BACKEND=${api})
    target_link_libraries(${_target} PRIVATE vne::xwin vne::events)
    if(ARG_CUSTOM_MAIN)
        vne_xwin_add_tests(${_target} BACKEND ${_name} CUSTOM_MAIN)
    else()
        vne_xwin_add_tests(${_target} BACKEND ${_name})
    endif()
endfunction()

vne_xwin_add_backend_tests(X11 eX11Window x11_platform_test.cpp x11_window_test.cpp)
if(TARGET vnexwin_x11_tests)
    target_include_directories(vnexwin_x11_tests PRIVATE ${X11_INCLUDE_DIR})
    target_link_libraries(vnexwin_x11_tests PRIVATE ${X11_LIBRARIES})
endif()

vne_xwin_add_backend_tests(WAYLAND eWaylandWindow wayland_window_test.cpp)
if(TARGET vnexwin_wayland_tests)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(VNE_TEST_WAYLAND REQUIRED IMPORTED_TARGET wayland-client)
    target_link_libraries(vnexwin_wayland_tests PRIVATE PkgConfig::VNE_TEST_WAYLAND)
endif()

vne_xwin_add_backend_tests(WIN32 eWin32Window win32_window_test.cpp)
vne_xwin_add_backend_tests(COCOA eCocoaWindow cocoa_platform_test.mm cocoa_window_test.mm)
if(TARGET vnexwin_cocoa_tests)
    set_source_files_properties(cocoa_platform_test.mm cocoa_window_test.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(vnexwin_cocoa_tests PRIVATE "-framework AppKit" "-framework CoreGraphics")
endif()

vne_xwin_add_backend_tests(UIKIT eIosUikitWindow uikit_platform_test.mm uikit_window_test.mm uikit/uikit_test_main.mm
    CUSTOM_MAIN)
if(TARGET vnexwin_uikit_tests)
    set_source_files_properties(uikit_platform_test.mm uikit_window_test.mm uikit/uikit_test_main.mm
        PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(vnexwin_uikit_tests PRIVATE "-framework UIKit" "-framework QuartzCore")
endif()

vne_xwin_add_backend_tests(WEB eWebWindow web_window_test.cpp)

#------------------------------------------------------------------------------
# vnexwin_package_test
#------------------------------------------------------------------------------
# Installs the library and builds package/ against it with find_package(VneXwin). An instrumented library needs a program
# with the same instrumentation, so those builds leave it out.
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR AND NOT CMAKE_CROSSCOMPILING AND NOT IOS
        AND NOT ENABLE_COVERAGE AND NOT ENABLE_ASAN)
    add_test(NAME vnexwin_package_test
        COMMAND ${CMAKE_COMMAND}
            "-DBUILD_DIR=${CMAKE_BINARY_DIR}"
            "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/package"
            "-DCONFIG=$<CONFIG>"
            "-DGENERATOR=${CMAKE_GENERATOR}"
            "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}"
            "-DC_COMPILER=${CMAKE_C_COMPILER}"
            "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
            "-DCXX_FLAGS=${CMAKE_CXX_FLAGS}"
            "-DCMAKE_CTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/package/run_package_test.cmake")
    set_tests_properties(vnexwin_package_test PROPERTIES TIMEOUT 300)
endif()
