// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

// The theme Faira follows, without a window: reading colors.toml and shell.toml, the built-in
// palette, which file wins, following edits, switches and files that come and go, Hyprland's
// rounding through a stand-in hyprctl and event socket, and the JSON of --print-theme. Keys
// Faira does not use, such as those an older version read, are ignored.

#include "appearance.h"
#include "hyprlandrounding.h"
#include "palette.h"
#include "themecolors.h"
#include "themereport.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <cmath>
#include <memory>

#include <sys/stat.h>

using namespace Qt::StringLiterals;

namespace {

// Changes on disk must show within this long (the window promises 1.5 s).
constexpr int liveMs = 1500;

bool writeFile(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate)
            && file.write(bytes) == bytes.size();
}

// Sets an environment variable for one test and puts back what was there.
class EnvFor
{
public:
    EnvFor(const char *name, const QByteArray &value)
        : m_name(name), m_had(qEnvironmentVariableIsSet(name)), m_before(qgetenv(name))
    {
        qputenv(name, value);
    }
    ~EnvFor()
    {
        if (m_had)
            qputenv(m_name, m_before);
        else
            qunsetenv(m_name);
    }
    EnvFor(const EnvFor &) = delete;
    EnvFor &operator=(const EnvFor &) = delete;

private:
    const char *m_name;
    bool m_had;
    QByteArray m_before;
};

// A home of its own: XDG_CONFIG_HOME and XDG_STATE_HOME in a temporary folder, no Hyprland.
struct Home
{
    QTemporaryDir dir;
    EnvFor config{ "XDG_CONFIG_HOME", QFile::encodeName(dir.filePath(u"config"_s)) };
    EnvFor state{ "XDG_STATE_HOME", QFile::encodeName(dir.filePath(u"state"_s)) };
    EnvFor hyprland{ "HYPRLAND_INSTANCE_SIGNATURE", QByteArray() };

    Home()
    {
        QDir().mkpath(dir.filePath(u"config"_s));
        QDir().mkpath(dir.filePath(u"state"_s));
    }
    QString current() const { return dir.filePath(u"state/omarchy/current"_s); }
    QString omarchyColours() const { return current() + u"/theme/colors.toml"_s; }
    QString userColours() const { return dir.filePath(u"config/faira/colors.toml"_s); }
};

// The WCAG contrast ratio of two colours, 1 to 21.
double contrast(const QColor &a, const QColor &b)
{
    const auto luminance = [](const QColor &colour) {
        const auto linear = [](int channel) {
            const double c = channel / 255.0;
            return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * linear(colour.red()) + 0.7152 * linear(colour.green())
                + 0.0722 * linear(colour.blue());
    };
    const double la = luminance(a);
    const double lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

const QByteArray tokyo = "mode = \"dark\"\naccent = \"#7aa2f7\"\nbackground = \"#1a1b26\"\n";
const QByteArray latte = "mode = \"light\"\naccent = \"#1e66f5\"\nbackground = \"#eff1f5\"\n";

} // namespace

class ThemeTests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();

    void valueForms();
    void valuesIgnored();
    void tablesAndMode();
    void unreadableFile();
    void partialThemeTakesBuiltinOfItsMode();
    void builtinPaletteIsOmarchys();
    void tomlValueInItsSection();
    void textSizeArithmetic();

    void fileOrder();
    void followsEditsAndSwitches();
    void followsFilesComingAndGoing();
    void followsTextSizeAndIcons();
    void quietWhileNothingChanges();

    void hyprctlAnswers();
    void hyprlandRounding();
    void hyprlandUnusable();

    void reportJson();
    void oldThemeKeysIgnored();
};

void ThemeTests::initTestCase()
{
    // Without a session bus the built-in palette is dark at once; the tests rely on that.
    QVERIFY(!qEnvironmentVariable("DBUS_SESSION_BUS_ADDRESS").isEmpty());
}

void ThemeTests::valueForms()
{
    const ThemeColors::File file =
            ThemeColors::parse("# A theme written by hand.\n"
                               "mode = \"dark\"\n"
                               "accent = #ABCDEF\n"
                               "selection = '#102030'   # quoted the other way\n"
                               "muted = \"#405060\" # with a comment\n"
                               "blue=  \"#0A0B0C\"\n"
                               "\tgreen\t=\t\"#00ff00\"\t\n"
                               "cyan = #11aa22 # a bare value with a comment\n");
    QVERIFY(file.parsed);
    QCOMPARE(file.colours.value(u"accent"_s), u"#abcdef"_s);
    QCOMPARE(file.colours.value(u"selection"_s), u"#102030"_s);
    QCOMPARE(file.colours.value(u"muted"_s), u"#405060"_s);
    QCOMPARE(file.colours.value(u"blue"_s), u"#0a0b0c"_s);
    QCOMPARE(file.colours.value(u"green"_s), u"#00ff00"_s);
    QCOMPARE(file.colours.value(u"cyan"_s), u"#11aa22"_s);
}

