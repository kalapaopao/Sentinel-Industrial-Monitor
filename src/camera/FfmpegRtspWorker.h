#ifndef FFMPEGRTSPWORKER_H
#define FFMPEGRTSPWORKER_H

#include <QImage>
#include <QObject>
#include <QString>

#include <atomic>

class FfmpegRtspWorker : public QObject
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

    FfmpegRtspWorker(int slotIndex, const Config &config, QObject *parent = nullptr);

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
    bool stopRequested() const;

    int m_slotIndex = -1;
    Config m_config;
    std::atomic_bool m_stopRequested { false };

    // Stored as int to keep this header independent from FFmpeg headers on TL3576 builds.
    int m_hwPixelFormatValue = -1;
};

#endif // FFMPEGRTSPWORKER_H
