#include "data/mappers.h"

#include <QDateTime>
#include <QTimeZone>

namespace ork::mappers {

namespace {

QString text(const QSqlQuery& query, const char* column)
{
    return query.value(QString::fromLatin1(column)).toString();
}

int integer(const QSqlQuery& query, const char* column)
{
    return query.value(QString::fromLatin1(column)).toInt();
}

} // namespace

QString toIsoUtc(const QDateTime& value)
{
    if (!value.isValid()) {
        return {};
    }
    return value.toUTC().toString(Qt::ISODateWithMs);
}

QDateTime fromIsoUtc(const QString& value)
{
    if (value.trimmed().isEmpty()) {
        return {};
    }
    QDateTime parsed = QDateTime::fromString(value, Qt::ISODateWithMs);
    if (!parsed.isValid()) {
        parsed = QDateTime::fromString(value, Qt::ISODate);
    }
    if (!parsed.isValid()) {
        return {};
    }
    return parsed.toUTC();
}

QString toIsoDate(const QDate& value)
{
    return value.isValid() ? value.toString(Qt::ISODate) : QString();
}

QDate fromIsoDate(const QString& value)
{
    return QDate::fromString(value, Qt::ISODate);
}

QString optionalIdToDb(const std::optional<Id>& value)
{
    return value.has_value() ? *value : QString();
}

std::optional<Id> optionalIdFromDb(const QVariant& value)
{
    if (value.isNull()) {
        return std::nullopt;
    }
    const QString id = value.toString();
    if (id.isEmpty()) {
        return std::nullopt;
    }
    return id;
}

QString optionalUtcToDb(const std::optional<QDateTime>& value)
{
    if (!value.has_value() || !value->isValid()) {
        return {};
    }
    return toIsoUtc(*value);
}

std::optional<QDateTime> optionalUtcFromDb(const QVariant& value)
{
    if (value.isNull()) {
        return std::nullopt;
    }
    const QDateTime parsed = fromIsoUtc(value.toString());
    if (!parsed.isValid()) {
        return std::nullopt;
    }
    return parsed;
}

QString anchorLocalForDisplay(const QDate& date, const QTime& time)
{
    return date.toString(QStringLiteral("yyyy-MM-dd")) + QLatin1Char('T')
        + time.toString(QStringLiteral("HH:mm:ss"));
}

QString anchorLocalToDb(const QDate& date, const QTime& time)
{
    return anchorLocalForDisplay(date, time);
}

bool parseAnchorLocal(const QString& value, QDate& date, QTime& time)
{
    const QDateTime parsed = QDateTime::fromString(value, QStringLiteral("yyyy-MM-dd'T'HH:mm:ss"));
    if (!parsed.isValid()) {
        return false;
    }
    date = parsed.date();
    time = parsed.time();
    return date.isValid() && time.isValid();
}

Goal readGoal(const QSqlQuery& query)
{
    Goal goal;
    goal.id = text(query, "id");
    goal.title = text(query, "title");
    goal.description = text(query, "description");
    if (const auto status = goalStatusFromKey(text(query, "status"))) {
        goal.status = *status;
    }
    const QString target = text(query, "target_date");
    if (!target.isEmpty()) {
        const QDate parsed = fromIsoDate(target);
        if (parsed.isValid()) {
            goal.targetDate = parsed;
        }
    }
    goal.createdAt = fromIsoUtc(text(query, "created_at"));
    goal.updatedAt = fromIsoUtc(text(query, "updated_at"));
    return goal;
}

Plan readPlan(const QSqlQuery& query)
{
    Plan plan;
    plan.id = text(query, "id");
    plan.goalId = optionalIdFromDb(query.value(QStringLiteral("goal_id")));
    plan.title = text(query, "title");
    plan.details = text(query, "details");
    plan.plannedForUtc = optionalUtcFromDb(query.value(QStringLiteral("planned_for_utc")));
    if (const auto status = planStatusFromKey(text(query, "status"))) {
        plan.status = *status;
    }
    plan.createdAt = fromIsoUtc(text(query, "created_at"));
    plan.updatedAt = fromIsoUtc(text(query, "updated_at"));
    return plan;
}

Checklist readChecklist(const QSqlQuery& query)
{
    Checklist checklist;
    checklist.id = text(query, "id");
    checklist.kind = text(query, "kind") == QStringLiteral("template") ? ChecklistKind::Template : ChecklistKind::Action;
    checklist.goalId = optionalIdFromDb(query.value(QStringLiteral("goal_id")));
    checklist.planId = optionalIdFromDb(query.value(QStringLiteral("plan_id")));
    checklist.title = text(query, "title");
    checklist.description = text(query, "description");
    checklist.createdAt = fromIsoUtc(text(query, "created_at"));
    checklist.updatedAt = fromIsoUtc(text(query, "updated_at"));
    return checklist;
}

ChecklistItem readChecklistItem(const QSqlQuery& query)
{
    ChecklistItem item;
    item.id = text(query, "id");
    item.checklistId = text(query, "checklist_id");
    item.text = text(query, "text");
    item.done = integer(query, "is_done") != 0;
    item.position = integer(query, "position");
    item.createdAt = fromIsoUtc(text(query, "created_at"));
    item.updatedAt = fromIsoUtc(text(query, "updated_at"));
    return item;
}

Note readNote(const QSqlQuery& query)
{
    Note note;
    note.id = text(query, "id");
    note.goalId = optionalIdFromDb(query.value(QStringLiteral("goal_id")));
    note.title = text(query, "title");
    note.bodyMarkdown = text(query, "body_markdown");
    note.createdAt = fromIsoUtc(text(query, "created_at"));
    note.updatedAt = fromIsoUtc(text(query, "updated_at"));
    return note;
}

ProgressEntry readProgressEntry(const QSqlQuery& query)
{
    ProgressEntry entry;
    entry.id = text(query, "id");
    entry.goalId = text(query, "goal_id");
    entry.entryDate = fromIsoDate(text(query, "entry_date"));
    entry.summary = text(query, "summary");
    entry.improved = text(query, "improved");
    entry.achieved = text(query, "achieved");
    entry.nextStep = text(query, "next_step");
    entry.createdAt = fromIsoUtc(text(query, "created_at"));
    entry.updatedAt = fromIsoUtc(text(query, "updated_at"));
    return entry;
}

Reminder readReminder(const QSqlQuery& query)
{
    Reminder reminder;
    reminder.id = text(query, "id");
    reminder.title = text(query, "title");
    reminder.notes = text(query, "notes");
    parseAnchorLocal(text(query, "anchor_local"), reminder.anchorDate, reminder.anchorTime);
    reminder.timezoneId = text(query, "timezone").toUtf8();
    if (const auto recurrence = recurrenceFromKey(text(query, "recurrence"))) {
        reminder.recurrence = *recurrence;
    }
    reminder.nextFireAtUtc = fromIsoUtc(text(query, "next_fire_at_utc"));
    if (const auto status = reminderStatusFromKey(text(query, "status"))) {
        reminder.status = *status;
    }
    reminder.goalId = optionalIdFromDb(query.value(QStringLiteral("goal_id")));
    reminder.planId = optionalIdFromDb(query.value(QStringLiteral("plan_id")));
    reminder.checklistItemId = optionalIdFromDb(query.value(QStringLiteral("checklist_item_id")));
    reminder.lastNotifiedAtUtc = optionalUtcFromDb(query.value(QStringLiteral("last_notified_at_utc")));
    reminder.createdAt = fromIsoUtc(text(query, "created_at"));
    reminder.updatedAt = fromIsoUtc(text(query, "updated_at"));
    return reminder;
}

} // namespace ork::mappers
