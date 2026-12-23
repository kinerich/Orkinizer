#include "data/checklist_repository.h"

#include "data/mappers.h"
#include "data/sql_helpers.h"

#include <QSqlQuery>

namespace ork {

namespace {

const QString kChecklistColumns = QStringLiteral(
    "id, kind, goal_id, plan_id, title, description, created_at, updated_at");
const QString kItemColumns = QStringLiteral(
    "id, checklist_id, text, is_done, position, created_at, updated_at");

} // namespace

ChecklistRepository::ChecklistRepository(Database& db)
    : m_db(db)
{
}

Result<QStringList> ChecklistRepository::loadTags(const Id& checklistId) const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("SELECT tag FROM checklist_tags WHERE checklist_id = :id ORDER BY tag ASC"));
    query.bindValue(QStringLiteral(":id"), checklistId);
    if (!query.exec()) {
        return Result<QStringList>::failure(sqlh::errorText(QStringLiteral("Could not load checklist tags"), query.lastError()));
    }
    QStringList tags;
    while (query.next()) {
        tags.append(query.value(0).toString());
    }
    return Result<QStringList>::success(tags);
}

Result<QStringList> ChecklistRepository::tagsFor(const Id& checklistId) const
{
    return loadTags(checklistId);
}

Result<QList<Checklist>> ChecklistRepository::listAll() const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("SELECT %1 FROM checklists ORDER BY created_at ASC, id ASC").arg(kChecklistColumns));
    if (!query.exec()) {
        return Result<QList<Checklist>>::failure(sqlh::errorText(QStringLiteral("Could not load checklists"), query.lastError()));
    }
    QList<Checklist> checklists;
    while (query.next()) {
        Checklist checklist = mappers::readChecklist(query);
        const Result<QStringList> tags = loadTags(checklist.id);
        if (!tags.ok()) {
            return Result<QList<Checklist>>::failure(tags.error);
        }
        checklist.tags = tags.value;
        checklists.append(checklist);
    }
    return Result<QList<Checklist>>::success(checklists);
}

Result<QList<Checklist>> ChecklistRepository::listTemplates() const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "SELECT %1 FROM checklists WHERE kind = 'template' ORDER BY updated_at DESC, title COLLATE NOCASE ASC, id ASC").arg(kChecklistColumns));
    if (!query.exec()) {
        return Result<QList<Checklist>>::failure(sqlh::errorText(QStringLiteral("Could not load checklist templates"), query.lastError()));
    }
    QList<Checklist> templates;
    while (query.next()) {
        Checklist checklist = mappers::readChecklist(query);
        const Result<QStringList> tags = loadTags(checklist.id);
        if (!tags.ok()) {
            return Result<QList<Checklist>>::failure(tags.error);
        }
        checklist.tags = tags.value;
        templates.append(checklist);
    }
    return Result<QList<Checklist>>::success(templates);
}

Result<QList<Checklist>> ChecklistRepository::listForGoal(const Id& goalId) const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "SELECT %1 FROM checklists WHERE kind = 'action' AND goal_id = :goal ORDER BY created_at ASC, title COLLATE NOCASE ASC, id ASC").arg(kChecklistColumns));
    query.bindValue(QStringLiteral(":goal"), goalId);
    if (!query.exec()) {
        return Result<QList<Checklist>>::failure(sqlh::errorText(QStringLiteral("Could not load goal checklists"), query.lastError()));
    }
    QList<Checklist> checklists;
    while (query.next()) {
        checklists.append(mappers::readChecklist(query));
    }
    return Result<QList<Checklist>>::success(checklists);
}

Result<QList<Checklist>> ChecklistRepository::listForPlan(const Id& planId) const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "SELECT %1 FROM checklists WHERE kind = 'action' AND plan_id = :plan ORDER BY created_at ASC, title COLLATE NOCASE ASC, id ASC").arg(kChecklistColumns));
    query.bindValue(QStringLiteral(":plan"), planId);
    if (!query.exec()) {
        return Result<QList<Checklist>>::failure(sqlh::errorText(QStringLiteral("Could not load plan checklists"), query.lastError()));
    }
    QList<Checklist> checklists;
    while (query.next()) {
        checklists.append(mappers::readChecklist(query));
    }
    return Result<QList<Checklist>>::success(checklists);
}

