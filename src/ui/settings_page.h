#pragma once

#include "data/database.h"
#include "platform/notification_port.h"
#include "services/backup_service.h"
#include "ui/widgets.h"

#include <QWidget>

class QLabel;

namespace ork {
class Clock;
}

namespace ork::ui {

class SettingsPage final : public QWidget {
    Q_OBJECT
public:
    SettingsPage(Database& database, BackupService& backupService, NotificationPort& notifier,
                 Clock& clock, QWidget* parent = nullptr);

    void refresh();

signals:
    void dataChanged();
    void notifyRequested(const QString& message, bool error);

private:
    void exportBackup();
    void importBackup();
    void sendTestNotification();
    void copyDatabasePath();
    QString backupDirectory() const;
    QString suggestedExportPath() const;

    Database& m_database;
    BackupService& m_backupService;
    NotificationPort& m_notifier;
    Clock& m_clock;
    QLabel* m_backendLabel = nullptr;
    QLabel* m_availabilityBadge = nullptr;
    QLabel* m_pathLabel = nullptr;
    QLabel* m_versionLabel = nullptr;
    QLabel* m_testNoteLabel = nullptr;
    PageCanvas m_canvas;
};

} // namespace ork::ui
