#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# GoogleTest and the functions that set up the test programs of tests/CMakeLists.txt, which includes this module.
#
# Defines:
#   vne_xwin_add_tests(<target> [BACKEND <name>] [CUSTOM_MAIN])  common setup of a test executable and its CTest entries
#   vne_xwin_add_simulator_test(<target>)          runs an iOS test bundle in the Simulator (VNE_XWIN_TEST_SIMULATOR)
#   vne_xwin_add_browser_test(<target>)            runs a web test in Chrome (VNE_XWIN_TEST_BROWSER)
# Sets:   GTEST_LIBRARIES, GTEST_INCLUDE_DIRS

# =============================================================================
# GoogleTest: deps/external, then a system copy, then a download
# =============================================================================
set(INSTALL_GTEST OFF CACHE BOOL "GoogleTest is not part of the installed package" FORCE)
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

# Added after the other dependencies, so its targets get the wasm memory model here.
vne_xwin_align_wasm_memory_model(gtest gtest_main gmock gmock_main)

include(GoogleTest)

# =============================================================================
# Functions
# =============================================================================
# The other executables run under Node.js, which has no page, so the web backend needs a browser.
function(vne_xwin_add_browser_test target)
    set(VNE_XWIN_TEST_BROWSER "" CACHE STRING
        "Chrome or Chromium executable that runs vnexwin_web_tests (empty = build it only)")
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
        set_tests_properties(${target} PROPERTIES LABELS display-web TIMEOUT 90)
    endif()
endfunction()

# An iOS executable cannot run on the build machine. tests/uikit/run_in_simulator.py installs and starts it in the
# Simulator and returns its result. Without a device (VNE_XWIN_TEST_SIMULATOR empty) the tests are only built.
# <name> is a simulator name or UDID, or "auto".
function(vne_xwin_add_simulator_test target)
    cmake_parse_arguments(ARG "CUSTOM_MAIN" "" "" ${ARGN})
    set(VNE_XWIN_TEST_SIMULATOR "" CACHE STRING
        "iOS Simulator (name, UDID or auto) that runs the iOS test bundles (empty = build them only)")
    if(NOT VNE_XWIN_TEST_SIMULATOR)
        return()
    endif()
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    get_target_property(_bundle_id ${target} XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER)
    set(_mode "")
    if(NOT ARG_CUSTOM_MAIN)
        set(_mode --spawn)  # A plain gtest_main executable: no UIKit application to start
    endif()
    add_test(NAME ${target}
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/uikit/run_in_simulator.py
            ${VNE_XWIN_TEST_SIMULATOR} $<TARGET_BUNDLE_DIR:${target}> ${_bundle_id} ${_mode})
    set_tests_properties(${target} PROPERTIES TIMEOUT 900 RUN_SERIAL TRUE)
endfunction()

# Settings every test executable needs, and one CTest entry per test case.
# CUSTOM_MAIN: the target has its own main() (the iOS test host), so gtest_main is not linked.
function(vne_xwin_add_tests target)
    cmake_parse_arguments(ARG "CUSTOM_MAIN" "BACKEND" "" ${ARGN})

    target_include_directories(${target}
        PRIVATE
            ${GTEST_INCLUDE_DIRS}
            ${CMAKE_CURRENT_SOURCE_DIR}
            ${VNE_INCLUDE_DIR}
            ${VNE_SRC_DIR}
    )
    set(_gtest_libraries ${GTEST_LIBRARIES})
    if(ARG_CUSTOM_MAIN)
        list(FILTER _gtest_libraries EXCLUDE REGEX "gtest_main$")
    endif()
    target_link_libraries(${target} PRIVATE ${_gtest_libraries})
    if(IOS)
        # iOS simulator install requires a bundle identifier for app targets; it may not contain "_".
        string(REPLACE "_" "-" _bundle_suffix ${target})
        # The static library's frameworks do not reach the test executable.
        target_link_libraries(${target} PRIVATE "-framework Foundation" "-framework UIKit")
        set_target_properties(${target} PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_GUI_IDENTIFIER "com.vertexnova.vnewindow.${_bundle_suffix}"
            XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "com.vertexnova.vnewindow.${_bundle_suffix}"
        )
        if(ARG_CUSTOM_MAIN)
            set_target_properties(${target} PROPERTIES
                MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/uikit/Info.plist.in")
        endif()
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
    elseif(IOS)
        if(ARG_CUSTOM_MAIN)
            vne_xwin_add_simulator_test(${target} CUSTOM_MAIN)
        else()
            vne_xwin_add_simulator_test(${target})
        endif()
        if(ARG_BACKEND AND TEST ${target})
            set_tests_properties(${target} PROPERTIES LABELS display-${ARG_BACKEND})
        endif()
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
