// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

// The theme Faira follows, without a window: reading colors.toml and shell.toml, the built-in
// palette, which file wins, following edits, switches and files that come and go, Hyprland's
// rounding through a stand-in hyprctl and event socket, and the JSON of --print-theme, with the
// graph keys (graph_style and the graph's own colours) a theme may add and the graph looks chosen
// in Faira.

#include "appearance.h"
#include "graphlooks.h"
#include "graphsample.h"
#include "hyprlandrounding.h"
#include "palette.h"
#include "themecolors.h"
#include "themereport.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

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
    QString looks() const { return dir.filePath(u"config/faira/graph-looks"_s); }
    QString look(const QString &slug) const { return looks() + u'/' + slug + u".toml"_s; }
    // Chooses a graph look as Preferences keeps it.
    bool choose(const QByteArray &id) const
    {
        return writeFile(dir.filePath(u"config/faira/faira.conf"_s), "[graph]\nlook=" + id + "\n");
    }
};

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
    void graphKeys();

    void graphLookFiles();
    void graphLookNames();
    void graphLooksChosen();
    void graphLooksLive();

    void graphPulsesKey();
    void graphSampleHook();
    void graphEdgesKey();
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
    QCOMPARE(object.keys().size(), 11);
    // The tree's mark: seen at 3 : 1 on the background and on a selected row, quieter than the
    // names, the accent under the pointer.
    {
        const auto rgb = [](const QString &name) {
            const QColor c(name);
            return Faira::GraphRgb{ c.red(), c.green(), c.blue() };
        };
        const Faira::GraphRgb mark = rgb(object.value(u"tree_mark"_s).toString());
        const Faira::GraphRgb background = rgb(builtin.colour(u"background"_s));
        QVERIFY(Faira::GraphLook::contrast(mark, background) >= Appearance::TreeMarkContrast);
        QVERIFY(Faira::GraphLook::contrast(mark, rgb(builtin.colour(u"selection"_s)))
                >= Appearance::TreeMarkContrast);
        QVERIFY(Faira::GraphLook::contrast(mark, background)
                < Faira::GraphLook::contrast(rgb(builtin.colour(u"foreground"_s)), background));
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

    // The 3D graph's look: the palette the graph library makes of these colours, and its numbers.
    const QJsonObject graph = object.value(u"graph"_s).toObject();
    QCOMPARE(graph.keys(),
             (QStringList{ u"background"_s,
                           u"band_alpha"_s,
                           u"edge"_s,
                           u"edge_alpha"_s,
                           u"edge_width"_s,
                           u"edges"_s,
                           u"floor_alpha"_s,
                           u"floor_near"_s,
                           u"glow"_s,
                           u"glow_alpha"_s,
                           u"grid"_s,
                           u"label_bright"_s,
                           u"label_dim"_s,
                           u"label_halo"_s,
                           u"label_halo_alpha"_s,
                           u"label_halo_width"_s,
                           u"look"_s,
                           u"looks"_s,
                           u"previews"_s,
                           u"pulses"_s,
                           u"ramp"_s,
                           u"selection"_s,
                           u"selection_width"_s,
                           u"star"_s,
                           u"stars"_s,
                           u"style"_s,
                           u"view_share"_s }));
    // No graph keys in the theme: the galaxy, on the theme's background.
    QCOMPARE(graph.value(u"style"_s).toString(), u"galaxy"_s);
    QCOMPARE(graph.value(u"stars"_s).toBool(), true);
    QCOMPARE(graph.value(u"grid"_s).toBool(), false);
    QCOMPARE(graph.value(u"background"_s).toString(), u"#1a1b26"_s);
    QCOMPARE(graph.value(u"floor_alpha"_s).toDouble(), 0.0); // no floor in the galaxy
    QCOMPARE(graph.value(u"pulses"_s).toString(), u"dots"_s);
    QCOMPARE(graph.value(u"edges"_s).toString(), u"straight"_s);
    // No faira.conf: pictures of files in the graph's tooltip.
    QCOMPARE(graph.value(u"previews"_s).toString(), u"tooltip"_s);
    // No look chosen: the desktop theme's, and the three built-in looks offered.
    QCOMPARE(graph.value(u"look"_s).toString(), u"theme"_s);
    QCOMPARE(graph.value(u"looks"_s).toArray(),
             (QJsonArray{ u"theme"_s, u"galaxy"_s, u"neon-grid"_s }));
    const Faira::GraphPalette palette = builtin.graphPalette();
    QCOMPARE(graph.value(u"ramp"_s).toArray(),
             (QJsonArray{ palette.rampStart.name(), palette.rampMiddle.name(),
                          palette.rampEnd.name() }));
    QCOMPARE(graph.value(u"ramp"_s).toArray().at(0).toString(), u"#449dab"_s);
    QCOMPARE(graph.value(u"edge"_s).toString(), palette.edge.name());
    QCOMPARE(graph.value(u"edge_alpha"_s).toDouble(), 0.26);
    QCOMPARE(graph.value(u"edge_width"_s).toDouble(), 0.8);
    QCOMPARE(graph.value(u"label_bright"_s).toString(), u"#c0caf5"_s);
    QCOMPARE(graph.value(u"label_dim"_s).toString(), palette.labelDim.name());
    QCOMPARE(graph.value(u"label_halo"_s).toString(), u"#1a1b26"_s);
    QCOMPARE(graph.value(u"label_halo_alpha"_s).toDouble(), 0.6);
    QCOMPARE(graph.value(u"label_halo_width"_s).toDouble(), 2.0);
    QCOMPARE(graph.value(u"glow_alpha"_s).toDouble(), 0.18);
    QCOMPARE(graph.value(u"glow"_s).toString(), palette.pulse.name());
    QCOMPARE(graph.value(u"star"_s).toString(), u"#c0caf5"_s);
    QCOMPARE(graph.value(u"selection"_s).toString(), u"#7aa2f7"_s);
    QCOMPARE(graph.value(u"selection_width"_s).toDouble(), 2.0);
    QCOMPARE(graph.value(u"band_alpha"_s).toArray(), (QJsonArray{ 0.42, 0.72, 0.95 }));
    QCOMPARE(graph.value(u"view_share"_s).toDouble(), Faira::GraphLook::ViewShare);

    QVERIFY(writeFile(home.omarchyColours(), latte));
    Appearance omarchy;
    object = QJsonDocument::fromJson(ThemeReport::json(omarchy)).object();
    QCOMPARE(object.value(u"path"_s).toString(), home.omarchyColours());
    QCOMPARE(object.value(u"colors"_s).toObject().value(u"background"_s).toString(), u"#eff1f5"_s);
    // A light theme: stronger edges, faint stars.
    QCOMPARE(object.value(u"graph"_s).toObject().value(u"edge_alpha"_s).toDouble(), 0.42);
    QCOMPARE(object.value(u"graph"_s).toObject().value(u"glow_alpha"_s).toDouble(), 0.10);
    QCOMPARE(object.value(u"graph"_s).toObject().value(u"star"_s).toString(),
             omarchy.graphPalette().star.name());
}

