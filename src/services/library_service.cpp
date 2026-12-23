#include "services/library_service.h"

#include "domain/validation.h"

namespace ork {

namespace {

NoteInput cleaned(NoteInput input)
{
    input.title = input.title.trimmed();
    input.bodyMarkdown = input.bodyMarkdown.trimmed();
    return input;
}

} // namespace

LibraryService::LibraryService(Database& db, Clock& clock)
    : m_db(db)
    , m_clock(clock)
    , m_notes(db)
    , m_goals(db)
{
}

Result<QList<Note>> LibraryService::listNotes() const
{
    return m_notes.list();
}

Result<std::optional<Note>> LibraryService::findNote(const Id& id) const
{
    return m_notes.findById(id);
}

Status LibraryService::validateGoalLink(const std::optional<Id>& goalId) const
{
    if (!goalId.has_value()) {
        return Status::success();
    }
    const Result<std::optional<Goal>> goal = m_goals.findById(*goalId);
    if (!goal.ok()) return Status::failure(goal.error);
    if (!goal.value.has_value()) return Status::failure(QStringLiteral("The selected goal no longer exists."));
    return Status::success();
}

Result<Id> LibraryService::createNote(const NoteInput& rawInput)
{
    const NoteInput input = cleaned(rawInput);
    if (const QString error = validation::validateNoteInput(input); !error.isEmpty()) {
        return Result<Id>::failure(error);
    }
    const Result<QStringList> tags = validation::normalizeTags(input.tags);
    if (!tags.ok()) return Result<Id>::failure(tags.error);
    if (const Status link = validateGoalLink(input.goalId); !link.ok()) return Result<Id>::failure(link.error);

    const QDateTime now = m_clock.nowUtc();
    Note note;
    note.id = newId();
    note.goalId = input.goalId;
    note.title = input.title;
    note.bodyMarkdown = input.bodyMarkdown;
    note.tags = tags.value;
    note.createdAt = now;
    note.updatedAt = now;

    const Status result = m_db.transaction([&]() -> Status {
        if (const Status status = m_notes.insert(note); !status.ok()) return status;
        return m_notes.replaceTags(note.id, note.tags);
    });
    if (!result.ok()) return Result<Id>::failure(result.error);
    return Result<Id>::success(note.id);
}

Status LibraryService::updateNote(const Id& id, const NoteInput& rawInput)
{
    const NoteInput input = cleaned(rawInput);
    if (const QString error = validation::validateNoteInput(input); !error.isEmpty()) {
        return Status::failure(error);
    }
    const Result<QStringList> tags = validation::normalizeTags(input.tags);
    if (!tags.ok()) return Status::failure(tags.error);
    if (const Status link = validateGoalLink(input.goalId); !link.ok()) return link;

    const Result<std::optional<Note>> existing = m_notes.findById(id);
    if (!existing.ok()) return Status::failure(existing.error);
    if (!existing.value.has_value()) return Status::failure(QStringLiteral("That note no longer exists."));
    Note note = *existing.value;
    note.goalId = input.goalId;
    note.title = input.title;
    note.bodyMarkdown = input.bodyMarkdown;
    note.tags = tags.value;
    note.updatedAt = m_clock.nowUtc();

    return m_db.transaction([&]() -> Status {
        if (const Status status = m_notes.update(note); !status.ok()) return status;
        return m_notes.replaceTags(note.id, note.tags);
    });
}

Status LibraryService::removeNote(const Id& id)
{
    return m_notes.remove(id);
}

Result<QList<Note>> LibraryService::searchNotes(const QString& rawQuery, const QStringList& requiredTags) const
{
    const Result<QList<Note>> all = m_notes.list();
    if (!all.ok()) return all;
    const QString query = rawQuery.trimmed();
    const bool hasQuery = !query.isEmpty();
    const QStringList filterTags = requiredTags;
    QList<Note> filtered;
    for (const Note& note : all.value) {
        if (hasQuery && !note.title.contains(query, Qt::CaseInsensitive)
            && !note.bodyMarkdown.contains(query, Qt::CaseInsensitive)) {
            continue;
        }
        bool hasAllTags = true;
        for (const QString& tag : filterTags) {
            if (!note.tags.contains(tag)) {
                hasAllTags = false;
                break;
            }
        }
        if (hasAllTags) filtered.append(note);
    }
    return Result<QList<Note>>::success(filtered);
}

Result<QStringList> LibraryService::allNoteTags() const
{
    return m_notes.allTags();
}

} // namespace ork
