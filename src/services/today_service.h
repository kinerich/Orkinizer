#pragma once

#include "data/database.h"
#include "domain/models.h"
#include "domain/result.h"
#include "platform/clock.h"

namespace ork {

struct TodayPlanItem {
    Plan plan;
    QString goalTitle;
};

struct TodayChecklistItem {
    ChecklistItem item;
    QString checklistId;
    QString checklistTitle;
    QString planId;
    QString planTitle;
    QDateTime planWhenUtc;
    bool planOverdue = false;
};

struct TodayReminderItem {
    Reminder reminder;
    QString linkLabel;
};

struct TodayData {
    QList<TodayPlanItem> overduePlans;
    QList<TodayPlanItem> todayPlans;
    QList<TodayPlanItem> upcomingPlans;
    QList<TodayChecklistItem> planChecklistItems;
    QList<TodayReminderItem> dueReminders;
    QList<TodayReminderItem> todayReminders;
    QList<TodayReminderItem> upcomingReminders;
    QDate localToday;
};

class TodayService {
public:
    TodayService(Database& db, Clock& clock);

    Result<TodayData> load() const;

private:
    Database& m_db;
    Clock& m_clock;
};

} // namespace ork
