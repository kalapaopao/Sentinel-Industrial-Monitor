#include "MqttStationClient.h"

#include <QDebug>

MqttStationClient::MqttStationClient(QObject *parent)
    : QObject(parent)
{
}

MqttStationClient::~MqttStationClient()
{
    stop();
}

bool MqttStationClient::isConnected() const
{
    return false;
}

bool MqttStationClient::isReady() const
{
    return false;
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
        return;
    }
    m_started = true;
    log(QStringLiteral("MQTT transport is disabled in this desktop preview build."));
}

void MqttStationClient::stop()
{
    m_started = false;
    m_connected = false;
    setReady(false);
}

void MqttStationClient::publishTestDetectRequest(const QString &checkpointId)
{
    log(QStringLiteral("MQTT test skipped because desktop preview transport is disabled. message=%1")
            .arg(checkpointId));
}

void MqttStationClient::connectToBroker()
{
}

void MqttStationClient::handleConnected(int result)
{
    Q_UNUSED(result)
}

void MqttStationClient::handleDisconnected(int result)
{
    Q_UNUSED(result)
}

void MqttStationClient::handleMessageReceived(const QByteArray &message, const QString &topic)
{
    Q_UNUSED(message)
    Q_UNUSED(topic)
}

void MqttStationClient::publishHeartbeat()
{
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
