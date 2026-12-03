# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (C) 2026 Marc Mironescu

# faira-index: the search index, kept in SQLite. indexsettings.h what the person chose to
# index (kept in the program's settings file); indexdatabase.h the database file, its tables and
# the name and contents queries; indexer.h the first scan, the changes, the catch-up after a
# restart, Pause, Resume and Rebuild; changefollower.h the changes the helper (src/changes)
# reports. Qt Core and SQLite only: the indexer service and the window both use it.

find_package(SQLite3 REQUIRED)

add_library(faira-index SHARED
    indexsettings.h indexsettings.cpp
    indexdatabase.h indexdatabase.cpp
    indexer.h indexer.cpp
    changefollower.h changefollower.cpp
    indexerclient.h indexerclient.cpp
)

include(GenerateExportHeader)
generate_export_header(faira-index
    BASE_NAME fairaindex
    EXPORT_FILE_NAME ${CMAKE_CURRENT_BINARY_DIR}/fairaindex_export.h)

set_target_properties(faira-index PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)

target_include_directories(faira-index PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR})

target_link_libraries(faira-index
    PUBLIC Qt6::Core
    PRIVATE SQLite::SQLite3 faira-changes-lib faira_warnings)

install(TARGETS faira-index
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} NAMELINK_SKIP)

# faira-indexer: the user service that keeps the index (systemd's user manager runs it as
# faira-indexer.service; the window starts it on the first run).
find_package(Qt6 REQUIRED COMPONENTS Network)
add_executable(faira-indexer
    service/main.cpp
    service/indexservice.h service/indexservice.cpp)
target_link_libraries(faira-indexer PRIVATE faira-index Qt6::Network faira_warnings)
install(TARGETS faira-indexer RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})

configure_file(service/faira-indexer.service.in faira-indexer.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/faira-indexer.service
    DESTINATION ${FAIRA_SYSTEMD_USER_UNIT_DIR})
