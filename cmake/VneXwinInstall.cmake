#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Install rules: the library, its headers and VneXWinTargets.cmake.
# Every rule names the component vnexwin, so that `cmake --install . --component vnexwin` leaves out the internal
# dependencies, which register install rules of their own.
#
# Reads:  VNE_XWIN_GENERATED_DIR

install(TARGETS vnexwin XwinWarnings XwinBuildSettings
    EXPORT VneXWinTargets
    # COMPONENT applies only to the artifact kind it follows, so each kind names it.
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT vnexwin
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT vnexwin
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT vnexwin
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(DIRECTORY include/vertexnova/ src/vertexnova/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/vertexnova
    COMPONENT vnexwin
    FILES_MATCHING PATTERN "*.h")
install(FILES ${VNE_XWIN_GENERATED_DIR}/xwin_config.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/vertexnova/xwin
    RENAME config.h
    COMPONENT vnexwin)

install(EXPORT VneXWinTargets
    FILE VneXWinTargets.cmake
    NAMESPACE vne::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/VneCrossWindow
    COMPONENT vnexwin
)
