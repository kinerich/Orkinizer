#include "ui/library_page.h"

#include "platform/clock.h"

#include "domain/validation.h"
#include "ui/dialogs.h"
#include "ui/format_utils.h"
#include "ui/icons.h"
#include "ui/theme.h"

#include <QButtonGroup>
#include <QFrame>
#include <QHash>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QVBoxLayout>

#include <algorithm>

namespace ork::ui {

LibraryPage::LibraryPage(LibraryService& libraryService, ChecklistService& checklistService, GoalService& goalService,
                         PlanService& planService, Clock& clock, QWidget* parent)
    : QWidget(parent)
    , m_libraryService(libraryService)
    , m_checklistService(checklistService)
    , m_goalService(goalService)
    , m_planService(planService)
    , m_clock(clock)
{
    m_canvas = makePageCanvas(this);
    QWidget* host = m_canvas.content;

    auto* header = new QHBoxLayout();
    header->setSpacing(12);
    auto* heading = new QVBoxLayout();
    heading->setSpacing(4);
    heading->addWidget(label(QStringLiteral("Library"), "pageTitle", host));
    heading->addWidget(label(QStringLiteral("Your learning notes and reusable checklists, kept in one calm place."),
                             "pageSubtitle", host));
    header->addLayout(heading, 1);
    m_newButton = button(QStringLiteral("New note"), "primary", QStringLiteral("plus"), host);
    m_newButton->setObjectName(QStringLiteral("libraryNewButton"));
    connect(m_newButton, &QPushButton::clicked, this, [this]() {
        if (m_tab == Tab::Notes) createNote();
        else createTemplate();
    });
    header->addWidget(m_newButton, 0, Qt::AlignVCenter);
    m_canvas.layout->addLayout(header);

    auto* segmentRow = new QHBoxLayout();
    segmentRow->setSpacing(8);
    auto* segmentBar = card(QStringLiteral("segmentBar"), host);
    auto* segmentLayout = new QHBoxLayout(segmentBar);
    segmentLayout->setContentsMargins(3, 3, 3, 3);
    segmentLayout->setSpacing(2);
    m_notesTab = new QPushButton(QStringLiteral("Notes"), segmentBar);
    m_notesTab->setObjectName(QStringLiteral("libraryNotesTab"));
    m_notesTab->setCheckable(true);
    m_notesTab->setChecked(true);
    m_notesTab->setCursor(Qt::PointingHandCursor);
    m_notesTab->setProperty("role", QStringLiteral("segment"));
    m_notesTab->setMinimumWidth(110);
    m_templatesTab = new QPushButton(QStringLiteral("Checklist templates"), segmentBar);
    m_templatesTab->setObjectName(QStringLiteral("libraryTemplatesTab"));
    m_templatesTab->setCheckable(true);
    m_templatesTab->setCursor(Qt::PointingHandCursor);
    m_templatesTab->setProperty("role", QStringLiteral("segment"));
    auto* group = new QButtonGroup(this);
    group->setExclusive(true);
    group->addButton(m_notesTab);
    group->addButton(m_templatesTab);
    connect(m_notesTab, &QPushButton::clicked, this, [this]() { setTab(Tab::Notes); });
    connect(m_templatesTab, &QPushButton::clicked, this, [this]() { setTab(Tab::Templates); });
    segmentLayout->addWidget(m_notesTab);
    segmentLayout->addWidget(m_templatesTab);
    segmentRow->addWidget(segmentBar);
    segmentRow->addStretch(1);
    m_canvas.layout->addLayout(segmentRow);

    auto* filterCard = card(QStringLiteral("softCard"), host);
    auto* filterLayout = new QVBoxLayout(filterCard);
    filterLayout->setContentsMargins(12, 12, 12, 12);
    filterLayout->setSpacing(10);
    m_search = new QLineEdit(filterCard);
    m_search->setObjectName(QStringLiteral("librarySearchEdit"));
    m_search->setPlaceholderText(QStringLiteral("Search notes and templates..."));
    m_search->setClearButtonEnabled(true);
    m_search->addAction(icons::icon(QStringLiteral("search"), QColor(theme::kTextMuted), 16), QLineEdit::LeadingPosition);
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString& text) {
        m_query = text;
        rebuildList();
    });
    filterLayout->addWidget(m_search);

    auto* tagsLabel = label(QStringLiteral("Filter by tag"), "fieldLabel", filterCard);
    filterLayout->addWidget(tagsLabel);
    m_tagsHost = new QWidget(filterCard);
    m_tagsHost->setObjectName(QStringLiteral("transparent"));
    m_tagsLayout = new FlowLayout(m_tagsHost, 6, 6);
    filterLayout->addWidget(m_tagsHost);
    m_canvas.layout->addWidget(filterCard);

    auto* listHost = new QWidget(host);
    listHost->setObjectName(QStringLiteral("transparent"));
    m_listLayout = new QVBoxLayout(listHost);
    m_listLayout->setContentsMargins(0, 2, 0, 0);
    m_listLayout->setSpacing(12);
    m_canvas.layout->addWidget(listHost, 1);

    refresh();
}

