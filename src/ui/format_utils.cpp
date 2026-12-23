#include "ui/format_utils.h"

#include "domain/validation.h"

#include <QLocale>
#include <QTextDocument>
#include <QTimeZone>

namespace ork::ui::fmt {

QString friendlyDate(const QDate& date, const QDate& today)
{
    if (!date.isValid()) return {};
    if (date == today) return QStringLiteral("Today");
    if (date == today.addDays(1)) return QStringLiteral("Tomorrow");
    if (date == today.addDays(-1)) return QStringLiteral("Yesterday");
    const QLocale locale;
    if (date.year() == today.year()) {
        return locale.toString(date, QStringLiteral("MMM d"));
    }
    return locale.toString(date, QStringLiteral("MMM d, yyyy"));
}

QString friendlyDateTime(const QDateTime& utc, const QDate& today)
{
    if (!utc.isValid()) return {};
    const QDateTime local = utc.toLocalTime();
    return friendlyDate(local.date(), today) + QStringLiteral(" · ") + timeOnly(utc);
}

QString longDate(const QDate& date)
{
    return QLocale().toString(date, QStringLiteral("dddd, MMMM d, yyyy"));
}

QString shortDate(const QDate& date)
{
    if (!date.isValid()) return {};
    return QLocale().toString(date, QStringLiteral("MMM d, yyyy"));
}

QString shortDateTime(const QDateTime& utc)
{
    if (!utc.isValid()) return {};
    const QDateTime local = utc.toLocalTime();
    return QLocale().toString(local.date(), QStringLiteral("MMM d, yyyy")) + QStringLiteral(" · ") + timeOnly(utc);
}

QString timeOnly(const QDateTime& utc)
{
    if (!utc.isValid()) return {};
    return utc.toLocalTime().time().toString(QStringLiteral("h:mm AP"));
}

QString updatedLabel(const QDateTime& utc, const QDate& today)
{
    if (!utc.isValid()) return {};
    const QDate localDate = utc.toLocalTime().date();
    if (localDate == today) return QStringLiteral("Updated today");
    if (localDate == today.addDays(-1)) return QStringLiteral("Updated yesterday");
    return QStringLiteral("Updated ") + friendlyDate(localDate, today);
}

QString plainPreview(const QString& markdown, int maxChars)
{
    if (markdown.trimmed().isEmpty()) return {};
    QTextDocument document;
    document.setMarkdown(markdown);
    const QString text = document.toPlainText().simplified();
    return validation::truncated(text, maxChars);
}

QString timezoneLabel(const QByteArray& timezoneId)
{
    if (timezoneId.isEmpty()) return QStringLiteral("Local time");
    if (timezoneId == QTimeZone::systemTimeZoneId()) return QStringLiteral("Local time");
    return QString::fromUtf8(timezoneId);
}

QString recurrenceSummary(const QByteArray& timezoneId, const QDate& anchorDate, const QTime& anchorTime)
{
    const QTimeZone zone(timezoneId);
    if (!zone.isValid() || !anchorDate.isValid() || !anchorTime.isValid()) return {};
    const QString dateText = QLocale().toString(anchorDate, QStringLiteral("MMM d, yyyy"));
    return dateText + QStringLiteral(" at ") + anchorTime.toString(QStringLiteral("h:mm AP"))
        + QStringLiteral(" (") + QString::fromUtf8(timezoneId) + QLatin1Char(')');
}

} // namespace ork::ui::fmt
