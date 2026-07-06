#include "CameraImageProvider.h"

#include "CameraController.h"

#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>

namespace {

QImage roundedFrame(const QImage &source)
{
    if (source.isNull()) {
        return source;
    }

    QImage rounded(source.size(), QImage::Format_ARGB32_Premultiplied);
    rounded.fill(Qt::transparent);

    QPainter painter(&rounded);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const qreal radius = qBound<qreal>(14.0, qMin(source.width(), source.height()) * 0.055, 26.0);
    QPainterPath clipPath;
    clipPath.addRoundedRect(QRectF(rounded.rect()).adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);

    painter.setClipPath(clipPath);
    painter.drawImage(0, 0, source.convertToFormat(QImage::Format_ARGB32_Premultiplied));
    return rounded;
}

} // namespace

CameraImageProvider::CameraImageProvider(CameraController *controller)
    : QQuickImageProvider(QQuickImageProvider::Image)
    , m_controller(controller)
{
}

QImage CameraImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    int slotIndex = -1;
    int checkpointIndex = -1;
    const QRegularExpression snapshotPattern(QStringLiteral("^snapshot(\\d+)_(\\d+)"));
    const QRegularExpressionMatch snapshotMatch = snapshotPattern.match(id);
    if (snapshotMatch.hasMatch()) {
        slotIndex = snapshotMatch.captured(1).toInt();
        checkpointIndex = snapshotMatch.captured(2).toInt();
    } else {
        const QRegularExpression framePattern(QStringLiteral("^slot(\\d+)"));
        const QRegularExpressionMatch frameMatch = framePattern.match(id);
        if (frameMatch.hasMatch()) {
            slotIndex = frameMatch.captured(1).toInt();
        }
    }

    QImage image;
    if (m_controller && slotIndex >= 0 && checkpointIndex >= 0) {
        image = m_controller->snapshotForSlot(slotIndex, checkpointIndex, size);
    } else if (m_controller && slotIndex >= 0) {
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
        return roundedFrame(image);
    }

    if (size) {
        *size = image.size();
    }
    return image;
}
