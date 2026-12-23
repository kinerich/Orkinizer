#include "data/plan_repository.h"

#include "data/mappers.h"
#include "data/sql_helpers.h"

#include <QSqlQuery>

namespace ork {

namespace {

const QString kColumns = QStringLiteral(
    "id, goal_id, title, details, planned_for_utc, status, created_at, updated_at");

} // namespace

PlanRepository::PlanRepository(Database& db)
    : m_db(db)
{
}

Result<QList<Plan>> PlanRepository::list() const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "SELECT %1 FROM plans "
        "ORDER BY (planned_for_utc IS NULL) ASC, planned_for_utc ASC, created_at DESC, id ASC").arg(kColumns));
    if (!query.exec()) {
        return Result<QList<Plan>>::failure(sqlh::errorText(QStringLiteral("Could not load plans"), query.lastError()));
    }
    QList<Plan> plans;
    while (query.next()) {
        plans.append(mappers::readPlan(query));
    }
    return Result<QList<Plan>>::success(plans);
}

Result<QList<Plan>> PlanRepository::listByGoal(const Id& goalId) const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "SELECT %1 FROM plans WHERE goal_id = :goal "
        "ORDER BY (planned_for_utc IS NULL) ASC, planned_for_utc ASC, created_at DESC, id ASC").arg(kColumns));
    query.bindValue(QStringLiteral(":goal"), goalId);
    if (!query.exec()) {
        return Result<QList<Plan>>::failure(sqlh::errorText(QStringLiteral("Could not load the goal's plans"), query.lastError()));
    }
    QList<Plan> plans;
    while (query.next()) {
        plans.append(mappers::readPlan(query));
    }
    return Result<QList<Plan>>::success(plans);
}

Result<std::optional<Plan>> PlanRepository::findById(const Id& id) const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("SELECT %1 FROM plans WHERE id = :id").arg(kColumns));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return Result<std::optional<Plan>>::failure(sqlh::errorText(QStringLiteral("Could not load the plan"), query.lastError()));
    }
    if (!query.next()) {
        return Result<std::optional<Plan>>::success(std::nullopt);
    }
    return Result<std::optional<Plan>>::success(mappers::readPlan(query));
}

Status PlanRepository::insert(const Plan& plan)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "INSERT INTO plans (id, goal_id, title, details, planned_for_utc, status, created_at, updated_at) "
        "VALUES (:id, :goal_id, :title, :details, :planned_for_utc, :status, :created_at, :updated_at)"));
    query.bindValue(QStringLiteral(":id"), plan.id);
    query.bindValue(QStringLiteral(":goal_id"),
                    plan.goalId.has_value() ? QVariant(*plan.goalId) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":title"), plan.title);
    query.bindValue(QStringLiteral(":details"), sqlh::text(plan.details));
    query.bindValue(QStringLiteral(":planned_for_utc"), mappers::optionalUtcToDb(plan.plannedForUtc));
    query.bindValue(QStringLiteral(":status"), planStatusKey(plan.status));
    query.bindValue(QStringLiteral(":created_at"), mappers::toIsoUtc(plan.createdAt));
    query.bindValue(QStringLiteral(":updated_at"), mappers::toIsoUtc(plan.updatedAt));
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not create the plan"), query.lastError()));
    }
    return Status::success();
}

Status PlanRepository::update(const Plan& plan)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "UPDATE plans SET goal_id = :goal_id, title = :title, details = :details, "
        "planned_for_utc = :planned_for_utc, status = :status, updated_at = :updated_at WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), plan.id);
    query.bindValue(QStringLiteral(":goal_id"),
                    plan.goalId.has_value() ? QVariant(*plan.goalId) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":title"), plan.title);
    query.bindValue(QStringLiteral(":details"), sqlh::text(plan.details));
    query.bindValue(QStringLiteral(":planned_for_utc"), mappers::optionalUtcToDb(plan.plannedForUtc));
    query.bindValue(QStringLiteral(":status"), planStatusKey(plan.status));
    query.bindValue(QStringLiteral(":updated_at"), mappers::toIsoUtc(plan.updatedAt));
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not update the plan"), query.lastError()));
    }
    if (query.numRowsAffected() == 0) {
        return Status::failure(QStringLiteral("That plan no longer exists."));
    }
    return Status::success();
}

Status PlanRepository::remove(const Id& id)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("DELETE FROM plans WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not delete the plan"), query.lastError()));
    }
    if (query.numRowsAffected() == 0) {
        return Status::failure(QStringLiteral("That plan no longer exists."));
    }
    return Status::success();
}

} // namespace ork