void LibraryPage::refresh()
{
    refreshTagChips();
    rebuildList();
}

void LibraryPage::beginCreateNote()
{
    m_notesTab->setChecked(true);
    setTab(Tab::Notes);
    createNote();
}

void LibraryPage::beginCreateTemplate()
{
    m_templatesTab->setChecked(true);
    setTab(Tab::Templates);
    createTemplate();
}

QSet<QString>& LibraryPage::selectedTags()
{
    return m_tab == Tab::Notes ? m_selectedNoteTags : m_selectedTemplateTags;
}

QStringList LibraryPage::selectedTagsList() const
{
    const QSet<QString>& selected = m_tab == Tab::Notes ? m_selectedNoteTags : m_selectedTemplateTags;
    QStringList list = QStringList(selected.begin(), selected.end());
    list.sort();
    return list;
}

void LibraryPage::setTab(Tab tab)
{
    if (m_tab == tab) return;
    m_tab = tab;
    m_notesTab->setChecked(m_tab == Tab::Notes);
    m_templatesTab->setChecked(m_tab == Tab::Templates);
    m_newButton->setText(m_tab == Tab::Notes ? QStringLiteral("New note") : QStringLiteral("New template"));
    refreshTagChips();
    rebuildList();
    m_canvas.scroll->verticalScrollBar()->setValue(0);
}

void LibraryPage::refreshTagChips()
{
    clearLayout(m_tagsLayout);
    QStringList tags;
    if (m_tab == Tab::Notes) {
        const Result<QStringList> result = m_libraryService.allNoteTags();
        if (result.ok()) tags = result.value;
    } else {
        const Result<QList<Checklist>> templates = m_checklistService.listTemplates();
        if (templates.ok()) {
            QSet<QString> set;
            for (const Checklist& t : templates.value) {
                for (const QString& tag : t.tags) set.insert(tag);
            }
            tags = QStringList(set.begin(), set.end());
            tags.sort();
        }
    }
    QSet<QString>& selected = selectedTags();
    for (auto it = selected.begin(); it != selected.end();) {
        if (!tags.contains(*it)) it = selected.erase(it);
        else ++it;
    }
    if (tags.isEmpty()) {
        m_tagsLayout->addWidget(label(QStringLiteral("No tags yet. Add tags when you create or edit an item."), "meta", m_tagsHost));
        return;
    }
    for (const QString& tag : tags) {
        auto* chip = new QPushButton(QStringLiteral("#") + tag, m_tagsHost);
        chip->setObjectName(QStringLiteral("libraryTagChip"));
        chip->setProperty("tag", tag);
        chip->setCheckable(true);
        chip->setChecked(selected.contains(tag));
        chip->setCursor(Qt::PointingHandCursor);
        chip->setProperty("role", QStringLiteral("chip"));
        chip->setAccessibleName(QStringLiteral("Filter by tag %1").arg(tag));
        connect(chip, &QPushButton::clicked, this, [this, tag](bool checked) {
            QSet<QString>& active = selectedTags();
            if (checked) active.insert(tag);
            else active.remove(tag);
            rebuildList();
        });
        m_tagsLayout->addWidget(chip);
    }
    m_tagsHost->updateGeometry();
}

void LibraryPage::clearFilters()
{
    m_query.clear();
    if (m_search) {
        m_search->blockSignals(true);
        m_search->clear();
        m_search->blockSignals(false);
    }
    selectedTags().clear();
    refreshTagChips();
    rebuildList();
}

