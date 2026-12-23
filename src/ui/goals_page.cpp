#include "ui/goals_page.h"

#include "platform/clock.h"

#include "domain/validation.h"
#include "ui/checklist_card.h"
#include "ui/dialogs.h"
#include "ui/format_utils.h"
#include "ui/icons.h"
#include "ui/theme.h"

#include <QDate>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace ork::ui {

namespace {

const char* goalTone(GoalStatus status)
{
    switch (status) {
    case GoalStatus::Active: return "accent";
    case GoalStatus::Achieved: return "accent";
    case GoalStatus::Paused: return "warning";
    case GoalStatus::Archived: return "neutral";
    }
    return "neutral";
}

const char* planTone(PlanStatus status)
{
    switch (status) {
    case PlanStatus::Planned: return "neutral";
    case PlanStatus::InProgress: return "accent";
    case PlanStatus::Done: return "accent";
    case PlanStatus::Cancelled: return "neutral";
    }
    return "neutral";
}

QString percentText(int done, int total)
{
    if (total <= 0) return QStringLiteral("0%");
    return QStringLiteral("%1%").arg(qRound(100.0 * static_cast<double>(done) / static_cast<double>(total)));
}

QProgressBar* progressBar(int done, int total, QWidget* parent)
{
    auto* bar = new QProgressBar(parent);
    bar->setTextVisible(false);
    bar->setFixedHeight(8);
    bar->setMinimum(0);
    bar->setMaximum(100);
    bar->setValue(total > 0 ? qRound(100.0 * static_cast<double>(done) / static_cast<double>(total)) : 0);
    bar->setAccessibleName(QStringLiteral("%1 of %2 complete").arg(done).arg(total));
    return bar;
}

QString analysisText(const GoalSummary& summary, const QList<ProgressEntry>& entries)
{
    if (summary.plansTotal == 0 && summary.checklistItemsTotal == 0 && summary.progressCount == 0) {
        return QStringLiteral("No activity yet. Break this goal into a plan or a short checklist, then add a progress update when you have something to report.");
    }
    QStringList parts;
    if (summary.plansTotal > 0) {
        parts.append(QStringLiteral("Plans: %1 of %2 done (%3).")
                         .arg(summary.plansDone).arg(summary.plansTotal)
                         .arg(percentText(summary.plansDone, summary.plansTotal)));
    }
    if (summary.checklistItemsTotal > 0) {
        parts.append(QStringLiteral("Checklist steps: %1 of %2 done (%3).")
                         .arg(summary.checklistItemsDone).arg(summary.checklistItemsTotal)
                         .arg(percentText(summary.checklistItemsDone, summary.checklistItemsTotal)));
    }
    if (summary.latestProgressDate.has_value()) {
        parts.append(QStringLiteral("Last check-in: %1.").arg(fmt::shortDate(*summary.latestProgressDate)));
    }
    if (!entries.isEmpty() && !entries.first().nextStep.trimmed().isEmpty()) {
        parts.append(QStringLiteral("Next step you noted: ") + validation::truncated(entries.first().nextStep.trimmed(), 140));
    }
    const int actionsDone = summary.plansDone + summary.checklistItemsDone;
    if (actionsDone > 0) {
        parts.append(QStringLiteral("There is visible movement — keep the next step small and specific."));
    } else if (summary.progressCount > 0) {
        parts.append(QStringLiteral("You are reflecting regularly. Turn the next step into a plan or checklist item to build momentum."));
    } else {
        parts.append(QStringLiteral("Nothing is marked done yet. Start with the smallest step you can finish today."));
    }
    return parts.join(QLatin1Char(' '));
}

} // namespace

GoalsPage::GoalsPage(GoalService& goalService, PlanService& planService, ChecklistService& checklistService,
                     LibraryService& libraryService, Clock& clock, QWidget* parent)
    : QWidget(parent)
    , m_goalService(goalService)
    , m_planService(planService)
    , m_checklistService(checklistService)
    , m_libraryService(libraryService)
    , m_clock(clock)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_stack = new QStackedWidget(this);
    root->addWidget(m_stack);

    auto* listPage = new QWidget(m_stack);
    m_listCanvas = makePageCanvas(listPage);
    m_stack->addWidget(listPage);

    auto* detailPage = new QWidget(m_stack);
    m_detailCanvas = makePageCanvas(detailPage);
    m_stack->addWidget(detailPage);

    refresh();
}

QList<Goal> GoalsPage::allGoals() const
{
    const Result<QList<Goal>> goals = m_goalService.list();
    return goals.ok() ? goals.value : QList<Goal>{};
}

