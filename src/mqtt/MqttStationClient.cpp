#include "MqttStationClient.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>

#include <mosquitto.h>

namespace {

const char kPublishTopic[] = "test/from-rk";
const char kSubscribeTopic[] = "test/from-nx";
const int kKeepAliveSeconds = 60;
const int kReconnectDelayMs = 2000;

QString mosquittoErrorText(int result)
{
    return QString::fromLocal8Bit(mosquitto_strerror(result));
}

} // namespace

MqttStationClient::MqttStationClient(QObject *parent)
    : QObject(parent)
{
    m_reconnectTimer.setInterval(kReconnectDelayMs);
    m_reconnectTimer.setSingleShot(true);
    connect(&m_reconnectTimer, &QTimer::timeout, this, &MqttStationClient::connectToBroker);

    m_heartbeatTimer.setInterval(1000);
    connect(&m_heartbeatTimer, &QTimer::timeout, this, &MqttStationClient::publishHeartbeat);
}

MqttStationClient::~MqttStationClient()
{
    stop();
}

bool MqttStationClient::isConnected() const
{
    return m_connected;
}

bool MqttStationClient::isReady() const
{
    return m_ready;
}

QString MqttStationClient::host() const
{
    return m_host;
}

int MqttStationClient::port() const
{
    return m_port;
}

QString MqttStationClient::stationId() const
{
    return m_stationId;
}

QString MqttStationClient::deviceId() const
{
    return m_deviceId;
}

QString MqttStationClient::cameraId() const
{
    return m_cameraId;
}

void MqttStationClient::setHost(const QString &host)
{
    if (m_host == host) {
        return;
    }
    m_host = host;
    emit configChanged();
}

void MqttStationClient::setPort(int port)
{
    if (m_port == port) {
        return;
    }
    m_port = port;
    emit configChanged();
}

void MqttStationClient::setStationId(const QString &stationId)
{
    if (m_stationId == stationId) {
        return;
    }
    m_stationId = stationId;
    emit configChanged();
}

void MqttStationClient::setDeviceId(const QString &deviceId)
{
    if (m_deviceId == deviceId) {
        return;
    }
    m_deviceId = deviceId;
    emit configChanged();
}

void MqttStationClient::setCameraId(const QString &cameraId)
{
    if (m_cameraId == cameraId) {
        return;
    }
    m_cameraId = cameraId;
    emit configChanged();
}

void MqttStationClient::start()
{
    if (m_started) {
        log(QStringLiteral("MQTT client already started."));
        return;
    }

    m_started = true;
    if (!initializeClient()) {
        m_started = false;
        return;
    }

    connectToBroker();
}

void MqttStationClient::stop()
{
    m_started = false;
    m_reconnectTimer.stop();
    m_heartbeatTimer.stop();
    setReady(false);

    if (m_connected) {
        publishPresence(false, utcMsString());
    }

    destroyClient();
}

void MqttStationClient::publishTestDetectRequest(const QString &checkpointId)
{
    if (!isConnected()) {
        log(QStringLiteral("detect/request skipped: MQTT is not connected, reconnect requested."));
        if (!m_started) {
            start();
        } else if (!m_reconnectTimer.isActive()) {
            m_reconnectTimer.start();
        }
        return;
    }

    if (!m_ready) {
        log(QStringLiteral("NX is not ready yet; sending manual test detect/request anyway."));
    }

    ++m_requestSequence;
    const QString captureUtcMs = utcMsString();
    const QString requestUtcMs = utcMsString();
    const QString taskId = QStringLiteral("%1-%2-%3")
                               .arg(m_stationId)
                               .arg(captureUtcMs)
                               .arg(m_requestSequence, 6, 10, QLatin1Char('0'));

    QJsonObject trigger;
    trigger.insert(QStringLiteral("kind"), QStringLiteral("manual"));
    trigger.insert(QStringLiteral("checkpointId"), checkpointId.trimmed());

    QJsonObject object;
    object.insert(QStringLiteral("protocolVersion"), 1);
    object.insert(QStringLiteral("type"), QStringLiteral("detect/request"));
    object.insert(QStringLiteral("taskId"), taskId);
    object.insert(QStringLiteral("stationId"), m_stationId);
    object.insert(QStringLiteral("deviceId"), m_deviceId);
    object.insert(QStringLiteral("cameraId"), m_cameraId);
    object.insert(QStringLiteral("captureUtcMs"), captureUtcMs);
    object.insert(QStringLiteral("requestUtcMs"), requestUtcMs);
    object.insert(QStringLiteral("frameSequence"), QString::number(m_requestSequence));
    object.insert(QStringLiteral("trigger"), trigger);

    PendingRequest pending;
    pending.taskId = taskId;
    pending.captureUtcMs = captureUtcMs;
    pending.requestUtcMs = requestUtcMs;
    m_pendingRequests.insert(taskId, pending);

    publishJson(publishTopic(), object, 1, false);
}

