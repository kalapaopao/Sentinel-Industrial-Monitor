#include "CameraController.h"

#include "OnvifRtspResolver.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMetaObject>
#include <QMutexLocker>
#include <QSaveFile>
#include <QUrl>
#include <QUrlQuery>

CameraController::CameraController(QObject *parent)
    : QObject(parent)
{
}

CameraController::~CameraController()
{
    for (int i = 0; i < static_cast<int>(m_slots.size()); ++i) {
        stopSlot(i, false);
    }
}

QVariantMap CameraController::defaultConfig() const
{
    QVariantMap config;
    config.insert(QStringLiteral("cameraName"), QStringLiteral("CAM 01"));
    config.insert(QStringLiteral("ip"), QStringLiteral("192.168.1.10"));
    config.insert(QStringLiteral("username"), QStringLiteral("admin"));
    config.insert(QStringLiteral("password"), QString());
    config.insert(QStringLiteral("rtspPort"), 554);
    config.insert(QStringLiteral("onvifPort"), 8899);
    config.insert(QStringLiteral("channel"), 1);
    config.insert(QStringLiteral("accessMode"), QStringLiteral("template"));
    config.insert(QStringLiteral("streamMode"), QStringLiteral("sub"));
    config.insert(QStringLiteral("mainStream"), true);
    config.insert(QStringLiteral("tcpTransport"), true);
    config.insert(QStringLiteral("lowLatency"), true);
    config.insert(QStringLiteral("customUrl"), QString());
    config.insert(QStringLiteral("targetWidth"), 640);
    config.insert(QStringLiteral("targetHeight"), 360);
    return config;
}

