# Faira

Faira is a file manager for Omarchy and any other Linux desktop. It is made for Hyprland and works
just as well without it. It follows the colours of the active Omarchy theme, and falls back to its
own light and dark palette elsewhere. It aims to be quiet and pleasant to look at, quick from the
keyboard, and careful with your files: delete goes to the trash, every operation can be undone and
a name clash is always asked about.

It has list, grid and column views, tabs, a sidebar with places, drives and network places, a
details pane with previews, search by name and inside files, previous versions from Btrfs
snapshots, and a 3D graph view of a folder tree. It is written in C++20 and Qt 6, with a QML
interface on top of libraries that hold all the behaviour.

## Building

You need CMake 3.22 or newer, Ninja, a C++20 compiler, SQLite and Qt 6.8 or newer (Base,
Declarative, SVG and the Linguist tools). The tests also use git, ripgrep and Mesa's EGL.

On Arch Linux and Omarchy:

    sudo pacman -S --needed cmake ninja gcc qt6-base qt6-declarative qt6-svg qt6-wayland \
        qt6-tools sqlite git ripgrep mesa

On Fedora:

    sudo dnf install cmake ninja-build gcc-c++ qt6-qtbase-devel qt6-qtbase-private-devel \
        qt6-qtdeclarative-devel qt6-qtsvg qt6-qtwayland qt6-qttools-devel qt6-linguist \
        sqlite-devel mesa-libEGL-devel git ripgrep

On Debian or Ubuntu (Debian 13 or Ubuntu 25.04 and newer, for Qt 6.8):

    sudo apt install cmake ninja-build g++ qt6-base-dev qt6-base-private-dev \
        qt6-declarative-dev qt6-svg-dev qt6-wayland qt6-tools-dev qt6-l10n-tools \
        qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtqml-workerscript \
        libsqlite3-dev libegl-dev git ripgrep

Then:

    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    ctest --test-dir build --output-on-failure
    sudo cmake --install build

Pass `-DBUILD_TESTING=OFF` to skip the tests. `faira --check-ui` loads the main window and exits,
which is handy for checking a build on a machine without a display
(`QT_QPA_PLATFORM=offscreen faira --check-ui`).

## Services

Two optional systemd services are installed and left off:

- `faira-indexer.service` (user service) keeps the search index up to date, so search answers at
  once. Turn it on with `systemctl --user enable --now faira-indexer.service`, or from
  Preferences.
- `faira-changes.service` (system service, runs as root because fanotify needs it) tells the
  indexer what changed anywhere on the file system, so the index follows changes without
  rescanning. Turn it on with `sudo systemctl enable --now faira-changes.service`.

## Layout

- `src/core`: the `faira-core` library, Qt Core only, no interface code.
- `src/thumbs`, `src/index`, `src/changes`, `src/graph`: thumbnails, the search index and its
  indexer, the change helper, and the graph view's library.
- `src/app`: the `faira` program and its QML interface.
- `share`: the desktop file and the icon.
- `i18n`: the German and French translations.
- `tests`: the tests, from the libraries up to the whole window.
- `docs/design.md`: the principles Faira is built on.

## Licence

MIT OR Apache-2.0, by Marc Mironescu (@rustytensor). See [LICENSE-MIT](LICENSE-MIT) and
[LICENSE-APACHE](LICENSE-APACHE).