void ThemeTests::valuesIgnored()
{
    const ThemeColors::File file = ThemeColors::parse("red = \"rgba(255, 0, 0, 1)\"\n"
                                                      "green = \"green\"\n"
                                                      "blue = \"#abc\"\n"
                                                      "cyan = \"#aabbccdd\"\n"
                                                      "magenta = \"#gg0000\"\n"
                                                      "yellow = \"\"\n"
                                                      "orange = \"#123456\n"
                                                      "= \"#123456\"\n");
    QVERIFY(file.parsed);
    QVERIFY2(file.colours.isEmpty(), qPrintable(file.colours.keys().join(u' ')));
    const QHash<QString, QString> resolved = ThemeColors::resolve(file);
    QCOMPARE(resolved.value(u"red"_s), u"#f7768e"_s);
    QCOMPARE(resolved.value(u"green"_s), u"#9ece6a"_s);
}

void ThemeTests::tablesAndMode()
{
    // Colours and mode count only at the top level, before the first table.
    ThemeColors::File file = ThemeColors::parse(
            "accent = \"#111111\"\n[bar]\nbackground = \"#222222\"\nmode = \"light\"\n");
    QCOMPARE(file.mode, Palette::Mode::Dark);
    QCOMPARE(file.colours.value(u"accent"_s), u"#111111"_s);
    QVERIFY(!file.colours.contains(u"background"_s));

    QCOMPARE(ThemeColors::parse("mode = 'light'").mode, Palette::Mode::Light);
    QCOMPARE(ThemeColors::parse("mode = \"Light\"").mode, Palette::Mode::Light);
    QCOMPARE(ThemeColors::parse("mode = \"dim\"").mode, Palette::Mode::Dark);
    QCOMPARE(ThemeColors::parse("").mode, Palette::Mode::Dark);
    QVERIFY(ThemeColors::parse("").parsed);
}

void ThemeTests::unreadableFile()
{
    QByteArray binary("mode = \"light\"\naccent = \"#123456\"\n");
    binary.append('\0');
    binary.append("\xff\xfe\x01\x02", 4);
    const ThemeColors::File file = ThemeColors::parse(binary);
    QVERIFY(!file.parsed);
    const QHash<QString, QString> resolved = ThemeColors::resolve(file);
    QCOMPARE(resolved.value(u"background"_s), u"#1a1b26"_s);
    QCOMPARE(resolved.value(u"accent"_s), u"#7aa2f7"_s);

    // Broken UTF-8 alone is enough.
    QVERIFY(!ThemeColors::parse("accent = \"#123456\" \xc3\x28\n").parsed);
}

void ThemeTests::partialThemeTakesBuiltinOfItsMode()
{
    const QHash<QString, QString> resolved =
            ThemeColors::resolve(ThemeColors::parse("mode = \"light\"\naccent = \"#123456\"\n"));
    QCOMPARE(resolved.size(), qsizetype(Palette::Keys.size()));
    QCOMPARE(resolved.value(u"accent"_s), u"#123456"_s);
    QCOMPARE(resolved.value(u"background"_s), u"#eff1f5"_s);
    QCOMPARE(resolved.value(u"red"_s), u"#d20f39"_s);
}

