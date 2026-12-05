# Changelog

All notable changes to Faira are recorded here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and Faira uses
[semantic versioning](https://semver.org/).

## [0.24.0] - 2026-12-04

### Added

- A + after the last tab opens a new one, as Ctrl+T does.
- Pinning a folder (Ctrl+D, the Go menu, and now Pin to Sidebar in the folder's own context
  menu) says so in a toast, "Pinned “Documents”", whose Undo unpins it; unpinning the same way.
- Two tabs on folders of the same name add the folder that holds each: "Documents (a)",
  "Documents (b)".

### Changed

- One bottom slot along the files shows one thing at a time, the first that has something to
  say: an error band (a wash of the danger colour, one line, Dismiss), the progress strip, a
  toast, the selection. A toast raised while work runs waits for the strip to leave.
- The progress strip shows only once work has run a second, so quick work never flashes it: one
  40 px line on the page's colour with a thin line above, what it does, a 6 px track, "42 %,
  3 s left" and an outlined Stop.
- One empty state, in the middle of the files, said once: a quiet symbol, "This folder is empty"
  with "Drop files here or press Ctrl+Shift+N", "No recent files", "Nothing matches “…”". No band
  or second line says it again, and the column header and the item count give way to it.
- Menus open with nothing highlighted until the pointer moves onto a row or an arrow key is
  pressed; a row that cannot be used is never highlighted. Rows are 30 px, menus 240 px wide,
  shortcut hints 11 px. A right click while a menu is open opens the menu of what is under it.
- The trash is the plain list: Empty Trash sits in the header while the trash holds anything,
  and Restore and Delete for Good show in the bottom slot once a row is chosen (both stay in the
  context menu). Where a thing came from reads at 4.5 : 1.
- Tabs are 32 px high and 140 to 220 px wide, the active one underlined in the accent; an
  inactive tab's close mark shows under the pointer.
- The Pinned heading shows once a folder is pinned, with no hint before. A drive's eject mark
  shows while the pointer or the keys are on its row.
- Renaming (F2) chooses the name without its last extension ("todo" of "todo.txt", "archive.tar"
  of "archive.tar.gz"); a folder, a dot file and a name with no dot whole. The field is 24 px
  high, as wide as the name and room to type.
- Preferences keeps its keys under the pointer on a small "?", not in a line of its own.
- `faira --ui-session` takes a `job` step: a stand-in copy of a given length, through the
  window's own file operations.

### Fixed

- Leaving the name editor with Escape gives the keys back to the files: typing finds a name again
  at once, where the closed field could take the keys back and swallow the typing.

## [0.21.0] - 2026-12-04

### Added

- A view button in the header shows the current view and opens a small menu: the three views on
  top (the one shown lit), then Sort by, Tree lines, Details and Show hidden files. A search
  button opens the find bar as Ctrl+F does. Each header button names itself and its key under
  the pointer after half a second ("Back, Alt+Left", "Search, Ctrl+F"), and so do the views in
  the menu ("Grid, Ctrl+1").
- The list has a column header: Name, Size and Modified. A click sorts by that column from the
  smallest, oldest or first name, a second click the other way, and a small chevron marks the
  column sorted by. Each file's size shows right aligned under Size, from 700 px wide.
- A status line along the bottom of the files while something is selected: how many of how many,
  their size and the free space where the folder is ("3 of 8 selected, 1.2 MB, 212 GB free").
  The rows keep clear of it.
- A toast after moving to the trash, pasting, making a folder or restoring says what was done
  ("Moved “todo.txt” to the trash", "Copied 3 items to Backup") with Undo, at the bottom of the
  files for six seconds, longer while the pointer is on it.
- A menu button, last in the header, opens the menus. The menu bar is hidden at every width:
  Alt held down shows it, and Preferences > Show menu bar keeps it shown (`appearance/menuBar`,
  `shown` or `hidden`).

### Changed

- One surface: the sidebar, the header and the files are all the background, set apart by a thin
  line beside the sidebar and under the header. The list has no box or band around it; how many
  items the folder holds is said in the header after its name ("8 items"), and in a git
  repository the branch and the latest commit sit on a plain line above the rows.
- The header is 44 px with 30 px buttons. The path is drawn at the names' size.
- The stripe of a selection is drawn on the cursor's row only, so a long selection shows one; the
  sidebar's place shown is a wash of the accent with no stripe. The sidebar's headings are small
  capitals in the secondary colour. The list's icons are 16 px.
- Dialogs name what they do and dim the files only: the question to delete for good has Cancel
  and Delete, the Delete in the danger colour with a label that reads on it; the keys are said
  under the pointer on each button. Cards are 480 px wide with a soft shadow, the title at 17 px.
  Under very dark backgrounds the files are dimmed further, so the dimming shows.
- The question about a taken name shows both files side by side, each with its picture or icon,
  name, size and date; "Do this for the remaining N" shows only while more are to come, and Cancel
  stops the operation without changing anything more.
- `faira --ui-session` reports the font family each text is drawn in.

### Fixed

- Typing a name that starts with T finds it: the tree is turned on and off with Alt+T (and View >
  Tree), where a plain T used to take the first letter.

## [0.16.2] - 2026-12-04

### Fixed

- Selected items are drawn: every selected row (list and tree), tile and column row, and the
  cursor's, is filled with the accent washed into the background (22 % in dark themes, 20 % in
  light ones), with a 2 px stripe on its left that stands out at 3 : 1 (the accent, or the accent
  moved toward the text where it does not) and text that reads at 7 : 1 on it. Inside a selection
  of two or more the cursor's row also has a thin ring, and a selected tile a thin accent border.
  While anything is selected, the band over the list says how much: "3 of 8 selected".
