#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Install rules: the library, its public headers and the CMake package VneXwin.
# Every rule names the component vnexwin. In a top-level build the internal dependencies join it (VneXwinDeps.cmake), so
# that `cmake --install . --component vnexwin` gives a complete package.
#
# Reads:  VNE_XWIN_LIB_TYPE

include(CMakePackageConfigHelpers)

set(_vnexwin_package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/VneXwin")

if(DEFINED VNE_XWIN_INSTALL_RPATH)
    set_target_properties(vnexwin PROPERTIES INSTALL_RPATH "${VNE_XWIN_INSTALL_RPATH}")
endif()

install(TARGETS vnexwin XwinBuildSettings
    EXPORT VneXwinTargets
    # COMPONENT applies only to the artifact kind it follows, so each kind names it.
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT vnexwin
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT vnexwin
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT vnexwin
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(DIRECTORY include/vertexnova/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/vertexnova
    COMPONENT vnexwin
    FILES_MATCHING PATTERN "*.h")
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    # Replaces the files of the same names that the dependencies put there.
    install(FILES LICENSE CHANGELOG.md DESTINATION . COMPONENT vnexwin)
endif()
install(EXPORT VneXwinTargets
    FILE VneXwinTargets.cmake
    NAMESPACE vne::
    DESTINATION ${_vnexwin_package_dir}
    COMPONENT vnexwin
)

set(_vnexwin_needs_x11 OFF)
if(VNE_XWIN_LIB_TYPE STREQUAL "static")
    get_target_property(_vnexwin_definitions vnexwin COMPILE_DEFINITIONS)
    if("VNE_XWIN_HAS_X11=1" IN_LIST _vnexwin_definitions)
        set(_vnexwin_needs_x11 ON)
    endif()
endif()
configure_package_config_file(
    "${PROJECT_SOURCE_DIR}/cmake/VneXwinConfig.cmake.in"
    "${VNE_XWIN_GENERATED_DIR}/VneXwinConfig.cmake"
    INSTALL_DESTINATION ${_vnexwin_package_dir}
)
write_basic_package_version_file(
    "${VNE_XWIN_GENERATED_DIR}/VneXwinConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)
install(FILES
    "${VNE_XWIN_GENERATED_DIR}/VneXwinConfig.cmake"
    "${VNE_XWIN_GENERATED_DIR}/VneXwinConfigVersion.cmake"
    DESTINATION ${_vnexwin_package_dir}
    COMPONENT vnexwin
)
