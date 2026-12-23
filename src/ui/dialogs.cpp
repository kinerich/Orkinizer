#include "ui/dialogs.h"

#include "domain/validation.h"
#include "platform/clock.h"
#include "ui/format_utils.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTimeEdit>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QTextBrowser>
#include <QTimeEdit>
#include <QTimeZone>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace ork::ui {

namespace {

void setupDialog(QDialog* dialog, const QString& title, QVBoxLayout*& root, int width = 540)
{
    dialog->setWindowTitle(title);
    dialog->setModal(true);
    dialog->setMinimumWidth(width);
    root = new QVBoxLayout(dialog);
    root->setContentsMargins(24, 22, 24, 20);
    root->setSpacing(14);
    auto* heading = new QLabel(title, dialog);
    heading->setStyleSheet(QStringLiteral("font-size: 20px; font-weight: 700; color: #1F2A30;"));
    root->addWidget(heading);
}

QGridLayout* makeForm(QWidget* parent)
{
    auto* grid = new QGridLayout();
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(10);
    grid->setColumnMinimumWidth(0, 104);
    grid->setColumnStretch(1, 1);
    Q_UNUSED(parent);
    return grid;
}

int addField(QGridLayout* grid, int row, const QString& labelText, QWidget* field, QWidget* parent)
{
    QLabel* fieldLabel = label(labelText, "fieldLabel", parent);
    fieldLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    fieldLabel->setContentsMargins(0, 7, 0, 0);
    grid->addWidget(fieldLabel, row, 0);
    grid->addWidget(field, row, 1);
    return row + 1;
}

void addOptionRow(QGridLayout* grid, int row, QWidget* widget, QWidget* parent)
{
    Q_UNUSED(parent);
    grid->addWidget(widget, row, 0, 1, 2);
}

QPushButton* addFooter(QDialog* dialog, QVBoxLayout* root, QLabel* error, std::function<void()> onSave,
                       const QString& saveText = QStringLiteral("Save"))
{
    error->setWordWrap(true);
    error->hide();
    root->addWidget(error);
    auto* row = new QHBoxLayout();
    row->setSpacing(8);
    row->addStretch(1);
    auto* cancel = button(QStringLiteral("Cancel"), "secondary", {}, dialog);
    cancel->setObjectName(QStringLiteral("dialogCancelButton"));
    cancel->setAutoDefault(false);
    row->addWidget(cancel);
    auto* save = button(saveText, "primary", {}, dialog);
    save->setObjectName(QStringLiteral("dialogSaveButton"));
    save->setDefault(true);
    row->addWidget(save);
    root->addSpacing(2);
    root->addLayout(row);
    QObject::connect(cancel, &QPushButton::clicked, dialog, &QDialog::reject);
    QObject::connect(save, &QPushButton::clicked, dialog, [onSave]() { onSave(); });
    return save;
}

void showError(QLabel* errorLabel, const QString& message)
{
    errorLabel->setText(message);
    errorLabel->show();
}

} // namespace

bool confirmDestructive(QWidget* parent, const QString& title, const QString& text, const QString& confirmText)
{
    QMessageBox box(parent);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(title);
    box.setText(title);
    box.setInformativeText(text);
    QPushButton* cancel = box.addButton(QStringLiteral("Cancel"), QMessageBox::RejectRole);
    QPushButton* confirm = box.addButton(confirmText, QMessageBox::DestructiveRole);
    box.setDefaultButton(cancel);
    box.setEscapeButton(cancel);
    box.exec();
    return box.clickedButton() == confirm;
}

// ---------------------------------------------------------------------------
// GoalDialog
// ---------------------------------------------------------------------------

