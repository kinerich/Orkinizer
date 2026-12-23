#include "ui/plans_page.h"

#include "platform/clock.h"

#include "domain/validation.h"
#include "ui/checklist_card.h"
#include "ui/dialogs.h"
#include "ui/format_utils.h"
#include "ui/icons.h"
#include "ui/theme.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace ork::ui {

namespace {

const char* statusTone(PlanStatus status)
{
    switch (status) {
    case PlanStatus::Planned: return "neutral";
    case PlanStatus::InProgress: return "accent";
    case PlanStatus::Done: return "accent";
    case PlanStatus::Cancelled: return "neutral";
    }
    return "neutral";
}

bool isOpenStatus(PlanStatus status)
{
    return status == PlanStatus::Planned || status == PlanStatus::InProgress;
}

} // namespace

PlansPage::PlansPage(PlanService& planService, GoalService& goalService, ChecklistService& checklistService,
                     Clock& clock, QWidget* parent)
    : QWidget(parent)
    , m_planService(planService)
    , m_goalService(goalService)
    , m_checklistService(checklistService)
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

void PlansPage::refresh()
{
    if (!m_currentPlanId.isEmpty()) buildDetail();
    else buildList();
}

void PlansPage::showPlan(const Id& planId)
{
    m_currentPlanId = planId;
    buildDetail();
    m_detailCanvas.scroll->verticalScrollBar()->setValue(0);
}

void PlansPage::beginCreatePlan()
{
    const Result<QList<Goal>> goals = m_goalService.list();
    PlanDialog dialog(this, m_clock, goals.ok() ? goals.value : QList<Goal>{});
    if (dialog.exec() != QDialog::Accepted) return;
    const Result<Id> created = m_planService.create(dialog.input());
    if (!created.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not create the plan"), created.error);
        return;
    }
    m_currentPlanId = created.value;
    buildDetail();
    m_detailCanvas.scroll->verticalScrollBar()->setValue(0);
    emit dataChanged();
}

QString PlansPage::goalTitleFor(const Id& goalId) const
{
    const Result<std::optional<Goal>> goal = m_goalService.find(goalId);
    return (goal.ok() && goal.value.has_value()) ? goal.value->title : QString();
}

