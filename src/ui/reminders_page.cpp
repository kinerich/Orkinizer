#include "ui/reminders_page.h"

#include "platform/clock.h"

#include "domain/validation.h"
#include "ui/format_utils.h"
#include "ui/icons.h"
#include "ui/theme.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimeZone>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace ork::ui {

namespace {

QString formatInZone(const QDateTime& utc, const QByteArray& timezoneId, const QDate& today)
{
    QTimeZone zone(timezoneId);
    if (!zone.isValid()) zone = QTimeZone::systemTimeZone();
    const QDateTime local = utc.toTimeZone(zone);
    return fmt::friendlyDate(local.date(), today) + QStringLiteral(" · ") + local.time().toString(QStringLiteral("h:mm AP"));
}

const char* reminderTone(ReminderStatus status)
{
    switch (status) {
    case ReminderStatus::Scheduled: return "accent";
    case ReminderStatus::Fired: return "warning";
    case ReminderStatus::Done: return "accent";
    case ReminderStatus::Dismissed: return "neutral";
    }
    return "neutral";
}

} // namespace

RemindersPage::RemindersPage(ReminderService& reminderService, GoalService& goalService, PlanService& planService,
                             ChecklistService& checklistService, Clock& clock, QWidget* parent)
    : QWidget(parent)
    , m_reminderService(reminderService)
    , m_goalService(goalService)
    , m_planService(planService)
    , m_checklistService(checklistService)
    , m_clock(clock)
{
    m_canvas = makePageCanvas(this);
    QWidget* host = m_canvas.content;

    auto* header = new QHBoxLayout();
    header->setSpacing(12);
    auto* heading = new QVBoxLayout();
    heading->setSpacing(4);
    heading->addWidget(label(QStringLiteral("Reminders"), "pageTitle", host));
    heading->addWidget(wrapLabel(QStringLiteral("Gentle nudges for what matters. Orkinizer notifies you while it is running; anything due while it was closed waits here at your next launch."),
                                 "pageSubtitle", host));
    header->addLayout(heading, 1);
    QPushButton* newReminder = button(QStringLiteral("New reminder"), "primary", QStringLiteral("plus"), host);
    newReminder->setObjectName(QStringLiteral("newReminderButton"));
    connect(newReminder, &QPushButton::clicked, this, [this]() { createReminder(); });
    header->addWidget(newReminder, 0, Qt::AlignVCenter);
    m_canvas.layout->addLayout(header);

    auto* listHost = new QWidget(host);
    listHost->setObjectName(QStringLiteral("transparent"));
    m_listLayout = new QVBoxLayout(listHost);
    m_listLayout->setContentsMargins(0, 2, 0, 0);
    m_listLayout->setSpacing(12);
    m_canvas.layout->addWidget(listHost, 1);

    refresh();
}

QList<ReminderLinkOption> RemindersPage::buildLinkOptions() const
{
    QList<ReminderLinkOption> options;
    const Result<QList<Goal>> goals = m_goalService.list();
    if (goals.ok()) {
        for (const Goal& goal : goals.value) {
            options.append({ReminderLinkOption::Kind::Goal, goal.id, QStringLiteral("Goal: ") + validation::truncated(goal.title, 70)});
        }
    }
    const Result<QList<Plan>> plans = m_planService.list();
    if (plans.ok()) {
        for (const Plan& plan : plans.value) {
            options.append({ReminderLinkOption::Kind::Plan, plan.id, QStringLiteral("Plan: ") + validation::truncated(plan.title, 70)});
        }
    }
    const Result<QList<Checklist>> checklists = m_checklistService.listAllChecklists();
    if (checklists.ok()) {
        for (const Checklist& checklist : checklists.value) {
            if (checklist.kind != ChecklistKind::Action) continue;
            const Result<QList<ChecklistItem>> items = m_checklistService.items(checklist.id);
            if (!items.ok()) continue;
            for (const ChecklistItem& item : items.value) {
                options.append({ReminderLinkOption::Kind::ChecklistItem, item.id,
                                QStringLiteral("Checklist: %1 — %2").arg(validation::truncated(checklist.title, 40),
                                                                          validation::truncated(item.text, 60))});
            }
        }
    }
    return options;
}

