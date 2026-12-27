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

#==============================================================================
# Setup Google Test
#==============================================================================
if(EXISTS "${PROJECT_SOURCE_DIR}/deps/external/googletest/CMakeLists.txt")
    message(STATUS "Using Google Test from deps/external/googletest (v1.17.0)")
    add_subdirectory(${PROJECT_SOURCE_DIR}/deps/external/googletest ${CMAKE_BINARY_DIR}/deps/external/googletest)
    set(GTEST_LIBRARIES gtest_main gmock)
    set(GTEST_INCLUDE_DIRS
        ${PROJECT_SOURCE_DIR}/deps/external/googletest/googletest/include
        ${PROJECT_SOURCE_DIR}/deps/external/googletest/googlemock/include
    )
else()
    find_package(GTest QUIET)
    if(GTest_FOUND)
        message(STATUS "Using system Google Test")
        set(GTEST_LIBRARIES GTest::gtest_main GTest::gmock)
        set(GTEST_INCLUDE_DIRS "")
    else()
        message(STATUS "deps/external/googletest not found, using FetchContent")
        include(FetchContent)
        FetchContent_Declare(
            googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG        v1.17.0
        )
        FetchContent_MakeAvailable(googletest)
        set(GTEST_LIBRARIES gtest_main gmock)
        set(GTEST_INCLUDE_DIRS ${googletest_SOURCE_DIR}/googletest/include ${googletest_SOURCE_DIR}/googlemock/include)
    endif()
endif()

include(GoogleTest)

#==============================================================================
# Test executables
#==============================================================================
# A test file is named after the source file it covers, and its suite after the class.
#
#   vnexwin_tests           public API and exported classes, linked against vnexwin. No display.
#   vnexwin_internal_tests  classes the shared library does not export. No display.
#   vnexwin_<backend>_tests one per native backend of this build (x11, wayland, win32, cocoa, wasm).
#                           CTest label "display-<backend>": ctest -L x11 runs one, ctest -LE display none.

get_target_property(_vnexwin_defs vnexwin COMPILE_DEFINITIONS)
set(_vx_test_x11 OFF)
if("VNE_XWIN_HAS_X11=1" IN_LIST _vnexwin_defs)
    find_package(X11 REQUIRED)
    set(_vx_test_x11 ON)
endif()

