#include "data/backup_repository.h"

#include "data/checklist_repository.h"
#include "data/goal_repository.h"
#include "data/mappers.h"
#include "data/note_repository.h"
#include "data/plan_repository.h"
#include "data/reminder_repository.h"
#include "data/sql_helpers.h"

#include <QSqlQuery>

namespace ork {

BackupRepository::BackupRepository(Database& db)
    : m_db(db)
{
}

Result<BackupSnapshot> BackupRepository::loadSnapshot() const
{
    BackupSnapshot snapshot;

    const GoalRepository goals(m_db);
    const PlanRepository plans(m_db);
    const ChecklistRepository checklists(m_db);
    const NoteRepository notes(m_db);
    const ReminderRepository reminders(m_db);

    const Result<QList<Goal>> goalList = goals.list();
    if (!goalList.ok()) return Result<BackupSnapshot>::failure(goalList.error);
    snapshot.goals = goalList.value;

    const Result<QList<Plan>> planList = plans.list();
    if (!planList.ok()) return Result<BackupSnapshot>::failure(planList.error);
    snapshot.plans = planList.value;

    const Result<QList<Checklist>> checklistList = checklists.listAll();
    if (!checklistList.ok()) return Result<BackupSnapshot>::failure(checklistList.error);
    snapshot.checklists = checklistList.value;
    for (Checklist& checklist : snapshot.checklists) {
        for (const QString& tag : checklist.tags) {
            snapshot.checklistTags.append({checklist.id, tag});
        }
        checklist.tags.clear();
    }

    const Result<QList<ChecklistItem>> itemList = checklists.listAllItems();
    if (!itemList.ok()) return Result<BackupSnapshot>::failure(itemList.error);
    snapshot.checklistItems = itemList.value;

    const Result<QList<Note>> noteList = notes.list();
    if (!noteList.ok()) return Result<BackupSnapshot>::failure(noteList.error);
    snapshot.notes = noteList.value;
    for (Note& note : snapshot.notes) {
        for (const QString& tag : note.tags) {
            snapshot.noteTags.append({note.id, tag});
        }
        note.tags.clear();
    }

    QSqlQuery progressQuery(m_db.handle());
    progressQuery.prepare(QStringLiteral(
        "SELECT id, goal_id, entry_date, summary, improved, achieved, next_step, created_at, updated_at "
        "FROM progress_entries ORDER BY goal_id ASC, entry_date ASC, created_at ASC, id ASC"));
    if (!progressQuery.exec()) {
        return Result<BackupSnapshot>::failure(sqlh::errorText(QStringLiteral("Could not load progress entries"), progressQuery.lastError()));
    }
    while (progressQuery.next()) {
        snapshot.progressEntries.append(mappers::readProgressEntry(progressQuery));
    }

    const Result<QList<Reminder>> reminderList = reminders.list();
    if (!reminderList.ok()) return Result<BackupSnapshot>::failure(reminderList.error);
    snapshot.reminders = reminderList.value;

    return Result<BackupSnapshot>::success(snapshot);
}

Status BackupRepository::replaceAll(const BackupSnapshot& snapshot)
{
    return m_db.transaction([&]() -> Status {
        const QStringList deletes = {
            QStringLiteral("DELETE FROM reminders"),
            QStringLiteral("DELETE FROM progress_entries"),
            QStringLiteral("DELETE FROM note_tags"),
            QStringLiteral("DELETE FROM notes"),
            QStringLiteral("DELETE FROM checklist_tags"),
            QStringLiteral("DELETE FROM checklist_items"),
            QStringLiteral("DELETE FROM checklists"),
            QStringLiteral("DELETE FROM plans"),
            QStringLiteral("DELETE FROM goals"),
        };
        for (const QString& sql : deletes) {
            QSqlQuery query(m_db.handle());
            if (!query.exec(sql)) {
                return Status::failure(sqlh::errorText(QStringLiteral("Could not clear existing data for restore"), query.lastError()));
            }
        }

        GoalRepository goals(m_db);
        PlanRepository plans(m_db);
        ChecklistRepository checklists(m_db);
        NoteRepository notes(m_db);
        ReminderRepository reminders(m_db);

        for (const Goal& goal : snapshot.goals) {
            if (const Status status = goals.insert(goal); !status.ok()) return status;
        }
        for (const Plan& plan : snapshot.plans) {
            if (const Status status = plans.insert(plan); !status.ok()) return status;
        }
        for (const Checklist& checklist : snapshot.checklists) {
            if (const Status status = checklists.insert(checklist); !status.ok()) return status;
        }
        for (const ChecklistItem& item : snapshot.checklistItems) {
            if (const Status status = checklists.insertItem(item); !status.ok()) return status;
        }
        for (const ChecklistTag& tag : snapshot.checklistTags) {
            QSqlQuery query(m_db.handle());
            query.prepare(QStringLiteral("INSERT INTO checklist_tags (checklist_id, tag) VALUES (:id, :tag)"));
            query.bindValue(QStringLiteral(":id"), tag.checklistId);
            query.bindValue(QStringLiteral(":tag"), sqlh::text(tag.tag));
            if (!query.exec()) {
                return Status::failure(sqlh::errorText(QStringLiteral("Could not restore checklist tags"), query.lastError()));
            }
        }
        for (const Note& note : snapshot.notes) {
            if (const Status status = notes.insert(note); !status.ok()) return status;
        }
        for (const NoteTag& tag : snapshot.noteTags) {
            QSqlQuery query(m_db.handle());
            query.prepare(QStringLiteral("INSERT INTO note_tags (note_id, tag) VALUES (:id, :tag)"));
            query.bindValue(QStringLiteral(":id"), tag.noteId);
            query.bindValue(QStringLiteral(":tag"), sqlh::text(tag.tag));
            if (!query.exec()) {
                return Status::failure(sqlh::errorText(QStringLiteral("Could not restore note tags"), query.lastError()));
            }
        }
        for (const ProgressEntry& entry : snapshot.progressEntries) {
            QSqlQuery query(m_db.handle());
            query.prepare(QStringLiteral(
                "INSERT INTO progress_entries (id, goal_id, entry_date, summary, improved, achieved, next_step, created_at, updated_at) "
                "VALUES (:id, :goal_id, :entry_date, :summary, :improved, :achieved, :next_step, :created_at, :updated_at)"));
            query.bindValue(QStringLiteral(":id"), entry.id);
            query.bindValue(QStringLiteral(":goal_id"), entry.goalId);
            query.bindValue(QStringLiteral(":entry_date"), mappers::toIsoDate(entry.entryDate));
            query.bindValue(QStringLiteral(":summary"), sqlh::text(entry.summary));
            query.bindValue(QStringLiteral(":improved"), sqlh::text(entry.improved));
            query.bindValue(QStringLiteral(":achieved"), sqlh::text(entry.achieved));
            query.bindValue(QStringLiteral(":next_step"), sqlh::text(entry.nextStep));
            query.bindValue(QStringLiteral(":created_at"), mappers::toIsoUtc(entry.createdAt));
            query.bindValue(QStringLiteral(":updated_at"), mappers::toIsoUtc(entry.updatedAt));
            if (!query.exec()) {
                return Status::failure(sqlh::errorText(QStringLiteral("Could not restore progress entries"), query.lastError()));
            }
        }
        for (const Reminder& reminder : snapshot.reminders) {
            if (const Status status = reminders.insert(reminder); !status.ok()) return status;
        }
        return Status::success();
    });
}

} // namespace ork
