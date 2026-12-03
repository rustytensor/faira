# Faira: design

Faira is a file manager for Omarchy and any Linux desktop: quiet and pleasant to look at, quick
from the keyboard, with menus and an options panel for people who like to set things up their way.

## Principles

- **Fast, and never in the way.** Folders are read off the window's thread, thumbnails are made
  when they are shown, and search answers at once from an index kept up to date as files change,
  with generous settings for what it covers.
- **Never lose a file.** Delete means trash, every file operation can be undone, a name clash is
  asked about and never overwritten, a long copy can be stopped.
- **Share with the desktop.** Thumbnails in `~/.cache/thumbnails`, default apps in
  `mimeapps.list`, pinned folders in the GTK bookmarks file, icons from the installed icon theme,
  drives through `udisksctl` and network places through `gio`.
- **Modular.** A core library with no interface (listing, file operations, places, search, apps,
  snapshots), separate libraries for thumbnails, the search index and the graph, and the QML
  interface on top.
- **Every decision in C++.** QML lays things out and animates them; behaviour lives in C++ and is
  tested there.

## What it does

- Browsing: folders listed off the UI thread and watched for changes, sorting, hidden files; list,
  grid and column views; the tree; tabs; everything from the keyboard.
- File operations: copy, move, rename, new folder, trash, undo, name clashes, progress and stop.
- The sidebar, the details pane, thumbnails and previews.
- Menus, the options panel, pane widths, custom icons, default apps.
- Search by name and inside files, answered from the search index when it is on.
- Drives, network places, the trash view and recent files.
- Previous versions of files and folders from Btrfs snapshots.
- The colours of the active Omarchy theme, translations, accessibility.
- A 3D graph view of a folder tree.