void GoalsPage::refresh()
{
    if (!m_currentGoalId.isEmpty()) {
        buildDetail();
    } else {
        buildList();
    }
}

void GoalsPage::showGoal(const Id& goalId)
{
    m_currentGoalId = goalId;
    buildDetail();
    m_detailCanvas.scroll->verticalScrollBar()->setValue(0);
}

void GoalsPage::beginCreateGoal()
{
    GoalDialog dialog(this, m_clock);
    if (dialog.exec() != QDialog::Accepted) return;
    const Result<Id> created = m_goalService.create(dialog.input());
    if (!created.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not create the goal"), created.error);
        return;
    }
    m_currentGoalId = created.value;
    buildDetail();
    m_detailCanvas.scroll->verticalScrollBar()->setValue(0);
    emit dataChanged();
}

void GoalsPage::buildList()
{
    m_stack->setCurrentIndex(0);
    clearLayout(m_listCanvas.layout);

    auto* header = new QHBoxLayout();
    header->setSpacing(12);
    auto* heading = new QVBoxLayout();
    heading->setSpacing(4);
    heading->addWidget(label(QStringLiteral("Goals"), "pageTitle", m_listCanvas.content));
    heading->addWidget(wrapLabel(QStringLiteral("Longer-term outcomes worth returning to. Track the plans, steps, and check-ins that move them forward."),
                             "pageSubtitle", m_listCanvas.content));
    header->addLayout(heading, 1);
    QPushButton* newGoal = button(QStringLiteral("New goal"), "primary", QStringLiteral("plus"), m_listCanvas.content);
    newGoal->setObjectName(QStringLiteral("newGoalButton"));
    connect(newGoal, &QPushButton::clicked, this, &GoalsPage::beginCreateGoal);
    header->addWidget(newGoal, 0, Qt::AlignVCenter);
    m_listCanvas.layout->addLayout(header);

    const Result<QList<Goal>> listed = m_goalService.list();
    if (!listed.ok()) {
        m_listCanvas.layout->addWidget(wrapLabel(listed.error, "error", m_listCanvas.content));
        return;
    }
    const QList<Goal>& all = listed.value;

    auto* filters = new QHBoxLayout();
    filters->setSpacing(6);
    const QList<QPair<QString, QString>> filterOptions = {
        {QStringLiteral("all"), QStringLiteral("All")},
        {QStringLiteral("active"), QStringLiteral("Active")},
        {QStringLiteral("achieved"), QStringLiteral("Achieved")},
        {QStringLiteral("paused"), QStringLiteral("Paused")},
        {QStringLiteral("archived"), QStringLiteral("Archived")},
    };
    for (const auto& option : filterOptions) {
        auto* chip = new QPushButton(option.second, m_listCanvas.content);
        chip->setCheckable(true);
        chip->setChecked(m_filterKey == option.first);
        chip->setCursor(Qt::PointingHandCursor);
        chip->setProperty("role", QStringLiteral("chip"));
        chip->setAccessibleName(QStringLiteral("Show %1 goals").arg(option.second.toLower()));
        const QString key = option.first;
        connect(chip, &QPushButton::clicked, this, [this, key]() {
            m_filterKey = key;
            buildList();
        });
        filters->addWidget(chip);
    }
    filters->addStretch(1);
    m_listCanvas.layout->addLayout(filters);

    QList<Goal> visible;
    for (const Goal& goal : all) {
        if (m_filterKey == QStringLiteral("all") || goalStatusKey(goal.status) == m_filterKey) {
            visible.append(goal);
        }
    }
    if (visible.isEmpty()) {
        auto* wrapCard = card(QStringLiteral("card"), m_listCanvas.content);
        auto* wrapLayout = new QVBoxLayout(wrapCard);
        wrapLayout->setContentsMargins(0, 0, 0, 0);
        if (all.isEmpty()) {
            wrapLayout->addWidget(emptyState(QStringLiteral("target"), QStringLiteral("Start with one clear goal"),
                                             QStringLiteral("Describe the outcome you want. You can add plans, checklists, notes, and progress updates as you go."),
                                             QStringLiteral("New goal"), [this]() { beginCreateGoal(); }, wrapCard));
        } else {
            wrapLayout->addWidget(emptyState(QStringLiteral("target"), QStringLiteral("No goals in this view"),
                                             QStringLiteral("Try another filter, or create a new goal."), {}, {}, wrapCard));
        }
        m_listCanvas.layout->addWidget(wrapCard);
        m_listCanvas.layout->addStretch(1);
        return;
    }

    const QDate today = m_clock.nowUtc().toLocalTime().date();
    for (const Goal& goal : visible) {
        const Result<GoalSummary> summary = m_goalService.summary(goal.id);
        auto* goalCard = new ClickableFrame(m_listCanvas.content);
        goalCard->setProperty("goalId", goal.id);
        goalCard->setAccessibleName(QStringLiteral("Open goal %1").arg(goal.title));
        auto* cardLayout = new QVBoxLayout(goalCard);
        cardLayout->setContentsMargins(18, 15, 18, 15);
        cardLayout->setSpacing(7);

        auto* titleRow = new QHBoxLayout();
        titleRow->setSpacing(8);
        titleRow->addWidget(label(goal.title, "cardTitle", goalCard), 0, Qt::AlignVCenter);
        titleRow->addWidget(badge(goalStatusLabel(goal.status), goalTone(goal.status), goalCard), 0, Qt::AlignVCenter);
        titleRow->addStretch(1);
        QPushButton* open = button(QStringLiteral("Open"), "ghost", {}, goalCard);
        open->setAccessibleName(QStringLiteral("Open goal %1").arg(goal.title));
        const Id goalId = goal.id;
        connect(open, &QPushButton::clicked, this, [this, goalId]() { showGoal(goalId); });
        titleRow->addWidget(open, 0, Qt::AlignVCenter);
        cardLayout->addLayout(titleRow);

        if (!goal.description.isEmpty()) {
            cardLayout->addWidget(wrapLabel(validation::truncated(goal.description.simplified(), 180), "muted", goalCard));
        }

        QStringList meta;
        if (goal.targetDate.has_value()) {
            QString target = QStringLiteral("Target: ") + fmt::shortDate(*goal.targetDate);
            if (goal.status == GoalStatus::Active && *goal.targetDate < today) {
                target += QStringLiteral(" (past due)");
            }
            meta.append(target);
        }
        if (summary.ok()) {
            const GoalSummary& s = summary.value;
            meta.append(QStringLiteral("Plans %1/%2").arg(s.plansDone).arg(s.plansTotal));
            meta.append(QStringLiteral("Steps %1/%2").arg(s.checklistItemsDone).arg(s.checklistItemsTotal));
            meta.append(s.progressCount == 1 ? QStringLiteral("1 update") : QStringLiteral("%1 updates").arg(s.progressCount));
        }
        cardLayout->addWidget(wrapLabel(meta.join(QStringLiteral("  ·  ")), "meta", goalCard));

        if (summary.ok() && summary.value.latestProgressDate.has_value()) {
            const GoalSummary& s = summary.value;
            QString latest = QStringLiteral("Latest check-in ") + fmt::friendlyDate(*s.latestProgressDate, today);
            if (!s.latestSummary.isEmpty()) {
                latest += QStringLiteral(" — ") + validation::truncated(s.latestSummary.simplified(), 120);
            }
            cardLayout->addWidget(wrapLabel(latest, "meta", goalCard));
        }

        goalCard->setOnClick([this, goalId]() { showGoal(goalId); });
        m_listCanvas.layout->addWidget(goalCard);
    }
    m_listCanvas.layout->addStretch(1);
}