bool CameraController::openSlot(int slotIndex, const QVariant &config)
{
    qInfo() << "CameraController::openSlot called, slot =" << slotIndex
            << "config type =" << config.typeName();
    if (!isValidSlot(slotIndex)) {
        emit logMessage(QStringLiteral("CAMERA"), QStringLiteral("Invalid camera slot index."));
        qWarning() << "CameraController::openSlot invalid slot index" << slotIndex;
        return false;
    }

    stopSlot(slotIndex, false);

    CameraStreamWorker::Config workerConfig = configFromVariant(config);
    if (workerConfig.accessMode == QStringLiteral("onvif")) {
        OnvifRtspResolver resolver;
        OnvifRtspResolver::Request request;
        request.ip = workerConfig.ip;
        request.username = workerConfig.username;
        request.password = workerConfig.password;
        request.onvifPort = workerConfig.onvifPort;
        request.profileIndex = workerConfig.mainStream ? 0 : 1;
        request.timeoutMs = 3000;

        const OnvifRtspResolver::Result result = resolver.resolve(request);
        if (result.ok) {
            workerConfig.customUrl = result.url;
            emit logMessage(QStringLiteral("CAMERA"),
                            QStringLiteral("ONVIF profile %1/%2 resolved: %3.")
                                .arg(request.profileIndex + 1)
                                .arg(result.profileCount)
                                .arg(result.profileName.isEmpty()
                                         ? result.profileToken
                                         : result.profileName));
            qInfo() << "CameraController::openSlot ONVIF resolved"
                    << "profileIndex =" << request.profileIndex
                    << "profileCount =" << result.profileCount
                    << "url =" << result.url;
        } else {
            emit logMessage(QStringLiteral("CAMERA"),
                            QStringLiteral("ONVIF resolve failed, fallback to RTSP template: %1")
                                .arg(result.error));
            qWarning() << "CameraController::openSlot ONVIF resolve failed"
                       << result.error;
        }
    }
    qInfo() << "CameraController::openSlot parsed config"
            << "ip =" << workerConfig.ip
            << "port =" << workerConfig.rtspPort
            << "onvifPort =" << workerConfig.onvifPort
            << "user =" << workerConfig.username
            << "accessMode =" << workerConfig.accessMode
            << "streamMode =" << workerConfig.streamMode
            << "mainStream =" << workerConfig.mainStream
            << "tcp =" << workerConfig.tcpTransport
            << "lowLatency =" << workerConfig.lowLatency
            << "target =" << QSize(workerConfig.targetWidth, workerConfig.targetHeight);
    CameraStreamWorker *worker = new CameraStreamWorker(slotIndex, workerConfig);
    QThread *thread = new QThread(this);

    SlotState &slot = m_slots[slotIndex];
    slot.thread = thread;
    slot.worker = worker;
    slot.closing = false;
    slot.cameraName = workerConfig.cameraName.isEmpty()
        ? QStringLiteral("CAM %1").arg(slotIndex + 1, 2, 10, QLatin1Char('0'))
        : workerConfig.cameraName;
    slot.url = workerConfig.customUrl;
    if (slot.url.isEmpty()) {
        const int streamId = workerConfig.mainStream ? 0 : 1;
        slot.url = QStringLiteral("rtsp://%1:%2/user=%3&password=%4&channel=%5&stream=%6.sdp?")
            .arg(workerConfig.ip)
            .arg(workerConfig.rtspPort)
            .arg(workerConfig.username)
            .arg(workerConfig.password)
            .arg(workerConfig.channel)
            .arg(streamId);
    }
    slot.status = QStringLiteral("connecting");
    {
        QMutexLocker locker(&slot.mutex);
        slot.frame = QImage();
        for (QImage &snapshot : slot.snapshots) {
            snapshot = QImage();
        }
        slot.snapshotRevisions.fill(0);
        slot.uiFrameIntervalMs = workerConfig.uiFrameIntervalMs;
        slot.lastFrameNotifyUtcMs = 0;
        slot.frameChangePending = false;
        ++slot.revision;
    }

    worker->moveToThread(thread);

    connect(thread, &QThread::started, worker, &CameraStreamWorker::process);
    connect(worker,
            &CameraStreamWorker::frameReady,
            this,
            &CameraController::handleFrameReady,
            Qt::DirectConnection);
    connect(worker, &CameraStreamWorker::statusChanged, this,
            [this](int changedSlot, const QString &status, const QString &detail) {
                const QString line = QStringLiteral("Slot %1 status=%2 detail=%3")
                                         .arg(changedSlot + 1)
                                         .arg(status, detail);
                if (status == QStringLiteral("error")) {
                    qWarning().noquote() << line;
                } else {
                    qInfo().noquote() << line;
                }
                emit slotStatusChanged(changedSlot, status, detail);
            });
    connect(worker, &CameraStreamWorker::logMessage, this,
            [this](const QString &type, const QString &message) {
                qInfo().noquote() << QStringLiteral("[%1] %2").arg(type, message);
                emit logMessage(type, message);
            });
    connect(worker, &CameraStreamWorker::finished, this, &CameraController::handleWorkerFinished);
    connect(worker, &CameraStreamWorker::finished, thread, &QThread::quit);
    connect(thread, &QThread::finished, worker, &QObject::deleteLater);
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);

    emit slotOpened(slotIndex, slot.cameraName, slot.url);
    emit slotStatusChanged(slotIndex, QStringLiteral("connecting"), QStringLiteral("Opening RTSP stream..."));

    thread->start();
    qInfo() << "CameraController::openSlot worker thread started for slot" << slotIndex;
    return true;
}

void CameraController::closeSlot(int slotIndex)
{
    stopSlot(slotIndex, true);
}

QString CameraController::frameSource(int slotIndex, int revision) const
{
    return QStringLiteral("image://camera/slot%1?rev=%2").arg(slotIndex).arg(revision);
}

QString CameraController::snapshotSource(int slotIndex, int checkpointIndex, int revision) const
{
    return QStringLiteral("image://camera/snapshot%1_%2?rev=%3")
        .arg(slotIndex)
        .arg(checkpointIndex)
        .arg(revision);
}

int CameraController::captureSnapshot(int slotIndex, int checkpointIndex)
{
    if (!isValidSlot(slotIndex) || !isValidCheckpoint(checkpointIndex)) {
        return 0;
    }

    SlotState &slot = m_slots[slotIndex];
    QMutexLocker locker(&slot.mutex);
    if (slot.frame.isNull()) {
        return 0;
    }

    slot.snapshots[checkpointIndex] = slot.frame;
    return ++slot.snapshotRevisions[checkpointIndex];
}

bool CameraController::hasFrame(int slotIndex) const
{
    if (!isValidSlot(slotIndex)) {
        return false;
    }

    const SlotState &slot = m_slots[slotIndex];
    QMutexLocker locker(&slot.mutex);
    return !slot.frame.isNull();
}