- Shift with the arrow keys, Home, End, Page Up and Page Down selects the range from where it
  started to the cursor, in every view; a plain move selects nothing again.
- Preferences, Keyboard Shortcuts and the preview are drawn over the menu bar and the header,
  never under them. Each is at most the window's height less 48 px, in the middle of the window,
  and the Preferences and the shortcuts scroll inside it with a thin scroll bar when they do not
  fit.
- Secondary text reads in every theme: it is made from the background and the text so that it
  stands out at 4.5 : 1 or more on every surface of the window, and the faint one is kept for
  headings in capitals and larger text. Descriptions, hints, menu shortcuts and dates use it.
- The Large thumbnail size works, and the sizes are larger: pictures 64, 96 and 128 px (Small,
  Medium, Large), other icons 48, 64 and 80 px, in tiles 112, 136 and 168 px wide. A picture is
  shown whole in a thin rounded frame, and a name takes up to two lines, the second shortened in
  its middle. `appearance/thumbnailSize` keeps `small`, `medium` or `large`; the sizes in pixels
  an older Faira kept are read as these.

### Changed

- One date format everywhere, through one function: "Just now", "12 min ago", the time for
  today, "Yesterday", the weekday for the last six days, "27 Nov" this year and "31 Dec 2025"
  before, with the month and day names of the language. The list, the trash and the recent
  files use it; the exact date and time (`2026-12-02 10:00`) is the tooltip of a list's date, the
  Modified line of the details and the date in the questions about a taken name.
- The header, the sidebar and the menus draw their icons in one thin line style, 16 px, in place
  of text characters and filled shapes: back, forward and up, the path's separators and its
  root, eject, the sidebar's places and the menus' submenu marks. Folders keep their icons.