void ThemeTests::graphKeys()
{
    // graph_style is read like any value, in any form; the graph's colours like any colour.
    ThemeColors::File file = ThemeColors::parse("graph_style = \"grid\"\ngraph_edge = #00E5FF # x\n"
                                                "graph_glow = '#ff9f1c'\n");
    QCOMPARE(file.graphStyle, u"grid"_s);
    QCOMPARE(file.colours.value(u"graph_edge"_s), u"#00e5ff"_s);
    QCOMPARE(file.colours.value(u"graph_glow"_s), u"#ff9f1c"_s);
    QCOMPARE(ThemeColors::parse("graph_style = grid # bare\n").graphStyle, u"grid"_s);
    // Only the top level counts.
    QCOMPARE(ThemeColors::parse("[graph]\ngraph_style = \"grid\"\n").graphStyle, QString());

    Home home;
    QVERIFY(writeFile(home.omarchyColours(),
                      tokyo
                              + "graph_style = \"grid\"\ngraph_background = \"#000814\"\n"
                                "graph_edge = \"#00e5ff\"\ngraph_glow = \"#ff9f1c\"\n"
                                "graph_label = \"#e6ffff\"\ngraph_ramp_start = \"#00e5ff\"\n"
                                "graph_ramp_end = \"#101010\"\n"));
    Appearance appearance;
    Faira::GraphPalette palette = appearance.graphPalette();
    QCOMPARE(palette.style, Faira::GraphStyle::Grid);
    QCOMPARE(palette.background.name(), u"#000814"_s);
    QCOMPARE(palette.edge.name(), u"#00e5ff"_s);
    QCOMPARE(palette.pulse.name(), u"#ff9f1c"_s);
    QCOMPARE(palette.labelBright.name(), u"#e6ffff"_s);
    QCOMPARE(palette.rampStart.name(), u"#00e5ff"_s);
    QVERIFY(Faira::GraphLook::contrast(palette.rampEnd, palette.background)
            >= Faira::GraphLook::RampContrast);
    // The window's own colours are the theme's: the graph keys are the graph's alone.
    QCOMPARE(appearance.colour(u"background"_s), u"#1a1b26"_s);
    QCOMPARE(appearance.graph().value(u"style"_s).toString(), u"grid"_s);
    QCOMPARE(appearance.graph().value(u"trunkInEdge"_s).toBool(), true);

    QJsonObject graph = QJsonDocument::fromJson(ThemeReport::json(appearance))
                                .object()
                                .value(u"graph"_s)
                                .toObject();
    QCOMPARE(graph.value(u"style"_s).toString(), u"grid"_s);
    QCOMPARE(graph.value(u"stars"_s).toBool(), false);
    QCOMPARE(graph.value(u"grid"_s).toBool(), true);
    QCOMPARE(graph.value(u"edge_alpha"_s).toDouble(), Faira::GraphLook::GridEdgeAlpha);
    QCOMPARE(graph.value(u"background"_s).toString(), u"#000814"_s);
    QCOMPARE(graph.value(u"glow"_s).toString(), u"#ff9f1c"_s);
    QCOMPARE(graph.value(u"label_bright"_s).toString(), u"#e6ffff"_s);
    QCOMPARE(graph.value(u"label_halo"_s).toString(), u"#000814"_s);
    // The floor: its near lines at 0.4, in a colour that stands out at 1.8 : 1.
    QCOMPARE(graph.value(u"floor_alpha"_s).toDouble(), Faira::GraphLook::GridFloorAlpha);
    QCOMPARE(graph.value(u"floor_near"_s).toString(), palette.floorNear().name());
    QVERIFY(Faira::GraphLook::contrast(palette.floorNear(), palette.background)
            >= Faira::GraphLook::GridFloorContrast);

    // Taking graph_style away, live, is the galaxy again; an unknown style is too; invalid colours
    // are ignored as if absent.
    QSignalSpy changed(&appearance, &Appearance::changed);
    QVERIFY(writeFile(home.omarchyColours(),
                      tokyo
                              + "graph_style = \"neon\"\ngraph_edge = \"rgba(0,255,255,1)\"\n"
                                "graph_background = \"cyan\"\n"));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.graphPalette().style, Faira::GraphStyle::Galaxy, liveMs);
    QVERIFY(changed.count() >= 1);
    palette = appearance.graphPalette();
    QCOMPARE(palette.background.name(), u"#1a1b26"_s);
    QCOMPARE(palette.edgeAlpha, Faira::GraphLook::EdgeAlphaDark);
    QVERIFY(!palette.trunkInEdge); // the unreadable graph_edge is as if absent
    const auto rgbOf = [](const QString &name) {
        const QColor c(name);
        return Faira::GraphRgb{ c.red(), c.green(), c.blue() };
    };
    QCOMPARE(palette.edge,
             Faira::GraphLook::mix(palette.background, rgbOf(appearance.colour(u"foreground"_s)),
                                   0.4));

    // The person's own file may switch the grid on too, and a change to a graph key alone is
    // told like any other.
    QVERIFY(writeFile(home.userColours(), latte + "graph_style = \"grid\"\n"));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.source(), u"user"_s, liveMs);
    QCOMPARE(appearance.graphPalette().style, Faira::GraphStyle::Grid);
    QCOMPARE(appearance.mode(), u"light"_s);
    changed.clear();
    QVERIFY(writeFile(home.userColours(),
                      latte + "graph_style = \"grid\"\ngraph_glow = \"#123456\"\n"));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.graphPalette().pulse.name(), u"#123456"_s, liveMs);
    QVERIFY(changed.count() >= 1);
}

