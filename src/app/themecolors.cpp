// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "themecolors.h"

#include <QStringDecoder>

#include <functional>

namespace ThemeColors {

namespace {

// Text from bytes, or a null string when the bytes are not text: a NUL byte or broken UTF-8.
QString textOf(const QByteArray &bytes)
{
    const QByteArray head = bytes.left(MostBytes);
    if (head.contains('\0'))
        return { };
    QStringDecoder decoder(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    QString text = decoder.decode(head);
    if (decoder.hasError())
        return { };
    // An empty file is text too: kept apart from the null string that means "not text".
    return text.isNull() ? QStringLiteral("") : text;
}

// The value after '=': a quoted string with its quotes taken off (anything after the closing
// quote, such as a comment, is left out), or a bare word up to the first space. A bare value
// starting with '#' is a colour, not a comment.
QString valueOf(QStringView rest)
{
    rest = rest.trimmed();
    if (rest.isEmpty())
        return { };
    const QChar quote = rest.front();
    if (quote == u'"' || quote == u'\'') {
        const qsizetype end = rest.indexOf(quote, 1);
        if (end < 0)
            return { };
        return rest.mid(1, end - 1).toString();
    }
    qsizetype end = 0;
    while (end < rest.size() && !rest.at(end).isSpace())
        ++end;
    return rest.left(end).toString();
}

// Calls take(section, key, value) for every 'key = value' line, keys in lower case without
// quotes. Comments, blank lines and lines of any other shape are skipped.
void eachValue(const QString &text,
               const std::function<void(const QString &, const QString &, const QString &)> &take)
{
    QString section;
    const auto lines = QStringView(text).split(u'\n');
    for (QStringView line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(u'#'))
            continue;
        if (line.startsWith(u'[')) {
            const qsizetype close = line.indexOf(u']');
            section = close > 0 ? line.mid(1, close - 1).trimmed().toString().toLower() : QString();
            continue;
        }
        const qsizetype equals = line.indexOf(u'=');
        if (equals <= 0)
            continue;
        QString key = line.left(equals).trimmed().toString().toLower();
        if (key.size() >= 2 && (key.front() == u'"' || key.front() == u'\'')
            && key.back() == key.front())
            key = key.mid(1, key.size() - 2);
        if (!key.isEmpty())
            take(section, key, valueOf(line.mid(equals + 1)));
    }
}

} // namespace

bool isHexColour(QStringView text)
{
    if (text.size() != 7 || text.front() != u'#')
        return false;
    for (qsizetype i = 1; i < text.size(); ++i) {
        const char16_t c = text.at(i).unicode();
        const bool hex =
                (c >= u'0' && c <= u'9') || (c >= u'a' && c <= u'f') || (c >= u'A' && c <= u'F');
        if (!hex)
            return false;
    }
    return true;
}

File parse(const QByteArray &bytes)
{
    File file;
    const QString text = textOf(bytes);
    if (text.isNull())
        return file;
    file.parsed = true;
    eachValue(text, [&file](const QString &section, const QString &key, const QString &value) {
        if (!section.isEmpty())
            return;
        if (key == u"mode") {
            file.mode = value.compare(u"light", Qt::CaseInsensitive) == 0 ? Palette::Mode::Light
                                                                          : Palette::Mode::Dark;
            return;
        }
        if (key == u"graph_style") {
            file.graphStyle = value;
            return;
        }
        if (key == u"graph_pulses") {
            file.graphPulses = value;
            return;
        }
        if (key == u"graph_edges") {
            file.graphEdges = value;
            return;
        }
        if (isHexColour(value))
            file.colours.insert(key, value.toLower());
    });
    return file;
}

QHash<QString, QString> resolve(const File &file)
{
    const Palette::Mode mode = file.parsed ? file.mode : Palette::Mode::Dark;
    QHash<QString, QString> colours;
    for (const QString &key : Palette::keys()) {
        const QString given = file.parsed ? file.colours.value(key) : QString();
        colours.insert(key, given.isEmpty() ? Palette::builtin(mode, key) : given);
    }
    return colours;
}

QString value(const QByteArray &bytes, const QString &section, const QString &key)
{
    const QString text = textOf(bytes);
    if (text.isNull())
        return { };
    const QString wantSection = section.toLower();
    const QString wantKey = key.toLower();
    QString found;
    eachValue(text, [&](const QString &s, const QString &k, const QString &v) {
        if (s == wantSection && k == wantKey)
            found = v;
    });
    return found;
}

} // namespace ThemeColors
