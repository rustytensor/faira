// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "appearance.h"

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
#include <iterator>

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

// A colour as its three channels, 0 to 255.
struct Rgb
{
    int r = 0;
    int g = 0;
    int b = 0;

    // "#rrggbb", as the palette keeps colours (ThemeColors and Palette make sure of it).
    static Rgb of(const QString &name)
    {
        const auto channel = [&name](int at) { return name.mid(at, 2).toInt(nullptr, 16); };
        return { channel(1), channel(3), channel(5) };
    }
    QString name() const
    {
        return QStringLiteral("#%1%2%3")
                .arg(r, 2, 16, QLatin1Char('0'))
                .arg(g, 2, 16, QLatin1Char('0'))
                .arg(b, 2, 16, QLatin1Char('0'));
    }
};

// `from` moved toward `to` by `share` (0 to 1), each channel rounded.
Rgb mix(const Rgb &from, const Rgb &to, double share)
{
    const auto channel = [share](int a, int b) { return int(std::lround(a + (b - a) * share)); };
    return { channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b) };
}

// WCAG relative luminance.
double luminance(const Rgb &colour)
{
    const auto linear = [](int channel) {
        const double c = channel / 255.0;
        return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(colour.r) + 0.7152 * linear(colour.g) + 0.0722 * linear(colour.b);
}

// WCAG contrast ratio, 1 to 21.
double contrast(const Rgb &a, const Rgb &b)
{
    const double la = luminance(a);
    const double lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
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
      m_iconsFile(m_stateHome + QStringLiteral("/omarchy/current/theme/icons.theme"))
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

QVariantMap Appearance::colors() const
{
    QVariantMap map;
    for (auto it = m_colours.cbegin(); it != m_colours.cend(); ++it)
        map.insert(it.key(), it.value());
    return map;
}

QString Appearance::treeMark() const
{
    const auto rgbOf = [this](const char *key) { return Rgb::of(colour(QLatin1String(key))); };
    const Rgb muted = rgbOf("muted");
    const Rgb foreground = rgbOf("foreground");
    const Rgb background = rgbOf("background");
    const Rgb selection = rgbOf("selection");
    // The weakest of its two contrasts decides; where no step reaches it, the step that comes
    // closest, which is never louder than the names themselves.
    Rgb best = muted;
    double bestLeast = -1;
    for (int step = 0; step <= 100; ++step) {
        const Rgb mark = mix(muted, foreground, step / 100.0);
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

double Appearance::mutedShare() const
{
    const auto rgbOf = [this](const char *key) { return Rgb::of(colour(QLatin1String(key))); };
    const Rgb background = rgbOf("background");
    const Rgb foreground = rgbOf("foreground");
    const Rgb surfaces[] = { rgbOf("dark_background"), background, rgbOf("selection"),
                             rgbOf("lighter_background") };
    for (int step = 60; step <= 100; ++step) {
        const Rgb text = mix(background, foreground, step / 100.0);
        if (std::all_of(std::begin(surfaces), std::end(surfaces), [&text](const Rgb &surface) {
                return contrast(text, surface) >= MutedContrast;
            }))
            return step / 100.0;
    }
    return 1.0;
}

QString Appearance::textMuted() const
{
    return mix(Rgb::of(colour(QStringLiteral("background"))),
               Rgb::of(colour(QStringLiteral("foreground"))), mutedShare())
            .name();
}

QString Appearance::textFaint() const
{
    return mix(Rgb::of(colour(QStringLiteral("background"))),
               Rgb::of(colour(QStringLiteral("foreground"))), mutedShare() - 0.08)
            .name();
}

QString Appearance::selectedRow() const
{
    const double wash = m_mode == Palette::Mode::Light ? 0.20 : 0.22;
    return mix(Rgb::of(colour(QStringLiteral("background"))),
               Rgb::of(colour(QStringLiteral("accent"))), wash)
            .name();
}

QString Appearance::selectedStripe() const
{
    const Rgb fill = Rgb::of(selectedRow());
    const Rgb accent = Rgb::of(colour(QStringLiteral("accent")));
    const Rgb text = Rgb::of(colour(QStringLiteral("foreground")));
    // Steps of 0.05 toward the text; the text itself when even it does not reach it.
    for (int step = 0; step <= 20; ++step) {
        const Rgb stripe = mix(accent, text, step / 20.0);
        if (contrast(stripe, fill) >= StripeContrast)
            return stripe.name();
    }
    return text.name();
}

QString Appearance::strongText(const QString &surface) const
{
    const Rgb fill = Rgb::of(surface);
    const Rgb text = Rgb::of(colour(QStringLiteral("foreground")));
    const Rgb end = m_mode == Palette::Mode::Light ? Rgb{ 0, 0, 0 } : Rgb{ 255, 255, 255 };
    for (int step = 0; step <= 20; ++step) {
        const Rgb shown = mix(text, end, step / 20.0);
        if (contrast(shown, fill) >= SelectedTextContrast)
            return shown.name();
    }
    return end.name();
}

QString Appearance::selectedText() const
{
    return strongText(selectedRow());
}

QString Appearance::cardText() const
{
    return strongText(colour(QStringLiteral("lighter_background")));
}

QString Appearance::dangerLabel() const
{
    const Rgb danger = Rgb::of(colour(QStringLiteral("red")));
    const Rgb onAccent =
            Rgb::of(colour(m_mode == Palette::Mode::Light ? QStringLiteral("lighter_background")
                                                          : QStringLiteral("darker_background")));
    if (contrast(onAccent, danger) >= MutedContrast)
        return onAccent.name();
    const Rgb black{ 0, 0, 0 };
    const Rgb white{ 255, 255, 255 };
    return (contrast(black, danger) >= contrast(white, danger) ? black : white).name();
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
    if (path.isEmpty()) {
        for (const QString &key : Palette::keys())
            colours.insert(key, Palette::builtin(mode, key));
    } else {
        const ThemeColors::File file = ThemeColors::parse(readSome(path));
        mode = file.parsed ? file.mode : Palette::Mode::Dark;
        colours = ThemeColors::resolve(file);
    }

    double base = baseSizeIn(m_userShell);
    if (base <= 0)
        base = baseSizeIn(m_themeShell);
    if (base <= 0)
        base = DesignBaseSize;

    QString icons;
    if (QFile file(m_iconsFile); file.open(QIODevice::ReadOnly | QIODevice::Text))
        icons = QString::fromUtf8(file.readLine(1024)).trimmed();

    watchAgain();
    if (source == m_source && path == m_path && mode == m_mode && colours == m_colours
        && base == m_baseSize && icons == m_iconTheme)
        return;
    const bool iconsChanged = icons != m_iconTheme;
    m_source = source;
    m_path = path;
    m_mode = mode;
    m_colours = colours;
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
    paths.removeDuplicates();
    if (!paths.isEmpty())
        m_watcher.addPaths(paths);
}