void ThemeTests::builtinPaletteIsOmarchys()
{
    // Omarchy's tokyo-night and catppuccin-latte colors.toml, key by key.
    const QStringList dark{ u"#7aa2f7"_s, u"#292e42"_s, u"#414868"_s, u"#1a1b26"_s, u"#13141c"_s,
                            u"#0e0e14"_s, u"#24283b"_s, u"#a9b1d6"_s, u"#565f89"_s, u"#b4bee6"_s,
                            u"#c0caf5"_s, u"#f7768e"_s, u"#e0af68"_s, u"#eb927b"_s, u"#9ece6a"_s,
                            u"#449dab"_s, u"#7aa2f7"_s, u"#ad8ee6"_s };
    const QStringList light{ u"#1e66f5"_s, u"#ccd0da"_s, u"#acb0be"_s, u"#eff1f5"_s, u"#e3e4e8"_s,
                             u"#d7d8dc"_s, u"#dce0e8"_s, u"#4c4f69"_s, u"#9ca0b0"_s, u"#5c5f77"_s,
                             u"#4c4f69"_s, u"#d20f39"_s, u"#df8e1d"_s, u"#d84e2b"_s, u"#40a02b"_s,
                             u"#179299"_s, u"#1e66f5"_s, u"#ea76cb"_s };
    const QStringList keys = Palette::keys();
    QCOMPARE(keys.size(), 18);
    QCOMPARE(keys.first(), u"accent"_s);
    QCOMPARE(keys.last(), u"magenta"_s);
    for (qsizetype i = 0; i < keys.size(); ++i) {
        QCOMPARE(Palette::builtin(Palette::Mode::Dark, keys.at(i)), dark.at(i));
        QCOMPARE(Palette::builtin(Palette::Mode::Light, keys.at(i)), light.at(i));
    }
    QVERIFY(Palette::builtin(Palette::Mode::Dark, u"brown"_s).isEmpty());
}

void ThemeTests::tomlValueInItsSection()
{
    const QByteArray shell =
            "[bar]\nsize = 3\nbase-size = 99\n\n[font]\n# base-size = 40\nbase-size = 18 # big\n"
            "[popups]\nbase-size = 7\n";
    QCOMPARE(ThemeColors::value(shell, u"font"_s, u"base-size"_s), u"18"_s);
    QCOMPARE(ThemeColors::value(shell, u"bar"_s, u"size"_s), u"3"_s);
    QVERIFY(ThemeColors::value(shell, u"font"_s, u"size"_s).isEmpty());
    QVERIFY(ThemeColors::value("base-size = 5\n", u"font"_s, u"base-size"_s).isEmpty());
}

void ThemeTests::textSizeArithmetic()
{
    QCOMPARE(Appearance::fontNormalFor(12), 14);
    QCOMPARE(Appearance::fontNormalFor(6), 7);
    QCOMPARE(Appearance::fontNormalFor(18), 21);
    QCOMPARE(Appearance::fontNormalFor(13), 15);
}

void ThemeTests::fileOrder()
{
    Home home;
    {
        Appearance appearance;
        QCOMPARE(appearance.source(), u"builtin"_s);
        QVERIFY(appearance.path().isEmpty());
        QCOMPARE(appearance.mode(), u"dark"_s);
        QCOMPARE(appearance.colour(u"background"_s), u"#1a1b26"_s);
        QCOMPARE(appearance.radius(), 8);
        QCOMPARE(appearance.roundingSource(), u"default"_s);
        QCOMPARE(appearance.fontNormal(), 14);
        QVERIFY(appearance.iconTheme().isEmpty());
        QVERIFY(appearance.settled());
        QCOMPARE(appearance.colors().size(), qsizetype(18));
    }
    QVERIFY(writeFile(home.omarchyColours(), latte));
    {
        Appearance appearance;
        QCOMPARE(appearance.source(), u"omarchy"_s);
        QCOMPARE(appearance.path(), home.omarchyColours());
        QCOMPARE(appearance.mode(), u"light"_s);
        QCOMPARE(appearance.colour(u"red"_s), u"#d20f39"_s);
    }
    QVERIFY(writeFile(home.userColours(), "accent = \"#abcdef\"\n"));
    {
        Appearance appearance;
        QCOMPARE(appearance.source(), u"user"_s);
        QCOMPARE(appearance.path(), home.userColours());
        // No mode in the user's file: dark, whatever Omarchy's says.
        QCOMPARE(appearance.mode(), u"dark"_s);
        QCOMPARE(appearance.colour(u"accent"_s), u"#abcdef"_s);
        QCOMPARE(appearance.colour(u"background"_s), u"#1a1b26"_s);
    }
}

