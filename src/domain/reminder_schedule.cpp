#include "domain/reminder_schedule.h"

#include <QSet>

#include <algorithm>

namespace ork::schedule {

namespace {

constexpr qint64 kSecondsPerDay = 86400;

QTime normalizedTime(const QTime& time)
{
    return QTime(time.hour(), time.minute(), time.second());
}

QDate clampedMonthlyDate(const QDate& anchorDate, int monthOffset)
{
    const int totalMonths = anchorDate.year() * 12 + (anchorDate.month() - 1) + monthOffset;
    const int year = totalMonths / 12;
    const int month = totalMonths % 12 + 1;
    const QDate first(year, month, 1);
    if (!first.isValid()) {
        return {};
    }
    return QDate(year, month, std::min(anchorDate.day(), first.daysInMonth()));
}

} // namespace

std::optional<QDateTime> localToUtc(const QDate& date, const QTime& time, const QTimeZone& zone)
{
    if (!date.isValid() || !time.isValid() || !zone.isValid()) {
        return std::nullopt;
    }
    const QTime wallTime = normalizedTime(time);
    const QDateTime naive(date, wallTime, QTimeZone::UTC);
    if (!naive.isValid()) {
        return std::nullopt;
    }
    const qint64 target = naive.toSecsSinceEpoch();

    const QDateTime searchFrom = QDateTime::fromSecsSinceEpoch(target - 3 * kSecondsPerDay, QTimeZone::UTC);
    const QDateTime searchTo = QDateTime::fromSecsSinceEpoch(target + 3 * kSecondsPerDay, QTimeZone::UTC);
    const QTimeZone::OffsetDataList transitions = zone.transitions(searchFrom, searchTo);

    QSet<int> offsets;
    const qint64 deltas[] = {-2 * kSecondsPerDay, -kSecondsPerDay, 0, kSecondsPerDay, 2 * kSecondsPerDay};
    for (qint64 delta : deltas) {
        offsets.insert(zone.offsetFromUtc(QDateTime::fromSecsSinceEpoch(target + delta, QTimeZone::UTC)));
    }
    for (const QTimeZone::OffsetData& transition : transitions) {
        offsets.insert(transition.offsetFromUtc);
    }

    std::optional<QDateTime> best;
    for (int offset : offsets) {
        const qint64 candidateSecs = target - offset;
        const QDateTime candidate = QDateTime::fromSecsSinceEpoch(candidateSecs, QTimeZone::UTC);
        if (zone.offsetFromUtc(candidate) != offset) {
            continue;
        }
        const QDateTime local = candidate.toTimeZone(zone);
        if (local.date() == date && local.time() == wallTime) {
            if (!best.has_value() || candidate < *best) {
                best = candidate;
            }
        }
    }
    if (best.has_value()) {
        return best;
    }

    // DST gap: return the first valid instant after the skipped wall-clock range.
    for (const QTimeZone::OffsetData& transition : transitions) {
        const int beforeOffset = zone.offsetFromUtc(transition.atUtc.addSecs(-1));
        const int afterOffset = transition.offsetFromUtc;
        if (afterOffset <= beforeOffset) {
            continue;
        }
        const qint64 transitionSecs = transition.atUtc.toSecsSinceEpoch();
        const qint64 localBefore = transitionSecs + beforeOffset;
        const qint64 localAfter = transitionSecs + afterOffset;
        if (target >= localBefore && target < localAfter) {
            return transition.atUtc.toUTC();
        }
    }
    return std::nullopt;
}

std::optional<QDateTime> nextOccurrence(const QDate& anchorDate, const QTime& anchorTime,
                                        const QTimeZone& zone, Recurrence recurrence,
                                        const QDateTime& afterUtc)
{
    if (!anchorDate.isValid() || !anchorTime.isValid() || !zone.isValid() || !afterUtc.isValid()) {
        return std::nullopt;
    }
    const QDateTime after = afterUtc.toUTC();
    const QTime wallTime = normalizedTime(anchorTime);

    if (recurrence == Recurrence::None) {
        const std::optional<QDateTime> candidate = localToUtc(anchorDate, wallTime, zone);
        if (candidate.has_value() && *candidate > after) {
            return candidate;
        }
        return std::nullopt;
    }

    const QDate afterLocalDate = after.toTimeZone(zone).date();

    auto checkDate = [&](const QDate& date) -> std::optional<QDateTime> {
        if (!date.isValid()) {
            return std::nullopt;
        }
        const std::optional<QDateTime> candidate = localToUtc(date, wallTime, zone);
        if (candidate.has_value() && *candidate > after) {
            return candidate;
        }
        return std::nullopt;
    };

    if (recurrence == Recurrence::Daily) {
        const int dayDiff = static_cast<int>(anchorDate.daysTo(afterLocalDate));
        const int start = std::max(0, dayDiff - 2);
        for (int step = start; step < start + 16; ++step) {
            if (const auto found = checkDate(anchorDate.addDays(step))) {
                return found;
            }
        }
        return std::nullopt;
    }

    if (recurrence == Recurrence::Weekly) {
        const int diff = static_cast<int>(anchorDate.daysTo(afterLocalDate)) - 2;
        const int start = diff > 0 ? diff / 7 : 0;
        for (int step = start; step < start + 10; ++step) {
            if (const auto found = checkDate(anchorDate.addDays(step * 7))) {
                return found;
            }
        }
        return std::nullopt;
    }

    if (recurrence == Recurrence::Monthly) {
        const int monthDiff = (static_cast<int>(afterLocalDate.year()) - static_cast<int>(anchorDate.year())) * 12
            + (static_cast<int>(afterLocalDate.month()) - static_cast<int>(anchorDate.month())) - 1;
        const int start = std::max(0, monthDiff);
        for (int step = start; step < start + 12; ++step) {
            if (const auto found = checkDate(clampedMonthlyDate(anchorDate, step))) {
                return found;
            }
        }
        return std::nullopt;
    }

    return std::nullopt;
}

} // namespace ork::schedule
