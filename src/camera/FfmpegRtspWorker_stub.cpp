#include "FfmpegRtspWorker.h"

FfmpegRtspWorker::FfmpegRtspWorker(int slotIndex, const Config &config, QObject *parent)
    : QObject(parent)
    , m_slotIndex(slotIndex)
    , m_config(config)
{
}

void FfmpegRtspWorker::process()
{
    emit statusChanged(m_slotIndex,
                       QStringLiteral("error"),
                       QStringLiteral("The Windows FFmpeg backend is not available in this build."));
    emit logMessage(QStringLiteral("CAMERA"),
                    QStringLiteral("Slot %1 cannot start: platform backend is not implemented yet.")
                        .arg(m_slotIndex + 1));
    emit finished(m_slotIndex);
}

void FfmpegRtspWorker::stop()
{
    m_stopRequested.store(true);
}

QString FfmpegRtspWorker::buildRtspUrl() const
{
    if (!m_config.customUrl.trimmed().isEmpty()) {
        return m_config.customUrl.trimmed();
    }

    const int streamId = m_config.mainStream ? 0 : 1;
    return QStringLiteral("rtsp://%1:%2/user=%3&password=%4&channel=%5&stream=%6.sdp?")
        .arg(m_config.ip)
        .arg(m_config.rtspPort)
        .arg(m_config.username)
        .arg(m_config.password)
        .arg(m_config.channel)
        .arg(streamId);
}

bool FfmpegRtspWorker::stopRequested() const
{
    return m_stopRequested.load();
}