bool CameraController::saveTextFile(const QUrl &fileUrl, const QString &content)
{
    if (!fileUrl.isValid() || !fileUrl.isLocalFile()) {
        emit logMessage(QStringLiteral("ERROR"), QStringLiteral("Invalid export file path."));
        return false;
    }

    QString path = fileUrl.toLocalFile();
    if (path.isEmpty()) {
        emit logMessage(QStringLiteral("ERROR"), QStringLiteral("Export file path is empty."));
        return false;
    }

    if (QFileInfo(path).suffix().isEmpty()) {
        path += QStringLiteral(".txt");
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        emit logMessage(QStringLiteral("ERROR"),
                        QStringLiteral("Failed to open export file: %1")
                            .arg(QDir::toNativeSeparators(path)));
        return false;
    }

    const QByteArray data = content.toUtf8();
    if (file.write(data) != data.size()) {
        emit logMessage(QStringLiteral("ERROR"),
                        QStringLiteral("Failed to write export file: %1")
                            .arg(QDir::toNativeSeparators(path)));
        return false;
    }

    if (!file.commit()) {
        emit logMessage(QStringLiteral("ERROR"),
                        QStringLiteral("Failed to save export file: %1")
                            .arg(QDir::toNativeSeparators(path)));
        return false;
    }

    emit logMessage(QStringLiteral("SYSTEM"),
                    QStringLiteral("Log exported to %1.")
                        .arg(QDir::toNativeSeparators(path)));
    return true;
}

bool CameraController::exportTextFileWithDialog(const QString &content)
{
    const QString defaultName = QStringLiteral("operation-log-%1.txt")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-hhmmss")));
    const QString defaultPath = QDir::home().filePath(defaultName);
    const QString fileName = QFileDialog::getSaveFileName(
        nullptr,
        QStringLiteral("导出作业检测日志"),
        defaultPath,
        QStringLiteral("Text files (*.txt);;All files (*)"));

    if (fileName.isEmpty()) {
        return false;
    }

    return saveTextFile(QUrl::fromLocalFile(fileName), content);
}

QImage CameraController::frameForSlot(int slotIndex, QSize *size) const
{
    if (!isValidSlot(slotIndex)) {
        if (size) {
            *size = QSize();
        }
        return QImage();
    }

    const SlotState &slot = m_slots[slotIndex];
    QMutexLocker locker(&slot.mutex);
    if (size) {
        *size = slot.frame.size();
    }
    return slot.frame;
}

QImage CameraController::snapshotForSlot(int slotIndex, int checkpointIndex, QSize *size) const
{
    if (!isValidSlot(slotIndex) || !isValidCheckpoint(checkpointIndex)) {
        if (size) {
            *size = QSize();
        }
        return QImage();
    }

    const SlotState &slot = m_slots[slotIndex];
    QMutexLocker locker(&slot.mutex);
    if (size) {
        *size = slot.snapshots[checkpointIndex].size();
    }
    return slot.snapshots[checkpointIndex];
}

void CameraController::handleFrameReady(int slotIndex, const QImage &image)
{
    if (!isValidSlot(slotIndex)) {
        return;
    }

    SlotState &slot = m_slots[slotIndex];
    int revision = 0;
    bool shouldNotify = false;
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    {
        QMutexLocker locker(&slot.mutex);
        slot.frame = image;
        revision = ++slot.revision;
        const bool intervalElapsed = slot.lastFrameNotifyUtcMs <= 0
            || nowMs - slot.lastFrameNotifyUtcMs >= slot.uiFrameIntervalMs;
        if (intervalElapsed && !slot.frameChangePending) {
            slot.lastFrameNotifyUtcMs = nowMs;
            slot.frameChangePending = true;
            shouldNotify = true;
        }
    }
    if (revision == 1 || revision % 50 == 0) {
        qInfo() << "CameraController::handleFrameReady slot =" << slotIndex
                << "revision =" << revision
                << "size =" << image.size();
    }
    if (!shouldNotify) {
        return;
    }

    QMetaObject::invokeMethod(this, [this, slotIndex]() {
        if (!isValidSlot(slotIndex)) {
            return;
        }

        SlotState &slot = m_slots[slotIndex];
        int latestRevision = 0;
        {
            QMutexLocker locker(&slot.mutex);
            latestRevision = slot.revision;
            slot.frameChangePending = false;
        }

        slot.status = QStringLiteral("online");
        emit frameChanged(slotIndex, latestRevision);
    }, Qt::QueuedConnection);
}

