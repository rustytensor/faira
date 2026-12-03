# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (C) 2026 Marc Mironescu

# faira-changes-lib: the change helper and its protocol. Plain C++ and Linux, no Qt: the helper
# runs as root, so it is kept small. changeprotocol.h the messages on the socket; permissions.h
# what a user may see; eventsource.h where events come from (fanotifysource.h on the machine, a
# test's queue in the tests); changeserver.h the socket and its clients; changeclient.h the side
# the indexer speaks. The helper itself is faira-changes, a system service.

add_library(faira-changes-lib STATIC
    changeprotocol.h changeprotocol.cpp
    permissions.h permissions.cpp
    eventsource.h eventsource.cpp
    fanotifysource.h fanotifysource.cpp
    changeserver.h changeserver.cpp
    changeclient.h changeclient.cpp
)
# Linked into the faira-index shared library too, and kept out of its exported symbols.
set_target_properties(faira-changes-lib PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)
target_include_directories(faira-changes-lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(faira-changes-lib PRIVATE faira_warnings)

add_executable(faira-changes main.cpp)
target_link_libraries(faira-changes PRIVATE faira-changes-lib faira_warnings)
install(TARGETS faira-changes RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})

configure_file(faira-changes.service.in faira-changes.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/faira-changes.service
    DESTINATION ${FAIRA_SYSTEMD_SYSTEM_UNIT_DIR})
