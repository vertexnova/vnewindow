#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#==============================================================================
#
# vne_add_example(TARGET_NAME SOURCES src1.cpp ...)
#
# Adds the platform entry point (desktop/main.cpp, wasm/main.cpp or the
# uikit/ delegates) for the target platform, so example sources hold no
# platform code. Links vne::xwin, vne::logging, vne::events, and the
# shared vne_example_common runtime automatically.
#==============================================================================

set(_VNE_EXAMPLE_PLAT_DIR "${CMAKE_CURRENT_LIST_DIR}/../examples/common/platform"
    CACHE INTERNAL "Path to platform entry-point sources")

function(vne_add_example TARGET_NAME)
    cmake_parse_arguments(_ARG "" "" "SOURCES" ${ARGN})

    if(NOT _ARG_SOURCES)
        message(FATAL_ERROR "vne_add_example: no SOURCES given for target ${TARGET_NAME}")
    endif()

    #--------------------------------------------------------------------------
    # Platform-specific executable setup
    #--------------------------------------------------------------------------
    if(VNE_TARGET_PLATFORM MATCHES "^(iOS|visionOS)$")
        # One UIKit entry point for both; only Info.plist and the device family differ.
        if(VNE_TARGET_PLATFORM STREQUAL "iOS")
            set(_plist_dir "ios")
            set(_device_family "1,2")
        else()
            set(_plist_dir "visionos")
            set(_device_family "7")
        endif()
        # A bundle identifier allows letters, digits, hyphens and periods only.
        string(REPLACE "_" "-" _bundle_name "${TARGET_NAME}")
        add_executable(${TARGET_NAME} MACOSX_BUNDLE
            ${_ARG_SOURCES}
            "${_VNE_EXAMPLE_PLAT_DIR}/uikit/main.mm"
            "${_VNE_EXAMPLE_PLAT_DIR}/uikit/app_delegate.h"
            "${_VNE_EXAMPLE_PLAT_DIR}/uikit/app_delegate.mm"
            "${_VNE_EXAMPLE_PLAT_DIR}/uikit/scene_delegate.h"
            "${_VNE_EXAMPLE_PLAT_DIR}/uikit/scene_delegate.mm"
        )
        set_target_properties(${TARGET_NAME} PROPERTIES
            MACOSX_BUNDLE            TRUE
            MACOSX_BUNDLE_INFO_PLIST "${_VNE_EXAMPLE_PLAT_DIR}/uikit/${_plist_dir}/Info.plist.in"
            MACOSX_BUNDLE_GUI_IDENTIFIER
                "com.vertexnova.vnewindow.${_bundle_name}"
            XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER
                "com.vertexnova.vnewindow.${_bundle_name}"
            XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "${_device_family}"
        )
        # Objective-C bridging casts (__bridge) exist only in C-style cast syntax.
        set_source_files_properties(
            "${_VNE_EXAMPLE_PLAT_DIR}/uikit/scene_delegate.mm"
            TARGET_DIRECTORY ${TARGET_NAME}
            PROPERTIES COMPILE_OPTIONS "-Wno-old-style-cast")
        target_link_libraries(${TARGET_NAME} PRIVATE
            "-framework UIKit"
            "-framework QuartzCore"
            "-framework Foundation"
        )

    elseif(VNE_TARGET_PLATFORM STREQUAL "macOS")
        add_executable(${TARGET_NAME} MACOSX_BUNDLE
            ${_ARG_SOURCES}
            "${_VNE_EXAMPLE_PLAT_DIR}/desktop/main.cpp"
        )

    elseif(VNE_TARGET_PLATFORM STREQUAL "Windows")
        add_executable(${TARGET_NAME}
            ${_ARG_SOURCES}
            "${_VNE_EXAMPLE_PLAT_DIR}/desktop/main.cpp"
        )

    elseif(VNE_TARGET_PLATFORM STREQUAL "Web")
        add_executable(${TARGET_NAME}
            ${_ARG_SOURCES}
            "${_VNE_EXAMPLE_PLAT_DIR}/wasm/main.cpp"
        )
        set(_HTML_TEMPLATE "${_VNE_EXAMPLE_PLAT_DIR}/wasm/template.html")
        target_link_options(${TARGET_NAME} PRIVATE
            # Use our custom HTML shell (Emscripten replaces {{{ SCRIPT }}})
            "SHELL:--shell-file=${_HTML_TEMPLATE}"
            # Allow heap to grow as needed (no fixed WASM memory cap)
            "SHELL:-sALLOW_MEMORY_GROWTH=1"
            # Browser target only (not Node.js)
            "SHELL:-sENVIRONMENT=web"
        )
        # Output as .html so Emscripten bundles HTML + JS + WASM together
        set_target_properties(${TARGET_NAME} PROPERTIES SUFFIX ".html")

    else()
        # Linux (X11 / Wayland), Android stub, etc.
        add_executable(${TARGET_NAME}
            ${_ARG_SOURCES}
            "${_VNE_EXAMPLE_PLAT_DIR}/desktop/main.cpp"
        )
    endif()

    #--------------------------------------------------------------------------
    # Common: shared runtime, public headers, link, MSVC options, output dir
    #--------------------------------------------------------------------------
    target_link_libraries(${TARGET_NAME} PRIVATE
        vne_example_common
        vne::xwin
        vne::logging
        vne::events
    )

    # examples/ is the include root, so #include "common/example.h" resolves
    target_include_directories(${TARGET_NAME} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/.."
    )

    set_target_properties(${TARGET_NAME} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/examples"
    )

    if(MSVC AND TARGET vnexwin)
        get_target_property(_vx_type vnexwin TYPE)
        if(_vx_type STREQUAL "SHARED_LIBRARY")
            target_compile_options(${TARGET_NAME} PRIVATE /wd4251 /wd4275)
        endif()
    endif()
endfunction()
