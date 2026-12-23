#include "domain/models.h"

#include <QUuid>

namespace ork {

QString goalStatusKey(GoalStatus value)
{
    switch (value) {
    case GoalStatus::Active: return QStringLiteral("active");
    case GoalStatus::Achieved: return QStringLiteral("achieved");
    case GoalStatus::Paused: return QStringLiteral("paused");
    case GoalStatus::Archived: return QStringLiteral("archived");
    }
    return QStringLiteral("active");
}

QString goalStatusLabel(GoalStatus value)
{
    switch (value) {
    case GoalStatus::Active: return QStringLiteral("Active");
    case GoalStatus::Achieved: return QStringLiteral("Achieved");
    case GoalStatus::Paused: return QStringLiteral("Paused");
    case GoalStatus::Archived: return QStringLiteral("Archived");
    }
    return QStringLiteral("Active");
}

std::optional<GoalStatus> goalStatusFromKey(const QString& key)
{
    if (key == QStringLiteral("active")) return GoalStatus::Active;
    if (key == QStringLiteral("achieved")) return GoalStatus::Achieved;
    if (key == QStringLiteral("paused")) return GoalStatus::Paused;
    if (key == QStringLiteral("archived")) return GoalStatus::Archived;
    return std::nullopt;
}

QString planStatusKey(PlanStatus value)
{
    switch (value) {
    case PlanStatus::Planned: return QStringLiteral("planned");
    case PlanStatus::InProgress: return QStringLiteral("in_progress");
    case PlanStatus::Done: return QStringLiteral("done");
    case PlanStatus::Cancelled: return QStringLiteral("cancelled");
    }
    return QStringLiteral("planned");
}

QString planStatusLabel(PlanStatus value)
{
    switch (value) {
    case PlanStatus::Planned: return QStringLiteral("Planned");
    case PlanStatus::InProgress: return QStringLiteral("In progress");
    case PlanStatus::Done: return QStringLiteral("Done");
    case PlanStatus::Cancelled: return QStringLiteral("Cancelled");
    }
    return QStringLiteral("Planned");
}

std::optional<PlanStatus> planStatusFromKey(const QString& key)
{
    if (key == QStringLiteral("planned")) return PlanStatus::Planned;
    if (key == QStringLiteral("in_progress")) return PlanStatus::InProgress;
    if (key == QStringLiteral("done")) return PlanStatus::Done;
    if (key == QStringLiteral("cancelled")) return PlanStatus::Cancelled;
    return std::nullopt;
}

QString checklistKindKey(ChecklistKind value)
{
    return value == ChecklistKind::Template ? QStringLiteral("template") : QStringLiteral("action");
}

QString recurrenceKey(Recurrence value)
{
    switch (value) {
    case Recurrence::None: return QStringLiteral("none");
    case Recurrence::Daily: return QStringLiteral("daily");
    case Recurrence::Weekly: return QStringLiteral("weekly");
    case Recurrence::Monthly: return QStringLiteral("monthly");
    }
    return QStringLiteral("none");
}

QString recurrenceLabel(Recurrence value)
{
    switch (value) {
    case Recurrence::None: return QStringLiteral("Does not repeat");
    case Recurrence::Daily: return QStringLiteral("Daily");
    case Recurrence::Weekly: return QStringLiteral("Weekly");
    case Recurrence::Monthly: return QStringLiteral("Monthly");
    }
    return QStringLiteral("Does not repeat");
}

std::optional<Recurrence> recurrenceFromKey(const QString& key)
{
    if (key == QStringLiteral("none")) return Recurrence::None;
    if (key == QStringLiteral("daily")) return Recurrence::Daily;
    if (key == QStringLiteral("weekly")) return Recurrence::Weekly;
    if (key == QStringLiteral("monthly")) return Recurrence::Monthly;
    return std::nullopt;
}

QString reminderStatusKey(ReminderStatus value)
{
    switch (value) {
    case ReminderStatus::Scheduled: return QStringLiteral("scheduled");
    case ReminderStatus::Fired: return QStringLiteral("fired");
    case ReminderStatus::Done: return QStringLiteral("done");
    case ReminderStatus::Dismissed: return QStringLiteral("dismissed");
    }
    return QStringLiteral("scheduled");
}

QString reminderStatusLabel(ReminderStatus value)
{
    switch (value) {
    case ReminderStatus::Scheduled: return QStringLiteral("Scheduled");
    case ReminderStatus::Fired: return QStringLiteral("Due now");
    case ReminderStatus::Done: return QStringLiteral("Done");
    case ReminderStatus::Dismissed: return QStringLiteral("Dismissed");
    }
    return QStringLiteral("Scheduled");
}

std::optional<ReminderStatus> reminderStatusFromKey(const QString& key)
{
    if (key == QStringLiteral("scheduled")) return ReminderStatus::Scheduled;
    if (key == QStringLiteral("fired")) return ReminderStatus::Fired;
    if (key == QStringLiteral("done")) return ReminderStatus::Done;
    if (key == QStringLiteral("dismissed")) return ReminderStatus::Dismissed;
    return std::nullopt;
}

QString newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

} // namespace ork