void ThemeTests::followsEditsAndSwitches()
{
    Home home;
    QVERIFY(writeFile(home.omarchyColours(), tokyo));
    Appearance appearance;
    QCOMPARE(appearance.colour(u"accent"_s), u"#7aa2f7"_s);

    // Edited in place.
    QVERIFY(writeFile(home.omarchyColours(), "mode = \"dark\"\naccent = \"#00ff99\"\n"));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.colour(u"accent"_s), u"#00ff99"_s, liveMs);

    // The theme folder removed and made again.
    QVERIFY(QDir(home.current() + u"/theme"_s).removeRecursively());
    QVERIFY(writeFile(home.omarchyColours(), latte));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.mode(), u"light"_s, liveMs);
    QCOMPARE(appearance.colour(u"background"_s), u"#eff1f5"_s);

    // A new folder renamed over it.
    QVERIFY(writeFile(home.current() + u"/theme.new/colors.toml"_s, tokyo));
    QVERIFY(QDir(home.current() + u"/theme"_s).removeRecursively());
    QVERIFY(QDir().rename(home.current() + u"/theme.new"_s, home.current() + u"/theme"_s));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.mode(), u"dark"_s, liveMs);

    // current/ itself replaced.
    QVERIFY(writeFile(home.dir.filePath(u"state/omarchy/current.new/theme/colors.toml"_s), latte));
    QVERIFY(QDir(home.current()).removeRecursively());
    QVERIFY(QDir().rename(home.dir.filePath(u"state/omarchy/current.new"_s), home.current()));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.mode(), u"light"_s, liveMs);
    QCOMPARE(appearance.colour(u"accent"_s), u"#1e66f5"_s);
}

void ThemeTests::followsFilesComingAndGoing()
{
    Home home;
    Appearance appearance;
    QCOMPARE(appearance.source(), u"builtin"_s);

    // Omarchy installed after Faira started: no omarchy folder existed at all.
    QVERIFY(writeFile(home.omarchyColours(), latte));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.source(), u"omarchy"_s, liveMs);
    QCOMPARE(appearance.mode(), u"light"_s);

    // A theme of the person's own, then gone again.
    QVERIFY(writeFile(home.userColours(), "mode = \"dark\"\naccent = \"#abcdef\"\n"));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.source(), u"user"_s, liveMs);
    QCOMPARE(appearance.colour(u"accent"_s), u"#abcdef"_s);
    QVERIFY(QFile::remove(home.userColours()));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.source(), u"omarchy"_s, liveMs);
    QCOMPARE(appearance.mode(), u"light"_s);

    // Omarchy removed: the built-in palette.
    QVERIFY(QDir(home.dir.filePath(u"state/omarchy"_s)).removeRecursively());
    QTRY_COMPARE_WITH_TIMEOUT(appearance.source(), u"builtin"_s, liveMs);
    QCOMPARE(appearance.colour(u"background"_s), u"#1a1b26"_s);
}

void ThemeTests::followsTextSizeAndIcons()
{
    Home home;
    QVERIFY(writeFile(home.omarchyColours(), tokyo));
    QVERIFY(writeFile(home.current() + u"/theme/shell.toml"_s,
                      "[bar]\nsize = 3\n\n[font]\nbase-size = 18\n"));
    QVERIFY(writeFile(home.current() + u"/theme/icons.theme"_s, "Yaru-blue-dark\n"));
    Appearance appearance;
    QCOMPARE(appearance.fontNormal(), 21);
    QCOMPARE(appearance.fontScale(), 1.5);
    QCOMPARE(appearance.iconTheme(), u"Yaru-blue-dark"_s);

    // The person's own shell.toml wins over the theme's.
    QVERIFY(writeFile(home.dir.filePath(u"config/omarchy/shell.toml"_s),
                      "[font]\nbase-size = 6\n"));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.fontNormal(), 7, liveMs);
    // One that sets no usable size leaves the theme's.
    QVERIFY(writeFile(home.dir.filePath(u"config/omarchy/shell.toml"_s),
                      "[font]\nbase-size = big\n"));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.fontNormal(), 21, liveMs);

    QVERIFY(writeFile(home.current() + u"/theme/icons.theme"_s, "Papirus-Dark\n"));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.iconTheme(), u"Papirus-Dark"_s, liveMs);
    QVERIFY(QFile::remove(home.current() + u"/theme/icons.theme"_s));
    QTRY_VERIFY_WITH_TIMEOUT(appearance.iconTheme().isEmpty(), liveMs);
}

void ThemeTests::quietWhileNothingChanges()
{
    Home home;
    QVERIFY(writeFile(home.omarchyColours(), tokyo));
    Appearance appearance;
    QSignalSpy changed(&appearance, &Appearance::changed);
    QTest::qWait(400);
    QCOMPARE(changed.count(), 0);
    // A write of the same contents is read again and says nothing.
    QVERIFY(writeFile(home.omarchyColours(), tokyo));
    QTest::qWait(400);
    QCOMPARE(changed.count(), 0);
}