GoalDialog::GoalDialog(QWidget* parent, Clock& clock, const std::optional<Goal>& goal)
    : QDialog(parent)
{
    QVBoxLayout* root = nullptr;
    setupDialog(this, goal.has_value() ? QStringLiteral("Edit goal") : QStringLiteral("New goal"), root);

    auto* grid = makeForm(this);
    m_title = new QLineEdit(this);
    m_title->setObjectName(QStringLiteral("goalTitleEdit"));
    m_title->setPlaceholderText(QStringLiteral("e.g. Run a half marathon"));
    m_title->setMaxLength(validation::kMaxTitleLength);
    m_description = new QPlainTextEdit(this);
    m_description->setObjectName(QStringLiteral("goalDescriptionEdit"));
    m_description->setPlaceholderText(QStringLiteral("Why does this matter? What does done look like?"));
    m_description->setFixedHeight(96);
    m_status = new QComboBox(this);
    m_status->setObjectName(QStringLiteral("goalStatusCombo"));
    for (GoalStatus s : {GoalStatus::Active, GoalStatus::Achieved, GoalStatus::Paused, GoalStatus::Archived}) {
        m_status->addItem(goalStatusLabel(s), static_cast<int>(s));
    }
    m_hasTarget = new QCheckBox(QStringLiteral("Set a target date"), this);
    m_hasTarget->setObjectName(QStringLiteral("goalHasTargetCheck"));
    m_target = new QDateEdit(this);
    m_target->setObjectName(QStringLiteral("goalTargetDateEdit"));
    m_target->setCalendarPopup(true);
    m_target->setDisplayFormat(QStringLiteral("MMM d, yyyy"));
    m_target->setDate(clock.nowUtc().toLocalTime().date().addDays(30));
    m_target->setEnabled(false);

    int row = 0;
    row = addField(grid, row, QStringLiteral("Title"), m_title, this);
    row = addField(grid, row, QStringLiteral("Description"), m_description, this);
    row = addField(grid, row, QStringLiteral("Status"), m_status, this);
    addOptionRow(grid, row++, m_hasTarget, this);
    row = addField(grid, row, QStringLiteral("Target date"), m_target, this);
    root->addLayout(grid);

    if (goal.has_value()) {
        m_title->setText(goal->title);
        m_description->setPlainText(goal->description);
        m_status->setCurrentIndex(std::max(0, m_status->findData(static_cast<int>(goal->status))));
        if (goal->targetDate.has_value()) {
            m_hasTarget->setChecked(true);
            m_target->setEnabled(true);
            m_target->setDate(*goal->targetDate);
        }
    }
    connect(m_hasTarget, &QCheckBox::toggled, m_target, &QWidget::setEnabled);

    m_error = label(QString(), "error", this);
    addFooter(this, root, m_error, [this]() { onSave(); });
    resize(540, sizeHint().height());
    m_title->setFocus();
    m_title->selectAll();
}

GoalInput GoalDialog::input() const
{
    GoalInput result;
    result.title = m_title->text().trimmed();
    result.description = m_description->toPlainText().trimmed();
    result.status = static_cast<GoalStatus>(m_status->currentData().toInt());
    if (m_hasTarget->isChecked()) {
        result.targetDate = m_target->date();
    }
    return result;
}

void GoalDialog::onSave()
{
    const GoalInput value = input();
    const QString error = validation::validateGoalInput(value);
    if (!error.isEmpty()) {
        showError(m_error, error);
        return;
    }
    accept();
}

// ---------------------------------------------------------------------------
// PlanDialog
// ---------------------------------------------------------------------------

PlanDialog::PlanDialog(QWidget* parent, Clock& clock, const QList<Goal>& goals, const std::optional<Plan>& plan,
                       const std::optional<Id>& presetGoalId)
    : QDialog(parent)
{
    QVBoxLayout* root = nullptr;
    setupDialog(this, plan.has_value() ? QStringLiteral("Edit plan") : QStringLiteral("New plan"), root);

    auto* grid = makeForm(this);
    m_title = new QLineEdit(this);
    m_title->setObjectName(QStringLiteral("planTitleEdit"));
    m_title->setPlaceholderText(QStringLiteral("e.g. Book a venue for the celebration"));
    m_title->setMaxLength(validation::kMaxTitleLength);
    m_details = new QPlainTextEdit(this);
    m_details->setObjectName(QStringLiteral("planDetailsEdit"));
    m_details->setPlaceholderText(QStringLiteral("Add the details that will help future-you follow through."));
    m_details->setFixedHeight(96);

    m_goal = new QComboBox(this);
    m_goal->setObjectName(QStringLiteral("planGoalCombo"));
    m_goal->addItem(QStringLiteral("No goal"), QString());
    for (const Goal& goal : goals) {
        m_goal->addItem(goal.title, goal.id);
    }

    m_hasSchedule = new QCheckBox(QStringLiteral("Schedule this plan"), this);
    m_hasSchedule->setObjectName(QStringLiteral("planHasScheduleCheck"));
    m_schedule = new QDateTimeEdit(this);
    m_schedule->setObjectName(QStringLiteral("planScheduleEdit"));
    m_schedule->setCalendarPopup(true);
    m_schedule->setDisplayFormat(QStringLiteral("MMM d, yyyy h:mm AP"));
    m_schedule->setDateTime(QDateTime(clock.nowUtc().toLocalTime().date().addDays(1), QTime(9, 0)));
    m_schedule->setEnabled(false);

    m_status = new QComboBox(this);
    m_status->setObjectName(QStringLiteral("planStatusCombo"));
    for (PlanStatus s : {PlanStatus::Planned, PlanStatus::InProgress, PlanStatus::Done, PlanStatus::Cancelled}) {
        m_status->addItem(planStatusLabel(s), static_cast<int>(s));
    }

    int row = 0;
    row = addField(grid, row, QStringLiteral("Title"), m_title, this);
    row = addField(grid, row, QStringLiteral("Details"), m_details, this);
    row = addField(grid, row, QStringLiteral("Goal"), m_goal, this);
    addOptionRow(grid, row++, m_hasSchedule, this);
    row = addField(grid, row, QStringLiteral("When"), m_schedule, this);
    row = addField(grid, row, QStringLiteral("Status"), m_status, this);
    root->addLayout(grid);

    if (plan.has_value()) {
        m_title->setText(plan->title);
        m_details->setPlainText(plan->details);
        if (plan->goalId.has_value()) {
            const int index = m_goal->findData(*plan->goalId);
            if (index >= 0) m_goal->setCurrentIndex(index);
        }
        if (plan->plannedForUtc.has_value()) {
            m_hasSchedule->setChecked(true);
            m_schedule->setEnabled(true);
            m_schedule->setDateTime(plan->plannedForUtc->toLocalTime());
        }
        m_status->setCurrentIndex(std::max(0, m_status->findData(static_cast<int>(plan->status))));
    } else if (presetGoalId.has_value()) {
        const int index = m_goal->findData(*presetGoalId);
        if (index >= 0) m_goal->setCurrentIndex(index);
    }
    connect(m_hasSchedule, &QCheckBox::toggled, m_schedule, &QWidget::setEnabled);

    m_error = label(QString(), "error", this);
    addFooter(this, root, m_error, [this]() { onSave(); });
    resize(560, sizeHint().height());
    m_title->setFocus();
}

