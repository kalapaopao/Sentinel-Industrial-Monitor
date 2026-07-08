/*
 * SPDX-FileCopyrightText: 2026 buzheng
 * SPDX-License-Identifier: AGPL-3.0-only
 * Full license see root LICENSE file
 */
#include "armors.hpp"

extern "C" void gpu_postprocess_launch(
    const float* d_output,
    int* d_best_probs, float* d_best_data,
    int* d_second_probs, float* d_second_data,
    int* d_result_count, float* d_results,
    int* h_result_count, float* h_results,
    float scale, int pad_w, int pad_h,
    float conf_threshold, int enemy_color, float iou_threshold,
    int num_elements, int num_features,
    cudaStream_t stream);

extern "C" void gpu_preprocess_launch(
    const uint8_t* d_src, int src_rows, int src_cols,
    __half* d_dst, int dst_rows, int dst_cols,
    float scale, int pad_w, int pad_h,
    cudaStream_t stream);

namespace rm_auto_aim
{
    
 // namespace rm_auto_aim

static Logger gLogger;

Armors::Armors(const std::string& enginePath, const rm_auto_aim::DetectorConfig& cfg)
    : conf_threshold_(cfg.conf_threshold), enemy_color_(cfg.enemy_color), iou_threshold_(cfg.iou_threshold) {
    // 加载引擎
    if (!loadEngine(enginePath)) {
        throw std::runtime_error("未能加载TensorRT引擎");
    }
    
    // 创建执行上下文
    context.reset(engine->createExecutionContext());
    if (!context) {
        throw std::runtime_error("创建执行上下文失败");
    }
    
    // 创建CUDA流
    cudaStreamCreate(&stream);
    
    // 分配设备内存
    size_t inputSize = INPUT_BATCH * INPUT_CHANNELS * INPUT_H * INPUT_W * sizeof(__half);
    size_t outputSize = OUTPUT_BATCH * OUTPUT_ELEMENTS * OUTPUT_FEATURES * sizeof(float);
    
    cudaMalloc(&buffers[0], inputSize);
    cudaMalloc(&buffers[1], outputSize);
    
    // 分配主机内存
    cudaHostAlloc((void**)&outputBuffer, outputSize, cudaHostAllocDefault);

    // 分配 GPU 后处理缓冲区（9类 x 11 float，每类最多2个检测）
    cudaMalloc(&d_best_probs, 9 * sizeof(int));
    cudaMalloc(&d_best_data, 9 * 11 * sizeof(float));
    cudaMalloc(&d_second_probs, 9 * sizeof(int));
    cudaMalloc(&d_second_data, 9 * 11 * sizeof(float));
    cudaMalloc(&d_results, 18 * 11 * sizeof(float));   // compact 扁平结果
    cudaMalloc(&d_result_count, sizeof(int));            // 仅用于 memset
    cudaHostAlloc(&h_results, 18 * 11 * sizeof(float), cudaHostAllocDefault);
    cudaHostAlloc(&h_result_count, sizeof(int), cudaHostAllocDefault);

}

Armors::~Armors() {
    // 释放资源
    cudaStreamDestroy(stream);
    cudaFree(buffers[0]);
    cudaFree(buffers[1]);
    if(d_best_probs) cudaFree(d_best_probs);
    if(d_best_data) cudaFree(d_best_data);
    if(d_second_probs) cudaFree(d_second_probs);
    if(d_second_data) cudaFree(d_second_data);
    if(d_results) cudaFree(d_results);
    if(d_result_count) cudaFree(d_result_count);
    if(h_results) cudaFreeHost(h_results);
    if(h_result_count) cudaFreeHost(h_result_count);
    if(outputBuffer) cudaFreeHost(outputBuffer);
    if(d_src) cudaFree(d_src);
    gLogger.log(nvinfer1::ILogger::Severity::kINFO, "Armors destroyed");
}

bool Armors::loadEngine(const std::string& enginePath) {
    // 读取文件流（以二进制模式打开文件）
    std::ifstream file(enginePath, std::ios::binary);
    if (!file.good()) {
        gLogger.log(nvinfer1::ILogger::Severity::kERROR, ("无法打开引擎文件: " + enginePath).c_str());
        return false;
    }
    // 获取文件大小并读取内存
    file.seekg(0, file.end);
    size_t size = file.tellg();
    file.seekg(0, file.beg);
    
    std::vector<char> engineData(size);
    // 从文件中读取 size 个字节到 engineData 中
    file.read(engineData.data(), size);
    file.close(); // 关闭文件，释放相关资源
    // 反序列化引擎 gLogger:日志
    runtime.reset(nvinfer1::createInferRuntime(gLogger));
    // 反序列化引擎数据并创建引擎对象
    engine.reset(runtime->deserializeCudaEngine(engineData.data(), size));
    return engine != nullptr;
}


// GPU 预处理：上传图像 + 融合 kernel（resize + BGR→RGB + normalize + FP16 CHW）
void Armors::gpu_preprocess(const cv::Mat& image, letterbox_data& lb) {
    lb.scale = std::min(static_cast<float>(INPUT_W) / image.cols,
                        static_cast<float>(INPUT_H) / image.rows);
    int new_w = static_cast<int>(image.cols * lb.scale + 0.5f);
    int new_h = static_cast<int>(image.rows * lb.scale + 0.5f);
    lb.pad_w = (INPUT_W - new_w) / 2;
    lb.pad_h = (INPUT_H - new_h) / 2;

    size_t src_bytes = image.rows * image.cols * 3;
    if (!d_src || src_bytes > d_src_size) {
        if (d_src) cudaFree(d_src);
        cudaMalloc(&d_src, src_bytes);
        d_src_size = src_bytes;
    }

    cudaMemcpyAsync(d_src, image.data, src_bytes, cudaMemcpyHostToDevice, stream);

    gpu_preprocess_launch(
        d_src, image.rows, image.cols,
        static_cast<__half*>(buffers[0]), INPUT_H, INPUT_W,
        lb.scale, lb.pad_w, lb.pad_h,
        stream);
}

// gpu后处理（两趟 + GPU 端 compaction 为扁平结果数组）
std::list<ArmorObject> Armors::gpu_postprocess(const float* d_output, const letterbox_data& lb, int imgWidth, int imgHeight) {
    gpu_postprocess_launch(
        d_output,
        d_best_probs, d_best_data,
        d_second_probs, d_second_data,
        d_result_count, d_results,
        h_result_count, h_results,
        lb.scale, lb.pad_w, lb.pad_h,
        conf_threshold_,
        static_cast<int>(enemy_color_),
        iou_threshold_,
        OUTPUT_ELEMENTS, OUTPUT_FEATURES,
        stream);

    // h_results 存放 compact 后的扁平结果数组，每项 11 float：[prob, x1..y4, label, color]
    std::list<ArmorObject> objects;
    int count = *h_result_count;
    if (count > 18) count = 18;  // 安全裁剪

    for (int i = 0; i < count; ++i) {
        float* data = h_results + i * 11;
        float prob = data[0];
        if (prob <= 0.0f) continue;

        ArmorObject obj;
        obj.prob  = prob;
        obj.label = static_cast<ArmorName>(static_cast<int>(data[9]));
        obj.color = static_cast<Color>(static_cast<int>(data[10]));
        for (int j = 0; j < 8; ++j)
            obj.landmarks[j] = data[1 + j];


        objects.push_back(obj);
    }

    return objects;
}

std::list<ArmorObject> Armors::infer(const cv::Mat& image) {
    // 预处理
    letterbox_data lb;
    if(image.empty()) {

        gLogger.log(nvinfer1::ILogger::Severity::kWARNING, "输入图像为空，跳过推理");
        return {};
    }

    gpu_preprocess(image, lb);
    // 推理
    
    context->setTensorAddress("images", buffers[0]);
    context->setTensorAddress("output", buffers[1]);
    context->enqueueV3(stream);
    
    
    // GPU 后处理（两趟：每类最多输出2个框，次大框与最大框 IoU < iou_threshold）
    std::list<ArmorObject> postprocess_result = gpu_postprocess(
        static_cast<const float*>(buffers[1]), lb, image.cols, image.rows);
    return postprocess_result;

}
}