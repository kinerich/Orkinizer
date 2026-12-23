#pragma once

#include "domain/result.h"

#include <QSqlDatabase>
#include <QString>

#include <functional>

namespace ork {

class Database {
public:
    static constexpr int kSchemaVersion = 1;

    explicit Database(QString path);
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    Status open();
    QSqlDatabase handle() const;
    const QString& path() const { return m_path; }
    Status transaction(const std::function<Status()>& work);
    Result<int> schemaVersion() const;

private:
    Status migrate();

    QString m_path;
    QString m_connectionName;
    bool m_opened = false;
};

} // namespace ork