PlanInput PlanDialog::input() const
{
    PlanInput result;
    result.title = m_title->text().trimmed();
    result.details = m_details->toPlainText().trimmed();
    const Id goalId = m_goal->currentData().toString();
    if (!goalId.isEmpty()) {
        result.goalId = goalId;
    }
    if (m_hasSchedule->isChecked()) {
        result.plannedForUtc = m_schedule->dateTime().toUTC();
    }
    result.status = static_cast<PlanStatus>(m_status->currentData().toInt());
    return result;
}

void PlanDialog::onSave()
{
    const PlanInput value = input();
    const QString error = validation::validatePlanInput(value);
    if (!error.isEmpty()) {
        showError(m_error, error);
        return;
    }
    accept();
}

// ---------------------------------------------------------------------------
// ProgressDialog
// ---------------------------------------------------------------------------

ProgressDialog::ProgressDialog(QWidget* parent, const QDate& defaultDate, const std::optional<ProgressEntry>& entry)
    : QDialog(parent)
{
    QVBoxLayout* root = nullptr;
    setupDialog(this, entry.has_value() ? QStringLiteral("Edit progress update") : QStringLiteral("Add progress update"), root, 580);

    auto* grid = makeForm(this);
    m_date = new QDateEdit(this);
    m_date->setObjectName(QStringLiteral("progressDateEdit"));
    m_date->setCalendarPopup(true);
    m_date->setDisplayFormat(QStringLiteral("MMM d, yyyy"));
    m_date->setDate(entry.has_value() ? entry->entryDate : (defaultDate.isValid() ? defaultDate : QDate::currentDate()));

    auto makeEdit = [this](const QString& name, const QString& placeholder) {
        auto* edit = new QPlainTextEdit(this);
        edit->setObjectName(name);
        edit->setPlaceholderText(placeholder);
        edit->setFixedHeight(72);
        return edit;
    };
    m_summary = makeEdit(QStringLiteral("progressSummaryEdit"), QStringLiteral("What happened since last time?"));
    m_improved = makeEdit(QStringLiteral("progressImprovedEdit"), QStringLiteral("What got better? (optional)"));
    m_achieved = makeEdit(QStringLiteral("progressAchievedEdit"), QStringLiteral("What did you achieve? (optional)"));
    m_nextStep = makeEdit(QStringLiteral("progressNextStepEdit"), QStringLiteral("What is the next concrete step? (optional)"));

    int row = 0;
    row = addField(grid, row, QStringLiteral("Date"), m_date, this);
    row = addField(grid, row, QStringLiteral("Summary"), m_summary, this);
    row = addField(grid, row, QStringLiteral("Improved"), m_improved, this);
    row = addField(grid, row, QStringLiteral("Achieved"), m_achieved, this);
    row = addField(grid, row, QStringLiteral("Next step"), m_nextStep, this);
    root->addLayout(grid);

    if (entry.has_value()) {
        m_summary->setPlainText(entry->summary);
        m_improved->setPlainText(entry->improved);
        m_achieved->setPlainText(entry->achieved);
        m_nextStep->setPlainText(entry->nextStep);
    }

    m_error = label(QString(), "error", this);
    addFooter(this, root, m_error, [this]() { onSave(); }, QStringLiteral("Save update"));
    resize(580, sizeHint().height());
    m_summary->setFocus();
}

ProgressInput ProgressDialog::input() const
{
    ProgressInput result;
    result.entryDate = m_date->date();
    result.summary = m_summary->toPlainText().trimmed();
    result.improved = m_improved->toPlainText().trimmed();
    result.achieved = m_achieved->toPlainText().trimmed();
    result.nextStep = m_nextStep->toPlainText().trimmed();
    return result;
}

