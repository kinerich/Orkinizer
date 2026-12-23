#include "data/goal_repository.h"

#include "data/mappers.h"
#include "data/sql_helpers.h"

#include <QSqlQuery>

namespace ork {

GoalRepository::GoalRepository(Database& db)
    : m_db(db)
{
}

Result<QList<Goal>> GoalRepository::list() const
{
    QSqlQuery query(m_db.handle());
    if (!query.prepare(QStringLiteral(
            "SELECT id, title, description, status, target_date, created_at, updated_at "
            "FROM goals "
            "ORDER BY CASE status WHEN 'active' THEN 0 WHEN 'paused' THEN 1 WHEN 'achieved' THEN 2 ELSE 3 END, "
            "updated_at DESC, id ASC"))) {
        return Result<QList<Goal>>::failure(sqlh::errorText(QStringLiteral("Could not prepare the goals query"), query.lastError()));
    }
    if (!query.exec()) {
        return Result<QList<Goal>>::failure(sqlh::errorText(QStringLiteral("Could not load goals"), query.lastError()));
    }
    QList<Goal> goals;
    while (query.next()) {
        goals.append(mappers::readGoal(query));
    }
    return Result<QList<Goal>>::success(goals);
}

Result<std::optional<Goal>> GoalRepository::findById(const Id& id) const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "SELECT id, title, description, status, target_date, created_at, updated_at FROM goals WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return Result<std::optional<Goal>>::failure(sqlh::errorText(QStringLiteral("Could not load the goal"), query.lastError()));
    }
    if (!query.next()) {
        return Result<std::optional<Goal>>::success(std::nullopt);
    }
    return Result<std::optional<Goal>>::success(mappers::readGoal(query));
}

Status GoalRepository::insert(const Goal& goal)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "INSERT INTO goals (id, title, description, status, target_date, created_at, updated_at) "
        "VALUES (:id, :title, :description, :status, :target_date, :created_at, :updated_at)"));
    query.bindValue(QStringLiteral(":id"), goal.id);
    query.bindValue(QStringLiteral(":title"), goal.title);
    query.bindValue(QStringLiteral(":description"), sqlh::text(goal.description));
    query.bindValue(QStringLiteral(":status"), goalStatusKey(goal.status));
    query.bindValue(QStringLiteral(":target_date"),
                    goal.targetDate.has_value() ? QVariant(mappers::toIsoDate(*goal.targetDate)) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":created_at"), mappers::toIsoUtc(goal.createdAt));
    query.bindValue(QStringLiteral(":updated_at"), mappers::toIsoUtc(goal.updatedAt));
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not create the goal"), query.lastError()));
    }
    return Status::success();
}

Status GoalRepository::update(const Goal& goal)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "UPDATE goals SET title = :title, description = :description, status = :status, "
        "target_date = :target_date, updated_at = :updated_at WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), goal.id);
    query.bindValue(QStringLiteral(":title"), goal.title);
    query.bindValue(QStringLiteral(":description"), sqlh::text(goal.description));
    query.bindValue(QStringLiteral(":status"), goalStatusKey(goal.status));
    query.bindValue(QStringLiteral(":target_date"),
                    goal.targetDate.has_value() ? QVariant(mappers::toIsoDate(*goal.targetDate)) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":updated_at"), mappers::toIsoUtc(goal.updatedAt));
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not update the goal"), query.lastError()));
    }
    if (query.numRowsAffected() == 0) {
        return Status::failure(QStringLiteral("That goal no longer exists."));
    }
    return Status::success();
}

Status GoalRepository::remove(const Id& id)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("DELETE FROM goals WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not delete the goal"), query.lastError()));
    }
    if (query.numRowsAffected() == 0) {
        return Status::failure(QStringLiteral("That goal no longer exists."));
    }
    return Status::success();
}

