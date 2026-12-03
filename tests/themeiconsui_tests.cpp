// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

// File icons from the icon theme: each file's icon is its MIME type's from the theme in use (the
// theme Qt names, never GNOME's setting; Papirus-Dark when Qt names none and it is installed;
// else hicolor), a folder's its XDG user folder's or the home folder's, a .desktop file's its own
// Icon=; the program's own drawings only for what the theme lacks, or with the option off.

#include "browser.h"
#include "fileiconnames.h"
#include "preferences.h"
#include "themeicons.h"
#include "uiharness.h"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QMimeDatabase>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

using namespace Qt::StringLiterals;
using Faira::FileIconNames;

namespace {

constexpr auto ctrl = Qt::ControlModifier;

// Sets an environment variable for as long as it lives.
class EnvFor
{
public:
    EnvFor(const char *name, const QString &value)
        : m_name(name), m_before(qgetenv(name)), m_was(qEnvironmentVariableIsSet(name))
    {
        qputenv(name, QFile::encodeName(value));
    }
    ~EnvFor()
    {
        if (m_was)
            qputenv(m_name, m_before);
        else
            qunsetenv(m_name);
    }
    EnvFor(const EnvFor &) = delete;
    EnvFor &operator=(const EnvFor &) = delete;

private:
    const char *m_name;
    QByteArray m_before;
    bool m_was;
};

bool writeFile(const QString &path, const QByteArray &bytes)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

const QStringList &themeIcons()
{
    static const QStringList icons{
        u"places/folder"_s,           u"places/folder-music"_s,      u"places/user-home"_s,
        u"mimetypes/text-plain"_s,    u"mimetypes/text-x-generic"_s, u"mimetypes/image-x-generic"_s,
        u"mimetypes/faira-test-app"_s
    };
    return icons;
}

// The theme "FairaTest" under <dataHome>/icons: index.theme (Inherits=hicolor; scalable/places and
// scalable/mimetypes, Size=48, Type=Scalable) and its seven icons.
bool writeTheme(const QString &dataHome)
{
    const QString theme = dataHome + u"/icons/FairaTest"_s;
    const QByteArray index =
            "[Icon Theme]\nName=FairaTest\nComment=Icons for the tests\nInherits=hicolor\n"
            "Directories=scalable/places,scalable/mimetypes\n\n"
            "[scalable/places]\nSize=48\nType=Scalable\nContext=Places\n\n"
            "[scalable/mimetypes]\nSize=48\nType=Scalable\nContext=MimeTypes\n";
    if (!writeFile(theme + u"/index.theme"_s, index))
        return false;
    const QByteArray svg =
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"48\" height=\"48\" viewBox=\"0 0 48 "
            "48\">"
            "<rect x=\"4\" y=\"4\" width=\"40\" height=\"40\" fill=\"#3366aa\"/></svg>\n";
    for (const QString &icon : themeIcons()) {
        if (!writeFile(theme + u"/scalable/"_s + icon + u".svg"_s, svg))
            return false;
    }
    return true;
}

// The fixture folder: notes.txt, photo.png (a real 64x48 picture), data.fairaunknown (bytes
// 00 01 02), readme (text, no extension), app.desktop (Icon=faira-test-app) and the folder Things.
bool writeFixture(const QString &root)
{
    QImage photo(64, 48, QImage::Format_RGB32);
    photo.fill(QColor(0x22, 0x88, 0x44));
    return writeFile(root + u"/notes.txt"_s, "Some notes.\n")
            && photo.save(root + u"/photo.png"_s, "PNG")
            && writeFile(root + u"/data.fairaunknown"_s, QByteArray("\x00\x01\x02", 3))
            && writeFile(root + u"/readme"_s, "Read this first: it is plain text.\n")
            && writeFile(root + u"/app.desktop"_s,
                         "[Desktop Entry]\nType=Application\nName=Faira Test "
                         "App\nExec=true\nIcon=faira-test-app\n")
            && QDir().mkpath(root + u"/Things"_s);
}

// The file name of an image file, or empty.
QString nameOf(const QString &file)
{
    return file.isEmpty() ? QString() : QFileInfo(file).fileName();
}

QQuickItem *findNamed(QQuickItem *parent, const QString &name)
{
    if (!parent)
        return nullptr;
    if (parent->objectName() == name)
        return parent;
    const auto children = parent->childItems();
    for (QQuickItem *child : children) {
        if (QQuickItem *found = findNamed(child, name))
            return found;
    }
    return nullptr;
}

// The icon (FileIcon) on the row of `name` in a view, or null.
QQuickItem *iconOf(QQuickItem *view, const QString &name)
{
    const int row = int(UiHarness::shownNames(view).indexOf(name));
    return row < 0 ? nullptr : findNamed(UiHarness::delegateAt(view, row), u"fileIcon"_s);
}

// What the icon shows: "theme:<file name>" for the theme's icon, "drawn" for the program's own.
QString shownBy(QQuickItem *icon)
{
    if (!icon)
        return u"none"_s;
    QQuickItem *themed = findNamed(icon, u"themeIcon"_s);
    QQuickItem *glyph = findNamed(icon, u"glyph"_s);
    if (themed && themed->isVisible()) {
        const QString source =
                QUrl::fromPercentEncoding(themed->property("source").toUrl().toString().toUtf8());
        return u"theme:"_s + source.section(u'/', -1);
    }
    if (glyph && glyph->isVisible())
        return u"drawn"_s;
    return u"nothing"_s;
}

} // namespace

