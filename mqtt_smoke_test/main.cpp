#include <QCoreApplication>
#include <QCommandLineParser>
#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxy>
#include <QNetworkProxyFactory>
#include <QTimer>
#include <QUuid>

#include <QtMqtt/QMqttClient>
#include <QtMqtt/QMqttSubscription>
#include <QtMqtt/QMqttTopicFilter>
#include <QtMqtt/QMqttTopicName>

namespace {

const char kTopicToUbuntu[] = "vision/test/to-ubuntu";
const char kTopicToWindows[] = "vision/test/to-windows";
const char kTopicStatus[] = "vision/test/status";
const char kTopicDetectRequest[] = "vision/v1/detect/request";
const char kTopicDetectAccepted[] = "vision/v1/detect/accepted";
const char kTopicDetectResult[] = "vision/v1/detect/result";

QString utcMsString()
{
    return QString::number(QDateTime::currentMSecsSinceEpoch());
}

QString compactJson(const QJsonObject &object)
{
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

QByteArray compactJsonBytes(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

QString topicString(const char *topic)
{
    return QString::fromLatin1(topic);
}

QString mqttStateName(QMqttClient::ClientState state)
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

QString mqttErrorName(QMqttClient::ClientError error)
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
    case QMqttClient::UnknownError:
        return QStringLiteral("UnknownError");
    }
    return QStringLiteral("UnknownError");
}

} // namespace

class SmokeClient : public QObject
{
    Q_OBJECT

public:
    SmokeClient(const QString &role, const QString &host, quint16 port, QObject *parent = nullptr)
        : QObject(parent)
        , m_role(role)
        , m_host(host)
        , m_port(port)
    {
        m_client.setHostname(m_host);
        m_client.setPort(m_port);
        const QString roleToken = isWindowsRole() ? QStringLiteral("win") : QStringLiteral("ubu");
        const QString pidToken = QString::number(QCoreApplication::applicationPid() % 10000);
        const QString timeToken = utcMsString().right(6);
        m_client.setClientId(QStringLiteral("smoke-%1-%2-%3").arg(roleToken, pidToken, timeToken));
        m_client.setProtocolVersion(QMqttClient::MQTT_3_1_1);

        m_reconnectTimer.setInterval(2000);
        m_reconnectTimer.setSingleShot(true);
        connect(&m_reconnectTimer, &QTimer::timeout, this, &SmokeClient::connectToBroker);

        m_heartbeatTimer.setInterval(1000);
        connect(&m_heartbeatTimer, &QTimer::timeout, this, &SmokeClient::publishHeartbeat);

        connect(&m_client, &QMqttClient::connected, this, &SmokeClient::handleConnected);
        connect(&m_client, &QMqttClient::disconnected, this, &SmokeClient::handleDisconnected);
        connect(&m_client, &QMqttClient::stateChanged, this, &SmokeClient::handleStateChanged);
        connect(&m_client, &QMqttClient::errorChanged, this, &SmokeClient::handleErrorChanged);
        connect(&m_client,
                &QMqttClient::messageReceived,
                this,
                &SmokeClient::handleMessageReceived);
    }

    void start()
    {
        log(QStringLiteral("Starting role=%1 host=%2 port=%3 clientId=%4")
                .arg(m_role, m_host, QString::number(m_port), m_client.clientId()));
        connectToBroker();
    }

private slots:
    void connectToBroker()
    {
        if (m_client.state() != QMqttClient::Disconnected) {
            log(QStringLiteral("Reconnect skipped, current state=%1")
                    .arg(mqttStateName(m_client.state())));
            return;
        }

        log(QStringLiteral("Connecting to MQTT broker %1:%2").arg(m_host, QString::number(m_port)));
        m_client.connectToHost();
    }

    void handleConnected()
    {
        log(QStringLiteral("Connected"));
        m_reconnectTimer.stop();

        subscribeTopic(topicString(kTopicStatus), 0);
        subscribeTopic(receiveTopic(), 1);

        if (isWindowsRole()) {
            subscribeTopic(topicString(kTopicDetectAccepted), 1);
            subscribeTopic(topicString(kTopicDetectResult), 1);
        } else {
            subscribeTopic(topicString(kTopicDetectRequest), 1);
        }

        publishStatus(QStringLiteral("online"));
        m_heartbeatTimer.start();

        if (isWindowsRole() && !m_initialRequestSent) {
            m_initialRequestSent = true;
            QTimer::singleShot(1500, this, &SmokeClient::publishDetectRequest);
        }
    }

