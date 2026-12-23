#pragma once

#include "domain/models.h"

#include <optional>

namespace ork::schedule {

// Converts a local wall-clock date/time in a timezone to an absolute UTC instant.
// Ambiguous times (DST fall-back) resolve to the earlier instant. Times that fall
// in a DST gap resolve to the first valid instant after the gap.
std::optional<QDateTime> localToUtc(const QDate& date, const QTime& time, const QTimeZone& zone);

// Returns the first recurrence occurrence strictly after afterUtc.
// For Recurrence::None, returns the anchor instant only when it is strictly after afterUtc.
std::optional<QDateTime> nextOccurrence(const QDate& anchorDate, const QTime& anchorTime,
                                        const QTimeZone& zone, Recurrence recurrence,
                                        const QDateTime& afterUtc);

} // namespace ork::schedule
