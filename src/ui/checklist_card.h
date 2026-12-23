#pragma once

#include "services/checklist_service.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QVBoxLayout;

namespace ork::ui {

class ChecklistCard final : public QWidget {
    Q_OBJECT
public:
    ChecklistCard(ChecklistService& service, Id checklistId, QWidget* parent = nullptr);

    const Id& checklistId() const { return m_checklistId; }
    void refresh();

signals:
    void changed();
    void editRequested(const Id& checklistId);
    void deleteRequested(const Id& checklistId);

private:
    void rebuildItems(const QList<ChecklistItem>& items);
    void addItem();
    void showError(const QString& message);
    void updateProgressLabel();

    ChecklistService& m_service;
    Id m_checklistId;
    QLabel* m_titleLabel = nullptr;
    QLabel* m_descriptionLabel = nullptr;
    QLabel* m_progressLabel = nullptr;
    QVBoxLayout* m_itemsLayout = nullptr;
    QLineEdit* m_addInput = nullptr;
    QLabel* m_errorLabel = nullptr;
    int m_totalCount = 0;
    int m_doneCount = 0;
};

} // namespace ork::ui
