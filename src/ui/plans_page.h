#pragma once

#include "services/checklist_service.h"
#include "services/goal_service.h"
#include "services/plan_service.h"
#include "ui/widgets.h"

#include <QWidget>

class QStackedWidget;

namespace ork {
class Clock;
}

namespace ork::ui {

class PlansPage final : public QWidget {
    Q_OBJECT
public:
    PlansPage(PlanService& planService, GoalService& goalService, ChecklistService& checklistService,
              Clock& clock, QWidget* parent = nullptr);

    void refresh();
    void showPlan(const Id& planId);
    void beginCreatePlan();

signals:
    void openGoalRequested(const Id& goalId);
    void dataChanged();

private:
    void buildList();
    void buildDetail();
    QString goalTitleFor(const Id& goalId) const;
    void editCurrentPlan();
    void addChecklistForPlan();
    void addChecklistFromTemplate();

    PlanService& m_planService;
    GoalService& m_goalService;
    ChecklistService& m_checklistService;
    Clock& m_clock;
    QStackedWidget* m_stack = nullptr;
    PageCanvas m_listCanvas;
    PageCanvas m_detailCanvas;
    QString m_filterKey = QStringLiteral("all");
    Id m_currentPlanId;
};

} // namespace ork::ui
