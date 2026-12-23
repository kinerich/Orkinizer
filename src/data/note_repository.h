#pragma once

#include "data/database.h"
#include "domain/models.h"
#include "domain/result.h"

#include <QList>

#include <optional>

namespace ork {

class NoteRepository {
public:
    explicit NoteRepository(Database& db);

    Result<QList<Note>> list() const;
    Result<std::optional<Note>> findById(const Id& id) const;
    Status insert(const Note& note);
    Status update(const Note& note);
    Status remove(const Id& id);
    Status replaceTags(const Id& noteId, const QStringList& tags);
    Result<QStringList> allTags() const;

private:
    Result<QStringList> tagsFor(const Id& noteId) const;
    Database& m_db;
};

} // namespace ork
