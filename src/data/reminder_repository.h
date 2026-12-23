#pragma once

#include "data/database.h"
#include "domain/models.h"
#include "domain/result.h"

#include <QList>

#include <optional>

namespace ork {

class ReminderRepository {
public:
    explicit ReminderRepository(Database& db);

    Result<QList<Reminder>> list() const;
    Result<std::optional<Reminder>> findById(const Id& id) const;
    Result<QList<Reminder>> listScheduledDue(const QDateTime& nowUtc) const;
    Status insert(const Reminder& reminder);
    Status update(const Reminder& reminder);
    Status remove(const Id& id);
    Status markFired(const Id& id, const QDateTime& firedAtUtc);

private:
    Database& m_db;
};

} // namespace ork