void MqttStationClient::connectToBroker()
{
    if (!m_started || !m_client || m_connected) {
        return;
    }

    int result = MOSQ_ERR_SUCCESS;
    if (m_loopRunning) {
        log(QStringLiteral("Reconnecting MQTT broker %1:%2").arg(m_host).arg(m_port));
        result = mosquitto_reconnect_async(m_client);
    } else {
        const QByteArray hostBytes = m_host.toUtf8();
        log(QStringLiteral("Connecting MQTT broker %1:%2, publish=%3, subscribe=%4")
                .arg(m_host)
                .arg(m_port)
                .arg(publishTopic())
                .arg(subscribeTopic()));
        result = mosquitto_connect_async(m_client, hostBytes.constData(), m_port, kKeepAliveSeconds);
        if (result == MOSQ_ERR_SUCCESS) {
            result = mosquitto_loop_start(m_client);
            m_loopRunning = (result == MOSQ_ERR_SUCCESS);
        }
    }

    if (result != MOSQ_ERR_SUCCESS) {
        log(QStringLiteral("MQTT connection request failed: %1 (%2)")
                .arg(mosquittoErrorText(result))
                .arg(result));
        if (m_started && !m_reconnectTimer.isActive()) {
            m_reconnectTimer.start();
        }
    }
}

void MqttStationClient::handleConnected(int result)
{
    if (!m_started) {
        return;
    }

    if (result != 0) {
        log(QStringLiteral("MQTT broker rejected connection: %1 (%2)")
                .arg(mosquitto_connack_string(result))
                .arg(result));
        if (!m_reconnectTimer.isActive()) {
            m_reconnectTimer.start();
        }
        return;
    }

    m_reconnectTimer.stop();
    if (!m_connected) {
        m_connected = true;
        emit connectionStateChanged();
    }

    log(QStringLiteral("MQTT connected."));
    subscribeInputTopic();
    publishPresence(true, utcMsString());
    publishHello();
}

void MqttStationClient::handleDisconnected(int result)
{
    if (m_connected) {
        m_connected = false;
        emit connectionStateChanged();
    }

    m_heartbeatTimer.stop();
    setReady(false);
    log(QStringLiteral("MQTT disconnected: %1 (%2)")
            .arg(mosquittoErrorText(result))
            .arg(result));

    if (m_started && !m_reconnectTimer.isActive()) {
        log(QStringLiteral("MQTT reconnect scheduled in %1 ms.").arg(kReconnectDelayMs));
        m_reconnectTimer.start();
    }
}

void MqttStationClient::handleMessageReceived(const QByteArray &message, const QString &topic)
{
    log(QStringLiteral("RX topic=%1 localUtcMs=%2 payload=%3")
            .arg(topic)
            .arg(utcMsString())
            .arg(QString::fromUtf8(message)));

    const QJsonDocument document = QJsonDocument::fromJson(message);
    if (!document.isObject()) {
        log(QStringLiteral("RX ignored: payload is not a JSON object."));
        return;
    }

    const QJsonObject object = document.object();
    const QString type = object.value(QStringLiteral("type")).toString();

    if (type == QStringLiteral("system/ready")) {
        handleReady(object);
    } else if (type == QStringLiteral("detect/accepted")) {
        handleAccepted(object);
    } else if (type == QStringLiteral("detect/result")) {
        handleResult(object);
    } else if (type == QStringLiteral("detect/error")) {
        handleError(object);
    } else {
        log(QStringLiteral("RX ignored: unsupported message type=%1").arg(type));
    }
}

void MqttStationClient::publishHeartbeat()
{
    if (!isConnected()) {
        return;
    }

    QJsonObject cameraState;
    cameraState.insert(QStringLiteral("cameraId"), m_cameraId);
    cameraState.insert(QStringLiteral("streamOnline"), false);
    cameraState.insert(QStringLiteral("latestFrameUtcMs"), QStringLiteral("0"));

    QJsonArray cameraStates;
    cameraStates.append(cameraState);

    QJsonObject object;
    object.insert(QStringLiteral("protocolVersion"), 1);
    object.insert(QStringLiteral("type"), QStringLiteral("system/heartbeat"));
    object.insert(QStringLiteral("stationId"), m_stationId);
    object.insert(QStringLiteral("deviceId"), m_deviceId);
    object.insert(QStringLiteral("utcMs"), utcMsString());
    object.insert(QStringLiteral("cameraStates"), cameraStates);

    publishJson(publishTopic(), object, 0, false);
}

