#include "GstreamerRtspWorker.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QRegularExpression>
#include <QThread>
#include <QUrl>

#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <gst/video/video.h>

#include <mutex>

namespace {

struct PipelineContext {
    GstreamerRtspWorker *worker = nullptr;
    GstElement *pipeline = nullptr;
    GstElement *depay = nullptr;
    GstElement *parse = nullptr;
    GstElement *decoder = nullptr;
    GstElement *convert = nullptr;
    GstElement *scale = nullptr;
    GstElement *capsFilter = nullptr;
    GstElement *sink = nullptr;
    bool linked = false;
    bool loggedSinkCaps = false;
    bool loggedUnsupportedFormat = false;
    int targetWidth = 640;
    int targetHeight = 360;
    bool lowLatency = true;
    int rtspLatencyMs = 100;
    int sinkMaxBuffers = 2;
    QString outputFormat = QStringLiteral("BGRx");
    QElapsedTimer decodeTimer;
};

QString gstErrorMessage(GstMessage *message)
{
    GError *error = nullptr;
    gchar *debug = nullptr;
    gst_message_parse_error(message, &error, &debug);
    QString text = QString::fromUtf8(error ? error->message : "unknown GStreamer error");
    if (debug && *debug) {
        text += QStringLiteral(" (%1)").arg(QString::fromUtf8(debug));
    }
    g_clear_error(&error);
    g_free(debug);
    return text;
}

const char *structureString(const GstStructure *structure, const char *field)
{
    const char *value = gst_structure_get_string(structure, field);
    return value ? value : "";
}

QString targetPolicyName()
{
#if defined(TL3576NANO_TARGET_TL3576)
    return QStringLiteral("TL3576/RK3576 policy: mppvideodec required");
#elif defined(TL3576NANO_TARGET_LINUX)
    return QStringLiteral("generic Linux policy: hardware decoder first, software fallback");
#else
    return QStringLiteral("GStreamer policy");
#endif
}

QString sanitizeUrl(const QString &url)
{
    QString sanitized = url;
    sanitized.replace(QRegularExpression(QStringLiteral("(password=)[^&]*")),
                      QStringLiteral("\\1******"));
    sanitized.replace(QRegularExpression(QStringLiteral("(rtsp://[^:/@]+:)[^@]*(@)")),
                      QStringLiteral("\\1******\\2"));
    return sanitized;
}

QString percentEncoded(const QString &value)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(value));
}

GstElement *makeFirstAvailableDecoder(const char *encodingName, QString *decoderName)
{
    const bool isH264 = g_ascii_strcasecmp(encodingName, "H264") == 0;
    const bool isH265 = g_ascii_strcasecmp(encodingName, "H265") == 0
        || g_ascii_strcasecmp(encodingName, "HEVC") == 0;

#if defined(TL3576NANO_TARGET_TL3576)
    Q_UNUSED(isH264)
    Q_UNUSED(isH265)
    const char *candidates[] = { "mppvideodec", nullptr };
#else
    const char *h264Candidates[] = { "mppvideodec", "v4l2h264dec", "vah264dec", "avdec_h264", nullptr };
    const char *h265Candidates[] = { "mppvideodec", "v4l2h265dec", "vah265dec", "avdec_h265", nullptr };
    const char *unsupportedCandidates[] = { nullptr };
    const char **candidates = isH264 ? h264Candidates : (isH265 ? h265Candidates : unsupportedCandidates);
#endif

    for (const char **candidate = candidates; *candidate; ++candidate) {
        GstElement *decoder = gst_element_factory_make(*candidate, *candidate);
        if (decoder) {
            if (decoderName) {
                *decoderName = QString::fromLatin1(*candidate);
            }
            return decoder;
        }
    }

    return nullptr;
}

