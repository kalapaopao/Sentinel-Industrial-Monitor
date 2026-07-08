#include "StreamRecorder.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <iostream>

namespace Tools{

StreamRecorder::StreamRecorder(const std::string& rtspUrl)
    : rtspUrl_(rtspUrl)
{
    auto now = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::now());
    char name[64];
    strftime(name, sizeof(name), "Stream_%Y%m%d_%H%M%S.hevc", localtime(&now));
    filename_ = name;
    printf("Recording raw stream to %s\n", filename_.c_str());
}

StreamRecorder::~StreamRecorder()
{
    if (!filename_.empty())
        remuxToMp4(filename_.c_str());
}

std::string StreamRecorder::buildPipeline() const
{
    return
        "rtspsrc location=\"" + rtspUrl_ + "\""
        " latency=0 drop-on-latency=true protocols=tcp ! "
        "rtph265depay ! h265parse ! tee name=t "
        "t.src_0 ! queue ! nvv4l2decoder ! nvvidconv ! "
        "video/x-raw,format=BGRx ! videoconvert ! "
        "video/x-raw,format=BGR ! appsink "
        "t.src_1 ! queue qos=false max-size-buffers=0 "
        "max-size-time=0 max-size-bytes=0 ! filesink location=" + filename_;
}

std::string StreamRecorder::currentFilename() const
{
    return filename_;
}

void StreamRecorder::remuxToMp4(const char* src)
{
    std::string dst = std::string(src);
    auto pos = dst.rfind('.');
    if (pos != std::string::npos) dst = dst.substr(0, pos);
    dst += ".mp4";

    std::cout << "\nRemuxing to " << dst << " ..." << std::endl;
    std::string cmd = "ffmpeg -y -i \"" + std::string(src)
                    + "\" -c copy \"" + dst + "\" 2>/dev/null";
    int ret = system(cmd.c_str());
    if (ret == 0) {
        remove(src);
        std::cout << "Done: " << dst << std::endl;
    } else {
        std::cerr << "Remux failed, keeping " << src << std::endl;
    }
}

}
