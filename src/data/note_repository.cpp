#include "data/note_repository.h"

#include "data/mappers.h"
#include "data/sql_helpers.h"

#include <QHash>
#include <QSqlQuery>

namespace ork {

namespace {

const QString kColumns = QStringLiteral("id, goal_id, title, body_markdown, created_at, updated_at");

} // namespace

NoteRepository::NoteRepository(Database& db)
    : m_db(db)
{
}

Result<QStringList> NoteRepository::tagsFor(const Id& noteId) const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("SELECT tag FROM note_tags WHERE note_id = :id ORDER BY tag ASC"));
    query.bindValue(QStringLiteral(":id"), noteId);
    if (!query.exec()) {
        return Result<QStringList>::failure(sqlh::errorText(QStringLiteral("Could not load note tags"), query.lastError()));
    }
    QStringList tags;
    while (query.next()) {
        tags.append(query.value(0).toString());
    }
    return Result<QStringList>::success(tags);
}

Result<QList<Note>> NoteRepository::list() const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("SELECT %1 FROM notes ORDER BY updated_at DESC, title COLLATE NOCASE ASC, id ASC").arg(kColumns));
    if (!query.exec()) {
        return Result<QList<Note>>::failure(sqlh::errorText(QStringLiteral("Could not load notes"), query.lastError()));
    }
    QList<Note> notes;
    while (query.next()) {
        notes.append(mappers::readNote(query));
    }

    QHash<Id, QStringList> tagsByNote;
    QSqlQuery tagQuery(m_db.handle());
    if (!tagQuery.exec(QStringLiteral("SELECT note_id, tag FROM note_tags ORDER BY note_id ASC, tag ASC"))) {
        return Result<QList<Note>>::failure(sqlh::errorText(QStringLiteral("Could not load note tags"), tagQuery.lastError()));
    }
    while (tagQuery.next()) {
        tagsByNote[tagQuery.value(0).toString()].append(tagQuery.value(1).toString());
    }
    for (Note& note : notes) {
        note.tags = tagsByNote.value(note.id);
    }
    return Result<QList<Note>>::success(notes);
}

Result<std::optional<Note>> NoteRepository::findById(const Id& id) const
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("SELECT %1 FROM notes WHERE id = :id").arg(kColumns));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return Result<std::optional<Note>>::failure(sqlh::errorText(QStringLiteral("Could not load the note"), query.lastError()));
    }
    if (!query.next()) {
        return Result<std::optional<Note>>::success(std::nullopt);
    }
    Note note = mappers::readNote(query);
    const Result<QStringList> tags = tagsFor(note.id);
    if (!tags.ok()) {
        return Result<std::optional<Note>>::failure(tags.error);
    }
    note.tags = tags.value;
    return Result<std::optional<Note>>::success(note);
}

Status NoteRepository::insert(const Note& note)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "INSERT INTO notes (id, goal_id, title, body_markdown, created_at, updated_at) "
        "VALUES (:id, :goal_id, :title, :body_markdown, :created_at, :updated_at)"));
    query.bindValue(QStringLiteral(":id"), note.id);
    query.bindValue(QStringLiteral(":goal_id"),
                    note.goalId.has_value() ? QVariant(*note.goalId) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":title"), note.title);
    query.bindValue(QStringLiteral(":body_markdown"), sqlh::text(note.bodyMarkdown));
    query.bindValue(QStringLiteral(":created_at"), mappers::toIsoUtc(note.createdAt));
    query.bindValue(QStringLiteral(":updated_at"), mappers::toIsoUtc(note.updatedAt));
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not create the note"), query.lastError()));
    }
    return Status::success();
}

Status NoteRepository::update(const Note& note)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral(
        "UPDATE notes SET goal_id = :goal_id, title = :title, body_markdown = :body_markdown, "
        "updated_at = :updated_at WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), note.id);
    query.bindValue(QStringLiteral(":goal_id"),
                    note.goalId.has_value() ? QVariant(*note.goalId) : QVariant(QMetaType(QMetaType::QString)));
    query.bindValue(QStringLiteral(":title"), note.title);
    query.bindValue(QStringLiteral(":body_markdown"), sqlh::text(note.bodyMarkdown));
    query.bindValue(QStringLiteral(":updated_at"), mappers::toIsoUtc(note.updatedAt));
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not update the note"), query.lastError()));
    }
    if (query.numRowsAffected() == 0) {
        return Status::failure(QStringLiteral("That note no longer exists."));
    }
    return Status::success();
}

Status NoteRepository::remove(const Id& id)
{
    QSqlQuery query(m_db.handle());
    query.prepare(QStringLiteral("DELETE FROM notes WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not delete the note"), query.lastError()));
    }
    if (query.numRowsAffected() == 0) {
        return Status::failure(QStringLiteral("That note no longer exists."));
    }
    return Status::success();
}

Status NoteRepository::replaceTags(const Id& noteId, const QStringList& tags)
{
    QSqlQuery deleteQuery(m_db.handle());
    deleteQuery.prepare(QStringLiteral("DELETE FROM note_tags WHERE note_id = :id"));
    deleteQuery.bindValue(QStringLiteral(":id"), noteId);
    if (!deleteQuery.exec()) {
        return Status::failure(sqlh::errorText(QStringLiteral("Could not update note tags"), deleteQuery.lastError()));
    }
    for (const QString& tag : tags) {
        QSqlQuery insertQuery(m_db.handle());
        insertQuery.prepare(QStringLiteral("INSERT INTO note_tags (note_id, tag) VALUES (:id, :tag)"));
        insertQuery.bindValue(QStringLiteral(":id"), noteId);
        insertQuery.bindValue(QStringLiteral(":tag"), tag);
        if (!insertQuery.exec()) {
            return Status::failure(sqlh::errorText(QStringLiteral("Could not update note tags"), insertQuery.lastError()));
        }
    }
    return Status::success();
}

Result<QStringList> NoteRepository::allTags() const
{
    QSqlQuery query(m_db.handle());
    if (!query.exec(QStringLiteral("SELECT DISTINCT tag FROM note_tags ORDER BY tag COLLATE NOCASE ASC"))) {
        return Result<QStringList>::failure(sqlh::errorText(QStringLiteral("Could not load note tags"), query.lastError()));
    }
    QStringList tags;
    while (query.next()) {
        tags.append(query.value(0).toString());
    }
    return Result<QStringList>::success(tags);
}

} // namespace ork
