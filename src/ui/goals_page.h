#pragma once

#include "services/checklist_service.h"
#include "services/goal_service.h"
#include "services/library_service.h"
#include "services/plan_service.h"
#include "ui/widgets.h"

#include <QWidget>

class QStackedWidget;

namespace ork {
class Clock;
}

namespace ork::ui {

class GoalsPage final : public QWidget {
    Q_OBJECT
public:
    GoalsPage(GoalService& goalService, PlanService& planService, ChecklistService& checklistService,
              LibraryService& libraryService, Clock& clock, QWidget* parent = nullptr);

    void refresh();
    void showGoal(const Id& goalId);
    void beginCreateGoal();

signals:
    void openPlanRequested(const Id& planId);
    void dataChanged();

private:
    void buildList();
    void buildDetail();
    void editCurrentGoal();
    void addPlanForGoal();
    void addChecklistForGoal();
    void addChecklistFromTemplate();
    void addProgressForGoal();
    void addNoteForGoal();
    QList<Goal> allGoals() const;

    GoalService& m_goalService;
    PlanService& m_planService;
    ChecklistService& m_checklistService;
    LibraryService& m_libraryService;
    Clock& m_clock;
    QStackedWidget* m_stack = nullptr;
    PageCanvas m_listCanvas;
    PageCanvas m_detailCanvas;
    QString m_filterKey = QStringLiteral("all");
    Id m_currentGoalId;
};

} // namespace ork::ui