void LibraryPage::rebuildList()
{
    clearLayout(m_listLayout);
    if (m_tab == Tab::Notes) rebuildNotes();
    else rebuildTemplates();
    m_listLayout->addStretch(1);
}

void LibraryPage::rebuildNotes()
{
    QWidget* host = m_canvas.content;
    const bool filtersActive = !m_query.trimmed().isEmpty() || !m_selectedNoteTags.isEmpty();
    const Result<QList<Note>> notes = m_libraryService.searchNotes(m_query, selectedTagsList());
    if (!notes.ok()) {
        m_listLayout->addWidget(wrapLabel(notes.error, "error", host));
        return;
    }
    if (notes.value.isEmpty()) {
        auto* wrapCard = card(QStringLiteral("card"), host);
        auto* wrapLayout = new QVBoxLayout(wrapCard);
        wrapLayout->setContentsMargins(0, 0, 0, 0);
        if (filtersActive) {
            wrapLayout->addWidget(emptyState(QStringLiteral("search"), QStringLiteral("No notes match"),
                                             QStringLiteral("Try a different search, or clear a tag filter."),
                                             QStringLiteral("Clear filters"), [this]() { clearFilters(); }, wrapCard));
        } else {
            wrapLayout->addWidget(emptyState(QStringLiteral("notes"), QStringLiteral("Capture what you're learning"),
                                             QStringLiteral("Notes are Markdown pages for research, reflections, and references. Tag them and link them to goals so they are easy to find again."),
                                             QStringLiteral("New note"), [this]() { createNote(); }, wrapCard));
        }
        m_listLayout->addWidget(wrapCard);
        return;
    }

    QHash<Id, QString> goalTitles;
    const QList<Goal> goals = allGoals();
    for (const Goal& goal : goals) goalTitles.insert(goal.id, goal.title);

    const QDate today = m_clock.nowUtc().toLocalTime().date();
    for (const Note& note : notes.value) {
        auto* noteCard = card(QStringLiteral("card"), host);
        noteCard->setProperty("noteId", note.id);
        auto* layout = new QVBoxLayout(noteCard);
        layout->setContentsMargins(18, 14, 14, 14);
        layout->setSpacing(6);

        auto* top = new QHBoxLayout();
        top->setSpacing(6);
        QLabel* title = label(note.title, "cardTitle", noteCard);
        title->setWordWrap(true);
        top->addWidget(title, 1);
        QPushButton* open = button(QStringLiteral("Open"), "ghost", {}, noteCard);
        open->setObjectName(QStringLiteral("noteOpenButton"));
        open->setAccessibleName(QStringLiteral("Open note %1").arg(note.title));
        connect(open, &QPushButton::clicked, this, [this, note]() { editNote(note); });
        top->addWidget(open);
        QToolButton* remove = iconButton(QStringLiteral("trash"), QStringLiteral("Delete note"), "iconDanger", noteCard);
        remove->setObjectName(QStringLiteral("noteDeleteButton"));
        remove->setAccessibleName(QStringLiteral("Delete note %1").arg(note.title));
        connect(remove, &QToolButton::clicked, this, [this, note]() { deleteNote(note); });
        top->addWidget(remove);
        layout->addLayout(top);

        const QString preview = fmt::plainPreview(note.bodyMarkdown, 230);
        if (!preview.isEmpty()) {
            layout->addWidget(wrapLabel(preview, "muted", noteCard));
        }
        if (!note.tags.isEmpty()) {
            auto* tagRow = new QHBoxLayout();
            tagRow->setSpacing(5);
            for (const QString& tag : note.tags) {
                tagRow->addWidget(label(QStringLiteral("#") + tag, "tag", noteCard));
            }
            tagRow->addStretch(1);
            layout->addLayout(tagRow);
        }
        QStringList meta;
        if (note.goalId.has_value() && goalTitles.contains(*note.goalId)) {
            meta.append(QStringLiteral("Goal: ") + goalTitles.value(*note.goalId));
        }
        meta.append(fmt::updatedLabel(note.updatedAt, today));
        layout->addWidget(wrapLabel(meta.join(QStringLiteral("  ·  ")), "meta", noteCard));
        m_listLayout->addWidget(noteCard);
    }
}

