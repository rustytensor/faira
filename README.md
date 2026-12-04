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

A theme (or your own `colors.toml`) may style the graph with keys of its own. All are optional,
other apps ignore them, and without them the graph looks as above:

| Key | Meaning |
| --- | --- |
| `graph_style` | `"galaxy"` (the default: a starry sky) or `"grid"`; any other value is galaxy |
| `graph_pulses` | `"dots"` (the default), `"trails"` or `"off"`; any other value is dots |
| `graph_edges` | `"straight"` (the default), `"curved"` or `"circuit"`; any other value is straight |
| `graph_background` | the graph's background, in place of `background` |
| `graph_ramp_start`, `graph_ramp_middle`, `graph_ramp_end` | the stops of the folder colour ramp |
| `graph_edge` | the edges from the open folder to its top-level items, and the grid's floor lines |
| `graph_glow` | pulses and the flash of a node |
| `graph_label` | large labels; small ones are made from it |

Colours are read like the others, and a value Faira cannot read is ignored. Ramp stops and labels
given here are still pushed just far enough to read on the graph's background (3 : 1, 3.5 : 1
when it is light, 4.5 : 1 for labels), so no theme makes the graph unreadable.

`graph_style = "grid"` draws light lines on a dark floor: no stars, a floor grid under the tree
that turns with it and fades into the distance (its nearest lines at 40 % of `graph_edge`, made
lighter or darker where that would not stand out from the background, and filling the view when
zoomed in), brighter edges that glow in their own colour, and
nodes as lit discs, a bright rim round a darker core. For example:

```toml
graph_style = "grid"
graph_background = "#000814"
graph_edge = "#00e5ff"
graph_ramp_start = "#00e5ff"
graph_ramp_middle = "#ff2a6d"
graph_ramp_end = "#ff9f1c"
graph_label = "#e6ffff"
```

### Graph looks

The graph's look can also be chosen in Faira itself, whatever the desktop theme is: one theme on
the desktop and Neon Grid in the graph. Preferences > 3D graph look, or View > Graph Look, offers:

- Desktop theme (the default): the theme's own graph keys, as above;
- Galaxy: the starry sky in the theme's colours, the theme's graph keys left out;
- Neon Grid: the grid in Neon Grid's colours, dark under any theme;
- your own looks, one file each in `~/.config/faira/graph-looks/<name>.toml`, shown by name
  (`deep-sea.toml` is "Deep Sea").

A look file uses the graph keys above and nothing else (any other key in it is ignored, so a look
cannot recolour the rest of Faira). A key it leaves out is made from the theme's colours, so this
one line is the grid in the desktop theme's colours:

```toml
graph_style = "grid"
```

Names are lower case letters, digits and hyphens; a file named like a built-in look
(`neon-grid.toml`) takes its place, and `theme.toml` is ignored. Files over 64 KiB and anything
that is not a regular file are not looks, and at most 100 are read. The choice is kept in
`~/.config/faira/faira.conf` (`[graph]`, `look=neon-grid`) and holds in every tab and window;
while the chosen file is missing the graph takes the desktop theme's look. The labels and
floor stay readable under a look exactly as under a theme.

`graph_pulses` sets how the pulses that travel along the edges look: `dots` is a soft glow under
a bright dot; `trails` is a light trail with a bright head and a tail along the edge behind it,
about a fifth of the edge (12 to 120 px on screen), fading to nothing on a soft glow in
`graph_glow`; `off` stops the pulses, while nodes still flash when they appear. They start as
often and travel as fast in all three. The built-in Neon Grid look uses trails, Galaxy dots.

`graph_edges` sets the shape of the edges: `straight` lines; `curved`, smooth arcs that bow away
from the graph's centre; or `circuit`, sharp right-angle turns like traces on a circuit board, an
edge going first along the layout's vertical axis, then across, then in depth, so the edges out
of one folder leave it together and split where they turn. Pulses and trails follow the path,
around corners and along curves. The built-in Neon Grid look uses circuit edges, Galaxy straight.

### Previews in the graph

Pointing at a file in the graph shows its picture in the tooltip, above its name: the same
thumbnail the list and the grid show, at most 256 px on its long side (a smaller picture at its own
size), with the theme's rounded corners. The tooltip appears at once with its text and grows when
the picture is ready; folders and files without a picture keep the tooltip as it was. Preferences
> Previews in the 3D graph turns this off (`[graph]`, `previews=off` in `faira.conf`; the default
is `tooltip`), and Preferences > Show thumbnails (`[appearance]`, `thumbnails=false`) turns
thumbnails off everywhere, the graph's included. `--print-theme` reports the result as
`previews` in its `graph` object. Pictures are made off the window's thread, and pointing quickly
over many files asks only for the one the pointer stops on.

With Previews in the 3D graph set to Tooltip and cards (`previews=nodes`), zooming in also shows
preview cards on the nodes: the files nearest the camera that are on screen show their picture as
a small card above their node, facing you and scaled with the node's depth (at most 96 px on
its long side), with a thin border in the node's colour. At most 40 show at once; which files
get one follows their distance to the camera, with a little slack so cards do not flicker at the
edge of the set, and cards fade in and out over about 150 ms. Labels are drawn over the cards
and no card covers its own node's label; pointing at or clicking a card is the same as its
node. At the opening view no card shows. The pictures are kept as at most 120 textures (well
under 64 MiB), the least recently used dropped first, and a file removed loses its card.

`faira --print-graph-sample <position>` prints the graph of a small fixed sample tree in the
current look as one JSON object (each node, each edge's path in 3D and on screen, and a pulse at
`<position>`, 0 to 1, of every edge with its tail and alphas); `--graph-sample-zoom <factor>`
multiplies the zoom. It needs no display and is meant for checking the graph's shapes.

Everything follows changes as they happen, without a restart: an edit, an Omarchy theme switch, a
theme of your own made or removed, Omarchy installed later, and a graph look chosen, edited, added
or removed.

- Corners follow Hyprland's `decoration:rounding` (asked of `hyprctl`, again whenever Hyprland
  reloads its configuration); elsewhere the radius is 8.
- Text sizes follow Omarchy's `[font] base-size`, from `~/.config/omarchy/shell.toml` or else the
  theme's `shell.toml`, scaled from 12.
- File and place icons use the icon theme the Omarchy theme names in `icons.theme`, else the
  desktop's.

`faira --print-theme` prints what Faira found as one JSON object (source, path, mode, the 18
colours, radius, rounding source, normal text size, icon theme, and under `graph` the look in use
and every look offered (`look`, `looks`), the style,
whether it has stars or a grid, the floor's alpha and the colour its nearest lines show, and the
colours, alphas and widths the 3D graph draws with, the theme's graph keys or the look applied)
and exits;
`faira --watch-theme` prints it, then one more line each time any of it changes. Neither needs a
display.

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