void PlansPage::buildList()
{
    m_stack->setCurrentIndex(0);
    clearLayout(m_listCanvas.layout);
    QWidget* host = m_listCanvas.content;

    auto* header = new QHBoxLayout();
    header->setSpacing(12);
    auto* heading = new QVBoxLayout();
    heading->setSpacing(4);
    heading->addWidget(label(QStringLiteral("Plans"), "pageTitle", host));
    heading->addWidget(wrapLabel(QStringLiteral("Concrete actions for the days ahead. Add a date when timing matters, and break bigger plans into checklists."),
                             "pageSubtitle", host));
    header->addLayout(heading, 1);
    QPushButton* newPlan = button(QStringLiteral("New plan"), "primary", QStringLiteral("plus"), host);
    newPlan->setObjectName(QStringLiteral("newPlanButton"));
    connect(newPlan, &QPushButton::clicked, this, &PlansPage::beginCreatePlan);
    header->addWidget(newPlan, 0, Qt::AlignVCenter);
    m_listCanvas.layout->addLayout(header);

    const Result<QList<Plan>> listed = m_planService.list();
    if (!listed.ok()) {
        m_listCanvas.layout->addWidget(wrapLabel(listed.error, "error", host));
        return;
    }
    const QList<Plan>& all = listed.value;

    auto* filters = new QHBoxLayout();
    filters->setSpacing(6);
    const QList<QPair<QString, QString>> filterOptions = {
        {QStringLiteral("all"), QStringLiteral("All")},
        {QStringLiteral("planned"), QStringLiteral("Planned")},
        {QStringLiteral("in_progress"), QStringLiteral("In progress")},
        {QStringLiteral("done"), QStringLiteral("Done")},
        {QStringLiteral("cancelled"), QStringLiteral("Cancelled")},
    };
    for (const auto& option : filterOptions) {
        auto* chip = new QPushButton(option.second, host);
        chip->setCheckable(true);
        chip->setChecked(m_filterKey == option.first);
        chip->setCursor(Qt::PointingHandCursor);
        chip->setProperty("role", QStringLiteral("chip"));
        chip->setAccessibleName(QStringLiteral("Show %1 plans").arg(option.second.toLower()));
        const QString key = option.first;
        connect(chip, &QPushButton::clicked, this, [this, key]() {
            m_filterKey = key;
            buildList();
        });
        filters->addWidget(chip);
    }
    filters->addStretch(1);
    m_listCanvas.layout->addLayout(filters);

    QList<Plan> visible;
    for (const Plan& plan : all) {
        if (m_filterKey == QStringLiteral("all") || planStatusKey(plan.status) == m_filterKey) visible.append(plan);
    }
    if (visible.isEmpty()) {
        auto* wrapCard = card(QStringLiteral("card"), host);
        auto* wrapLayout = new QVBoxLayout(wrapCard);
        wrapLayout->setContentsMargins(0, 0, 0, 0);
        if (all.isEmpty()) {
            wrapLayout->addWidget(emptyState(QStringLiteral("calendar"), QStringLiteral("Plan the next step"),
                                             QStringLiteral("Plans are concrete actions you intend to do, with an optional date and checklist. Link one to a goal to build momentum."),
                                             QStringLiteral("New plan"), [this]() { beginCreatePlan(); }, wrapCard));
        } else {
            wrapLayout->addWidget(emptyState(QStringLiteral("calendar"), QStringLiteral("No plans in this view"),
                                             QStringLiteral("Try another filter, or create a new plan."), {}, {}, wrapCard));
        }
        m_listCanvas.layout->addWidget(wrapCard);
        m_listCanvas.layout->addStretch(1);
        return;
    }

    const QDate today = m_clock.nowUtc().toLocalTime().date();
    for (const Plan& plan : visible) {
        auto* planCard = new ClickableFrame(host);
        planCard->setProperty("planId", plan.id);
        planCard->setAccessibleName(QStringLiteral("Open plan %1").arg(plan.title));
        auto* cardLayout = new QVBoxLayout(planCard);
        cardLayout->setContentsMargins(18, 15, 18, 15);
        cardLayout->setSpacing(7);

        auto* titleRow = new QHBoxLayout();
        titleRow->setSpacing(8);
        titleRow->addWidget(label(plan.title, "cardTitle", planCard), 0, Qt::AlignVCenter);
        titleRow->addWidget(badge(planStatusLabel(plan.status), statusTone(plan.status), planCard), 0, Qt::AlignVCenter);
        titleRow->addStretch(1);
        QPushButton* open = button(QStringLiteral("Open"), "ghost", {}, planCard);
        open->setAccessibleName(QStringLiteral("Open plan %1").arg(plan.title));
        const Id planId = plan.id;
        connect(open, &QPushButton::clicked, this, [this, planId]() { showPlan(planId); });
        titleRow->addWidget(open, 0, Qt::AlignVCenter);
        cardLayout->addLayout(titleRow);

        if (!plan.details.isEmpty()) {
            cardLayout->addWidget(wrapLabel(validation::truncated(plan.details.simplified(), 170), "muted", planCard));
        }

        QStringList meta;
        if (plan.goalId.has_value()) {
            const QString goalTitle = goalTitleFor(*plan.goalId);
            if (!goalTitle.isEmpty()) meta.append(QStringLiteral("Goal: ") + goalTitle);
        }
        if (plan.plannedForUtc.has_value()) {
            QString when = fmt::friendlyDateTime(*plan.plannedForUtc, today);
            if (isOpenStatus(plan.status) && plan.plannedForUtc->toLocalTime().date() < today) {
                when += QStringLiteral("  ·  Past due");
            }
            meta.append(when);
        } else {
            meta.append(QStringLiteral("No date set"));
        }
        cardLayout->addWidget(wrapLabel(meta.join(QStringLiteral("  ·  ")), "meta", planCard));

        planCard->setOnClick([this, planId]() { showPlan(planId); });
        m_listCanvas.layout->addWidget(planCard);
    }
    m_listCanvas.layout->addStretch(1);
}

