#include "platform/linux_notifier.h"

#ifdef ORKINIZER_HAVE_DBUS
#include <QDBusConnection>
#include <QDBusMessage>
#include <QStringList>
#include <QVariantMap>
#endif

namespace ork {

bool LinuxNotifier::isAvailable() const
{
#ifdef ORKINIZER_HAVE_DBUS
    return QDBusConnection::sessionBus().isConnected();
#else
    return false;
#endif
}

bool LinuxNotifier::show(const QString& title, const QString& body)
{
#ifdef ORKINIZER_HAVE_DBUS
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return false;
    }
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("/org/freedesktop/Notifications"),
        QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("Notify"));
    message << QStringLiteral("Orkinizer")
            << 0u
            << QStringLiteral("orkinizer")
            << title
            << body
            << QStringList()
            << QVariantMap()
            << -1;
    const QDBusMessage reply = bus.call(message, QDBus::Block, 1500);
    return reply.type() != QDBusMessage::ErrorMessage;
#else
    Q_UNUSED(title);
    Q_UNUSED(body);
    return false;
#endif
}

QString LinuxNotifier::backendName() const
{
    return QStringLiteral("Desktop notifications");
}

} // namespace ork