Result<GoalSummary> GoalRepository::summary(const Id& goalId) const
{
    GoalSummary summary;
    QSqlDatabase db = m_db.handle();

    {
        QSqlQuery query(db);
        query.prepare(QStringLiteral(
            "SELECT COUNT(*), COALESCE(SUM(CASE WHEN status = 'done' THEN 1 ELSE 0 END), 0) "
            "FROM plans WHERE goal_id = :goal AND status != 'cancelled'"));
        query.bindValue(QStringLiteral(":goal"), goalId);
        if (!query.exec() || !query.next()) {
            return Result<GoalSummary>::failure(sqlh::errorText(QStringLiteral("Could not summarize plans"), query.lastError()));
        }
        summary.plansTotal = query.value(0).toInt();
        summary.plansDone = query.value(1).toInt();
    }
    {
        QSqlQuery query(db);
        query.prepare(QStringLiteral(
            "SELECT COUNT(*), COALESCE(SUM(CASE WHEN ci.is_done = 1 THEN 1 ELSE 0 END), 0) "
            "FROM checklist_items ci JOIN checklists c ON c.id = ci.checklist_id "
            "WHERE c.kind = 'action' AND (c.goal_id = :goal OR c.plan_id IN (SELECT id FROM plans WHERE goal_id = :goal))"));
        query.bindValue(QStringLiteral(":goal"), goalId);
        if (!query.exec() || !query.next()) {
            return Result<GoalSummary>::failure(sqlh::errorText(QStringLiteral("Could not summarize checklist items"), query.lastError()));
        }
        summary.checklistItemsTotal = query.value(0).toInt();
        summary.checklistItemsDone = query.value(1).toInt();
    }
    {
        QSqlQuery query(db);
        query.prepare(QStringLiteral("SELECT COUNT(*) FROM progress_entries WHERE goal_id = :goal"));
        query.bindValue(QStringLiteral(":goal"), goalId);
        if (!query.exec() || !query.next()) {
            return Result<GoalSummary>::failure(sqlh::errorText(QStringLiteral("Could not count progress updates"), query.lastError()));
        }
        summary.progressCount = query.value(0).toInt();
    }
    {
        QSqlQuery query(db);
        query.prepare(QStringLiteral(
            "SELECT entry_date, summary FROM progress_entries WHERE goal_id = :goal "
            "ORDER BY entry_date DESC, created_at DESC LIMIT 1"));
        query.bindValue(QStringLiteral(":goal"), goalId);
        if (!query.exec()) {
            return Result<GoalSummary>::failure(sqlh::errorText(QStringLiteral("Could not load the latest progress update"), query.lastError()));
        }
        if (query.next()) {
            const QDate date = mappers::fromIsoDate(query.value(0).toString());
            if (date.isValid()) {
                summary.latestProgressDate = date;
            }
            summary.latestSummary = query.value(1).toString();
        }
    }
    return Result<GoalSummary>::success(summary);
}

Result<QList<ProgressEntry>> GoalRepository::listProgress(const Id& goalId) const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "SELECT id, goal_id, entry_date, summary, improved, achieved, next_step, created_at, updated_at "
        "FROM progress_entries WHERE goal_id = :goal ORDER BY entry_date DESC, created_at DESC, id ASC"));
    query.bindValue(QStringLiteral(":goal"), goalId);
    if (!query.exec()) {
        return Result<QList<ProgressEntry>>::failure(sqlh::errorText(QStringLiteral("Could not load progress updates"), query.lastError()));
    }
    QList<ProgressEntry> entries;
    while (query.next()) {
        entries.append(mappers::readProgressEntry(query));
    }
    return Result<QList<ProgressEntry>>::success(entries);
}

Status GoalRepository::insertProgress(const ProgressEntry& entry)
{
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
        return Status::failure(sqlh::errorText(QStringLiteral("Could not save the progress update"), query.lastError()));
    }
    return Status::success();
}

Status GoalRepository::removeProgress(const Id& entryId)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("DELETE FROM progress_entries WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), entryId);
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not delete the progress update"), query.lastError()));
    }
    if (query.numRowsAffected() == 0) {
        return Status::failure(QStringLiteral("That progress update no longer exists."));
    }
    return Status::success();
}

} // namespace ork
