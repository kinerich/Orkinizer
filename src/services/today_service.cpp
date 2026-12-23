#include "services/today_service.h"

#include "data/checklist_repository.h"
#include "data/goal_repository.h"
#include "data/plan_repository.h"
#include "data/reminder_repository.h"
#include "domain/reminder_schedule.h"
#include "domain/validation.h"

#include <QHash>

namespace ork {

TodayService::TodayService(Database& db, Clock& clock)
    : m_db(db)
    , m_clock(clock)
{
}

Result<TodayData> TodayService::load() const
{
    const QDateTime now = m_clock.nowUtc().toUTC();
    const QTimeZone zone = QTimeZone::systemTimeZone();
    const QDate today = now.toTimeZone(zone).date();
    const QDateTime startToday = schedule::localToUtc(today, QTime(0, 0), zone).value_or(QDateTime(today, QTime(0, 0), zone).toUTC());
    const QDateTime startTomorrow = schedule::localToUtc(today.addDays(1), QTime(0, 0), zone).value_or(QDateTime(today.addDays(1), QTime(0, 0), zone).toUTC());
    const QDateTime horizonEnd = schedule::localToUtc(today.addDays(8), QTime(0, 0), zone).value_or(QDateTime(today.addDays(8), QTime(0, 0), zone).toUTC());

    TodayData data;
    data.localToday = today;

    const GoalRepository goalsRepo(m_db);
    const PlanRepository plansRepo(m_db);
    const ChecklistRepository checklistsRepo(m_db);
    const ReminderRepository remindersRepo(m_db);

    const Result<QList<Goal>> goals = goalsRepo.list();
    if (!goals.ok()) return Result<TodayData>::failure(goals.error);
    QHash<Id, QString> goalTitles;
    for (const Goal& goal : goals.value) {
        goalTitles.insert(goal.id, goal.title);
    }

    const Result<QList<Plan>> plans = plansRepo.list();
    if (!plans.ok()) return Result<TodayData>::failure(plans.error);
    QHash<Id, Plan> plansById;
    for (const Plan& plan : plans.value) {
        plansById.insert(plan.id, plan);
    }

    const auto openPlan = [](const Plan& plan) {
        return plan.status == PlanStatus::Planned || plan.status == PlanStatus::InProgress;
    };

    for (const Plan& plan : plans.value) {
        if (!openPlan(plan) || !plan.plannedForUtc.has_value()) {
            continue;
        }
        const QDateTime when = plan.plannedForUtc->toUTC();
        TodayPlanItem item{plan, plan.goalId.has_value() ? goalTitles.value(*plan.goalId) : QString()};
        if (when < startToday) {
            data.overduePlans.append(item);
        } else if (when < startTomorrow) {
            data.todayPlans.append(item);
        } else if (when < horizonEnd) {
            data.upcomingPlans.append(item);
        }
    }

    const auto appendPlanChecklistItems = [&](const TodayPlanItem& planItem, bool overdue) {
        const Result<QList<Checklist>> checklists = checklistsRepo.listForPlan(planItem.plan.id);
        if (!checklists.ok()) return Result<bool>::failure(checklists.error);
        for (const Checklist& checklist : checklists.value) {
            const Result<QList<ChecklistItem>> items = checklistsRepo.listItems(checklist.id);
            if (!items.ok()) return Result<bool>::failure(items.error);
            for (const ChecklistItem& item : items.value) {
                if (item.done) continue;
                TodayChecklistItem entry;
                entry.item = item;
                entry.checklistId = checklist.id;
                entry.checklistTitle = checklist.title;
                entry.planId = planItem.plan.id;
                entry.planTitle = planItem.plan.title;
                entry.planWhenUtc = *planItem.plan.plannedForUtc;
                entry.planOverdue = overdue;
                data.planChecklistItems.append(entry);
            }
        }
        return Result<bool>::success(true);
    };

    for (const TodayPlanItem& item : data.overduePlans) {
        const Result<bool> appended = appendPlanChecklistItems(item, true);
        if (!appended.ok()) return Result<TodayData>::failure(appended.error);
    }
    for (const TodayPlanItem& item : data.todayPlans) {
        const Result<bool> appended = appendPlanChecklistItems(item, false);
        if (!appended.ok()) return Result<TodayData>::failure(appended.error);
    }

    const Result<QList<Reminder>> reminders = remindersRepo.list();
    if (!reminders.ok()) return Result<TodayData>::failure(reminders.error);

    QHash<Id, Checklist> checklistCache;
    const auto linkLabelFor = [&](const Reminder& reminder) -> QString {
        if (reminder.goalId.has_value()) {
            const QString title = goalTitles.value(*reminder.goalId);
            if (!title.isEmpty()) return QStringLiteral("Goal: ") + title;
        }
        if (reminder.planId.has_value()) {
            const Plan plan = plansById.value(*reminder.planId);
            if (!plan.title.isEmpty()) return QStringLiteral("Plan: ") + plan.title;
        }
        if (reminder.checklistItemId.has_value()) {
            const Result<std::optional<ChecklistItem>> item = checklistsRepo.findItemById(*reminder.checklistItemId);
            if (item.ok() && item.value.has_value()) {
                if (!checklistCache.contains(item.value->checklistId)) {
                    const Result<std::optional<Checklist>> checklist = checklistsRepo.findById(item.value->checklistId);
                    if (checklist.ok() && checklist.value.has_value()) {
                        checklistCache.insert(item.value->checklistId, *checklist.value);
                    }
                }
                const QString title = checklistCache.value(item.value->checklistId).title;
                return QStringLiteral("Checklist: ") + title + QStringLiteral(" — ") + validation::truncated(item.value->text, 60);
            }
        }
        return {};
    };

    for (const Reminder& reminder : reminders.value) {
        const TodayReminderItem item{reminder, linkLabelFor(reminder)};
        if (reminder.status == ReminderStatus::Fired) {
            data.dueReminders.append(item);
        } else if (reminder.status == ReminderStatus::Scheduled) {
            const QDateTime next = reminder.nextFireAtUtc.toUTC();
            if (next < now) {
                data.dueReminders.append(item);
            } else if (next < startTomorrow) {
                data.todayReminders.append(item);
            } else if (next < horizonEnd) {
                data.upcomingReminders.append(item);
            }
        }
    }

    return Result<TodayData>::success(data);
}

} // namespace ork
