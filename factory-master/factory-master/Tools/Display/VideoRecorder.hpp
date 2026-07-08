#pragma once
#include <opencv2/opencv.hpp>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <string>
#include <chrono>

namespace Tools{

class VideoRecorder {
public:
    VideoRecorder(int w, int h, double fps);
    ~VideoRecorder();
    void recordFrame(const cv::Mat& img);

private:
    void recordLoop();

    struct Frame { cv::Mat img; };
    std::queue<Frame> queue_;
    std::mutex mtx_;
    std::condition_variable cv_;
    bool stop_ = false;
    std::thread thread_;
    int w_, h_;

    FILE* pipe_ = nullptr;
};

}
