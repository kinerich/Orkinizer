#include "domain/validation.h"

#include <QRegularExpression>
#include <QSet>
#include <QUuid>

namespace ork::validation {

namespace {

QString clean(QString value)
{
    return value.trimmed();
}

} // namespace

QString normalizeTag(const QString& raw)
{
    QString tag = raw.trimmed().toLower();
    while (tag.startsWith(QLatin1Char('#'))) {
        tag.remove(0, 1);
    }
    tag = tag.simplified();
    tag.replace(QLatin1Char(' '), QLatin1Char('-'));
    return tag;
}

Result<QStringList> normalizeTags(const QStringList& raw)
{
    static const QRegularExpression allowed(QStringLiteral("^[\\p{L}\\p{N}_+.-]+$"));
    QStringList result;
    QSet<QString> seen;
    for (const QString& item : raw) {
        const QString tag = normalizeTag(item);
        if (tag.isEmpty()) {
            continue;
        }
        if (tag.size() > kMaxTagLength) {
            return Result<QStringList>::failure(
                QStringLiteral("Tags must be %1 characters or fewer.").arg(kMaxTagLength));
        }
        if (!allowed.match(tag).hasMatch()) {
            return Result<QStringList>::failure(
                QStringLiteral("Tag \"%1\" contains unsupported characters. Use letters, numbers, spaces, - _ + or .").arg(tag));
        }
        if (!seen.contains(tag)) {
            seen.insert(tag);
            result.append(tag);
        }
    }
    if (result.size() > kMaxTagCount) {
        return Result<QStringList>::failure(
            QStringLiteral("Use %1 tags or fewer.").arg(kMaxTagCount));
    }
    return Result<QStringList>::success(result);
}

Result<QStringList> parseTagsText(const QString& rawText)
{
    return normalizeTags(rawText.split(QLatin1Char(','), Qt::KeepEmptyParts));
}

QString validateGoalInput(const GoalInput& input)
{
    const QString title = clean(input.title);
    if (title.isEmpty()) {
        return QStringLiteral("Give the goal a title.");
    }
    if (title.size() > kMaxTitleLength) {
        return QStringLiteral("Goal titles must be %1 characters or fewer.").arg(kMaxTitleLength);
    }
    if (input.description.size() > kMaxDescriptionLength) {
        return QStringLiteral("Goal descriptions must be %1 characters or fewer.").arg(kMaxDescriptionLength);
    }
    return {};
}

QString validatePlanInput(const PlanInput& input)
{
    const QString title = clean(input.title);
    if (title.isEmpty()) {
        return QStringLiteral("Give the plan a title.");
    }
    if (title.size() > kMaxTitleLength) {
        return QStringLiteral("Plan titles must be %1 characters or fewer.").arg(kMaxTitleLength);
    }
    if (input.details.size() > kMaxDescriptionLength) {
        return QStringLiteral("Plan details must be %1 characters or fewer.").arg(kMaxDescriptionLength);
    }
    if (input.plannedForUtc.has_value() && (!input.plannedForUtc->isValid())) {
        return QStringLiteral("Choose a valid date and time for the plan.");
    }
    return {};
}

QString validateChecklistInput(const ChecklistInput& input)
{
    const QString title = clean(input.title);
    if (title.isEmpty()) {
        return QStringLiteral("Give the checklist a title.");
    }
    if (title.size() > kMaxTitleLength) {
        return QStringLiteral("Checklist titles must be %1 characters or fewer.").arg(kMaxTitleLength);
    }
    if (input.description.size() > kMaxDescriptionLength) {
        return QStringLiteral("Checklist descriptions must be %1 characters or fewer.").arg(kMaxDescriptionLength);
    }
    const Result<QStringList> tags = normalizeTags(input.tags);
    if (!tags.ok()) {
        return tags.error;
    }
    return {};
}

QString validateChecklistItemText(const QString& text)
{
    const QString value = text.trimmed();
    if (value.isEmpty()) {
        return QStringLiteral("Checklist items cannot be empty.");
    }
    if (value.size() > kMaxChecklistItemLength) {
        return QStringLiteral("Checklist items must be %1 characters or fewer.").arg(kMaxChecklistItemLength);
    }
    return {};
}

QString validateNoteInput(const NoteInput& input)
{
    const QString title = clean(input.title);
    if (title.isEmpty()) {
        return QStringLiteral("Give the note a title.");
    }
    if (title.size() > kMaxTitleLength) {
        return QStringLiteral("Note titles must be %1 characters or fewer.").arg(kMaxTitleLength);
    }
    if (input.bodyMarkdown.size() > kMaxNoteBodyLength) {
        return QStringLiteral("Note content must be %1 characters or fewer.").arg(kMaxNoteBodyLength);
    }
    const Result<QStringList> tags = normalizeTags(input.tags);
    if (!tags.ok()) {
        return tags.error;
    }
    return {};
}

QString validateProgressInput(const ProgressInput& input)
{
    if (!input.entryDate.isValid()) {
        return QStringLiteral("Choose a valid date for this update.");
    }
    if (input.summary.trimmed().isEmpty()) {
        return QStringLiteral("Summarize what happened.");
    }
    if (input.summary.size() > kMaxProgressFieldLength) {
        return QStringLiteral("Progress fields must be %1 characters or fewer.").arg(kMaxProgressFieldLength);
    }
    if (input.improved.size() > kMaxProgressFieldLength
        || input.achieved.size() > kMaxProgressFieldLength
        || input.nextStep.size() > kMaxProgressFieldLength) {
        return QStringLiteral("Progress fields must be %1 characters or fewer.").arg(kMaxProgressFieldLength);
    }
    return {};
}

QString validateReminderDetailsInput(const ReminderDetailsInput& input)
{
    const QString title = clean(input.title);
    if (title.isEmpty()) {
        return QStringLiteral("Give the reminder a title.");
    }
    if (title.size() > kMaxTitleLength) {
        return QStringLiteral("Reminder titles must be %1 characters or fewer.").arg(kMaxTitleLength);
    }
    if (input.notes.size() > kMaxReminderNotesLength) {
        return QStringLiteral("Reminder notes must be %1 characters or fewer.").arg(kMaxReminderNotesLength);
    }
    int links = 0;
    if (input.goalId.has_value()) ++links;
    if (input.planId.has_value()) ++links;
    if (input.checklistItemId.has_value()) ++links;
    if (links > 1) {
        return QStringLiteral("A reminder can link to only one goal, plan, or checklist item.");
    }
    if (input.goalId.has_value() && input.goalId->trimmed().isEmpty()) {
        return QStringLiteral("The selected goal link is invalid.");
    }
    if (input.planId.has_value() && input.planId->trimmed().isEmpty()) {
        return QStringLiteral("The selected plan link is invalid.");
    }
    if (input.checklistItemId.has_value() && input.checklistItemId->trimmed().isEmpty()) {
        return QStringLiteral("The selected checklist link is invalid.");
    }
    return {};
}

QString validateReminderScheduleInput(const ReminderScheduleInput& input)
{
    if (!input.anchorDate.isValid()) {
        return QStringLiteral("Choose a valid reminder date.");
    }
    if (!input.anchorTime.isValid()) {
        return QStringLiteral("Choose a valid reminder time.");
    }
    if (input.timezoneId.isEmpty() || !QTimeZone(input.timezoneId).isValid()) {
        return QStringLiteral("The selected timezone is not valid.");
    }
    return {};
}

bool isUuid(const QString& value)
{
    const QUuid uuid(value);
    return !uuid.isNull() && !value.isEmpty();
}

QString truncated(const QString& text, int maxLength)
{
    if (text.size() <= maxLength) {
        return text;
    }
    return text.left(maxLength - 1) + QChar(0x2026);
}

} // namespace ork::validation
