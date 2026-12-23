#pragma once

#include "data/database.h"
#include "domain/models.h"
#include "domain/result.h"

#include <QList>

#include <optional>

namespace ork {

class GoalRepository {
public:
    explicit GoalRepository(Database& db);

    Result<QList<Goal>> list() const;
    Result<std::optional<Goal>> findById(const Id& id) const;
    Status insert(const Goal& goal);
    Status update(const Goal& goal);
    Status remove(const Id& id);
    Result<GoalSummary> summary(const Id& goalId) const;
    Result<QList<ProgressEntry>> listProgress(const Id& goalId) const;
    Status insertProgress(const ProgressEntry& entry);
    Status removeProgress(const Id& entryId);

private:
    Database& m_db;
};

} // namespace ork
