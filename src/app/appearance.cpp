// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "appearance.h"

#include "preferences.h"
#include "themecolors.h"
#include "themeicons.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIcon>

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace {

// How long after a change on disk everything is read again: long enough for a theme switch
// (a folder removed, made again and filled) to finish, short enough to look immediate.
constexpr int settleMs = 120;
// How long the desktop's colour preference is waited for before dark is taken.
constexpr int portalWaitMs = 1000;
// Base sizes outside this range are not a text size anyone means.
constexpr double largestBaseSize = 200;

const QString portalService = QStringLiteral("org.freedesktop.portal.Desktop");
const QString portalPath = QStringLiteral("/org/freedesktop/portal/desktop");
const QString portalSettings = QStringLiteral("org.freedesktop.portal.Settings");
const QString appearanceSpace = QStringLiteral("org.freedesktop.appearance");
const QString colorSchemeKey = QStringLiteral("color-scheme");

// An XDG base folder: the variable when it names an absolute path, else the default under home.
QString baseFolder(const char *variable, const QString &fallback)
{
    const QString set = qEnvironmentVariable(variable);
    if (!set.isEmpty() && QDir::isAbsolutePath(set))
        return QDir::cleanPath(set);
    return QDir::homePath() + u'/' + fallback;
}

QByteArray readSome(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return { };
    return file.read(ThemeColors::MostBytes);
}

// The [font] base-size a shell.toml sets, or 0 when it sets none that is usable.
double baseSizeIn(const QString &path)
{
    if (!QFileInfo(path).isFile())
        return 0;
    const QString text =
            ThemeColors::value(readSome(path), QStringLiteral("font"), QStringLiteral("base-size"));
    bool ok = false;
    const double size = text.toDouble(&ok);
    return ok && std::isfinite(size) && size > 0 && size <= largestBaseSize ? size : 0;
}

// The icon theme Qt named when the first Appearance was made, before Faira set one.
QString desktopIconTheme()
{
    static const QString name = QIcon::themeName();
    return name;
}

// color-scheme as the portal gives it: 1 prefers dark, 2 prefers light, 0 no preference.
Palette::Mode modeFromScheme(const QVariant &answer)
{
    QVariant value = answer;
    // Read() wraps the value in one more variant than ReadOne().
    while (value.metaType() == QMetaType::fromType<QDBusVariant>())
        value = qvariant_cast<QDBusVariant>(value).variant();
    bool ok = false;
    const uint scheme = value.toUInt(&ok);
    return ok && scheme == 2 ? Palette::Mode::Light : Palette::Mode::Dark;
}

} // namespace

Appearance::Appearance(QObject *parent)
    : QObject(parent),
      m_configHome(baseFolder("XDG_CONFIG_HOME", QStringLiteral(".config"))),
      m_stateHome(baseFolder("XDG_STATE_HOME", QStringLiteral(".local/state"))),
      m_userFile(m_configHome + QStringLiteral("/faira/colors.toml")),
      m_omarchyFile(m_stateHome + QStringLiteral("/omarchy/current/theme/colors.toml")),
      m_userShell(m_configHome + QStringLiteral("/omarchy/shell.toml")),
      m_themeShell(m_stateHome + QStringLiteral("/omarchy/current/theme/shell.toml")),
      m_iconsFile(m_stateHome + QStringLiteral("/omarchy/current/theme/icons.theme")),
      m_settingsFile(GraphLooks::settingsFile(m_configHome)),
      m_looksFolder(GraphLooks::folder(m_configHome))
{
    desktopIconTheme();
    for (const QString &key : Palette::keys())
        m_colours.insert(key, Palette::builtin(Palette::Mode::Dark, key));

    m_settle.setSingleShot(true);
    m_settle.setInterval(settleMs);
    connect(&m_settle, &QTimer::timeout, this, &Appearance::reload);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_settle,
            qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_settle, qOverload<>(&QTimer::start));

    connect(&m_rounding, &HyprlandRounding::changed, this, &Appearance::changed);
    connect(&m_rounding, &HyprlandRounding::settledChanged, this, [this] {
        if (settled())
            emit settledChanged();
    });

    // Without a session bus there is no one to ask: dark, at once.
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        bus.connect(portalService, portalPath, portalSettings, QStringLiteral("SettingChanged"),
                    this, SLOT(portalSettingChanged(QString, QString, QDBusVariant)));
        m_portalGuard.setSingleShot(true);
        m_portalGuard.setInterval(portalWaitMs);
        connect(&m_portalGuard, &QTimer::timeout, this, [this] { portalAnswered(m_portalMode); });
        m_portalGuard.start();
        askPortal(true);
    } else {
        m_portalSettled = true;
    }

    reload();
}

