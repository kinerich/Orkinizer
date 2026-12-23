#pragma once

#include "data/backup_repository.h"
#include "data/database.h"
#include "domain/backup.h"
#include "domain/result.h"
#include "platform/clock.h"

#include <QByteArray>

namespace ork {

struct ImportSummary {
    int goals = 0;
    int plans = 0;
    int checklists = 0;
    int checklistItems = 0;
    int notes = 0;
    int progressEntries = 0;
    int reminders = 0;
    QString preImportBackupPath;

    int totalRecords() const
    {
        return goals + plans + checklists + checklistItems + notes + progressEntries + reminders;
    }
};

class BackupService {
public:
    static constexpr const char* kFormatName = "orkinizer.backup";
    static constexpr int kFormatVersion = 1;
    static constexpr qint64 kMaxImportFileBytes = 50 * 1024 * 1024;

    BackupService(Database& db, Clock& clock);

    Result<BackupSnapshot> loadSnapshot() const;
    Result<QByteArray> encodeSnapshot(const BackupSnapshot& snapshot, const QDateTime& exportedAtUtc) const;
    Status exportToFile(const QString& filePath) const;
    Status importFromFile(const QString& filePath, const QString& backupDirectory, ImportSummary* summary);

private:
    Database& m_db;
    Clock& m_clock;
    BackupRepository m_backups;
};

} // namespace ork
