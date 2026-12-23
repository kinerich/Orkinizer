#pragma once

#include "data/database.h"
#include "domain/models.h"
#include "domain/result.h"

#include <QList>

#include <optional>

namespace ork {

class ChecklistRepository {
public:
    explicit ChecklistRepository(Database& db);

    Result<QList<Checklist>> listAll() const;
    Result<QList<Checklist>> listTemplates() const;
    Result<QList<Checklist>> listForGoal(const Id& goalId) const;
    Result<QList<Checklist>> listForPlan(const Id& planId) const;
    Result<std::optional<Checklist>> findById(const Id& id) const;
    Status insert(const Checklist& checklist);
    Status update(const Checklist& checklist);
    Status remove(const Id& id);

    Result<QStringList> tagsFor(const Id& checklistId) const;
    Status replaceTags(const Id& checklistId, const QStringList& tags);

    Result<QList<ChecklistItem>> listItems(const Id& checklistId) const;
    Result<QList<ChecklistItem>> listAllItems() const;
    Result<std::optional<ChecklistItem>> findItemById(const Id& itemId) const;
    Result<int> nextItemPosition(const Id& checklistId) const;
    Status insertItem(const ChecklistItem& item);
    Status updateItem(const ChecklistItem& item);
    Status removeItem(const Id& itemId);
    Status applyItemOrder(const Id& checklistId, const QStringList& orderedIds);

private:
    Result<QStringList> loadTags(const Id& checklistId) const;
    Database& m_db;
};

} // namespace ork
