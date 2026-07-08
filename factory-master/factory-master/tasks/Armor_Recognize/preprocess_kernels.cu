/*
 * SPDX-FileCopyrightText: 2026 buzheng
 * SPDX-License-Identifier: AGPL-3.0-only
 * Full license see root LICENSE file
 */
#include "armors.hpp"
#include <cuda_fp16.h>

// Fused kernel: letterbox resize + BGR->RGB + normalize [0,255]->[0,1] + FP16 CHW
__global__ void preprocess_kernel(
    const uint8_t* __restrict__ src, int src_rows, int src_cols,
    __half* __restrict__ dst, int dst_rows, int dst_cols,
    float scale, int pad_w, int pad_h)
{
    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;
    if (x >= dst_cols || y >= dst_rows) return;

    float src_x_f = (x - pad_w) / scale;
    float src_y_f = (y - pad_h) / scale;

    if (src_x_f < 0 || src_x_f >= src_cols - 1 ||
        src_y_f < 0 || src_y_f >= src_rows - 1) {
        __half pad_val = __float2half(114.0f / 255.0f);
        dst[0 * dst_rows * dst_cols + y * dst_cols + x] = pad_val;
        dst[1 * dst_rows * dst_cols + y * dst_cols + x] = pad_val;
        dst[2 * dst_rows * dst_cols + y * dst_cols + x] = pad_val;
        return;
    }

    int x0 = floorf(src_x_f), y0 = floorf(src_y_f);
    int x1 = min(x0 + 1, src_cols - 1);
    int y1 = min(y0 + 1, src_rows - 1);
    float dx = src_x_f - x0, dy = src_y_f - y0;

    float b00 = src[(y0 * src_cols + x0) * 3 + 0];
    float g00 = src[(y0 * src_cols + x0) * 3 + 1];
    float r00 = src[(y0 * src_cols + x0) * 3 + 2];

    float b10 = src[(y0 * src_cols + x1) * 3 + 0];
    float g10 = src[(y0 * src_cols + x1) * 3 + 1];
    float r10 = src[(y0 * src_cols + x1) * 3 + 2];

    float b01 = src[(y1 * src_cols + x0) * 3 + 0];
    float g01 = src[(y1 * src_cols + x0) * 3 + 1];
    float r01 = src[(y1 * src_cols + x0) * 3 + 2];

    float b11 = src[(y1 * src_cols + x1) * 3 + 0];
    float g11 = src[(y1 * src_cols + x1) * 3 + 1];
    float r11 = src[(y1 * src_cols + x1) * 3 + 2];

    float b0 = b00 + (b10 - b00) * dx, b1 = b01 + (b11 - b01) * dx;
    float g0 = g00 + (g10 - g00) * dx, g1 = g01 + (g11 - g01) * dx;
    float r0 = r00 + (r10 - r00) * dx, r1 = r01 + (r11 - r01) * dx;

    float b = b0 + (b1 - b0) * dy;
    float g = g0 + (g1 - g0) * dy;
    float r = r0 + (r1 - r0) * dy;

    dst[0 * dst_rows * dst_cols + y * dst_cols + x] = __float2half(r / 255.0f);
    dst[1 * dst_rows * dst_cols + y * dst_cols + x] = __float2half(g / 255.0f);
    dst[2 * dst_rows * dst_cols + y * dst_cols + x] = __float2half(b / 255.0f);
}

extern "C" void gpu_preprocess_launch(
    const uint8_t* d_src, int src_rows, int src_cols,
    __half* d_dst, int dst_rows, int dst_cols,
    float scale, int pad_w, int pad_h,
    cudaStream_t stream)
{
    dim3 block(32, 32);
    dim3 grid((dst_cols + 31) / 32, (dst_rows + 31) / 32);
    preprocess_kernel<<<grid, block, 0, stream>>>(
        d_src, src_rows, src_cols,
        d_dst, dst_rows, dst_cols,
        scale, pad_w, pad_h);
}