void ThemeTests::graphLookFiles()
{
    // Slugs: lower case letters, digits and hyphens.
    QVERIFY(GraphLooks::isSlug(u"deep-sea"));
    QVERIFY(GraphLooks::isSlug(u"80s"));
    QVERIFY(!GraphLooks::isSlug(u"Deep-Sea"));
    QVERIFY(!GraphLooks::isSlug(u"deep_sea"));
    QVERIFY(!GraphLooks::isSlug(u"deep sea"));
    QVERIFY(!GraphLooks::isSlug(u".hidden"));
    QVERIFY(!GraphLooks::isSlug(u"s\u00e9a"));
    QVERIFY(!GraphLooks::isSlug(u""));

    // A look file gives only graph keys: the rest of Faira keeps the theme's colours.
    const GraphLooks::Keys keys = GraphLooks::parse(
            "accent = \"#ff0000\"\nbackground = \"#ffffff\"\ngraph_style = \"grid\"\n"
            "graph_edge = \"#00E5FF\"\ngraph_glow = \"red\"\n");
    QCOMPARE(keys.style, u"grid"_s);
    QCOMPARE(keys.colours, (QHash<QString, QString>{ { u"graph_edge"_s, u"#00e5ff"_s } }));
    QVERIFY(GraphLooks::parse(QByteArray("\xff\xfe\x00\x01", 4)).colours.isEmpty());

    Home home;
    const QString folder = home.looks();
    const QByteArray grid = "graph_style = \"grid\"\n";
    QVERIFY(writeFile(folder + u"/deep-sea.toml"_s, grid));
    QVERIFY(writeFile(folder + u"/Bad.toml"_s, grid));
    QVERIFY(writeFile(folder + u"/under_score.toml"_s, grid));
    QVERIFY(writeFile(folder + u"/theme.toml"_s, grid));
    QVERIFY(writeFile(folder + u"/notes.txt"_s, grid));
    QVERIFY(writeFile(folder + u"/ocean.TOML"_s, grid));
    QVERIFY(writeFile(folder + u"/ocean.toml.bak"_s, grid));
    QVERIFY(writeFile(folder + u"/.hidden.toml"_s, grid));
    QVERIFY(writeFile(folder + u"/exact.toml"_s, QByteArray(GraphLooks::MostBytes, '#')));
    QVERIFY(writeFile(folder + u"/huge.toml"_s, QByteArray(GraphLooks::MostBytes + 1, '#')));
    QVERIFY(QDir().mkpath(folder + u"/folder.toml"_s));
    QVERIFY(::mkfifo(QFile::encodeName(folder + u"/fifo.toml"_s).constData(), 0600) == 0);
    QVERIFY(QFile::link(folder + u"/deep-sea.toml"_s, folder + u"/linked.toml"_s));
    QVERIFY(QFile::link(folder + u"/nowhere"_s, folder + u"/broken.toml"_s));
    QVERIFY(QFile::link(folder + u"/folder.toml"_s, folder + u"/to-folder.toml"_s));
    QCOMPARE(GraphLooks::idsOf(GraphLooks::available(folder)),
             (QStringList{ u"theme"_s, u"galaxy"_s, u"neon-grid"_s, u"deep-sea"_s, u"exact"_s,
                           u"linked"_s }));

    // A file with a built-in look's slug takes its place; the built-ins stay first.
    QVERIFY(writeFile(folder + u"/neon-grid.toml"_s, grid));
    QVERIFY(writeFile(folder + u"/aaa.toml"_s, grid));
    const QList<GraphLooks::Look> looks = GraphLooks::available(folder);
    QCOMPARE(GraphLooks::idsOf(looks),
             (QStringList{ u"theme"_s, u"galaxy"_s, u"neon-grid"_s, u"aaa"_s, u"deep-sea"_s,
                           u"exact"_s, u"linked"_s }));
    QCOMPARE(looks.at(2).path, folder + u"/neon-grid.toml"_s);
    QCOMPARE(GraphLooks::keysOf(looks.at(2)).colours, (QHash<QString, QString>{ }));
    QVERIFY(looks.at(1).path.isEmpty());

    // At most a hundred files, in name order.
    QTemporaryDir many;
    for (int i = 0; i < 120; ++i)
        QVERIFY(writeFile(many.filePath(u"look-%1.toml"_s.arg(i, 3, 10, u'0')), grid));
    const QStringList ids = GraphLooks::idsOf(GraphLooks::available(many.path()));
    QCOMPARE(ids.size(), 3 + GraphLooks::MostFiles);
    QCOMPARE(ids.at(3), u"look-000"_s);
    QCOMPARE(ids.last(), u"look-099"_s);

    // No folder at all: the built-in looks.
    QCOMPARE(GraphLooks::available(home.dir.filePath(u"nowhere"_s)).size(), 3);
}