void ProgressDialog::onSave()
{
    const ProgressInput value = input();
    const QString error = validation::validateProgressInput(value);
    if (!error.isEmpty()) {
        showError(m_error, error);
        return;
    }
    accept();
}

// ---------------------------------------------------------------------------
// NoteDialog
// ---------------------------------------------------------------------------

NoteDialog::NoteDialog(QWidget* parent, const QList<Goal>& goals, const std::optional<Note>& note,
                       const std::optional<Id>& presetGoalId)
    : QDialog(parent)
{
    QVBoxLayout* root = nullptr;
    setupDialog(this, note.has_value() ? QStringLiteral("Edit note") : QStringLiteral("New note"), root, 820);

    auto* topGrid = makeForm(this);
    m_title = new QLineEdit(this);
    m_title->setObjectName(QStringLiteral("noteTitleEdit"));
    m_title->setPlaceholderText(QStringLiteral("A clear, specific title"));
    m_title->setMaxLength(validation::kMaxTitleLength);
    m_tags = new QLineEdit(this);
    m_tags->setObjectName(QStringLiteral("noteTagsEdit"));
    m_tags->setPlaceholderText(QStringLiteral("comma, separated, tags"));
    m_goal = new QComboBox(this);
    m_goal->setObjectName(QStringLiteral("noteGoalCombo"));
    m_goal->addItem(QStringLiteral("No goal"), QString());
    for (const Goal& goal : goals) {
        m_goal->addItem(goal.title, goal.id);
    }
    int row = 0;
    row = addField(topGrid, row, QStringLiteral("Title"), m_title, this);
    row = addField(topGrid, row, QStringLiteral("Tags"), m_tags, this);
    row = addField(topGrid, row, QStringLiteral("Goal"), m_goal, this);
    root->addLayout(topGrid);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    auto* editorColumn = new QWidget(splitter);
    editorColumn->setObjectName(QStringLiteral("transparent"));
    auto* editorLayout = new QVBoxLayout(editorColumn);
    editorLayout->setContentsMargins(0, 0, 6, 0);
    editorLayout->setSpacing(6);
    editorLayout->addWidget(label(QStringLiteral("Write (Markdown)"), "fieldLabel", editorColumn));
    m_body = new QPlainTextEdit(editorColumn);
    m_body->setObjectName(QStringLiteral("noteBodyEdit"));
    m_body->setPlaceholderText(QStringLiteral("# Heading\n\nWrite freely. Use **bold**, lists, links, and code."));
    editorLayout->addWidget(m_body, 1);

    auto* previewColumn = new QWidget(splitter);
    previewColumn->setObjectName(QStringLiteral("transparent"));
    auto* previewLayout = new QVBoxLayout(previewColumn);
    previewLayout->setContentsMargins(6, 0, 0, 0);
    previewLayout->setSpacing(6);
    previewLayout->addWidget(label(QStringLiteral("Preview"), "fieldLabel", previewColumn));
    m_preview = new QTextBrowser(previewColumn);
    m_preview->setObjectName(QStringLiteral("notePreview"));
    m_preview->setOpenExternalLinks(true);
    m_preview->setFrameShape(QFrame::NoFrame);
    m_preview->setStyleSheet(QStringLiteral(
        "QTextBrowser { background: #FBFAF7; border: 1px solid #E5E1D8; border-radius: 8px; padding: 10px; }"));
    previewLayout->addWidget(m_preview, 1);
    splitter->addWidget(editorColumn);
    splitter->addWidget(previewColumn);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({400, 400});
    root->addWidget(splitter, 1);

    if (note.has_value()) {
        m_title->setText(note->title);
        m_tags->setText(note->tags.join(QStringLiteral(", ")));
        m_body->setPlainText(note->bodyMarkdown);
        if (note->goalId.has_value()) {
            const int index = m_goal->findData(*note->goalId);
            if (index >= 0) m_goal->setCurrentIndex(index);
        }
    } else if (presetGoalId.has_value()) {
        const int index = m_goal->findData(*presetGoalId);
        if (index >= 0) m_goal->setCurrentIndex(index);
    }

    auto* previewTimer = new QTimer(this);
    previewTimer->setSingleShot(true);
    previewTimer->setInterval(100);
    connect(previewTimer, &QTimer::timeout, this, [this]() { updatePreview(); });
    connect(m_body, &QPlainTextEdit::textChanged, previewTimer, [previewTimer]() { previewTimer->start(); });
    updatePreview();

    m_error = label(QString(), "error", this);
    addFooter(this, root, m_error, [this]() { onSave(); });
    resize(860, 660);
    m_title->setFocus();
}

