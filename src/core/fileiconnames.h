// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include "fairacore_export.h"

#include <QHash>
#include <QString>
#include <QStringList>

class QMimeType;

namespace Faira {

// The names a file's icon is looked up by in the icon theme (freedesktop Icon Theme and
// Shared MIME-info specifications), best first, and which icon theme is in use. Only names and
// folders: finding the image of a name is the interface's work.
class FAIRACORE_EXPORT FileIconNames
{
public:
    // A MIME type's icons: its own (text/plain -> text-plain), then those of the types it is a
    // kind of (text/x-readme -> text-plain; never application/octet-stream, which every type
    // is), then its generic icon (image/png -> image-x-generic).
    static QStringList forType(const QMimeType &mime);

    // The XDG user folders, by their absolute path, with their icons: Music folder-music,
    // Downloads folder-download, Documents folder-documents, Pictures folder-pictures, Videos
    // folder-videos, Desktop user-desktop, Public folder-publicshare, Templates
    // folder-templates. From user-dirs.dirs, read now; a folder set to the home folder (the way
    // xdg-user-dirs turns one off) is left out.
    static QHash<QString, QString> specialFolders();

    // A folder's icons: its user folder's (from `special`), user-home for `home`, then folder.
    static QStringList forFolder(const QString &path, const QHash<QString, QString> &special,
                                 const QString &home);

    // The Icon= of a .desktop file's [Desktop Entry] group (an icon name or an image's absolute
    // path), or empty.
    static QString desktopIcon(const QString &file);

    // The folders icon themes are kept in: $HOME/.icons, $XDG_DATA_HOME/icons, then each
    // $XDG_DATA_DIRS/icons.
    static QStringList iconFolders();

    // The icon theme to use: the one Qt names (set by qt6ct or the platform); when it names
    // none, Papirus-Dark if one of `iconFolders` holds a theme of that name, else hicolor.
    // GNOME is never asked.
    static QString chooseTheme(const QString &qtTheme, const QStringList &iconFolders);
};

} // namespace Faira
