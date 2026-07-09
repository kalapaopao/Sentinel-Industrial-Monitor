#ifndef MQTTSTATIONCLIENT_H
#define MQTTSTATIONCLIENT_H

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTimer>

struct mosquitto;
struct mosquitto_message;

class MqttStationClient : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool connected READ isConnected NOTIFY connectionStateChanged)
    Q_PROPERTY(bool ready READ isReady NOTIFY readyChanged)
    Q_PROPERTY(QString host READ host WRITE setHost NOTIFY configChanged)
    Q_PROPERTY(int port READ port WRITE setPort NOTIFY configChanged)
    Q_PROPERTY(QString stationId READ stationId WRITE setStationId NOTIFY configChanged)
    Q_PROPERTY(QString deviceId READ deviceId WRITE setDeviceId NOTIFY configChanged)
    Q_PROPERTY(QString cameraId READ cameraId WRITE setCameraId NOTIFY configChanged)

public:
    explicit MqttStationClient(QObject *parent = nullptr);
    ~MqttStationClient() override;

    bool isConnected() const;
    bool isReady() const;

    QString host() const;
    int port() const;
    QString stationId() const;
    QString deviceId() const;
    QString cameraId() const;

    void setHost(const QString &host);
    void setPort(int port);
    void setStationId(const QString &stationId);
    void setDeviceId(const QString &deviceId);
    void setCameraId(const QString &cameraId);

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void publishTestDetectRequest(const QString &checkpointId);

signals:
    void connectionStateChanged();
    void readyChanged();
    void configChanged();
    void logMessage(const QString &type, const QString &message);

private slots:
    void connectToBroker();
    void handleConnected(int result);
    void handleDisconnected(int result);
    void handleMessageReceived(const QByteArray &message, const QString &topic);
    void publishHeartbeat();

private:
    struct PendingRequest {
        QString taskId;
        QString captureUtcMs;
        QString requestUtcMs;
        QString acceptedUtcMs;
        bool acceptedReceived = false;
        bool resultReceived = false;
        bool errorReceived = false;
    };

    QString utcMsString() const;
    QString compactJson(const QJsonObject &object) const;
    QByteArray compactJsonBytes(const QJsonObject &object) const;
    QString publishTopic() const;
    QString subscribeTopic() const;

    bool initializeClient();
    void destroyClient();
    void subscribeInputTopic();
    void publishPresence(bool online, const QString &utcMs);
    void publishHello();
    void publishJson(const QString &topic, const QJsonObject &object, quint8 qos, bool retain);
    void handleReady(const QJsonObject &object);
    void handleAccepted(const QJsonObject &object);
    void handleResult(const QJsonObject &object);
    void handleError(const QJsonObject &object);
    void setReady(bool ready);
    void log(const QString &message);

    static void onConnect(struct mosquitto *client, void *userData, int result);
    static void onDisconnect(struct mosquitto *client, void *userData, int result);
    static void onMessage(struct mosquitto *client,
                          void *userData,
                          const struct mosquitto_message *message);
    static void onPublish(struct mosquitto *client, void *userData, int messageId);

    struct mosquitto *m_client = nullptr;
    QTimer m_reconnectTimer;
    QTimer m_heartbeatTimer;
    QString m_host = QStringLiteral("192.168.1.9");
    int m_port = 1883;
    QString m_stationId = QStringLiteral("station-01");
    QString m_deviceId = QStringLiteral("tl3576-01");
    QString m_cameraId = QStringLiteral("cam-01");
    QString m_clientVersion = QStringLiteral("1.0.0");
    bool m_started = false;
    bool m_connected = false;
    bool m_ready = false;
    bool m_libraryInitialized = false;
    bool m_loopRunning = false;
    quint64 m_requestSequence = 0;
    QHash<QString, PendingRequest> m_pendingRequests;
};

#endif // MQTTSTATIONCLIENT_H
