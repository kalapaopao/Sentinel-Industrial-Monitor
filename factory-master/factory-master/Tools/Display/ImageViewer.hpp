#pragma once
#include <opencv2/opencv.hpp>
#include <deque>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <string>

namespace Tools{

class ImageViewer {
public:
    ImageViewer(const std::string& windowName = "Display");
    ~ImageViewer();

    bool isRunning() const;
    void showFrame(const cv::Mat& img);
    void displayFPS(cv::Mat &img);

private:
    void displayLoop();
    float FPS;
    std::chrono::steady_clock::time_point start_fps;
    std::chrono::steady_clock::time_point end_fps;
    
    std::string windowName_;
    std::deque<cv::Mat> queue_;
    std::mutex mtx_;
    std::condition_variable cv_;
    bool running_ = false;
    std::thread thread_;
};

}