void LibraryPage::rebuildTemplates()
{
    QWidget* host = m_canvas.content;
    const Result<QList<Checklist>> templateResult = m_checklistService.listTemplates();
    if (!templateResult.ok()) {
        m_listLayout->addWidget(wrapLabel(templateResult.error, "error", host));
        return;
    }
    const QList<Checklist>& all = templateResult.value;
    const QString query = m_query.trimmed();
    const bool filtersActive = !query.isEmpty() || !m_selectedTemplateTags.isEmpty();

    QList<Checklist> visible;
    for (const Checklist& t : all) {
        if (!query.isEmpty() && !t.title.contains(query, Qt::CaseInsensitive)
            && !t.description.contains(query, Qt::CaseInsensitive)) {
            bool tagMatches = false;
            for (const QString& tag : t.tags) {
                if (tag.contains(query, Qt::CaseInsensitive)) { tagMatches = true; break; }
            }
            if (!tagMatches) continue;
        }
        bool hasAllTags = true;
        for (const QString& tag : m_selectedTemplateTags) {
            if (!t.tags.contains(tag)) { hasAllTags = false; break; }
        }
        if (hasAllTags) visible.append(t);
    }

    if (visible.isEmpty()) {
        auto* wrapCard = card(QStringLiteral("card"), host);
        auto* wrapLayout = new QVBoxLayout(wrapCard);
        wrapLayout->setContentsMargins(0, 0, 0, 0);
        if (filtersActive) {
            wrapLayout->addWidget(emptyState(QStringLiteral("search"), QStringLiteral("No templates match"),
                                             QStringLiteral("Try a different search, or clear a tag filter."),
                                             QStringLiteral("Clear filters"), [this]() { clearFilters(); }, wrapCard));
        } else {
            wrapLayout->addWidget(emptyState(QStringLiteral("checklist"), QStringLiteral("Build a reusable checklist"),
                                             QStringLiteral("Templates are step lists you can copy into any goal or plan — packing lists, weekly reviews, launch checklists, and more."),
                                             QStringLiteral("New template"), [this]() { createTemplate(); }, wrapCard));
        }
        m_listLayout->addWidget(wrapCard);
        return;
    }

    const QDate today = m_clock.nowUtc().toLocalTime().date();
    for (const Checklist& checklist : visible) {
        const Result<QList<ChecklistItem>> itemsResult = m_checklistService.items(checklist.id);
        const QList<ChecklistItem> items = itemsResult.ok() ? itemsResult.value : QList<ChecklistItem>{};

        auto* templateCard = card(QStringLiteral("card"), host);
        templateCard->setProperty("templateId", checklist.id);
        auto* layout = new QVBoxLayout(templateCard);
        layout->setContentsMargins(18, 14, 14, 14);
        layout->setSpacing(7);

        auto* top = new QHBoxLayout();
        top->setSpacing(8);
        QLabel* title = label(checklist.title, "cardTitle", templateCard);
        title->setWordWrap(true);
        top->addWidget(title, 0, Qt::AlignVCenter);
        top->addWidget(badge(items.size() == 1 ? QStringLiteral("1 step") : QStringLiteral("%1 steps").arg(items.size()),
                             "neutral", templateCard), 0, Qt::AlignVCenter);
        top->addStretch(1);
        QToolButton* edit = iconButton(QStringLiteral("edit"), QStringLiteral("Edit template"), "icon", templateCard);
        edit->setAccessibleName(QStringLiteral("Edit template %1").arg(checklist.title));
        connect(edit, &QToolButton::clicked, this, [this, checklist]() { editTemplate(checklist); });
        top->addWidget(edit);
        QToolButton* duplicate = iconButton(QStringLiteral("copy"), QStringLiteral("Duplicate template"), "icon", templateCard);
        duplicate->setAccessibleName(QStringLiteral("Duplicate template %1").arg(checklist.title));
        connect(duplicate, &QToolButton::clicked, this, [this, checklist]() { duplicateTemplate(checklist); });
        top->addWidget(duplicate);
        QToolButton* remove = iconButton(QStringLiteral("trash"), QStringLiteral("Delete template"), "iconDanger", templateCard);
        remove->setAccessibleName(QStringLiteral("Delete template %1").arg(checklist.title));
        connect(remove, &QToolButton::clicked, this, [this, checklist]() { deleteTemplate(checklist); });
        top->addWidget(remove);
        layout->addLayout(top);

        if (!checklist.description.isEmpty()) {
            layout->addWidget(wrapLabel(checklist.description, "muted", templateCard));
        }
        if (!checklist.tags.isEmpty()) {
            auto* tagRow = new QHBoxLayout();
            tagRow->setSpacing(5);
            for (const QString& tag : checklist.tags) {
                tagRow->addWidget(label(QStringLiteral("#") + tag, "tag", templateCard));
            }
            tagRow->addStretch(1);
            layout->addLayout(tagRow);
        }

        if (!items.isEmpty()) {
            auto* preview = card(QStringLiteral("softCard"), templateCard);
            auto* previewLayout = new QVBoxLayout(preview);
            previewLayout->setContentsMargins(12, 9, 12, 9);
            previewLayout->setSpacing(4);
            int shown = 0;
            for (const ChecklistItem& item : items) {
                if (shown >= 4) break;
                previewLayout->addWidget(label(QStringLiteral("•  ") + validation::truncated(item.text, 110), "body", preview), 0);
                ++shown;
            }
            if (items.size() > shown) {
                previewLayout->addWidget(label(QStringLiteral("+ %1 more %2").arg(items.size() - shown).arg(items.size() - shown == 1 ? QStringLiteral("step") : QStringLiteral("steps")), "meta", preview));
            }
            layout->addWidget(preview);
        } else {
            layout->addWidget(label(QStringLiteral("No steps yet. Edit this template to add some."), "meta", templateCard));
        }

        auto* actions = new QHBoxLayout();
        actions->setSpacing(6);
        QPushButton* useGoal = button(QStringLiteral("Use in goal"), "secondary", QStringLiteral("copy"), templateCard);
        useGoal->setObjectName(QStringLiteral("templateUseInGoalButton"));
        useGoal->setAccessibleName(QStringLiteral("Use template %1 in a goal").arg(checklist.title));
        connect(useGoal, &QPushButton::clicked, this, [this, checklist]() { copyTemplateToGoal(checklist); });
        actions->addWidget(useGoal);
        QPushButton* usePlan = button(QStringLiteral("Use in plan"), "secondary", QStringLiteral("copy"), templateCard);
        usePlan->setObjectName(QStringLiteral("templateUseInPlanButton"));
        usePlan->setAccessibleName(QStringLiteral("Use template %1 in a plan").arg(checklist.title));
        connect(usePlan, &QPushButton::clicked, this, [this, checklist]() { copyTemplateToPlan(checklist); });
        actions->addWidget(usePlan);
        actions->addStretch(1);
        actions->addWidget(label(fmt::updatedLabel(checklist.updatedAt, today), "meta", templateCard));
        layout->addLayout(actions);
        m_listLayout->addWidget(templateCard);
    }
}

