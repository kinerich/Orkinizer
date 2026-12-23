#include "data/reminder_repository.h"

#include "data/mappers.h"
#include "data/sql_helpers.h"

#include <QSqlQuery>

namespace ork {

namespace {

const QString kColumns = QStringLiteral(
    "id, title, notes, anchor_local, timezone, recurrence, next_fire_at_utc, status, "
    "goal_id, plan_id, checklist_item_id, last_notified_at_utc, created_at, updated_at");

} // namespace

ReminderRepository::ReminderRepository(Database& db)
    : m_db(db)
{
}

Result<QList<Reminder>> ReminderRepository::list() const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "SELECT %1 FROM reminders "
        "ORDER BY CASE status WHEN 'fired' THEN 0 WHEN 'scheduled' THEN 1 ELSE 2 END, "
        "next_fire_at_utc ASC, created_at DESC, id ASC").arg(kColumns));
    if (!query.exec()) {
        return Result<QList<Reminder>>::failure(sqlh::errorText(QStringLiteral("Could not load reminders"), query.lastError()));
    }
    QList<Reminder> reminders;
    while (query.next()) {
        reminders.append(mappers::readReminder(query));
    }
    return Result<QList<Reminder>>::success(reminders);
}

Result<std::optional<Reminder>> ReminderRepository::findById(const Id& id) const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("SELECT %1 FROM reminders WHERE id = :id").arg(kColumns));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return Result<std::optional<Reminder>>::failure(sqlh::errorText(QStringLiteral("Could not load the reminder"), query.lastError()));
    }
    if (!query.next()) {
        return Result<std::optional<Reminder>>::success(std::nullopt);
    }
    return Result<std::optional<Reminder>>::success(mappers::readReminder(query));
}

Result<QList<Reminder>> ReminderRepository::listScheduledDue(const QDateTime& nowUtc) const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "SELECT %1 FROM reminders WHERE status = 'scheduled' AND next_fire_at_utc <= :now "
        "ORDER BY next_fire_at_utc ASC, id ASC").arg(kColumns));
    query.bindValue(QStringLiteral(":now"), mappers::toIsoUtc(nowUtc));
    if (!query.exec()) {
        return Result<QList<Reminder>>::failure(sqlh::errorText(QStringLiteral("Could not load due reminders"), query.lastError()));
    }
    QList<Reminder> reminders;
    while (query.next()) {
        reminders.append(mappers::readReminder(query));
    }
    return Result<QList<Reminder>>::success(reminders);
}

Status ReminderRepository::insert(const Reminder& reminder)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "INSERT INTO reminders (id, title, notes, anchor_local, timezone, recurrence, next_fire_at_utc, status, "
        "goal_id, plan_id, checklist_item_id, last_notified_at_utc, created_at, updated_at) "
        "VALUES (:id, :title, :notes, :anchor_local, :timezone, :recurrence, :next_fire_at_utc, :status, "
        ":goal_id, :plan_id, :checklist_item_id, :last_notified_at_utc, :created_at, :updated_at)"));
    query.bindValue(QStringLiteral(":id"), reminder.id);
    query.bindValue(QStringLiteral(":title"), reminder.title);
    query.bindValue(QStringLiteral(":notes"), sqlh::text(reminder.notes));
    query.bindValue(QStringLiteral(":anchor_local"), mappers::anchorLocalToDb(reminder.anchorDate, reminder.anchorTime));
    query.bindValue(QStringLiteral(":timezone"), QString::fromUtf8(reminder.timezoneId));
    query.bindValue(QStringLiteral(":recurrence"), recurrenceKey(reminder.recurrence));
    query.bindValue(QStringLiteral(":next_fire_at_utc"), mappers::toIsoUtc(reminder.nextFireAtUtc));
    query.bindValue(QStringLiteral(":status"), reminderStatusKey(reminder.status));
    query.bindValue(QStringLiteral(":goal_id"),
                    reminder.goalId.has_value() ? QVariant(*reminder.goalId) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":plan_id"),
                    reminder.planId.has_value() ? QVariant(*reminder.planId) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":checklist_item_id"),
                    reminder.checklistItemId.has_value() ? QVariant(*reminder.checklistItemId) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":last_notified_at_utc"),
                    reminder.lastNotifiedAtUtc.has_value() ? QVariant(mappers::toIsoUtc(*reminder.lastNotifiedAtUtc)) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":created_at"), mappers::toIsoUtc(reminder.createdAt));
    query.bindValue(QStringLiteral(":updated_at"), mappers::toIsoUtc(reminder.updatedAt));
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not create the reminder"), query.lastError()));
    }
    return Status::success();
}

Status ReminderRepository::update(const Reminder& reminder)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "UPDATE reminders SET title = :title, notes = :notes, anchor_local = :anchor_local, timezone = :timezone, "
        "recurrence = :recurrence, next_fire_at_utc = :next_fire_at_utc, status = :status, goal_id = :goal_id, "
        "plan_id = :plan_id, checklist_item_id = :checklist_item_id, last_notified_at_utc = :last_notified_at_utc, "
        "updated_at = :updated_at WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), reminder.id);
    query.bindValue(QStringLiteral(":title"), reminder.title);
    query.bindValue(QStringLiteral(":notes"), sqlh::text(reminder.notes));
    query.bindValue(QStringLiteral(":anchor_local"), mappers::anchorLocalToDb(reminder.anchorDate, reminder.anchorTime));
    query.bindValue(QStringLiteral(":timezone"), QString::fromUtf8(reminder.timezoneId));
    query.bindValue(QStringLiteral(":recurrence"), recurrenceKey(reminder.recurrence));
    query.bindValue(QStringLiteral(":next_fire_at_utc"), mappers::toIsoUtc(reminder.nextFireAtUtc));
    query.bindValue(QStringLiteral(":status"), reminderStatusKey(reminder.status));
    query.bindValue(QStringLiteral(":goal_id"),
                    reminder.goalId.has_value() ? QVariant(*reminder.goalId) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":plan_id"),
                    reminder.planId.has_value() ? QVariant(*reminder.planId) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":checklist_item_id"),
                    reminder.checklistItemId.has_value() ? QVariant(*reminder.checklistItemId) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":last_notified_at_utc"),
                    reminder.lastNotifiedAtUtc.has_value() ? QVariant(mappers::toIsoUtc(*reminder.lastNotifiedAtUtc)) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":updated_at"), mappers::toIsoUtc(reminder.updatedAt));
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not update the reminder"), query.lastError()));
    }
    if (query.numRowsAffected() == 0) {
        return Status::failure(QStringLiteral("That reminder no longer exists."));
    }
    return Status::success();
}

Status ReminderRepository::remove(const Id& id)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("DELETE FROM reminders WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not delete the reminder"), query.lastError()));
    }
    if (query.numRowsAffected() == 0) {
        return Status::failure(QStringLiteral("That reminder no longer exists."));
    }
    return Status::success();
}

Status ReminderRepository::markFired(const Id& id, const QDateTime& firedAtUtc)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "UPDATE reminders SET status = 'fired', last_notified_at_utc = :now, updated_at = :now "
        "WHERE id = :id AND status = 'scheduled'"));
    query.bindValue(QStringLiteral(":now"), mappers::toIsoUtc(firedAtUtc));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not mark the reminder as due"), query.lastError()));
    }
    if (query.numRowsAffected() == 0) {
        return Status::failure(QStringLiteral("The reminder was already processed."));
    }
    return Status::success();
}

} // namespace ork
