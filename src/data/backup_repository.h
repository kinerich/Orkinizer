#pragma once

#include "data/database.h"
#include "domain/backup.h"
#include "domain/result.h"

namespace ork {

class BackupRepository {
public:
    explicit BackupRepository(Database& db);

    Result<BackupSnapshot> loadSnapshot() const;
    Status replaceAll(const BackupSnapshot& snapshot);

private:
    Database& m_db;
};

} // namespace ork
