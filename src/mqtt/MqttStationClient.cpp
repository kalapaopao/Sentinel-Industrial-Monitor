#include "MqttStationClient.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxy>
#include <QNetworkProxyFactory>

#include <QtMqtt/QMqttSubscription>
#include <QtMqtt/QMqttTopicFilter>
#include <QtMqtt/QMqttTopicName>

MqttStationClient::MqttStationClient(QObject *parent)
    : QObject(parent)
{
    QNetworkProxyFactory::setUseSystemConfiguration(false);
    QNetworkProxy::setApplicationProxy(QNetworkProxy::NoProxy);

    m_reconnectTimer.setInterval(2000);
    m_reconnectTimer.setSingleShot(true);
    connect(&m_reconnectTimer, &QTimer::timeout, this, &MqttStationClient::connectToBroker);

    m_heartbeatTimer.setInterval(1000);
    connect(&m_heartbeatTimer, &QTimer::timeout, this, &MqttStationClient::publishHeartbeat);

    connect(&m_client, &QMqttClient::connected, this, &MqttStationClient::handleConnected);
    connect(&m_client, &QMqttClient::disconnected, this, &MqttStationClient::handleDisconnected);
    connect(&m_client, &QMqttClient::stateChanged, this, &MqttStationClient::handleStateChanged);
    connect(&m_client, &QMqttClient::errorChanged, this, &MqttStationClient::handleErrorChanged);
    connect(&m_client,
            &QMqttClient::messageReceived,
            this,
            &MqttStationClient::handleMessageReceived);
}

bool MqttStationClient::isConnected() const
{
    return m_client.state() == QMqttClient::Connected;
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
    applyClientConfig();
    connectToBroker();
}

void MqttStationClient::stop()
{
    m_started = false;
    m_reconnectTimer.stop();
    m_heartbeatTimer.stop();
    setReady(false);

    if (isConnected()) {
        publishPresence(false, utcMsString());
    }

    m_client.disconnectFromHost();
}

