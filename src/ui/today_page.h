#pragma once

#include "services/checklist_service.h"
#include "services/reminder_service.h"
#include "services/today_service.h"

#include <QWidget>

class QScrollArea;
class QVBoxLayout;

namespace ork {
class Clock;
}

namespace ork::ui {

class TodayPage final : public QWidget {
    Q_OBJECT
public:
    TodayPage(TodayService& todayService, ReminderService& reminderService, ChecklistService& checklistService,
              Clock& clock, QWidget* parent = nullptr);

public slots:
    void refresh();

signals:
    void openPlanRequested(const Id& planId);
    void openRemindersRequested();
    void createGoalRequested();
    void newPlanRequested();
    void dataChanged();

private:
    void buildContent(const TodayData& data);
    void completeReminder(const Id& reminderId);
    void snoozeReminder(const Id& reminderId, int minutes);
    void completeChecklistItem(const Id& itemId);

    TodayService& m_todayService;
    ReminderService& m_reminderService;
    ChecklistService& m_checklistService;
    Clock& m_clock;
    QScrollArea* m_scroll = nullptr;
    QWidget* m_content = nullptr;
    QVBoxLayout* m_contentLayout = nullptr;
};

} // namespace ork::ui
