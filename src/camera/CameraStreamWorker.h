#ifndef CAMERASTREAMWORKER_H
#define CAMERASTREAMWORKER_H

#if defined(TL3576NANO_ENABLE_GSTREAMER)
#include "GstreamerRtspWorker.h"
using CameraStreamWorker = GstreamerRtspWorker;
#else
#include "FfmpegRtspWorker.h"
using CameraStreamWorker = FfmpegRtspWorker;
#endif

#endif // CAMERASTREAMWORKER_H