QString RemindersPage::linkLabelFor(const Reminder& reminder) const
{
    if (reminder.goalId.has_value()) {
        const Result<std::optional<Goal>> goal = m_goalService.find(*reminder.goalId);
        if (goal.ok() && goal.value.has_value()) return QStringLiteral("Goal: ") + goal.value->title;
    }
    if (reminder.planId.has_value()) {
        const Result<std::optional<Plan>> plan = m_planService.find(*reminder.planId);
        if (plan.ok() && plan.value.has_value()) return QStringLiteral("Plan: ") + plan.value->title;
    }
    if (reminder.checklistItemId.has_value()) {
        const Result<QList<Checklist>> checklists = m_checklistService.listAllChecklists();
        if (checklists.ok()) {
            for (const Checklist& checklist : checklists.value) {
                if (checklist.kind != ChecklistKind::Action) continue;
                const Result<QList<ChecklistItem>> items = m_checklistService.items(checklist.id);
                if (!items.ok()) continue;
                for (const ChecklistItem& item : items.value) {
                    if (item.id == *reminder.checklistItemId) {
                        return QStringLiteral("Checklist: %1 — %2").arg(validation::truncated(checklist.title, 50),
                                                                        validation::truncated(item.text, 70));
                    }
                }
            }
        }
    }
    return {};
}

QString RemindersPage::scheduleSummary(const Reminder& reminder, const QDate& today) const
{
    const QString zone = fmt::timezoneLabel(reminder.timezoneId);
    QString base;
    if (reminder.recurrence != Recurrence::None) {
        const QString next = formatInZone(reminder.nextFireAtUtc, reminder.timezoneId, today);
        base = reminder.status == ReminderStatus::Fired
            ? QStringLiteral("%1  ·  Due since %2").arg(recurrenceLabel(reminder.recurrence), next)
            : QStringLiteral("%1  ·  Next %2").arg(recurrenceLabel(reminder.recurrence), next);
    } else {
        switch (reminder.status) {
        case ReminderStatus::Scheduled:
            base = QStringLiteral("Scheduled for ") + formatInZone(reminder.nextFireAtUtc, reminder.timezoneId, today);
            break;
        case ReminderStatus::Fired:
            base = QStringLiteral("Was due ") + formatInZone(reminder.nextFireAtUtc, reminder.timezoneId, today);
            break;
        case ReminderStatus::Done:
            base = QStringLiteral("Completed  ·  ") + fmt::updatedLabel(reminder.updatedAt, today);
            break;
        case ReminderStatus::Dismissed:
            base = QStringLiteral("Dismissed  ·  ") + fmt::updatedLabel(reminder.updatedAt, today);
            break;
        }
    }
    return base + QStringLiteral("  ·  ") + zone;
}

