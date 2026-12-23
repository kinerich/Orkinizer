#include "services/backup_service.h"

#include "data/mappers.h"
#include "domain/inputs.h"
#include "domain/reminder_schedule.h"
#include "domain/validation.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <QSet>

#include <cmath>

namespace ork {

namespace {

constexpr const char* kAppVersion = "1.0.0";

QJsonValue nullValue()
{
    return QJsonValue(QJsonValue::Null);
}

QJsonObject encodeGoal(const Goal& goal)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), goal.id);
    o.insert(QStringLiteral("title"), goal.title);
    o.insert(QStringLiteral("description"), goal.description);
    o.insert(QStringLiteral("status"), goalStatusKey(goal.status));
    o.insert(QStringLiteral("target_date"), goal.targetDate.has_value() ? QJsonValue(mappers::toIsoDate(*goal.targetDate)) : nullValue());
    o.insert(QStringLiteral("created_at"), mappers::toIsoUtc(goal.createdAt));
    o.insert(QStringLiteral("updated_at"), mappers::toIsoUtc(goal.updatedAt));
    return o;
}

QJsonObject encodePlan(const Plan& plan)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), plan.id);
    o.insert(QStringLiteral("goal_id"), plan.goalId.has_value() ? QJsonValue(*plan.goalId) : nullValue());
    o.insert(QStringLiteral("title"), plan.title);
    o.insert(QStringLiteral("details"), plan.details);
    o.insert(QStringLiteral("planned_for_utc"), plan.plannedForUtc.has_value() ? QJsonValue(mappers::toIsoUtc(*plan.plannedForUtc)) : nullValue());
    o.insert(QStringLiteral("status"), planStatusKey(plan.status));
    o.insert(QStringLiteral("created_at"), mappers::toIsoUtc(plan.createdAt));
    o.insert(QStringLiteral("updated_at"), mappers::toIsoUtc(plan.updatedAt));
    return o;
}

QJsonObject encodeChecklist(const Checklist& checklist)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), checklist.id);
    o.insert(QStringLiteral("kind"), checklistKindKey(checklist.kind));
    o.insert(QStringLiteral("goal_id"), checklist.goalId.has_value() ? QJsonValue(*checklist.goalId) : nullValue());
    o.insert(QStringLiteral("plan_id"), checklist.planId.has_value() ? QJsonValue(*checklist.planId) : nullValue());
    o.insert(QStringLiteral("title"), checklist.title);
    o.insert(QStringLiteral("description"), checklist.description);
    o.insert(QStringLiteral("created_at"), mappers::toIsoUtc(checklist.createdAt));
    o.insert(QStringLiteral("updated_at"), mappers::toIsoUtc(checklist.updatedAt));
    return o;
}

QJsonObject encodeChecklistItem(const ChecklistItem& item)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), item.id);
    o.insert(QStringLiteral("checklist_id"), item.checklistId);
    o.insert(QStringLiteral("text"), item.text);
    o.insert(QStringLiteral("is_done"), item.done);
    o.insert(QStringLiteral("position"), item.position);
    o.insert(QStringLiteral("created_at"), mappers::toIsoUtc(item.createdAt));
    o.insert(QStringLiteral("updated_at"), mappers::toIsoUtc(item.updatedAt));
    return o;
}

QJsonObject encodeNote(const Note& note)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), note.id);
    o.insert(QStringLiteral("goal_id"), note.goalId.has_value() ? QJsonValue(*note.goalId) : nullValue());
    o.insert(QStringLiteral("title"), note.title);
    o.insert(QStringLiteral("body_markdown"), note.bodyMarkdown);
    o.insert(QStringLiteral("created_at"), mappers::toIsoUtc(note.createdAt));
    o.insert(QStringLiteral("updated_at"), mappers::toIsoUtc(note.updatedAt));
    return o;
}

QJsonObject encodeProgress(const ProgressEntry& entry)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), entry.id);
    o.insert(QStringLiteral("goal_id"), entry.goalId);
    o.insert(QStringLiteral("entry_date"), mappers::toIsoDate(entry.entryDate));
    o.insert(QStringLiteral("summary"), entry.summary);
    o.insert(QStringLiteral("improved"), entry.improved);
    o.insert(QStringLiteral("achieved"), entry.achieved);
    o.insert(QStringLiteral("next_step"), entry.nextStep);
    o.insert(QStringLiteral("created_at"), mappers::toIsoUtc(entry.createdAt));
    o.insert(QStringLiteral("updated_at"), mappers::toIsoUtc(entry.updatedAt));
    return o;
}