GstFlowReturn onNewSample(GstElement *sink, gpointer userData)
{
    PipelineContext *context = static_cast<PipelineContext *>(userData);
    GstSample *sample = gst_app_sink_pull_sample(GST_APP_SINK(sink));
    if (!sample) {
        return GST_FLOW_ERROR;
    }

    GstCaps *caps = gst_sample_get_caps(sample);
    GstBuffer *buffer = gst_sample_get_buffer(sample);
    if (!caps || !buffer) {
        gst_sample_unref(sample);
        return GST_FLOW_ERROR;
    }

    GstVideoInfo info;
    gst_video_info_init(&info);
    if (!gst_video_info_from_caps(&info, caps)) {
        if (context->worker) {
            context->worker->deliverStatus(QStringLiteral("error"),
                                           QStringLiteral("Could not parse appsink video caps."));
        }
        gst_sample_unref(sample);
        return GST_FLOW_ERROR;
    }

    GstVideoFrame videoFrame;
    if (!gst_video_frame_map(&videoFrame, &info, buffer, GST_MAP_READ)) {
        if (context->worker) {
            context->worker->deliverStatus(QStringLiteral("error"),
                                           QStringLiteral("Could not map appsink video frame."));
        }
        gst_sample_unref(sample);
        return GST_FLOW_ERROR;
    }

    const GstVideoFormat gstFormat = GST_VIDEO_INFO_FORMAT(&info);
    QImage::Format imageFormat = QImage::Format_Invalid;
    switch (gstFormat) {
    case GST_VIDEO_FORMAT_BGRx:
        imageFormat = QImage::Format_RGB32;
        break;
    case GST_VIDEO_FORMAT_BGRA:
        imageFormat = QImage::Format_ARGB32;
        break;
    case GST_VIDEO_FORMAT_RGBA:
        imageFormat = QImage::Format_RGBA8888;
        break;
    default:
        if (!context->loggedUnsupportedFormat && context->worker) {
            context->loggedUnsupportedFormat = true;
            context->worker->deliverStatus(
                QStringLiteral("error"),
                QStringLiteral("Unsupported appsink video format: %1")
                    .arg(QString::fromLatin1(gst_video_format_to_string(gstFormat))));
        }
        gst_video_frame_unmap(&videoFrame);
        gst_sample_unref(sample);
        return GST_FLOW_OK;
    }

    const int width = GST_VIDEO_INFO_WIDTH(&info);
    const int height = GST_VIDEO_INFO_HEIGHT(&info);
    const int stride = GST_VIDEO_FRAME_PLANE_STRIDE(&videoFrame, 0);
    const uchar *data = static_cast<const uchar *>(GST_VIDEO_FRAME_PLANE_DATA(&videoFrame, 0));

    if (!context->loggedSinkCaps && context->worker) {
        context->loggedSinkCaps = true;
        gchar *capsText = gst_caps_to_string(caps);
        context->worker->deliverLog(
            QStringLiteral("CAMERA"),
            QStringLiteral("appsink negotiated caps: %1, stride=%2, qimage=%3.")
                .arg(QString::fromUtf8(capsText ? capsText : "unknown"))
                .arg(stride)
                .arg(imageFormat == QImage::Format_RGB32 ? QStringLiteral("RGB32")
                                                          : QStringLiteral("ARGB/RGBA")));
        g_free(capsText);
    }

    QImage frame(data, width, height, stride, imageFormat);
    QImage copy = frame.copy();
    gst_video_frame_unmap(&videoFrame);
    gst_sample_unref(sample);

    if (!copy.isNull() && context->worker) {
        const int decoded = context->worker->incrementDecodedFrames();
        if (decoded == 1) {
            context->worker->deliverStatus(QStringLiteral("online"), QStringLiteral("Live stream started."));
        }
        if (decoded == 1 || decoded % 50 == 0) {
            const qint64 elapsedMs = context->decodeTimer.isValid()
                ? qMax<qint64>(1, context->decodeTimer.elapsed())
                : 1;
            const double fps = decoded * 1000.0 / elapsedMs;
            context->worker->deliverLog(QStringLiteral("CAMERA"),
                                        QStringLiteral("GStreamer decoded frame %1, size %2x%3, avg fps %4.")
                                            .arg(decoded)
                                            .arg(copy.width())
                                            .arg(copy.height())
                                            .arg(fps, 0, 'f', 1));
        }
        context->worker->deliverFrame(copy);
    }

    return GST_FLOW_OK;
}

