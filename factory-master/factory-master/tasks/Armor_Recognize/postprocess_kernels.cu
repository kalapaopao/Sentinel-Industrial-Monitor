/*
 * SPDX-FileCopyrightText: 2026 buzheng
 * SPDX-License-Identifier: AGPL-3.0-only
 * Full license see root LICENSE file
 */
#include "armors.hpp"
#include <cmath>

__device__ bool decode_row(
    const float* row,
    float& prob, int& color, int& label,
    float conf_threshold, int enemy_color)
{
    prob = 1.0f / (1.0f + expf(-row[8]));
    if (prob < conf_threshold) return false;

    color = 0;
    float maxc = row[9];
    if (row[10] > maxc) { maxc = row[10]; color = 1; }
    if (row[11] > maxc) { maxc = row[11]; color = 2; }
    if (row[12] > maxc) { color = 3; }
    if (color >= 2) return false;
    if (color != enemy_color) return false;

    label = 0;
    float maxl = row[13];
    #pragma unroll
    for (int c = 1; c < 9; ++c) {
        float v = row[13 + c];
        if (v > maxl) { maxl = v; label = c; }
    }
    return true;
}

// Kernel 1: 找到每类的最大概率
__global__ void find_max_kernel(
    const float* __restrict__ output,
    int* __restrict__ best_probs,
    float conf_threshold, int enemy_color,
    int num_elements, int num_features)
{
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_elements) return;

    const float* row = output + idx * num_features;
    float prob;
    int color, label;
    if (!decode_row(row, prob, color, label, conf_threshold, enemy_color))
        return;

    atomicMax(&best_probs[label], __float_as_int(prob));
}

// 计算两个 bounding rect 的 IoU（坐标已在同一空间）
__device__ float compute_iou(
    float ax1, float ay1, float ax2, float ay2,
    float bx1, float by1, float bx2, float by2)
{
    float inter_x1 = fmaxf(ax1, bx1);
    float inter_y1 = fmaxf(ay1, by1);
    float inter_x2 = fminf(ax2, bx2);
    float inter_y2 = fminf(ay2, by2);
    float inter_w = fmaxf(0.0f, inter_x2 - inter_x1);
    float inter_h = fmaxf(0.0f, inter_y2 - inter_y1);
    float area_inter = inter_w * inter_h;
    float area_a = (ax2 - ax1) * (ay2 - ay1);
    float area_b = (bx2 - bx1) * (by2 - by1);
    return area_inter / (area_a + area_b - area_inter + 1e-6f);
}

// 从4个角点 landmarks[8] 计算 bounding rect
__device__ void landmarks_to_rect(
    const float* lm, float& x1, float& y1, float& x2, float& y2)
{
    x1 = fminf(fminf(lm[0], lm[2]), fminf(lm[4], lm[6]));
    y1 = fminf(fminf(lm[1], lm[3]), fminf(lm[5], lm[7]));
    x2 = fmaxf(fmaxf(lm[0], lm[2]), fmaxf(lm[4], lm[6]));
    y2 = fmaxf(fmaxf(lm[1], lm[3]), fmaxf(lm[5], lm[7]));
}

// Kernel 2: 概率匹配的线程写入最大框数据
__global__ void write_data_kernel(
    const float* __restrict__ output,
    const int* __restrict__ best_probs,
    float* __restrict__ best_data,
    float scale, int pad_w, int pad_h,
    float conf_threshold, int enemy_color,
    int num_elements, int num_features)
{
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_elements) return;

    const float* row = output + idx * num_features;
    float prob;
    int color, label;
    if (!decode_row(row, prob, color, label, conf_threshold, enemy_color))
        return;

    // 只有自己的概率 == 该类的最大概率时才写数据
    if (__float_as_int(prob) == best_probs[label]) {
        float* out = best_data + label * 11;
        out[0]  = prob;
        out[1]  = (row[0] - pad_w) / scale;
        out[2]  = (row[1] - pad_h) / scale;
        out[3]  = (row[2] - pad_w) / scale;
        out[4]  = (row[3] - pad_h) / scale;
        out[5]  = (row[4] - pad_w) / scale;
        out[6]  = (row[5] - pad_h) / scale;
        out[7]  = (row[6] - pad_w) / scale;
        out[8]  = (row[7] - pad_h) / scale;
        out[9]  = static_cast<float>(label);
        out[10] = static_cast<float>(color);
    }
}

// Kernel 3: 找每类与最大框 IoU < thresh 的次大概率
__global__ void find_second_kernel(
    const float* __restrict__ output,
    const float* __restrict__ best_data,   // [9][11] stable from Pass 1
    int* __restrict__ second_probs,
    float scale, int pad_w, int pad_h,
    float conf_threshold, int enemy_color, float iou_threshold,
    int num_elements, int num_features)
{
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_elements) return;

    const float* row = output + idx * num_features;
    float prob;
    int color, label;
    if (!decode_row(row, prob, color, label, conf_threshold, enemy_color))
        return;

    // 读稳定最大框数据（image 坐标空间）
    float* best = const_cast<float*>(best_data + label * 11);
    float best_prob = best[0];
    if (best_prob <= 0.0f) return;  // 该类无检测，不需要次大

    // 将当前候选从 model 坐标（640x640）转换到 image 坐标
    float cur_lm[8];
    for (int j = 0; j < 8; ++j) {
        float p = (j % 2 == 0) ? (row[j] - pad_w) / scale
                               : (row[j] - pad_h) / scale;
        cur_lm[j] = p;
    }

    // 计算与最大框的 IoU
    float bx1, by1, bx2, by2;
    landmarks_to_rect(best + 1, bx1, by1, bx2, by2);
    float cx1, cy1, cx2, cy2;
    landmarks_to_rect(cur_lm, cx1, cy1, cx2, cy2);
    float iou = compute_iou(bx1, by1, bx2, by2, cx1, cy1, cx2, cy2);

    if (iou >= iou_threshold)
        return;  // 与最大框重叠，跳过

    atomicMax(&second_probs[label], __float_as_int(prob));
}

