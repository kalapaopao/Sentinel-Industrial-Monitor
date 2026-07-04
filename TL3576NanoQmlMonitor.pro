QT += core gui qml quick network

CONFIG += c++17

TARGET = TL3576NanoQmlMonitor
TEMPLATE = app

DEFINES += QT_DEPRECATED_WARNINGS

SOURCES += \
    main.cpp \
    src/camera/CameraController.cpp \
    src/camera/CameraImageProvider.cpp

HEADERS += \
    src/camera/CameraController.h \
    src/camera/CameraStreamWorker.h \
    src/camera/CameraImageProvider.h \
    src/camera/FfmpegRtspWorker.h

win32 {
    DEFINES += TL3576NANO_ENABLE_FFMPEG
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
    packagesExist(gstreamer-1.0 gstreamer-app-1.0) {
        message("Using GStreamer RTSP backend.")
        DEFINES += TL3576NANO_ENABLE_GSTREAMER
        PKGCONFIG += gstreamer-1.0 gstreamer-app-1.0
        HEADERS += src/camera/GstreamerRtspWorker.h
        SOURCES += src/camera/GstreamerRtspWorker.cpp
    } else {
        warning("GStreamer development packages were not found. Camera backend will be disabled.")
        SOURCES += src/camera/FfmpegRtspWorker_stub.cpp
    }
} else {
    SOURCES += src/camera/FfmpegRtspWorker_stub.cpp
}

RESOURCES += \
    qml.qrc

# Build on TL3576 SDK:
# source /home/tronlong/RK3576/rk3576_linux6.1_release/ubuntu/environment
# /home/tronlong/RK3576/rk3576_linux6.1_release/ubuntu/sysroots/x86_64-linux/bin/qmake
# make