NoteInput NoteDialog::input() const
{
    NoteInput result;
    result.title = m_title->text().trimmed();
    result.bodyMarkdown = m_body->toPlainText().trimmed();
    result.tags = m_tags->text().split(QLatin1Char(','), Qt::KeepEmptyParts);
    const Id goalId = m_goal->currentData().toString();
    if (!goalId.isEmpty()) {
        result.goalId = goalId;
    }
    return result;
}

void NoteDialog::onSave()
{
    const NoteInput value = input();
    const QString error = validation::validateNoteInput(value);
    if (!error.isEmpty()) {
        showError(m_error, error);
        return;
    }
    accept();
}

void NoteDialog::updatePreview()
{
    m_preview->setHtml(markdownToHtml(m_body->toPlainText()));
}

// ---------------------------------------------------------------------------
// TemplateEditorDialog
// ---------------------------------------------------------------------------

TemplateEditorDialog::TemplateEditorDialog(QWidget* parent, const std::optional<Checklist>& checklistTemplate,
                                           const QList<ChecklistItem>& items)
    : QDialog(parent)
{
    QVBoxLayout* root = nullptr;
    setupDialog(this, checklistTemplate.has_value() ? QStringLiteral("Edit checklist template")
                                                    : QStringLiteral("New checklist template"),
                 root, 600);
    root->addWidget(label(QStringLiteral("Templates are reusable step lists. Copy one into any goal or plan when you need it."),
                          "muted", this));

    auto* grid = makeForm(this);
    m_title = new QLineEdit(this);
    m_title->setObjectName(QStringLiteral("templateTitleEdit"));
    m_title->setPlaceholderText(QStringLiteral("e.g. Weekly review"));
    m_title->setMaxLength(validation::kMaxTitleLength);
    m_description = new QPlainTextEdit(this);
    m_description->setObjectName(QStringLiteral("templateDescriptionEdit"));
    m_description->setPlaceholderText(QStringLiteral("When should this template be used? (optional)"));
    m_description->setFixedHeight(72);
    m_tags = new QLineEdit(this);
    m_tags->setObjectName(QStringLiteral("templateTagsEdit"));
    m_tags->setPlaceholderText(QStringLiteral("comma, separated, tags"));
    m_items = new QPlainTextEdit(this);
    m_items->setObjectName(QStringLiteral("templateItemsEdit"));
    m_items->setPlaceholderText(QStringLiteral("One step per line, for example:\nClear inbox\nReview next week's calendar\nChoose top three priorities"));
    m_items->setMinimumHeight(150);

    int row = 0;
    row = addField(grid, row, QStringLiteral("Title"), m_title, this);
    row = addField(grid, row, QStringLiteral("Description"), m_description, this);
    row = addField(grid, row, QStringLiteral("Tags"), m_tags, this);
    row = addField(grid, row, QStringLiteral("Steps"), m_items, this);
    root->addLayout(grid);
    root->addWidget(label(QStringLiteral("Steps are saved in the order you write them. Each step must be 500 characters or fewer."),
                          "meta", this));

    if (checklistTemplate.has_value()) {
        m_title->setText(checklistTemplate->title);
        m_description->setPlainText(checklistTemplate->description);
        m_tags->setText(checklistTemplate->tags.join(QStringLiteral(", ")));
    }
    QStringList lines;
    for (const ChecklistItem& item : items) {
        lines.append(item.text);
    }
    if (!lines.isEmpty()) {
        m_items->setPlainText(lines.join(QLatin1Char('\n')));
    }

    m_error = label(QString(), "error", this);
    addFooter(this, root, m_error, [this]() { onSave(); });
    resize(620, 620);
    m_title->setFocus();
}

ChecklistInput TemplateEditorDialog::input() const
{
    ChecklistInput result;
    result.title = m_title->text().trimmed();
    result.description = m_description->toPlainText().trimmed();
    result.tags = m_tags->text().split(QLatin1Char(','), Qt::KeepEmptyParts);
    return result;
}

QStringList TemplateEditorDialog::itemTexts() const
{
    QStringList result;
    const QStringList lines = m_items->toPlainText().split(QLatin1Char('\n'), Qt::KeepEmptyParts);
    for (const QString& line : lines) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            result.append(trimmed);
        }
    }
    return result;
}

void TemplateEditorDialog::onSave()
{
    const ChecklistInput value = input();
    QString error = validation::validateChecklistInput(value);
    if (error.isEmpty()) {
        const Result<QStringList> tags = validation::normalizeTags(value.tags);
        if (!tags.ok()) error = tags.error;
    }
    if (error.isEmpty()) {
        const QStringList items = itemTexts();
        for (const QString& item : items) {
            const QString itemError = validation::validateChecklistItemText(item);
            if (!itemError.isEmpty()) {
                error = itemError;
                break;
            }
        }
    }
    if (!error.isEmpty()) {
        showError(m_error, error);
        return;
    }
    accept();
}

// ---------------------------------------------------------------------------
// ChecklistMetaDialog
// ---------------------------------------------------------------------------

