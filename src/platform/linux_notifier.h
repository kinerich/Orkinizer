#pragma once

#include "platform/notification_port.h"

namespace ork {

class LinuxNotifier final : public NotificationPort {
public:
    bool isAvailable() const override;
    bool show(const QString& title, const QString& body) override;
    QString backendName() const override;
};

} // namespace ork