QJsonObject encodeReminder(const Reminder& reminder)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), reminder.id);
    o.insert(QStringLiteral("title"), reminder.title);
    o.insert(QStringLiteral("notes"), reminder.notes);
    o.insert(QStringLiteral("anchor_local"), mappers::anchorLocalToDb(reminder.anchorDate, reminder.anchorTime));
    o.insert(QStringLiteral("timezone"), QString::fromUtf8(reminder.timezoneId));
    o.insert(QStringLiteral("recurrence"), recurrenceKey(reminder.recurrence));
    o.insert(QStringLiteral("next_fire_at_utc"), mappers::toIsoUtc(reminder.nextFireAtUtc));
    o.insert(QStringLiteral("status"), reminderStatusKey(reminder.status));
    o.insert(QStringLiteral("goal_id"), reminder.goalId.has_value() ? QJsonValue(*reminder.goalId) : nullValue());
    o.insert(QStringLiteral("plan_id"), reminder.planId.has_value() ? QJsonValue(*reminder.planId) : nullValue());
    o.insert(QStringLiteral("checklist_item_id"), reminder.checklistItemId.has_value() ? QJsonValue(*reminder.checklistItemId) : nullValue());
    o.insert(QStringLiteral("last_notified_at_utc"),
             reminder.lastNotifiedAtUtc.has_value() ? QJsonValue(mappers::toIsoUtc(*reminder.lastNotifiedAtUtc)) : nullValue());
    o.insert(QStringLiteral("created_at"), mappers::toIsoUtc(reminder.createdAt));
    o.insert(QStringLiteral("updated_at"), mappers::toIsoUtc(reminder.updatedAt));
    return o;
}

class Parser {
public:
    bool fail(const QString& message)
    {
        if (error.isEmpty()) {
            error = message;
        }
        return false;
    }

    bool requireKey(const QJsonObject& object, const QString& key, const QString& path)
    {
        if (!object.contains(key)) {
            return fail(QStringLiteral("%1.%2 is missing.").arg(path, key));
        }
        return true;
    }

    bool string(const QJsonObject& object, const QString& key, const QString& path, QString& out)
    {
        if (!requireKey(object, key, path)) return false;
        const QJsonValue value = object.value(key);
        if (!value.isString()) {
            return fail(QStringLiteral("%1.%2 must be a string.").arg(path, key));
        }
        out = value.toString();
        return true;
    }

    bool nullableString(const QJsonObject& object, const QString& key, const QString& path, QString& out)
    {
        if (!requireKey(object, key, path)) return false;
        const QJsonValue value = object.value(key);
        if (value.isNull()) {
            out.clear();
            return true;
        }
        if (!value.isString()) {
            return fail(QStringLiteral("%1.%2 must be a string or null.").arg(path, key));
        }
        out = value.toString();
        return true;
    }

    bool boolean(const QJsonObject& object, const QString& key, const QString& path, bool& out)
    {
        if (!requireKey(object, key, path)) return false;
        const QJsonValue value = object.value(key);
        if (!value.isBool()) {
            return fail(QStringLiteral("%1.%2 must be true or false.").arg(path, key));
        }
        out = value.toBool();
        return true;
    }

    bool integer(const QJsonObject& object, const QString& key, const QString& path, int& out)
    {
        if (!requireKey(object, key, path)) return false;
        const QJsonValue value = object.value(key);
        if (!value.isDouble()) {
            return fail(QStringLiteral("%1.%2 must be an integer.").arg(path, key));
        }
        const double number = value.toDouble();
        if (!std::isfinite(number) || std::floor(number) != number || number < 0 || number > 1000000000.0) {
            return fail(QStringLiteral("%1.%2 must be a non-negative integer.").arg(path, key));
        }
        out = static_cast<int>(number);
        return true;
    }

    bool uuid(const QJsonObject& object, const QString& key, const QString& path, QString& out)
    {
        if (!string(object, key, path, out)) return false;
        if (!validation::isUuid(out)) {
            return fail(QStringLiteral("%1.%2 must be a UUID.").arg(path, key));
        }
        return true;
    }

    bool nullableUuid(const QJsonObject& object, const QString& key, const QString& path, std::optional<Id>& out)
    {
        QString text;
        if (!nullableString(object, key, path, text)) return false;
        if (text.isEmpty()) {
            out = std::nullopt;
            return true;
        }
        if (!validation::isUuid(text)) {
            return fail(QStringLiteral("%1.%2 must be a UUID or null.").arg(path, key));
        }
        out = text;
        return true;
    }

    bool utcTimestamp(const QJsonObject& object, const QString& key, const QString& path, QDateTime& out)
    {
        QString text;
        if (!string(object, key, path, text)) return false;
        if (!text.endsWith(QLatin1Char('Z'))) {
            return fail(QStringLiteral("%1.%2 must be an ISO-8601 UTC timestamp ending in Z.").arg(path, key));
        }
        out = mappers::fromIsoUtc(text);
        if (!out.isValid()) {
            return fail(QStringLiteral("%1.%2 is not a valid timestamp.").arg(path, key));
        }
        return true;
    }

    bool nullableUtcTimestamp(const QJsonObject& object, const QString& key, const QString& path, std::optional<QDateTime>& out)
    {
        QString text;
        if (!nullableString(object, key, path, text)) return false;
        if (text.isEmpty()) {
            out = std::nullopt;
            return true;
        }
        if (!text.endsWith(QLatin1Char('Z'))) {
            return fail(QStringLiteral("%1.%2 must be an ISO-8601 UTC timestamp ending in Z or null.").arg(path, key));
        }
        const QDateTime parsed = mappers::fromIsoUtc(text);
        if (!parsed.isValid()) {
            return fail(QStringLiteral("%1.%2 is not a valid timestamp.").arg(path, key));
        }
        out = parsed;
        return true;
    }

    bool date(const QJsonObject& object, const QString& key, const QString& path, QDate& out)
    {
        QString text;
        if (!string(object, key, path, text)) return false;
        out = QDate::fromString(text, Qt::ISODate);
        if (!out.isValid() || text.size() != 10) {
            return fail(QStringLiteral("%1.%2 must be a YYYY-MM-DD date.").arg(path, key));
        }
        return true;
    }