ChecklistMetaDialog::ChecklistMetaDialog(QWidget* parent, const std::optional<Checklist>& checklist)
    : QDialog(parent)
{
    QVBoxLayout* root = nullptr;
    setupDialog(this, checklist.has_value() ? QStringLiteral("Edit checklist") : QStringLiteral("New checklist"), root, 520);

    auto* grid = makeForm(this);
    m_title = new QLineEdit(this);
    m_title->setObjectName(QStringLiteral("checklistTitleEdit"));
    m_title->setPlaceholderText(QStringLiteral("e.g. Packing list"));
    m_title->setMaxLength(validation::kMaxTitleLength);
    m_description = new QPlainTextEdit(this);
    m_description->setObjectName(QStringLiteral("checklistDescriptionEdit"));
    m_description->setPlaceholderText(QStringLiteral("What is this checklist for? (optional)"));
    m_description->setFixedHeight(84);
    int row = 0;
    row = addField(grid, row, QStringLiteral("Title"), m_title, this);
    row = addField(grid, row, QStringLiteral("Description"), m_description, this);
    root->addLayout(grid);

    if (checklist.has_value()) {
        m_title->setText(checklist->title);
        m_description->setPlainText(checklist->description);
    }

    m_error = label(QString(), "error", this);
    addFooter(this, root, m_error, [this]() { onSave(); });
    resize(520, sizeHint().height());
    m_title->setFocus();
}

ChecklistInput ChecklistMetaDialog::input() const
{
    ChecklistInput result;
    result.title = m_title->text().trimmed();
    result.description = m_description->toPlainText().trimmed();
    return result;
}

void ChecklistMetaDialog::onSave()
{
    const ChecklistInput value = input();
    const QString error = validation::validateChecklistInput(value);
    if (!error.isEmpty()) {
        showError(m_error, error);
        return;
    }
    accept();
}

// ---------------------------------------------------------------------------
// TemplatePickerDialog
// ---------------------------------------------------------------------------

TemplatePickerDialog::TemplatePickerDialog(QWidget* parent, ChecklistService& service, const QString& targetDescription)
    : QDialog(parent)
    , m_service(service)
    , m_targetDescription(targetDescription)
{
    setWindowTitle(QStringLiteral("Use a checklist template"));
    setModal(true);
    setMinimumSize(600, 560);
    resize(620, 600);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 20);
    root->setSpacing(10);
    auto* heading = new QLabel(QStringLiteral("Use a checklist template"), this);
    heading->setStyleSheet(QStringLiteral("font-size: 20px; font-weight: 700; color: #1F2A30;"));
    root->addWidget(heading);
    QLabel* subtitle = wrapLabel(
        QStringLiteral("Choose a template to copy into %1. You can edit the copy afterward.").arg(m_targetDescription),
        "muted", this);
    root->addWidget(subtitle);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_listHost = new QWidget(scroll);
    m_listHost->setObjectName(QStringLiteral("pageScrollContents"));
    scroll->setWidget(m_listHost);
    root->addWidget(scroll, 1);

    auto* footer = new QHBoxLayout();
    footer->addStretch(1);
    auto* close = button(QStringLiteral("Cancel"), "secondary", {}, this);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    footer->addWidget(close);
    root->addLayout(footer);

    populate();
}

void TemplatePickerDialog::populate()
{
    auto* layout = new QVBoxLayout(m_listHost);
    layout->setContentsMargins(0, 4, 6, 4);
    layout->setSpacing(10);

    const Result<QList<Checklist>> templates = m_service.listTemplates();
    if (!templates.ok()) {
        layout->addWidget(wrapLabel(templates.error, "error", m_listHost));
        return;
    }
    if (templates.value.isEmpty()) {
        layout->addWidget(emptyState(QStringLiteral("checklist"), QStringLiteral("No templates yet"),
                                     QStringLiteral("Create a checklist template in Library → Checklists, then come back to use it."),
                                     {}, {}, m_listHost));
        layout->addStretch(1);
        return;
    }

    for (const Checklist& checklist : templates.value) {
        auto* cardWidget = new ClickableFrame(m_listHost);
        cardWidget->setObjectName(QStringLiteral("clickableCard"));
        cardWidget->setAccessibleName(QStringLiteral("Use template %1").arg(checklist.title));
        auto* cardLayout = new QVBoxLayout(cardWidget);
        cardLayout->setContentsMargins(14, 12, 14, 12);
        cardLayout->setSpacing(6);

        const Result<QList<ChecklistItem>> items = m_service.items(checklist.id);
        const int itemCount = items.ok() ? static_cast<int>(items.value.size()) : 0;

        auto* header = new QHBoxLayout();
        header->setSpacing(8);
        header->addWidget(label(checklist.title, "cardTitle", cardWidget), 1);
        header->addWidget(badge(itemCount == 1 ? QStringLiteral("1 step") : QStringLiteral("%1 steps").arg(itemCount),
                                "neutral", cardWidget));
        cardLayout->addLayout(header);

        if (!checklist.description.isEmpty()) {
            cardLayout->addWidget(wrapLabel(checklist.description, "muted", cardWidget));
        }
        if (!checklist.tags.isEmpty()) {
            auto* tagsRow = new QHBoxLayout();
            tagsRow->setSpacing(5);
            for (const QString& tag : checklist.tags) {
                tagsRow->addWidget(label(QStringLiteral("#") + tag, "tag", cardWidget));
            }
            tagsRow->addStretch(1);
            cardLayout->addLayout(tagsRow);
        }
        if (items.ok() && !items.value.isEmpty()) {
            auto* itemsBox = new QVBoxLayout();
            itemsBox->setSpacing(2);
            int shown = 0;
            for (const ChecklistItem& item : items.value) {
                if (shown >= 3) break;
                QLabel* line = label(QStringLiteral("• ") + validation::truncated(item.text, 90), "meta", cardWidget);
                itemsBox->addWidget(line);
                ++shown;
            }
            if (itemCount > shown) {
                itemsBox->addWidget(label(QStringLiteral("+ %1 more").arg(itemCount - shown), "meta", cardWidget));
            }
            cardLayout->addLayout(itemsBox);
        }

        const Id templateId = checklist.id;
        cardWidget->setOnClick([this, templateId]() {
            m_selectedId = templateId;
            accept();
        });
        layout->addWidget(cardWidget);
    }
    layout->addStretch(1);
}

