// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "palette.h"

#include <QHash>

namespace Palette {

namespace {

// Omarchy's tokyo-night/colors.toml.
const QHash<QString, QString> &dark()
{
    static const QHash<QString, QString> colours{
        { QStringLiteral("accent"), QStringLiteral("#7aa2f7") },
        { QStringLiteral("selection"), QStringLiteral("#292e42") },
        { QStringLiteral("muted"), QStringLiteral("#414868") },
        { QStringLiteral("background"), QStringLiteral("#1a1b26") },
        { QStringLiteral("dark_background"), QStringLiteral("#13141c") },
        { QStringLiteral("darker_background"), QStringLiteral("#0e0e14") },
        { QStringLiteral("lighter_background"), QStringLiteral("#24283b") },
        { QStringLiteral("foreground"), QStringLiteral("#a9b1d6") },
        { QStringLiteral("dark_foreground"), QStringLiteral("#565f89") },
        { QStringLiteral("light_foreground"), QStringLiteral("#b4bee6") },
        { QStringLiteral("bright_foreground"), QStringLiteral("#c0caf5") },
        { QStringLiteral("red"), QStringLiteral("#f7768e") },
        { QStringLiteral("yellow"), QStringLiteral("#e0af68") },
        { QStringLiteral("orange"), QStringLiteral("#eb927b") },
        { QStringLiteral("green"), QStringLiteral("#9ece6a") },
        { QStringLiteral("cyan"), QStringLiteral("#449dab") },
        { QStringLiteral("blue"), QStringLiteral("#7aa2f7") },
        { QStringLiteral("magenta"), QStringLiteral("#ad8ee6") },
    };
    return colours;
}

// Omarchy's catppuccin-latte/colors.toml.
const QHash<QString, QString> &light()
{
    static const QHash<QString, QString> colours{
        { QStringLiteral("accent"), QStringLiteral("#1e66f5") },
        { QStringLiteral("selection"), QStringLiteral("#ccd0da") },
        { QStringLiteral("muted"), QStringLiteral("#acb0be") },
        { QStringLiteral("background"), QStringLiteral("#eff1f5") },
        { QStringLiteral("dark_background"), QStringLiteral("#e3e4e8") },
        { QStringLiteral("darker_background"), QStringLiteral("#d7d8dc") },
        { QStringLiteral("lighter_background"), QStringLiteral("#dce0e8") },
        { QStringLiteral("foreground"), QStringLiteral("#4c4f69") },
        { QStringLiteral("dark_foreground"), QStringLiteral("#9ca0b0") },
        { QStringLiteral("light_foreground"), QStringLiteral("#5c5f77") },
        { QStringLiteral("bright_foreground"), QStringLiteral("#4c4f69") },
        { QStringLiteral("red"), QStringLiteral("#d20f39") },
        { QStringLiteral("yellow"), QStringLiteral("#df8e1d") },
        { QStringLiteral("orange"), QStringLiteral("#d84e2b") },
        { QStringLiteral("green"), QStringLiteral("#40a02b") },
        { QStringLiteral("cyan"), QStringLiteral("#179299") },
        { QStringLiteral("blue"), QStringLiteral("#1e66f5") },
        { QStringLiteral("magenta"), QStringLiteral("#ea76cb") },
    };
    return colours;
}

} // namespace

QStringList keys()
{
    QStringList list;
    list.reserve(qsizetype(Keys.size()));
    for (const char *key : Keys)
        list.append(QString::fromLatin1(key));
    return list;
}

QString builtin(Mode mode, const QString &key)
{
    return (mode == Mode::Light ? light() : dark()).value(key);
}

QHash<QString, QString> neonGridGraph()
{
    return {
        { QStringLiteral("graph_background"), QStringLiteral("#050a11") },
        { QStringLiteral("graph_ramp_start"), QStringLiteral("#19e3ff") },
        { QStringLiteral("graph_ramp_middle"), QStringLiteral("#a07bff") },
        { QStringLiteral("graph_ramp_end"), QStringLiteral("#ff8a1f") },
        { QStringLiteral("graph_edge"), QStringLiteral("#13b5d6") },
        { QStringLiteral("graph_glow"), QStringLiteral("#ff8a1f") },
        { QStringLiteral("graph_label"), QStringLiteral("#e6fbff") },
    };
}

} // namespace Palette