bool createCodecChain(PipelineContext *context, const char *encodingName)
{
    const char *depayName = nullptr;
    const char *parseName = nullptr;
    if (g_ascii_strcasecmp(encodingName, "H264") == 0) {
        depayName = "rtph264depay";
        parseName = "h264parse";
    } else if (g_ascii_strcasecmp(encodingName, "H265") == 0
               || g_ascii_strcasecmp(encodingName, "HEVC") == 0) {
        depayName = "rtph265depay";
        parseName = "h265parse";
    } else {
        context->worker->deliverStatus(QStringLiteral("error"),
                                       QStringLiteral("Unsupported RTP encoding: %1")
                                           .arg(QString::fromLatin1(encodingName)));
        return false;
    }

    QString decoderName;
    context->depay = gst_element_factory_make(depayName, "depay");
    context->parse = gst_element_factory_make(parseName, "parse");
    context->decoder = makeFirstAvailableDecoder(encodingName, &decoderName);
    context->convert = gst_element_factory_make("videoconvert", "videoconvert");
    context->scale = gst_element_factory_make("videoscale", "videoscale");
    context->capsFilter = gst_element_factory_make("capsfilter", "capsfilter");
    context->sink = gst_element_factory_make("appsink", "appsink");

    if (!context->decoder) {
#if defined(TL3576NANO_TARGET_TL3576)
        context->worker->deliverStatus(QStringLiteral("error"),
                                       QStringLiteral("TL3576 GStreamer backend requires mppvideodec. Check RK3576 MPP/GStreamer plugins in sysroot."));
#else
        context->worker->deliverStatus(QStringLiteral("error"),
                                       QStringLiteral("No available GStreamer decoder for RTP encoding: %1")
                                           .arg(QString::fromLatin1(encodingName)));
#endif
        return false;
    }

    if (!context->depay || !context->parse || !context->decoder || !context->convert
        || !context->scale || !context->capsFilter || !context->sink) {
        context->worker->deliverStatus(QStringLiteral("error"),
                                       QStringLiteral("Failed to create GStreamer elements."));
        return false;
    }

    GstCaps *outputCaps = gst_caps_new_simple("video/x-raw",
                                              "format", G_TYPE_STRING, "BGRx",
                                              "width", G_TYPE_INT, context->targetWidth,
                                              "height", G_TYPE_INT, context->targetHeight,
                                              NULL);
    g_object_set(G_OBJECT(context->capsFilter), "caps", outputCaps, nullptr);
    gst_caps_unref(outputCaps);

    g_object_set(G_OBJECT(context->sink),
                 "emit-signals", TRUE,
                 "sync", FALSE,
                 "qos", FALSE,
                 "max-buffers", qMax(1, context->sinkMaxBuffers),
                 "drop", TRUE,
                 NULL);
    g_signal_connect(context->sink, "new-sample", G_CALLBACK(onNewSample), context);

    gst_bin_add_many(GST_BIN(context->pipeline),
                     context->depay,
                     context->parse,
                     context->decoder,
                     context->convert,
                     context->scale,
                     context->capsFilter,
                     context->sink,
                     NULL);

    if (!gst_element_link_many(context->depay,
                               context->parse,
                               context->decoder,
                               context->convert,
                               context->scale,
                               context->capsFilter,
                               context->sink,
                               NULL)) {
        context->worker->deliverStatus(QStringLiteral("error"),
                                       QStringLiteral("Failed to link GStreamer codec chain."));
        return false;
    }

    gst_element_sync_state_with_parent(context->depay);
    gst_element_sync_state_with_parent(context->parse);
    gst_element_sync_state_with_parent(context->decoder);
    gst_element_sync_state_with_parent(context->convert);
    gst_element_sync_state_with_parent(context->scale);
    gst_element_sync_state_with_parent(context->capsFilter);
    gst_element_sync_state_with_parent(context->sink);

    context->worker->deliverLog(QStringLiteral("CAMERA"),
                                QStringLiteral("GStreamer pipeline: rtspsrc -> %1 -> %2 -> %3 -> videoconvert -> videoscale -> %4 %5x%6 -> appsink(latest frame).")
                                    .arg(QString::fromLatin1(depayName),
                                         QString::fromLatin1(parseName),
                                         decoderName,
                                         context->outputFormat)
                                    .arg(context->targetWidth)
                                    .arg(context->targetHeight));
    context->worker->deliverStatus(QStringLiteral("connecting"),
                                   QStringLiteral("Decoder backend: %1").arg(decoderName));
    return true;
}