    bool nullableDate(const QJsonObject& object, const QString& key, const QString& path, std::optional<QDate>& out)
    {
        QString text;
        if (!nullableString(object, key, path, text)) return false;
        if (text.isEmpty()) {
            out = std::nullopt;
            return true;
        }
        const QDate parsed = QDate::fromString(text, Qt::ISODate);
        if (!parsed.isValid() || text.size() != 10) {
            return fail(QStringLiteral("%1.%2 must be a YYYY-MM-DD date or null.").arg(path, key));
        }
        out = parsed;
        return true;
    }

    bool tag(const QJsonObject& object, const QString& key, const QString& path, QString& out)
    {
        QString text;
        if (!string(object, key, path, text)) return false;
        if (text.isEmpty() || validation::normalizeTag(text) != text) {
            return fail(QStringLiteral("%1.%2 must be a normalized tag.").arg(path, key));
        }
        const Result<QStringList> normalized = validation::normalizeTags({text});
        if (!normalized.ok()) {
            return fail(QStringLiteral("%1.%2: %3").arg(path, key, normalized.error));
        }
        out = text;
        return true;
    }

    const QJsonArray array(const QJsonObject& data, const QString& key)
    {
        if (!data.contains(key)) {
            fail(QStringLiteral("data.%1 is missing.").arg(key));
            return {};
        }
        const QJsonValue value = data.value(key);
        if (!value.isArray()) {
            fail(QStringLiteral("data.%1 must be an array.").arg(key));
            return {};
        }
        return value.toArray();
    }

    QString error;
};

