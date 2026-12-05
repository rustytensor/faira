// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "uisession.h"

#include "appwindow.h"
#include "browser.h"
#include "dates.h"
#include "filejob.h"
#include "fileops.h"
#include "foldermodel.h"

#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QThread>
#include <QElapsedTimer>
#include <QFont>
#include <QFontInfo>
#include <QHash>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QKeySequence>
#include <QMetaProperty>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <string>

namespace {

// The window's sizes a step may ask for.
constexpr int LeastWidth = 320;
constexpr int LeastHeight = 240;
constexpr int MostWidth = 7680;
constexpr int MostHeight = 4320;
constexpr int LongestWait = 60000;

// How long the window runs after each step that sends it something, so what it does in answer
// (a binding, a layout) is done before the next step.
constexpr int AfterKeyMs = 50;
constexpr int AfterPointerMs = 120;
constexpr int AfterOpenMs = 200;
// The shortest and the longest stand-in job, in seconds.
constexpr double ShortestJob = 0.1;
constexpr double LongestJob = 60;

// A stand-in for a copy of three items, 3 MB in all, that takes `seconds`: it reports its
// progress as a copy does and changes nothing on disk. Run through the window's file operations,
// it shows what a copy of that length shows (the strip after a second, the bottom slot).
class PacedJob : public Faira::FileJob
{
public:
    explicit PacedJob(double seconds) : m_ms(qint64(seconds * 1000)) { }

