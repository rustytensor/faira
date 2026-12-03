# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (C) 2026 Marc Mironescu

# faira-graph: what the graph view shows, with no interface. graphtree.h walks a
# folder and everything below it into nodes joined to their parent folder, folders only when the
# tree is large; forcelayout.h places the nodes in 3D, the same way every time; graphbuilder.h does
# both on a worker thread. Qt Core only, like faira-core. The graph's look as numbers the view
# draws, its colours taken from the theme: graphlook.h (projection, depth bands, the palette, node
# sizes, labels), galaxylayout.h (the galaxy-like layout the view shows), graphmotion.h (turning,
# zoom, pulses, flashes), graphsky.h (the stars), graphgrowth.h (when each node appeared, and "Watch it grow") and graphframe.h (one frame
# of it all as triangles, ready for the view to copy to the screen).

add_library(faira-graph SHARED
    graphtree.h graphtree.cpp
    forcelayout.h forcelayout.cpp
    graphbuilder.h graphbuilder.cpp
    graphlook.h graphlook.cpp
    galaxylayout.h galaxylayout.cpp
    graphmotion.h graphmotion.cpp
    graphsky.h graphsky.cpp
    graphgrowth.h graphgrowth.cpp
    graphframe.h graphframe.cpp
)

include(GenerateExportHeader)
generate_export_header(faira-graph
    BASE_NAME fairagraph
    EXPORT_FILE_NAME ${CMAKE_CURRENT_BINARY_DIR}/fairagraph_export.h)

set_target_properties(faira-graph PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)

target_include_directories(faira-graph PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR})

target_link_libraries(faira-graph
    PUBLIC Qt6::Core
    PRIVATE faira-core faira_warnings)

# The graph's classes described for QML, as faira-core's are.
qt_extract_metatypes(faira-graph)

install(TARGETS faira-graph
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} NAMELINK_SKIP)
