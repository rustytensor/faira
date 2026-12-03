# Faira

Faira is a file manager for Omarchy and any other Linux desktop. It is made for Hyprland and works
just as well without it. It follows the active Omarchy theme live (every colour, light or dark,
its text size and its icon theme) and Hyprland's window rounding, and falls back to a built-in
light and dark palette elsewhere. It aims to be quiet and pleasant to look at, quick from the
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
(`QT_QPA_PLATFORM=offscreen faira --check-ui`). With `--screenshot <file.png>` it also shows the
window at 1200x800 and saves what it shows as a PNG image.

## Tree lines

With the tree on (`T`), the list view opens folders in place and can draw tree lines that join
each open folder to what is in it. There are four styles, and no lines by default:

- **No lines**.
- **Quiet**: thin, faint lines in the text colour.
- **Git graph**: each level in its own colour (accent, magenta, cyan, orange), with dots, like a
  git graph.
- **Trace**: faint lines, with the way from the top folder down to the cursor drawn in the
  accent colour.

The style is chosen with the button beside Details in the top bar, in View > Tree Lines, or in
Preferences, and with the keys in the list view:

| Key | Does |
| --- | --- |
| `L` | the next style |
| `Shift+L` | the style before |

Every tab and window follows the one setting.

## Theme

Faira takes its colours from one `colors.toml`, the first that exists of:

1. `~/.config/faira/colors.toml` (`$XDG_CONFIG_HOME/faira`): a theme of your own;
2. `~/.local/state/omarchy/current/theme/colors.toml` (`$XDG_STATE_HOME`): the current Omarchy
   theme.

Without either it uses its built-in palette, Omarchy's Tokyo Night when dark and Catppuccin Latte
when light, following the desktop's light or dark preference (the settings portal's
`color-scheme`).

The file uses Omarchy's keys: `accent`, `selection`, `muted`, `background`, `dark_background`,
`darker_background`, `lighter_background`, `foreground`, `dark_foreground`, `light_foreground`,
`bright_foreground`, `red`, `yellow`, `orange`, `green`, `cyan`, `blue`, `magenta`, and `mode`
(`"dark"` or `"light"`). A value is a six-digit hex colour, quoted or not, optionally followed by
a `# comment`; anything else is ignored, and a key that is missing or ignored takes the built-in
palette's value for the file's mode.

The 3D graph view takes its colours from the same theme. Each top-level folder gets its own colour
along a ramp from the theme's `cyan` through `magenta` to `yellow`, however few folders there are,
and so do its branch's edges. Each of the three is darkened or lightened toward `foreground` just
enough to read at 3 : 1 on the background (3.5 : 1 on a light one); when the three are one grey
(as in a black and white theme), the ramp is greys from `foreground` toward the background
instead, made readable the same way. Labels sit just right of their node, with a soft outline in
the background colour so lines behind them do not cross the letters. The selected node has a
ring in `accent`.

Everything follows changes as they happen, without a restart: an edit, an Omarchy theme switch, a
theme of your own made or removed, Omarchy installed later.

- Corners follow Hyprland's `decoration:rounding` (asked of `hyprctl`, again whenever Hyprland
  reloads its configuration); elsewhere the radius is 8.
- Text sizes follow Omarchy's `[font] base-size`, from `~/.config/omarchy/shell.toml` or else the
  theme's `shell.toml`, scaled from 12.
- File and place icons use the icon theme the Omarchy theme names in `icons.theme`, else the
  desktop's.

`faira --print-theme` prints what Faira found as one JSON object (source, path, mode, the 18
colours, radius, rounding source, normal text size, icon theme, and under `graph` the colours,
alphas and widths the 3D graph draws with) and exits; `faira --watch-theme`
prints it, then one more line each time any of it changes. Neither needs a display.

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