void PlansPage::buildDetail()
{
    const Result<std::optional<Plan>> found = m_planService.find(m_currentPlanId);
    if (!found.ok()) {
        m_stack->setCurrentIndex(0);
        clearLayout(m_listCanvas.layout);
        m_listCanvas.layout->addWidget(wrapLabel(found.error, "error", m_listCanvas.content));
        return;
    }
    if (!found.value.has_value()) {
        m_currentPlanId.clear();
        buildList();
        return;
    }
    m_stack->setCurrentIndex(1);
    clearLayout(m_detailCanvas.layout);
    QWidget* host = m_detailCanvas.content;
    const Plan& plan = *found.value;
    const QDate today = m_clock.nowUtc().toLocalTime().date();

    auto* topRow = new QHBoxLayout();
    QPushButton* back = button(QStringLiteral("All plans"), "back", QStringLiteral("chevron-left"), host);
    back->setObjectName(QStringLiteral("planBackButton"));
    connect(back, &QPushButton::clicked, this, [this]() {
        m_currentPlanId.clear();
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
    QLabel* titleLabel = wrapLabel(plan.title, "pageTitle", host);
    titleLabel->setObjectName(QStringLiteral("planDetailTitle"));
    titleRow->addWidget(titleLabel, 0, Qt::AlignVCenter);
    titleRow->addWidget(badge(planStatusLabel(plan.status), statusTone(plan.status), host), 0, Qt::AlignVCenter);
    titleRow->addStretch(1);
    heading->addLayout(titleRow);

    QStringList meta;
    if (plan.plannedForUtc.has_value()) {
        QString when = QStringLiteral("Scheduled: ") + fmt::shortDateTime(*plan.plannedForUtc);
        if (isOpenStatus(plan.status) && plan.plannedForUtc->toLocalTime().date() < today) {
            when += QStringLiteral("  ·  Past due");
        }
        meta.append(when);
    } else {
        meta.append(QStringLiteral("No date set"));
    }
    meta.append(QStringLiteral("Created ") + fmt::shortDate(plan.createdAt.toLocalTime().date()));
    meta.append(fmt::updatedLabel(plan.updatedAt, today));
    heading->addWidget(wrapLabel(meta.join(QStringLiteral("  ·  ")), "pageSubtitle", host));
    header->addLayout(heading, 1);

    auto* actions = new QHBoxLayout();
    actions->setSpacing(6);
    QPushButton* edit = button(QStringLiteral("Edit"), "secondary", QStringLiteral("edit"), host);
    edit->setObjectName(QStringLiteral("editPlanButton"));
    connect(edit, &QPushButton::clicked, this, [this]() { editCurrentPlan(); });
    actions->addWidget(edit);

    QPushButton* quick = nullptr;
    if (plan.status == PlanStatus::Planned) {
        quick = button(QStringLiteral("Start plan"), "primary", {}, host);
        quick->setObjectName(QStringLiteral("planStartButton"));
        connect(quick, &QPushButton::clicked, this, [this]() {
            const Status status = m_planService.setStatus(m_currentPlanId, PlanStatus::InProgress);
            if (!status.ok()) QMessageBox::warning(this, QStringLiteral("Could not update the plan"), status.error);
            refresh();
            emit dataChanged();
        });
    } else if (plan.status == PlanStatus::InProgress) {
        quick = button(QStringLiteral("Mark done"), "primary", QStringLiteral("check"), host);
        quick->setObjectName(QStringLiteral("planDoneButton"));
        connect(quick, &QPushButton::clicked, this, [this]() {
            const Status status = m_planService.setStatus(m_currentPlanId, PlanStatus::Done);
            if (!status.ok()) QMessageBox::warning(this, QStringLiteral("Could not update the plan"), status.error);
            refresh();
            emit dataChanged();
        });
    } else {
        quick = button(QStringLiteral("Reopen"), "secondary", {}, host);
        quick->setObjectName(QStringLiteral("planReopenButton"));
        connect(quick, &QPushButton::clicked, this, [this]() {
            const Status status = m_planService.setStatus(m_currentPlanId, PlanStatus::Planned);
            if (!status.ok()) QMessageBox::warning(this, QStringLiteral("Could not update the plan"), status.error);
            refresh();
            emit dataChanged();
        });
    }
    actions->addWidget(quick);

    QToolButton* remove = iconButton(QStringLiteral("trash"), QStringLiteral("Delete plan"), "iconDanger", host);
    remove->setObjectName(QStringLiteral("deletePlanButton"));
    connect(remove, &QToolButton::clicked, this, [this, title = plan.title]() {
        if (!confirmDestructive(this, QStringLiteral("Delete this plan?"),
                                QStringLiteral("\"%1\" and its action checklists will be permanently deleted. Reminders linked to the plan or its steps will be unlinked.").arg(title),
                                QStringLiteral("Delete plan"))) {
            return;
        }
        const Status status = m_planService.remove(m_currentPlanId);
        if (!status.ok()) {
            QMessageBox::warning(this, QStringLiteral("Could not delete the plan"), status.error);
            return;
        }
        m_currentPlanId.clear();
        buildList();
        emit dataChanged();
    });
    actions->addWidget(remove);
    header->addLayout(actions, 0);
    m_detailCanvas.layout->addLayout(header);

    // Details + goal card
    auto* detailsCard = card(QStringLiteral("card"), host);
    auto* detailsLayout = new QVBoxLayout(detailsCard);
    detailsLayout->setContentsMargins(18, 14, 18, 14);
    detailsLayout->setSpacing(8);

    if (plan.goalId.has_value()) {
        const QString goalTitle = goalTitleFor(*plan.goalId);
        if (!goalTitle.isEmpty()) {
            auto* goalRow = new QHBoxLayout();
            goalRow->setSpacing(8);
            QLabel* icon = new QLabel(detailsCard);
            icon->setPixmap(icons::pixmap(QStringLiteral("target"), QColor(theme::kAccent), 16));
            goalRow->addWidget(icon);
            goalRow->addWidget(label(QStringLiteral("Serves goal: ") + goalTitle, "cardTitle", detailsCard), 1);
            QPushButton* openGoal = button(QStringLiteral("Open goal"), "link", {}, detailsCard);
            const Id goalId = *plan.goalId;
            connect(openGoal, &QPushButton::clicked, this, [this, goalId]() { emit openGoalRequested(goalId); });
            goalRow->addWidget(openGoal);
            detailsLayout->addLayout(goalRow);
            detailsLayout->addWidget(divider(detailsCard));
        }
    }
    detailsLayout->addWidget(label(QStringLiteral("Details"), "fieldLabel", detailsCard));
    if (plan.details.isEmpty()) {
        detailsLayout->addWidget(label(QStringLiteral("No details yet. Edit the plan to add notes, context, or a definition of done."), "muted", detailsCard));
    } else {
        detailsLayout->addWidget(wrapLabel(plan.details, "body", detailsCard));
    }
    m_detailCanvas.layout->addWidget(detailsCard);

    // Checklists
    const Result<QList<Checklist>> checklistsResult = m_checklistService.listForPlan(plan.id);
    const QList<Checklist> checklists = checklistsResult.ok() ? checklistsResult.value : QList<Checklist>{};

    auto* checklistHeader = new QWidget(host);
    checklistHeader->setObjectName(QStringLiteral("transparent"));
    auto* checklistHeaderLayout = new QHBoxLayout(checklistHeader);
    checklistHeaderLayout->setContentsMargins(0, 0, 0, 0);
    checklistHeaderLayout->setSpacing(10);
    checklistHeaderLayout->addWidget(label(QStringLiteral("Action checklists"), "sectionTitle", checklistHeader));
    checklistHeaderLayout->addStretch(1);
    QPushButton* fromTemplate = button(QStringLiteral("From template"), "link", QStringLiteral("copy"), checklistHeader);
    fromTemplate->setObjectName(QStringLiteral("planUseTemplateButton"));
    connect(fromTemplate, &QPushButton::clicked, this, [this]() { addChecklistFromTemplate(); });
    checklistHeaderLayout->addWidget(fromTemplate);
    QPushButton* newChecklist = button(QStringLiteral("New checklist"), "link", QStringLiteral("plus"), checklistHeader);
    newChecklist->setObjectName(QStringLiteral("planNewChecklistButton"));
    connect(newChecklist, &QPushButton::clicked, this, [this]() { addChecklistForPlan(); });
    checklistHeaderLayout->addWidget(newChecklist);
    m_detailCanvas.layout->addWidget(checklistHeader);

    if (checklists.isEmpty()) {
        auto* hintCard = card(QStringLiteral("card"), host);
        auto* hintLayout = new QVBoxLayout(hintCard);
        hintLayout->setContentsMargins(16, 14, 16, 14);
        hintLayout->addWidget(wrapLabel(QStringLiteral("No action checklists yet. Turn this plan into a few small, checkable steps."), "muted", hintCard));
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
    m_detailCanvas.layout->addStretch(1);
}

void PlansPage::editCurrentPlan()
{
    const Result<std::optional<Plan>> existing = m_planService.find(m_currentPlanId);
    if (!existing.ok() || !existing.value.has_value()) return;
    const Result<QList<Goal>> goals = m_goalService.list();
    PlanDialog dialog(this, m_clock, goals.ok() ? goals.value : QList<Goal>{}, existing.value);
    if (dialog.exec() != QDialog::Accepted) return;
    const Status status = m_planService.update(m_currentPlanId, dialog.input());
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not update the plan"), status.error);
        return;
    }
    refresh();
    emit dataChanged();
}

void PlansPage::addChecklistForPlan()
{
    ChecklistMetaDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) return;
    const Result<Id> created = m_checklistService.createActionForPlan(m_currentPlanId, dialog.input());
    if (!created.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not create the checklist"), created.error);
        return;
    }
    refresh();
    emit dataChanged();
}

void PlansPage::addChecklistFromTemplate()
{
    TemplatePickerDialog picker(this, m_checklistService, QStringLiteral("this plan"));
    if (picker.exec() != QDialog::Accepted || picker.selectedTemplateId().isEmpty()) return;
    const Result<Id> copied = m_checklistService.copyTemplateToPlan(picker.selectedTemplateId(), m_currentPlanId);
    if (!copied.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not copy the template"), copied.error);
        return;
    }
    refresh();
    emit dataChanged();
}

} // namespace ork::ui