QWidget* RemindersPage::reminderCard(const Reminder& reminder, const QString& linkLabel, const QDate& today, bool due)
{
    auto* frame = card(due ? QStringLiteral("dueBanner") : QStringLiteral("card"), m_canvas.content);
    frame->setProperty("reminderId", reminder.id);
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(18, 14, 14, 14);
    layout->setSpacing(7);

    auto* top = new QHBoxLayout();
    top->setSpacing(8);
    QLabel* title = wrapLabel(reminder.title, "cardTitle", frame);
    top->addWidget(title, 1);
    top->addWidget(badge(reminderStatusLabel(reminder.status), reminderTone(reminder.status), frame), 0, Qt::AlignVCenter);

    QToolButton* edit = iconButton(QStringLiteral("edit"), QStringLiteral("Edit reminder"), "icon", frame);
    edit->setObjectName(QStringLiteral("reminderEditButton"));
    edit->setAccessibleName(QStringLiteral("Edit reminder %1").arg(reminder.title));
    connect(edit, &QToolButton::clicked, this, [this, reminder]() { editReminder(reminder); });
    top->addWidget(edit, 0, Qt::AlignVCenter);

    QToolButton* remove = iconButton(QStringLiteral("trash"), QStringLiteral("Delete reminder"), "iconDanger", frame);
    remove->setObjectName(QStringLiteral("reminderDeleteButton"));
    remove->setAccessibleName(QStringLiteral("Delete reminder %1").arg(reminder.title));
    connect(remove, &QToolButton::clicked, this, [this, reminder]() { deleteReminder(reminder); });
    top->addWidget(remove, 0, Qt::AlignVCenter);
    layout->addLayout(top);

    if (!reminder.notes.isEmpty()) {
        layout->addWidget(wrapLabel(reminder.notes, "muted", frame));
    }

    auto* scheduleRow = new QHBoxLayout();
    scheduleRow->setSpacing(6);
    auto* clockIcon = new QLabel(frame);
    clockIcon->setPixmap(icons::pixmap(QStringLiteral("clock"), QColor(due ? theme::kWarning : theme::kTextMuted), 14));
    scheduleRow->addWidget(clockIcon, 0, Qt::AlignVCenter);
    QLabel* schedule = wrapLabel(scheduleSummary(reminder, today), "meta", frame);
    if (due) schedule->setStyleSheet(QStringLiteral("color: #9A3F07; font-size: 11px; font-weight: 600;"));
    scheduleRow->addWidget(schedule, 1);
    layout->addLayout(scheduleRow);

    if (!linkLabel.isEmpty()) {
        auto* linkRow = new QHBoxLayout();
        linkRow->setSpacing(6);
        auto* tagIcon = new QLabel(frame);
        tagIcon->setPixmap(icons::pixmap(QStringLiteral("tag"), QColor(theme::kTextMuted), 14));
        linkRow->addWidget(tagIcon, 0, Qt::AlignVCenter);
        linkRow->addWidget(wrapLabel(linkLabel, "meta", frame), 1);
        layout->addLayout(linkRow);
    }

    if (due) {
        auto* actions = new QHBoxLayout();
        actions->setSpacing(6);
        QPushButton* done = button(QStringLiteral("Done"), "primary", QStringLiteral("check"), frame);
        done->setObjectName(QStringLiteral("reminderDoneButton"));
        done->setAccessibleName(QStringLiteral("Mark reminder %1 done").arg(reminder.title));
        const Id id = reminder.id;
        connect(done, &QPushButton::clicked, this, [this, id]() { completeReminder(id); });
        actions->addWidget(done);

        QPushButton* snooze = button(QStringLiteral("Snooze"), "secondary", {}, frame);
        snooze->setObjectName(QStringLiteral("reminderSnoozeButton"));
        snooze->setAccessibleName(QStringLiteral("Snooze reminder %1").arg(reminder.title));
        auto* menu = new QMenu(snooze);
        QAction* tenMinutes = menu->addAction(QStringLiteral("10 minutes"));
        QAction* oneHour = menu->addAction(QStringLiteral("1 hour"));
        QAction* tomorrow = menu->addAction(QStringLiteral("Tomorrow at 9:00 AM"));
        connect(tenMinutes, &QAction::triggered, this, [this, id]() {
            snoozeReminder(id, m_clock.nowUtc().addSecs(10 * 60));
        });
        connect(oneHour, &QAction::triggered, this, [this, id]() {
            snoozeReminder(id, m_clock.nowUtc().addSecs(60 * 60));
        });
        connect(tomorrow, &QAction::triggered, this, [this, id]() {
            snoozeReminder(id, QDateTime(m_clock.nowUtc().toLocalTime().date().addDays(1), QTime(9, 0)).toUTC());
        });
        snooze->setMenu(menu);
        actions->addWidget(snooze);

        QPushButton* dismiss = button(QStringLiteral("Dismiss"), "ghost", {}, frame);
        dismiss->setObjectName(QStringLiteral("reminderDismissButton"));
        dismiss->setAccessibleName(QStringLiteral("Dismiss reminder %1").arg(reminder.title));
        connect(dismiss, &QPushButton::clicked, this, [this, id]() { dismissReminder(id); });
        actions->addWidget(dismiss);
        actions->addStretch(1);
        layout->addLayout(actions);
    }
    return frame;
}

