#pragma once

#include "domain/models.h"

namespace ork {

struct GoalInput {
    QString title;
    QString description;
    GoalStatus status = GoalStatus::Active;
    std::optional<QDate> targetDate;
};

struct PlanInput {
    QString title;
    QString details;
    std::optional<QDateTime> plannedForUtc;
    PlanStatus status = PlanStatus::Planned;
    std::optional<Id> goalId;
};

struct ChecklistInput {
    QString title;
    QString description;
    QStringList tags;
};

struct NoteInput {
    QString title;
    QString bodyMarkdown;
    QStringList tags;
    std::optional<Id> goalId;
};

struct ProgressInput {
    QDate entryDate;
    QString summary;
    QString improved;
    QString achieved;
    QString nextStep;
};

struct ReminderScheduleInput {
    QDate anchorDate;
    QTime anchorTime;
    QByteArray timezoneId;
    Recurrence recurrence = Recurrence::None;
};

struct ReminderDetailsInput {
    QString title;
    QString notes;
    std::optional<Id> goalId;
    std::optional<Id> planId;
    std::optional<Id> checklistItemId;
};

struct ReminderInput {
    ReminderDetailsInput details;
    ReminderScheduleInput schedule;
};

} // namespace ork