void ThemeTests::hyprctlAnswers()
{
    QCOMPARE(HyprlandRounding::parseAnswer(
                     R"({"option":"decoration:rounding","int":10,"set":true})"),
             10);
    QCOMPARE(HyprlandRounding::parseAnswer(R"({"int": 0})"), 0);
    QVERIFY(!HyprlandRounding::parseAnswer(R"({"int": -3})"));
    QVERIFY(!HyprlandRounding::parseAnswer(R"({"int": 2.5})"));
    QVERIFY(!HyprlandRounding::parseAnswer(R"({"float": 4})"));
    QVERIFY(!HyprlandRounding::parseAnswer("no such option"));
    QVERIFY(!HyprlandRounding::parseAnswer(""));
}

namespace {

// A stand-in Hyprland: hyprctl answers with the number in a file (or fails when it says
// "fail"), and an event socket the test writes lines to.
struct FakeHyprland
{
    QTemporaryDir dir;
    QString rounding = dir.filePath(u"rounding"_s);
    EnvFor path{ "PATH", QFile::encodeName(dir.filePath(u"bin"_s)) + ":/usr/bin:/bin" };
    EnvFor runtime{ "XDG_RUNTIME_DIR", QFile::encodeName(dir.path()) };
    EnvFor signature{ "HYPRLAND_INSTANCE_SIGNATURE", "test" };
    std::unique_ptr<QLocalServer> server;
    QList<QLocalSocket *> clients;

