#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Target platform. A parent project that already set VNE_TARGET_PLATFORM keeps its value.
#
# Sets:   VNE_TARGET_PLATFORM       Web, Windows, visionOS, iOS, macOS, Linux or Android
#         _vnexwin_platform_define  the matching VNE_PLATFORM_* macro, defined here for this project and its
#                                   dependencies, and by XwinBuildSettings (VneXwinTargetHelpers.cmake)

if(NOT DEFINED VNE_TARGET_PLATFORM)
    if(EMSCRIPTEN)
        set(VNE_TARGET_PLATFORM "Web")
    elseif(WIN32)
        set(VNE_TARGET_PLATFORM "Windows")
    elseif(APPLE)
        if(VISIONOS OR CMAKE_SYSTEM_NAME STREQUAL "visionOS")
            set(VNE_TARGET_PLATFORM "visionOS")
        elseif(IOS OR CMAKE_SYSTEM_NAME STREQUAL "iOS")
            set(VNE_TARGET_PLATFORM "iOS")
        else()
            set(VNE_TARGET_PLATFORM "macOS")
        endif()
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" OR CMAKE_SYSTEM_NAME STREQUAL "Android")
        set(VNE_TARGET_PLATFORM "${CMAKE_SYSTEM_NAME}")
    else()
        message(FATAL_ERROR "Unsupported platform: ${CMAKE_SYSTEM_NAME}")
    endif()
endif()
message(STATUS "VneCrossWindow: platform ${VNE_TARGET_PLATFORM}")

# The macro is the upper-case platform name, except on Windows.
if(VNE_TARGET_PLATFORM STREQUAL "Windows")
    set(_vnexwin_platform_define VNE_PLATFORM_WIN)
else()
    string(TOUPPER "VNE_PLATFORM_${VNE_TARGET_PLATFORM}" _vnexwin_platform_define)
endif()
add_compile_definitions(${_vnexwin_platform_define})
