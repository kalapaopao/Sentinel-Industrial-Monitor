QT += core gui qml quick network widgets

CONFIG += c++17

TARGET = TL3576NanoQmlMonitor
TEMPLATE = app

DEFINES += QT_DEPRECATED_WARNINGS

win32 {
    DEFINES += TL3576NANO_TARGET_WINDOWS
}

unix:!tl3576 {
    DEFINES += TL3576NANO_TARGET_LINUX
    message("Target platform: generic Linux. GStreamer backend may use hardware decoders if available, then software fallback.")
}

tl3576 {
    DEFINES += TL3576NANO_TARGET_TL3576
    DEFINES += TL3576NANO_ENABLE_MOSQUITTO
    CONFIG += link_pkgconfig
    packagesExist(libmosquitto) {
        PKGCONFIG += libmosquitto
        message("Using TL3576 sysroot libmosquitto MQTT backend.")
    } else {
        error("libmosquitto development package was not found. Check PKG_CONFIG_SYSROOT_DIR and PKG_CONFIG_PATH for the TL3576 sysroot.")
    }
    message("Target platform: TL3576/RK3576. GStreamer backend requires Rockchip MPP decoder.")
    SOURCES += src/mqtt/MqttStationClient.cpp
} else {
    message("MQTT transport disabled for this desktop build. Using QObject/QML stub.")
    SOURCES += src/mqtt/MqttStationClient_stub.cpp
}

SOURCES += \
    main.cpp \
    src/camera/CameraController.cpp \
    src/camera/CameraImageProvider.cpp \
    src/camera/OnvifRtspResolver.cpp

HEADERS += \
    src/camera/CameraController.h \
    src/camera/CameraStreamWorker.h \
    src/camera/CameraImageProvider.h \
    src/camera/OnvifRtspResolver.h \
    src/mqtt/MqttStationClient.h

win32 {
    DEFINES += TL3576NANO_ENABLE_FFMPEG
    HEADERS += src/camera/FfmpegRtspWorker.h
    INCLUDEPATH += "D:/shared folders/CamStream/third_party/ffmpeg_extract/ffmpeg-master-latest-win64-gpl-shared/include"
    LIBS += -L"D:/shared folders/CamStream/third_party/ffmpeg_extract/ffmpeg-master-latest-win64-gpl-shared/lib" \
        -lavformat \
        -lavcodec \
        -lavutil \
        -lswscale \
        -lws2_32 \
        -lsecur32 \
        -lbcrypt \
        -lole32 \
        -luuid

    SOURCES += src/camera/FfmpegRtspWorker_win.cpp

    FFMPEG_DLL_DIR = "D:/shared folders/CamStream/build-msvc"
    CONFIG(debug, debug|release): DEPLOY_DIR = $$OUT_PWD/debug
    CONFIG(release, debug|release): DEPLOY_DIR = $$OUT_PWD/release
    FFMPEG_DLLS = avcodec-63.dll avformat-63.dll avutil-61.dll swscale-10.dll swresample-7.dll
    for(dll, FFMPEG_DLLS) {
        QMAKE_POST_LINK += $$QMAKE_COPY \"$$shell_path($$FFMPEG_DLL_DIR/$$dll)\" \"$$shell_path($$DEPLOY_DIR)\" $$escape_expand(\\n\\t)
    }
} else:unix {
    CONFIG += link_pkgconfig
    packagesExist(gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0) {
        message("Using GStreamer RTSP backend.")
        DEFINES += TL3576NANO_ENABLE_GSTREAMER
        PKGCONFIG += gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0
        HEADERS += src/camera/GstreamerRtspWorker.h
        SOURCES += src/camera/GstreamerRtspWorker.cpp
    } else {
        tl3576 {
            error("GStreamer development packages are required for TL3576 builds: gstreamer-1.0, gstreamer-app-1.0 and gstreamer-video-1.0. Check the sysroot pkg-config paths.")
        }
        !tl3576 {
            warning("GStreamer development packages were not found. Camera backend will be disabled.")
            HEADERS += src/camera/FfmpegRtspWorker.h
            SOURCES += src/camera/FfmpegRtspWorker_stub.cpp
        }
    }
} else {
    HEADERS += src/camera/FfmpegRtspWorker.h
    SOURCES += src/camera/FfmpegRtspWorker_stub.cpp
}

RESOURCES += \
    qml.qrc

# Build on TL3576 SDK:
# source /home/tronlong/RK3576/rk3576_linux6.1_release/ubuntu/environment
# /home/tronlong/RK3576/rk3576_linux6.1_release/ubuntu/sysroots/x86_64-linux/bin/qmake CONFIG+=tl3576
# make
