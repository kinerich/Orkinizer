#include "ui/icons.h"

#include <QHash>
#include <QPainter>
#include <QSvgRenderer>

namespace ork::ui::icons {

QPixmap pixmap(const QString& name, const QColor& color, int size, qreal devicePixelRatio)
{
    static QHash<QString, QPixmap> cache;
    const QString key = name + QLatin1Char('|') + color.name(QColor::HexArgb) + QLatin1Char('|')
        + QString::number(size) + QLatin1Char('|') + QString::number(devicePixelRatio, 'f', 2);
    const auto found = cache.constFind(key);
    if (found != cache.constEnd()) {
        return *found;
    }

    const int pixelSize = qMax(1, qRound(size * devicePixelRatio));
    QPixmap result(pixelSize, pixelSize);
    result.fill(Qt::transparent);
    QSvgRenderer renderer(QStringLiteral(":/icons/%1.svg").arg(name));
    QPainter painter(&result);
    painter.setRenderHint(QPainter::Antialiasing, true);
    if (renderer.isValid()) {
        renderer.render(&painter, QRectF(0, 0, pixelSize, pixelSize));
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(result.rect(), color);
    }
    painter.end();
    result.setDevicePixelRatio(devicePixelRatio);
    cache.insert(key, result);
    return result;
}

QIcon icon(const QString& name, const QColor& color, int size)
{
    QIcon result;
    result.addPixmap(pixmap(name, color, size, 1.0), QIcon::Normal, QIcon::Off);
    result.addPixmap(pixmap(name, color, size, 2.0), QIcon::Normal, QIcon::Off);
    result.addPixmap(pixmap(name, color, size, 1.0), QIcon::Active, QIcon::Off);
    return result;
}

QIcon statefulIcon(const QString& name, const QColor& offColor, const QColor& onColor, int size)
{
    QIcon result;
    for (qreal dpr : {1.0, 2.0}) {
        result.addPixmap(pixmap(name, offColor, size, dpr), QIcon::Normal, QIcon::Off);
        result.addPixmap(pixmap(name, onColor, size, dpr), QIcon::Normal, QIcon::On);
        result.addPixmap(pixmap(name, onColor, size, dpr), QIcon::Active, QIcon::On);
        result.addPixmap(pixmap(name, offColor, size, dpr), QIcon::Active, QIcon::Off);
    }
    return result;
}

QIcon appIcon()
{
    QIcon result;
    result.addPixmap(QPixmap(QStringLiteral(":/icons/leaf.svg")));
    return result;
}

} // namespace ork::ui::icons
