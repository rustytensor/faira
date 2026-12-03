# Changelog

All notable changes to Faira are recorded here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and Faira uses
[semantic versioning](https://semver.org/).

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
