#pragma once

#include "data/database.h"
#include "domain/models.h"
#include "domain/result.h"

#include <QList>

#include <optional>

namespace ork {

class PlanRepository {
public:
    explicit PlanRepository(Database& db);

    Result<QList<Plan>> list() const;
    Result<QList<Plan>> listByGoal(const Id& goalId) const;
    Result<std::optional<Plan>> findById(const Id& id) const;
    Status insert(const Plan& plan);
    Status update(const Plan& plan);
    Status remove(const Id& id);

private:
    Database& m_db;
};

} // namespace ork