void RemindersPage::refresh()
{
    const int scrollPosition = m_canvas.scroll->verticalScrollBar()->value();
    clearLayout(m_listLayout);
    QWidget* host = m_canvas.content;

    const Result<QList<Reminder>> listed = m_reminderService.list();
    if (!listed.ok()) {
        m_listLayout->addWidget(wrapLabel(listed.error, "error", host));
        m_listLayout->addStretch(1);
        return;
    }
    const QList<Reminder>& all = listed.value;
    if (all.isEmpty()) {
        auto* wrapCard = card(QStringLiteral("card"), host);
        auto* wrapLayout = new QVBoxLayout(wrapCard);
        wrapLayout->setContentsMargins(0, 0, 0, 0);
        wrapLayout->addWidget(emptyState(QStringLiteral("bell"), QStringLiteral("Nothing to remind you about yet"),
                                         QStringLiteral("Create a one-time reminder or a daily, weekly, or monthly nudge. It will ring while Orkinizer is running, and wait in Due now if you open the app later."),
                                         QStringLiteral("New reminder"), [this]() { createReminder(); }, wrapCard));
        m_listLayout->addWidget(wrapCard);
        m_listLayout->addStretch(1);
        return;
    }

    QList<Reminder> due;
    QList<Reminder> upcoming;
    QList<Reminder> history;
    for (const Reminder& reminder : all) {
        if (reminder.status == ReminderStatus::Fired) due.append(reminder);
        else if (reminder.status == ReminderStatus::Scheduled) upcoming.append(reminder);
        else history.append(reminder);
    }
    const auto byNextFire = [](const Reminder& a, const Reminder& b) { return a.nextFireAtUtc < b.nextFireAtUtc; };
    std::sort(due.begin(), due.end(), byNextFire);
    std::sort(upcoming.begin(), upcoming.end(), byNextFire);
    std::sort(history.begin(), history.end(), [](const Reminder& a, const Reminder& b) { return a.updatedAt > b.updatedAt; });

    const QDate today = m_clock.nowUtc().toLocalTime().date();
    const auto addSection = [this, &today](const QString& title, const QList<Reminder>& reminders, bool isDue) {
        if (reminders.isEmpty()) return;
        m_listLayout->addWidget(sectionHeader(QStringLiteral("%1 (%2)").arg(title).arg(reminders.size()), {}, {}, m_canvas.content));
        for (const Reminder& reminder : reminders) {
            m_listLayout->addWidget(reminderCard(reminder, linkLabelFor(reminder), today, isDue));
        }
    };
    addSection(QStringLiteral("Due now"), due, true);
    addSection(QStringLiteral("Upcoming"), upcoming, false);
    addSection(QStringLiteral("History"), history, false);
    m_listLayout->addStretch(1);

    const int position = scrollPosition;
    QTimer::singleShot(0, this, [this, position]() { m_canvas.scroll->verticalScrollBar()->setValue(position); });
}

void RemindersPage::beginCreateReminder()
{
    createReminder();
}

void RemindersPage::createReminder()
{
    ReminderDialog dialog(this, m_clock, buildLinkOptions());
    if (dialog.exec() != QDialog::Accepted) return;
    const Result<Id> created = m_reminderService.create(dialog.input());
    if (!created.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not create the reminder"), created.error);
        return;
    }
    refresh();
    emit dataChanged();
    emit notifyRequested(QStringLiteral("Reminder created."), false);
}

void RemindersPage::editReminder(const Reminder& reminder)
{
    ReminderDialog dialog(this, m_clock, buildLinkOptions(), reminder);
    if (dialog.exec() != QDialog::Accepted) return;
    const std::optional<ReminderScheduleInput> schedule = dialog.scheduleChanged()
        ? std::optional<ReminderScheduleInput>(dialog.schedule())
        : std::nullopt;
    const Status status = m_reminderService.update(reminder.id, dialog.details(), schedule);
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not update the reminder"), status.error);
        return;
    }
    refresh();
    emit dataChanged();
    emit notifyRequested(QStringLiteral("Reminder saved."), false);
}

void RemindersPage::deleteReminder(const Reminder& reminder)
{
    if (!confirmDestructive(this, QStringLiteral("Delete this reminder?"),
                            QStringLiteral("\"%1\" and its schedule will be permanently deleted. This cannot be undone.").arg(reminder.title),
                            QStringLiteral("Delete reminder"))) {
        return;
    }
    const Status status = m_reminderService.remove(reminder.id);
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not delete the reminder"), status.error);
        return;
    }
    refresh();
    emit dataChanged();
    emit notifyRequested(QStringLiteral("Reminder deleted."), false);
}

void RemindersPage::completeReminder(const Id& id)
{
    const Status status = m_reminderService.complete(id);
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not complete the reminder"), status.error);
    }
    refresh();
    emit dataChanged();
}

void RemindersPage::dismissReminder(const Id& id)
{
    const Status status = m_reminderService.dismiss(id);
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not dismiss the reminder"), status.error);
    }
    refresh();
    emit dataChanged();
}

void RemindersPage::snoozeReminder(const Id& id, const QDateTime& untilUtc)
{
    const Status status = m_reminderService.snooze(id, untilUtc);
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not snooze the reminder"), status.error);
    }
    refresh();
    emit dataChanged();
    emit notifyRequested(QStringLiteral("Reminder snoozed."), false);
}

} // namespace ork::ui
