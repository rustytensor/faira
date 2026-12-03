# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (C) 2026 Marc Mironescu

# faira-thumbs: thumbnails as the freedesktop thumbnail spec says. thumbnailcache.h the cache
# folders, names and checks; installedthumbnailers.h the .thumbnailer files other programs
# install; thumbnailer.h makes missing thumbnails on worker threads, at most four at a time.
# Qt Gui is allowed here (images), never in faira-core.

add_library(faira-thumbs SHARED
    thumbnailcache.h thumbnailcache.cpp
    installedthumbnailers.h installedthumbnailers.cpp
    thumbnailer.h thumbnailer.cpp
)

include(GenerateExportHeader)
generate_export_header(faira-thumbs
    BASE_NAME fairathumbs
    EXPORT_FILE_NAME ${CMAKE_CURRENT_BINARY_DIR}/fairathumbs_export.h)

set_target_properties(faira-thumbs PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)

target_include_directories(faira-thumbs PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR})

target_link_libraries(faira-thumbs
    PUBLIC Qt6::Core Qt6::Gui
    PRIVATE faira_warnings)

install(TARGETS faira-thumbs
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} NAMELINK_SKIP)