void ThemeTests::graphLookNames()
{
    QCOMPARE(GraphLooks::nameOf(u"deep-sea"), u"Deep Sea"_s);
    QCOMPARE(GraphLooks::nameOf(u"neon"), u"Neon"_s);
    QCOMPARE(GraphLooks::nameOf(u"80s-retro"), u"80s Retro"_s);
    QCOMPARE(GraphLooks::nameOf(u"a--b-"), u"A B"_s);

    const QList<GraphLooks::Look> looks = GraphLooks::available(QString());
    QCOMPARE(looks.at(0).name, u"Desktop theme"_s);
    QCOMPARE(looks.at(1).name, u"Galaxy"_s);
    QCOMPARE(looks.at(2).name, u"Neon Grid"_s);
    // An id that names no look is the theme's.
    QCOMPARE(GraphLooks::chosen(looks, u"nothing"_s).id, u"theme"_s);
    QCOMPARE(GraphLooks::chosen(looks, QString()).id, u"theme"_s);
    QCOMPARE(GraphLooks::chosen(looks, u"galaxy"_s).id, u"galaxy"_s);
}

void ThemeTests::graphLooksChosen()
{
    const QByteArray neonTheme =
            "mode = \"dark\"\nbackground = \"#070c14\"\nforeground = \"#b4e4ee\"\n"
            "bright_foreground = \"#e6fbff\"\naccent = \"#19e3ff\"\n"
            "graph_style = \"grid\"\ngraph_background = \"#050a11\"\n"
            "graph_ramp_start = \"#19e3ff\"\ngraph_ramp_middle = \"#a07bff\"\n"
            "graph_ramp_end = \"#ff8a1f\"\ngraph_edge = \"#13b5d6\"\ngraph_glow = \"#ff8a1f\"\n"
            "graph_label = \"#e6fbff\"\n";
    Faira::GraphPalette onNeon;
    {
        Home home;
        QVERIFY(writeFile(home.omarchyColours(), neonTheme));
        Appearance appearance;
        QCOMPARE(appearance.graphLook(), u"theme"_s);
        onNeon = appearance.graphPalette();
    }

    Home home;
    QVERIFY(writeFile(home.omarchyColours(),
                      latte
                              + "graph_style = \"grid\"\n"
                                "graph_edge = \"#123456\"\n"));
    {
        // Nothing chosen: the theme's own keys, exactly as before looks.
        Appearance appearance;
        QCOMPARE(appearance.graphLook(), u"theme"_s);
        QCOMPARE(appearance.graphLookIds(),
                 (QStringList{ u"theme"_s, u"galaxy"_s, u"neon-grid"_s }));
        QCOMPARE(appearance.graphPalette().style, Faira::GraphStyle::Grid);
        QVERIFY(appearance.graphPalette().trunkInEdge);
    }
    {
        // Neon Grid on a light desktop: dark, with Neon Grid's own colours and labels.
        QVERIFY(home.choose("neon-grid"));
        Appearance appearance;
        QCOMPARE(appearance.graphLook(), u"neon-grid"_s);
        const Faira::GraphPalette palette = appearance.graphPalette();
        QCOMPARE(palette.style, Faira::GraphStyle::Grid);
        QCOMPARE(palette.background.name(), u"#050a11"_s);
        QCOMPARE(palette.edge.name(), u"#13b5d6"_s);
        QCOMPARE(palette.pulse.name(), u"#ff8a1f"_s);
        QCOMPARE(palette.labelBright, onNeon.labelBright);
        QCOMPARE(palette.labelDim, onNeon.labelDim);
        QCOMPARE(palette.rampStart, onNeon.rampStart);
        QCOMPARE(palette.rampMiddle, onNeon.rampMiddle);
        QCOMPARE(palette.rampEnd, onNeon.rampEnd);
        QCOMPARE(palette.floorNear(), onNeon.floorNear());
        // The rest of Faira keeps the desktop theme.
        QCOMPARE(appearance.mode(), u"light"_s);
        QCOMPARE(appearance.colour(u"background"_s), u"#eff1f5"_s);

        const QJsonObject graph = QJsonDocument::fromJson(ThemeReport::json(appearance))
                                          .object()
                                          .value(u"graph"_s)
                                          .toObject();
        QCOMPARE(graph.value(u"look"_s).toString(), u"neon-grid"_s);
        QCOMPARE(graph.value(u"looks"_s).toArray(),
                 (QJsonArray{ u"theme"_s, u"galaxy"_s, u"neon-grid"_s }));
        QCOMPARE(graph.value(u"background"_s).toString(), u"#050a11"_s);
    }
    {
        // Galaxy: the theme's graph keys are ignored.
        QVERIFY(home.choose("galaxy"));
        Appearance appearance;
        QCOMPARE(appearance.graphLook(), u"galaxy"_s);
        QCOMPARE(appearance.graphPalette().style, Faira::GraphStyle::Galaxy);
        QVERIFY(!appearance.graphPalette().trunkInEdge);
        QCOMPARE(appearance.graphPalette().background.name(), u"#eff1f5"_s);
    }
    {
        // A look of one line is the grid in the theme's colours; the floor stays readable.
        QVERIFY(writeFile(home.look(u"plain"_s), "graph_style = \"grid\"\naccent = \"#ff0000\"\n"));
        QVERIFY(home.choose("plain"));
        Appearance appearance;
        QCOMPARE(appearance.graphLook(), u"plain"_s);
        QCOMPARE(appearance.graphLookIds().last(), u"plain"_s);
        const Faira::GraphPalette palette = appearance.graphPalette();
        QCOMPARE(palette.style, Faira::GraphStyle::Grid);
        QCOMPARE(palette.background.name(), u"#eff1f5"_s);
        QVERIFY(!palette.trunkInEdge); // the theme's graph_edge is not the look's
        QVERIFY(Faira::GraphLook::contrast(palette.floorNear(), palette.background)
                >= Faira::GraphLook::GridFloorContrast);
        QCOMPARE(appearance.colour(u"accent"_s), u"#1e66f5"_s);
    }
    {
        // An id that names no look, and theme.toml, are the theme's look.
        QVERIFY(writeFile(home.look(u"theme"_s), "graph_style = \"galaxy\"\n"));
        for (const QByteArray id : { "nothing", "theme", "Plain", "" }) {
            QVERIFY(home.choose(id));
            Appearance appearance;
            QCOMPARE(appearance.graphLook(), u"theme"_s);
            QCOMPARE(appearance.graphPalette().style, Faira::GraphStyle::Grid);
        }
    }
}

