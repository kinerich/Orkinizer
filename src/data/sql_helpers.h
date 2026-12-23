#pragma once

#include "domain/result.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QString>

namespace ork::sqlh {

// Qt binds a null QString as SQL NULL. Use this for NOT NULL text columns so
// intentionally empty optional text is stored as '' rather than rejected.
inline QString text(const QString& value)
{
    return value.isNull() ? QStringLiteral("") : value;
}

inline QString errorText(const QString& context, const QSqlError& error)
{
    const QString detail = !error.databaseText().isEmpty() ? error.databaseText() : error.text();
    return detail.isEmpty() ? context : context + QStringLiteral(": ") + detail;
}

inline Status checkExec(const QSqlQuery& query, const QString& context)
{
    if (!query.lastError().isValid() && query.isActive()) {
        return Status::success();
    }
    return Status::failure(errorText(context, query.lastError()));
}

} // namespace ork::sqlh
