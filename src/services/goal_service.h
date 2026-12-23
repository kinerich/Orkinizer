#pragma once

#include "data/database.h"
#include "data/goal_repository.h"
#include "domain/inputs.h"
#include "domain/models.h"
#include "domain/result.h"
#include "platform/clock.h"

#include <optional>

namespace ork {

class GoalService {
public:
    GoalService(Database& db, Clock& clock);

    Result<QList<Goal>> list() const;
    Result<std::optional<Goal>> find(const Id& id) const;
    Result<Id> create(const GoalInput& input);
    Status update(const Id& id, const GoalInput& input);
    Status setStatus(const Id& id, GoalStatus status);
    Status remove(const Id& id);

    Result<GoalSummary> summary(const Id& goalId) const;
    Result<QList<ProgressEntry>> progressEntries(const Id& goalId) const;
    Result<Id> addProgress(const Id& goalId, const ProgressInput& input);
    Status removeProgress(const Id& entryId);

private:
    Database& m_db;
    Clock& m_clock;
    GoalRepository m_goals;
};

} // namespace ork