void ThemeTests::graphLooksLive()
{
    Home home;
    QVERIFY(writeFile(home.omarchyColours(), tokyo));
    Appearance appearance;
    QCOMPARE(appearance.graphLook(), u"theme"_s);

    // Chosen while running.
    QVERIFY(home.choose("neon-grid"));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.graphLook(), u"neon-grid"_s, liveMs);
    QCOMPARE(appearance.graphPalette().background.name(), u"#050a11"_s);

    // A look file added, chosen, edited, removed (back to the theme) and made again.
    QVERIFY(writeFile(home.look(u"deep-sea"_s), "graph_background = \"#001020\"\n"));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.graphLookIds().size(), 4, liveMs);
    QVERIFY(home.choose("deep-sea"));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.graphLook(), u"deep-sea"_s, liveMs);
    QCOMPARE(appearance.graphPalette().background.name(), u"#001020"_s);
    QVERIFY(writeFile(home.look(u"deep-sea"_s), "graph_background = \"#002040\"\n"));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.graphPalette().background.name(), u"#002040"_s, liveMs);
    QVERIFY(QFile::remove(home.look(u"deep-sea"_s)));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.graphLook(), u"theme"_s, liveMs);
    QCOMPARE(appearance.graphLookIds().size(), 3);
    QCOMPARE(appearance.graphPalette().background.name(), u"#1a1b26"_s);
    QVERIFY(writeFile(home.look(u"deep-sea"_s), "graph_background = \"#001020\"\n"));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.graphLook(), u"deep-sea"_s, liveMs);

    // The desktop theme switched: a key the look leaves out follows it.
    QVERIFY(writeFile(home.look(u"deep-sea"_s), "graph_style = \"grid\"\n"));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.graphPalette().style, Faira::GraphStyle::Grid, liveMs);
    QCOMPARE(appearance.graphPalette().background.name(), u"#1a1b26"_s);
    QVERIFY(writeFile(home.omarchyColours(), latte));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.graphPalette().background.name(), u"#eff1f5"_s, liveMs);
    QCOMPARE(appearance.graphLook(), u"deep-sea"_s);
}

