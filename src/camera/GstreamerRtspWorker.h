#ifndef GSTREAMERRTSPWORKER_H
#define GSTREAMERRTSPWORKER_H

#include <QImage>
#include <QObject>
#include <QString>

#include <atomic>

class GstreamerRtspWorker : public QObject
{
    Q_OBJECT

public:
    struct Config {
        QString cameraName;
        QString ip;
        QString username;
        QString password;
        int rtspPort = 554;
        int onvifPort = 8899;
        int channel = 1;
        QString accessMode = QStringLiteral("template");
        QString streamMode = QStringLiteral("sub");
        bool mainStream = true;
        bool tcpTransport = true;
        bool lowLatency = true;
        QString customUrl;
        int targetWidth = 640;
        int targetHeight = 360;
        int rtspLatencyMs = 100;
        int sinkMaxBuffers = 2;
        int uiFrameIntervalMs = 50;
    };

    GstreamerRtspWorker(int slotIndex, const Config &config, QObject *parent = nullptr);

    void deliverFrame(const QImage &image);
    void deliverStatus(const QString &status, const QString &detail);
    void deliverLog(const QString &type, const QString &message);
    int incrementDecodedFrames();
    bool stopRequested() const;

public slots:
    void process();
    void stop();

signals:
    void frameReady(int slotIndex, const QImage &image);
    void statusChanged(int slotIndex, const QString &status, const QString &detail);
    void logMessage(const QString &type, const QString &message);
    void finished(int slotIndex);

private:
    QString buildRtspUrl() const;

    int m_slotIndex = -1;
    Config m_config;
    std::atomic_bool m_stopRequested { false };
    std::atomic_int m_decodedFrames { 0 };
};

#endif // GSTREAMERRTSPWORKER_H