Result<std::optional<Checklist>> ChecklistRepository::findById(const Id& id) const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("SELECT %1 FROM checklists WHERE id = :id").arg(kChecklistColumns));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return Result<std::optional<Checklist>>::failure(sqlh::errorText(QStringLiteral("Could not load the checklist"), query.lastError()));
    }
    if (!query.next()) {
        return Result<std::optional<Checklist>>::success(std::nullopt);
    }
    Checklist checklist = mappers::readChecklist(query);
    const Result<QStringList> tags = loadTags(checklist.id);
    if (!tags.ok()) {
        return Result<std::optional<Checklist>>::failure(tags.error);
    }
    checklist.tags = tags.value;
    return Result<std::optional<Checklist>>::success(checklist);
}

Status ChecklistRepository::insert(const Checklist& checklist)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "INSERT INTO checklists (id, kind, goal_id, plan_id, title, description, created_at, updated_at) "
        "VALUES (:id, :kind, :goal_id, :plan_id, :title, :description, :created_at, :updated_at)"));
    query.bindValue(QStringLiteral(":id"), checklist.id);
    query.bindValue(QStringLiteral(":kind"), checklistKindKey(checklist.kind));
    query.bindValue(QStringLiteral(":goal_id"),
                    checklist.goalId.has_value() ? QVariant(*checklist.goalId) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":plan_id"),
                    checklist.planId.has_value() ? QVariant(*checklist.planId) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":title"), checklist.title);
    query.bindValue(QStringLiteral(":description"), sqlh::text(checklist.description));
    query.bindValue(QStringLiteral(":created_at"), mappers::toIsoUtc(checklist.createdAt));
    query.bindValue(QStringLiteral(":updated_at"), mappers::toIsoUtc(checklist.updatedAt));
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not create the checklist"), query.lastError()));
    }
    return Status::success();
}

Status ChecklistRepository::update(const Checklist& checklist)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "UPDATE checklists SET title = :title, description = :description, updated_at = :updated_at WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), checklist.id);
    query.bindValue(QStringLiteral(":title"), checklist.title);
    query.bindValue(QStringLiteral(":description"), sqlh::text(checklist.description));
    query.bindValue(QStringLiteral(":updated_at"), mappers::toIsoUtc(checklist.updatedAt));
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not update the checklist"), query.lastError()));
    }
    if (query.numRowsAffected() == 0) {
        return Status::failure(QStringLiteral("That checklist no longer exists."));
    }
    return Status::success();
}

Status ChecklistRepository::remove(const Id& id)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("DELETE FROM checklists WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not delete the checklist"), query.lastError()));
    }
    if (query.numRowsAffected() == 0) {
        return Status::failure(QStringLiteral("That checklist no longer exists."));
    }
    return Status::success();
}

Status ChecklistRepository::replaceTags(const Id& checklistId, const QStringList& tags)
{
    QSqlQuery deleteQuery(m_db.handle());
    deleteQuery.prepare(QStringLiteral("DELETE FROM checklist_tags WHERE checklist_id = :id"));
    deleteQuery.bindValue(QStringLiteral(":id"), checklistId);
    if (!deleteQuery.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not update checklist tags"), deleteQuery.lastError()));
    }
    for (const QString& tag : tags) {
        QSqlQuery insertQuery(m_db.handle());
        insertQuery.prepare(QStringLiteral("INSERT INTO checklist_tags (checklist_id, tag) VALUES (:id, :tag)"));
        insertQuery.bindValue(QStringLiteral(":id"), checklistId);
        insertQuery.bindValue(QStringLiteral(":tag"), tag);
        if (!insertQuery.exec()) {
            return Status::failure(sqlh::errorText(QStringLiteral("Could not update checklist tags"), insertQuery.lastError()));
        }
    }
    return Status::success();
}

Result<QList<ChecklistItem>> ChecklistRepository::listItems(const Id& checklistId) const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "SELECT %1 FROM checklist_items WHERE checklist_id = :id ORDER BY position ASC, created_at ASC, id ASC").arg(kItemColumns));
    query.bindValue(QStringLiteral(":id"), checklistId);
    if (!query.exec()) {
        return Result<QList<ChecklistItem>>::failure(sqlh::errorText(QStringLiteral("Could not load checklist items"), query.lastError()));
    }
    QList<ChecklistItem> items;
    while (query.next()) {
        items.append(mappers::readChecklistItem(query));
    }
    return Result<QList<ChecklistItem>>::success(items);
}

Result<QList<ChecklistItem>> ChecklistRepository::listAllItems() const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "SELECT %1 FROM checklist_items ORDER BY checklist_id ASC, position ASC, id ASC").arg(kItemColumns));
    if (!query.exec()) {
        return Result<QList<ChecklistItem>>::failure(sqlh::errorText(QStringLiteral("Could not load checklist items"), query.lastError()));
    }
    QList<ChecklistItem> items;
    while (query.next()) {
        items.append(mappers::readChecklistItem(query));
    }
    return Result<QList<ChecklistItem>>::success(items);
}