// ---------------------------------------------------------------------------
// ReminderDialog
// ---------------------------------------------------------------------------

ReminderDialog::ReminderDialog(QWidget* parent, Clock& clock, const QList<ReminderLinkOption>& links,
                               const std::optional<Reminder>& reminder)
    : QDialog(parent)
    , m_links(links)
    , m_original(reminder)
{
    QVBoxLayout* root = nullptr;
    setupDialog(this, reminder.has_value() ? QStringLiteral("Edit reminder") : QStringLiteral("New reminder"), root, 580);
    if (reminder.has_value() && reminder->status == ReminderStatus::Fired) {
        root->addWidget(wrapLabel(QStringLiteral("This reminder is due now. Leave the schedule unchanged to keep it in your due list, or set a new schedule to reschedule it."),
                                  "body", this));
    }

    auto* grid = makeForm(this);
    m_title = new QLineEdit(this);
    m_title->setObjectName(QStringLiteral("reminderTitleEdit"));
    m_title->setPlaceholderText(QStringLiteral("e.g. Morning planning"));
    m_title->setMaxLength(validation::kMaxTitleLength);
    m_notes = new QPlainTextEdit(this);
    m_notes->setObjectName(QStringLiteral("reminderNotesEdit"));
    m_notes->setPlaceholderText(QStringLiteral("Anything you want future-you to see when this goes off. (optional)"));
    m_notes->setFixedHeight(72);

    m_link = new QComboBox(this);
    m_link->setObjectName(QStringLiteral("reminderLinkCombo"));
    m_link->addItem(QStringLiteral("No link"), 0);
    for (int i = 0; i < static_cast<int>(m_links.size()); ++i) {
        m_link->addItem(m_links.at(i).label, i + 1);
    }

    QDate defaultDate;
    QTime defaultTime;
    if (m_original.has_value()) {
        defaultDate = m_original->anchorDate;
        defaultTime = m_original->anchorTime;
    } else {
        const QDateTime suggested = clock.nowUtc().toLocalTime().addSecs(3600);
        defaultDate = suggested.date();
        defaultTime = QTime(suggested.time().hour(), 0, 0);
    }

    m_date = new QDateEdit(this);
    m_date->setObjectName(QStringLiteral("reminderDateEdit"));
    m_date->setCalendarPopup(true);
    m_date->setDisplayFormat(QStringLiteral("MMM d, yyyy"));
    m_date->setDate(defaultDate);

    m_time = new QTimeEdit(this);
    m_time->setObjectName(QStringLiteral("reminderTimeEdit"));
    m_time->setDisplayFormat(QStringLiteral("h:mm AP"));
    m_time->setTime(defaultTime);

    m_timezone = new QComboBox(this);
    m_timezone->setObjectName(QStringLiteral("reminderTimezoneCombo"));
    const QByteArray localId = QTimeZone::systemTimeZoneId();
    m_timezone->addItem(QStringLiteral("Local time — %1").arg(QString::fromUtf8(localId)), localId);
    QList<QByteArray> zoneIds = QTimeZone::availableTimeZoneIds();
    std::sort(zoneIds.begin(), zoneIds.end());
    for (const QByteArray& zoneId : zoneIds) {
        if (zoneId == localId) continue;
        m_timezone->addItem(QString::fromUtf8(zoneId), zoneId);
    }
    const QByteArray activeZone = m_original.has_value() ? m_original->timezoneId : localId;
    int zoneIndex = m_timezone->findData(activeZone);
    if (zoneIndex < 0) {
        m_timezone->addItem(QString::fromUtf8(activeZone), activeZone);
        zoneIndex = m_timezone->count() - 1;
    }
    m_timezone->setCurrentIndex(zoneIndex);

    m_recurrence = new QComboBox(this);
    m_recurrence->setObjectName(QStringLiteral("reminderRecurrenceCombo"));
    for (Recurrence r : {Recurrence::None, Recurrence::Daily, Recurrence::Weekly, Recurrence::Monthly}) {
        m_recurrence->addItem(recurrenceLabel(r), static_cast<int>(r));
    }

    int row = 0;
    row = addField(grid, row, QStringLiteral("Title"), m_title, this);
    row = addField(grid, row, QStringLiteral("Notes"), m_notes, this);
    row = addField(grid, row, QStringLiteral("Link"), m_link, this);
    row = addField(grid, row, QStringLiteral("Date"), m_date, this);
    row = addField(grid, row, QStringLiteral("Time"), m_time, this);
    row = addField(grid, row, QStringLiteral("Timezone"), m_timezone, this);
    row = addField(grid, row, QStringLiteral("Repeat"), m_recurrence, this);
    root->addLayout(grid);
    root->addWidget(wrapLabel(QStringLiteral("Recurring reminders stay anchored to this local time and timezone, including across daylight-saving changes. If the app is closed at the scheduled time, the reminder waits in Due now at your next launch."),
                              "body", this));

    if (m_original.has_value()) {
        m_title->setText(m_original->title);
        m_notes->setPlainText(m_original->notes);
        const int recurrenceIndex = m_recurrence->findData(static_cast<int>(m_original->recurrence));
        if (recurrenceIndex >= 0) m_recurrence->setCurrentIndex(recurrenceIndex);
        ReminderLinkOption::Kind kind = ReminderLinkOption::Kind::None;
        Id linkedId;
        if (m_original->goalId.has_value()) {
            kind = ReminderLinkOption::Kind::Goal;
            linkedId = *m_original->goalId;
        } else if (m_original->planId.has_value()) {
            kind = ReminderLinkOption::Kind::Plan;
            linkedId = *m_original->planId;
        } else if (m_original->checklistItemId.has_value()) {
            kind = ReminderLinkOption::Kind::ChecklistItem;
            linkedId = *m_original->checklistItemId;
        }
        for (int i = 0; i < static_cast<int>(m_links.size()); ++i) {
            if (m_links.at(i).kind == kind && m_links.at(i).id == linkedId) {
                m_link->setCurrentIndex(i + 1);
                break;
            }
        }
    }

    m_error = label(QString(), "error", this);
    addFooter(this, root, m_error, [this]() { onSave(); });
    resize(600, sizeHint().height());
    m_title->setFocus();
    m_title->selectAll();
}

