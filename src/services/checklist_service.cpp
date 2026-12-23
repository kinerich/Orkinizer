#include "services/checklist_service.h"

#include "domain/validation.h"

namespace ork {

ChecklistService::ChecklistService(Database& db, Clock& clock)
    : m_db(db)
    , m_clock(clock)
    , m_checklists(db)
    , m_goals(db)
    , m_plans(db)
{
}

Result<QList<Checklist>> ChecklistService::listAllChecklists() const
{
    return m_checklists.listAll();
}

Result<QList<Checklist>> ChecklistService::listTemplates() const
{
    return m_checklists.listTemplates();
}

Result<QList<Checklist>> ChecklistService::listForGoal(const Id& goalId) const
{
    return m_checklists.listForGoal(goalId);
}

Result<QList<Checklist>> ChecklistService::listForPlan(const Id& planId) const
{
    return m_checklists.listForPlan(planId);
}

Result<std::optional<Checklist>> ChecklistService::findChecklist(const Id& id) const
{
    return m_checklists.findById(id);
}

Result<Id> ChecklistService::createActionForGoal(const Id& goalId, const ChecklistInput& rawInput)
{
    ChecklistInput input = rawInput;
    input.title = input.title.trimmed();
    input.description = input.description.trimmed();
    input.tags.clear();
    const QString error = validation::validateChecklistInput(input);
    if (!error.isEmpty()) return Result<Id>::failure(error);

    const Result<std::optional<Goal>> goal = m_goals.findById(goalId);
    if (!goal.ok()) return Result<Id>::failure(goal.error);
    if (!goal.value.has_value()) return Result<Id>::failure(QStringLiteral("That goal no longer exists."));

    const QDateTime now = m_clock.nowUtc();
    Checklist checklist;
    checklist.id = newId();
    checklist.kind = ChecklistKind::Action;
    checklist.goalId = goalId;
    checklist.title = input.title;
    checklist.description = input.description;
    checklist.createdAt = now;
    checklist.updatedAt = now;
    if (const Status status = m_checklists.insert(checklist); !status.ok()) {
        return Result<Id>::failure(status.error);
    }
    return Result<Id>::success(checklist.id);
}

Result<Id> ChecklistService::createActionForPlan(const Id& planId, const ChecklistInput& rawInput)
{
    ChecklistInput input = rawInput;
    input.title = input.title.trimmed();
    input.description = input.description.trimmed();
    input.tags.clear();
    const QString error = validation::validateChecklistInput(input);
    if (!error.isEmpty()) return Result<Id>::failure(error);

    const Result<std::optional<Plan>> plan = m_plans.findById(planId);
    if (!plan.ok()) return Result<Id>::failure(plan.error);
    if (!plan.value.has_value()) return Result<Id>::failure(QStringLiteral("That plan no longer exists."));

    const QDateTime now = m_clock.nowUtc();
    Checklist checklist;
    checklist.id = newId();
    checklist.kind = ChecklistKind::Action;
    checklist.planId = planId;
    checklist.title = input.title;
    checklist.description = input.description;
    checklist.createdAt = now;
    checklist.updatedAt = now;
    if (const Status status = m_checklists.insert(checklist); !status.ok()) {
        return Result<Id>::failure(status.error);
    }
    return Result<Id>::success(checklist.id);
}

Status ChecklistService::updateAction(const Id& id, const ChecklistInput& rawInput)
{
    ChecklistInput input = rawInput;
    input.title = input.title.trimmed();
    input.description = input.description.trimmed();
    input.tags.clear();
    if (const QString error = validation::validateChecklistInput(input); !error.isEmpty()) {
        return Status::failure(error);
    }
    const Result<std::optional<Checklist>> existing = m_checklists.findById(id);
    if (!existing.ok()) return Status::failure(existing.error);
    if (!existing.value.has_value()) return Status::failure(QStringLiteral("That checklist no longer exists."));
    if (existing.value->kind != ChecklistKind::Action) {
        return Status::failure(QStringLiteral("That checklist is a template and cannot be edited as an action checklist."));
    }
    Checklist checklist = *existing.value;
    checklist.title = input.title;
    checklist.description = input.description;
    checklist.updatedAt = m_clock.nowUtc();
    return m_checklists.update(checklist);
}

Status ChecklistService::validateItemTexts(const QStringList& itemTexts) const
{
    for (const QString& raw : itemTexts) {
        if (const QString error = validation::validateChecklistItemText(raw); !error.isEmpty()) {
            return Status::failure(error);
        }
    }
    return Status::success();
}

Result<Id> ChecklistService::createTemplate(const ChecklistInput& rawInput, const QStringList& itemTexts)
{
    ChecklistInput input = rawInput;
    input.title = input.title.trimmed();
    input.description = input.description.trimmed();
    if (const QString error = validation::validateChecklistInput(input); !error.isEmpty()) {
        return Result<Id>::failure(error);
    }
    const Result<QStringList> tags = validation::normalizeTags(input.tags);
    if (!tags.ok()) return Result<Id>::failure(tags.error);
    if (const Status itemsStatus = validateItemTexts(itemTexts); !itemsStatus.ok()) {
        return Result<Id>::failure(itemsStatus.error);
    }
    const QDateTime now = m_clock.nowUtc();
    Checklist checklist;
    checklist.id = newId();
    checklist.kind = ChecklistKind::Template;
    checklist.title = input.title;
    checklist.description = input.description;
    checklist.tags = tags.value;
    checklist.createdAt = now;
    checklist.updatedAt = now;

    const Status result = m_db.transaction([&]() -> Status {
        if (const Status status = m_checklists.insert(checklist); !status.ok()) return status;
        if (const Status status = m_checklists.replaceTags(checklist.id, checklist.tags); !status.ok()) return status;
        int position = 0;
        for (const QString& rawText : itemTexts) {
            ChecklistItem item;
            item.id = newId();
            item.checklistId = checklist.id;
            item.text = rawText.trimmed();
            item.done = false;
            item.position = position++;
            item.createdAt = now;
            item.updatedAt = now;
            if (const Status status = m_checklists.insertItem(item); !status.ok()) return status;
        }
        return Status::success();
    });
    if (!result.ok()) return Result<Id>::failure(result.error);
    return Result<Id>::success(checklist.id);
}

Status ChecklistService::updateTemplate(const Id& id, const ChecklistInput& rawInput, const QStringList& itemTexts)
{
    ChecklistInput input = rawInput;
    input.title = input.title.trimmed();
    input.description = input.description.trimmed();
    if (const QString error = validation::validateChecklistInput(input); !error.isEmpty()) {
        return Status::failure(error);
    }
    const Result<QStringList> tags = validation::normalizeTags(input.tags);
    if (!tags.ok()) return Status::failure(tags.error);
    if (const Status itemsStatus = validateItemTexts(itemTexts); !itemsStatus.ok()) {
        return itemsStatus;
    }
    const Result<std::optional<Checklist>> existing = m_checklists.findById(id);
    if (!existing.ok()) return Status::failure(existing.error);
    if (!existing.value.has_value()) return Status::failure(QStringLiteral("That checklist template no longer exists."));
    if (existing.value->kind != ChecklistKind::Template) {
        return Status::failure(QStringLiteral("That checklist is not a template."));
    }
    const QDateTime now = m_clock.nowUtc();
    Checklist checklist = *existing.value;
    checklist.title = input.title;
    checklist.description = input.description;
    checklist.tags = tags.value;
    checklist.updatedAt = now;

    return m_db.transaction([&]() -> Status {
        if (const Status status = m_checklists.update(checklist); !status.ok()) return status;
        if (const Status status = m_checklists.replaceTags(checklist.id, checklist.tags); !status.ok()) return status;
        const Result<QList<ChecklistItem>> oldItems = m_checklists.listItems(checklist.id);
        if (!oldItems.ok()) return Status::failure(oldItems.error);
        for (const ChecklistItem& item : oldItems.value) {
            if (const Status status = m_checklists.removeItem(item.id); !status.ok()) return status;
        }
        int position = 0;
        for (const QString& rawText : itemTexts) {
            ChecklistItem item;
            item.id = newId();
            item.checklistId = checklist.id;
            item.text = rawText.trimmed();
            item.done = false;
            item.position = position++;
            item.createdAt = now;
            item.updatedAt = now;
            if (const Status status = m_checklists.insertItem(item); !status.ok()) return status;
        }
        return Status::success();
    });
}

Result<Id> ChecklistService::duplicateTemplate(const Id& templateId)
{
    const Result<std::optional<Checklist>> existing = m_checklists.findById(templateId);
    if (!existing.ok()) return Result<Id>::failure(existing.error);
    if (!existing.value.has_value()) return Result<Id>::failure(QStringLiteral("That checklist template no longer exists."));
    if (existing.value->kind != ChecklistKind::Template) {
        return Result<Id>::failure(QStringLiteral("Only templates can be duplicated."));
    }
    const Result<QList<ChecklistItem>> oldItems = m_checklists.listItems(templateId);
    if (!oldItems.ok()) return Result<Id>::failure(oldItems.error);

    ChecklistInput input;
    input.title = validation::truncated(existing.value->title + QStringLiteral(" (copy)"), validation::kMaxTitleLength);
    input.description = existing.value->description;
    input.tags = existing.value->tags;
    QStringList itemTexts;
    for (const ChecklistItem& item : oldItems.value) {
        itemTexts.append(item.text);
    }
    return createTemplate(input, itemTexts);
}

Status ChecklistService::removeChecklist(const Id& id)
{
    return m_checklists.remove(id);
}

Result<Id> ChecklistService::copyTemplateInternal(const Id& templateId, const std::optional<Id>& goalId, const std::optional<Id>& planId)
{
    const Result<std::optional<Checklist>> existing = m_checklists.findById(templateId);
    if (!existing.ok()) return Result<Id>::failure(existing.error);
    if (!existing.value.has_value()) return Result<Id>::failure(QStringLiteral("That checklist template no longer exists."));
    if (existing.value->kind != ChecklistKind::Template) {
        return Result<Id>::failure(QStringLiteral("Only checklist templates can be copied."));
    }
    const Result<QList<ChecklistItem>> templateItems = m_checklists.listItems(templateId);
    if (!templateItems.ok()) return Result<Id>::failure(templateItems.error);

    const QDateTime now = m_clock.nowUtc();
    Checklist checklist;
    checklist.id = newId();
    checklist.kind = ChecklistKind::Action;
    checklist.goalId = goalId;
    checklist.planId = planId;
    checklist.title = existing.value->title;
    checklist.description = existing.value->description;
    checklist.createdAt = now;
    checklist.updatedAt = now;

    const Status result = m_db.transaction([&]() -> Status {
        if (const Status status = m_checklists.insert(checklist); !status.ok()) return status;
        int position = 0;
        for (const ChecklistItem& source : templateItems.value) {
            ChecklistItem item;
            item.id = newId();
            item.checklistId = checklist.id;
            item.text = source.text;
            item.done = false;
            item.position = position++;
            item.createdAt = now;
            item.updatedAt = now;
            if (const Status status = m_checklists.insertItem(item); !status.ok()) return status;
        }
        return Status::success();
    });
    if (!result.ok()) return Result<Id>::failure(result.error);
    return Result<Id>::success(checklist.id);
}

Result<Id> ChecklistService::copyTemplateToGoal(const Id& templateId, const Id& goalId)
{
    const Result<std::optional<Goal>> goal = m_goals.findById(goalId);
    if (!goal.ok()) return Result<Id>::failure(goal.error);
    if (!goal.value.has_value()) return Result<Id>::failure(QStringLiteral("That goal no longer exists."));
    return copyTemplateInternal(templateId, goalId, std::nullopt);
}

Result<Id> ChecklistService::copyTemplateToPlan(const Id& templateId, const Id& planId)
{
    const Result<std::optional<Plan>> plan = m_plans.findById(planId);
    if (!plan.ok()) return Result<Id>::failure(plan.error);
    if (!plan.value.has_value()) return Result<Id>::failure(QStringLiteral("That plan no longer exists."));
    return copyTemplateInternal(templateId, std::nullopt, planId);
}

Result<QList<ChecklistItem>> ChecklistService::items(const Id& checklistId) const
{
    return m_checklists.listItems(checklistId);
}

Result<Id> ChecklistService::addItem(const Id& checklistId, const QString& rawText)
{
    const QString text = rawText.trimmed();
    if (const QString error = validation::validateChecklistItemText(text); !error.isEmpty()) {
        return Result<Id>::failure(error);
    }
    const Result<std::optional<Checklist>> checklist = m_checklists.findById(checklistId);
    if (!checklist.ok()) return Result<Id>::failure(checklist.error);
    if (!checklist.value.has_value()) return Result<Id>::failure(QStringLiteral("That checklist no longer exists."));
    const Result<int> position = m_checklists.nextItemPosition(checklistId);
    if (!position.ok()) return Result<Id>::failure(position.error);

    const QDateTime now = m_clock.nowUtc();
    ChecklistItem item;
    item.id = newId();
    item.checklistId = checklistId;
    item.text = text;
    item.done = false;
    item.position = position.value;
    item.createdAt = now;
    item.updatedAt = now;
    if (const Status status = m_checklists.insertItem(item); !status.ok()) {
        return Result<Id>::failure(status.error);
    }
    return Result<Id>::success(item.id);
}

Status ChecklistService::updateItemText(const Id& itemId, const QString& rawText)
{
    const QString text = rawText.trimmed();
    if (const QString error = validation::validateChecklistItemText(text); !error.isEmpty()) {
        return Status::failure(error);
    }
    const Result<std::optional<ChecklistItem>> existing = m_checklists.findItemById(itemId);
    if (!existing.ok()) return Status::failure(existing.error);
    if (!existing.value.has_value()) return Status::failure(QStringLiteral("That checklist item no longer exists."));
    ChecklistItem item = *existing.value;
    item.text = text;
    item.updatedAt = m_clock.nowUtc();
    return m_checklists.updateItem(item);
}

Status ChecklistService::setItemDone(const Id& itemId, bool done)
{
    const Result<std::optional<ChecklistItem>> existing = m_checklists.findItemById(itemId);
    if (!existing.ok()) return Status::failure(existing.error);
    if (!existing.value.has_value()) return Status::failure(QStringLiteral("That checklist item no longer exists."));
    ChecklistItem item = *existing.value;
    if (item.done == done) return Status::success();
    item.done = done;
    item.updatedAt = m_clock.nowUtc();
    return m_checklists.updateItem(item);
}

Status ChecklistService::removeItem(const Id& itemId)
{
    const Result<std::optional<ChecklistItem>> existing = m_checklists.findItemById(itemId);
    if (!existing.ok()) return Status::failure(existing.error);
    if (!existing.value.has_value()) return Status::failure(QStringLiteral("That checklist item no longer exists."));
    const Id checklistId = existing.value->checklistId;
    return m_db.transaction([&]() -> Status {
        if (const Status status = m_checklists.removeItem(itemId); !status.ok()) return status;
        const Result<QList<ChecklistItem>> remaining = m_checklists.listItems(checklistId);
        if (!remaining.ok()) return Status::failure(remaining.error);
        QStringList orderedIds;
        for (const ChecklistItem& item : remaining.value) orderedIds.append(item.id);
        return m_checklists.applyItemOrder(checklistId, orderedIds);
    });
}

Status ChecklistService::moveItem(const Id& itemId, int delta)
{
    const Result<std::optional<ChecklistItem>> existing = m_checklists.findItemById(itemId);
    if (!existing.ok()) return Status::failure(existing.error);
    if (!existing.value.has_value()) return Status::failure(QStringLiteral("That checklist item no longer exists."));
    const Id checklistId = existing.value->checklistId;
    const Result<QList<ChecklistItem>> listed = m_checklists.listItems(checklistId);
    if (!listed.ok()) return Status::failure(listed.error);
    QStringList ids;
    for (const ChecklistItem& item : listed.value) ids.append(item.id);
    const qsizetype found = ids.indexOf(itemId);
    if (found < 0) return Status::failure(QStringLiteral("That checklist item could not be found."));
    const qsizetype index = found;
    const qsizetype target = index + delta;
    if (target < 0 || target >= ids.size()) return Status::success();
    ids.swapItemsAt(index, target);
    return m_db.transaction([&]() -> Status { return m_checklists.applyItemOrder(checklistId, ids); });
}

} // namespace ork