void ThemeTests::graphPulsesKey()
{
    // graph_pulses is read like graph_style, in any form a value takes.
    QCOMPARE(ThemeColors::parse("graph_pulses = \"trails\"\n").graphPulses, u"trails"_s);
    QCOMPARE(ThemeColors::parse("graph_pulses = 'off' # still\n").graphPulses, u"off"_s);
    QCOMPARE(ThemeColors::parse("graph_pulses=trails\n").graphPulses, u"trails"_s);
    QCOMPARE(ThemeColors::parse("[graph]\ngraph_pulses = \"off\"\n").graphPulses, QString());
    QCOMPARE(GraphLooks::parse("graph_pulses = \"off\"\n").pulses, u"off"_s);

    Home home;
    QVERIFY(writeFile(home.omarchyColours(), tokyo + "graph_pulses = \"trails\"\n"));
    {
        Appearance appearance;
        QCOMPARE(appearance.graphPalette().pulses, Faira::GraphPulseStyle::Trails);
        QCOMPARE(appearance.graph().value(u"pulses"_s).toString(), u"trails"_s);
        const QJsonObject graph = QJsonDocument::fromJson(ThemeReport::json(appearance))
                                          .object()
                                          .value(u"graph"_s)
                                          .toObject();
        QCOMPARE(graph.value(u"pulses"_s).toString(), u"trails"_s);
    }
    // Galaxy ignores the theme's key; Neon Grid has trails whatever the theme says; a look's own
    // key counts, and a look without it has dots.
    const auto pulsesWith = [&home](const QByteArray &look) {
        if (!home.choose(look))
            return QString();
        Appearance appearance;
        return Faira::graphPulsesName(appearance.graphPalette().pulses);
    };
    QCOMPARE(pulsesWith("galaxy"), u"dots"_s);
    QVERIFY(writeFile(home.omarchyColours(), latte + "graph_pulses = \"off\"\n"));
    QCOMPARE(pulsesWith("neon-grid"), u"trails"_s);
    QVERIFY(writeFile(home.look(u"quiet"_s), "graph_pulses = \"off\"\n"));
    QVERIFY(writeFile(home.look(u"plain"_s), "graph_style = \"grid\"\n"));
    QCOMPARE(pulsesWith("quiet"), u"off"_s);
    QCOMPARE(pulsesWith("plain"), u"dots"_s);
    QCOMPARE(pulsesWith("theme"), u"off"_s);

    // Followed live, in the theme and in the chosen look.
    QVERIFY(home.choose("quiet"));
    Appearance appearance;
    QCOMPARE(appearance.graphPalette().pulses, Faira::GraphPulseStyle::Off);
    QVERIFY(writeFile(home.look(u"quiet"_s), "graph_pulses = \"trails\"\n"));
    QTRY_COMPARE_WITH_TIMEOUT(appearance.graphPalette().pulses, Faira::GraphPulseStyle::Trails,
                              liveMs);
}

