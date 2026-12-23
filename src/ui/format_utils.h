#pragma once

#include <QDate>
#include <QDateTime>
#include <QString>

namespace ork::ui::fmt {

QString friendlyDate(const QDate& date, const QDate& today);
QString friendlyDateTime(const QDateTime& utc, const QDate& today);
QString longDate(const QDate& date);
QString shortDate(const QDate& date);
QString shortDateTime(const QDateTime& utc);
QString timeOnly(const QDateTime& utc);
QString updatedLabel(const QDateTime& utc, const QDate& today);
QString plainPreview(const QString& markdown, int maxChars = 220);
QString timezoneLabel(const QByteArray& timezoneId);
QString recurrenceSummary(const QByteArray& timezoneId, const QDate& anchorDate, const QTime& anchorTime);

} // namespace ork::ui::fmt
