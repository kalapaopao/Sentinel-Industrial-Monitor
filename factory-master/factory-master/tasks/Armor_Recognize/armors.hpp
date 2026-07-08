/*
 * SPDX-FileCopyrightText: 2026 buzheng
 * SPDX-License-Identifier: AGPL-3.0-only
 * Full license see root LICENSE file
 */
#pragma once
#include <NvInfer.h>
#include <cuda_runtime.h>
#include <opencv2/opencv.hpp>
#include <vector>
#include <memory>
#include <string>
#include <iostream>
#include <fstream>
#include <algorithm>
#include <cuda_fp16.h>
#include <chrono>
#include "config.hpp"
#include "logger.hpp"
#include <list>

namespace rm_auto_aim {

class Armors {
public:
    Armors(const std::string& enginePath, const rm_auto_aim::DetectorConfig& cfg);
    ~Armors();
    
    // 推理方法 - 返回检测结果
    std::list<ArmorObject> infer(const cv::Mat& image);
    
private:
    float conf_threshold_;
    rm_auto_aim::Color enemy_color_;
    float iou_threshold_;

    struct letterbox_data
    {
        float scale = 1.0f; // 缩放比例
        int pad_w;   // 水平填充像素数
        int pad_h;   // 垂直填充像素数
    };
    
//  智能指针自定义删除器，确保TensorRT对象正确释放
    struct TRTDeleter {
        template <typename T>
        void operator()(T* ptr) const {
            if (ptr) {
#if NV_TENSORRT_MAJOR >= 10
                delete ptr;
#else
                ptr->destroy();
#endif
            }
        }
    };

    // TensorRT相关
    std::unique_ptr<nvinfer1::IRuntime, TRTDeleter> runtime;
    std::unique_ptr<nvinfer1::ICudaEngine, TRTDeleter> engine;
    std::unique_ptr<nvinfer1::IExecutionContext, TRTDeleter> context;
    cudaStream_t stream;
    
    // 缓冲区
    void* buffers[2];  // 输入和输出
    float* outputBuffer;// 输出缓冲区

    // GPU 预处理缓冲区
    uint8_t* d_src = nullptr;   // device: 源图像 BGR8
    size_t d_src_size = 0;      // 当前 d_src 分配大小
    
    // 模型输入维度[1, 3, 640, 640]
    static constexpr int INPUT_BATCH = 1;     // 批量大小
    static constexpr int INPUT_CHANNELS = 3;  // 输入通道数
    static constexpr int INPUT_W = 640;       // 根据训练时的imgsz=640调整
    static constexpr int INPUT_H = 640;
    // static constexpr int NUM_CLASSES = 22;     

    // 模型输出维度[1, 25200, 22]
    static constexpr int OUTPUT_BATCH = 1;
    static constexpr int OUTPUT_ELEMENTS = 25200;
    static constexpr int OUTPUT_FEATURES = 22;
    // const float nms_threshold = 0.45;
    
    // GPU 后处理缓冲区（per-class atomicMax，固定9类，每类最多2个检测）
    int* d_best_probs = nullptr;   // device: [9] int, Pass 1 atomicMax (最大框)
    float* d_best_data = nullptr;  // device: [9][11] 每类最佳检测
    int* d_second_probs = nullptr;  // device: [9] int, Pass 2 atomicMax (次大框，IoU < thresh)
    float* d_second_data = nullptr; // device: [9][11] 每类次佳检测
    int* d_result_count = nullptr; // device: [1] compact 后的有效结果数
    float* d_results = nullptr;    // device: [18][11] compact 扁平结果
    int* h_result_count = nullptr; // host pinned: [1] 有效结果数
    float* h_results = nullptr;    // host pinned: [18][11] compact 结果拷回

    // 辅助函数
    
    void gpu_preprocess(const cv::Mat& image, letterbox_data& lb);
    std::list<ArmorObject> gpu_postprocess(const float* d_outputBuffer, const letterbox_data& lb, int imgWidth, int imgHeight);
    bool loadEngine(const std::string& enginePath);
    double sigmoid(double x) {
        if(x>0) return 1.0 / (1.0 + exp(-x));
        else return exp(x) / (1.0 + exp(x));
    }
};

// Logger for TensorRT
class Logger : public nvinfer1::ILogger {
public:
    void log(Severity severity, const char* msg) noexcept override {
        // std::cout << "[TensorRT] " << msg << std::endl;
        switch (severity) {
            case Severity::kINTERNAL_ERROR: tools::logger()->error("[TensorRT] {}", msg); break;
            case Severity::kERROR: tools::logger()->error("[TensorRT] {}", msg); break;
            case Severity::kWARNING: tools::logger()->warn("[TensorRT] {}", msg); break;
            case Severity::kINFO: tools::logger()->info("[TensorRT] {}", msg); break;
            default: tools::logger()->info("[TensorRT] {}", msg); break;
        }
    }
};


}