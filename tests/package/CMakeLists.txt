#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# A project of its own that uses an installed vnexwin. run_package_test.cmake builds it.

cmake_minimum_required(VERSION 3.19)
project(vnexwin_package_consumer LANGUAGES C CXX)

find_package(VneXwin CONFIG REQUIRED)

add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE vne::xwin)
get_target_property(_xwin_type vne::xwin TYPE)
if(WIN32 AND _xwin_type STREQUAL "SHARED_LIBRARY")
    # Windows has no rpath: the program finds the DLLs next to itself. All of the package's DLLs are in one directory.
    add_custom_command(TARGET consumer POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory $<TARGET_FILE_DIR:vne::xwin> $<TARGET_FILE_DIR:consumer>)
endif()

enable_testing()
add_test(NAME consumer COMMAND consumer)