void onRtspPadAdded(GstElement *source, GstPad *pad, gpointer userData)
{
    Q_UNUSED(source)
    PipelineContext *context = static_cast<PipelineContext *>(userData);
    if (context->linked) {
        return;
    }

    GstCaps *caps = gst_pad_get_current_caps(pad);
    if (!caps) {
        caps = gst_pad_query_caps(pad, nullptr);
    }
    if (!caps || gst_caps_get_size(caps) == 0) {
        if (caps) {
            gst_caps_unref(caps);
        }
        context->worker->deliverStatus(QStringLiteral("error"), QStringLiteral("Could not read RTSP pad caps."));
        return;
    }

    const GstStructure *structure = gst_caps_get_structure(caps, 0);
    const char *media = structureString(structure, "media");
    const char *encodingName = structureString(structure, "encoding-name");
    if (g_ascii_strcasecmp(media, "video") != 0) {
        gst_caps_unref(caps);
        return;
    }

    gchar *capsText = gst_caps_to_string(caps);
    context->worker->deliverLog(QStringLiteral("CAMERA"),
                                QStringLiteral("RTSP video pad caps: %1.")
                                    .arg(QString::fromUtf8(capsText ? capsText : "unknown")));
    g_free(capsText);

    if (!createCodecChain(context, encodingName)) {
        gst_caps_unref(caps);
        return;
    }

    GstPad *sinkPad = gst_element_get_static_pad(context->depay, "sink");
    const GstPadLinkReturn linkResult = gst_pad_link(pad, sinkPad);
    gst_object_unref(sinkPad);
    gst_caps_unref(caps);

    if (linkResult != GST_PAD_LINK_OK) {
        context->worker->deliverStatus(QStringLiteral("error"),
                                       QStringLiteral("Failed to link RTSP source pad: %1").arg(linkResult));
        return;
    }

    context->linked = true;
}

} // namespace

GstreamerRtspWorker::GstreamerRtspWorker(int slotIndex, const Config &config, QObject *parent)
    : QObject(parent)
    , m_slotIndex(slotIndex)
    , m_config(config)
{
}

void GstreamerRtspWorker::process()
{
    static std::once_flag gstInitFlag;
    std::call_once(gstInitFlag, []() {
        int argc = 0;
        char **argv = nullptr;
        gst_init(&argc, &argv);
    });

    const QString url = buildRtspUrl();
    deliverLog(QStringLiteral("CAMERA"),
               QStringLiteral("Slot %1 opening %2 via GStreamer/%3, access=%4, streamMode=%5, stream=%6, target=%7x%8.")
                   .arg(m_slotIndex + 1)
                   .arg(sanitizeUrl(url),
                        m_config.tcpTransport ? QStringLiteral("TCP") : QStringLiteral("UDP"),
                        m_config.accessMode,
                        m_config.streamMode)
                   .arg(m_config.mainStream ? 0 : 1)
                   .arg(m_config.targetWidth)
                   .arg(m_config.targetHeight));
    deliverLog(QStringLiteral("CAMERA"),
               QStringLiteral("GStreamer target policy: %1.").arg(targetPolicyName()));

    GstElement *pipeline = gst_pipeline_new("qt-gst-rtsp-pipeline");
    GstElement *source = gst_element_factory_make("rtspsrc", "rtspsrc");
    if (!pipeline || !source) {
        deliverStatus(QStringLiteral("error"), QStringLiteral("Failed to create GStreamer pipeline or rtspsrc."));
        if (pipeline) {
            gst_object_unref(pipeline);
        }
        emit finished(m_slotIndex);
        return;
    }

    PipelineContext context;
    context.worker = this;
    context.pipeline = pipeline;
    context.targetWidth = m_config.targetWidth;
    context.targetHeight = m_config.targetHeight;
    context.lowLatency = m_config.lowLatency;
    context.rtspLatencyMs = qMax(30, m_config.rtspLatencyMs);
    context.sinkMaxBuffers = qMax(1, m_config.sinkMaxBuffers);
    context.decodeTimer.start();
    deliverLog(QStringLiteral("CAMERA"),
               QStringLiteral("GStreamer TCP tuning: latency=%1 ms, appsink max-buffers=%2, drop-old-frames=true, qos=false.")
                   .arg(context.rtspLatencyMs)
                   .arg(context.sinkMaxBuffers));

    const guint protocols = m_config.tcpTransport ? 4u : 1u;
    const QByteArray urlBytes = url.toUtf8();
    const QByteArray userBytes = m_config.username.toUtf8();
    const QByteArray passwordBytes = m_config.password.toUtf8();
    g_object_set(G_OBJECT(source),
                 "location", urlBytes.constData(),
                 "protocols", protocols,
                 "latency", context.rtspLatencyMs,
                 "drop-on-latency", TRUE,
                 NULL);
    if (!m_config.username.trimmed().isEmpty()) {
        g_object_set(G_OBJECT(source),
                     "user-id", userBytes.constData(),
                     "user-pw", passwordBytes.constData(),
                     NULL);
        deliverLog(QStringLiteral("CAMERA"),
                   QStringLiteral("rtspsrc auth configured with user '%1' and redacted password.")
                       .arg(m_config.username));
    }

    gst_bin_add(GST_BIN(pipeline), source);
    g_signal_connect(source, "pad-added", G_CALLBACK(onRtspPadAdded), &context);

    GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(pipeline));
    GstStateChangeReturn stateResult = gst_element_set_state(pipeline, GST_STATE_PLAYING);
    if (stateResult == GST_STATE_CHANGE_FAILURE) {
        deliverStatus(QStringLiteral("error"), QStringLiteral("Failed to set GStreamer pipeline to PLAYING."));
        gst_object_unref(bus);
        gst_element_set_state(pipeline, GST_STATE_NULL);
        gst_object_unref(pipeline);
        emit finished(m_slotIndex);
        return;
    }

    while (!stopRequested()) {
        GstMessage *message = gst_bus_timed_pop_filtered(
            bus,
            100 * GST_MSECOND,
            static_cast<GstMessageType>(GST_MESSAGE_ERROR | GST_MESSAGE_EOS | GST_MESSAGE_STATE_CHANGED));

        if (!message) {
            continue;
        }

        switch (GST_MESSAGE_TYPE(message)) {
        case GST_MESSAGE_ERROR:
            deliverStatus(QStringLiteral("error"), gstErrorMessage(message));
            gst_message_unref(message);
            goto done;
        case GST_MESSAGE_EOS:
            deliverStatus(QStringLiteral("error"), QStringLiteral("End of RTSP stream."));
            gst_message_unref(message);
            goto done;
        case GST_MESSAGE_STATE_CHANGED:
            if (GST_MESSAGE_SRC(message) == GST_OBJECT(pipeline)) {
                GstState oldState;
                GstState newState;
                GstState pendingState;
                gst_message_parse_state_changed(message, &oldState, &newState, &pendingState);
                Q_UNUSED(pendingState)
                qInfo() << "GStreamer pipeline state"
                        << gst_element_state_get_name(oldState)
                        << "->"
                        << gst_element_state_get_name(newState);
            }
            break;
        default:
            break;
        }

        gst_message_unref(message);
    }