    void handleDisconnected()
    {
        log(QStringLiteral("Disconnected"));
        m_heartbeatTimer.stop();
        if (!m_reconnectTimer.isActive()) {
            log(QStringLiteral("Reconnect scheduled in 2000 ms"));
            m_reconnectTimer.start();
        }
    }

    void handleStateChanged(QMqttClient::ClientState state)
    {
        log(QStringLiteral("State changed: %1").arg(mqttStateName(state)));
    }

    void handleErrorChanged(QMqttClient::ClientError error)
    {
        if (error != QMqttClient::NoError) {
            log(QStringLiteral("MQTT error: %1").arg(mqttErrorName(error)));
        }
    }

    void handleMessageReceived(const QByteArray &message, const QMqttTopicName &topic)
    {
        const QString topicName = topic.name();
        const QString payload = QString::fromUtf8(message);
        log(QStringLiteral("RX topic=%1 localUtcMs=%2 payload=%3")
                .arg(topicName, utcMsString(), payload));

        const QJsonDocument document = QJsonDocument::fromJson(message);
        if (!document.isObject()) {
            log(QStringLiteral("RX ignored: payload is not a JSON object"));
            return;
        }

        const QJsonObject object = document.object();
        const QString type = object.value(QStringLiteral("type")).toString();

        if (!isWindowsRole() && topicName == topicString(kTopicDetectRequest)) {
            handleDetectRequest(object);
            return;
        }

        if (isWindowsRole() && topicName == topicString(kTopicDetectAccepted)) {
            handleDetectAccepted(object);
            return;
        }

        if (isWindowsRole() && topicName == topicString(kTopicDetectResult)) {
            handleDetectResult(object);
            return;
        }

        if (type == QStringLiteral("heartbeat")) {
            log(QStringLiteral("Heartbeat from %1 seq=%2 utcMs=%3")
                    .arg(object.value(QStringLiteral("source")).toString(),
                         object.value(QStringLiteral("seq")).toString(),
                         object.value(QStringLiteral("utcMs")).toString()));
        }
    }

    void publishHeartbeat()
    {
        ++m_heartbeatSeq;
        QJsonObject object;
        object.insert(QStringLiteral("type"), QStringLiteral("heartbeat"));
        object.insert(QStringLiteral("source"), m_role);
        object.insert(QStringLiteral("seq"), QString::number(m_heartbeatSeq));
        object.insert(QStringLiteral("utcMs"), utcMsString());

        publish(topicString(kTopicStatus), object, 0, false);
        publish(publishTopic(), object, 1, false);
    }

    void publishDetectRequest()
    {
        if (!isWindowsRole()) {
            return;
        }

        ++m_requestSeq;
        const QString taskId = QStringLiteral("windows-cam01-%1-%2")
                                   .arg(m_requestSeq, 6, 10, QLatin1Char('0'))
                                   .arg(QUuid::createUuid().toString(QUuid::Id128).left(8));
        const QString frameUtcMs = utcMsString();
        const QString requestUtcMs = QString::number(frameUtcMs.toLongLong() + 7);

        QJsonObject object;
        object.insert(QStringLiteral("protocolVersion"), 1);
        object.insert(QStringLiteral("type"), QStringLiteral("detect/request"));
        object.insert(QStringLiteral("taskId"), taskId);
        object.insert(QStringLiteral("cameraId"), QStringLiteral("cam-01"));
        object.insert(QStringLiteral("frameUtcMs"), frameUtcMs);
        object.insert(QStringLiteral("requestUtcMs"), requestUtcMs);

        PendingRequest pending;
        pending.taskId = taskId;
        pending.requestUtcMs = requestUtcMs;
        pending.sentLocalUtcMs = utcMsString();
        m_pendingRequests.insert(taskId, pending);

        publish(topicString(kTopicDetectRequest), object, 1, false);
    }

private:
    struct PendingRequest {
        QString taskId;
        QString requestUtcMs;
        QString sentLocalUtcMs;
        QString acceptedUtcMs;
    };

    bool isWindowsRole() const
    {
        return m_role == QStringLiteral("windows");
    }

