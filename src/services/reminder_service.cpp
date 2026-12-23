#include "services/reminder_service.h"

#include "domain/reminder_schedule.h"
#include "domain/validation.h"

#include <algorithm>

namespace ork {

namespace {

QTime normalizedTime(const QTime& time)
{
    return QTime(time.hour(), time.minute(), time.second());
}

ReminderDetailsInput cleanedDetails(ReminderDetailsInput details)
{
    details.title = details.title.trimmed();
    details.notes = details.notes.trimmed();
    return details;
}

} // namespace

ReminderService::ReminderService(Database& db, Clock& clock)
    : m_db(db)
    , m_clock(clock)
    , m_reminders(db)
    , m_goals(db)
    , m_plans(db)
    , m_checklists(db)
{
}

Result<QList<Reminder>> ReminderService::list() const
{
    return m_reminders.list();
}

Result<std::optional<Reminder>> ReminderService::find(const Id& id) const
{
    return m_reminders.findById(id);
}

Result<QList<Reminder>> ReminderService::listDue() const
{
    const Result<QList<Reminder>> all = m_reminders.list();
    if (!all.ok()) return all;
    QList<Reminder> due;
    for (const Reminder& reminder : all.value) {
        if (reminder.status == ReminderStatus::Fired) {
            due.append(reminder);
        }
    }
    return Result<QList<Reminder>>::success(due);
}

Status ReminderService::validateLinks(const ReminderDetailsInput& details) const
{
    if (details.goalId.has_value()) {
        const Result<std::optional<Goal>> goal = m_goals.findById(*details.goalId);
        if (!goal.ok()) return Status::failure(goal.error);
        if (!goal.value.has_value()) return Status::failure(QStringLiteral("The selected goal no longer exists."));
    }
    if (details.planId.has_value()) {
        const Result<std::optional<Plan>> plan = m_plans.findById(*details.planId);
        if (!plan.ok()) return Status::failure(plan.error);
        if (!plan.value.has_value()) return Status::failure(QStringLiteral("The selected plan no longer exists."));
    }
    if (details.checklistItemId.has_value()) {
        const Result<std::optional<ChecklistItem>> item = m_checklists.findItemById(*details.checklistItemId);
        if (!item.ok()) return Status::failure(item.error);
        if (!item.value.has_value()) return Status::failure(QStringLiteral("The selected checklist item no longer exists."));
        const Result<std::optional<Checklist>> checklist = m_checklists.findById(item.value->checklistId);
        if (!checklist.ok()) return Status::failure(checklist.error);
        if (!checklist.value.has_value() || checklist.value->kind != ChecklistKind::Action) {
            return Status::failure(QStringLiteral("Reminders can only link to items in action checklists."));
        }
    }
    return Status::success();
}

Result<QDateTime> ReminderService::computeFirstFire(const ReminderScheduleInput& schedule, const QDateTime& nowUtc,
                                                    bool requireStrictlyFuture) const
{
    if (const QString error = validation::validateReminderScheduleInput(schedule); !error.isEmpty()) {
        return Result<QDateTime>::failure(error);
    }
    const QTimeZone zone(schedule.timezoneId);
    if (!zone.isValid()) {
        return Result<QDateTime>::failure(QStringLiteral("The selected timezone is not valid."));
    }
    const QTime time = normalizedTime(schedule.anchorTime);
    if (schedule.recurrence == Recurrence::None) {
        const std::optional<QDateTime> fire = schedule::localToUtc(schedule.anchorDate, time, zone);
        if (!fire.has_value()) {
            return Result<QDateTime>::failure(QStringLiteral("That date and time does not exist in the selected timezone."));
        }
        if (requireStrictlyFuture && *fire <= nowUtc.toUTC()) {
            return Result<QDateTime>::failure(QStringLiteral("Choose a time in the future."));
        }
        return Result<QDateTime>::success(fire->toUTC());
    }
    const std::optional<QDateTime> next = schedule::nextOccurrence(
        schedule.anchorDate, time, zone, schedule.recurrence, nowUtc.toUTC());
    if (!next.has_value()) {
        return Result<QDateTime>::failure(QStringLiteral("Could not calculate the next occurrence for this reminder."));
    }
    return Result<QDateTime>::success(next->toUTC());
}

Result<Id> ReminderService::create(const ReminderInput& rawInput)
{
    const ReminderDetailsInput details = cleanedDetails(rawInput.details);
    if (const QString error = validation::validateReminderDetailsInput(details); !error.isEmpty()) {
        return Result<Id>::failure(error);
    }
    if (const Status links = validateLinks(details); !links.ok()) {
        return Result<Id>::failure(links.error);
    }
    const QDateTime now = m_clock.nowUtc();
    const Result<QDateTime> firstFire = computeFirstFire(rawInput.schedule, now, true);
    if (!firstFire.ok()) return Result<Id>::failure(firstFire.error);

    Reminder reminder;
    reminder.id = newId();
    reminder.title = details.title;
    reminder.notes = details.notes;
    reminder.anchorDate = rawInput.schedule.anchorDate;
    reminder.anchorTime = normalizedTime(rawInput.schedule.anchorTime);
    reminder.timezoneId = rawInput.schedule.timezoneId;
    reminder.recurrence = rawInput.schedule.recurrence;
    reminder.nextFireAtUtc = firstFire.value;
    reminder.status = ReminderStatus::Scheduled;
    reminder.goalId = details.goalId;
    reminder.planId = details.planId;
    reminder.checklistItemId = details.checklistItemId;
    reminder.createdAt = now;
    reminder.updatedAt = now;
    if (const Status status = m_reminders.insert(reminder); !status.ok()) {
        return Result<Id>::failure(status.error);
    }
    return Result<Id>::success(reminder.id);
}

Status ReminderService::update(const Id& id, const ReminderDetailsInput& rawDetails,
                               const std::optional<ReminderScheduleInput>& newSchedule)
{
    const ReminderDetailsInput details = cleanedDetails(rawDetails);
    if (const QString error = validation::validateReminderDetailsInput(details); !error.isEmpty()) {
        return Status::failure(error);
    }
    if (const Status links = validateLinks(details); !links.ok()) {
        return links;
    }
    const Result<std::optional<Reminder>> existing = m_reminders.findById(id);
    if (!existing.ok()) return Status::failure(existing.error);
    if (!existing.value.has_value()) return Status::failure(QStringLiteral("That reminder no longer exists."));

    const QDateTime now = m_clock.nowUtc();
    Reminder reminder = *existing.value;
    reminder.title = details.title;
    reminder.notes = details.notes;
    reminder.goalId = details.goalId;
    reminder.planId = details.planId;
    reminder.checklistItemId = details.checklistItemId;

    if (newSchedule.has_value()) {
        const Result<QDateTime> firstFire = computeFirstFire(*newSchedule, now, true);
        if (!firstFire.ok()) return Status::failure(firstFire.error);
        reminder.anchorDate = newSchedule->anchorDate;
        reminder.anchorTime = normalizedTime(newSchedule->anchorTime);
        reminder.timezoneId = newSchedule->timezoneId;
        reminder.recurrence = newSchedule->recurrence;
        reminder.nextFireAtUtc = firstFire.value;
        reminder.status = ReminderStatus::Scheduled;
        reminder.lastNotifiedAtUtc = std::nullopt;
    }
    reminder.updatedAt = now;
    return m_reminders.update(reminder);
}

Status ReminderService::snooze(const Id& id, const QDateTime& untilUtc)
{
    if (!untilUtc.isValid()) {
        return Status::failure(QStringLiteral("Choose a valid snooze time."));
    }
    const Result<std::optional<Reminder>> existing = m_reminders.findById(id);
    if (!existing.ok()) return Status::failure(existing.error);
    if (!existing.value.has_value()) return Status::failure(QStringLiteral("That reminder no longer exists."));
    const QDateTime now = m_clock.nowUtc();
    const QDateTime until = untilUtc.toUTC();
    if (until <= now) {
        return Status::failure(QStringLiteral("The snooze time must be in the future."));
    }
    Reminder reminder = *existing.value;
    if (reminder.status == ReminderStatus::Done || reminder.status == ReminderStatus::Dismissed) {
        return Status::failure(QStringLiteral("Archived reminders cannot be snoozed."));
    }
    reminder.nextFireAtUtc = until;
    reminder.status = ReminderStatus::Scheduled;
    reminder.lastNotifiedAtUtc = std::nullopt;
    reminder.updatedAt = now;
    return m_reminders.update(reminder);
}

Status ReminderService::archiveOrAdvance(Reminder& reminder, ReminderStatus archiveStatus, const QDateTime& nowUtc)
{
    if (reminder.status == ReminderStatus::Done || reminder.status == ReminderStatus::Dismissed) {
        return Status::failure(QStringLiteral("That reminder is already archived."));
    }
    if (reminder.recurrence == Recurrence::None) {
        reminder.status = archiveStatus;
        reminder.updatedAt = nowUtc;
        return m_reminders.update(reminder);
    }
    const QDateTime base = std::max(nowUtc.toUTC(), reminder.nextFireAtUtc.toUTC());
    const QTimeZone zone(reminder.timezoneId);
    if (!zone.isValid()) {
        return Status::failure(QStringLiteral("This reminder has an invalid timezone and cannot be advanced."));
    }
    const std::optional<QDateTime> next = schedule::nextOccurrence(
        reminder.anchorDate, reminder.anchorTime, zone, reminder.recurrence, base);
    if (!next.has_value()) {
        return Status::failure(QStringLiteral("Could not calculate the next occurrence for this reminder."));
    }
    reminder.nextFireAtUtc = next->toUTC();
    reminder.status = ReminderStatus::Scheduled;
    reminder.lastNotifiedAtUtc = std::nullopt;
    reminder.updatedAt = nowUtc;
    return m_reminders.update(reminder);
}

Status ReminderService::complete(const Id& id)
{
    const Result<std::optional<Reminder>> existing = m_reminders.findById(id);
    if (!existing.ok()) return Status::failure(existing.error);
    if (!existing.value.has_value()) return Status::failure(QStringLiteral("That reminder no longer exists."));
    Reminder reminder = *existing.value;
    return archiveOrAdvance(reminder, ReminderStatus::Done, m_clock.nowUtc());
}

Status ReminderService::dismiss(const Id& id)
{
    const Result<std::optional<Reminder>> existing = m_reminders.findById(id);
    if (!existing.ok()) return Status::failure(existing.error);
    if (!existing.value.has_value()) return Status::failure(QStringLiteral("That reminder no longer exists."));
    Reminder reminder = *existing.value;
    return archiveOrAdvance(reminder, ReminderStatus::Dismissed, m_clock.nowUtc());
}

Status ReminderService::remove(const Id& id)
{
    return m_reminders.remove(id);
}

Result<QList<Reminder>> ReminderService::fireDue()
{
    const QDateTime now = m_clock.nowUtc().toUTC();
    QList<Reminder> fired;
    const Status result = m_db.transaction([&]() -> Status {
        const Result<QList<Reminder>> due = m_reminders.listScheduledDue(now);
        if (!due.ok()) return Status::failure(due.error);
        for (Reminder reminder : due.value) {
            if (const Status status = m_reminders.markFired(reminder.id, now); !status.ok()) {
                return status;
            }
            reminder.status = ReminderStatus::Fired;
            reminder.lastNotifiedAtUtc = now;
            reminder.updatedAt = now;
            fired.append(reminder);
        }
        return Status::success();
    });
    if (!result.ok()) return Result<QList<Reminder>>::failure(result.error);
    return Result<QList<Reminder>>::success(fired);
}

} // namespace ork
