#ifndef CAMERAIMAGEPROVIDER_H
#define CAMERAIMAGEPROVIDER_H

#include <QQuickImageProvider>

class CameraController;

class CameraImageProvider : public QQuickImageProvider
{
public:
    explicit CameraImageProvider(CameraController *controller);

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    CameraController *m_controller = nullptr;
};

#endif // CAMERAIMAGEPROVIDER_H
