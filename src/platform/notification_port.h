#pragma once

#include <QString>

namespace ork {

class NotificationPort {
public:
    virtual ~NotificationPort() = default;

    virtual bool isAvailable() const = 0;
    virtual bool show(const QString& title, const QString& body) = 0;
    virtual QString backendName() const = 0;
};

class NullNotifier final : public NotificationPort {
public:
    bool isAvailable() const override { return false; }
    bool show(const QString&, const QString&) override { return false; }
    QString backendName() const override { return QStringLiteral("In-app only"); }
};

} // namespace ork
