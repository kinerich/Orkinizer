#pragma once

#include "domain/models.h"

#include <QList>

namespace ork {

struct ChecklistTag {
    Id checklistId;
    QString tag;

    bool operator==(const ChecklistTag&) const = default;
};

struct NoteTag {
    Id noteId;
    QString tag;

    bool operator==(const NoteTag&) const = default;
};

struct BackupSnapshot {
    QList<Goal> goals;
    QList<Plan> plans;
    QList<Checklist> checklists;
    QList<ChecklistItem> checklistItems;
    QList<ChecklistTag> checklistTags;
    QList<Note> notes;
    QList<NoteTag> noteTags;
    QList<ProgressEntry> progressEntries;
    QList<Reminder> reminders;

    bool operator==(const BackupSnapshot& other) const = default;
};

} // namespace ork
