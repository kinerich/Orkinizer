#include "ui/today_page.h"

#include "platform/clock.h"

#include "domain/validation.h"
#include "ui/format_utils.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <QCheckBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace ork::ui {

namespace {

QString greetingForHour(int hour)
{
    if (hour < 12) return QStringLiteral("Good morning");
    if (hour < 18) return QStringLiteral("Good afternoon");
    return QStringLiteral("Good evening");
}

QFrame* statCard(const QString& value, const QString& caption, QWidget* parent)
{
    auto* frame = card(QStringLiteral("statCard"), parent);
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(16, 12, 16, 12);
    layout->setSpacing(2);
    layout->addWidget(label(value, "statValue", frame));
    layout->addWidget(label(caption, "statLabel", frame));
    return frame;
}

QFrame* planRow(const TodayPlanItem& item, const QString& badgeText, const char* tone, bool showDate,
                const QDate& today, std::function<void()> onOpen, QWidget* parent)
{
    auto* row = new QFrame(parent);
    row->setFrameShape(QFrame::NoFrame);
    row->setObjectName(QStringLiteral("itemRow"));
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 8, 0, 8);
    layout->setSpacing(12);

    auto* textColumn = new QVBoxLayout();
    textColumn->setSpacing(2);
    auto* titleRow = new QHBoxLayout();
    titleRow->setSpacing(8);
    titleRow->addWidget(label(item.plan.title, "cardTitle", row), 0, Qt::AlignVCenter);
    titleRow->addWidget(badge(badgeText, tone, row), 0, Qt::AlignVCenter);
    titleRow->addStretch(1);
    textColumn->addLayout(titleRow);

    QStringList meta;
    if (!item.goalTitle.isEmpty()) meta.append(QStringLiteral("Goal: ") + item.goalTitle);
    if (showDate && item.plan.plannedForUtc.has_value()) {
        meta.append(fmt::friendlyDateTime(*item.plan.plannedForUtc, today));
    }
    if (!meta.isEmpty()) {
        textColumn->addWidget(label(meta.join(QStringLiteral("  ·  ")), "meta", row));
    }
    layout->addLayout(textColumn, 1);

    QPushButton* open = button(QStringLiteral("Open"), "ghost", {}, row);
    open->setAccessibleName(QStringLiteral("Open plan %1").arg(item.plan.title));
    QObject::connect(open, &QPushButton::clicked, row, [onOpen]() { onOpen(); });
    layout->addWidget(open, 0, Qt::AlignVCenter);
    return row;
}

} // namespace

TodayPage::TodayPage(TodayService& todayService, ReminderService& reminderService, ChecklistService& checklistService,
                     Clock& clock, QWidget* parent)
    : QWidget(parent)
    , m_todayService(todayService)
    , m_reminderService(reminderService)
    , m_checklistService(checklistService)
    , m_clock(clock)
{
    setObjectName(QStringLiteral("pageCanvas"));
    setAttribute(Qt::WA_StyledBackground, true);
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    root->addWidget(m_scroll);

    auto* outer = new QWidget(m_scroll);
    outer->setObjectName(QStringLiteral("transparent"));
    auto* outerLayout = new QHBoxLayout(outer);
    outerLayout->setContentsMargins(0, 0, 0, 0);
    outerLayout->setSpacing(0);
    outerLayout->addStretch(1);

    m_content = new QWidget(outer);
    m_content->setObjectName(QStringLiteral("pageScrollContents"));
    m_content->setMaximumWidth(1020);
    m_content->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_contentLayout = new QVBoxLayout(m_content);
    m_contentLayout->setContentsMargins(32, 28, 32, 40);
    m_contentLayout->setSpacing(18);
    outerLayout->addWidget(m_content, 100);
    outerLayout->addStretch(1);

    m_scroll->setWidget(outer);
    refresh();
}

void TodayPage::refresh()
{
    const int scrollPosition = m_scroll->verticalScrollBar()->value();
    const Result<TodayData> data = m_todayService.load();
    if (!data.ok()) {
        clearLayout(m_contentLayout);
        m_contentLayout->addWidget(wrapLabel(data.error, "error", m_content));
        return;
    }
    buildContent(data.value);
    QTimer::singleShot(0, this, [this, scrollPosition]() {
        m_scroll->verticalScrollBar()->setValue(scrollPosition);
    });
}

