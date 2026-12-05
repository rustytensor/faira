// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include "fairacore_export.h"

#include <QDateTime>
#include <QString>

namespace Faira {

// The one way the window writes a date: the list's ages, the trash's deletion dates, the
// questions about a taken name and the details all use it.
//
// A cell says when in a few letters, against now: "Just now" under a minute, "12 min ago"
// under an hour, the time for today, "Yesterday", the weekday for the last six days, the day and
// month this year, else with the year. Days are calendar days in local time; the month and
// weekday names come from the locale. The exact form, "2026-12-02 10:00", is the one to show
// where the whole date matters (a tooltip, the details).
namespace Dates {

FAIRACORE_EXPORT QString cell(const QDateTime &when, const QDateTime &now);
// The same against the clock (see now()).
FAIRACORE_EXPORT QString cell(const QDateTime &when);
// "yyyy-MM-dd HH:mm" in local time, or empty for an invalid date.
FAIRACORE_EXPORT QString exact(const QDateTime &when);

// The clock cells are written against: the time now, or the one set with setNow().
FAIRACORE_EXPORT QDateTime now();
// Fixes the clock at `when` (an invalid date gives the real clock back), so a window shows the
// same words whenever it is looked at.
FAIRACORE_EXPORT void setNow(const QDateTime &when);

} // namespace Dates

} // namespace Faira