void GoalsPage::buildDetail()
{
    const Result<std::optional<Goal>> found = m_goalService.find(m_currentGoalId);
    if (!found.ok()) {
        m_stack->setCurrentIndex(0);
        clearLayout(m_listCanvas.layout);
        m_listCanvas.layout->addWidget(wrapLabel(found.error, "error", m_listCanvas.content));
        return;
    }
    if (!found.value.has_value()) {
        m_currentGoalId.clear();
        buildList();
        return;
    }
    m_stack->setCurrentIndex(1);
    clearLayout(m_detailCanvas.layout);
    QWidget* host = m_detailCanvas.content;
    const Goal& goal = *found.value;
    const QDate today = m_clock.nowUtc().toLocalTime().date();

    auto* topRow = new QHBoxLayout();
    topRow->setSpacing(8);
    QPushButton* back = button(QStringLiteral("All goals"), "back", QStringLiteral("chevron-left"), host);
    back->setObjectName(QStringLiteral("goalBackButton"));
    connect(back, &QPushButton::clicked, this, [this]() {
        m_currentGoalId.clear();
        buildList();
        m_listCanvas.scroll->verticalScrollBar()->setValue(0);
    });
    topRow->addWidget(back);
    topRow->addStretch(1);
    m_detailCanvas.layout->addLayout(topRow);

    auto* header = new QHBoxLayout();
    header->setSpacing(10);
    auto* heading = new QVBoxLayout();
    heading->setSpacing(5);
    auto* titleRow = new QHBoxLayout();
    titleRow->setSpacing(10);
    QLabel* titleLabel = wrapLabel(goal.title, "pageTitle", host);
    titleLabel->setObjectName(QStringLiteral("goalDetailTitle"));
    titleRow->addWidget(titleLabel, 0, Qt::AlignVCenter);
    titleRow->addWidget(badge(goalStatusLabel(goal.status), goalTone(goal.status), host), 0, Qt::AlignVCenter);
    titleRow->addStretch(1);
    heading->addLayout(titleRow);

    QStringList meta;
    if (goal.targetDate.has_value()) {
        QString target = QStringLiteral("Target date: ") + fmt::longDate(*goal.targetDate);
        if (goal.status == GoalStatus::Active && *goal.targetDate < today) target += QStringLiteral("  ·  Past due");
        meta.append(target);
    }
    meta.append(QStringLiteral("Created ") + fmt::shortDate(goal.createdAt.toLocalTime().date()));
    meta.append(fmt::updatedLabel(goal.updatedAt, today));
    heading->addWidget(wrapLabel(meta.join(QStringLiteral("  ·  ")), "pageSubtitle", host));
    header->addLayout(heading, 1);

    auto* actions = new QHBoxLayout();
    actions->setSpacing(6);
    QPushButton* edit = button(QStringLiteral("Edit"), "secondary", QStringLiteral("edit"), host);
    edit->setObjectName(QStringLiteral("editGoalButton"));
    connect(edit, &QPushButton::clicked, this, [this]() { editCurrentGoal(); });
    actions->addWidget(edit);

    QPushButton* quickStatus = nullptr;
    if (goal.status == GoalStatus::Achieved || goal.status == GoalStatus::Archived) {
        quickStatus = button(QStringLiteral("Reopen"), "secondary", {}, host);
        quickStatus->setObjectName(QStringLiteral("goalReopenButton"));
        connect(quickStatus, &QPushButton::clicked, this, [this]() {
            const Status status = m_goalService.setStatus(m_currentGoalId, GoalStatus::Active);
            if (!status.ok()) QMessageBox::warning(this, QStringLiteral("Could not update the goal"), status.error);
            refresh();
            emit dataChanged();
        });
    } else {
        quickStatus = button(QStringLiteral("Mark achieved"), "primary", QStringLiteral("check"), host);
        quickStatus->setObjectName(QStringLiteral("goalAchieveButton"));
        connect(quickStatus, &QPushButton::clicked, this, [this]() {
            const Status status = m_goalService.setStatus(m_currentGoalId, GoalStatus::Achieved);
            if (!status.ok()) QMessageBox::warning(this, QStringLiteral("Could not update the goal"), status.error);
            refresh();
            emit dataChanged();
        });
    }
    actions->addWidget(quickStatus);

    QToolButton* remove = iconButton(QStringLiteral("trash"), QStringLiteral("Delete goal"), "iconDanger", host);
    remove->setObjectName(QStringLiteral("deleteGoalButton"));
    connect(remove, &QToolButton::clicked, this, [this, title = goal.title]() {
        if (!confirmDestructive(this, QStringLiteral("Delete this goal?"),
                                QStringLiteral("\"%1\" and all of its progress updates and checklists will be permanently deleted. Linked plans and notes will be kept but unlinked. Reminders will be unlinked too.")
                                    .arg(title),
                                QStringLiteral("Delete goal"))) {
            return;
        }
        const Status status = m_goalService.remove(m_currentGoalId);
        if (!status.ok()) {
            QMessageBox::warning(this, QStringLiteral("Could not delete the goal"), status.error);
            return;
        }
        m_currentGoalId.clear();
        buildList();
        emit dataChanged();
    });
    actions->addWidget(remove);
    header->addLayout(actions, 0);
    m_detailCanvas.layout->addLayout(header);

    // Description
    auto* descriptionCard = card(QStringLiteral("card"), host);
    auto* descriptionLayout = new QVBoxLayout(descriptionCard);
    descriptionLayout->setContentsMargins(18, 14, 18, 14);
    descriptionLayout->setSpacing(6);
    descriptionLayout->addWidget(label(QStringLiteral("Why this matters"), "fieldLabel", descriptionCard));
    if (goal.description.isEmpty()) {
        descriptionLayout->addWidget(label(QStringLiteral("No description yet. Edit the goal to add context for future-you."), "muted", descriptionCard));
    } else {
        descriptionLayout->addWidget(wrapLabel(goal.description, "body", descriptionCard));
    }
    m_detailCanvas.layout->addWidget(descriptionCard);

    // Data
    const Result<GoalSummary> summaryResult = m_goalService.summary(goal.id);
    const GoalSummary summary = summaryResult.ok() ? summaryResult.value : GoalSummary{};
    const Result<QList<ProgressEntry>> progressResult = m_goalService.progressEntries(goal.id);
    const QList<ProgressEntry> entries = progressResult.ok() ? progressResult.value : QList<ProgressEntry>{};
    const Result<QList<Plan>> plansResult = m_planService.listByGoal(goal.id);
    const QList<Plan> plans = plansResult.ok() ? plansResult.value : QList<Plan>{};
    const Result<QList<Checklist>> checklistsResult = m_checklistService.listForGoal(goal.id);
    const QList<Checklist> checklists = checklistsResult.ok() ? checklistsResult.value : QList<Checklist>{};
    const Result<QList<Note>> notesResult = m_libraryService.listNotes();
    QList<Note> linkedNotes;
    if (notesResult.ok()) {
        for (const Note& note : notesResult.value) {
            if (note.goalId.has_value() && *note.goalId == goal.id) linkedNotes.append(note);
        }
    }

    // Stats row
    auto* stats = new QHBoxLayout();
    stats->setSpacing(12);
    const auto addStat = [host, stats](const QString& value, const QString& caption) {
        auto* frame = card(QStringLiteral("statCard"), host);
        auto* layout = new QVBoxLayout(frame);
        layout->setContentsMargins(16, 12, 16, 12);
        layout->setSpacing(2);
        layout->addWidget(label(value, "statValue", frame));
        layout->addWidget(label(caption, "statLabel", frame));
        stats->addWidget(frame, 1);
    };
    addStat(QStringLiteral("%1 / %2").arg(summary.plansDone).arg(summary.plansTotal), QStringLiteral("Plans completed"));
    addStat(QStringLiteral("%1 / %2").arg(summary.checklistItemsDone).arg(summary.checklistItemsTotal), QStringLiteral("Checklist steps done"));
    addStat(QString::number(summary.progressCount), QStringLiteral("Progress updates"));
    addStat(summary.latestProgressDate.has_value() ? fmt::friendlyDate(*summary.latestProgressDate, today) : QStringLiteral("—"),
            QStringLiteral("Latest check-in"));
    m_detailCanvas.layout->addLayout(stats);

    // Progress analysis
    auto* analysisCard = card(QStringLiteral("softCard"), host);
    auto* analysisLayout = new QVBoxLayout(analysisCard);
    analysisLayout->setContentsMargins(18, 14, 18, 14);
    analysisLayout->setSpacing(10);
    analysisLayout->addWidget(label(QStringLiteral("Progress analysis"), "cardTitle", analysisCard));
    analysisLayout->addWidget(wrapLabel(analysisText(summary, entries), "body", analysisCard));
    const auto addBarRow = [analysisCard, analysisLayout](const QString& labelText, int done, int total) {
        auto* row = new QHBoxLayout();
        row->setSpacing(12);
        QLabel* name = label(labelText, "metaStrong", analysisCard);
        name->setFixedWidth(92);
        row->addWidget(name);
        row->addWidget(progressBar(done, total, analysisCard), 1);
        QLabel* value = label(total > 0 ? QStringLiteral("%1/%2  ·  %3").arg(done).arg(total).arg(percentText(done, total))
                                        : QStringLiteral("None yet"),
                              "meta", analysisCard);
        value->setMinimumWidth(106);
        value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        row->addWidget(value);
        analysisLayout->addLayout(row);
    };
    addBarRow(QStringLiteral("Plans"), summary.plansDone, summary.plansTotal);
    addBarRow(QStringLiteral("Steps"), summary.checklistItemsDone, summary.checklistItemsTotal);
    m_detailCanvas.layout->addWidget(analysisCard);

    // Progress updates
    auto* updateHeader = sectionHeader(QStringLiteral("Progress updates"), QStringLiteral("Add update"),
                                       [this]() { addProgressForGoal(); }, host);
    m_detailCanvas.layout->addWidget(updateHeader);
    if (entries.isEmpty()) {
        auto* hintCard = card(QStringLiteral("card"), host);
        auto* hintLayout = new QVBoxLayout(hintCard);
        hintLayout->setContentsMargins(16, 14, 16, 14);
        hintLayout->addWidget(wrapLabel(QStringLiteral("No updates yet. A short check-in — what happened, what improved, what's next — makes progress visible over time."), "muted", hintCard));
        m_detailCanvas.layout->addWidget(hintCard);
    }
    for (const ProgressEntry& entry : entries) {
        auto* entryCard = card(QStringLiteral("card"), host);
        auto* entryLayout = new QVBoxLayout(entryCard);
        entryLayout->setContentsMargins(16, 13, 16, 13);
        entryLayout->setSpacing(6);

        auto* entryTop = new QHBoxLayout();
        entryTop->setSpacing(8);
        entryTop->addWidget(label(fmt::longDate(entry.entryDate), "metaStrong", entryCard), 1);
        QToolButton* removeEntry = iconButton(QStringLiteral("trash"), QStringLiteral("Delete progress update"), "iconDanger", entryCard);
        const Id entryId = entry.id;
        const QString entryDate = fmt::shortDate(entry.entryDate);
        connect(removeEntry, &QToolButton::clicked, this, [this, entryId, entryDate]() {
            if (!confirmDestructive(this, QStringLiteral("Delete this progress update?"),
                                    QStringLiteral("The update from %1 will be permanently deleted.").arg(entryDate),
                                    QStringLiteral("Delete update"))) {
                return;
            }
            const Status status = m_goalService.removeProgress(entryId);
            if (!status.ok()) {
                QMessageBox::warning(this, QStringLiteral("Could not delete the update"), status.error);
                return;
            }
            refresh();
            emit dataChanged();
        });
        entryTop->addWidget(removeEntry);
        entryLayout->addLayout(entryTop);
        entryLayout->addWidget(wrapLabel(entry.summary, "body", entryCard));

        const auto addField = [entryCard, entryLayout](const QString& name, const QString& value) {
            if (value.trimmed().isEmpty()) return;
            auto* row = new QHBoxLayout();
            row->setSpacing(10);
            QLabel* key = label(name, "fieldLabel", entryCard);
            key->setFixedWidth(88);
            key->setAlignment(Qt::AlignTop | Qt::AlignLeft);
            row->addWidget(key);
            row->addWidget(wrapLabel(value, "body", entryCard), 1);
            entryLayout->addLayout(row);
        };
        addField(QStringLiteral("Improved"), entry.improved);
        addField(QStringLiteral("Achieved"), entry.achieved);
        addField(QStringLiteral("Next step"), entry.nextStep);
        m_detailCanvas.layout->addWidget(entryCard);
    }

    // Plans
    m_detailCanvas.layout->addWidget(sectionHeader(QStringLiteral("Plans"), QStringLiteral("Add plan"),
                                                   [this]() { addPlanForGoal(); }, host));
    if (plans.isEmpty()) {
        auto* hintCard = card(QStringLiteral("card"), host);
        auto* hintLayout = new QVBoxLayout(hintCard);
        hintLayout->setContentsMargins(16, 14, 16, 14);
        hintLayout->addWidget(wrapLabel(QStringLiteral("Break this goal into a few concrete plans with dates when timing matters."), "muted", hintCard));
        m_detailCanvas.layout->addWidget(hintCard);
    } else {
        auto* listCard = card(QStringLiteral("card"), host);
        auto* listLayout = new QVBoxLayout(listCard);
        listLayout->setContentsMargins(16, 4, 16, 4);
        listLayout->setSpacing(0);
        int index = 0;
        for (const Plan& plan : plans) {
            if (index++ > 0) listLayout->addWidget(divider(listCard));
            auto* row = new QWidget(listCard);
            row->setObjectName(QStringLiteral("transparent"));
            auto* rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(0, 9, 0, 9);
            rowLayout->setSpacing(10);
            auto* textColumn = new QVBoxLayout();
            textColumn->setSpacing(2);
            auto* titleLine = new QHBoxLayout();
            titleLine->setSpacing(8);
            titleLine->addWidget(label(plan.title, "cardTitle", row));
            titleLine->addWidget(badge(planStatusLabel(plan.status), planTone(plan.status), row));
            titleLine->addStretch(1);
            textColumn->addLayout(titleLine);
            if (plan.plannedForUtc.has_value()) {
                textColumn->addWidget(label(fmt::friendlyDateTime(*plan.plannedForUtc, today), "meta", row));
            }
            rowLayout->addLayout(textColumn, 1);
            QPushButton* open = button(QStringLiteral("Open"), "ghost", {}, row);
            open->setAccessibleName(QStringLiteral("Open plan %1").arg(plan.title));
            const Id planId = plan.id;
            connect(open, &QPushButton::clicked, this, [this, planId]() { emit openPlanRequested(planId); });
            rowLayout->addWidget(open, 0, Qt::AlignVCenter);
            listLayout->addWidget(row);
        }
        m_detailCanvas.layout->addWidget(listCard);
    }

    // Checklists
    auto* checklistHeader = new QWidget(host);
    checklistHeader->setObjectName(QStringLiteral("transparent"));
    auto* checklistHeaderLayout = new QHBoxLayout(checklistHeader);
    checklistHeaderLayout->setContentsMargins(0, 0, 0, 0);
    checklistHeaderLayout->setSpacing(10);
    checklistHeaderLayout->addWidget(label(QStringLiteral("Action checklists"), "sectionTitle", checklistHeader));
    checklistHeaderLayout->addStretch(1);
    QPushButton* fromTemplate = button(QStringLiteral("From template"), "link", QStringLiteral("copy"), checklistHeader);
    fromTemplate->setObjectName(QStringLiteral("goalUseTemplateButton"));
    connect(fromTemplate, &QPushButton::clicked, this, [this]() { addChecklistFromTemplate(); });
    checklistHeaderLayout->addWidget(fromTemplate);
    QPushButton* newChecklist = button(QStringLiteral("New checklist"), "link", QStringLiteral("plus"), checklistHeader);
    newChecklist->setObjectName(QStringLiteral("goalNewChecklistButton"));
    connect(newChecklist, &QPushButton::clicked, this, [this]() { addChecklistForGoal(); });
    checklistHeaderLayout->addWidget(newChecklist);
    m_detailCanvas.layout->addWidget(checklistHeader);

    if (checklists.isEmpty()) {
        auto* hintCard = card(QStringLiteral("card"), host);
        auto* hintLayout = new QVBoxLayout(hintCard);
        hintLayout->setContentsMargins(16, 14, 16, 14);
        hintLayout->addWidget(wrapLabel(QStringLiteral("No action checklists yet. Add one for this goal, or copy a reusable template."), "muted", hintCard));
        m_detailCanvas.layout->addWidget(hintCard);
    }
    for (const Checklist& checklist : checklists) {
        auto* checklistCard = new ChecklistCard(m_checklistService, checklist.id, host);
        connect(checklistCard, &ChecklistCard::changed, this, [this]() {
            refresh();
            emit dataChanged();
        });
        connect(checklistCard, &ChecklistCard::editRequested, this, [this](const Id& checklistId) {
            const Result<std::optional<Checklist>> existing = m_checklistService.findChecklist(checklistId);
            if (!existing.ok() || !existing.value.has_value()) return;
            ChecklistMetaDialog dialog(this, existing.value);
            if (dialog.exec() != QDialog::Accepted) return;
            const Status status = m_checklistService.updateAction(checklistId, dialog.input());
            if (!status.ok()) {
                QMessageBox::warning(this, QStringLiteral("Could not update the checklist"), status.error);
                return;
            }
            refresh();
            emit dataChanged();
        });
        connect(checklistCard, &ChecklistCard::deleteRequested, this, [this](const Id& checklistId) {
            if (!confirmDestructive(this, QStringLiteral("Delete this checklist?"),
                                    QStringLiteral("The checklist and all of its steps will be permanently deleted. Reminders linked to its steps will be unlinked."),
                                    QStringLiteral("Delete checklist"))) {
                return;
            }
            const Status status = m_checklistService.removeChecklist(checklistId);
            if (!status.ok()) {
                QMessageBox::warning(this, QStringLiteral("Could not delete the checklist"), status.error);
                return;
            }
            refresh();
            emit dataChanged();
        });
        m_detailCanvas.layout->addWidget(checklistCard);
    }

    // Notes
    m_detailCanvas.layout->addWidget(sectionHeader(QStringLiteral("Notes"), QStringLiteral("Add note"),
                                                   [this]() { addNoteForGoal(); }, host));
    if (linkedNotes.isEmpty()) {
        auto* hintCard = card(QStringLiteral("card"), host);
        auto* hintLayout = new QVBoxLayout(hintCard);
        hintLayout->setContentsMargins(16, 14, 16, 14);
        hintLayout->addWidget(wrapLabel(QStringLiteral("Capture research, reflections, or reference material as Markdown notes linked to this goal."), "muted", hintCard));
        m_detailCanvas.layout->addWidget(hintCard);
    }
    for (const Note& note : linkedNotes) {
        auto* noteCard = card(QStringLiteral("card"), host);
        auto* noteLayout = new QVBoxLayout(noteCard);
        noteLayout->setContentsMargins(16, 12, 12, 12);
        noteLayout->setSpacing(4);
        auto* noteTop = new QHBoxLayout();
        noteTop->setSpacing(6);
        noteTop->addWidget(label(note.title, "cardTitle", noteCard), 1);
        QToolButton* editNote = iconButton(QStringLiteral("edit"), QStringLiteral("Edit note"), "icon", noteCard);
        connect(editNote, &QToolButton::clicked, this, [this, note]() {
            NoteDialog dialog(this, allGoals(), note);
            if (dialog.exec() != QDialog::Accepted) return;
            const Status status = m_libraryService.updateNote(note.id, dialog.input());
            if (!status.ok()) {
                QMessageBox::warning(this, QStringLiteral("Could not update the note"), status.error);
                return;
            }
            refresh();
            emit dataChanged();
        });
        noteTop->addWidget(editNote);
        QToolButton* deleteNote = iconButton(QStringLiteral("trash"), QStringLiteral("Delete note"), "iconDanger", noteCard);
        connect(deleteNote, &QToolButton::clicked, this, [this, note]() {
            if (!confirmDestructive(this, QStringLiteral("Delete this note?"),
                                    QStringLiteral("\"%1\" will be permanently deleted.").arg(note.title),
                                    QStringLiteral("Delete note"))) {
                return;
            }
            const Status status = m_libraryService.removeNote(note.id);
            if (!status.ok()) {
                QMessageBox::warning(this, QStringLiteral("Could not delete the note"), status.error);
                return;
            }
            refresh();
            emit dataChanged();
        });
        noteTop->addWidget(deleteNote);
        noteLayout->addLayout(noteTop);
        const QString preview = fmt::plainPreview(note.bodyMarkdown, 180);
        if (!preview.isEmpty()) noteLayout->addWidget(wrapLabel(preview, "muted", noteCard));
        noteLayout->addWidget(label(fmt::updatedLabel(note.updatedAt, today), "meta", noteCard));
        m_detailCanvas.layout->addWidget(noteCard);
    }

    m_detailCanvas.layout->addStretch(1);
}