ReminderDetailsInput ReminderDialog::details() const
{
    ReminderDetailsInput result;
    result.title = m_title->text().trimmed();
    result.notes = m_notes->toPlainText().trimmed();
    const int selected = m_link->currentIndex();
    if (selected > 0) {
        const ReminderLinkOption& option = m_links.at(selected - 1);
        switch (option.kind) {
        case ReminderLinkOption::Kind::Goal: result.goalId = option.id; break;
        case ReminderLinkOption::Kind::Plan: result.planId = option.id; break;
        case ReminderLinkOption::Kind::ChecklistItem: result.checklistItemId = option.id; break;
        case ReminderLinkOption::Kind::None: break;
        }
    }
    return result;
}

ReminderScheduleInput ReminderDialog::schedule() const
{
    ReminderScheduleInput result;
    result.anchorDate = m_date->date();
    result.anchorTime = QTime(m_time->time().hour(), m_time->time().minute(), m_time->time().second());
    result.timezoneId = m_timezone->currentData().toByteArray();
    result.recurrence = static_cast<Recurrence>(m_recurrence->currentData().toInt());
    return result;
}

ReminderInput ReminderDialog::input() const
{
    return ReminderInput{details(), schedule()};
}

bool ReminderDialog::scheduleChanged() const
{
    if (!m_original.has_value()) {
        return true;
    }
    const ReminderScheduleInput value = schedule();
    const QTime originalTime(m_original->anchorTime.hour(), m_original->anchorTime.minute(), m_original->anchorTime.second());
    return value.anchorDate != m_original->anchorDate
        || value.anchorTime != originalTime
        || value.timezoneId != m_original->timezoneId
        || value.recurrence != m_original->recurrence;
}

void ReminderDialog::onSave()
{
    QString error = validation::validateReminderDetailsInput(details());
    if (error.isEmpty()) {
        error = validation::validateReminderScheduleInput(schedule());
    }
    if (!error.isEmpty()) {
        showError(m_error, error);
        return;
    }
    accept();
}

} // namespace ork::ui