    Kind kind() const override { return Kind::Copy; }

protected:
    void run() override
    {
        constexpr qint64 Files = 3;
        constexpr qint64 Bytes = 3 * 1024 * 1024;
        constexpr qint64 TickMs = 25;
        setTotals(Files, Bytes);
        QElapsedTimer clock;
        clock.start();
        qint64 bytesDone = 0;
        qint64 filesDone = 0;
        while (!stopRequested()) {
            const qint64 at = std::min(clock.elapsed(), m_ms);
            const qint64 bytes = Bytes * at / std::max<qint64>(m_ms, 1);
            const qint64 files = Files * at / std::max<qint64>(m_ms, 1);
            addDone(files - filesDone, bytes - bytesDone);
            bytesDone = bytes;
            filesDone = files;
            if (at >= m_ms)
                break;
            QThread::msleep(TickMs);
        }
    }

private:
    qint64 m_ms;
};

// The steps, and the ones that are run without a window.
const QStringList verbs = {
    QStringLiteral("open"),      QStringLiteral("size"),       QStringLiteral("key"),
    QStringLiteral("type"),      QStringLiteral("move"),       QStringLiteral("click"),
    QStringLiteral("rclick"),    QStringLiteral("dclick"),     QStringLiteral("hover"),
    QStringLiteral("clickname"), QStringLiteral("rclickname"), QStringLiteral("wait"),
    QStringLiteral("now"),       QStringLiteral("progress"),   QStringLiteral("items"),
    QStringLiteral("pixels"),    QStringLiteral("roles"),      QStringLiteral("texts"),
    QStringLiteral("shot"),      QStringLiteral("job")
};

// The verb of a step: its one key that names a step ("props" goes with "items").
QString verbOf(const QJsonObject &step)
{
    for (const QString &verb : verbs) {
        if (step.contains(verb))
            return verb;
    }
    return { };
}

bool isPoint(const QJsonValue &value)
{
    const QJsonArray a = value.toArray();
    return a.size() == 2 && a.at(0).isDouble() && a.at(1).isDouble();
}

QPoint pointOf(const QJsonValue &value)
{
    const QJsonArray a = value.toArray();
    return QPoint(qRound(a.at(0).toDouble()), qRound(a.at(1).toDouble()));
}

bool isSize(const QJsonValue &value)
{
    if (!isPoint(value))
        return false;
    const QPoint size = pointOf(value);
    return size.x() >= LeastWidth && size.x() <= MostWidth && size.y() >= LeastHeight
            && size.y() <= MostHeight;
}

QDateTime timeOf(const QString &text)
{
    QDateTime when = QDateTime::fromString(text, Qt::ISODate);
    if (when.isValid() && when.timeSpec() == Qt::LocalTime)
        return when;
    return when.isValid() ? when.toLocalTime() : QDateTime();
}

QKeyCombination chordOf(const QString &text)
{
    const QKeySequence sequence = QKeySequence::fromString(text, QKeySequence::PortableText);
    if (sequence.count() != 1)
        return QKeyCombination(Qt::Key_unknown);
    return sequence[0];
}

QString hexOf(const QColor &colour)
{
    return colour.name(QColor::HexRgb);
}

// `colour` drawn at its alpha (times `opacity`) over `under`.
QColor over(const QColor &colour, const QColor &under, double opacity = 1.0)
{
    const double a = std::clamp(colour.alphaF() * opacity, 0.0, 1.0);
    const auto channel = [a](float top, float bottom) {
        return int(std::lround((top * a + bottom * (1.0 - a)) * 255.0));
    };
    return QColor(channel(colour.redF(), under.redF()), channel(colour.greenF(), under.greenF()),
                  channel(colour.blueF(), under.blueF()));
}

double luminance(const QColor &colour)
{
    const auto linear = [](double c) {
        return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(colour.redF()) + 0.7152 * linear(colour.greenF())
            + 0.0722 * linear(colour.blueF());
}

double contrast(const QColor &a, const QColor &b)
{
    const double la = luminance(a);
    const double lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

// Shown: visible, and with an opacity above 0, all the way up.
bool shown(const QQuickItem *item)
{
    for (const QQuickItem *at = item; at; at = at->parentItem()) {
        if (!at->isVisible() || at->opacity() <= 0)
            return false;
    }
    return true;
}

double opacityOf(const QQuickItem *item)
{
    double opacity = 1.0;
    for (const QQuickItem *at = item; at; at = at->parentItem())
        opacity *= at->opacity();
    return opacity;
}

// Whether `item` draws anything at `local`: a rectangle with no fill only along its border.
bool drawsAt(const QQuickItem *item, const QPointF &local)
{
    if (!(item->flags() & QQuickItem::ItemHasContents) || !item->contains(local))
        return false;
    if (!item->inherits("QQuickRectangle"))
        return true;
    if (item->property("color").value<QColor>().alpha() > 0)
        return true;
    const QObject *border = item->property("border").value<QObject *>();
    const double width = border ? border->property("width").toDouble() : 0.0;
    if (width <= 0)
        return false;
    return local.x() < width || local.y() < width || local.x() > item->width() - width
            || local.y() > item->height() - width;
}

// The item drawn on top at `scene`, in the order the window draws them.
QQuickItem *topAt(QQuickItem *item, const QPointF &scene)
{
    if (!item->isVisible() || item->opacity() <= 0)
        return nullptr;
    const QPointF local = item->mapFromScene(scene);
    if (item->clip() && !item->contains(local))
        return nullptr;
    QList<QQuickItem *> kids = item->childItems();
    std::stable_sort(kids.begin(), kids.end(),
                     [](const QQuickItem *a, const QQuickItem *b) { return a->z() < b->z(); });
    for (auto it = kids.crbegin(); it != kids.crend(); ++it) {
        if (QQuickItem *hit = topAt(*it, scene))
            return hit;
    }
    return drawsAt(item, local) ? item : nullptr;
}

void collect(QQuickItem *item, QList<QQuickItem *> &out)
{
    out.append(item);
    const auto kids = item->childItems();
    for (QQuickItem *kid : kids)
        collect(kid, out);
}

QRectF sceneRect(const QQuickItem *item)
{
    return QRectF(item->mapToScene(QPointF(0, 0)), QSizeF(item->width(), item->height()));
}

// A property for the JSON line: a dotted path reads into the value ("font.pixelSize").
QJsonValue propertyOf(const QObject *object, const QString &path)
{
    const QStringList parts = path.split(QLatin1Char('.'));
    QVariant value = object->property(parts.first().toUtf8().constData());
    for (qsizetype i = 1; i < parts.size() && value.isValid(); ++i) {
        const QString &part = parts.at(i);
        if (value.metaType() == QMetaType::fromType<QFont>()) {
            const QFont font = value.value<QFont>();
            if (part == QLatin1String("pixelSize"))
                value = font.pixelSize();
            else if (part == QLatin1String("pointSize"))
                value = font.pointSizeF();
            else if (part == QLatin1String("weight"))
                value = int(font.weight());
            else if (part == QLatin1String("family"))
                value = font.family();
            else if (part == QLatin1String("bold"))
                value = font.bold();
            else
                value = QVariant();
        } else if (QObject *inner = value.value<QObject *>()) {
            value = inner->property(part.toUtf8().constData());
        } else {
            value = QVariant();
        }
    }
    if (!value.isValid())
        return QJsonValue(QJsonValue::Null);
    if (value.metaType() == QMetaType::fromType<QColor>())
        return hexOf(value.value<QColor>());
    if (value.metaType() == QMetaType::fromType<QUrl>())
        return value.toUrl().toString();
    const QJsonValue json = QJsonValue::fromVariant(value);
    return json.isUndefined() ? QJsonValue(QJsonValue::Null) : json;
}

bool isText(const QQuickItem *item)
{
    return item->inherits("QQuickText") || item->inherits("QQuickTextInput")
            || item->inherits("QQuickTextEdit");
}

// The colour most of the pixels in `rect` have.
QColor commonColour(const QImage &image, const QRect &rect)
{
    const QRect inside = rect.intersected(image.rect());
    QHash<QRgb, int> counts;
    QRgb best = 0;
    int most = 0;
    for (int y = inside.top(); y <= inside.bottom(); ++y) {
        for (int x = inside.left(); x <= inside.right(); ++x) {
            const QRgb rgb = image.pixel(x, y) | 0xff000000u;
            const int n = ++counts[rgb];
            if (n > most) {
                most = n;
                best = rgb;
            }
        }
    }
    return QColor::fromRgb(best);
}

} // namespace

UiSession::UiSession() = default;

UiSession::~UiSession() = default;

QJsonObject UiSession::parse(const QString &line, QString *error)
{
    QJsonParseError problem{ };
    const QJsonDocument document = QJsonDocument::fromJson(line.toUtf8(), &problem);
    if (problem.error != QJsonParseError::NoError || !document.isObject()) {
        *error = QStringLiteral("not a JSON object");
        return { };
    }
    const QJsonObject step = document.object();
    const QString verb = verbOf(step);
    if (verb.isEmpty()) {
        *error = QStringLiteral("no step named");
        return { };
    }
    for (auto it = step.constBegin(); it != step.constEnd(); ++it) {
        const bool known = it.key() == verb
                || (verb == QLatin1String("open") && it.key() == QLatin1String("size"))
                || (verb == QLatin1String("items") && it.key() == QLatin1String("props"));
        if (!known) {
            *error = QStringLiteral("unknown step \"%1\"").arg(it.key());
            return { };
        }
    }
    const QJsonValue value = step.value(verb);
    const auto refuse = [error](const QString &why) {
        *error = why;
        return QJsonObject();
    };
    if (verb == QLatin1String("open")) {
        const QString folder = value.toString();
        if (!QDir::isAbsolutePath(folder) || !QFileInfo(folder).isDir())
            return refuse(QStringLiteral("\"%1\" is not a folder").arg(folder));
        if (step.contains(QLatin1String("size")) && !isSize(step.value(QLatin1String("size"))))
            return refuse(QStringLiteral("a size must be from 320x240 to 7680x4320"));
    } else if (verb == QLatin1String("size")) {
        if (!isSize(value))
            return refuse(QStringLiteral("a size must be from 320x240 to 7680x4320"));
    } else if (verb == QLatin1String("key")) {
        const QKeyCombination chord = chordOf(value.toString());
        if (!value.isString() || chord.key() == Qt::Key_unknown || chord.key() == Qt::Key(0))
            return refuse(QStringLiteral("cannot read the key \"%1\"").arg(value.toString()));
    } else if (verb == QLatin1String("type")) {
        if (!value.isString())
            return refuse(QStringLiteral("type takes a text"));
    } else if (verb == QLatin1String("move") || verb == QLatin1String("click")
               || verb == QLatin1String("rclick") || verb == QLatin1String("dclick")) {
        if (!isPoint(value))
            return refuse(QStringLiteral("%1 takes [x, y]").arg(verb));
    } else if (verb == QLatin1String("hover") || verb == QLatin1String("clickname")
               || verb == QLatin1String("rclickname")) {
        if (!value.isString() || value.toString().isEmpty())
            return refuse(QStringLiteral("%1 takes a name").arg(verb));
    } else if (verb == QLatin1String("wait")) {
        const double ms = value.toDouble(-1);
        if (!value.isDouble() || ms < 0 || ms > LongestWait || ms != std::floor(ms))
            return refuse(QStringLiteral("a wait must be 0 to 60000 ms"));
    } else if (verb == QLatin1String("now")) {
        if (!value.isString() || !timeOf(value.toString()).isValid())
            return refuse(QStringLiteral("cannot read the time \"%1\"").arg(value.toString()));
    } else if (verb == QLatin1String("progress")) {
        const QJsonObject p = value.toObject();
        if (!value.isObject() || !p.value(QLatin1String("done")).isDouble()
            || !p.value(QLatin1String("total")).isDouble()
            || !isPoint(p.value(QLatin1String("items"))))
            return refuse(QStringLiteral("progress takes done, total and items"));
    } else if (verb == QLatin1String("job")) {
        const QJsonValue seconds = value.toObject().value(QLatin1String("seconds"));
        if (!value.isObject() || !seconds.isDouble() || seconds.toDouble() < ShortestJob
            || seconds.toDouble() > LongestJob)
            return refuse(QStringLiteral("a job takes seconds, 0.1 to 60"));
    } else if (verb == QLatin1String("items")) {
        if (!value.isArray()
            || (step.contains(QLatin1String("props"))
                && !step.value(QLatin1String("props")).isArray()))
            return refuse(QStringLiteral("items takes a list of names"));
    } else if (verb == QLatin1String("pixels")) {
        const QJsonArray points = value.toArray();
        if (!value.isArray() || !std::all_of(points.begin(), points.end(), [](const QJsonValue &p) {
                return isPoint(p);
            }))
            return refuse(QStringLiteral("pixels takes a list of [x, y]"));
    } else if (verb == QLatin1String("texts")) {
        if (!value.isString() && !value.isNull())
            return refuse(QStringLiteral("texts takes a name or null"));
    } else if (verb == QLatin1String("shot")) {
        if (!value.isString() || value.toString().isEmpty())
            return refuse(QStringLiteral("shot takes a file name"));
    }
    return step;
}

int UiSession::run(const QString &path)
{
    const auto fail = [](const QString &why) {
        std::fprintf(stderr, "faira: %s\n", why.toLocal8Bit().constData());
        return 2;
    };
    // Every step of a file is read first, so a script that cannot be read runs nothing.
    QList<QJsonObject> steps;
    const bool fromStdin = path == QLatin1String("-");
    if (!fromStdin) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            return fail(QStringLiteral("cannot read %1").arg(path));
        int number = 0;
        bool opened = false;
        while (!file.atEnd()) {
            const QString line = QString::fromUtf8(file.readLine()).trimmed();
            ++number;
            if (line.isEmpty())
                continue;
            QString error;
            const QJsonObject step = parse(line, &error);
            if (step.isEmpty())
                return fail(QStringLiteral("line %1: %2").arg(number).arg(error));
            if (!opened && verbOf(step) != QLatin1String("open"))
                return fail(QStringLiteral("line %1: open a folder first").arg(number));
            opened = true;
            steps.append(step);
        }
    }

    int number = 0;
    bool opened = false;
    for (qsizetype i = 0;; ++i) {
        QJsonObject step;
        if (fromStdin) {
            std::string raw;
            if (!std::getline(std::cin, raw))
                break;
            ++number;
            const QString line = QString::fromStdString(raw).trimmed();
            if (line.isEmpty())
                continue;
            QString error;
            step = parse(line, &error);
            if (step.isEmpty())
                return fail(QStringLiteral("line %1: %2").arg(number).arg(error));
            if (!opened && verbOf(step) != QLatin1String("open"))
                return fail(QStringLiteral("line %1: open a folder first").arg(number));
        } else {
            if (i >= steps.size())
                break;
            step = steps.at(i);
        }
        opened = true;
        if (!this->step(step)) {
            m_app.reset();
            return 1;
        }
    }
    m_app.reset();
    return 0;
}

QQuickWindow *UiSession::window() const
{
    return m_app ? m_app->window() : nullptr;
}

void UiSession::print(const QJsonObject &line)
{
    const QByteArray text = QJsonDocument(line).toJson(QJsonDocument::Compact);
    std::fwrite(text.constData(), 1, size_t(text.size()), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

bool UiSession::step(const QJsonObject &step)
{
    const QString verb = verbOf(step);
    const QJsonValue value = step.value(verb);

    if (verb == QLatin1String("open")) {
        m_app.reset();
        m_app = std::make_unique<AppWindow>();
        if (!m_app->load(value.toString()) || !window()) {
            std::fputs("faira: the main window did not load\n", stderr);
            return false;
        }
        QQuickWindow *w = window();
        const QPoint size = step.contains(QLatin1String("size"))
                ? pointOf(step.value(QLatin1String("size")))
                : QPoint(1200, 800);
        w->resize(size.x(), size.y());
        w->show();
        w->requestActivate();
        if (!QTest::qWaitForWindowExposed(w)) {
            std::fputs("faira: the main window was not shown\n", stderr);
            return false;
        }
        QTest::qWait(AfterOpenMs);
        return true;
    }

    QQuickWindow *w = window();
    QQuickItem *root = w->contentItem();
    // The first item of a name that is shown.
    const auto named = [root](const QString &name) -> QQuickItem * {
        QList<QQuickItem *> all;
        collect(root, all);
        for (QQuickItem *item : std::as_const(all)) {
            if (item->objectName() == name && item->width() > 0 && shown(item))
                return item;
        }
        return nullptr;
    };
    const auto centreOf = [](const QQuickItem *item) {
        return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
    };

    if (verb == QLatin1String("size")) {
        const QPoint size = pointOf(value);
        w->resize(size.x(), size.y());
        QTest::qWait(AfterPointerMs);
    } else if (verb == QLatin1String("key")) {
        const QKeyCombination chord = chordOf(value.toString());
        QTest::keyClick(w, chord.key(), chord.keyboardModifiers());
        QTest::qWait(AfterKeyMs);
    } else if (verb == QLatin1String("type")) {
        const QString text = value.toString();
        for (const QChar c : text) {
            const Qt::Key key = c == QLatin1Char(' ') ? Qt::Key_Space
                    : c.isLetter()                    ? Qt::Key(c.toUpper().unicode())
                                                      : Qt::Key(c.unicode());
            QTest::sendKeyEvent(QTest::Click, w, key, QString(c), Qt::NoModifier);
        }
        QTest::qWait(AfterKeyMs);
    } else if (verb == QLatin1String("move") || verb == QLatin1String("hover")) {
        QQuickItem *item = verb == QLatin1String("hover") ? named(value.toString()) : nullptr;
        if (verb == QLatin1String("move") || item)
            QTest::mouseMove(w, item ? centreOf(item) : pointOf(value));
        QTest::qWait(AfterPointerMs);
    } else if (verb == QLatin1String("click") || verb == QLatin1String("rclick")
               || verb == QLatin1String("dclick") || verb == QLatin1String("clickname")
               || verb == QLatin1String("rclickname")) {
        const bool byName = verb.endsWith(QLatin1String("name"));
        QQuickItem *item = byName ? named(value.toString()) : nullptr;
        if (!byName || item) {
            const QPoint at = item ? centreOf(item) : pointOf(value);
            const Qt::MouseButton button =
                    verb.startsWith(QLatin1Char('r')) ? Qt::RightButton : Qt::LeftButton;
            QTest::mouseMove(w, at);
            if (verb == QLatin1String("dclick"))
                QTest::mouseDClick(w, button, { }, at);
            else
                QTest::mouseClick(w, button, { }, at);
        }
        QTest::qWait(AfterPointerMs);
    } else if (verb == QLatin1String("wait")) {
        QTest::qWait(value.toInt());
    } else if (verb == QLatin1String("now")) {
        Faira::Dates::setNow(timeOf(value.toString()));
        m_app->browser().model()->refreshTimes();
        QTest::qWait(AfterKeyMs);
    } else if (verb == QLatin1String("progress")) {
        const QJsonObject p = value.toObject();
        const QPoint items = pointOf(p.value(QLatin1String("items")));
        m_app->browser().ops()->showProgressAt(qint64(p.value(QLatin1String("done")).toDouble()),
                                               qint64(p.value(QLatin1String("total")).toDouble()),
                                               items.x(), items.y(),
                                               p.value(QLatin1String("seconds_left")).toInt(-1));
        QTest::qWait(AfterKeyMs);
    } else if (verb == QLatin1String("job")) {
        const double seconds = value.toObject().value(QLatin1String("seconds")).toDouble();
        m_app->browser().ops()->startJob(new PacedJob(seconds));
        QTest::qWait(AfterKeyMs);
    } else if (verb == QLatin1String("items")) {
        QStringList names;
        for (const QJsonValue &name : value.toArray())
            names.append(name.toString());
        QStringList props;
        for (const QJsonValue &prop : step.value(QLatin1String("props")).toArray())
            props.append(prop.toString());
        QList<QQuickItem *> all;
        collect(root, all);
        QJsonArray found;
        for (QQuickItem *item : std::as_const(all)) {
            if (!names.contains(item->objectName()) || !shown(item))
                continue;
            const QRectF rect = sceneRect(item);
            QQuickItem *top = topAt(root, rect.center());
            QJsonObject values;
            for (const QString &prop : std::as_const(props))
                values.insert(prop, propertyOf(item, prop));
            found.append(QJsonObject{
                    { QStringLiteral("name"), item->objectName() },
                    { QStringLiteral("x"), qRound(rect.x()) },
                    { QStringLiteral("y"), qRound(rect.y()) },
                    { QStringLiteral("w"), qRound(rect.width()) },
                    { QStringLiteral("h"), qRound(rect.height()) },
                    { QStringLiteral("on_top"), top && (top == item || item->isAncestorOf(top)) },
                    { QStringLiteral("props"), values },
            });
        }
        print({ { QStringLiteral("items"), found } });
    } else if (verb == QLatin1String("pixels")) {
        const QImage image = w->grabWindow();
        QJsonArray colours;
        for (const QJsonValue &point : value.toArray()) {
            const QPoint at = pointOf(point);
            colours.append(image.rect().contains(at) ? hexOf(QColor(image.pixel(at)))
                                                     : QJsonValue(QJsonValue::Null));
        }
        print({ { QStringLiteral("pixels"), colours } });
    } else if (verb == QLatin1String("roles")) {
        QObject *theme = m_app->engine().singletonInstance<QObject *>(QStringLiteral("Faira"),
                                                                      QStringLiteral("Theme"));
        QJsonObject roles;
        if (theme) {
            const QColor background = theme->property("background").value<QColor>();
            const QMetaObject *meta = theme->metaObject();
            for (int i = 0; i < meta->propertyCount(); ++i) {
                const QMetaProperty property = meta->property(i);
                if (property.metaType() != QMetaType::fromType<QColor>())
                    continue;
                // A colour drawn see-through (the scrim) is given as it shows over the background.
                roles.insert(QString::fromLatin1(property.name()),
                             hexOf(over(property.read(theme).value<QColor>(), background)));
            }
        }
        print({ { QStringLiteral("roles"), roles } });
    } else if (verb == QLatin1String("texts")) {
        QQuickItem *within = value.isNull() ? root : named(value.toString());
        QJsonArray texts;
        if (within) {
            const QImage image = w->grabWindow();
            QList<QQuickItem *> all;
            collect(within, all);
            for (QQuickItem *item : std::as_const(all)) {
                if (!isText(item) || !shown(item) || item->property("text").toString().isEmpty())
                    continue;
                const QRectF rect = sceneRect(item);
                QQuickItem *top = topAt(root, rect.center());
                if (!top || (top != item && !item->isAncestorOf(top)))
                    continue;
                const QColor background = commonColour(image, rect.toAlignedRect());
                const QColor colour =
                        over(item->property("color").value<QColor>(), background, opacityOf(item));
                const QFont font = item->property("font").value<QFont>();
                texts.append(QJsonObject{
                        { QStringLiteral("text"), item->property("text").toString() },
                        { QStringLiteral("x"), qRound(rect.x()) },
                        { QStringLiteral("y"), qRound(rect.y()) },
                        { QStringLiteral("w"), qRound(rect.width()) },
                        { QStringLiteral("h"), qRound(rect.height()) },
                        { QStringLiteral("color"), hexOf(colour) },
                        { QStringLiteral("size"), font.pixelSize() },
                        { QStringLiteral("weight"), int(font.weight()) },
                        // The family the text is drawn in, after font matching.
                        { QStringLiteral("family"), QFontInfo(font).family() },
                        { QStringLiteral("caps"), font.capitalization() == QFont::AllUppercase },
                        { QStringLiteral("enabled"), item->isEnabled() },
                        { QStringLiteral("background"), hexOf(background) },
                        { QStringLiteral("ratio"),
                          std::round(contrast(colour, background) * 100) / 100 },
                });
            }
        }
        print({ { QStringLiteral("texts"), texts } });
    } else if (verb == QLatin1String("shot")) {
        if (!w->grabWindow().save(value.toString(), "PNG"))
            std::fprintf(stderr, "faira: could not save %s\n",
                         QFile::encodeName(value.toString()).constData());
    }
    return true;
}
