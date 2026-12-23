#include "platform/reminder_scheduler.h"

#include "domain/validation.h"

namespace ork {

ReminderScheduler::ReminderScheduler(ReminderService& service, NotificationPort& notifier, QObject* parent)
    : QObject(parent)
    , m_service(service)
    , m_notifier(notifier)
{
    m_timer.setInterval(15000);
    m_timer.setSingleShot(false);
    connect(&m_timer, &QTimer::timeout, this, &ReminderScheduler::onTimeout);
}

void ReminderScheduler::start()
{
    m_timer.start();
    processDue(true);
}

void ReminderScheduler::stop()
{
    m_timer.stop();
}

void ReminderScheduler::onTimeout()
{
    processDue(false);
}

QString ReminderScheduler::notificationBody(const Reminder& reminder)
{
    const QString notes = reminder.notes.trimmed();
    if (!notes.isEmpty()) {
        return validation::truncated(notes.simplified(), 240);
    }
    return QStringLiteral("It's time.");
}

Result<QList<Reminder>> ReminderScheduler::processDue(bool startup)
{
    const Result<QList<Reminder>> fired = m_service.fireDue();
    if (!fired.ok()) {
        return fired;
    }
    if (startup) {
        const Result<QList<Reminder>> due = m_service.listDue();
        if (due.ok() && !due.value.isEmpty()) {
            const QString body = due.value.size() == 1
                ? QStringLiteral("1 reminder needs your attention.")
                : QStringLiteral("%1 reminders need your attention.").arg(due.value.size());
            m_notifier.show(QStringLiteral("Orkinizer reminders"), body);
            emit remindersChanged();
        }
        return fired;
    }
    for (const Reminder& reminder : fired.value) {
        m_notifier.show(reminder.title, notificationBody(reminder));
    }
    if (!fired.value.isEmpty()) {
        emit remindersChanged();
    }
    return fired;
}

} // namespace ork