- The Preferences' choices are named by the value they keep, the same in every language.
- `faira --ui-session <script>` runs the window with no display, driven by a script of JSON
  steps (keys, the pointer, waits), and prints what the steps ask to see: items by name,
  colours drawn, the theme's colours and every text shown with its contrast. `faira
  --print-dates <now> <time>...` prints how the window writes each time.

## [0.16.1] - 2026-12-04

### Removed

- The 3D graph view is taken out for now, so Faira stays a file manager people already know how
  to use; it may come back later. With it go View > Graph (`Ctrl+4`), View > Graph Look, the
  Preferences 3D graph look and Previews in the 3D graph, `--print-graph-sample` and
  `--graph-sample-zoom`, the `graph` object of `--print-theme`, and look files in
  `~/.config/faira/graph-looks/`. Old settings for it are ignored: a `faira.conf` with `[graph]`
  keys, or a tab last left in the graph, opens in the list view, and `graph_*` keys in a theme
  are read past without a warning. Show thumbnails and the tree lines' Git graph style stay.
- The tests no longer need Mesa's EGL or Qt's private headers.

## [0.16.0] - 2026-12-03

### Added

- Preview cards on the 3D graph's nodes: with Previews in the 3D graph set to Tooltip and
  cards (`[graph] previews=nodes`), zooming in shows the pictures of the files nearest the camera
  as small cards above their nodes, facing the viewer, scaled with depth (at most 96 px), with a
  thin border in the node's colour. At most 40 at once, chosen by distance with a little slack
  so they do not flicker, fading in and out over about 150 ms, under the labels and never over
  their own node's label; a card points and clicks as its node. Pictures come from the same
  thumbnails and cache as the grid, made off the window's thread and kept as at most 120
  textures. `--print-theme` reports `previews` as `nodes`.

### Fixed

- A JPEG or PNG cut short (a download that stopped) gets no thumbnail instead of one grey below
  the cut.

## [0.15.0] - 2026-12-03

### Added

- Previews in the 3D graph's tooltip: pointing at a file shows its thumbnail above its name, at
  most 256 px on its long side, with the theme's rounded corners. The tooltip shows its text at
  once and grows when the picture is ready, keeping its place beside the node; labels give way to
  it and none moves. Folders and files without a picture keep the tooltip as before. Pictures
  come from the same thumbnails, cache and rules as the grid, made off the window's thread, and
  pointing quickly over many files never queues more than a handful of requests. Preferences >
  Previews in the 3D graph (`[graph] previews`, `tooltip` or `off`) and a new Preferences > Show
  thumbnails (`[appearance] thumbnails`), which the list, the grid and the graph all follow.
  `--print-theme` reports `previews` in its `graph` object.

### Fixed

- A picture too large for Qt to decode (over its 256 MiB limit) is counted as having no thumbnail
  from its header alone, without the attempt and its warning.
- The list hidden under another view no longer asks for thumbnails of its files.

## [0.14.1] - 2026-12-03

### Changed

- The folder mark in the list view's tree is easier to see: a drawn chevron in place of the small
  arrow glyph, pointing right when the folder is closed and turning down when it opens, in a
  colour of its own (`tree_mark` in `--print-theme`) that stands out at 3 : 1 from the background
  and from a selected row in every theme while staying quieter than the names, and in the accent
  under the pointer.

## [0.14.0] - 2026-12-03

### Added

- Edge shapes for the 3D graph, set with `graph_edges` in a theme or a graph look: `straight`
  (the default, as before), `curved` (smooth arcs bowed away from the graph's centre) and
  `circuit` (right-angle turns along the layout's axes, like traces on a circuit board, with
  square corners). Pulses and trails follow the edges' paths. The built-in Neon Grid look uses
  circuit edges. `--print-theme` reports `edges`, and `--print-graph-sample` prints the paths.

## [0.13.0] - 2026-12-03

### Added

- Pulse styles for the 3D graph, set with `graph_pulses` in a theme or a graph look: `dots`
  (the default, as before), `trails` (light trails: a bright head with a tail along the edge
  that fades to nothing, on a soft glow) and `off` (no pulses, and no work spent on them). The
  built-in Neon Grid look uses trails. `--print-theme` reports `pulses`, and
  `--print-graph-sample` prints the graph of a fixed sample tree with its pulses as JSON.

## [0.12.0] - 2026-12-03

### Added

- Graph looks, chosen in Faira whatever the desktop theme: Preferences > 3D graph look and
  View > Graph Look offer Desktop theme (the default, as before), Galaxy, Neon Grid and looks of
  your own, files in `~/.config/faira/graph-looks/` that use the graph keys of `colors.toml`. A
  key a look leaves out is made from the theme's colours, and the graph stays readable as under a
  theme. The choice is kept in `faira.conf` (`[graph]` `look`) and holds in every tab and
  window; choosing, editing, adding or removing a look takes effect at once.
- `--print-theme` and `--watch-theme` report the graph look in use (`look`) and every look
  offered (`looks`).

### Fixed

- The graph layout's speed test measures the processor time of the layout itself, so it no
  longer fails on a busy machine.

## [0.11.0] - 2026-12-03

### Added

- Theme keys for the 3D graph: a theme or your own `colors.toml` may set `graph_background`,
  `graph_ramp_start`, `graph_ramp_middle`, `graph_ramp_end`, `graph_edge`, `graph_glow` and
  `graph_label`. With `graph_edge`, the edges from the open folder to its top-level items are
  drawn in it. All are optional and followed live; ramp stops and labels are still kept
  readable on the graph's background. Without them nothing changes.
- A grid style for the graph, switched on with `graph_style = "grid"`: light lines on a dark
  floor. A floor grid under the tree in place of the stars, turning with it and fading into the
  distance: its nearest lines at 40 % of the edge colour (lifted toward the text colour where that
  would not show, so the floor stands out at 1.8 : 1 on light themes too), and still under the
  tree when zoomed in, brighter edges with a soft glow in their own colour, and nodes drawn as lit discs.
- `--print-theme` reports the graph's `style`, `background`, `glow`, whether it has `stars`
  or a `grid`, and the floor's `floor_alpha` and `floor_near` (the colour its nearest lines show), all after the theme's graph keys.

## [0.9.0] - 2026-12-03

### Added

- Tree lines in the list view, the same as in Folio: a guide runs down from each open folder and
  turns into each of its items with a small curve. Four styles: No lines (the default), Quiet
  (thin and faint, in the text colour), Git graph (a colour per level, with dots where guides
  start and at folders) and Trace (quiet, plus the way from the top down to the cursor's item in
  the accent colour). Chosen from a button in the top bar, View > Tree Lines or Preferences,
  stepped with `L` and `Shift+L` in the list view, kept across restarts and shared by every tab
  and window. The lines follow the zoom and the display scale, scroll with the rows and are
  mirrored right to left. With no lines the rows are never read for them.

### Removed

- The old guide lines drawn from box-drawing characters in each row; the Quiet style takes
  their place.

## [0.8.1] - 2026-12-03

### Fixed

- A label in the graph starts just right of its node's edge, whatever the node's size; the larger
  nodes of 0.8.0 covered the first letter of their own name.
- Labels have a soft outline in the background colour (2 px, 60 %), so edges behind a name no
  longer run through its letters.

### Changed

- On light themes the graph's ramp colours read at 3.5 : 1 instead of 3 : 1 and edges are drawn
  at 42 % instead of 36 %, so the palest themes (Rose Pine) gain a little weight; dark themes
  keep 3 : 1 and 26 %.
- On light themes the soft glow under each pulse is drawn at 10 % instead of 18 %, so it no longer
  leaves a grey stain round the dot; dark themes keep 18 %.
- The grey ramp of black and white themes starts at the text colour mixed 15 % into the
  background instead of the text colour itself, so the largest nodes in Omarchy's White are dark
  grey, not solid black.
- `--print-theme` and `--watch-theme` also report the label outline (`label_halo`,
  `label_halo_alpha`, `label_halo_width`) and the opacity of the glow round a pulse
  (`glow_alpha`).

## [0.8.0] - 2026-12-02

### Added

- A new look for the 3D graph, still all in the theme's colours:
  - The top-level folders are spread over the whole colour ramp, however few there are: six
    folders run from the theme's cyan through magenta to yellow instead of six shades of cyan. A
    single top-level item takes the ramp's middle colour; more than 25 take the 25 colours in
    turn, as before.
  - Edges take the colour of the branch they lead into, so each top-level folder shows as an arm
    of its own colour. They are stronger (26 % in dark themes, 36 % in light ones) and a little
    wider (0.8 px).
  - Every ramp colour reads at 3 : 1 on the background: one that does not is mixed toward the
    text colour by the least amount that does (in Catppuccin Latte, Rose Pine, Flexoki Light and
    Matte Black).
  - Themes whose cyan, magenta and yellow are one grey (within 30 in every channel, as Omarchy's
    White) get a ramp of greys instead: the text colour mixed 0, 25 and 50 % into the background,
    each made readable the same way, so the folders still differ.
  - Small labels read at 4.5 : 1 (they were as low as 1.7 : 1) and use the small text size
    instead of the tiny one.
  - Nodes are larger (a file is about a pixel in radius at the opening view) and far nodes less
    faint (42 % and 72 % for the far and middle bands, were 30 % and 60 %); the galaxy fills half
    of the pane's shorter side instead of 40 %.
  - On light themes the stars are a faint dust behind the nodes instead of nearly as dark as them.
  - The ring round the selected node is in the theme's accent and 2 px wide.
- `--print-theme` and `--watch-theme` report the graph's look under `graph`: the ramp's three
  colours, the edge colour, alpha and width, the bright and dim label colours, the star and
  selection colours, the ring's width, the three depth bands' alphas and the view share. The
  window and the report take these from the same place.

### Fixed

- The graph's drawing speed test no longer fails on a busy machine: it checks that 95 % of the
  gaps between frames are under 50 ms instead of the single longest one, so one frame the
  scheduler holds back while other programs run does not count, and a graph that is really slow
  to draw still fails.

## [0.6.1] - 2026-12-02

### Fixed

- The icon themes are walked for the folders the environment named when an icon was asked for.
  The walk read the environment again on its own thread, so a change made meanwhile could leave
  an index of one set of folders filed under another.
- The window tests no longer depend on the machine they run on: each has its own home folder,
  system data folders with only the MIME database, and the hicolor icon theme, so no installed
  icon theme, application or thumbnailer, and no Qt platform theme, changes what they see. The
  custom icon test failed when the desktop named an icon theme with a folder icon.

### Changed

- The default application and custom icon tests say, when a check fails, what the window showed:
  the open menu's rows, the icon's state, the chooser's rows, the rename field and `icons.json`.

## [0.6.0] - 2026-12-02

### Added

- The look follows Omarchy completely and live: all of the theme's colours, light and dark, from
  `~/.config/faira/colors.toml` or the current Omarchy theme, with a built-in palette from
  Omarchy's Tokyo Night and Catppuccin Latte that follows the desktop's light or dark preference.
- Corners follow Hyprland's window rounding, refreshed when Hyprland reloads its configuration.
- Text sizes follow Omarchy's `[font] base-size`, and file and place icons the icon theme the
  Omarchy theme names.
- `--print-theme`, `--watch-theme` and `--check-ui --screenshot <file>`.

### Changed

- The 3D graph view takes its colours from the theme, so it fits any Omarchy theme, light or
  dark.

## [0.1.0] - 2026-12-02

### Added

- Faira starts from Riley Files 0.8.0, with every feature it had (the 3D graph view included),
  plus its icons from the installed icon theme for files, folders and places.
- The colours follow the active Omarchy theme, read from
  `~/.local/state/omarchy/current/theme/colors.toml`.
- A new icon: a filing drawer with three hanging files.
- `.clang-format` in Qt's coding style, with every C++ file formatted by it.

### Changed

- Renamed from Riley Files to Faira: the program, its libraries, services (`faira-changes`,
  `faira-indexer`), settings, cache and config paths, environment variables and translations.
- Relicensed under MIT OR Apache-2.0.