void MqttStationClient::publishTestDetectRequest(const QString &checkpointId)
{
    if (!isConnected()) {
        log(QStringLiteral("detect/request skipped: MQTT is not connected, reconnect requested."));
        start();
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

    publishJson(topicUp(QStringLiteral("detect/request")), object, 1, false);
}

void MqttStationClient::connectToBroker()
{
    if (!m_started) {
        return;
    }

    if (m_client.state() != QMqttClient::Disconnected) {
        log(QStringLiteral("MQTT reconnect skipped, current state=%1")
                .arg(mqttStateName(m_client.state())));
        return;
    }

    applyClientConfig();
    log(QStringLiteral("Connecting MQTT broker %1:%2, clientId=%3")
            .arg(m_host)
            .arg(m_port)
            .arg(m_client.clientId()));
    m_client.connectToHost();
}

void MqttStationClient::handleConnected()
{
    log(QStringLiteral("MQTT connected."));
    m_reconnectTimer.stop();
    emit connectionStateChanged();

    subscribeDownTopics();
    publishPresence(true, utcMsString());
    publishHello();
}

void MqttStationClient::handleDisconnected()
{
    log(QStringLiteral("MQTT disconnected."));
    m_heartbeatTimer.stop();
    setReady(false);
    emit connectionStateChanged();

    if (m_started && !m_reconnectTimer.isActive()) {
        log(QStringLiteral("MQTT reconnect scheduled in 2000 ms."));
        m_reconnectTimer.start();
    }
}

void MqttStationClient::handleStateChanged(QMqttClient::ClientState state)
{
    log(QStringLiteral("MQTT state changed: %1").arg(mqttStateName(state)));
}

void MqttStationClient::handleErrorChanged(QMqttClient::ClientError error)
{
    if (error != QMqttClient::NoError) {
        log(QStringLiteral("MQTT error: %1").arg(mqttErrorName(error)));
    }
}

void MqttStationClient::handleMessageReceived(const QByteArray &message, const QMqttTopicName &topic)
{
    const QString topicName = topic.name();
    log(QStringLiteral("RX topic=%1 localUtcMs=%2 payload=%3")
            .arg(topicName)
            .arg(utcMsString())
            .arg(QString::fromUtf8(message)));

    const QJsonDocument document = QJsonDocument::fromJson(message);
    if (!document.isObject()) {
        log(QStringLiteral("RX ignored: payload is not a JSON object."));
        return;
    }

    const QJsonObject object = document.object();
    const QString type = object.value(QStringLiteral("type")).toString();

    if (topicName == topicDown(QStringLiteral("ready")) || type == QStringLiteral("system/ready")) {
        handleReady(object);
    } else if (topicName == topicDown(QStringLiteral("detect/accepted"))
               || type == QStringLiteral("detect/accepted")) {
        handleAccepted(object);
    } else if (topicName == topicDown(QStringLiteral("detect/result"))
               || type == QStringLiteral("detect/result")) {
        handleResult(object);
    } else if (topicName == topicDown(QStringLiteral("detect/error"))
               || type == QStringLiteral("detect/error")) {
        handleError(object);
    } else {
        log(QStringLiteral("RX ignored: unsupported down message type=%1").arg(type));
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

    publishJson(topicUp(QStringLiteral("heartbeat")), object, 0, false);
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

QString MqttStationClient::topicRoot() const
{
    return QStringLiteral("vision/v1/stations/%1").arg(m_stationId);
}

QString MqttStationClient::topicPresence() const
{
    return topicRoot() + QStringLiteral("/presence");
}

QString MqttStationClient::topicUp(const QString &name) const
{
    return topicRoot() + QStringLiteral("/up/") + name;
}

QString MqttStationClient::topicDown(const QString &name) const
{
    return topicRoot() + QStringLiteral("/down/") + name;
}

QString MqttStationClient::downFilter() const
{
    return topicRoot() + QStringLiteral("/down/#");
}

QString MqttStationClient::mqttStateName(QMqttClient::ClientState state) const
{
    switch (state) {
    case QMqttClient::Disconnected:
        return QStringLiteral("Disconnected");
    case QMqttClient::Connecting:
        return QStringLiteral("Connecting");
    case QMqttClient::Connected:
        return QStringLiteral("Connected");
    }
    return QStringLiteral("Unknown");
}

QString MqttStationClient::mqttErrorName(QMqttClient::ClientError error) const
{
    switch (error) {
    case QMqttClient::NoError:
        return QStringLiteral("NoError");
    case QMqttClient::InvalidProtocolVersion:
        return QStringLiteral("InvalidProtocolVersion");
    case QMqttClient::IdRejected:
        return QStringLiteral("IdRejected");
    case QMqttClient::ServerUnavailable:
        return QStringLiteral("ServerUnavailable");
    case QMqttClient::BadUsernameOrPassword:
        return QStringLiteral("BadUsernameOrPassword");
    case QMqttClient::NotAuthorized:
        return QStringLiteral("NotAuthorized");
    case QMqttClient::TransportInvalid:
        return QStringLiteral("TransportInvalid");
    case QMqttClient::ProtocolViolation:
        return QStringLiteral("ProtocolViolation");
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    case QMqttClient::Mqtt5SpecificError:
        return QStringLiteral("Mqtt5SpecificError");
#endif
    case QMqttClient::UnknownError:
        return QStringLiteral("UnknownError");
    default:
        return QStringLiteral("UnknownError");
    }
}

void MqttStationClient::applyClientConfig()
{
    QJsonObject will;
    will.insert(QStringLiteral("protocolVersion"), 1);
    will.insert(QStringLiteral("type"), QStringLiteral("system/presence"));
    will.insert(QStringLiteral("stationId"), m_stationId);
    will.insert(QStringLiteral("deviceId"), m_deviceId);
    will.insert(QStringLiteral("online"), false);
    will.insert(QStringLiteral("utcMs"), QStringLiteral("0"));

    m_client.setHostname(m_host);
    m_client.setPort(static_cast<quint16>(m_port));
    m_client.setClientId(QStringLiteral("vision-tl3576-%1").arg(m_stationId));
    m_client.setProtocolVersion(QMqttClient::MQTT_3_1_1);
    m_client.setWillTopic(topicPresence());
    m_client.setWillMessage(compactJsonBytes(will));
    m_client.setWillQoS(1);
    m_client.setWillRetain(true);
}

void MqttStationClient::subscribeDownTopics()
{
    QMqttSubscription *subscription = m_client.subscribe(QMqttTopicFilter(downFilter()), 1);
    if (!subscription) {
        log(QStringLiteral("Subscribe failed immediately topic=%1").arg(downFilter()));
        return;
    }

    log(QStringLiteral("Subscribe requested topic=%1 qos=1").arg(downFilter()));
    connect(subscription,
            &QMqttSubscription::stateChanged,
            this,
            [this](QMqttSubscription::SubscriptionState state) {
                log(QStringLiteral("Subscription state topic=%1 state=%2")
                        .arg(downFilter())
                        .arg(static_cast<int>(state)));
            });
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

    publishJson(topicPresence(), object, 1, true);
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

    publishJson(topicUp(QStringLiteral("hello")), object, 1, false);
}

void MqttStationClient::publishJson(const QString &topic,
                                    const QJsonObject &object,
                                    quint8 qos,
                                    bool retain)
{
    if (!isConnected()) {
        log(QStringLiteral("TX skipped: not connected topic=%1 payload=%2")
                .arg(topic)
                .arg(compactJson(object)));
        return;
    }

    const qint32 packetId = m_client.publish(QMqttTopicName(topic), compactJsonBytes(object), qos, retain);
    if (packetId == -1) {
        log(QStringLiteral("TX failed topic=%1 qos=%2 retain=%3 payload=%4")
                .arg(topic)
                .arg(QString::number(qos))
                .arg(retain ? QStringLiteral("true") : QStringLiteral("false"))
                .arg(compactJson(object)));
        return;
    }

    log(QStringLiteral("TX packetId=%1 topic=%2 qos=%3 retain=%4 payload=%5")
            .arg(packetId)
            .arg(topic)
            .arg(QString::number(qos))
            .arg(retain ? QStringLiteral("true") : QStringLiteral("false"))
            .arg(compactJson(object)));
}

void MqttStationClient::handleReady(const QJsonObject &object)
{
    if (object.value(QStringLiteral("stationId")).toString() != m_stationId) {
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