Result<BackupSnapshot> parseSnapshot(const QJsonObject& root)
{
    Parser p;
    QString format;
    if (!p.string(root, QStringLiteral("format"), QStringLiteral("backup"), format)) return Result<BackupSnapshot>::failure(p.error);
    if (format != QString::fromLatin1(BackupService::kFormatName)) {
        return Result<BackupSnapshot>::failure(QStringLiteral("This is not an Orkinizer backup file."));
    }
    int version = 0;
    if (!p.integer(root, QStringLiteral("version"), QStringLiteral("backup"), version)) return Result<BackupSnapshot>::failure(p.error);
    if (version != BackupService::kFormatVersion) {
        return Result<BackupSnapshot>::failure(QStringLiteral("Unsupported backup version %1. This app can restore version %2 backups.").arg(version).arg(BackupService::kFormatVersion));
    }
    QDateTime exportedAt;
    if (!p.utcTimestamp(root, QStringLiteral("exported_at_utc"), QStringLiteral("backup"), exportedAt)) return Result<BackupSnapshot>::failure(p.error);
    QString appVersion;
    if (!p.string(root, QStringLiteral("app_version"), QStringLiteral("backup"), appVersion)) return Result<BackupSnapshot>::failure(p.error);
    if (!root.contains(QStringLiteral("data")) || !root.value(QStringLiteral("data")).isObject()) {
        return Result<BackupSnapshot>::failure(QStringLiteral("data must be an object."));
    }
    const QJsonObject data = root.value(QStringLiteral("data")).toObject();

    BackupSnapshot snapshot;

    // Goals
    {
        const QJsonArray array = p.array(data, QStringLiteral("goals"));
        if (!p.error.isEmpty()) return Result<BackupSnapshot>::failure(p.error);
        QSet<QString> ids;
        for (int i = 0; i < array.size(); ++i) {
            const QString path = QStringLiteral("data.goals[%1]").arg(i);
            if (!array.at(i).isObject()) return Result<BackupSnapshot>::failure(path + QStringLiteral(" must be an object."));
            const QJsonObject o = array.at(i).toObject();
            Goal goal;
            QString statusKey;
            if (!p.uuid(o, QStringLiteral("id"), path, goal.id)
                || !p.string(o, QStringLiteral("title"), path, goal.title)
                || !p.string(o, QStringLiteral("description"), path, goal.description)
                || !p.string(o, QStringLiteral("status"), path, statusKey)
                || !p.nullableDate(o, QStringLiteral("target_date"), path, goal.targetDate)
                || !p.utcTimestamp(o, QStringLiteral("created_at"), path, goal.createdAt)
                || !p.utcTimestamp(o, QStringLiteral("updated_at"), path, goal.updatedAt)) {
                return Result<BackupSnapshot>::failure(p.error);
            }
            if (ids.contains(goal.id)) return Result<BackupSnapshot>::failure(path + QStringLiteral(".id is duplicated."));
            ids.insert(goal.id);
            const auto status = goalStatusFromKey(statusKey);
            if (!status.has_value()) return Result<BackupSnapshot>::failure(path + QStringLiteral(".status is invalid."));
            goal.status = *status;
            const GoalInput input{goal.title, goal.description, goal.status, goal.targetDate};
            if (const QString error = validation::validateGoalInput(input); !error.isEmpty()) {
                return Result<BackupSnapshot>::failure(path + QStringLiteral(": ") + error);
            }
            snapshot.goals.append(goal);
        }
    }

    // Plans
    {
        const QJsonArray array = p.array(data, QStringLiteral("plans"));
        if (!p.error.isEmpty()) return Result<BackupSnapshot>::failure(p.error);
        QSet<QString> ids;
        for (int i = 0; i < array.size(); ++i) {
            const QString path = QStringLiteral("data.plans[%1]").arg(i);
            if (!array.at(i).isObject()) return Result<BackupSnapshot>::failure(path + QStringLiteral(" must be an object."));
            const QJsonObject o = array.at(i).toObject();
            Plan plan;
            QString statusKey;
            if (!p.uuid(o, QStringLiteral("id"), path, plan.id)
                || !p.nullableUuid(o, QStringLiteral("goal_id"), path, plan.goalId)
                || !p.string(o, QStringLiteral("title"), path, plan.title)
                || !p.string(o, QStringLiteral("details"), path, plan.details)
                || !p.nullableUtcTimestamp(o, QStringLiteral("planned_for_utc"), path, plan.plannedForUtc)
                || !p.string(o, QStringLiteral("status"), path, statusKey)
                || !p.utcTimestamp(o, QStringLiteral("created_at"), path, plan.createdAt)
                || !p.utcTimestamp(o, QStringLiteral("updated_at"), path, plan.updatedAt)) {
                return Result<BackupSnapshot>::failure(p.error);
            }
            if (ids.contains(plan.id)) return Result<BackupSnapshot>::failure(path + QStringLiteral(".id is duplicated."));
            ids.insert(plan.id);
            const auto status = planStatusFromKey(statusKey);
            if (!status.has_value()) return Result<BackupSnapshot>::failure(path + QStringLiteral(".status is invalid."));
            plan.status = *status;
            const PlanInput input{plan.title, plan.details, plan.plannedForUtc, plan.status, plan.goalId};
            if (const QString error = validation::validatePlanInput(input); !error.isEmpty()) {
                return Result<BackupSnapshot>::failure(path + QStringLiteral(": ") + error);
            }
            snapshot.plans.append(plan);
        }
    }

    // Checklists
    {
        const QJsonArray array = p.array(data, QStringLiteral("checklists"));
        if (!p.error.isEmpty()) return Result<BackupSnapshot>::failure(p.error);
        QSet<QString> ids;
        for (int i = 0; i < array.size(); ++i) {
            const QString path = QStringLiteral("data.checklists[%1]").arg(i);
            if (!array.at(i).isObject()) return Result<BackupSnapshot>::failure(path + QStringLiteral(" must be an object."));
            const QJsonObject o = array.at(i).toObject();
            Checklist checklist;
            QString kindKey;
            if (!p.uuid(o, QStringLiteral("id"), path, checklist.id)
                || !p.string(o, QStringLiteral("kind"), path, kindKey)
                || !p.nullableUuid(o, QStringLiteral("goal_id"), path, checklist.goalId)
                || !p.nullableUuid(o, QStringLiteral("plan_id"), path, checklist.planId)
                || !p.string(o, QStringLiteral("title"), path, checklist.title)
                || !p.string(o, QStringLiteral("description"), path, checklist.description)
                || !p.utcTimestamp(o, QStringLiteral("created_at"), path, checklist.createdAt)
                || !p.utcTimestamp(o, QStringLiteral("updated_at"), path, checklist.updatedAt)) {
                return Result<BackupSnapshot>::failure(p.error);
            }
            if (kindKey == QStringLiteral("action")) checklist.kind = ChecklistKind::Action;
            else if (kindKey == QStringLiteral("template")) checklist.kind = ChecklistKind::Template;
            else return Result<BackupSnapshot>::failure(path + QStringLiteral(".kind is invalid."));
            if (ids.contains(checklist.id)) return Result<BackupSnapshot>::failure(path + QStringLiteral(".id is duplicated."));
            ids.insert(checklist.id);
            const ChecklistInput input{checklist.title, checklist.description, {}};
            if (const QString error = validation::validateChecklistInput(input); !error.isEmpty()) {
                return Result<BackupSnapshot>::failure(path + QStringLiteral(": ") + error);
            }
            if (checklist.kind == ChecklistKind::Template && (checklist.goalId.has_value() || checklist.planId.has_value())) {
                return Result<BackupSnapshot>::failure(path + QStringLiteral(": templates cannot have a goal or plan."));
            }
            if (checklist.kind == ChecklistKind::Action && (checklist.goalId.has_value() == checklist.planId.has_value())) {
                return Result<BackupSnapshot>::failure(path + QStringLiteral(": action checklists need exactly one of goal_id or plan_id."));
            }
            snapshot.checklists.append(checklist);
        }
    }

    // Checklist items
    {
        const QJsonArray array = p.array(data, QStringLiteral("checklist_items"));
        if (!p.error.isEmpty()) return Result<BackupSnapshot>::failure(p.error);
        QSet<QString> ids;
        for (int i = 0; i < array.size(); ++i) {
            const QString path = QStringLiteral("data.checklist_items[%1]").arg(i);
            if (!array.at(i).isObject()) return Result<BackupSnapshot>::failure(path + QStringLiteral(" must be an object."));
            const QJsonObject o = array.at(i).toObject();
            ChecklistItem item;
            if (!p.uuid(o, QStringLiteral("id"), path, item.id)
                || !p.uuid(o, QStringLiteral("checklist_id"), path, item.checklistId)
                || !p.string(o, QStringLiteral("text"), path, item.text)
                || !p.boolean(o, QStringLiteral("is_done"), path, item.done)
                || !p.integer(o, QStringLiteral("position"), path, item.position)
                || !p.utcTimestamp(o, QStringLiteral("created_at"), path, item.createdAt)
                || !p.utcTimestamp(o, QStringLiteral("updated_at"), path, item.updatedAt)) {
                return Result<BackupSnapshot>::failure(p.error);
            }
            if (ids.contains(item.id)) return Result<BackupSnapshot>::failure(path + QStringLiteral(".id is duplicated."));
            ids.insert(item.id);
            if (const QString error = validation::validateChecklistItemText(item.text); !error.isEmpty()) {
                return Result<BackupSnapshot>::failure(path + QStringLiteral(": ") + error);
            }
            snapshot.checklistItems.append(item);
        }
    }

    // Checklist tags
    {
        const QJsonArray array = p.array(data, QStringLiteral("checklist_tags"));
        if (!p.error.isEmpty()) return Result<BackupSnapshot>::failure(p.error);
        QSet<QString> pairs;
        for (int i = 0; i < array.size(); ++i) {
            const QString path = QStringLiteral("data.checklist_tags[%1]").arg(i);
            if (!array.at(i).isObject()) return Result<BackupSnapshot>::failure(path + QStringLiteral(" must be an object."));
            const QJsonObject o = array.at(i).toObject();
            ChecklistTag tag;
            if (!p.uuid(o, QStringLiteral("checklist_id"), path, tag.checklistId)
                || !p.tag(o, QStringLiteral("tag"), path, tag.tag)) {
                return Result<BackupSnapshot>::failure(p.error);
            }
            const QString pair = tag.checklistId + QLatin1Char('\n') + tag.tag;
            if (pairs.contains(pair)) return Result<BackupSnapshot>::failure(path + QStringLiteral(" is duplicated."));
            pairs.insert(pair);
            snapshot.checklistTags.append(tag);
        }
    }

    // Notes
    {
        const QJsonArray array = p.array(data, QStringLiteral("notes"));
        if (!p.error.isEmpty()) return Result<BackupSnapshot>::failure(p.error);
        QSet<QString> ids;
        for (int i = 0; i < array.size(); ++i) {
            const QString path = QStringLiteral("data.notes[%1]").arg(i);
            if (!array.at(i).isObject()) return Result<BackupSnapshot>::failure(path + QStringLiteral(" must be an object."));
            const QJsonObject o = array.at(i).toObject();
            Note note;
            if (!p.uuid(o, QStringLiteral("id"), path, note.id)
                || !p.nullableUuid(o, QStringLiteral("goal_id"), path, note.goalId)
                || !p.string(o, QStringLiteral("title"), path, note.title)
                || !p.string(o, QStringLiteral("body_markdown"), path, note.bodyMarkdown)
                || !p.utcTimestamp(o, QStringLiteral("created_at"), path, note.createdAt)
                || !p.utcTimestamp(o, QStringLiteral("updated_at"), path, note.updatedAt)) {
                return Result<BackupSnapshot>::failure(p.error);
            }
            if (ids.contains(note.id)) return Result<BackupSnapshot>::failure(path + QStringLiteral(".id is duplicated."));
            ids.insert(note.id);
            const NoteInput input{note.title, note.bodyMarkdown, {}, note.goalId};
            if (const QString error = validation::validateNoteInput(input); !error.isEmpty()) {
                return Result<BackupSnapshot>::failure(path + QStringLiteral(": ") + error);
            }
            snapshot.notes.append(note);
        }
    }

    // Note tags
    {
        const QJsonArray array = p.array(data, QStringLiteral("note_tags"));
        if (!p.error.isEmpty()) return Result<BackupSnapshot>::failure(p.error);
        QSet<QString> pairs;
        for (int i = 0; i < array.size(); ++i) {
            const QString path = QStringLiteral("data.note_tags[%1]").arg(i);
            if (!array.at(i).isObject()) return Result<BackupSnapshot>::failure(path + QStringLiteral(" must be an object."));
            const QJsonObject o = array.at(i).toObject();
            NoteTag tag;
            if (!p.uuid(o, QStringLiteral("note_id"), path, tag.noteId)
                || !p.tag(o, QStringLiteral("tag"), path, tag.tag)) {
                return Result<BackupSnapshot>::failure(p.error);
            }
            const QString pair = tag.noteId + QLatin1Char('\n') + tag.tag;
            if (pairs.contains(pair)) return Result<BackupSnapshot>::failure(path + QStringLiteral(" is duplicated."));
            pairs.insert(pair);
            snapshot.noteTags.append(tag);
        }
    }

    // Progress entries
    {
        const QJsonArray array = p.array(data, QStringLiteral("progress_entries"));
        if (!p.error.isEmpty()) return Result<BackupSnapshot>::failure(p.error);
        QSet<QString> ids;
        for (int i = 0; i < array.size(); ++i) {
            const QString path = QStringLiteral("data.progress_entries[%1]").arg(i);
            if (!array.at(i).isObject()) return Result<BackupSnapshot>::failure(path + QStringLiteral(" must be an object."));
            const QJsonObject o = array.at(i).toObject();
            ProgressEntry entry;
            if (!p.uuid(o, QStringLiteral("id"), path, entry.id)
                || !p.uuid(o, QStringLiteral("goal_id"), path, entry.goalId)
                || !p.date(o, QStringLiteral("entry_date"), path, entry.entryDate)
                || !p.string(o, QStringLiteral("summary"), path, entry.summary)
                || !p.string(o, QStringLiteral("improved"), path, entry.improved)
                || !p.string(o, QStringLiteral("achieved"), path, entry.achieved)
                || !p.string(o, QStringLiteral("next_step"), path, entry.nextStep)
                || !p.utcTimestamp(o, QStringLiteral("created_at"), path, entry.createdAt)
                || !p.utcTimestamp(o, QStringLiteral("updated_at"), path, entry.updatedAt)) {
                return Result<BackupSnapshot>::failure(p.error);
            }
            if (ids.contains(entry.id)) return Result<BackupSnapshot>::failure(path + QStringLiteral(".id is duplicated."));
            ids.insert(entry.id);
            const ProgressInput input{entry.entryDate, entry.summary, entry.improved, entry.achieved, entry.nextStep};
            if (const QString error = validation::validateProgressInput(input); !error.isEmpty()) {
                return Result<BackupSnapshot>::failure(path + QStringLiteral(": ") + error);
            }
            snapshot.progressEntries.append(entry);
        }
    }

    // Reminders
    {
        const QJsonArray array = p.array(data, QStringLiteral("reminders"));
        if (!p.error.isEmpty()) return Result<BackupSnapshot>::failure(p.error);
        QSet<QString> ids;
        for (int i = 0; i < array.size(); ++i) {
            const QString path = QStringLiteral("data.reminders[%1]").arg(i);
            if (!array.at(i).isObject()) return Result<BackupSnapshot>::failure(path + QStringLiteral(" must be an object."));
            const QJsonObject o = array.at(i).toObject();
            Reminder reminder;
            QString anchorLocal;
            QString timezone;
            QString recurrenceStr;
            QString statusStr;
            if (!p.uuid(o, QStringLiteral("id"), path, reminder.id)
                || !p.string(o, QStringLiteral("title"), path, reminder.title)
                || !p.string(o, QStringLiteral("notes"), path, reminder.notes)
                || !p.string(o, QStringLiteral("anchor_local"), path, anchorLocal)
                || !p.string(o, QStringLiteral("timezone"), path, timezone)
                || !p.string(o, QStringLiteral("recurrence"), path, recurrenceStr)
                || !p.utcTimestamp(o, QStringLiteral("next_fire_at_utc"), path, reminder.nextFireAtUtc)
                || !p.string(o, QStringLiteral("status"), path, statusStr)
                || !p.nullableUuid(o, QStringLiteral("goal_id"), path, reminder.goalId)
                || !p.nullableUuid(o, QStringLiteral("plan_id"), path, reminder.planId)
                || !p.nullableUuid(o, QStringLiteral("checklist_item_id"), path, reminder.checklistItemId)
                || !p.nullableUtcTimestamp(o, QStringLiteral("last_notified_at_utc"), path, reminder.lastNotifiedAtUtc)
                || !p.utcTimestamp(o, QStringLiteral("created_at"), path, reminder.createdAt)
                || !p.utcTimestamp(o, QStringLiteral("updated_at"), path, reminder.updatedAt)) {
                return Result<BackupSnapshot>::failure(p.error);
            }
            if (ids.contains(reminder.id)) return Result<BackupSnapshot>::failure(path + QStringLiteral(".id is duplicated."));
            ids.insert(reminder.id);
            if (!mappers::parseAnchorLocal(anchorLocal, reminder.anchorDate, reminder.anchorTime)) {
                return Result<BackupSnapshot>::failure(path + QStringLiteral(".anchor_local must use YYYY-MM-DDTHH:MM:SS."));
            }
            reminder.timezoneId = timezone.toUtf8();
            const auto recurrence = recurrenceFromKey(recurrenceStr);
            if (!recurrence.has_value()) return Result<BackupSnapshot>::failure(path + QStringLiteral(".recurrence is invalid."));
            reminder.recurrence = *recurrence;
            const auto status = reminderStatusFromKey(statusStr);
            if (!status.has_value()) return Result<BackupSnapshot>::failure(path + QStringLiteral(".status is invalid."));
            reminder.status = *status;
            const ReminderDetailsInput details{reminder.title, reminder.notes, reminder.goalId, reminder.planId, reminder.checklistItemId};
            if (const QString error = validation::validateReminderDetailsInput(details); !error.isEmpty()) {
                return Result<BackupSnapshot>::failure(path + QStringLiteral(": ") + error);
            }
            const ReminderScheduleInput scheduleInput{reminder.anchorDate, reminder.anchorTime, reminder.timezoneId, reminder.recurrence};
            if (const QString error = validation::validateReminderScheduleInput(scheduleInput); !error.isEmpty()) {
                return Result<BackupSnapshot>::failure(path + QStringLiteral(": ") + error);
            }
            snapshot.reminders.append(reminder);
        }
    }

    // Referential integrity
    QSet<QString> goalIds;
    for (const Goal& g : snapshot.goals) goalIds.insert(g.id);
    QSet<QString> planIds;
    for (const Plan& p : snapshot.plans) planIds.insert(p.id);
    QSet<QString> checklistIds;
    QHash<QString, ChecklistKind> checklistKinds;
    for (const Checklist& c : snapshot.checklists) {
        checklistIds.insert(c.id);
        checklistKinds.insert(c.id, c.kind);
        if (c.goalId.has_value() && !goalIds.contains(*c.goalId)) {
            return Result<BackupSnapshot>::failure(QStringLiteral("Checklist %1 references a missing goal.").arg(c.id));
        }
        if (c.planId.has_value() && !planIds.contains(*c.planId)) {
            return Result<BackupSnapshot>::failure(QStringLiteral("Checklist %1 references a missing plan.").arg(c.id));
        }
    }
    for (const Plan& plan : snapshot.plans) {
        if (plan.goalId.has_value() && !goalIds.contains(*plan.goalId)) {
            return Result<BackupSnapshot>::failure(QStringLiteral("Plan %1 references a missing goal.").arg(plan.id));
        }
    }
    QSet<QString> itemIds;
    QHash<QString, QString> itemChecklists;
    for (const ChecklistItem& item : snapshot.checklistItems) {
        itemIds.insert(item.id);
        itemChecklists.insert(item.id, item.checklistId);
        if (!checklistIds.contains(item.checklistId)) {
            return Result<BackupSnapshot>::failure(QStringLiteral("Checklist item %1 references a missing checklist.").arg(item.id));
        }
    }
    for (const ChecklistTag& tag : snapshot.checklistTags) {
        if (!checklistIds.contains(tag.checklistId)) {
            return Result<BackupSnapshot>::failure(QStringLiteral("Checklist tag references a missing checklist."));
        }
        if (checklistKinds.value(tag.checklistId) != ChecklistKind::Template) {
            return Result<BackupSnapshot>::failure(QStringLiteral("Only checklist templates can have tags."));
        }
    }
    QSet<QString> noteIds;
    for (const Note& note : snapshot.notes) {
        noteIds.insert(note.id);
        if (note.goalId.has_value() && !goalIds.contains(*note.goalId)) {
            return Result<BackupSnapshot>::failure(QStringLiteral("Note %1 references a missing goal.").arg(note.id));
        }
    }
    for (const NoteTag& tag : snapshot.noteTags) {
        if (!noteIds.contains(tag.noteId)) {
            return Result<BackupSnapshot>::failure(QStringLiteral("Note tag references a missing note."));
        }
    }
    for (const ProgressEntry& entry : snapshot.progressEntries) {
        if (!goalIds.contains(entry.goalId)) {
            return Result<BackupSnapshot>::failure(QStringLiteral("Progress entry %1 references a missing goal.").arg(entry.id));
        }
    }
    for (const Reminder& reminder : snapshot.reminders) {
        if (reminder.goalId.has_value() && !goalIds.contains(*reminder.goalId)) {
            return Result<BackupSnapshot>::failure(QStringLiteral("Reminder %1 references a missing goal.").arg(reminder.id));
        }
        if (reminder.planId.has_value() && !planIds.contains(*reminder.planId)) {
            return Result<BackupSnapshot>::failure(QStringLiteral("Reminder %1 references a missing plan.").arg(reminder.id));
        }
        if (reminder.checklistItemId.has_value()) {
            if (!itemIds.contains(*reminder.checklistItemId)) {
                return Result<BackupSnapshot>::failure(QStringLiteral("Reminder %1 references a missing checklist item.").arg(reminder.id));
            }
            const QString checklistId = itemChecklists.value(*reminder.checklistItemId);
            if (checklistKinds.value(checklistId) != ChecklistKind::Action) {
                return Result<BackupSnapshot>::failure(QStringLiteral("Reminder %1 references an item in a template.").arg(reminder.id));
            }
        }
    }

    return Result<BackupSnapshot>::success(snapshot);
}

