#pragma once

#include "domain/inputs.h"
#include "domain/result.h"

namespace ork::validation {

inline constexpr int kMaxTitleLength = 200;
inline constexpr int kMaxDescriptionLength = 20000;
inline constexpr int kMaxNoteBodyLength = 100000;
inline constexpr int kMaxChecklistItemLength = 500;
inline constexpr int kMaxProgressFieldLength = 5000;
inline constexpr int kMaxReminderNotesLength = 10000;
inline constexpr int kMaxTagLength = 30;
inline constexpr int kMaxTagCount = 30;

QString normalizeTag(const QString& raw);
Result<QStringList> normalizeTags(const QStringList& raw);
Result<QStringList> parseTagsText(const QString& rawText);

QString validateGoalInput(const GoalInput& input);
QString validatePlanInput(const PlanInput& input);
QString validateChecklistInput(const ChecklistInput& input);
QString validateNoteInput(const NoteInput& input);
QString validateProgressInput(const ProgressInput& input);
QString validateReminderDetailsInput(const ReminderDetailsInput& input);
QString validateReminderScheduleInput(const ReminderScheduleInput& input);
QString validateChecklistItemText(const QString& text);

bool isUuid(const QString& value);
QString truncated(const QString& text, int maxLength);

} // namespace ork::validation