QList<Goal> LibraryPage::allGoals() const
{
    const Result<QList<Goal>> goals = m_goalService.list();
    return goals.ok() ? goals.value : QList<Goal>{};
}

void LibraryPage::createNote()
{
    NoteDialog dialog(this, allGoals());
    if (dialog.exec() != QDialog::Accepted) return;
    const Result<Id> created = m_libraryService.createNote(dialog.input());
    if (!created.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not create the note"), created.error);
        return;
    }
    refresh();
    emit dataChanged();
    emit notifyRequested(QStringLiteral("Note created."), false);
}

void LibraryPage::createTemplate()
{
    TemplateEditorDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) return;
    const Result<Id> created = m_checklistService.createTemplate(dialog.input(), dialog.itemTexts());
    if (!created.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not create the template"), created.error);
        return;
    }
    refresh();
    emit dataChanged();
    emit notifyRequested(QStringLiteral("Checklist template created."), false);
}

void LibraryPage::editNote(const Note& note)
{
    NoteDialog dialog(this, allGoals(), note);
    if (dialog.exec() != QDialog::Accepted) return;
    const Status status = m_libraryService.updateNote(note.id, dialog.input());
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not update the note"), status.error);
        return;
    }
    refresh();
    emit dataChanged();
    emit notifyRequested(QStringLiteral("Note saved."), false);
}

void LibraryPage::deleteNote(const Note& note)
{
    if (!confirmDestructive(this, QStringLiteral("Delete this note?"),
                            QStringLiteral("\"%1\" will be permanently deleted. This cannot be undone.").arg(note.title),
                            QStringLiteral("Delete note"))) {
        return;
    }
    const Status status = m_libraryService.removeNote(note.id);
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not delete the note"), status.error);
        return;
    }
    refresh();
    emit dataChanged();
    emit notifyRequested(QStringLiteral("Note deleted."), false);
}

