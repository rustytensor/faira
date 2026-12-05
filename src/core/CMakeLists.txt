# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (C) 2026 Marc Mironescu

# faira-core: everything a file manager decides, with no interface. Qt Core only, so it can be
# tested without a display and reused by other front ends or plugins.

add_library(faira-core SHARED
    direntry.h
    entryorder.h entryorder.cpp
    folderlisting.h folderlisting.cpp
    foldermodel.h foldermodel.cpp
    # dates.h: the one way a date is written for a person.
    dates.h dates.cpp
    # The repository look: gitlog.h reads what git says about a folder, off the UI thread.
    gitlog.h gitlog.cpp
    # File operations: jobs run off the UI thread by a queue. filejob.h is the
    # base (progress, stop, clash questions, failures, the steps an undo needs); filejobs.h the
    # copy, move, rename and new folder jobs; trash.h the freedesktop home trash and
    # trashjobs.h the trash, restore and delete-for-good jobs; undohistory.h undo and redo.
    filenames.h filenames.cpp
    filejob.h filejob.cpp
    filejobs.h filejobs.cpp
    jobqueue.h jobqueue.cpp
    trash.h trash.cpp
    trashjobs.h trashjobs.cpp
    undohistory.h undohistory.cpp
    # The sidebar: places.h the fixed places (home, XDG user folders, trash),
    # pinnedfolders.h the pinned folders kept in the GTK 3 bookmarks file.
    places.h places.cpp
    pinnedfolders.h pinnedfolders.cpp
    # Default apps and custom icons: desktopentry.h reads an application's
    # .desktop file and fills in its command line; mimeapps.h the freedesktop MIME apps lists;
    # customicons.h the icons chosen for files, kept by Faira itself.
    desktopentry.h desktopentry.cpp
    mimeapps.h mimeapps.cpp
    customicons.h customicons.cpp
    # File icons from the icon theme: fileiconnames.h the names a file's icon is looked
    # up by (its MIME type's, the user folders', a .desktop file's own) and the theme in use.
    fileiconnames.h fileiconnames.cpp
    # Search: filesearch.h finds files below a folder by name, or inside them
    # through ripgrep, off the UI thread.
    filesearch.h filesearch.cpp
    # Drives: drives.h the drives the person mounted, read from mountinfo, and
    # eject through udisksctl. Things on a drive go to its own trash (trash.h).
    drives.h drives.cpp
    # The trash view, recent files and network places: trashmodel.h everything in
    # every trash; recentfiles.h the freedesktop recently-used.xbel, read and written;
    # networkplaces.h the servers connected through GVfs, and Connect to Server through gio.
    trashmodel.h trashmodel.cpp
    recentfiles.h recentfiles.cpp
    networkplaces.h networkplaces.cpp
    # Previous versions: snapshots.h finds Btrfs snapshots in the snapper layout
    # and the versions of a file in them; versionmodel.h lists them off the UI thread;
    # versionjobs.h restores one (the live one to the trash first) or restores it as a copy.
    snapshots.h snapshots.cpp
    versionmodel.h versionmodel.cpp
    versionjobs.h versionjobs.cpp
)

include(GenerateExportHeader)
generate_export_header(faira-core
    BASE_NAME fairacore
    EXPORT_FILE_NAME ${CMAKE_CURRENT_BINARY_DIR}/fairacore_export.h)

# Only symbols marked FAIRACORE_EXPORT leave the library.
set_target_properties(faira-core PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)

target_include_directories(faira-core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR})

target_link_libraries(faira-core
    PUBLIC Qt6::Core
    PRIVATE faira_warnings)

# A description of the core's classes, so the interface can name them to QML without the core
# knowing anything of QML.
qt_extract_metatypes(faira-core)

# A private library of the app: the runtime file only, no development link or headers.
install(TARGETS faira-core
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} NAMELINK_SKIP)
