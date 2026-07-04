#include "CameraImageProvider.h"

#include "CameraController.h"

#include <QPainter>
#include <QRegularExpression>

CameraImageProvider::CameraImageProvider(CameraController *controller)
    : QQuickImageProvider(QQuickImageProvider::Image)
    , m_controller(controller)
{
}

QImage CameraImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    int slotIndex = -1;
    const QRegularExpression pattern(QStringLiteral("^slot(\\d+)"));
    const QRegularExpressionMatch match = pattern.match(id);
    if (match.hasMatch()) {
        slotIndex = match.captured(1).toInt();
    }

    QImage image;
    if (m_controller && slotIndex >= 0) {
        image = m_controller->frameForSlot(slotIndex, size);
    }

    if (image.isNull()) {
        const QSize fallbackSize = requestedSize.isValid() ? requestedSize : QSize(640, 360);
        image = QImage(fallbackSize, QImage::Format_ARGB32_Premultiplied);
        image.fill(QColor(QStringLiteral("#EEF0F3")));
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(QColor(QStringLiteral("#C7C7CC")), 2));
        painter.drawRoundedRect(image.rect().adjusted(2, 2, -2, -2), 18, 18);
        painter.setPen(QColor(QStringLiteral("#8E8E93")));
        painter.drawText(image.rect(), Qt::AlignCenter, QStringLiteral("Waiting for camera"));
        if (size) {
            *size = image.size();
        }
        return image;
    }

    if (requestedSize.isValid() && requestedSize != image.size()) {
        image = image.scaled(requestedSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        const int x = qMax(0, (image.width() - requestedSize.width()) / 2);
        const int y = qMax(0, (image.height() - requestedSize.height()) / 2);
        image = image.copy(x, y, requestedSize.width(), requestedSize.height());
    }

    if (size) {
        *size = image.size();
    }
    return image;
}
