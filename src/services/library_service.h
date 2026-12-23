#pragma once

#include "data/database.h"
#include "data/goal_repository.h"
#include "data/note_repository.h"
#include "domain/inputs.h"
#include "domain/models.h"
#include "domain/result.h"
#include "platform/clock.h"

#include <optional>

namespace ork {

class LibraryService {
public:
    LibraryService(Database& db, Clock& clock);

    Result<QList<Note>> listNotes() const;
    Result<std::optional<Note>> findNote(const Id& id) const;
    Result<Id> createNote(const NoteInput& input);
    Status updateNote(const Id& id, const NoteInput& input);
    Status removeNote(const Id& id);
    Result<QList<Note>> searchNotes(const QString& query, const QStringList& requiredTags) const;
    Result<QStringList> allNoteTags() const;

private:
    Status validateGoalLink(const std::optional<Id>& goalId) const;
    Database& m_db;
    Clock& m_clock;
    NoteRepository m_notes;
    GoalRepository m_goals;
};

} // namespace ork