    QString receiveTopic() const
    {
        return isWindowsRole() ? topicString(kTopicToWindows) : topicString(kTopicToUbuntu);
    }

    QString publishTopic() const
    {
        return isWindowsRole() ? topicString(kTopicToUbuntu) : topicString(kTopicToWindows);
    }

    void subscribeTopic(const QString &topic, quint8 qos)
    {
        QMqttSubscription *subscription = m_client.subscribe(QMqttTopicFilter(topic), qos);
        if (!subscription) {
            log(QStringLiteral("Subscribe failed immediately topic=%1 qos=%2")
                    .arg(topic, QString::number(qos)));
            return;
        }

        log(QStringLiteral("Subscribe requested topic=%1 qos=%2").arg(topic, QString::number(qos)));
        connect(subscription, &QMqttSubscription::stateChanged, this, [this, topic](QMqttSubscription::SubscriptionState state) {
            log(QStringLiteral("Subscription state topic=%1 state=%2")
                    .arg(topic, QString::number(static_cast<int>(state))));
        });
    }

    void publishStatus(const QString &state)
    {
        QJsonObject object;
        object.insert(QStringLiteral("type"), QStringLiteral("status"));
        object.insert(QStringLiteral("source"), m_role);
        object.insert(QStringLiteral("state"), state);
        object.insert(QStringLiteral("utcMs"), utcMsString());
        publish(topicString(kTopicStatus), object, 1, false);
    }

    void publish(const QString &topic, const QJsonObject &object, quint8 qos, bool retain)
    {
        if (m_client.state() != QMqttClient::Connected) {
            log(QStringLiteral("Publish skipped, not connected topic=%1 payload=%2")
                    .arg(topic, compactJson(object)));
            return;
        }

        const qint32 packetId = m_client.publish(QMqttTopicName(topic), compactJsonBytes(object), qos, retain);
        if (packetId == -1) {
            log(QStringLiteral("Publish failed topic=%1 qos=%2 retain=%3 payload=%4")
                    .arg(topic, QString::number(qos), retain ? QStringLiteral("true") : QStringLiteral("false"), compactJson(object)));
            return;
        }

        log(QStringLiteral("TX packetId=%1 topic=%2 qos=%3 retain=%4 payload=%5")
                .arg(QString::number(packetId),
                     topic,
                     QString::number(qos),
                     retain ? QStringLiteral("true") : QStringLiteral("false"),
                     compactJson(object)));
    }

    void handleDetectRequest(const QJsonObject &request)
    {
        const QString taskId = request.value(QStringLiteral("taskId")).toString();
        const QString cameraId = request.value(QStringLiteral("cameraId")).toString();
        const QString frameUtcMs = request.value(QStringLiteral("frameUtcMs")).toString();
        if (taskId.isEmpty() || cameraId.isEmpty() || frameUtcMs.isEmpty()) {
            log(QStringLiteral("detect/request ignored: missing taskId/cameraId/frameUtcMs"));
            return;
        }

        QJsonObject accepted;
        accepted.insert(QStringLiteral("protocolVersion"), 1);
        accepted.insert(QStringLiteral("type"), QStringLiteral("detect/accepted"));
        accepted.insert(QStringLiteral("taskId"), taskId);
        accepted.insert(QStringLiteral("cameraId"), cameraId);
        accepted.insert(QStringLiteral("frameUtcMs"), frameUtcMs);
        accepted.insert(QStringLiteral("acceptedUtcMs"), utcMsString());
        publish(topicString(kTopicDetectAccepted), accepted, 1, false);

        QTimer::singleShot(500, this, [this, taskId, cameraId, frameUtcMs]() {
            QJsonObject result;
            result.insert(QStringLiteral("protocolVersion"), 1);
            result.insert(QStringLiteral("type"), QStringLiteral("detect/result"));
            result.insert(QStringLiteral("taskId"), taskId);
            result.insert(QStringLiteral("cameraId"), cameraId);
            result.insert(QStringLiteral("frameUtcMs"), frameUtcMs);
            result.insert(QStringLiteral("resultUtcMs"), utcMsString());
            result.insert(QStringLiteral("status"), QStringLiteral("ok"));
            result.insert(QStringLiteral("detections"), QJsonArray());
            publish(topicString(kTopicDetectResult), result, 1, false);
        });
    }

