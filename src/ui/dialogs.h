#pragma once

#include "domain/inputs.h"
#include "domain/models.h"
#include "services/checklist_service.h"

#include <QDialog>

#include <optional>

class QCheckBox;
class QComboBox;
class QDateEdit;
class QDateTimeEdit;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QTextBrowser;
class QTimeEdit;

namespace ork {
class Clock;
}

namespace ork::ui {

struct ReminderLinkOption {
    enum class Kind { None, Goal, Plan, ChecklistItem };
    Kind kind = Kind::None;
    Id id;
    QString label;
};

bool confirmDestructive(QWidget* parent, const QString& title, const QString& text,
                        const QString& confirmText = QStringLiteral("Delete"));

class GoalDialog final : public QDialog {
public:
    explicit GoalDialog(QWidget* parent, Clock& clock, const std::optional<Goal>& goal = std::nullopt);
    GoalInput input() const;

private:
    void onSave();
    QLineEdit* m_title = nullptr;
    QPlainTextEdit* m_description = nullptr;
    QComboBox* m_status = nullptr;
    QCheckBox* m_hasTarget = nullptr;
    QDateEdit* m_target = nullptr;
    QLabel* m_error = nullptr;
};

class PlanDialog final : public QDialog {
public:
    explicit PlanDialog(QWidget* parent, Clock& clock, const QList<Goal>& goals, const std::optional<Plan>& plan = std::nullopt,
                        const std::optional<Id>& presetGoalId = std::nullopt);
    PlanInput input() const;

private:
    void onSave();
    QLineEdit* m_title = nullptr;
    QPlainTextEdit* m_details = nullptr;
    QComboBox* m_goal = nullptr;
    QCheckBox* m_hasSchedule = nullptr;
    QDateTimeEdit* m_schedule = nullptr;
    QComboBox* m_status = nullptr;
    QLabel* m_error = nullptr;
};

class ProgressDialog final : public QDialog {
public:
    explicit ProgressDialog(QWidget* parent, const QDate& defaultDate, const std::optional<ProgressEntry>& entry = std::nullopt);
    ProgressInput input() const;

private:
    void onSave();
    QDateEdit* m_date = nullptr;
    QPlainTextEdit* m_summary = nullptr;
    QPlainTextEdit* m_improved = nullptr;
    QPlainTextEdit* m_achieved = nullptr;
    QPlainTextEdit* m_nextStep = nullptr;
    QLabel* m_error = nullptr;
};

class NoteDialog final : public QDialog {
public:
    explicit NoteDialog(QWidget* parent, const QList<Goal>& goals, const std::optional<Note>& note = std::nullopt,
                        const std::optional<Id>& presetGoalId = std::nullopt);
    NoteInput input() const;

private:
    void onSave();
    void updatePreview();
    QLineEdit* m_title = nullptr;
    QLineEdit* m_tags = nullptr;
    QComboBox* m_goal = nullptr;
    QPlainTextEdit* m_body = nullptr;
    QTextBrowser* m_preview = nullptr;
    QLabel* m_error = nullptr;
};

class TemplateEditorDialog final : public QDialog {
public:
    explicit TemplateEditorDialog(QWidget* parent, const std::optional<Checklist>& checklistTemplate = std::nullopt,
                                  const QList<ChecklistItem>& items = {});
    ChecklistInput input() const;
    QStringList itemTexts() const;

private:
    void onSave();
    QLineEdit* m_title = nullptr;
    QPlainTextEdit* m_description = nullptr;
    QLineEdit* m_tags = nullptr;
    QPlainTextEdit* m_items = nullptr;
    QLabel* m_error = nullptr;
};

class ChecklistMetaDialog final : public QDialog {
public:
    explicit ChecklistMetaDialog(QWidget* parent, const std::optional<Checklist>& checklist = std::nullopt);
    ChecklistInput input() const;

private:
    void onSave();
    QLineEdit* m_title = nullptr;
    QPlainTextEdit* m_description = nullptr;
    QLabel* m_error = nullptr;
};

class TemplatePickerDialog final : public QDialog {
public:
    TemplatePickerDialog(QWidget* parent, ChecklistService& service, const QString& targetDescription);
    Id selectedTemplateId() const { return m_selectedId; }

private:
    void populate();
    ChecklistService& m_service;
    QString m_targetDescription;
    Id m_selectedId;
    QWidget* m_listHost = nullptr;
};

class ReminderDialog final : public QDialog {
public:
    explicit ReminderDialog(QWidget* parent, Clock& clock, const QList<ReminderLinkOption>& links,
                            const std::optional<Reminder>& reminder = std::nullopt);

    ReminderInput input() const;
    ReminderDetailsInput details() const;
    ReminderScheduleInput schedule() const;
    bool scheduleChanged() const;

private:
    void onSave();
    Id selectedLinkId(ReminderLinkOption::Kind kind) const;
    QLineEdit* m_title = nullptr;
    QPlainTextEdit* m_notes = nullptr;
    QComboBox* m_link = nullptr;
    QDateEdit* m_date = nullptr;
    QTimeEdit* m_time = nullptr;
    QComboBox* m_timezone = nullptr;
    QComboBox* m_recurrence = nullptr;
    QLabel* m_error = nullptr;
    QList<ReminderLinkOption> m_links;
    std::optional<Reminder> m_original;
};

} // namespace ork::ui
