// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include <QHash>
#include <QString>
#include <QStringList>

#include <array>

// Faira's built-in palette: the colours the window uses when no theme gives them. Dark is
// Omarchy's Tokyo Night, light is Omarchy's Catppuccin Latte, copied in so Faira looks at home
// without Omarchy installed. Also the colours of the built-in Neon Grid graph look. This file and
// Theme.qml are the only places that hold literal colours.
namespace Palette {

// "dark" or "light", as a colors.toml's mode says.
enum class Mode { Dark, Light };

// The 18 colour keys of Omarchy's colors.toml that Faira uses, in a fixed order.
inline constexpr std::array<const char *, 18> Keys{ "accent",
                                                    "selection",
                                                    "muted",
                                                    "background",
                                                    "dark_background",
                                                    "darker_background",
                                                    "lighter_background",
                                                    "foreground",
                                                    "dark_foreground",
                                                    "light_foreground",
                                                    "bright_foreground",
                                                    "red",
                                                    "yellow",
                                                    "orange",
                                                    "green",
                                                    "cyan",
                                                    "blue",
                                                    "magenta" };

// The keys as strings, in the order of Keys.
QStringList keys();

// The built-in value ("#rrggbb") of a key for a mode, or an empty string for a key that is not
// one of Keys.
QString builtin(Mode mode, const QString &key);

// The graph keys of the built-in Neon Grid look (see GraphLooks), each "#rrggbb": the values of
// the Neon Grid desktop theme.
QHash<QString, QString> neonGridGraph();

} // namespace Palette
