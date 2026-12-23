#pragma once

#include "services/checklist_service.h"
#include "services/goal_service.h"
#include "services/library_service.h"
#include "services/plan_service.h"
#include "ui/widgets.h"

#include <QSet>
#include <QWidget>

class QLineEdit;
class QPushButton;

namespace ork {
class Clock;
}

namespace ork::ui {

class FlowLayout;

class LibraryPage final : public QWidget {
    Q_OBJECT
public:
    LibraryPage(LibraryService& libraryService, ChecklistService& checklistService, GoalService& goalService,
                PlanService& planService, Clock& clock, QWidget* parent = nullptr);

    void refresh();
    void beginCreateNote();
    void beginCreateTemplate();

signals:
    void dataChanged();
    void notifyRequested(const QString& message, bool error);

private:
    enum class Tab { Notes, Templates };

    void setTab(Tab tab);
    void refreshTagChips();
    void rebuildList();
    void rebuildNotes();
    void rebuildTemplates();
    QSet<QString>& selectedTags();
    QStringList selectedTagsList() const;
    void clearFilters();
    void createNote();
    void createTemplate();
    void editNote(const Note& note);
    void deleteNote(const Note& note);
    void editTemplate(const Checklist& checklist);
    void duplicateTemplate(const Checklist& checklist);
    void deleteTemplate(const Checklist& checklist);
    void copyTemplateToGoal(const Checklist& checklist);
    void copyTemplateToPlan(const Checklist& checklist);
    QList<Goal> allGoals() const;

    LibraryService& m_libraryService;
    ChecklistService& m_checklistService;
    GoalService& m_goalService;
    PlanService& m_planService;
    Clock& m_clock;
    PageCanvas m_canvas;
    Tab m_tab = Tab::Notes;
    QString m_query;
    QSet<QString> m_selectedNoteTags;
    QSet<QString> m_selectedTemplateTags;
    QLineEdit* m_search = nullptr;
    QPushButton* m_newButton = nullptr;
    QPushButton* m_notesTab = nullptr;
    QPushButton* m_templatesTab = nullptr;
    QWidget* m_tagsHost = nullptr;
    FlowLayout* m_tagsLayout = nullptr;
    QVBoxLayout* m_listLayout = nullptr;
};

} // namespace ork::ui