void TodayPage::buildContent(const TodayData& data)
{
    clearLayout(m_contentLayout);
    const QDateTime nowLocal = m_clock.nowUtc().toLocalTime();
    const QDate today = data.localToday.isValid() ? data.localToday : nowLocal.date();
    const int hour = nowLocal.time().hour();

    auto* header = new QHBoxLayout();
    header->setSpacing(12);
    auto* headingColumn = new QVBoxLayout();
    headingColumn->setSpacing(4);
    headingColumn->addWidget(label(greetingForHour(hour), "pageTitle", m_content));
    headingColumn->addWidget(label(fmt::longDate(today) + QStringLiteral("  ·  Here's what deserves your attention today."),
                                   "pageSubtitle", m_content));
    header->addLayout(headingColumn, 1);
    QPushButton* newPlan = button(QStringLiteral("New plan"), "secondary", QStringLiteral("plus"), m_content);
    newPlan->setObjectName(QStringLiteral("todayNewPlanButton"));
    connect(newPlan, &QPushButton::clicked, this, &TodayPage::newPlanRequested);
    header->addWidget(newPlan, 0, Qt::AlignVCenter);
    m_contentLayout->addLayout(header);

    auto* stats = new QHBoxLayout();
    stats->setSpacing(12);
    const int overdueCount = static_cast<int>(data.overduePlans.size());
    const int todayCount = static_cast<int>(data.todayPlans.size());
    const int openSteps = static_cast<int>(data.planChecklistItems.size());
    const int dueReminders = static_cast<int>(data.dueReminders.size());
    stats->addWidget(statCard(QString::number(overdueCount), QStringLiteral("Overdue plans"), m_content), 1);
    stats->addWidget(statCard(QString::number(todayCount), QStringLiteral("Plans today"), m_content), 1);
    stats->addWidget(statCard(QString::number(openSteps), QStringLiteral("Open plan steps"), m_content), 1);
    stats->addWidget(statCard(QString::number(dueReminders), QStringLiteral("Reminders due now"), m_content), 1);
    m_contentLayout->addLayout(stats);

    const bool completelyEmpty = data.overduePlans.isEmpty() && data.todayPlans.isEmpty()
        && data.upcomingPlans.isEmpty() && data.planChecklistItems.isEmpty() && data.dueReminders.isEmpty()
        && data.todayReminders.isEmpty() && data.upcomingReminders.isEmpty();
    if (completelyEmpty) {
        auto* emptyCard = card(QStringLiteral("card"), m_content);
        auto* emptyLayout = new QVBoxLayout(emptyCard);
        emptyLayout->setContentsMargins(0, 0, 0, 0);
        emptyLayout->addWidget(emptyState(QStringLiteral("sun"), QStringLiteral("A clear day ahead"),
                                          QStringLiteral("Nothing is scheduled or due. Start with a goal, or plan one small next step."),
                                          QStringLiteral("Create a goal"), [this]() { emit createGoalRequested(); }, emptyCard));
        m_contentLayout->addWidget(emptyCard);
        m_contentLayout->addStretch(1);
        return;
    }

    if (!data.dueReminders.isEmpty()) {
        auto* banner = card(QStringLiteral("dueBanner"), m_content);
        auto* bannerLayout = new QVBoxLayout(banner);
        bannerLayout->setContentsMargins(16, 12, 16, 12);
        bannerLayout->setSpacing(6);
        auto* bannerHeader = new QHBoxLayout();
        bannerHeader->setSpacing(8);
        auto* icon = new QLabel(banner);
        icon->setPixmap(icons::pixmap(QStringLiteral("bell"), QColor(theme::kWarning), 17));
        bannerHeader->addWidget(icon);
        const QString heading = data.dueReminders.size() == 1
            ? QStringLiteral("1 reminder needs your attention")
            : QStringLiteral("%1 reminders need your attention").arg(data.dueReminders.size());
        bannerHeader->addWidget(label(heading, "cardTitle", banner), 1);
        QPushButton* viewAll = button(QStringLiteral("Open Reminders"), "link", {}, banner);
        connect(viewAll, &QPushButton::clicked, this, &TodayPage::openRemindersRequested);
        bannerHeader->addWidget(viewAll);
        bannerLayout->addLayout(bannerHeader);

        for (const TodayReminderItem& item : data.dueReminders) {
            auto* row = new QHBoxLayout();
            row->setSpacing(8);
            auto* textColumn = new QVBoxLayout();
            textColumn->setSpacing(1);
            textColumn->addWidget(label(item.reminder.title, "body", banner));
            QString detail = item.linkLabel;
            if (!item.reminder.notes.isEmpty()) {
                if (!detail.isEmpty()) detail += QStringLiteral("  ·  ");
                detail += validation::truncated(item.reminder.notes.simplified(), 110);
            }
            if (!detail.isEmpty()) textColumn->addWidget(wrapLabel(detail, "meta", banner));
            row->addLayout(textColumn, 1);

            QPushButton* done = button(QStringLiteral("Done"), "secondary", {}, banner);
            done->setObjectName(QStringLiteral("todayReminderDone"));
            done->setAccessibleName(QStringLiteral("Mark reminder %1 done").arg(item.reminder.title));
            const Id id = item.reminder.id;
            connect(done, &QPushButton::clicked, this, [this, id]() { completeReminder(id); });
            row->addWidget(done, 0, Qt::AlignVCenter);

            QPushButton* snooze = button(QStringLiteral("Snooze 15m"), "ghost", {}, banner);
            snooze->setAccessibleName(QStringLiteral("Snooze reminder %1 for 15 minutes").arg(item.reminder.title));
            connect(snooze, &QPushButton::clicked, this, [this, id]() { snoozeReminder(id, 15); });
            row->addWidget(snooze, 0, Qt::AlignVCenter);
            bannerLayout->addLayout(row);
        }
        m_contentLayout->addWidget(banner);
    }

    if (!data.planChecklistItems.isEmpty()) {
        m_contentLayout->addWidget(sectionHeader(QStringLiteral("Steps for today's plans"), {}, {}, m_content));
        auto* listCard = card(QStringLiteral("card"), m_content);
        auto* listLayout = new QVBoxLayout(listCard);
        listLayout->setContentsMargins(16, 8, 16, 10);
        listLayout->setSpacing(2);
        int index = 0;
        for (const TodayChecklistItem& entry : data.planChecklistItems) {
            if (index++ > 0) listLayout->addWidget(divider(listCard));
            auto* row = new QWidget(listCard);
            row->setObjectName(QStringLiteral("transparent"));
            auto* rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(0, 6, 0, 6);
            rowLayout->setSpacing(10);
            auto* check = new QCheckBox(row);
            check->setAccessibleName(QStringLiteral("Complete step %1").arg(entry.item.text));
            check->setObjectName(QStringLiteral("todayStepCheck"));
            check->setProperty("itemId", entry.item.id);
            const Id itemId = entry.item.id;
            connect(check, &QCheckBox::toggled, this, [this, itemId](bool checked) {
                if (checked) completeChecklistItem(itemId);
            });
            rowLayout->addWidget(check, 0, Qt::AlignTop);
            auto* textColumn = new QVBoxLayout();
            textColumn->setSpacing(2);
            textColumn->addWidget(wrapLabel(entry.item.text, "itemText", row));
            QLabel* meta = label(QStringLiteral("%1  ·  %2  ·  %3")
                                     .arg(entry.checklistTitle, entry.planTitle,
                                          entry.planOverdue ? QStringLiteral("Overdue") : QStringLiteral("Today")),
                                 "meta", row);
            if (entry.planOverdue) {
                meta->setStyleSheet(QStringLiteral("color: #9A3F07; font-size: 11px; font-weight: 600;"));
            }
            textColumn->addWidget(meta);
            rowLayout->addLayout(textColumn, 1);
            QPushButton* open = button(QStringLiteral("Plan"), "ghost", {}, row);
            open->setAccessibleName(QStringLiteral("Open plan %1").arg(entry.planTitle));
            const Id planId = entry.planId;
            connect(open, &QPushButton::clicked, this, [this, planId]() { emit openPlanRequested(planId); });
            rowLayout->addWidget(open, 0, Qt::AlignVCenter);
            listLayout->addWidget(row);
        }
        m_contentLayout->addWidget(listCard);
    }

    const auto addPlanSection = [this, &today](const QString& title, const QList<TodayPlanItem>& plans,
                                                const QString& badgeText, const char* tone, bool showDate) {
        if (plans.isEmpty()) return;
        m_contentLayout->addWidget(sectionHeader(title, {}, {}, m_content));
        auto* listCard = card(QStringLiteral("card"), m_content);
        auto* listLayout = new QVBoxLayout(listCard);
        listLayout->setContentsMargins(16, 4, 16, 4);
        listLayout->setSpacing(0);
        int index = 0;
        for (const TodayPlanItem& item : plans) {
            if (index++ > 0) listLayout->addWidget(divider(listCard));
            const Id planId = item.plan.id;
            listLayout->addWidget(planRow(item, badgeText, tone, showDate, today,
                                          [this, planId]() { emit openPlanRequested(planId); }, listCard));
        }
        m_contentLayout->addWidget(listCard);
    };

    addPlanSection(QStringLiteral("Overdue plans"), data.overduePlans, QStringLiteral("Overdue"), "warning", true);
    addPlanSection(QStringLiteral("Today's plans"), data.todayPlans, QStringLiteral("Today"), "accent", false);
    addPlanSection(QStringLiteral("Coming up"), data.upcomingPlans, QStringLiteral("Upcoming"), "neutral", true);

    const auto addReminderSection = [this, &today](const QString& title, const QList<TodayReminderItem>& reminders) {
        if (reminders.isEmpty()) return;
        m_contentLayout->addWidget(sectionHeader(title, {}, {}, m_content));
        auto* listCard = card(QStringLiteral("card"), m_content);
        auto* listLayout = new QVBoxLayout(listCard);
        listLayout->setContentsMargins(16, 4, 16, 4);
        listLayout->setSpacing(0);
        int index = 0;
        for (const TodayReminderItem& item : reminders) {
            if (index++ > 0) listLayout->addWidget(divider(listCard));
            auto* row = new QWidget(listCard);
            row->setObjectName(QStringLiteral("transparent"));
            auto* rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(0, 9, 0, 9);
            rowLayout->setSpacing(12);
            auto* icon = new QLabel(row);
            icon->setPixmap(icons::pixmap(QStringLiteral("clock"), QColor(theme::kTextMuted), 16));
            rowLayout->addWidget(icon, 0, Qt::AlignTop);
            auto* textColumn = new QVBoxLayout();
            textColumn->setSpacing(2);
            textColumn->addWidget(label(item.reminder.title, "cardTitle", row));
            QStringList meta;
            if (item.reminder.nextFireAtUtc.isValid()) {
                meta.append(fmt::friendlyDateTime(item.reminder.nextFireAtUtc, today));
            }
            const QString recurrence = recurrenceLabel(item.reminder.recurrence);
            if (item.reminder.recurrence != Recurrence::None) meta.append(recurrence);
            if (!item.linkLabel.isEmpty()) meta.append(item.linkLabel);
            textColumn->addWidget(wrapLabel(meta.join(QStringLiteral("  ·  ")), "meta", row));
            rowLayout->addLayout(textColumn, 1);
            QPushButton* open = button(QStringLiteral("Open"), "ghost", {}, row);
            open->setAccessibleName(QStringLiteral("Open reminder %1").arg(item.reminder.title));
            connect(open, &QPushButton::clicked, this, &TodayPage::openRemindersRequested);
            rowLayout->addWidget(open, 0, Qt::AlignVCenter);
            listLayout->addWidget(row);
        }
        m_contentLayout->addWidget(listCard);
    };

    addReminderSection(QStringLiteral("Later today"), data.todayReminders);
    addReminderSection(QStringLiteral("Upcoming reminders"), data.upcomingReminders);
    m_contentLayout->addStretch(1);
}

void TodayPage::completeChecklistItem(const Id& itemId)
{
    const Status status = m_checklistService.setItemDone(itemId, true);
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not update the step"), status.error);
    }
    emit dataChanged();
}

void TodayPage::completeReminder(const Id& reminderId)
{
    const Status status = m_reminderService.complete(reminderId);
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not complete the reminder"), status.error);
    }
    emit dataChanged();
}

void TodayPage::snoozeReminder(const Id& reminderId, int minutes)
{
    const QDateTime until = m_clock.nowUtc().addSecs(minutes * 60);
    const Status status = m_reminderService.snooze(reminderId, until);
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not snooze the reminder"), status.error);
    }
    emit dataChanged();
}

} // namespace ork::ui