Status writeFileAtomically(const QString& path, const QByteArray& bytes)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return Status::failure(QStringLiteral("Could not open \"%1\" for writing: %2").arg(path, file.errorString()));
    }
    if (file.write(bytes) != bytes.size()) {
        const QString error = file.errorString();
        file.cancelWriting();
        return Status::failure(QStringLiteral("Could not write \"%1\": %2").arg(path, error));
    }
    if (!file.commit()) {
        return Status::failure(QStringLiteral("Could not save \"%1\": %2").arg(path, file.errorString()));
    }
    return Status::success();
}

} // namespace

BackupService::BackupService(Database& db, Clock& clock)
    : m_db(db)
    , m_clock(clock)
    , m_backups(db)
{
}

Result<BackupSnapshot> BackupService::loadSnapshot() const
{
    return m_backups.loadSnapshot();
}

Result<QByteArray> BackupService::encodeSnapshot(const BackupSnapshot& snapshot, const QDateTime& exportedAtUtc) const
{
    QJsonObject data;
    QJsonArray goals;
    for (const Goal& g : snapshot.goals) goals.append(encodeGoal(g));
    data.insert(QStringLiteral("goals"), goals);
    QJsonArray plans;
    for (const Plan& plan : snapshot.plans) plans.append(encodePlan(plan));
    data.insert(QStringLiteral("plans"), plans);
    QJsonArray checklists;
    for (const Checklist& c : snapshot.checklists) checklists.append(encodeChecklist(c));
    data.insert(QStringLiteral("checklists"), checklists);
    QJsonArray items;
    for (const ChecklistItem& item : snapshot.checklistItems) items.append(encodeChecklistItem(item));
    data.insert(QStringLiteral("checklist_items"), items);
    QJsonArray checklistTags;
    for (const ChecklistTag& tag : snapshot.checklistTags) {
        QJsonObject o;
        o.insert(QStringLiteral("checklist_id"), tag.checklistId);
        o.insert(QStringLiteral("tag"), tag.tag);
        checklistTags.append(o);
    }
    data.insert(QStringLiteral("checklist_tags"), checklistTags);
    QJsonArray notes;
    for (const Note& note : snapshot.notes) notes.append(encodeNote(note));
    data.insert(QStringLiteral("notes"), notes);
    QJsonArray noteTags;
    for (const NoteTag& tag : snapshot.noteTags) {
        QJsonObject o;
        o.insert(QStringLiteral("note_id"), tag.noteId);
        o.insert(QStringLiteral("tag"), tag.tag);
        noteTags.append(o);
    }
    data.insert(QStringLiteral("note_tags"), noteTags);
    QJsonArray progress;
    for (const ProgressEntry& entry : snapshot.progressEntries) progress.append(encodeProgress(entry));
    data.insert(QStringLiteral("progress_entries"), progress);
    QJsonArray reminders;
    for (const Reminder& reminder : snapshot.reminders) reminders.append(encodeReminder(reminder));
    data.insert(QStringLiteral("reminders"), reminders);

    QJsonObject root;
    root.insert(QStringLiteral("format"), QString::fromLatin1(kFormatName));
    root.insert(QStringLiteral("version"), kFormatVersion);
    root.insert(QStringLiteral("exported_at_utc"), mappers::toIsoUtc(exportedAtUtc));
    root.insert(QStringLiteral("app_version"), QString::fromLatin1(kAppVersion));
    root.insert(QStringLiteral("data"), data);

    const QJsonDocument document(root);
    return Result<QByteArray>::success(document.toJson(QJsonDocument::Indented));
}

