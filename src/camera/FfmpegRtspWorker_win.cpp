#include "FfmpegRtspWorker.h"

#include <QDebug>
#include <QDateTime>
#include <QImage>
#include <QThread>

#include <cmath>
#include <mutex>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/error.h>
#include <libavutil/hwcontext.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
}

namespace {

QString avError(int code)
{
    char buffer[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(code, buffer, sizeof(buffer));
    return QString::fromLocal8Bit(buffer);
}

void setInputOptions(AVDictionary **options, const FfmpegRtspWorker::Config &config)
{
    av_dict_set(options, "rtsp_transport", config.tcpTransport ? "tcp" : "udp", 0);
    av_dict_set(options, "stimeout", "5000000", 0);
    av_dict_set(options, "rw_timeout", "5000000", 0);
    if (config.lowLatency) {
        av_dict_set(options, "fflags", "nobuffer", 0);
        av_dict_set(options, "flags", "low_delay", 0);
        av_dict_set(options, "max_delay", "100000", 0);
        av_dict_set(options, "reorder_queue_size", "2", 0);
        av_dict_set(options, "probesize", "32768", 0);
        av_dict_set(options, "analyzeduration", "100000", 0);
    } else {
        av_dict_set(options, "max_delay", "500000", 0);
        av_dict_set(options, "reorder_queue_size", "16", 0);
        av_dict_set(options, "probesize", "1048576", 0);
        av_dict_set(options, "analyzeduration", "1000000", 0);
    }
}

enum AVPixelFormat chooseHardwareFormat(AVCodecContext *ctx, const enum AVPixelFormat *pixFmts)
{
    const int wanted = ctx->opaque ? *static_cast<int *>(ctx->opaque) : -1;
    for (const enum AVPixelFormat *p = pixFmts; *p != AV_PIX_FMT_NONE; ++p) {
        if (static_cast<int>(*p) == wanted) {
            return *p;
        }
    }
    return pixFmts[0];
}

bool findHardwareConfig(const AVCodec *codec, AVHWDeviceType deviceType, AVPixelFormat *pixelFormat)
{
    for (int i = 0;; ++i) {
        const AVCodecHWConfig *config = avcodec_get_hw_config(codec, i);
        if (!config) {
            return false;
        }

        if ((config->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX) &&
            config->device_type == deviceType) {
            *pixelFormat = config->pix_fmt;
            return true;
        }
    }
}

struct DecoderOpenResult {
    AVCodecContext *context = nullptr;
    QString backendName;
    int hwPixelFormatValue = -1;
};

DecoderOpenResult openDecoder(AVStream *stream, FfmpegRtspWorker *worker, int *hwPixelFormatStorage)
{
    DecoderOpenResult result;
    const AVCodec *codec = avcodec_find_decoder(stream->codecpar->codec_id);
    if (!codec) {
        return result;
    }

    struct Candidate {
        const char *name;
        AVHWDeviceType type;
    };

    const Candidate candidates[] = {
        { "d3d11va", AV_HWDEVICE_TYPE_D3D11VA },
        { "dxva2", AV_HWDEVICE_TYPE_DXVA2 },
        { "software", AV_HWDEVICE_TYPE_NONE },
    };

    for (const Candidate &candidate : candidates) {
        AVCodecContext *codecCtx = avcodec_alloc_context3(codec);
        if (!codecCtx) {
            continue;
        }

        int ret = avcodec_parameters_to_context(codecCtx, stream->codecpar);
        if (ret < 0) {
            avcodec_free_context(&codecCtx);
            continue;
        }

        codecCtx->thread_count = 2;

        AVBufferRef *hwDevice = nullptr;
        AVPixelFormat hwPixelFormat = AV_PIX_FMT_NONE;
        if (candidate.type != AV_HWDEVICE_TYPE_NONE) {
            if (!findHardwareConfig(codec, candidate.type, &hwPixelFormat)) {
                avcodec_free_context(&codecCtx);
                continue;
            }

            ret = av_hwdevice_ctx_create(&hwDevice, candidate.type, nullptr, nullptr, 0);
            if (ret < 0) {
                avcodec_free_context(&codecCtx);
                continue;
            }

            *hwPixelFormatStorage = static_cast<int>(hwPixelFormat);
            codecCtx->opaque = hwPixelFormatStorage;
            codecCtx->get_format = chooseHardwareFormat;
            codecCtx->hw_device_ctx = av_buffer_ref(hwDevice);
            av_buffer_unref(&hwDevice);
        } else {
            *hwPixelFormatStorage = -1;
        }

        ret = avcodec_open2(codecCtx, codec, nullptr);
        if (ret == 0) {
            result.context = codecCtx;
            result.backendName = QString::fromLatin1(candidate.name);
            result.hwPixelFormatValue = *hwPixelFormatStorage;
            Q_UNUSED(worker);
            return result;
        }

        avcodec_free_context(&codecCtx);
    }

    return result;
}

QImage convertFrameToImage(AVFrame *sourceFrame, int targetWidth, int targetHeight)
{
    if (!sourceFrame || sourceFrame->width <= 0 || sourceFrame->height <= 0) {
        return QImage();
    }

    const double sourceAspect = static_cast<double>(sourceFrame->width) / sourceFrame->height;
    const double targetAspect = static_cast<double>(targetWidth) / targetHeight;

    int scaledWidth = targetWidth;
    int scaledHeight = targetHeight;
    if (sourceAspect > targetAspect) {
        scaledHeight = targetHeight;
        scaledWidth = qMax(targetWidth, static_cast<int>(std::ceil(targetHeight * sourceAspect)));
    } else {
        scaledWidth = targetWidth;
        scaledHeight = qMax(targetHeight, static_cast<int>(std::ceil(targetWidth / sourceAspect)));
    }

    AVFrame *bgraFrame = av_frame_alloc();
    if (!bgraFrame) {
        return QImage();
    }
    bgraFrame->format = AV_PIX_FMT_BGRA;
    bgraFrame->width = scaledWidth;
    bgraFrame->height = scaledHeight;
    if (av_frame_get_buffer(bgraFrame, 32) < 0) {
        av_frame_free(&bgraFrame);
        return QImage();
    }

    SwsContext *sws = sws_getContext(sourceFrame->width,
                                     sourceFrame->height,
                                     static_cast<AVPixelFormat>(sourceFrame->format),
                                     scaledWidth,
                                     scaledHeight,
                                     AV_PIX_FMT_BGRA,
                                     SWS_BILINEAR,
                                     nullptr,
                                     nullptr,
                                     nullptr);
    if (!sws) {
        av_frame_free(&bgraFrame);
        return QImage();
    }

    const int scaled = sws_scale(sws,
                                 sourceFrame->data,
                                 sourceFrame->linesize,
                                 0,
                                 sourceFrame->height,
                                 bgraFrame->data,
                                 bgraFrame->linesize);
    sws_freeContext(sws);
    if (scaled <= 0) {
        av_frame_free(&bgraFrame);
        return QImage();
    }

    QImage fullImage(bgraFrame->data[0],
                     scaledWidth,
                     scaledHeight,
                     bgraFrame->linesize[0],
                     QImage::Format_ARGB32);
    const int cropX = qMax(0, (scaledWidth - targetWidth) / 2);
    const int cropY = qMax(0, (scaledHeight - targetHeight) / 2);
    QImage result = fullImage.copy(cropX, cropY, targetWidth, targetHeight);
    av_frame_free(&bgraFrame);
    return result;
}

} // namespace

FfmpegRtspWorker::FfmpegRtspWorker(int slotIndex, const Config &config, QObject *parent)
    : QObject(parent)
    , m_slotIndex(slotIndex)
    , m_config(config)
{
}

void FfmpegRtspWorker::process()
{
    qInfo() << "FfmpegRtspWorker::process entered, slot =" << m_slotIndex;
    static std::once_flag networkInitFlag;
    std::call_once(networkInitFlag, []() {
        avformat_network_init();
        av_log_set_level(AV_LOG_ERROR);
    });

    const QString url = buildRtspUrl();
    qInfo() << "FfmpegRtspWorker opening RTSP url =" << url;
    emit logMessage(QStringLiteral("CAMERA"),
                    QStringLiteral("Slot %1 opening %2")
                        .arg(m_slotIndex + 1)
                        .arg(url));

    AVFormatContext *formatCtx = avformat_alloc_context();
    if (!formatCtx) {
        emit statusChanged(m_slotIndex, QStringLiteral("error"), QStringLiteral("Failed to allocate AVFormatContext."));
        emit finished(m_slotIndex);
        return;
    }
    formatCtx->flags |= AVFMT_FLAG_NOBUFFER;

    AVDictionary *options = nullptr;
    setInputOptions(&options, m_config);
    int ret = avformat_open_input(&formatCtx, url.toUtf8().constData(), nullptr, &options);
    av_dict_free(&options);
    if (ret < 0) {
        qWarning() << "FfmpegRtspWorker avformat_open_input failed" << avError(ret);
        emit statusChanged(m_slotIndex, QStringLiteral("error"), QStringLiteral("Open input failed: %1").arg(avError(ret)));
        avformat_close_input(&formatCtx);
        emit finished(m_slotIndex);
        return;
    }

    ret = avformat_find_stream_info(formatCtx, nullptr);
    if (ret < 0) {
        qWarning() << "FfmpegRtspWorker avformat_find_stream_info failed" << avError(ret);
        emit statusChanged(m_slotIndex, QStringLiteral("error"), QStringLiteral("Find stream info failed: %1").arg(avError(ret)));
        avformat_close_input(&formatCtx);
        emit finished(m_slotIndex);
        return;
    }

    const int videoStream = av_find_best_stream(formatCtx, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (videoStream < 0) {
        qWarning() << "FfmpegRtspWorker no video stream found";
        emit statusChanged(m_slotIndex, QStringLiteral("error"), QStringLiteral("No video stream found."));
        avformat_close_input(&formatCtx);
        emit finished(m_slotIndex);
        return;
    }

    DecoderOpenResult decoder = openDecoder(formatCtx->streams[videoStream], this, &m_hwPixelFormatValue);
    if (!decoder.context) {
        qWarning() << "FfmpegRtspWorker failed to open decoder";
        emit statusChanged(m_slotIndex, QStringLiteral("error"), QStringLiteral("Failed to open FFmpeg decoder."));
        avformat_close_input(&formatCtx);
        emit finished(m_slotIndex);
        return;
    }

    emit statusChanged(m_slotIndex,
                       QStringLiteral("connecting"),
                       QStringLiteral("Decoder backend: %1").arg(decoder.backendName));
    qInfo() << "FfmpegRtspWorker decoder backend =" << decoder.backendName
            << "source =" << QSize(decoder.context->width, decoder.context->height)
            << "target =" << QSize(m_config.targetWidth, m_config.targetHeight);
    emit logMessage(QStringLiteral("CAMERA"),
                    QStringLiteral("Slot %1 decoder backend: %2")
                        .arg(m_slotIndex + 1)
                        .arg(decoder.backendName));

    AVPacket *packet = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();
    AVFrame *softwareFrame = av_frame_alloc();
    if (!packet || !frame || !softwareFrame) {
        emit statusChanged(m_slotIndex, QStringLiteral("error"), QStringLiteral("Failed to allocate FFmpeg packet/frame."));
        av_packet_free(&packet);
        av_frame_free(&frame);
        av_frame_free(&softwareFrame);
        avcodec_free_context(&decoder.context);
        avformat_close_input(&formatCtx);
        emit finished(m_slotIndex);
        return;
    }

    int decodedFrames = 0;
    while (!stopRequested()) {
        ret = av_read_frame(formatCtx, packet);
        if (ret == AVERROR(EAGAIN)) {
            QThread::msleep(2);
            continue;
        }
        if (ret < 0) {
            if (!stopRequested()) {
                emit statusChanged(m_slotIndex, QStringLiteral("error"), QStringLiteral("Read frame failed: %1").arg(avError(ret)));
            }
            break;
        }

        if (packet->stream_index == videoStream) {
            ret = avcodec_send_packet(decoder.context, packet);
            if (ret >= 0) {
                while (!stopRequested()) {
                    ret = avcodec_receive_frame(decoder.context, frame);
                    if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
                        break;
                    }
                    if (ret < 0) {
                        emit statusChanged(m_slotIndex, QStringLiteral("error"), QStringLiteral("Decode frame failed: %1").arg(avError(ret)));
                        break;
                    }

                    AVFrame *displayFrame = frame;
                    if (decoder.hwPixelFormatValue >= 0 && frame->format == decoder.hwPixelFormatValue) {
                        av_frame_unref(softwareFrame);
                        ret = av_hwframe_transfer_data(softwareFrame, frame, 0);
                        if (ret < 0) {
                            emit statusChanged(m_slotIndex, QStringLiteral("error"), QStringLiteral("Hardware frame transfer failed: %1").arg(avError(ret)));
                            av_frame_unref(frame);
                            continue;
                        }
                        displayFrame = softwareFrame;
                    }

                    QImage image = convertFrameToImage(displayFrame, m_config.targetWidth, m_config.targetHeight);
                    if (!image.isNull()) {
                        ++decodedFrames;
                        if (decodedFrames == 1 || decodedFrames % 50 == 0) {
                            qInfo() << "FfmpegRtspWorker decoded frame"
                                    << decodedFrames
                                    << "slot =" << m_slotIndex
                                    << "image size =" << image.size();
                        }
                        emit frameReady(m_slotIndex, image);
                        if (decodedFrames == 1) {
                            emit statusChanged(m_slotIndex, QStringLiteral("online"), QStringLiteral("Live stream started."));
                        }
                    }

                    av_frame_unref(frame);
                    av_frame_unref(softwareFrame);
                }
            }
        }
        av_packet_unref(packet);
    }

    emit logMessage(QStringLiteral("CAMERA"),
                    QStringLiteral("Slot %1 stopped after %2 decoded frames.")
                        .arg(m_slotIndex + 1)
                        .arg(decodedFrames));

    av_packet_free(&packet);
    av_frame_free(&frame);
    av_frame_free(&softwareFrame);
    avcodec_free_context(&decoder.context);
    avformat_close_input(&formatCtx);
    emit finished(m_slotIndex);
}

void FfmpegRtspWorker::stop()
{
    m_stopRequested.store(true);
}

QString FfmpegRtspWorker::buildRtspUrl() const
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

bool FfmpegRtspWorker::stopRequested() const
{
    return m_stopRequested.load();
}
