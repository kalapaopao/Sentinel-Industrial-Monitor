#include "GstreamerRtspWorker.h"

#include <QDebug>
#include <QThread>

#include <gst/app/gstappsink.h>
#include <gst/gst.h>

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
    int targetWidth = 640;
    int targetHeight = 360;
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
    GstMapInfo map;
    if (!caps || !buffer || !gst_buffer_map(buffer, &map, GST_MAP_READ)) {
        gst_sample_unref(sample);
        return GST_FLOW_ERROR;
    }

    int width = context->targetWidth;
    int height = context->targetHeight;
    const GstStructure *structure = gst_caps_get_structure(caps, 0);
    if (structure) {
        gst_structure_get_int(structure, "width", &width);
        gst_structure_get_int(structure, "height", &height);
    }

    QImage frame(static_cast<const uchar *>(map.data),
                 width,
                 height,
                 width * 4,
                 QImage::Format_ARGB32);
    QImage copy = frame.copy();
    gst_buffer_unmap(buffer, &map);
    gst_sample_unref(sample);

    if (!copy.isNull() && context->worker) {
        const int decoded = context->worker->incrementDecodedFrames();
        if (decoded == 1) {
            context->worker->deliverStatus(QStringLiteral("online"), QStringLiteral("Live stream started."));
        }
        if (decoded == 1 || decoded % 50 == 0) {
            context->worker->deliverLog(QStringLiteral("CAMERA"),
                                        QStringLiteral("GStreamer decoded frame %1, size %2x%3.")
                                            .arg(decoded)
                                            .arg(copy.width())
                                            .arg(copy.height()));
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
                                              "format", G_TYPE_STRING, "BGRA",
                                              "width", G_TYPE_INT, context->targetWidth,
                                              "height", G_TYPE_INT, context->targetHeight,
                                              NULL);
    g_object_set(G_OBJECT(context->capsFilter), "caps", outputCaps, nullptr);
    gst_caps_unref(outputCaps);

    g_object_set(G_OBJECT(context->sink),
                 "emit-signals", TRUE,
                 "sync", FALSE,
                 "max-buffers", 2,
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
                                QStringLiteral("GStreamer pipeline: rtspsrc -> %1 -> %2 -> %3 -> appsink.")
                                    .arg(QString::fromLatin1(depayName),
                                         QString::fromLatin1(parseName),
                                         decoderName));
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
               QStringLiteral("Slot %1 opening %2 via GStreamer/%3.")
                   .arg(m_slotIndex + 1)
                   .arg(url, m_config.tcpTransport ? QStringLiteral("TCP") : QStringLiteral("UDP")));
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

    const guint protocols = m_config.tcpTransport ? 4u : 1u;
    g_object_set(G_OBJECT(source),
                 "location", url.toUtf8().constData(),
                 "protocols", protocols,
                 "latency", 80,
                 "drop-on-latency", TRUE,
                 NULL);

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
    return QStringLiteral("rtsp://%1:%2/user=%3&password=%4&channel=%5&stream=%6.sdp?")
        .arg(m_config.ip)
        .arg(m_config.rtspPort)
        .arg(m_config.username)
        .arg(m_config.password)
        .arg(m_config.channel)
        .arg(streamId);
}
