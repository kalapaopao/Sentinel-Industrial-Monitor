#include "ImageViewer.hpp"

namespace Tools{

ImageViewer::ImageViewer(const std::string& windowName)
    : windowName_(windowName) {
    FPS = 0.0f; 
    start_fps = std::chrono::steady_clock::now();
    running_ = true;
    thread_ = std::thread(&ImageViewer::displayLoop, this);
}

ImageViewer::~ImageViewer() {
    running_ = false;
    cv_.notify_one();
    if (thread_.joinable())
        thread_.join();
}

bool ImageViewer::isRunning() const { return running_; }

// 计算FPS
void ImageViewer::displayFPS(cv::Mat &img) {
    end_fps = std::chrono::steady_clock::now();
    std::chrono::duration<float> elapsed = end_fps - start_fps;
    auto current_fps = 1.0f / elapsed.count();
    start_fps = end_fps; // 更新上一帧的时间点
    if(FPS == 0.0f) {
        FPS = current_fps; // 初始化FPS
    } else {
        // 使用指数移动平均来平滑FPS值，alpha控制平滑程度
        float alpha = 0.1f; // 可以根据需要调整
        FPS = alpha * current_fps + (1 - alpha) * FPS;
    }
    // 放右上角
    cv::putText(img, "FPS: " + std::to_string(FPS), cv::Point(img.cols - 300, 30), cv::FONT_HERSHEY_SIMPLEX, 1, cv::Scalar(0, 255, 0), 2);
    cv::putText(img, std::to_string(img.cols) + "x" + std::to_string(img.rows),
            cv::Point(10, 30), cv::FONT_HERSHEY_SIMPLEX, 1, cv::Scalar(0,255,0), 2);
}
void ImageViewer::showFrame(const cv::Mat& img) {
    std::lock_guard<std::mutex> lock(mtx_);
    if (queue_.size() >= 1)
        queue_.pop_front();
    queue_.push_back(img.clone());
    cv_.notify_one();
}

// 显示线程函数，持续显示图像并监听退出按键
void ImageViewer::displayLoop() {
    while (running_) {
        cv::Mat img;
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait_for(lock, std::chrono::milliseconds(1),
                         [this] { return !queue_.empty() || !running_; });
            if (!running_) break;
            if (queue_.empty()) continue;
            img = std::move(queue_.front());
            queue_.pop_front();
        }
        
        cv::imshow(windowName_, img);
        int key = cv::waitKey(1);
        if (key == 'q' || key == 'Q' || key == 'r' || key == 'R' || key == 27) {
            running_ = false;
            break;
        }
    }
    
}

}
