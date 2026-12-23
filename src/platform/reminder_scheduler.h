#pragma once

#include "domain/models.h"
#include "domain/result.h"
#include "platform/notification_port.h"
#include "services/reminder_service.h"

#include <QObject>
#include <QTimer>

namespace ork {

class ReminderScheduler : public QObject {
    Q_OBJECT
public:
    ReminderScheduler(ReminderService& service, NotificationPort& notifier, QObject* parent = nullptr);

    void start();
    void stop();
    Result<QList<Reminder>> processDue(bool startup);

signals:
    void remindersChanged();

private slots:
    void onTimeout();

private:
    static QString notificationBody(const Reminder& reminder);
    ReminderService& m_service;
    NotificationPort& m_notifier;
    QTimer m_timer;
};

} // namespace ork