Status BackupService::exportToFile(const QString& filePath) const
{
    if (filePath.trimmed().isEmpty()) {
        return Status::failure(QStringLiteral("Choose a file to export to."));
    }
    const Result<BackupSnapshot> snapshot = loadSnapshot();
    if (!snapshot.ok()) return Status::failure(snapshot.error);
    const Result<QByteArray> bytes = encodeSnapshot(snapshot.value, m_clock.nowUtc());
    if (!bytes.ok()) return Status::failure(bytes.error);
    return writeFileAtomically(filePath, bytes.value);
}

Status BackupService::importFromFile(const QString& filePath, const QString& backupDirectory, ImportSummary* summary)
{
    QFileInfo info(filePath);
    if (!info.exists() || !info.isFile()) {
        return Status::failure(QStringLiteral("The selected backup file does not exist."));
    }
    if (info.size() > kMaxImportFileBytes) {
        return Status::failure(QStringLiteral("That backup file is too large to import (limit 50 MB)."));
    }
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return Status::failure(QStringLiteral("Could not read \"%1\": %2").arg(filePath, file.errorString()));
    }
    const QByteArray bytes = file.readAll();
    file.close();

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        return Status::failure(QStringLiteral("The backup file is not valid JSON (offset %1): %2").arg(parseError.offset).arg(parseError.errorString()));
    }
    if (!document.isObject()) {
        return Status::failure(QStringLiteral("The backup file must contain a JSON object."));
    }
    const Result<BackupSnapshot> parsed = parseSnapshot(document.object());
    if (!parsed.ok()) {
        return Status::failure(parsed.error);
    }

    // Automatic pre-import backup of current data.
    const Result<BackupSnapshot> current = loadSnapshot();
    if (!current.ok()) {
        return Status::failure(QStringLiteral("Could not read current data before import: ") + current.error);
    }
    const Result<QByteArray> currentBytes = encodeSnapshot(current.value, m_clock.nowUtc());
    if (!currentBytes.ok()) {
        return Status::failure(currentBytes.error);
    }
    if (!QDir().mkpath(backupDirectory)) {
        return Status::failure(QStringLiteral("Could not create the backup directory \"%1\".").arg(backupDirectory));
    }
    const QString stamp = m_clock.nowUtc().toUTC().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    QString backupPath = QDir(backupDirectory).filePath(QStringLiteral("pre-import-%1.json").arg(stamp));
    int suffix = 1;
    while (QFileInfo::exists(backupPath)) {
        backupPath = QDir(backupDirectory).filePath(QStringLiteral("pre-import-%1-%2.json").arg(stamp).arg(suffix++));
    }
    if (const Status backupStatus = writeFileAtomically(backupPath, currentBytes.value); !backupStatus.ok()) {
        return Status::failure(QStringLiteral("Could not save the safety backup; import was cancelled. ") + backupStatus.error);
    }

    if (const Status replaced = m_backups.replaceAll(parsed.value); !replaced.ok()) {
        return Status::failure(replaced.error);
    }

    if (summary) {
        summary->goals = static_cast<int>(parsed.value.goals.size());
        summary->plans = static_cast<int>(parsed.value.plans.size());
        summary->checklists = static_cast<int>(parsed.value.checklists.size());
        summary->checklistItems = static_cast<int>(parsed.value.checklistItems.size());
        summary->notes = static_cast<int>(parsed.value.notes.size());
        summary->progressEntries = static_cast<int>(parsed.value.progressEntries.size());
        summary->reminders = static_cast<int>(parsed.value.reminders.size());
        summary->preImportBackupPath = backupPath;
    }
    return Status::success();
}

} // namespace ork
