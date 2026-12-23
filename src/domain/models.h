#pragma once

#include <QDate>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QTime>
#include <QTimeZone>

#include <optional>

namespace ork {

using Id = QString;

enum class GoalStatus { Active, Achieved, Paused, Archived };
enum class PlanStatus { Planned, InProgress, Done, Cancelled };
enum class ChecklistKind { Action, Template };
enum class Recurrence { None, Daily, Weekly, Monthly };
enum class ReminderStatus { Scheduled, Fired, Done, Dismissed };

QString goalStatusKey(GoalStatus value);
QString goalStatusLabel(GoalStatus value);
std::optional<GoalStatus> goalStatusFromKey(const QString& key);

QString planStatusKey(PlanStatus value);
QString planStatusLabel(PlanStatus value);
std::optional<PlanStatus> planStatusFromKey(const QString& key);

QString checklistKindKey(ChecklistKind value);
QString recurrenceKey(Recurrence value);
QString recurrenceLabel(Recurrence value);
std::optional<Recurrence> recurrenceFromKey(const QString& key);

QString reminderStatusKey(ReminderStatus value);
QString reminderStatusLabel(ReminderStatus value);
std::optional<ReminderStatus> reminderStatusFromKey(const QString& key);

QString newId();

struct Goal {
    Id id;
    QString title;
    QString description;
    GoalStatus status = GoalStatus::Active;
    std::optional<QDate> targetDate;
    QDateTime createdAt;
    QDateTime updatedAt;

    bool operator==(const Goal&) const = default;
};

struct Plan {
    Id id;
    std::optional<Id> goalId;
    QString title;
    QString details;
    std::optional<QDateTime> plannedForUtc;
    PlanStatus status = PlanStatus::Planned;
    QDateTime createdAt;
    QDateTime updatedAt;

    bool operator==(const Plan&) const = default;
};

struct Checklist {
    Id id;
    ChecklistKind kind = ChecklistKind::Action;
    std::optional<Id> goalId;
    std::optional<Id> planId;
    QString title;
    QString description;
    QStringList tags;
    QDateTime createdAt;
    QDateTime updatedAt;

    bool operator==(const Checklist&) const = default;
};

struct ChecklistItem {
    Id id;
    Id checklistId;
    QString text;
    bool done = false;
    int position = 0;
    QDateTime createdAt;
    QDateTime updatedAt;

    bool operator==(const ChecklistItem&) const = default;
};

struct Note {
    Id id;
    std::optional<Id> goalId;
    QString title;
    QString bodyMarkdown;
    QStringList tags;
    QDateTime createdAt;
    QDateTime updatedAt;

    bool operator==(const Note&) const = default;
};

struct ProgressEntry {
    Id id;
    Id goalId;
    QDate entryDate;
    QString summary;
    QString improved;
    QString achieved;
    QString nextStep;
    QDateTime createdAt;
    QDateTime updatedAt;

    bool operator==(const ProgressEntry&) const = default;
};

struct Reminder {
    Id id;
    QString title;
    QString notes;
    QDate anchorDate;
    QTime anchorTime;
    QByteArray timezoneId;
    Recurrence recurrence = Recurrence::None;
    QDateTime nextFireAtUtc;
    ReminderStatus status = ReminderStatus::Scheduled;
    std::optional<Id> goalId;
    std::optional<Id> planId;
    std::optional<Id> checklistItemId;
    std::optional<QDateTime> lastNotifiedAtUtc;
    QDateTime createdAt;
    QDateTime updatedAt;

    bool operator==(const Reminder&) const = default;
};

struct GoalSummary {
    int plansDone = 0;
    int plansTotal = 0;
    int checklistItemsDone = 0;
    int checklistItemsTotal = 0;
    int progressCount = 0;
    std::optional<QDate> latestProgressDate;
    QString latestSummary;

    bool operator==(const GoalSummary&) const = default;
};

} // namespace ork