const QStringList &Appearance::graphKeys()
{
    static const QStringList keys{
        QStringLiteral("graph_background"),  QStringLiteral("graph_ramp_start"),
        QStringLiteral("graph_ramp_middle"), QStringLiteral("graph_ramp_end"),
        QStringLiteral("graph_edge"),        QStringLiteral("graph_glow"),
        QStringLiteral("graph_label"),
    };
    return keys;
}

QVariantMap Appearance::colors() const
{
    QVariantMap map;
    for (auto it = m_colours.cbegin(); it != m_colours.cend(); ++it)
        map.insert(it.key(), it.value());
    return map;
}

Faira::GraphPalette Appearance::graphPalette() const
{
    // The colours are always "#rrggbb" (ThemeColors and Palette make sure of it).
    const auto rgbOf = [](const QString &name) {
        const auto channel = [&name](int at) { return name.mid(at, 2).toInt(nullptr, 16); };
        return Faira::GraphRgb{ channel(1), channel(3), channel(5) };
    };
    const auto rgb = [this, &rgbOf](const char *key) { return rgbOf(colour(QLatin1String(key))); };
    const auto given = [this, &rgbOf](const char *key) -> std::optional<Faira::GraphRgb> {
        const QString name = m_graphColours.value(QLatin1String(key));
        if (name.isEmpty())
            return std::nullopt;
        return rgbOf(name);
    };
    Faira::GraphTheme theme;
    theme.background = rgb("background");
    theme.foreground = rgb("foreground");
    theme.brightForeground = rgb("bright_foreground");
    theme.accent = rgb("accent");
    theme.cyan = rgb("cyan");
    theme.magenta = rgb("magenta");
    theme.yellow = rgb("yellow");
    theme.light = m_mode == Palette::Mode::Light;
    theme.graphBackground = given("graph_background");
    theme.graphRampStart = given("graph_ramp_start");
    theme.graphRampMiddle = given("graph_ramp_middle");
    theme.graphRampEnd = given("graph_ramp_end");
    theme.graphEdge = given("graph_edge");
    theme.graphGlow = given("graph_glow");
    theme.graphLabel = given("graph_label");
    theme.style = Faira::graphStyleNamed(m_graphStyle);
    theme.pulses = Faira::graphPulsesNamed(m_graphPulses);
    theme.edges = Faira::graphEdgesNamed(m_graphEdges);
    return Faira::GraphLook::paletteFor(theme);
}

QVariantMap Appearance::graph() const
{
    const Faira::GraphPalette palette = graphPalette();
    return {
        { QStringLiteral("background"), palette.background.name() },
        { QStringLiteral("rampStart"), palette.rampStart.name() },
        { QStringLiteral("rampMiddle"), palette.rampMiddle.name() },
        { QStringLiteral("rampEnd"), palette.rampEnd.name() },
        { QStringLiteral("edge"), palette.edge.name() },
        { QStringLiteral("edgeAlpha"), palette.edgeAlpha },
        { QStringLiteral("glowAlpha"), palette.glowAlpha },
        { QStringLiteral("pulse"), palette.pulse.name() },
        { QStringLiteral("star"), palette.star.name() },
        { QStringLiteral("labelBright"), palette.labelBright.name() },
        { QStringLiteral("labelDim"), palette.labelDim.name() },
        { QStringLiteral("selection"), palette.selection.name() },
        { QStringLiteral("style"), Faira::graphStyleName(palette.style) },
        { QStringLiteral("pulses"), Faira::graphPulsesName(palette.pulses) },
        { QStringLiteral("edges"), Faira::graphEdgesName(palette.edges) },
        { QStringLiteral("trunkInEdge"), palette.trunkInEdge },
        { QStringLiteral("floor"), palette.floor.name() },
    };
}

