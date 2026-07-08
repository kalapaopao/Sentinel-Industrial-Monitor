#ifndef CAMERACONTROLLER_H
#define CAMERACONTROLLER_H

#include "CameraStreamWorker.h"

#include <QImage>
#include <QMutex>
#include <QObject>
#include <QThread>
#include <QUrl>
#include <QVariant>
#include <QVariantMap>

#include <array>

class CameraController : public QObject
{
    Q_OBJECT

public:
    explicit CameraController(QObject *parent = nullptr);
    ~CameraController() override;

    Q_INVOKABLE QVariantMap defaultConfig() const;
    Q_INVOKABLE bool openSlot(int slotIndex, const QVariant &config);
    Q_INVOKABLE void closeSlot(int slotIndex);
    Q_INVOKABLE QString frameSource(int slotIndex, int revision) const;
    Q_INVOKABLE QString snapshotSource(int slotIndex, int checkpointIndex, int revision) const;
    Q_INVOKABLE int captureSnapshot(int slotIndex, int checkpointIndex);
    Q_INVOKABLE bool hasFrame(int slotIndex) const;
    Q_INVOKABLE bool saveTextFile(const QUrl &fileUrl, const QString &content);
    Q_INVOKABLE bool exportTextFileWithDialog(const QString &content);

    QImage frameForSlot(int slotIndex, QSize *size = nullptr) const;
    QImage snapshotForSlot(int slotIndex, int checkpointIndex, QSize *size = nullptr) const;

signals:
    void frameChanged(int slotIndex, int revision);
    void slotStatusChanged(int slotIndex, const QString &status, const QString &detail);
    void slotOpened(int slotIndex, const QString &cameraName, const QString &url);
    void slotClosed(int slotIndex);
    void logMessage(const QString &type, const QString &message);

private slots:
    void handleFrameReady(int slotIndex, const QImage &image);
    void handleWorkerFinished(int slotIndex);

private:
    struct SlotState {
        QThread *thread = nullptr;
        CameraStreamWorker *worker = nullptr;
        QImage frame;
        std::array<QImage, 8> snapshots;
        std::array<int, 8> snapshotRevisions{};
        mutable QMutex mutex;
        int revision = 0;
        int uiFrameIntervalMs = 50;
        qint64 lastFrameNotifyUtcMs = 0;
        bool frameChangePending = false;
        bool closing = false;
        QString cameraName;
        QString url;
        QString status = QStringLiteral("empty");
    };

    CameraStreamWorker::Config configFromVariant(const QVariant &config) const;
    bool isValidSlot(int slotIndex) const;
    bool isValidCheckpoint(int checkpointIndex) const;
    void stopSlot(int slotIndex, bool emitClosed);

    std::array<SlotState, 8> m_slots;
};

#endif // CAMERACONTROLLER_H
