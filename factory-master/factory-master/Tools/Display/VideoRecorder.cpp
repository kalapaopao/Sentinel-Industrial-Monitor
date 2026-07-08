#include "VideoRecorder.hpp"
#include <cstdio>
#include <chrono>

namespace Tools{

VideoRecorder::VideoRecorder(int w, int h, double fps)
    : w_(w), h_(h)
{
    auto now = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::now());
    char name[64];
    strftime(name, sizeof(name), "output_%Y%m%d_%H%M%S.avi", localtime(&now));

    std::string cmd = "gst-launch-1.0 -e fdsrc fd=0 ! rawvideoparse width="
                    + std::to_string(w) + " height=" + std::to_string(h)
                    + " framerate=" + std::to_string(int(fps)) + "/1 format=i420 ! nvjpegenc"
                    + " ! avimux ! filesink location=" + name
                    + " 2>/dev/null";
    pipe_ = popen(cmd.c_str(), "w");
    if (!pipe_) {
        fprintf(stderr, "Failed to start recording %s\n", name);
        return;
    }
    printf("Recording to %s (%dx%d)\n", name, w, h);

    thread_ = std::thread(&VideoRecorder::recordLoop, this);
}

VideoRecorder::~VideoRecorder() {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        stop_ = true;
        queue_.push({});
    }
    cv_.notify_one();
    if (thread_.joinable())
        thread_.join();
    if (pipe_) pclose(pipe_);
}

void VideoRecorder::recordFrame(const cv::Mat& img) {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        if (queue_.size() >= 30)
            queue_.pop();
        queue_.push({img.clone()});
    }
    cv_.notify_one();
}

void VideoRecorder::recordLoop() {
    while (true) {
        Frame f;
        {
            std::unique_lock<std::mutex> lock(mtx_);
            
            cv_.wait(lock, [this] { return !queue_.empty(); });
            
            if (stop_) break;
            f = std::move(queue_.front());
            queue_.pop();
        }
        
        if (pipe_) {
            cv::Mat yuv;
            cv::cvtColor(f.img, yuv, cv::COLOR_BGR2YUV_I420);
            
            fwrite(yuv.data, 1, w_ * h_ * 3 / 2, pipe_);
        }
        
        
    }
}

}