void GoalsPage::editCurrentGoal()
{
    const Result<std::optional<Goal>> existing = m_goalService.find(m_currentGoalId);
    if (!existing.ok() || !existing.value.has_value()) return;
    GoalDialog dialog(this, m_clock, existing.value);
    if (dialog.exec() != QDialog::Accepted) return;
    const Status status = m_goalService.update(m_currentGoalId, dialog.input());
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not update the goal"), status.error);
        return;
    }
    refresh();
    emit dataChanged();
}

void GoalsPage::addPlanForGoal()
{
    PlanDialog dialog(this, m_clock, allGoals(), std::nullopt, m_currentGoalId);
    if (dialog.exec() != QDialog::Accepted) return;
    const Result<Id> created = m_planService.create(dialog.input());
    if (!created.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not create the plan"), created.error);
        return;
    }
    refresh();
    emit dataChanged();
}

void GoalsPage::addChecklistForGoal()
{
    ChecklistMetaDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) return;
    const Result<Id> created = m_checklistService.createActionForGoal(m_currentGoalId, dialog.input());
    if (!created.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not create the checklist"), created.error);
        return;
    }
    refresh();
    emit dataChanged();
}

void GoalsPage::addChecklistFromTemplate()
{
    TemplatePickerDialog picker(this, m_checklistService, QStringLiteral("this goal"));
    if (picker.exec() != QDialog::Accepted || picker.selectedTemplateId().isEmpty()) return;
    const Result<Id> copied = m_checklistService.copyTemplateToGoal(picker.selectedTemplateId(), m_currentGoalId);
    if (!copied.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not copy the template"), copied.error);
        return;
    }
    refresh();
    emit dataChanged();
}

void GoalsPage::addProgressForGoal()
{
    ProgressDialog dialog(this, m_clock.nowUtc().toLocalTime().date());
    if (dialog.exec() != QDialog::Accepted) return;
    const Result<Id> created = m_goalService.addProgress(m_currentGoalId, dialog.input());
    if (!created.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not save the progress update"), created.error);
        return;
    }
    refresh();
    emit dataChanged();
}

void GoalsPage::addNoteForGoal()
{
    NoteDialog dialog(this, allGoals(), std::nullopt, m_currentGoalId);
    if (dialog.exec() != QDialog::Accepted) return;
    const Result<Id> created = m_libraryService.createNote(dialog.input());
    if (!created.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not create the note"), created.error);
        return;
    }
    refresh();
    emit dataChanged();
}

} // namespace ork::ui
