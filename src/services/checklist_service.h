#pragma once

#include "data/checklist_repository.h"
#include "data/database.h"
#include "data/goal_repository.h"
#include "data/plan_repository.h"
#include "domain/inputs.h"
#include "domain/models.h"
#include "domain/result.h"
#include "platform/clock.h"

#include <optional>

namespace ork {

class ChecklistService {
public:
    ChecklistService(Database& db, Clock& clock);

    Result<QList<Checklist>> listAllChecklists() const;
    Result<QList<Checklist>> listTemplates() const;
    Result<QList<Checklist>> listForGoal(const Id& goalId) const;
    Result<QList<Checklist>> listForPlan(const Id& planId) const;
    Result<std::optional<Checklist>> findChecklist(const Id& id) const;

    Result<Id> createActionForGoal(const Id& goalId, const ChecklistInput& input);
    Result<Id> createActionForPlan(const Id& planId, const ChecklistInput& input);
    Status updateAction(const Id& id, const ChecklistInput& input);
    Result<Id> createTemplate(const ChecklistInput& input, const QStringList& itemTexts);
    Status updateTemplate(const Id& id, const ChecklistInput& input, const QStringList& itemTexts);
    Result<Id> duplicateTemplate(const Id& templateId);
    Status removeChecklist(const Id& id);

    Result<Id> copyTemplateToGoal(const Id& templateId, const Id& goalId);
    Result<Id> copyTemplateToPlan(const Id& templateId, const Id& planId);

    Result<QList<ChecklistItem>> items(const Id& checklistId) const;
    Result<Id> addItem(const Id& checklistId, const QString& text);
    Status updateItemText(const Id& itemId, const QString& text);
    Status setItemDone(const Id& itemId, bool done);
    Status removeItem(const Id& itemId);
    Status moveItem(const Id& itemId, int delta);

private:
    Status validateItemTexts(const QStringList& itemTexts) const;
    Result<Id> copyTemplateInternal(const Id& templateId, const std::optional<Id>& goalId, const std::optional<Id>& planId);

    Database& m_db;
    Clock& m_clock;
    ChecklistRepository m_checklists;
    GoalRepository m_goals;
    PlanRepository m_plans;
};

} // namespace ork
