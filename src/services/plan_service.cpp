#include "services/plan_service.h"

#include "domain/validation.h"

namespace ork {

namespace {

PlanInput cleaned(PlanInput input)
{
    input.title = input.title.trimmed();
    input.details = input.details.trimmed();
    if (input.plannedForUtc.has_value() && input.plannedForUtc->isValid()) {
        input.plannedForUtc = input.plannedForUtc->toUTC();
    }
    return input;
}

} // namespace

PlanService::PlanService(Database& db, Clock& clock)
    : m_db(db)
    , m_clock(clock)
    , m_plans(db)
    , m_goals(db)
{
}

Result<QList<Plan>> PlanService::list() const
{
    return m_plans.list();
}

Result<QList<Plan>> PlanService::listByGoal(const Id& goalId) const
{
    return m_plans.listByGoal(goalId);
}

Result<std::optional<Plan>> PlanService::find(const Id& id) const
{
    return m_plans.findById(id);
}

Status PlanService::validateGoalLink(const std::optional<Id>& goalId) const
{
    if (!goalId.has_value()) {
        return Status::success();
    }
    const Result<std::optional<Goal>> goal = m_goals.findById(*goalId);
    if (!goal.ok()) {
        return Status::failure(goal.error);
    }
    if (!goal.value.has_value()) {
        return Status::failure(QStringLiteral("The selected goal no longer exists."));
    }
    return Status::success();
}

Result<Id> PlanService::create(const PlanInput& rawInput)
{
    const PlanInput input = cleaned(rawInput);
    if (const QString error = validation::validatePlanInput(input); !error.isEmpty()) {
        return Result<Id>::failure(error);
    }
    if (const Status link = validateGoalLink(input.goalId); !link.ok()) {
        return Result<Id>::failure(link.error);
    }
    const QDateTime now = m_clock.nowUtc();
    Plan plan;
    plan.id = newId();
    plan.goalId = input.goalId;
    plan.title = input.title;
    plan.details = input.details;
    plan.plannedForUtc = input.plannedForUtc;
    plan.status = input.status;
    plan.createdAt = now;
    plan.updatedAt = now;
    if (const Status status = m_plans.insert(plan); !status.ok()) {
        return Result<Id>::failure(status.error);
    }
    return Result<Id>::success(plan.id);
}

Status PlanService::update(const Id& id, const PlanInput& rawInput)
{
    const PlanInput input = cleaned(rawInput);
    if (const QString error = validation::validatePlanInput(input); !error.isEmpty()) {
        return Status::failure(error);
    }
    if (const Status link = validateGoalLink(input.goalId); !link.ok()) {
        return link;
    }
    const Result<std::optional<Plan>> existing = m_plans.findById(id);
    if (!existing.ok()) {
        return Status::failure(existing.error);
    }
    if (!existing.value.has_value()) {
        return Status::failure(QStringLiteral("That plan no longer exists."));
    }
    Plan plan = *existing.value;
    plan.goalId = input.goalId;
    plan.title = input.title;
    plan.details = input.details;
    plan.plannedForUtc = input.plannedForUtc;
    plan.status = input.status;
    plan.updatedAt = m_clock.nowUtc();
    return m_plans.update(plan);
}

Status PlanService::setStatus(const Id& id, PlanStatus status)
{
    const Result<std::optional<Plan>> existing = m_plans.findById(id);
    if (!existing.ok()) {
        return Status::failure(existing.error);
    }
    if (!existing.value.has_value()) {
        return Status::failure(QStringLiteral("That plan no longer exists."));
    }
    Plan plan = *existing.value;
    plan.status = status;
    plan.updatedAt = m_clock.nowUtc();
    return m_plans.update(plan);
}

Status PlanService::remove(const Id& id)
{
    return m_plans.remove(id);
}

} // namespace ork