class ThemeIconsUiTests : public QObject
{
    Q_OBJECT

private slots:
    void cleanup() { QIcon::setThemeName(QString()); }
    void harnessHidesInstalledThemes();
    void walkKeepsTheEnvironmentItWasAskedIn();
    void fileIconsFromTheTheme();
    void iconThemeChosenWithoutGnome();
    void uiRowsShowThemeIcons();
};

void ThemeIconsUiTests::fileIconsFromTheTheme()
{
    UiHarness ui;
    const QString home = ui.scratch() + u"/home"_s;
    QVERIFY(QDir().mkpath(home + u"/Music"_s));
    EnvFor homeFor("HOME", home);
    QVERIFY(writeFile(ui.scratch() + u"/config/user-dirs.dirs"_s,
                      "XDG_MUSIC_DIR=\"$HOME/Music\"\n"));
    QVERIFY(writeTheme(ui.scratch() + u"/data"_s));
    QVERIFY(writeFixture(ui.root()));
    QIcon::setThemeName(u"FairaTest"_s);

    ThemeIcons &icons = ThemeIcons::instance();
    const QString root = ui.root();
    QCOMPARE(nameOf(icons.fileFor(root + u"/notes.txt"_s, false, true)), u"text-plain.svg"_s);
    QCOMPARE(nameOf(icons.fileFor(root + u"/photo.png"_s, false, true)), u"image-x-generic.svg"_s);
    // No application-octet-stream anywhere: the program's own drawing.
    QCOMPARE(nameOf(icons.fileFor(root + u"/data.fairaunknown"_s, false, true)), QString());
    QCOMPARE(nameOf(icons.fileFor(root + u"/readme"_s, false, true)), u"text-plain.svg"_s);
    QCOMPARE(nameOf(icons.fileFor(root + u"/Things"_s, true, true)), u"folder.svg"_s);
    QCOMPARE(nameOf(icons.fileFor(home + u"/Music"_s, true, true)), u"folder-music.svg"_s);
    QCOMPARE(nameOf(icons.fileFor(home, true, true)), u"user-home.svg"_s);
    QCOMPARE(nameOf(icons.fileFor(root + u"/app.desktop"_s, false, true)), u"faira-test-app.svg"_s);

    // In the window: the same icons, and a thumbnail, when shown, still wins.
    QVERIFY(ui.start({ root }));
    ui.press(Qt::Key_1, ctrl);
    QTRY_VERIFY(ui.view(u"grid"_s));
    QQuickItem *grid = ui.view(u"grid"_s);
    QTRY_COMPARE(UiHarness::shownNames(grid).size(), 6);
    QTRY_COMPARE(shownBy(iconOf(grid, u"notes.txt"_s)), u"theme:text-plain.svg"_s);
    QTRY_COMPARE(shownBy(iconOf(grid, u"Things"_s)), u"theme:folder.svg"_s);
    QTRY_COMPARE(shownBy(iconOf(grid, u"data.fairaunknown"_s)), u"drawn"_s);
    QTRY_COMPARE(shownBy(iconOf(grid, u"app.desktop"_s)), u"theme:faira-test-app.svg"_s);
    const int photoRow = int(UiHarness::shownNames(grid).indexOf(u"photo.png"_s));
    QQuickItem *tile = UiHarness::delegateAt(grid, photoRow);
    QQuickItem *thumbnail = findNamed(tile, u"thumbnail"_s);
    QVERIFY(thumbnail);
    QTRY_VERIFY_WITH_TIMEOUT(thumbnail->property("shown").toBool(), 10000);
    QTRY_VERIFY(!iconOf(grid, u"photo.png"_s)->isVisible());
    QVERIFY2(ui.qmlWarnings().isEmpty(), qPrintable(ui.qmlWarnings().join(u'\n')));
}

// A UI test sees only its own icon themes: every folder themes are looked for in is in its
// scratch folder, and the theme is hicolor whatever the desktop names. File types are still known.
void ThemeIconsUiTests::harnessHidesInstalledThemes()
{
    QIcon::setThemeName(u"Adwaita"_s);
    UiHarness ui;
    QCOMPARE(QIcon::themeName(), u"hicolor"_s);
    QCOMPARE(ThemeIcons::themeInUse(), u"hicolor"_s);
    const QStringList folders = FileIconNames::iconFolders();
    for (const QString &folder : folders)
        QVERIFY2(folder.startsWith(ui.scratch() + u'/'), qPrintable(folders.join(u", "_s)));
    QCOMPARE(QMimeDatabase().mimeTypeForFile(u"notes.txt"_s, QMimeDatabase::MatchExtension).name(),
             u"text/plain"_s);
}

