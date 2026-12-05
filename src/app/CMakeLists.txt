# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (C) 2026 Marc Mironescu

# faira-ui: the Faira QML module (the window and its parts) with the C++ that makes its
# decisions. A library of its own, so the program and the interface tests load the very same
# window with the very same C++ behind it.
#
# faira: the program people start. It reads the command line and shows one window.

qt_add_library(faira-ui SHARED
    actions.h actions.cpp
    browser.h browser.cpp browseractions.cpp browserlocation.cpp browserprefs.cpp browserapps.cpp browsersearch.cpp
    browserplaces.cpp browserversions.cpp browserreadme.cpp
    browserindex.cpp
    readme.h readme.cpp
    chooser.h chooser.cpp
    iconprovider.h iconprovider.cpp
    themeicons.h themeicons.cpp
    fileglyphs.h fileglyphs.cpp
    panewidths.h panewidths.cpp
    preferences.h preferences.cpp
    fileops.h fileops.cpp
    foldercolumn.h foldercolumn.cpp
    appwindow.h appwindow.cpp
    tabs.h tabs.cpp
    commandline.h commandline.cpp
    coretypes.h
    thumbnailprovider.h thumbnailprovider.cpp
    details.h details.cpp
    preview.h preview.cpp
    appearance.h appearance.cpp
    hyprlandrounding.h hyprlandrounding.cpp
    palette.h palette.cpp
    themecolors.h themecolors.cpp
    themereport.h themereport.cpp
    translations.h translations.cpp
)

set(rf_qml_files
    qml/Main.qml
    qml/Theme.qml
    qml/HeaderBar.qml
    qml/TabStrip.qml
    qml/Sidebar.qml
    qml/ContentArea.qml
    qml/FileList.qml
    qml/FileRow.qml
    qml/FileIcon.qml
    qml/TreeLines.qml
    qml/FileGrid.qml
    qml/FileTile.qml
    qml/ColumnsView.qml
    qml/ColumnPane.qml
    qml/ColumnRow.qml
    qml/RenameField.qml
    qml/HoverTip.qml
    qml/DialogCard.qml
    qml/ViewMenu.qml
    qml/StatusLine.qml
    qml/Toast.qml
    qml/EmptyState.qml
    qml/PanelScrollBar.qml
    qml/ChromeIcon.qml
    qml/ProgressStrip.qml
    qml/MessageBar.qml
    qml/ClashDialog.qml
    qml/DetailsPane.qml
    qml/PreviewOverlay.qml
    qml/AppMenuBar.qml
    qml/MenuPopups.qml
    qml/ShortcutsOverlay.qml
    qml/PaneDivider.qml
    qml/PreferencesPanel.qml
    qml/QuestionDialog.qml
    qml/ChooserDialog.qml
    qml/SearchResults.qml
    qml/SearchRow.qml
    qml/TrashView.qml
    qml/RecentView.qml
    qml/PlaceRow.qml
    qml/VersionsView.qml
    qml/ConnectDialog.qml
)

# Theme is one shared object, so every part of the window reads the same colours.
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# The QML files live in qml/ for tidiness, but are served flat next to the module's qmldir,
# so they find each other (and the Theme singleton) without extra imports.
foreach(file IN LISTS rf_qml_files)
    get_filename_component(name ${file} NAME)
    set_source_files_properties(${file} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()

qt_add_qml_module(faira-ui
    URI Faira
    VERSION 1.0
    # The library is linked straight into the program and the tests, so no plugin is needed.
    NO_PLUGIN
    QML_FILES ${rf_qml_files}
)

target_include_directories(faira-ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(faira-ui
    PUBLIC faira-core faira-thumbs faira-index Qt6::Gui Qt6::Qml Qt6::Quick Qt6::DBus
    PRIVATE faira_warnings)

set_target_properties(faira-ui PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR})

# The German and French catalogs (i18n/faira_<language>.ts), made into .qm files, built into
# the interface library and installed beside it, so a catalog put in the installed place is used
# first. `cmake --build build --target update_translations` brings the catalogs up to date with
# the sources.
qt_add_translations(
    TARGETS faira-ui faira-core faira-thumbs
    TS_FILE_DIR ${PROJECT_SOURCE_DIR}/i18n
    TS_FILE_BASE faira
    LUPDATE_OPTIONS -locations none
    QM_FILES_OUTPUT_VARIABLE rf_qm_files)
# The file icons: nine SVG drawings, coloured and sized by FileGlyphs.
qt_add_resources(faira-ui faira_glyphs
    PREFIX /glyphs
    BASE glyphs
    FILES glyphs/folder.svg glyphs/image.svg glyphs/audio.svg glyphs/video.svg glyphs/text.svg
          glyphs/code.svg glyphs/document.svg glyphs/archive.svg glyphs/other.svg)
qt_add_resources(faira-ui faira_translations
    PREFIX /i18n
    BASE ${CMAKE_CURRENT_BINARY_DIR}
    FILES ${rf_qm_files})
install(FILES ${rf_qm_files}
    DESTINATION ${CMAKE_INSTALL_DATADIR}/faira/translations)

qt_add_executable(faira
    main.cpp
    uicheck.h uicheck.cpp
    uisession.h uisession.cpp
)

target_compile_definitions(faira-ui PRIVATE
    FAIRA_TRANSLATIONS_DIR="${CMAKE_INSTALL_FULL_DATADIR}/faira/translations")

target_compile_definitions(faira PRIVATE
    FAIRA_VERSION="${PROJECT_VERSION}")

# --ui-session presses keys and points with QTest's functions, as a person would.
target_link_libraries(faira PRIVATE
    faira-ui
    Qt6::Test
    faira_warnings
)

install(TARGETS faira
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# A private library of the app: the runtime file only, no development link or headers.
install(TARGETS faira-ui
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} NAMELINK_SKIP)
