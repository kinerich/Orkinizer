#pragma once

#include "services/checklist_service.h"
#include "services/goal_service.h"
#include "services/plan_service.h"
#include "services/reminder_service.h"
#include "ui/dialogs.h"
#include "ui/widgets.h"

#include <QWidget>

class QVBoxLayout;

namespace ork {
class Clock;
}

namespace ork::ui {

class RemindersPage final : public QWidget {
    Q_OBJECT
public:
    RemindersPage(ReminderService& reminderService, GoalService& goalService, PlanService& planService,
                  ChecklistService& checklistService, Clock& clock, QWidget* parent = nullptr);

    void refresh();
    void beginCreateReminder();

signals:
    void dataChanged();
    void notifyRequested(const QString& message, bool error);

private:
    QList<ReminderLinkOption> buildLinkOptions() const;
    QString linkLabelFor(const Reminder& reminder) const;
    QString scheduleSummary(const Reminder& reminder, const QDate& today) const;
    void createReminder();
    void editReminder(const Reminder& reminder);
    void deleteReminder(const Reminder& reminder);
    void completeReminder(const Id& id);
    void dismissReminder(const Id& id);
    void snoozeReminder(const Id& id, const QDateTime& untilUtc);
    QWidget* reminderCard(const Reminder& reminder, const QString& linkLabel, const QDate& today, bool due);

    ReminderService& m_reminderService;
    GoalService& m_goalService;
    PlanService& m_planService;
    ChecklistService& m_checklistService;
    Clock& m_clock;
    PageCanvas m_canvas;
    QVBoxLayout* m_listLayout = nullptr;
};

} // namespace ork::ui