# The other executables run under Node.js, which has no page, so the web backend needs a browser.
function(vne_xwin_add_browser_test target)
    set(VNE_XWIN_TEST_BROWSER "" CACHE STRING
        "Chrome or Chromium executable that runs vnexwin_wasm_tests (empty = build it only)")
    target_link_options(${target} PRIVATE
        "SHELL:--pre-js \"${CMAKE_CURRENT_SOURCE_DIR}/web/report_to_runner.js\"" -sEXIT_RUNTIME=1)
    set_target_properties(${target} PROPERTIES
        SUFFIX ".html"
        LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/web/report_to_runner.js")
    if(VNE_XWIN_TEST_BROWSER)
        if(CMAKE_HOST_WIN32)
            message(FATAL_ERROR "VNE_XWIN_TEST_BROWSER needs a Linux or macOS host: "
                "tests/web/run_in_browser.py uses POSIX pipes and process groups. Leave it empty on Windows.")
        endif()
        find_package(Python3 REQUIRED COMPONENTS Interpreter)
        add_test(NAME ${target}
            COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/web/run_in_browser.py
                ${VNE_XWIN_TEST_BROWSER} $<TARGET_FILE:${target}>)
        set_tests_properties(${target} PROPERTIES LABELS display-wasm TIMEOUT 90)
    endif()
endfunction()

# Settings every test executable needs, and one CTest entry per test case.
function(vne_xwin_add_tests target)
    cmake_parse_arguments(ARG "" "BACKEND" "" ${ARGN})

    target_include_directories(${target}
        PRIVATE
            ${GTEST_INCLUDE_DIRS}
            ${CMAKE_CURRENT_SOURCE_DIR}
            ${VNE_INCLUDE_DIR}
            ${VNE_SRC_DIR}
    )
    target_link_libraries(${target} PRIVATE ${GTEST_LIBRARIES})
    if(IOS)
        # iOS simulator install requires a bundle identifier for app targets; it may not contain "_".
        string(REPLACE "_" "-" _bundle_suffix ${target})
        set_target_properties(${target} PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_GUI_IDENTIFIER "com.vertexnova.vnewindow.${_bundle_suffix}"
            XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "com.vertexnova.vnewindow.${_bundle_suffix}"
        )
    endif()
    # MSVC flags std::getenv() as unsafe (C4996), which is an error with WARNINGS_AS_ERRORS.
    if(MSVC)
        target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    # Shared build + MSVC: STL in headers from exported types (same pattern as vneio tests).
    if(MSVC AND VNE_XWIN_LIB_TYPE STREQUAL "shared")
        target_compile_options(${target} PRIVATE /wd4251 /wd4275)
    endif()

    if(VNE_XWIN_LIB_TYPE STREQUAL "shared")
        set(_rpaths "")
        foreach(_library vneevents vnelogging vnexwin)
            if(TARGET ${_library})
                if(WIN32)
                    add_custom_command(TARGET ${target} POST_BUILD
                        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                            $<TARGET_FILE:${_library}>
                            $<TARGET_FILE_DIR:${target}>
                        VERBATIM)
                else()
                    list(APPEND _rpaths "$<TARGET_FILE_DIR:${_library}>")
                endif()
            endif()
        endforeach()
        if(_rpaths)
            set_target_properties(${target} PROPERTIES BUILD_RPATH "${_rpaths}")
        endif()
    endif()

    if(EMSCRIPTEN AND ARG_BACKEND)
        vne_xwin_add_browser_test(${target})
    elseif(CMAKE_CROSSCOMPILING)
        add_test(NAME ${target} COMMAND ${target})
    elseif(ARG_BACKEND)
        # The prefix tells the shared WindowTest cases apart. One at a time: they share one display.
        gtest_discover_tests(${target}
            TEST_PREFIX "${ARG_BACKEND}."
            DISCOVERY_MODE PRE_TEST
            PROPERTIES LABELS display-${ARG_BACKEND} RUN_SERIAL TRUE)
    else()
        gtest_discover_tests(${target} DISCOVERY_MODE PRE_TEST)
    endif()
endfunction()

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
    wasm_map_key_test.cpp
    window_controller_test.cpp
    window_registry_test.cpp
    ${_vx_src}/common/window_controller.cpp
    ${_vx_src}/common/window_registry.cpp
    ${_vx_src}/event_emitter.cpp
    ${_vx_src}/input_mapping.cpp
    ${_vx_src}/platform/null/null_platform.cpp
    ${_vx_src}/platform/null/null_window.cpp
    ${_vx_src}/platform/wasm/wasm_map_key.cpp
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
target_include_directories(vnexwin_internal_tests PRIVATE ${_vx_src})
target_link_libraries(vnexwin_internal_tests PRIVATE vne::common vne::logging vne::events)
vne_xwin_add_tests(vnexwin_internal_tests)

#------------------------------------------------------------------------------
# vnexwin_<backend>_tests
#------------------------------------------------------------------------------
# The shared contract in window_test.cpp, plus the tests of that backend alone.
function(vne_xwin_add_backend_tests backend api)
    if(NOT "VNE_XWIN_HAS_${backend}=1" IN_LIST _vnexwin_defs)
        return()
    endif()
    string(TOLOWER ${backend} _name)
    set(_target vnexwin_${_name}_tests)
    add_executable(${_target} window_test.cpp ${ARGN})
    target_compile_definitions(${_target} PRIVATE VNE_TEST_BACKEND=${api})
    target_link_libraries(${_target} PRIVATE vne::xwin vne::events)
    vne_xwin_add_tests(${_target} BACKEND ${_name})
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
vne_xwin_add_backend_tests(COCOA eCocoaWindow)
vne_xwin_add_backend_tests(WASM eWasmWindow wasm_window_test.cpp)