QString Appearance::treeMark() const
{
    using Faira::GraphLook::contrast;
    using Faira::GraphLook::mix;
    const auto rgbOf = [this](const char *key) {
        const QString name = colour(QLatin1String(key));
        const auto channel = [&name](int at) { return name.mid(at, 2).toInt(nullptr, 16); };
        return Faira::GraphRgb{ channel(1), channel(3), channel(5) };
    };
    const Faira::GraphRgb muted = rgbOf("muted");
    const Faira::GraphRgb foreground = rgbOf("foreground");
    const Faira::GraphRgb background = rgbOf("background");
    const Faira::GraphRgb selection = rgbOf("selection");
    // The weakest of its two contrasts decides; where no step reaches it, the step that comes
    // closest, which is never louder than the names themselves.
    Faira::GraphRgb best = muted;
    double bestLeast = -1;
    for (int step = 0; step <= 100; ++step) {
        const Faira::GraphRgb mark = mix(muted, foreground, step / 100.0);
        const double least = std::min(contrast(mark, background), contrast(mark, selection));
        if (least >= TreeMarkContrast)
            return mark.name();
        if (least > bestLeast) {
            bestLeast = least;
            best = mark;
        }
    }
    return best.name();
}

int Appearance::fontNormal() const
{
    return fontNormalFor(m_baseSize);
}

int Appearance::fontNormalFor(double baseSize)
{
    return int(std::lround(14 * baseSize / DesignBaseSize));
}

bool Appearance::settled() const
{
    return m_portalSettled && m_rounding.settled();
}

void Appearance::askPortal(bool readOne)
{
    QDBusMessage call = QDBusMessage::createMethodCall(portalService, portalPath, portalSettings,
                                                       readOne ? QStringLiteral("ReadOne")
                                                               : QStringLiteral("Read"));
    call << appearanceSpace << colorSchemeKey;
    auto *watcher = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(call, portalWaitMs), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, readOne] {
        watcher->deleteLater();
        const QDBusMessage reply = watcher->reply();
        if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()) {
            portalAnswered(modeFromScheme(reply.arguments().constFirst()));
            return;
        }
        // Portals older than version 2 have only Read().
        if (readOne
            && reply.errorName() == QLatin1String("org.freedesktop.DBus.Error.UnknownMethod")) {
            askPortal(false);
            return;
        }
        portalAnswered(Palette::Mode::Dark);
    });
}

void Appearance::portalSettingChanged(const QString &space, const QString &key,
                                      const QDBusVariant &value)
{
    if (space == appearanceSpace && key == colorSchemeKey)
        portalAnswered(modeFromScheme(QVariant::fromValue(value)));
}

void Appearance::portalAnswered(Palette::Mode mode)
{
    m_portalGuard.stop();
    m_portalMode = mode;
    const bool wasSettled = settled();
    m_portalSettled = true;
    reload();
    if (!wasSettled && settled())
        emit settledChanged();
}

