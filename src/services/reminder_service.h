#pragma once

#include "data/checklist_repository.h"
#include "data/database.h"
#include "data/goal_repository.h"
#include "data/plan_repository.h"
#include "data/reminder_repository.h"
#include "domain/inputs.h"
#include "domain/models.h"
#include "domain/result.h"
#include "platform/clock.h"

#include <optional>

namespace ork {

class ReminderService {
public:
    ReminderService(Database& db, Clock& clock);

    Result<QList<Reminder>> list() const;
    Result<std::optional<Reminder>> find(const Id& id) const;
    Result<QList<Reminder>> listDue() const;
    Result<Id> create(const ReminderInput& input);
    Status update(const Id& id, const ReminderDetailsInput& details,
                  const std::optional<ReminderScheduleInput>& newSchedule);
    Status snooze(const Id& id, const QDateTime& untilUtc);
    Status complete(const Id& id);
    Status dismiss(const Id& id);
    Status remove(const Id& id);
    Result<QList<Reminder>> fireDue();

private:
    Status validateLinks(const ReminderDetailsInput& details) const;
    Result<QDateTime> computeFirstFire(const ReminderScheduleInput& schedule, const QDateTime& nowUtc,
                                       bool requireStrictlyFuture) const;
    Status archiveOrAdvance(Reminder& reminder, ReminderStatus archiveStatus, const QDateTime& nowUtc);

    Database& m_db;
    Clock& m_clock;
    ReminderRepository m_reminders;
    GoalRepository m_goals;
    PlanRepository m_plans;
    ChecklistRepository m_checklists;
};

} // namespace ork
