#pragma once

#include "domain/models.h"

#include <QSqlQuery>
#include <QVariant>

namespace ork::mappers {

QString toIsoUtc(const QDateTime& value);
QDateTime fromIsoUtc(const QString& value);
QString toIsoDate(const QDate& value);
QDate fromIsoDate(const QString& value);
QString optionalIdToDb(const std::optional<Id>& value);
std::optional<Id> optionalIdFromDb(const QVariant& value);
QString optionalUtcToDb(const std::optional<QDateTime>& value);
std::optional<QDateTime> optionalUtcFromDb(const QVariant& value);
QString anchorLocalToDb(const QDate& date, const QTime& time);
bool parseAnchorLocal(const QString& value, QDate& date, QTime& time);
QString anchorLocalForDisplay(const QDate& date, const QTime& time);

Goal readGoal(const QSqlQuery& query);
Plan readPlan(const QSqlQuery& query);
Checklist readChecklist(const QSqlQuery& query);
ChecklistItem readChecklistItem(const QSqlQuery& query);
Note readNote(const QSqlQuery& query);
ProgressEntry readProgressEntry(const QSqlQuery& query);
Reminder readReminder(const QSqlQuery& query);

} // namespace ork::mappers