void LibraryPage::editTemplate(const Checklist& checklist)
{
    const Result<QList<ChecklistItem>> items = m_checklistService.items(checklist.id);
    TemplateEditorDialog dialog(this, checklist, items.ok() ? items.value : QList<ChecklistItem>{});
    if (dialog.exec() != QDialog::Accepted) return;
    const Status status = m_checklistService.updateTemplate(checklist.id, dialog.input(), dialog.itemTexts());
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not update the template"), status.error);
        return;
    }
    refresh();
    emit dataChanged();
    emit notifyRequested(QStringLiteral("Checklist template saved."), false);
}

void LibraryPage::duplicateTemplate(const Checklist& checklist)
{
    const Result<Id> duplicated = m_checklistService.duplicateTemplate(checklist.id);
    if (!duplicated.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not duplicate the template"), duplicated.error);
        return;
    }
    refresh();
    emit dataChanged();
    emit notifyRequested(QStringLiteral("Template duplicated. Look for \"%1 (copy)\".").arg(validation::truncated(checklist.title, 60)), false);
}

void LibraryPage::deleteTemplate(const Checklist& checklist)
{
    if (!confirmDestructive(this, QStringLiteral("Delete this template?"),
                            QStringLiteral("\"%1\" and its steps will be permanently deleted. Action checklists already copied into goals or plans are not affected.").arg(checklist.title),
                            QStringLiteral("Delete template"))) {
        return;
    }
    const Status status = m_checklistService.removeChecklist(checklist.id);
    if (!status.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not delete the template"), status.error);
        return;
    }
    refresh();
    emit dataChanged();
    emit notifyRequested(QStringLiteral("Template deleted."), false);
}

void LibraryPage::copyTemplateToGoal(const Checklist& checklist)
{
    const QList<Goal> goals = allGoals();
    if (goals.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("No goals yet"),
                                 QStringLiteral("Create a goal first, then copy this template into it."));
        return;
    }
    QStringList labels;
    for (const Goal& goal : goals) labels.append(goal.title);
    bool ok = false;
    const QString chosen = QInputDialog::getItem(this, QStringLiteral("Use template in a goal"),
                                                 QStringLiteral("Choose a goal for \"%1\":").arg(validation::truncated(checklist.title, 60)),
                                                 labels, 0, false, &ok);
    if (!ok) return;
    const int index = static_cast<int>(labels.indexOf(chosen));
    if (index < 0) return;
    const Result<Id> copied = m_checklistService.copyTemplateToGoal(checklist.id, goals.at(index).id);
    if (!copied.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not copy the template"), copied.error);
        return;
    }
    emit dataChanged();
    emit notifyRequested(QStringLiteral("Checklist copied into \"%1\".").arg(validation::truncated(chosen, 60)), false);
}

void LibraryPage::copyTemplateToPlan(const Checklist& checklist)
{
    const Result<QList<Plan>> plans = m_planService.list();
    if (!plans.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not load plans"), plans.error);
        return;
    }
    if (plans.value.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("No plans yet"),
                                 QStringLiteral("Create a plan first, then copy this template into it."));
        return;
    }
    QStringList labels;
    for (const Plan& plan : plans.value) labels.append(plan.title);
    bool ok = false;
    const QString chosen = QInputDialog::getItem(this, QStringLiteral("Use template in a plan"),
                                                 QStringLiteral("Choose a plan for \"%1\":").arg(validation::truncated(checklist.title, 60)),
                                                 labels, 0, false, &ok);
    if (!ok) return;
    const int index = static_cast<int>(labels.indexOf(chosen));
    if (index < 0) return;
    const Result<Id> copied = m_checklistService.copyTemplateToPlan(checklist.id, plans.value.at(index).id);
    if (!copied.ok()) {
        QMessageBox::warning(this, QStringLiteral("Could not copy the template"), copied.error);
        return;
    }
    emit dataChanged();
    emit notifyRequested(QStringLiteral("Checklist copied into \"%1\".").arg(validation::truncated(chosen, 60)), false);
}

} // namespace ork::ui
