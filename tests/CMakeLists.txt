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
#   vnexwin_display_tests   the real backends of this build. CTest label "display".

get_target_property(_vnexwin_defs vnexwin COMPILE_DEFINITIONS)
set(_vx_test_x11 OFF)
if("VNE_XWIN_HAS_X11=1" IN_LIST _vnexwin_defs)
    find_package(X11 REQUIRED)
    set(_vx_test_x11 ON)
endif()

# Settings every test executable needs, and one CTest entry per test case.
function(vne_xwin_add_tests target)
    cmake_parse_arguments(ARG "" "LABEL" "" ${ARGN})

    target_include_directories(${target}
        PRIVATE
            ${GTEST_INCLUDE_DIRS}
            ${CMAKE_CURRENT_SOURCE_DIR}
            ${VNE_INCLUDE_DIR}
            ${VNE_SRC_DIR}
    )
    target_link_libraries(${target} PRIVATE ${GTEST_LIBRARIES})
    if(IOS)
        # iOS simulator install requires a bundle identifier for app targets.
        set_target_properties(${target} PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_GUI_IDENTIFIER "com.vertexnova.vnewindow.${target}"
            XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "com.vertexnova.vnewindow.${target}"
        )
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

    if(CMAKE_CROSSCOMPILING)
        add_test(NAME ${target} COMMAND ${target})
        if(ARG_LABEL)
            set_tests_properties(${target} PROPERTIES LABELS ${ARG_LABEL})
        endif()
    elseif(ARG_LABEL)
        # One at a time: they share one display.
        gtest_discover_tests(${target} NO_PRETTY_VALUES DISCOVERY_MODE PRE_TEST PROPERTIES LABELS ${ARG_LABEL} RUN_SERIAL TRUE)
    else()
        gtest_discover_tests(${target} NO_PRETTY_VALUES DISCOVERY_MODE PRE_TEST)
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
    time_step_test.cpp
    window_factory_test.cpp
    window_manager_test.cpp
)
# Tests call vne::events directly; link the same vneevents module vnexwin uses so that the
# EventManager / Input singletons are not duplicated inside the test exe on Windows DLL builds.
target_link_libraries(vnexwin_tests PRIVATE vne::xwin vne::events)
vne_xwin_add_tests(vnexwin_tests)

#------------------------------------------------------------------------------
# vnexwin_internal_tests
#------------------------------------------------------------------------------
# Compiles the platform-neutral sources itself instead of linking vnexwin, which hides these classes.
# No VNE_XWIN_HAS_* is defined here, so WindowFactory offers the null backend only.
set(_vx_src ${VNE_SRC_DIR}/vertexnova/xwin)
add_executable(vnexwin_internal_tests
    window_controller_test.cpp
    window_registry_test.cpp
    ${_vx_src}/common/window_controller.cpp
    ${_vx_src}/common/window_registry.cpp
    ${_vx_src}/event_emitter.cpp
    ${_vx_src}/input_mapping.cpp
    ${_vx_src}/platform/null/null_platform.cpp
    ${_vx_src}/platform/null/null_window.cpp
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
# vnexwin_display_tests
#------------------------------------------------------------------------------
if(NOT CMAKE_CROSSCOMPILING)
    add_executable(vnexwin_display_tests window_test.cpp)
    target_link_libraries(vnexwin_display_tests PRIVATE vne::xwin vne::events)
    if(_vx_test_x11)
        target_sources(vnexwin_display_tests PRIVATE x11_platform_test.cpp x11_window_test.cpp)
        target_include_directories(vnexwin_display_tests PRIVATE ${X11_INCLUDE_DIR})
        target_link_libraries(vnexwin_display_tests PRIVATE ${X11_LIBRARIES})
    endif()
    vne_xwin_add_tests(vnexwin_display_tests LABEL display)
endif()