// Kernel 4: 概率匹配的线程写入次大框数据
__global__ void write_second_kernel(
    const float* __restrict__ output,
    const int* __restrict__ second_probs,
    float* __restrict__ second_data,
    float scale, int pad_w, int pad_h,
    float conf_threshold, int enemy_color,
    int num_elements, int num_features)
{
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= num_elements) return;

    const float* row = output + idx * num_features;
    float prob;
    int color, label;
    if (!decode_row(row, prob, color, label, conf_threshold, enemy_color))
        return;

    if (second_probs[label] == 0) return;  // 该类无次大

    // 只有自己的概率 == 该类的次大概率时才写数据
    if (__float_as_int(prob) == second_probs[label]) {
        float* out = second_data + label * 11;
        out[0]  = prob;
        out[1]  = (row[0] - pad_w) / scale;
        out[2]  = (row[1] - pad_h) / scale;
        out[3]  = (row[2] - pad_w) / scale;
        out[4]  = (row[3] - pad_h) / scale;
        out[5]  = (row[4] - pad_w) / scale;
        out[6]  = (row[5] - pad_h) / scale;
        out[7]  = (row[6] - pad_w) / scale;
        out[8]  = (row[7] - pad_h) / scale;
        out[9]  = static_cast<float>(label);
        out[10] = static_cast<float>(color);
    }
}

// Kernel 5: 将 per-class 结果 compaction 为扁平结果数组
__global__ void compact_results_kernel(
    const float* __restrict__ best_data,
    const float* __restrict__ second_data,
    int* __restrict__ result_count,
    float* __restrict__ results)
{
    int c = blockIdx.x;
    if (c >= 9) return;

    // 最大框
    const float* best = best_data + c * 11;
    if (best[0] > 0.0f) {
        int pos = atomicAdd(result_count, 1);
        float* dst = results + pos * 11;
        #pragma unroll
        for (int j = 0; j < 11; ++j)
            dst[j] = best[j];
    }

    // 次大框
    const float* second = second_data + c * 11;
    if (second[0] > 0.0f) {
        int pos = atomicAdd(result_count, 1);
        float* dst = results + pos * 11;
        #pragma unroll
        for (int j = 0; j < 11; ++j)
            dst[j] = second[j];
    }
}

extern "C" void gpu_postprocess_launch(
    const float* d_output,
    int* d_best_probs, float* d_best_data,
    int* d_second_probs, float* d_second_data,
    int* d_result_count, float* d_results,
    int* h_result_count, float* h_results,
    float scale, int pad_w, int pad_h,
    float conf_threshold, int enemy_color, float iou_threshold,
    int num_elements, int num_features,
    cudaStream_t stream)
{
    cudaMemsetAsync(d_best_probs, 0, 9 * sizeof(int), stream);
    cudaMemsetAsync(d_best_data, 0, 9 * 11 * sizeof(float), stream);
    cudaMemsetAsync(d_second_probs, 0, 9 * sizeof(int), stream);
    cudaMemsetAsync(d_second_data, 0, 9 * 11 * sizeof(float), stream);

    const int BLOCK_SIZE = 256;
    const int NUM_BLOCKS = (num_elements + BLOCK_SIZE - 1) / BLOCK_SIZE;

    // ────────────────── Pass 1: 找每类最大框 ──────────────────
    find_max_kernel<<<NUM_BLOCKS, BLOCK_SIZE, 0, stream>>>(
        d_output, d_best_probs,
        conf_threshold, enemy_color,
        num_elements, num_features);

    write_data_kernel<<<NUM_BLOCKS, BLOCK_SIZE, 0, stream>>>(
        d_output, d_best_probs, d_best_data,
        scale, pad_w, pad_h,
        conf_threshold, enemy_color,
        num_elements, num_features);

    // ────────────────── Pass 2: 找每类次大框（IoU < thresh） ──────────────────
    find_second_kernel<<<NUM_BLOCKS, BLOCK_SIZE, 0, stream>>>(
        d_output, d_best_data, d_second_probs,
        scale, pad_w, pad_h,
        conf_threshold, enemy_color, iou_threshold,
        num_elements, num_features);

    write_second_kernel<<<NUM_BLOCKS, BLOCK_SIZE, 0, stream>>>(
        d_output, d_second_probs, d_second_data,
        scale, pad_w, pad_h,
        conf_threshold, enemy_color,
        num_elements, num_features);

    // ────────────────── Compaction: per-class → 扁平数组 ──────────────────
    cudaMemsetAsync(d_result_count, 0, sizeof(int), stream);
    cudaMemsetAsync(d_results, 0, 18 * 11 * sizeof(float), stream);

    compact_results_kernel<<<9, 1, 0, stream>>>(
        d_best_data, d_second_data,
        d_result_count, d_results);

    // ────────────────── D2H 回传（仅 compact 结果） ──────────────────
    cudaMemcpyAsync(h_result_count, d_result_count,
                    sizeof(int),
                    cudaMemcpyDeviceToHost, stream);
    cudaMemcpyAsync(h_results, d_results,
                    18 * 11 * sizeof(float),
                    cudaMemcpyDeviceToHost, stream);
    cudaStreamSynchronize(stream);
}