void Appearance::reload()
{
    QString source = QStringLiteral("builtin");
    QString path;
    if (QFileInfo(m_userFile).isFile()) {
        source = QStringLiteral("user");
        path = m_userFile;
    } else if (QFileInfo(m_omarchyFile).isFile()) {
        source = QStringLiteral("omarchy");
        path = m_omarchyFile;
    }

    Palette::Mode mode = m_portalMode;
    QHash<QString, QString> colours;
    QHash<QString, QString> themeGraphColours;
    QString themeGraphStyle;
    QString themeGraphPulses;
    QString themeGraphEdges;
    if (path.isEmpty()) {
        for (const QString &key : Palette::keys())
            colours.insert(key, Palette::builtin(mode, key));
    } else {
        const ThemeColors::File file = ThemeColors::parse(readSome(path));
        mode = file.parsed ? file.mode : Palette::Mode::Dark;
        colours = ThemeColors::resolve(file);
        for (const QString &key : graphKeys()) {
            const QString value = file.colours.value(key);
            if (!value.isEmpty())
                themeGraphColours.insert(key, value);
        }
        themeGraphStyle = file.graphStyle;
        themeGraphPulses = file.graphPulses;
        themeGraphEdges = file.graphEdges;
    }

    // The graph look: the theme's own keys, or the chosen look's in their place.
    const QList<GraphLooks::Look> looks = GraphLooks::available(m_looksFolder);
    // Read from the file itself, not through QSettings: its cache in this process is read again
    // only when the file's size or time changes, so a choice rewritten quickly with a name of the
    // same length could be missed.
    const QString wanted = ThemeColors::value(readSome(m_settingsFile), QStringLiteral("graph"),
                                              QStringLiteral("look"));
    const GraphLooks::Look look = GraphLooks::chosen(looks, wanted);
    const QByteArray settings = readSome(m_settingsFile);
    const QString previews = Preferences::graphPreviewsFor(
            ThemeColors::value(settings, QStringLiteral("graph"), QStringLiteral("previews")),
            ThemeColors::value(settings, QStringLiteral("appearance"),
                               QStringLiteral("thumbnails")));
    QHash<QString, QString> graphColours = themeGraphColours;
    QString graphStyle = themeGraphStyle;
    QString graphPulses = themeGraphPulses;
    QString graphEdges = themeGraphEdges;
    if (look.id != GraphLooks::ThemeId) {
        GraphLooks::Keys keys = GraphLooks::keysOf(look);
        graphColours = std::move(keys.colours);
        graphStyle = std::move(keys.style);
        graphPulses = std::move(keys.pulses);
        graphEdges = std::move(keys.edges);
    }

    double base = baseSizeIn(m_userShell);
    if (base <= 0)
        base = baseSizeIn(m_themeShell);
    if (base <= 0)
        base = DesignBaseSize;

    QString icons;
    if (QFile file(m_iconsFile); file.open(QIODevice::ReadOnly | QIODevice::Text))
        icons = QString::fromUtf8(file.readLine(1024)).trimmed();

    // The look's file is watched from here on, even when nothing else changed.
    const bool sameLook = look == m_look;
    m_look = look;
    watchAgain();
    if (sameLook && looks == m_looks && source == m_source && path == m_path && mode == m_mode
        && colours == m_colours && graphColours == m_graphColours && graphStyle == m_graphStyle
        && graphPulses == m_graphPulses && graphEdges == m_graphEdges && base == m_baseSize
        && icons == m_iconTheme && previews == m_graphPreviews)
        return;
    const bool iconsChanged = icons != m_iconTheme;
    m_source = source;
    m_path = path;
    m_mode = mode;
    m_colours = colours;
    m_graphColours = graphColours;
    m_graphStyle = graphStyle;
    m_graphPulses = graphPulses;
    m_graphEdges = graphEdges;
    m_graphPreviews = previews;
    m_looks = looks;
    m_baseSize = base;
    m_iconTheme = icons;
    if (iconsChanged)
        applyIconTheme();
    emit changed();
}

void Appearance::applyIconTheme()
{
    // Without a name from Omarchy the desktop's own theme is used, as before Faira chose one.
    const QString wanted = m_iconTheme.isEmpty() ? desktopIconTheme() : m_iconTheme;
    if (wanted == QIcon::themeName())
        return;
    QIcon::setThemeName(wanted);
    ThemeIcons::instance().refresh();
}

void Appearance::watchAgain()
{
    // A watch stays on what a path named when it was added, so after a switch every path is
    // added again. The folders above each file are watched up to the XDG base folder, so a
    // folder made, removed or renamed over anywhere on the way is seen.
    const QStringList old = m_watcher.files() + m_watcher.directories();
    if (!old.isEmpty())
        m_watcher.removePaths(old);
    QStringList paths;
    const auto chain = [&paths](const QString &file, const QString &base) {
        if (QFileInfo::exists(file))
            paths.append(file);
        QString folder = QFileInfo(file).absolutePath();
        while (true) {
            const bool exists = QFileInfo(folder).isDir();
            if (exists)
                paths.append(folder);
            const bool atBase = folder == base;
            const QString up = QFileInfo(folder).absolutePath();
            // Stop at the base folder, or, when it does not exist yet, at the first folder above
            // it that does.
            if ((atBase && exists) || up == folder || (exists && !folder.startsWith(base)))
                break;
            folder = up;
        }
    };
    chain(m_userFile, m_configHome);
    chain(m_userShell, m_configHome);
    chain(m_omarchyFile, m_stateHome);
    chain(m_themeShell, m_stateHome);
    chain(m_iconsFile, m_stateHome);
    // The choice, the looks' folder (a look made or removed) and the look in use (edited).
    chain(m_settingsFile, m_configHome);
    chain(m_looksFolder, m_configHome);
    if (!m_look.path.isEmpty())
        chain(m_look.path, m_configHome);
    paths.removeDuplicates();
    if (!paths.isEmpty())
        m_watcher.addPaths(paths);
}
