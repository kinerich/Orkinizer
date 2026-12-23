#include "services/goal_service.h"

#include "domain/validation.h"

namespace ork {

namespace {

GoalInput cleaned(GoalInput input)
{
    input.title = input.title.trimmed();
    input.description = input.description.trimmed();
    return input;
}

} // namespace

GoalService::GoalService(Database& db, Clock& clock)
    : m_db(db)
    , m_clock(clock)
    , m_goals(db)
{
}

Result<QList<Goal>> GoalService::list() const
{
    return m_goals.list();
}

Result<std::optional<Goal>> GoalService::find(const Id& id) const
{
    return m_goals.findById(id);
}

Result<Id> GoalService::create(const GoalInput& rawInput)
{
    const GoalInput input = cleaned(rawInput);
    const QString error = validation::validateGoalInput(input);
    if (!error.isEmpty()) {
        return Result<Id>::failure(error);
    }
    const QDateTime now = m_clock.nowUtc();
    Goal goal;
    goal.id = newId();
    goal.title = input.title;
    goal.description = input.description;
    goal.status = input.status;
    goal.targetDate = input.targetDate;
    goal.createdAt = now;
    goal.updatedAt = now;
    if (const Status status = m_goals.insert(goal); !status.ok()) {
        return Result<Id>::failure(status.error);
    }
    return Result<Id>::success(goal.id);
}

Status GoalService::update(const Id& id, const GoalInput& rawInput)
{
    const GoalInput input = cleaned(rawInput);
    const QString error = validation::validateGoalInput(input);
    if (!error.isEmpty()) {
        return Status::failure(error);
    }
    const Result<std::optional<Goal>> existing = m_goals.findById(id);
    if (!existing.ok()) {
        return Status::failure(existing.error);
    }
    if (!existing.value.has_value()) {
        return Status::failure(QStringLiteral("That goal no longer exists."));
    }
    Goal goal = *existing.value;
    goal.title = input.title;
    goal.description = input.description;
    goal.status = input.status;
    goal.targetDate = input.targetDate;
    goal.updatedAt = m_clock.nowUtc();
    return m_goals.update(goal);
}

Status GoalService::setStatus(const Id& id, GoalStatus status)
{
    const Result<std::optional<Goal>> existing = m_goals.findById(id);
    if (!existing.ok()) {
        return Status::failure(existing.error);
    }
    if (!existing.value.has_value()) {
        return Status::failure(QStringLiteral("That goal no longer exists."));
    }
    Goal goal = *existing.value;
    goal.status = status;
    goal.updatedAt = m_clock.nowUtc();
    return m_goals.update(goal);
}

Status GoalService::remove(const Id& id)
{
    return m_goals.remove(id);
}

Result<GoalSummary> GoalService::summary(const Id& goalId) const
{
    return m_goals.summary(goalId);
}

Result<QList<ProgressEntry>> GoalService::progressEntries(const Id& goalId) const
{
    return m_goals.listProgress(goalId);
}

Result<Id> GoalService::addProgress(const Id& goalId, const ProgressInput& rawInput)
{
    ProgressInput input = rawInput;
    input.summary = input.summary.trimmed();
    input.improved = input.improved.trimmed();
    input.achieved = input.achieved.trimmed();
    input.nextStep = input.nextStep.trimmed();
    const QString error = validation::validateProgressInput(input);
    if (!error.isEmpty()) {
        return Result<Id>::failure(error);
    }
    const Result<std::optional<Goal>> goal = m_goals.findById(goalId);
    if (!goal.ok()) {
        return Result<Id>::failure(goal.error);
    }
    if (!goal.value.has_value()) {
        return Result<Id>::failure(QStringLiteral("That goal no longer exists."));
    }
    const QDateTime now = m_clock.nowUtc();
    ProgressEntry entry;
    entry.id = newId();
    entry.goalId = goalId;
    entry.entryDate = input.entryDate;
    entry.summary = input.summary;
    entry.improved = input.improved;
    entry.achieved = input.achieved;
    entry.nextStep = input.nextStep;
    entry.createdAt = now;
    entry.updatedAt = now;
    if (const Status status = m_goals.insertProgress(entry); !status.ok()) {
        return Result<Id>::failure(status.error);
    }
    return Result<Id>::success(entry.id);
}

Status GoalService::removeProgress(const Id& entryId)
{
    return m_goals.removeProgress(entryId);
}

} // namespace ork
