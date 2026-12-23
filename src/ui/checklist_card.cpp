#include "ui/checklist_card.h"

#include "domain/validation.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QTimer>
#include <QVBoxLayout>

namespace ork::ui {

ChecklistCard::ChecklistCard(ChecklistService& service, Id checklistId, QWidget* parent)
    : QWidget(parent)
    , m_service(service)
    , m_checklistId(std::move(checklistId))
{
    setObjectName(QStringLiteral("checklistCard"));
    setAttribute(Qt::WA_StyledBackground, true);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(14, 12, 14, 12);
    root->setSpacing(8);

    auto* header = new QHBoxLayout();
    header->setSpacing(6);
    m_titleLabel = label(QString(), "cardTitle", this);
    m_titleLabel->setWordWrap(true);
    header->addWidget(m_titleLabel, 1);
    m_progressLabel = badge(QString(), "accent", this);
    header->addWidget(m_progressLabel);

    auto* edit = iconButton(QStringLiteral("edit"), QStringLiteral("Edit checklist"), "icon", this);
    edit->setObjectName(QStringLiteral("checklistEditButton"));
    connect(edit, &QToolButton::clicked, this, [this]() { emit editRequested(m_checklistId); });
    header->addWidget(edit);

    auto* remove = iconButton(QStringLiteral("trash"), QStringLiteral("Delete checklist"), "iconDanger", this);
    remove->setObjectName(QStringLiteral("checklistDeleteButton"));
    connect(remove, &QToolButton::clicked, this, [this]() { emit deleteRequested(m_checklistId); });
    header->addWidget(remove);
    root->addLayout(header);

    m_descriptionLabel = wrapLabel(QString(), "muted", this);
    m_descriptionLabel->hide();
    root->addWidget(m_descriptionLabel);

    m_itemsLayout = new QVBoxLayout();
    m_itemsLayout->setContentsMargins(0, 2, 0, 2);
    m_itemsLayout->setSpacing(4);
    root->addLayout(m_itemsLayout);

    auto* addRow = new QHBoxLayout();
    addRow->setSpacing(6);
    m_addInput = new QLineEdit(this);
    m_addInput->setObjectName(QStringLiteral("checklistAddInput"));
    m_addInput->setPlaceholderText(QStringLiteral("Add a step and press Enter"));
    m_addInput->setMaxLength(validation::kMaxChecklistItemLength);
    addRow->addWidget(m_addInput, 1);
    auto* addButton = button(QStringLiteral("Add"), "secondary", {}, this);
    addButton->setObjectName(QStringLiteral("checklistAddButton"));
    addRow->addWidget(addButton);
    root->addLayout(addRow);

    m_errorLabel = wrapLabel(QString(), "error", this);
    m_errorLabel->hide();
    root->addWidget(m_errorLabel);

    connect(m_addInput, &QLineEdit::returnPressed, this, [this]() { addItem(); });
    connect(addButton, &QPushButton::clicked, this, [this]() { addItem(); });

    refresh();
}

void ChecklistCard::refresh()
{
    const Result<std::optional<Checklist>> checklist = m_service.findChecklist(m_checklistId);
    if (!checklist.ok() || !checklist.value.has_value()) {
        m_titleLabel->setText(QStringLiteral("Checklist unavailable"));
        m_descriptionLabel->hide();
        clearLayout(m_itemsLayout);
        m_addInput->setEnabled(false);
        return;
    }
    m_titleLabel->setText(checklist.value->title);
    m_descriptionLabel->setText(checklist.value->description);
    m_descriptionLabel->setVisible(!checklist.value->description.isEmpty());

    const Result<QList<ChecklistItem>> items = m_service.items(m_checklistId);
    if (!items.ok()) {
        showError(items.error);
        return;
    }
    rebuildItems(items.value);
}

void ChecklistCard::rebuildItems(const QList<ChecklistItem>& items)
{
    clearLayout(m_itemsLayout);
    m_totalCount = static_cast<int>(items.size());
    m_doneCount = 0;
    if (items.isEmpty()) {
        QLabel* empty = label(QStringLiteral("No steps yet. Add the first small step below."), "meta", this);
        m_itemsLayout->addWidget(empty);
    }
    for (const ChecklistItem& item : items) {
        if (item.done) ++m_doneCount;
        auto* rowWidget = new QWidget(this);
        rowWidget->setObjectName(QStringLiteral("itemRow"));
        auto* row = new QHBoxLayout(rowWidget);
        row->setContentsMargins(0, 2, 0, 2);
        row->setSpacing(8);

        auto* check = new QCheckBox(rowWidget);
        check->setChecked(item.done);
        check->setAccessibleName(QStringLiteral("Mark \"%1\" as done").arg(item.text));
        check->setProperty("itemId", item.id);
        row->addWidget(check, 0, Qt::AlignTop);

        QLabel* text = wrapLabel(item.text, item.done ? "itemTextDone" : "itemText", rowWidget);
        text->setTextFormat(Qt::PlainText);
        text->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        row->addWidget(text, 1);

        auto* remove = iconButton(QStringLiteral("close"), QStringLiteral("Delete step"), "icon", rowWidget);
        remove->setProperty("itemId", item.id);
        remove->setIconSize(QSize(14, 14));
        row->addWidget(remove, 0, Qt::AlignTop);

        const Id itemId = item.id;
        connect(check, &QCheckBox::toggled, this, [this, itemId, text](bool checked) {
            const Status status = m_service.setItemDone(itemId, checked);
            if (!status.ok()) {
                showError(status.error);
                return;
            }
            if (checked) ++m_doneCount;
            else --m_doneCount;
            text->setProperty("role", checked ? QStringLiteral("itemTextDone") : QStringLiteral("itemText"));
            repolish(text);
            updateProgressLabel();
            emit changed();
        });
        connect(remove, &QToolButton::clicked, this, [this, itemId]() {
            const Status status = m_service.removeItem(itemId);
            if (!status.ok()) {
                showError(status.error);
                return;
            }
            refresh();
            emit changed();
        });
        m_itemsLayout->addWidget(rowWidget);
    }
    updateProgressLabel();
}

void ChecklistCard::addItem()
{
    m_errorLabel->hide();
    const QString text = m_addInput->text();
    const Result<Id> added = m_service.addItem(m_checklistId, text);
    if (!added.ok()) {
        showError(added.error);
        m_addInput->setFocus();
        return;
    }
    m_addInput->clear();
    refresh();
    emit changed();
}

void ChecklistCard::showError(const QString& message)
{
    m_errorLabel->setText(message);
    m_errorLabel->show();
}

void ChecklistCard::updateProgressLabel()
{
    if (m_totalCount == 0) {
        m_progressLabel->setText(QStringLiteral("No steps"));
        setTone(m_progressLabel, "neutral");
    } else if (m_doneCount == m_totalCount) {
        m_progressLabel->setText(QStringLiteral("All done"));
        setTone(m_progressLabel, "accent");
    } else {
        m_progressLabel->setText(QStringLiteral("%1 of %2").arg(m_doneCount).arg(m_totalCount));
        setTone(m_progressLabel, m_doneCount > 0 ? "accent" : "neutral");
    }
}

} // namespace ork::ui
