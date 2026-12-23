#pragma once

#include "data/database.h"
#include "data/goal_repository.h"
#include "data/plan_repository.h"
#include "domain/inputs.h"
#include "domain/models.h"
#include "domain/result.h"
#include "platform/clock.h"

#include <optional>

namespace ork {

class PlanService {
public:
    PlanService(Database& db, Clock& clock);

    Result<QList<Plan>> list() const;
    Result<QList<Plan>> listByGoal(const Id& goalId) const;
    Result<std::optional<Plan>> find(const Id& id) const;
    Result<Id> create(const PlanInput& input);
    Status update(const Id& id, const PlanInput& input);
    Status setStatus(const Id& id, PlanStatus status);
    Status remove(const Id& id);

private:
    Status validateGoalLink(const std::optional<Id>& goalId) const;
    Database& m_db;
    Clock& m_clock;
    PlanRepository m_plans;
    GoalRepository m_goals;
};

} // namespace ork
