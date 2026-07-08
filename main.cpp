#include <QApplication>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

#include "src/camera/CameraController.h"
#include "src/camera/CameraImageProvider.h"
#include "src/mqtt/MqttStationClient.h"

static QFile *gLogFile = nullptr;

static void messageHandler(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    if (!gLogFile || !gLogFile->isOpen()) {
        return;
    }

    const char *level = "Info";
    switch (type) {
    case QtDebugMsg:
        level = "Debug";
        break;
    case QtInfoMsg:
        level = "Info";
        break;
    case QtWarningMsg:
        level = "Warning";
        break;
    case QtCriticalMsg:
        level = "Critical";
        break;
    case QtFatalMsg:
        level = "Fatal";
        break;
    }

    QTextStream stream(gLogFile);
    stream << QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz"))
           << " [" << level << "] " << message;
    if (context.file) {
        stream << " (" << context.file << ":" << context.line << ")";
    }
    stream << Qt::endl;
    stream.flush();

    if (type == QtFatalMsg) {
        abort();
    }
}

int main(int argc, char *argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif

    QApplication app(argc, argv);
    QFile logFile(QFileInfo(app.applicationFilePath()).absolutePath() + QStringLiteral("/runtime.log"));
    if (logFile.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        gLogFile = &logFile;
        qInstallMessageHandler(messageHandler);
        qInfo() << "Application starting";
        qInfo() << "Qt version:" << qVersion();
        qInfo() << "Application path:" << app.applicationFilePath();
        qInfo() << "Library paths:" << QCoreApplication::libraryPaths();
    }

    app.setApplicationName(QStringLiteral("TL3576 Nano Monitor"));
    app.setOrganizationName(QStringLiteral("TL3576"));

    QQmlApplicationEngine engine;
    CameraController cameraController;
    MqttStationClient mqttStationClient;
    engine.rootContext()->setContextProperty(QStringLiteral("cameraController"), &cameraController);
    engine.rootContext()->setContextProperty(QStringLiteral("mqttStationClient"), &mqttStationClient);
    engine.addImageProvider(QStringLiteral("camera"), new CameraImageProvider(&cameraController));

    const QUrl url(QStringLiteral("qrc:/qml/Main.qml"));
#if QT_VERSION >= QT_VERSION_CHECK(6, 4, 0)
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
#endif
    engine.load(url);
    if (engine.rootObjects().isEmpty()) {
        qCritical() << "Failed to load QML root:" << url;
        return -1;
    }

    QTimer::singleShot(0, &mqttStationClient, &MqttStationClient::start);

    if (app.arguments().contains(QStringLiteral("--probe-camera"))) {
        qInfo() << "Probe camera mode enabled.";
        QTimer::singleShot(0, &app, [&cameraController]() {
            cameraController.openSlot(0, cameraController.defaultConfig());
        });
        QTimer::singleShot(9000, &app, [&app, &cameraController]() {
            cameraController.closeSlot(0);
            app.quit();
        });
    }

    return app.exec();
}