void ThemeTests::graphSampleHook()
{
    // The command line's numbers: a position from 0 to 1, a zoom above 0, nothing else.
    QCOMPARE(GraphSample::positionFrom(u"0"_s), 0.0);
    QCOMPARE(GraphSample::positionFrom(u"1"_s), 1.0);
    QCOMPARE(GraphSample::positionFrom(u"0.25"_s), 0.25);
    for (const QString &bad :
         { u"-0.1"_s, u"1.5"_s, u"abc"_s, QString(), u"nan"_s, u"0.5x"_s, u" 0.5"_s, u"inf"_s })
        QVERIFY2(!GraphSample::positionFrom(bad), qPrintable(bad));
    QCOMPARE(GraphSample::zoomFrom(u"12"_s), 12.0);
    for (const QString &bad : { u"0"_s, u"-1"_s, u"x"_s, u"nan"_s, QString() })
        QVERIFY2(!GraphSample::zoomFrom(bad), qPrintable(bad));

    // The sample tree: 11 nodes and 10 paths from parent to child, on screen in the 1200 x 800
    // view; trails have tails, dots none, and with pulses off there is no pulse.
    Faira::GraphPalette palette;
    for (const auto style : { Faira::GraphPulseStyle::Dots, Faira::GraphPulseStyle::Trails,
                              Faira::GraphPulseStyle::Off }) {
        palette.pulses = style;
        const QJsonObject sample =
                QJsonDocument::fromJson(GraphSample::json(palette, u"theme"_s, 0.5, 1)).object();
        QCOMPARE(sample.value(u"pulses"_s).toString(), Faira::graphPulsesName(style));
        QCOMPARE(sample.value(u"edges"_s).toString(), u"straight"_s);
        QCOMPARE(sample.value(u"view"_s).toArray(), (QJsonArray{ 1200, 800 }));
        const QJsonArray nodes = sample.value(u"nodes"_s).toArray();
        QCOMPARE(nodes.size(), 11);
        QStringList paths;
        for (const QJsonValue &node : nodes)
            paths.append(node.toObject().value(u"path"_s).toString());
        QCOMPARE(paths.first(), QString());
        QVERIFY(paths.contains(u"docs/old/2019.txt"_s));
        const QJsonArray edges = sample.value(u"paths"_s).toArray();
        QCOMPARE(edges.size(), 10);
        for (const QJsonValue &value : edges) {
            const QJsonObject edge = value.toObject();
            QCOMPARE(edge.value(u"points"_s).toArray().size(), 2);
            const QJsonValue pulse = edge.value(u"pulse"_s);
            if (style == Faira::GraphPulseStyle::Off) {
                QVERIFY(pulse.isNull());
                continue;
            }
            const QJsonArray tail = pulse.toObject().value(u"tail"_s).toArray();
            QCOMPARE(tail.isEmpty(), style == Faira::GraphPulseStyle::Dots);
        }
    }
}