void CameraController::handleWorkerFinished(int slotIndex)
{
    if (!isValidSlot(slotIndex)) {
        return;
    }

    SlotState &slot = m_slots[slotIndex];
    qInfo() << "CameraController::handleWorkerFinished slot =" << slotIndex
            << "closing =" << slot.closing
            << "status =" << slot.status;
    slot.thread = nullptr;
    slot.worker = nullptr;
    if (slot.closing) {
        slot.status = QStringLiteral("empty");
    } else if (slot.status != QStringLiteral("online")) {
        slot.status = QStringLiteral("error");
    }
}

CameraStreamWorker::Config CameraController::configFromVariant(const QVariant &config) const
{
    QVariantMap merged = defaultConfig();
    QVariantMap incoming = config.toMap();
    if (incoming.isEmpty() && config.canConvert<QVariantMap>()) {
        incoming = config.value<QVariantMap>();
    }

    for (auto it = incoming.constBegin(); it != incoming.constEnd(); ++it) {
        merged.insert(it.key(), it.value());
    }

    CameraStreamWorker::Config result;
    result.cameraName = merged.value(QStringLiteral("cameraName")).toString();
    result.ip = merged.value(QStringLiteral("ip")).toString().trimmed();
    result.username = merged.value(QStringLiteral("username")).toString();
    result.password = merged.value(QStringLiteral("password")).toString();
    result.rtspPort = merged.value(QStringLiteral("rtspPort")).toInt();
    result.onvifPort = merged.value(QStringLiteral("onvifPort"), 8899).toInt();
    result.channel = merged.value(QStringLiteral("channel")).toInt();
    result.accessMode = merged.value(QStringLiteral("accessMode"), QStringLiteral("template")).toString().trimmed();
    result.streamMode = merged.value(QStringLiteral("streamMode"), QStringLiteral("sub")).toString().trimmed();
    if (result.accessMode.isEmpty()) {
        result.accessMode = QStringLiteral("template");
    }
    if (result.streamMode.isEmpty()) {
        result.streamMode = QStringLiteral("sub");
    }
    result.mainStream = result.streamMode == QStringLiteral("main")
        || (result.streamMode != QStringLiteral("sub")
            && result.streamMode != QStringLiteral("auto")
            && merged.value(QStringLiteral("mainStream")).toBool());
    result.tcpTransport = true;
    result.lowLatency = !result.mainStream;
    result.customUrl = merged.value(QStringLiteral("customUrl")).toString().trimmed();
    result.targetWidth = qMax(160, merged.value(QStringLiteral("targetWidth")).toInt());
    result.targetHeight = qMax(90, merged.value(QStringLiteral("targetHeight")).toInt());
    if (result.mainStream) {
        result.rtspLatencyMs = 220;
        result.sinkMaxBuffers = 3;
        result.uiFrameIntervalMs = 67;
    } else {
        result.rtspLatencyMs = 100;
        result.sinkMaxBuffers = 2;
        result.uiFrameIntervalMs = 50;
    }
    return result;
}

bool CameraController::isValidSlot(int slotIndex) const
{
    return slotIndex >= 0 && slotIndex < static_cast<int>(m_slots.size());
}

bool CameraController::isValidCheckpoint(int checkpointIndex) const
{
    return checkpointIndex >= 0
        && checkpointIndex < static_cast<int>(m_slots.front().snapshots.size());
}

void CameraController::stopSlot(int slotIndex, bool emitClosed)
{
    if (!isValidSlot(slotIndex)) {
        return;
    }

    SlotState &slot = m_slots[slotIndex];
    slot.closing = true;
    if (slot.worker) {
        slot.worker->stop();
    }
    if (slot.thread) {
        slot.thread->quit();
        if (!slot.thread->wait(7000)) {
            emit logMessage(QStringLiteral("CAMERA"),
                            QStringLiteral("Slot %1 worker did not stop before timeout.")
                                .arg(slotIndex + 1));
        }
    }

    slot.thread = nullptr;
    slot.worker = nullptr;
    slot.cameraName.clear();
    slot.url.clear();
    slot.status = QStringLiteral("empty");
    {
        QMutexLocker locker(&slot.mutex);
        slot.frame = QImage();
        for (QImage &snapshot : slot.snapshots) {
            snapshot = QImage();
        }
        slot.snapshotRevisions.fill(0);
        slot.lastFrameNotifyUtcMs = 0;
        slot.frameChangePending = false;
        ++slot.revision;
    }

    if (emitClosed) {
        emit slotClosed(slotIndex);
        emit frameChanged(slotIndex, slot.revision);
    }
}