Result<std::optional<ChecklistItem>> ChecklistRepository::findItemById(const Id& itemId) const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("SELECT %1 FROM checklist_items WHERE id = :id").arg(kItemColumns));
    query.bindValue(QStringLiteral(":id"), itemId);
    if (!query.exec()) {
        return Result<std::optional<ChecklistItem>>::failure(sqlh::errorText(QStringLiteral("Could not load the checklist item"), query.lastError()));
    }
    if (!query.next()) {
        return Result<std::optional<ChecklistItem>>::success(std::nullopt);
    }
    return Result<std::optional<ChecklistItem>>::success(mappers::readChecklistItem(query));
}

Result<int> ChecklistRepository::nextItemPosition(const Id& checklistId) const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("SELECT COALESCE(MAX(position), -1) + 1 FROM checklist_items WHERE checklist_id = :id"));
    query.bindValue(QStringLiteral(":id"), checklistId);
    if (!query.exec() || !query.next()) {
        return Result<int>::failure(sqlh::errorText(QStringLiteral("Could not determine the checklist item order"), query.lastError()));
    }
    return Result<int>::success(query.value(0).toInt());
}

Status ChecklistRepository::insertItem(const ChecklistItem& item)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "INSERT INTO checklist_items (id, checklist_id, text, is_done, position, created_at, updated_at) "
        "VALUES (:id, :checklist_id, :text, :is_done, :position, :created_at, :updated_at)"));
    query.bindValue(QStringLiteral(":id"), item.id);
    query.bindValue(QStringLiteral(":checklist_id"), item.checklistId);
    query.bindValue(QStringLiteral(":text"), sqlh::text(item.text));
    query.bindValue(QStringLiteral(":is_done"), item.done ? 1 : 0);
    query.bindValue(QStringLiteral(":position"), item.position);
    query.bindValue(QStringLiteral(":created_at"), mappers::toIsoUtc(item.createdAt));
    query.bindValue(QStringLiteral(":updated_at"), mappers::toIsoUtc(item.updatedAt));
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not add the checklist item"), query.lastError()));
    }
    return Status::success();
}

Status ChecklistRepository::updateItem(const ChecklistItem& item)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "UPDATE checklist_items SET text = :text, is_done = :is_done, position = :position, updated_at = :updated_at WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), item.id);
    query.bindValue(QStringLiteral(":text"), sqlh::text(item.text));
    query.bindValue(QStringLiteral(":is_done"), item.done ? 1 : 0);
    query.bindValue(QStringLiteral(":position"), item.position);
    query.bindValue(QStringLiteral(":updated_at"), mappers::toIsoUtc(item.updatedAt));
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not update the checklist item"), query.lastError()));
    }
    if (query.numRowsAffected() == 0) {
        return Status::failure(QStringLiteral("That checklist item no longer exists."));
    }
    return Status::success();
}

Status ChecklistRepository::removeItem(const Id& itemId)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("DELETE FROM checklist_items WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), itemId);
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not delete the checklist item"), query.lastError()));
    }
    if (query.numRowsAffected() == 0) {
        return Status::failure(QStringLiteral("That checklist item no longer exists."));
    }
    return Status::success();
}

Status ChecklistRepository::applyItemOrder(const Id& checklistId, const QStringList& orderedIds)
{
    for (int index = 0; index < orderedIds.size(); ++index) {
        QSqlQuery query(m_db.handle());
        query.prepare(QStringLiteral(
            "UPDATE checklist_items SET position = :position, updated_at = :updated_at "
            "WHERE id = :id AND checklist_id = :checklist_id"));
        query.bindValue(QStringLiteral(":position"), index);
        query.bindValue(QStringLiteral(":updated_at"), mappers::toIsoUtc(QDateTime::currentDateTimeUtc()));
        query.bindValue(QStringLiteral(":id"), orderedIds.at(index));
        query.bindValue(QStringLiteral(":checklist_id"), checklistId);
        if (!query.exec()) {
            return Status::failure(sqlh::errorText(QStringLiteral("Could not reorder checklist items"), query.lastError()));
        }
        if (query.numRowsAffected() == 0) {
            return Status::failure(QStringLiteral("A checklist item could not be found while reordering."));
        }
    }
    return Status::success();
}

} // namespace ork