QString MqttStationClient::utcMsString() const
{
    return QString::number(QDateTime::currentMSecsSinceEpoch());
}

QString MqttStationClient::compactJson(const QJsonObject &object) const
{
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

QByteArray MqttStationClient::compactJsonBytes(const QJsonObject &object) const
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

QString MqttStationClient::publishTopic() const
{
    return QString::fromLatin1(kPublishTopic);
}

QString MqttStationClient::subscribeTopic() const
{
    return QString::fromLatin1(kSubscribeTopic);
}

bool MqttStationClient::initializeClient()
{
    if (m_client) {
        return true;
    }

    int result = mosquitto_lib_init();
    if (result != MOSQ_ERR_SUCCESS) {
        log(QStringLiteral("mosquitto_lib_init failed: %1 (%2)")
                .arg(mosquittoErrorText(result))
                .arg(result));
        return false;
    }
    m_libraryInitialized = true;

    const QString clientId = QStringLiteral("vision-tl3576-%1-%2")
                                 .arg(m_stationId)
                                 .arg(QCoreApplication::applicationPid());
    const QByteArray clientIdBytes = clientId.toUtf8();
    m_client = mosquitto_new(clientIdBytes.constData(), true, this);
    if (!m_client) {
        log(QStringLiteral("mosquitto_new failed."));
        destroyClient();
        return false;
    }

    mosquitto_connect_callback_set(m_client, &MqttStationClient::onConnect);
    mosquitto_disconnect_callback_set(m_client, &MqttStationClient::onDisconnect);
    mosquitto_message_callback_set(m_client, &MqttStationClient::onMessage);
    mosquitto_publish_callback_set(m_client, &MqttStationClient::onPublish);
    mosquitto_reconnect_delay_set(m_client, 2, 10, true);

    QJsonObject will;
    will.insert(QStringLiteral("protocolVersion"), 1);
    will.insert(QStringLiteral("type"), QStringLiteral("system/presence"));
    will.insert(QStringLiteral("stationId"), m_stationId);
    will.insert(QStringLiteral("deviceId"), m_deviceId);
    will.insert(QStringLiteral("online"), false);
    will.insert(QStringLiteral("utcMs"), QStringLiteral("0"));
    const QByteArray willPayload = compactJsonBytes(will);
    result = mosquitto_will_set(m_client,
                                kPublishTopic,
                                willPayload.size(),
                                willPayload.constData(),
                                1,
                                true);
    if (result != MOSQ_ERR_SUCCESS) {
        log(QStringLiteral("mosquitto_will_set failed: %1 (%2)")
                .arg(mosquittoErrorText(result))
                .arg(result));
        destroyClient();
        return false;
    }

    return true;
}

void MqttStationClient::destroyClient()
{
    if (m_client) {
        mosquitto_disconnect(m_client);
        if (m_loopRunning) {
            mosquitto_loop_stop(m_client, true);
            m_loopRunning = false;
        }
        mosquitto_destroy(m_client);
        m_client = nullptr;
    }

    if (m_connected) {
        m_connected = false;
        emit connectionStateChanged();
    }

    if (m_libraryInitialized) {
        mosquitto_lib_cleanup();
        m_libraryInitialized = false;
    }
}

void MqttStationClient::subscribeInputTopic()
{
    int messageId = 0;
    const int result = mosquitto_subscribe(m_client, &messageId, kSubscribeTopic, 1);
    if (result != MOSQ_ERR_SUCCESS) {
        log(QStringLiteral("Subscribe failed topic=%1: %2 (%3)")
                .arg(subscribeTopic())
                .arg(mosquittoErrorText(result))
                .arg(result));
        return;
    }

    log(QStringLiteral("Subscribe requested topic=%1 qos=1 messageId=%2")
            .arg(subscribeTopic())
            .arg(messageId));
}

void MqttStationClient::publishPresence(bool online, const QString &utcMs)
{
    QJsonObject object;
    object.insert(QStringLiteral("protocolVersion"), 1);
    object.insert(QStringLiteral("type"), QStringLiteral("system/presence"));
    object.insert(QStringLiteral("stationId"), m_stationId);
    object.insert(QStringLiteral("deviceId"), m_deviceId);
    object.insert(QStringLiteral("online"), online);
    object.insert(QStringLiteral("utcMs"), utcMs);

    publishJson(publishTopic(), object, 1, true);
}

void MqttStationClient::publishHello()
{
    QJsonArray cameraIds;
    cameraIds.append(m_cameraId);

    QJsonObject object;
    object.insert(QStringLiteral("protocolVersion"), 1);
    object.insert(QStringLiteral("type"), QStringLiteral("system/hello"));
    object.insert(QStringLiteral("stationId"), m_stationId);
    object.insert(QStringLiteral("deviceId"), m_deviceId);
    object.insert(QStringLiteral("cameraIds"), cameraIds);
    object.insert(QStringLiteral("clientVersion"), m_clientVersion);
    object.insert(QStringLiteral("utcMs"), utcMsString());

    publishJson(publishTopic(), object, 1, false);
}

void MqttStationClient::publishJson(const QString &topic,
                                    const QJsonObject &object,
                                    quint8 qos,
                                    bool retain)
{
    const QByteArray payload = compactJsonBytes(object);
    if (!isConnected() || !m_client) {
        log(QStringLiteral("TX skipped: not connected topic=%1 payload=%2")
                .arg(topic)
                .arg(QString::fromUtf8(payload)));
        return;
    }

    const QByteArray topicBytes = topic.toUtf8();
    int messageId = 0;
    const int result = mosquitto_publish(m_client,
                                         &messageId,
                                         topicBytes.constData(),
                                         payload.size(),
                                         payload.constData(),
                                         qos,
                                         retain);
    if (result != MOSQ_ERR_SUCCESS) {
        log(QStringLiteral("TX failed topic=%1 qos=%2 retain=%3 error=%4 (%5) payload=%6")
                .arg(topic)
                .arg(qos)
                .arg(retain ? QStringLiteral("true") : QStringLiteral("false"))
                .arg(mosquittoErrorText(result))
                .arg(result)
                .arg(QString::fromUtf8(payload)));
        return;
    }

    log(QStringLiteral("TX messageId=%1 topic=%2 qos=%3 retain=%4 payload=%5")
            .arg(messageId)
            .arg(topic)
            .arg(qos)
            .arg(retain ? QStringLiteral("true") : QStringLiteral("false"))
            .arg(QString::fromUtf8(payload)));
}

void MqttStationClient::handleReady(const QJsonObject &object)
{
    const QString messageStationId = object.value(QStringLiteral("stationId")).toString();
    if (!messageStationId.isEmpty() && messageStationId != m_stationId) {
        log(QStringLiteral("ready ignored: stationId mismatch."));
        return;
    }

    const QString status = object.value(QStringLiteral("status")).toString();
    setReady(status == QStringLiteral("ok"));
    log(QStringLiteral("NX ready status=%1 serverVersion=%2 serverUtcMs=%3")
            .arg(status)
            .arg(object.value(QStringLiteral("serverVersion")).toString())
            .arg(object.value(QStringLiteral("serverUtcMs")).toString()));

    if (m_ready && !m_heartbeatTimer.isActive()) {
        m_heartbeatTimer.start();
    }
}

void MqttStationClient::handleAccepted(const QJsonObject &object)
{
    const QString taskId = object.value(QStringLiteral("taskId")).toString();
    if (!m_pendingRequests.contains(taskId)) {
        log(QStringLiteral("accepted ignored: unknown taskId=%1").arg(taskId));
        return;
    }

    PendingRequest pending = m_pendingRequests.value(taskId);
    if (pending.acceptedReceived) {
        log(QStringLiteral("accepted duplicate ignored taskId=%1").arg(taskId));
        return;
    }

    pending.acceptedReceived = true;
    pending.acceptedUtcMs = object.value(QStringLiteral("acceptedUtcMs")).toString();
    m_pendingRequests.insert(taskId, pending);

    const qint64 requestMs = pending.requestUtcMs.toLongLong();
    const qint64 acceptedMs = pending.acceptedUtcMs.toLongLong();
    log(QStringLiteral("accepted taskId=%1 status=%2 request->accepted=%3 ms")
            .arg(taskId)
            .arg(object.value(QStringLiteral("status")).toString())
            .arg(acceptedMs - requestMs));
}

void MqttStationClient::handleResult(const QJsonObject &object)
{
    const QString taskId = object.value(QStringLiteral("taskId")).toString();
    if (!m_pendingRequests.contains(taskId)) {
        log(QStringLiteral("result ignored: unknown taskId=%1").arg(taskId));
        return;
    }

    PendingRequest pending = m_pendingRequests.value(taskId);
    if (pending.resultReceived) {
        log(QStringLiteral("result duplicate ignored taskId=%1").arg(taskId));
        return;
    }

    pending.resultReceived = true;
    m_pendingRequests.insert(taskId, pending);

    const qint64 requestMs = pending.requestUtcMs.toLongLong();
    const qint64 acceptedMs = object.value(QStringLiteral("acceptedUtcMs")).toString().toLongLong();
    const qint64 resultMs = object.value(QStringLiteral("resultUtcMs")).toString().toLongLong();

    log(QStringLiteral("result taskId=%1 status=%2 matchDeltaMs=%3 request->accepted=%4 ms request->result=%5 ms")
            .arg(taskId)
            .arg(object.value(QStringLiteral("status")).toString())
            .arg(object.value(QStringLiteral("matchDeltaMs")).toString())
            .arg(acceptedMs > 0 ? QString::number(acceptedMs - requestMs) : QStringLiteral("n/a"))
            .arg(resultMs > 0 ? QString::number(resultMs - requestMs) : QStringLiteral("n/a")));
}

void MqttStationClient::handleError(const QJsonObject &object)
{
    const QString taskId = object.value(QStringLiteral("taskId")).toString();
    if (taskId.isEmpty()) {
        log(QStringLiteral("detect/error received without taskId errorCode=%1 message=%2")
                .arg(object.value(QStringLiteral("errorCode")).toString())
                .arg(object.value(QStringLiteral("message")).toString()));
        return;
    }

    if (!m_pendingRequests.contains(taskId)) {
        log(QStringLiteral("error ignored: unknown taskId=%1 errorCode=%2")
                .arg(taskId)
                .arg(object.value(QStringLiteral("errorCode")).toString()));
        return;
    }

    PendingRequest pending = m_pendingRequests.value(taskId);
    if (pending.errorReceived) {
        log(QStringLiteral("error duplicate ignored taskId=%1").arg(taskId));
        return;
    }

    pending.errorReceived = true;
    m_pendingRequests.insert(taskId, pending);

    log(QStringLiteral("error taskId=%1 errorCode=%2 message=%3")
            .arg(taskId)
            .arg(object.value(QStringLiteral("errorCode")).toString())
            .arg(object.value(QStringLiteral("message")).toString()));
}

void MqttStationClient::setReady(bool ready)
{
    if (m_ready == ready) {
        return;
    }

    m_ready = ready;
    emit readyChanged();
}

void MqttStationClient::log(const QString &message)
{
    qInfo().noquote() << QStringLiteral("[MQTT] %1").arg(message);
    emit logMessage(QStringLiteral("MQTT"), message);
}

void MqttStationClient::onConnect(struct mosquitto *, void *userData, int result)
{
    MqttStationClient *self = static_cast<MqttStationClient *>(userData);
    QMetaObject::invokeMethod(
        self,
        [self, result]() { self->handleConnected(result); },
        Qt::QueuedConnection);
}

void MqttStationClient::onDisconnect(struct mosquitto *, void *userData, int result)
{
    MqttStationClient *self = static_cast<MqttStationClient *>(userData);
    QMetaObject::invokeMethod(
        self,
        [self, result]() { self->handleDisconnected(result); },
        Qt::QueuedConnection);
}

void MqttStationClient::onMessage(struct mosquitto *,
                                  void *userData,
                                  const struct mosquitto_message *message)
{
    MqttStationClient *self = static_cast<MqttStationClient *>(userData);
    const QString topic = message->topic ? QString::fromUtf8(message->topic) : QString();
    const QByteArray payload(static_cast<const char *>(message->payload), message->payloadlen);
    QMetaObject::invokeMethod(
        self,
        [self, payload, topic]() { self->handleMessageReceived(payload, topic); },
        Qt::QueuedConnection);
}

void MqttStationClient::onPublish(struct mosquitto *, void *userData, int messageId)
{
    MqttStationClient *self = static_cast<MqttStationClient *>(userData);
    QMetaObject::invokeMethod(
        self,
        [self, messageId]() {
            self->log(QStringLiteral("Publish acknowledged messageId=%1").arg(messageId));
        },
        Qt::QueuedConnection);
}