done:
    deliverLog(QStringLiteral("CAMERA"),
               QStringLiteral("Slot %1 stopped after %2 decoded frames.")
                   .arg(m_slotIndex + 1)
                   .arg(m_decodedFrames.load()));
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(bus);
    gst_object_unref(pipeline);
    emit finished(m_slotIndex);
}

void GstreamerRtspWorker::stop()
{
    m_stopRequested.store(true);
}

void GstreamerRtspWorker::deliverFrame(const QImage &image)
{
    emit frameReady(m_slotIndex, image);
}

void GstreamerRtspWorker::deliverStatus(const QString &status, const QString &detail)
{
    emit statusChanged(m_slotIndex, status, detail);
}

void GstreamerRtspWorker::deliverLog(const QString &type, const QString &message)
{
    emit logMessage(type, message);
}

int GstreamerRtspWorker::incrementDecodedFrames()
{
    return ++m_decodedFrames;
}

bool GstreamerRtspWorker::stopRequested() const
{
    return m_stopRequested.load();
}

QString GstreamerRtspWorker::buildRtspUrl() const
{
    if (!m_config.customUrl.trimmed().isEmpty()) {
        return m_config.customUrl.trimmed();
    }

    const int streamId = m_config.mainStream ? 0 : 1;
    QString userInfo;
    if (!m_config.username.isEmpty()) {
        userInfo = QStringLiteral("%1:%2@")
                       .arg(percentEncoded(m_config.username),
                            percentEncoded(m_config.password));
    }

    return QStringLiteral("rtsp://%1%2:%3/user=%4&password=%5&channel=%6&stream=%7.sdp?")
        .arg(userInfo)
        .arg(m_config.ip)
        .arg(m_config.rtspPort)
        .arg(m_config.username)
        .arg(m_config.password)
        .arg(m_config.channel)
        .arg(streamId);
}
