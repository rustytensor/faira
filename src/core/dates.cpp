// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "dates.h"

#include <QCoreApplication>
#include <QLocale>

#include <atomic>
#include <limits>

namespace Faira::Dates {

namespace {

// The fixed clock in milliseconds since the epoch, or this when the real one is used. Read from
// the models' threads as well as the window's.
constexpr qint64 RealClock = std::numeric_limits<qint64>::min();
std::atomic<qint64> fixedClock{ RealClock };

} // namespace

QString cell(const QDateTime &when, const QDateTime &now)
{
    if (!when.isValid())
        return { };
    const QDateTime local = when.toLocalTime();
    const QDateTime here = now.toLocalTime();
    const qint64 seconds = local.secsTo(here);
    if (seconds >= 0 && seconds < 60)
        return QCoreApplication::translate("Dates", "Just now");
    if (seconds >= 60 && seconds < 3600)
        return QCoreApplication::translate("Dates", "%n min ago", nullptr, int(seconds / 60));
    const QDate day = local.date();
    const QDate today = here.date();
    const QLocale locale;
    if (day == today)
        return locale.toString(local.time(), QStringLiteral("HH:mm"));
    const qint64 daysAgo = day.daysTo(today);
    if (daysAgo == 1)
        return QCoreApplication::translate("Dates", "Yesterday");
    if (daysAgo >= 2 && daysAgo <= 6)
        return locale.toString(day, QStringLiteral("ddd"));
    if (day.year() == today.year())
        return locale.toString(day, QStringLiteral("d MMM"));
    return locale.toString(day, QStringLiteral("d MMM yyyy"));
}

QString cell(const QDateTime &when)
{
    return cell(when, now());
}

QString exact(const QDateTime &when)
{
    if (!when.isValid())
        return { };
    return when.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"));
}

QDateTime now()
{
    const qint64 fixed = fixedClock.load();
    return fixed == RealClock ? QDateTime::currentDateTime()
                              : QDateTime::fromMSecsSinceEpoch(fixed).toLocalTime();
}

void setNow(const QDateTime &when)
{
    fixedClock.store(when.isValid() ? when.toMSecsSinceEpoch() : RealClock);
}

} // namespace Faira::Dates