// The themes are walked off the UI thread for the environment as it was when the icon was asked
// for: the walk never reads the environment itself, which the UI thread may change meanwhile.
void ThemeIconsUiTests::walkKeepsTheEnvironmentItWasAskedIn()
{
    UiHarness ui;
    QVERIFY(writeTheme(ui.scratch() + u"/data"_s));
    QVERIFY(writeFixture(ui.root()));
    QIcon::setThemeName(u"FairaTest"_s);
    ThemeIcons &icons = ThemeIcons::instance();
    const QString notes = ui.root() + u"/notes.txt"_s;

    // No walk is running yet: an answer that waits finishes any walk and builds its own index,
    // here for a data folder without the theme.
    {
        EnvFor elsewhere("XDG_DATA_HOME", ui.scratch() + u"/before"_s);
        QCOMPARE(icons.fileFor(notes, false, true), QString());
    }

    // Asked without waiting: no answer yet, and a walk starts. The environment then names another
    // data folder, without the theme, until the walk is done.
    QSignalSpy ready(&icons, &ThemeIcons::ready);
    QCOMPARE(icons.fileFor(notes, false), QString());
    {
        EnvFor elsewhere("XDG_DATA_HOME", ui.scratch() + u"/elsewhere"_s);
        QVERIFY(ready.wait(10000));
    }

    // Back in the environment the icon was asked in: the walk built that environment's index, so
    // the answer comes at once.
    QCOMPARE(nameOf(icons.fileFor(notes, false)), u"text-plain.svg"_s);
}

void ThemeIconsUiTests::iconThemeChosenWithoutGnome()
{
    // Qt names a theme: that one.
    QIcon::setThemeName(u"FairaTest"_s);
    QCOMPARE(ThemeIcons::themeInUse(), u"FairaTest"_s);

    // Qt names none: Papirus-Dark when a theme folder of that name is installed, else hicolor.
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    EnvFor home("HOME", scratch.filePath(u"home"_s));
    EnvFor dataHome("XDG_DATA_HOME", scratch.filePath(u"data"_s));
    EnvFor dataDirs("XDG_DATA_DIRS", scratch.filePath(u"system"_s));
    QVERIFY(QDir().mkpath(scratch.filePath(u"data/icons/Papirus-Dark"_s)));
    QCOMPARE(FileIconNames::chooseTheme(QString(), FileIconNames::iconFolders()),
             u"Papirus-Dark"_s);
    QVERIFY(QDir(scratch.filePath(u"data/icons/Papirus-Dark"_s)).removeRecursively());
    QCOMPARE(FileIconNames::chooseTheme(QString(), FileIconNames::iconFolders()), u"hicolor"_s);
    QCOMPARE(FileIconNames::chooseTheme(u"FairaTest"_s, FileIconNames::iconFolders()),
             u"FairaTest"_s);
}

void ThemeIconsUiTests::uiRowsShowThemeIcons()
{
    UiHarness ui;
    QVERIFY(writeTheme(ui.scratch() + u"/data"_s));
    QVERIFY(writeFixture(ui.root()));
    QIcon::setThemeName(u"FairaTest"_s);
    QVERIFY(ui.start({ ui.root() }));
    ui.press(Qt::Key_2, ctrl);
    QTRY_VERIFY(ui.view(u"list"_s));
    QQuickItem *list = ui.view(u"list"_s);
    QTRY_COMPARE(UiHarness::shownNames(list).size(), 6);
    QTRY_COMPARE(shownBy(iconOf(list, u"notes.txt"_s)), u"theme:text-plain.svg"_s);
    QTRY_COMPARE(shownBy(iconOf(list, u"Things"_s)), u"theme:folder.svg"_s);

    // The option, in Preferences under Appearance, on by default.
    Preferences *prefs = ui.browser().prefs();
    int row = -1;
    for (int i = 0; i < prefs->rowCount(); ++i) {
        if (prefs->data(prefs->index(i), Preferences::IdRole).toString() == u"themeIcons"_s)
            row = i;
    }
    QVERIFY(row >= 0);
    QCOMPARE(prefs->data(prefs->index(row), Preferences::SectionRole).toString(), u"Appearance"_s);
    QCOMPARE(prefs->data(prefs->index(row), Preferences::LabelRole).toString(),
             u"Icons from the icon theme"_s);
    QCOMPARE(prefs->value(u"themeIcons"_s), u"true"_s);

    // Off: the program's own drawings again; on: the theme's.
    prefs->setValue(u"themeIcons"_s, u"false"_s);
    QTRY_COMPARE(shownBy(iconOf(list, u"notes.txt"_s)), u"drawn"_s);
    QTRY_COMPARE(shownBy(iconOf(list, u"Things"_s)), u"drawn"_s);
    prefs->setValue(u"themeIcons"_s, u"true"_s);
    QTRY_COMPARE(shownBy(iconOf(list, u"notes.txt"_s)), u"theme:text-plain.svg"_s);
    QVERIFY2(ui.qmlWarnings().isEmpty(), qPrintable(ui.qmlWarnings().join(u'\n')));
}

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    ThemeIconsUiTests tests;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&tests, argc, argv);
}

#include "themeiconsui_tests.moc"