    FakeHyprland()
    {
        const QString hyprctl = dir.filePath(u"bin/hyprctl"_s);
        writeFile(hyprctl,
                  "#!/bin/sh\nvalue=$(cat '" + QFile::encodeName(rounding)
                          + "')\n[ \"$value\" = fail ] && exit 1\n"
                            "printf '{\"option\":\"decoration:rounding\",\"int\":%s,\"set\":true}' "
                            "\"$value\"\n");
        QFile::setPermissions(hyprctl, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QDir().mkpath(dir.filePath(u"hypr/test"_s));
    }
    QString socket() const { return dir.filePath(u"hypr/test/.socket2.sock"_s); }
    bool listen()
    {
        server = std::make_unique<QLocalServer>();
        QObject::connect(server.get(), &QLocalServer::newConnection, server.get(), [this] {
            while (QLocalSocket *client = server->nextPendingConnection())
                clients.append(client);
        });
        return server->listen(socket());
    }
    void send(const QByteArray &lines)
    {
        for (QLocalSocket *client : std::as_const(clients)) {
            client->write(lines);
            client->flush();
        }
    }
    void close()
    {
        for (QLocalSocket *client : std::as_const(clients))
            client->disconnectFromServer();
        clients.clear();
        server.reset();
    }
};

} // namespace

void ThemeTests::hyprlandRounding()
{
    FakeHyprland hypr;
    QVERIFY(writeFile(hypr.rounding, "10"));
    QVERIFY(hypr.listen());
    HyprlandRounding rounding;
    QTRY_VERIFY(rounding.settled());
    QCOMPARE(rounding.radius(), 10);
    QVERIFY(rounding.fromHyprland());
    QTRY_COMPARE(hypr.clients.size(), qsizetype(1));

    // Other events ask nothing; configreloaded asks again.
    QVERIFY(writeFile(hypr.rounding, "0"));
    hypr.send("workspace>>2\nactivewindow>>x,y\n");
    QTest::qWait(300);
    QCOMPARE(rounding.radius(), 10);
    hypr.send("configreloaded>>\n");
    QTRY_COMPARE(rounding.radius(), 0);
    QVERIFY(rounding.fromHyprland());

    // The socket closes (Hyprland restarted): opened again, and asked again once it is.
    hypr.close();
    QVERIFY(writeFile(hypr.rounding, "6"));
    QVERIFY(hypr.listen());
    QTRY_COMPARE_WITH_TIMEOUT(rounding.radius(), 6, 4000);

    // hyprctl failing: the default radius.
    QVERIFY(writeFile(hypr.rounding, "fail"));
    QTRY_COMPARE(hypr.clients.size(), qsizetype(1));
    hypr.send("configreloaded>>\n");
    QTRY_VERIFY(!rounding.fromHyprland());
    QCOMPARE(rounding.radius(), HyprlandRounding::DefaultRadius);
}

void ThemeTests::hyprlandUnusable()
{
    {
        FakeHyprland hypr;
        QVERIFY(writeFile(hypr.rounding, "fail"));
        HyprlandRounding rounding;
        QTRY_VERIFY(rounding.settled());
        QCOMPARE(rounding.radius(), 8);
        QVERIFY(!rounding.fromHyprland());
    }
    {
        // Hyprland named, but no hyprctl to ask.
        FakeHyprland hypr;
        EnvFor noPath("PATH", QFile::encodeName(hypr.dir.filePath(u"nothing"_s)));
        HyprlandRounding rounding;
        QVERIFY(rounding.settled());
        QCOMPARE(rounding.radius(), 8);
    }
    {
        EnvFor noHyprland("HYPRLAND_INSTANCE_SIGNATURE", QByteArray());
        HyprlandRounding rounding;
        QVERIFY(rounding.settled());
        QCOMPARE(rounding.radius(), 8);
        QVERIFY(!rounding.fromHyprland());
    }
}

void ThemeTests::reportJson()
{
    Home home;
    Appearance builtin;
    QJsonObject object = QJsonDocument::fromJson(ThemeReport::json(builtin)).object();
    QCOMPARE(object.keys().size(), 10);
    // The tree's mark: seen at 3 : 1 on the background and on a selected row, quieter than the
    // names, the accent under the pointer.
    {
        const QColor mark(object.value(u"tree_mark"_s).toString());
        const QColor background(builtin.colour(u"background"_s));
        QVERIFY(contrast(mark, background) >= Appearance::TreeMarkContrast);
        QVERIFY(contrast(mark, QColor(builtin.colour(u"selection"_s)))
                >= Appearance::TreeMarkContrast);
        QVERIFY(contrast(mark, background)
                < contrast(QColor(builtin.colour(u"foreground"_s)), background));
        QCOMPARE(object.value(u"tree_mark_hover"_s).toString(), builtin.colour(u"accent"_s));
    }
    QCOMPARE(object.value(u"source"_s).toString(), u"builtin"_s);
    QVERIFY(object.value(u"path"_s).isNull());
    QCOMPARE(object.value(u"mode"_s).toString(), u"dark"_s);
    QCOMPARE(object.value(u"radius"_s).toInt(), 8);
    QCOMPARE(object.value(u"rounding_source"_s).toString(), u"default"_s);
    QCOMPARE(object.value(u"font_normal"_s).toInt(), 14);
    QCOMPARE(object.value(u"icon_theme"_s).toString(), QString());
    QCOMPARE(object.value(u"colors"_s).toObject().size(), 18);
    QVERIFY(!ThemeReport::json(builtin).contains('\n'));

    QVERIFY(writeFile(home.omarchyColours(), latte));
    Appearance omarchy;
    object = QJsonDocument::fromJson(ThemeReport::json(omarchy)).object();
    QCOMPARE(object.value(u"path"_s).toString(), home.omarchyColours());
    QCOMPARE(object.value(u"colors"_s).toObject().value(u"background"_s).toString(), u"#eff1f5"_s);
    QCOMPARE(object.value(u"mode"_s).toString(), u"light"_s);
}

void ThemeTests::oldThemeKeysIgnored()
{
    // Keys of the view older versions had, in a theme and in Faira's own colors.toml: read
    // without a warning, and every other key read as without them.
    QTest::failOnWarning(QRegularExpression(u".*"_s));
    const QByteArray old = [] {
        QByteArray keys;
        for (const char *key :
             { "style = \"grid\"", "pulses = \"trails\"", "edges = \"circuit\"",
               "background = \"#050a11\"", "ramp_start = \"#19e3ff\"", "ramp_middle = \"#a07bff\"",
               "ramp_end = \"#ff8a1f\"", "edge = \"#13b5d6\"", "glow = \"#ff8a1f\"",
               "label = \"#e6fbff\"" })
            keys += "graph_" + QByteArray(key) + "\n";
        return keys;
    }();
    Home home;
    for (const QString &file : { home.omarchyColours(), home.userColours() }) {
        QVERIFY(writeFile(file, tokyo));
        const QByteArray plain = ThemeReport::json(Appearance());
        QVERIFY(writeFile(file, tokyo + old));
        Appearance withOld;
        QCOMPARE(ThemeReport::json(withOld), plain);
        QCOMPARE(withOld.colour(u"background"_s), u"#1a1b26"_s);
        QCOMPARE(ThemeColors::parse(tokyo + old).mode, Palette::Mode::Dark);
    }
}

QTEST_MAIN(ThemeTests)
#include "theme_tests.moc"