    void handleDetectAccepted(const QJsonObject &accepted)
    {
        const QString taskId = accepted.value(QStringLiteral("taskId")).toString();
        if (!m_pendingRequests.contains(taskId)) {
            log(QStringLiteral("detect/accepted ignored: unknown taskId=%1").arg(taskId));
            return;
        }

        PendingRequest pending = m_pendingRequests.value(taskId);
        pending.acceptedUtcMs = accepted.value(QStringLiteral("acceptedUtcMs")).toString();
        m_pendingRequests.insert(taskId, pending);

        const qint64 requestMs = pending.requestUtcMs.toLongLong();
        const qint64 acceptedMs = pending.acceptedUtcMs.toLongLong();
        log(QStringLiteral("detect/accepted matched taskId=%1 request->accepted=%2 ms")
                .arg(taskId, QString::number(acceptedMs - requestMs)));
    }

    void handleDetectResult(const QJsonObject &result)
    {
        const QString taskId = result.value(QStringLiteral("taskId")).toString();
        if (!m_pendingRequests.contains(taskId)) {
            log(QStringLiteral("detect/result ignored: unknown taskId=%1").arg(taskId));
            return;
        }

        const PendingRequest pending = m_pendingRequests.take(taskId);
        const qint64 requestMs = pending.requestUtcMs.toLongLong();
        const qint64 acceptedMs = pending.acceptedUtcMs.toLongLong();
        const qint64 resultMs = result.value(QStringLiteral("resultUtcMs")).toString().toLongLong();

        log(QStringLiteral("detect/result matched taskId=%1 status=%2 request->accepted=%3 ms request->result=%4 ms")
                .arg(taskId,
                     result.value(QStringLiteral("status")).toString(),
                     pending.acceptedUtcMs.isEmpty() ? QStringLiteral("n/a") : QString::number(acceptedMs - requestMs),
                     QString::number(resultMs - requestMs)));
    }

    void log(const QString &message) const
    {
        fprintf(stdout,
                "[%s] [%s] %s\n",
                qPrintable(QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)),
                qPrintable(m_role),
                qPrintable(message));
        fflush(stdout);
    }

    QString m_role;
    QString m_host;
    quint16 m_port = 1883;
    QMqttClient m_client;
    QTimer m_reconnectTimer;
    QTimer m_heartbeatTimer;
    quint64 m_heartbeatSeq = 0;
    quint64 m_requestSeq = 0;
    bool m_initialRequestSent = false;
    QHash<QString, PendingRequest> m_pendingRequests;
};

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QNetworkProxyFactory::setUseSystemConfiguration(false);
    QNetworkProxy::setApplicationProxy(QNetworkProxy::NoProxy);

    QCoreApplication::setApplicationName(QStringLiteral("mqtt_smoke_test"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Windows/Ubuntu Qt MQTT smoke test."));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption roleOption(QStringList() << QStringLiteral("role"),
                                  QStringLiteral("Client role: windows or ubuntu."),
                                  QStringLiteral("role"));
    QCommandLineOption hostOption(QStringList() << QStringLiteral("host"),
                                  QStringLiteral("MQTT broker host or IP."),
                                  QStringLiteral("host"));
    QCommandLineOption portOption(QStringList() << QStringLiteral("port"),
                                  QStringLiteral("MQTT broker port. Default: 1883."),
                                  QStringLiteral("port"),
                                  QStringLiteral("1883"));

    parser.addOption(roleOption);
    parser.addOption(hostOption);
    parser.addOption(portOption);
    parser.process(app);

    const QString role = parser.value(roleOption).toLower();
    if (role != QStringLiteral("windows") && role != QStringLiteral("ubuntu")) {
        fprintf(stderr, "Missing or invalid --role. Expected: windows or ubuntu.\n");
        parser.showHelp(2);
    }

    const QString host = parser.value(hostOption);
    if (host.isEmpty()) {
        fprintf(stderr, "Missing --host.\n");
        parser.showHelp(2);
    }

    bool portOk = false;
    const int portValue = parser.value(portOption).toInt(&portOk);
    if (!portOk || portValue <= 0 || portValue > 65535) {
        fprintf(stderr, "Invalid --port.\n");
        return 2;
    }

    SmokeClient client(role, host, static_cast<quint16>(portValue));
    QTimer::singleShot(0, &client, &SmokeClient::start);

    return app.exec();
}

#include "main.moc"