void ThemeTests::graphEdgesKey()
{
    // graph_edges is read like the other graph keys.
    QCOMPARE(ThemeColors::parse("graph_edges = \"circuit\"\n").graphEdges, u"circuit"_s);
    QCOMPARE(ThemeColors::parse("graph_edges='curved' # soft\n").graphEdges, u"curved"_s);
    QCOMPARE(GraphLooks::parse("graph_edges = circuit\n").edges, u"circuit"_s);

    Home home;
    QVERIFY(writeFile(home.omarchyColours(), tokyo + "graph_edges = \"curved\"\n"));
    const auto edgesWith = [&home](const QByteArray &look) {
        if (!home.choose(look))
            return QString();
        Appearance appearance;
        return Faira::graphEdgesName(appearance.graphPalette().edges);
    };
    QCOMPARE(edgesWith("theme"), u"curved"_s);
    // Galaxy is straight whatever the theme says; Neon Grid is circuit; a look's own key counts.
    QCOMPARE(edgesWith("galaxy"), u"straight"_s);
    QCOMPARE(edgesWith("neon-grid"), u"circuit"_s);
    QVERIFY(writeFile(home.look(u"board"_s), "graph_edges = \"circuit\"\n"));
    QCOMPARE(edgesWith("board"), u"circuit"_s);
    {
        Appearance appearance;
        QCOMPARE(appearance.graph().value(u"edges"_s).toString(), u"circuit"_s);
        const QJsonObject graph = QJsonDocument::fromJson(ThemeReport::json(appearance))
                                          .object()
                                          .value(u"graph"_s)
                                          .toObject();
        QCOMPARE(graph.value(u"edges"_s).toString(), u"circuit"_s);
    }

    // The sample hook draws the look's shapes: circuit paths of two to four points, curves of
    // CurveSegments + 1.
    Faira::GraphPalette palette;
    palette.edges = Faira::GraphEdgeShape::Circuit;
    QJsonObject sample =
            QJsonDocument::fromJson(GraphSample::json(palette, u"board"_s, 0.5, 1)).object();
    QCOMPARE(sample.value(u"edges"_s).toString(), u"circuit"_s);
    for (const QJsonValue &edge : sample.value(u"paths"_s).toArray()) {
        const qsizetype points = edge.toObject().value(u"points"_s).toArray().size();
        QVERIFY(points >= 2 && points <= 4);
    }
    palette.edges = Faira::GraphEdgeShape::Curved;
    sample = QJsonDocument::fromJson(GraphSample::json(palette, u"board"_s, 0.5, 1)).object();
    for (const QJsonValue &edge : sample.value(u"paths"_s).toArray())
        QCOMPARE(edge.toObject().value(u"points"_s).toArray().size(),
                 Faira::GraphLook::CurveSegments + 1);
}

QTEST_MAIN(ThemeTests)
#include "theme_tests.moc"
