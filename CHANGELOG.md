# Changelog

All notable changes to Faira are recorded here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and Faira uses
[semantic versioning](https://semver.org/).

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
