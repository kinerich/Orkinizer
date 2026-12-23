#pragma once

#include <QColor>
#include <QIcon>
#include <QPixmap>
#include <QString>

namespace ork::ui::icons {

QPixmap pixmap(const QString& name, const QColor& color, int size, qreal devicePixelRatio = 1.0);
QIcon icon(const QString& name, const QColor& color, int size = 18);
QIcon statefulIcon(const QString& name, const QColor& offColor, const QColor& onColor, int size = 18);
QIcon appIcon();

} // namespace ork::ui::icons
