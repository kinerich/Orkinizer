#pragma once

#include "../data/database.h"
#include "../platform/clock.h"
#include "../platform/notification_port.h"
#include "../platform/reminder_scheduler.h"
#include "../services/backup_service.h"
#include "../services/checklist_service.h"
#include "../services/goal_service.h"
#include "../services/library_service.h"
#include "../services/plan_service.h"
#include "../services/reminder_service.h"
#include "../services/today_service.h"

#include <QMainWindow>

class QButtonGroup;
class QFrame;
class QLabel;
class QPushButton;
class QStackedWidget;
class QTimer;

namespace ork::ui {

class TodayPage;
class GoalsPage;
class PlansPage;
class LibraryPage;
class RemindersPage;
class SettingsPage;
class AnalyticsPage;
class AssistantPage;

class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(Database& database, Clock& clock, NotificationPort& notifier, QWidget* parent = nullptr);

    void start();
    void showToast(const QString& message, bool error = false);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void buildUi();
    QWidget* buildSidebar();
    QWidget* buildContent();
    void navigateTo(int index);
    void refreshAll();
    void refreshDueBanner();
    void handleSchedulerChange();
    void updateReminderNavCount(int count);
    void showQuickAddMenu();
    void positionToast();

    Database& m_database;
    Clock& m_clock;
    NotificationPort& m_notifier;

    GoalService m_goalService;
    PlanService m_planService;
    ChecklistService m_checklistService;
    LibraryService m_libraryService;
    ReminderService m_reminderService;
    TodayService m_todayService;
    BackupService m_backupService;
    ReminderScheduler m_scheduler;

    QButtonGroup* m_navGroup = nullptr;
    QPushButton* m_quickAddButton = nullptr;
    QPushButton* m_remindersNavButton = nullptr;
    QStackedWidget* m_stack = nullptr;
    QFrame* m_dueBanner = nullptr;
    QLabel* m_dueBannerLabel = nullptr;
    QFrame* m_toast = nullptr;
    QLabel* m_toastLabel = nullptr;
    QTimer* m_toastTimer = nullptr;

    TodayPage* m_todayPage = nullptr;
    GoalsPage* m_goalsPage = nullptr;
    PlansPage* m_plansPage = nullptr;
    LibraryPage* m_libraryPage = nullptr;
    RemindersPage* m_remindersPage = nullptr;
    SettingsPage* m_settingsPage = nullptr;
    AnalyticsPage* m_analyticsPage = nullptr;
    AssistantPage* m_assistantPage = nullptr;
};

} // namespace ork::ui
