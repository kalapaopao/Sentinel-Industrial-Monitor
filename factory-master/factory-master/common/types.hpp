/*
 * SPDX-FileCopyrightText: 2026 buzheng
 * SPDX-License-Identifier: AGPL-3.0-only
 * Full license see root LICENSE file
 */
#pragma once
#include <cstdint>
#include <vector>
#include <opencv2/opencv.hpp>

namespace rm_auto_aim
{
    enum class Color{
        blue = 0,
        red = 1,
        black = 2
    };

    enum class ArmorName{
        sentry = 0,         // 哨兵
        hero = 1,           // 英雄
        engineering = 2,    // 工程
        infantry3 = 3,      // 步兵3
        infantry4 = 4,      // 步兵4
        pass = 5,           // 过渡装甲板
        OutpostBattle = 6,  // 前哨站
        Base = 7,           // 基地
        BaseLargeArmor = 8, // 基地大装甲板
        black = 9           // 黑色装甲板（非装甲板）
    };

    enum class ArmorType{
        big,
        small
    };

    struct ArmorObject{
        // yolo原始输出
        float landmarks[8]; // 左上角开始，逆时针顺序
        ArmorName label;    // 装甲板类别
        float prob;         // 置信度
        Color color;        // 装甲板颜色

        // 识别器补充字段
        cv::Point2f center;             // 中心点（非对角线交点）
        cv::Point2f center_norm;        // 归一化坐标 [0,1]
        std::vector<cv::Point2f> points;// 四个角点，顺时针（左上、右上、右下、左下）
        ArmorType type;                 // 大/小装甲板
    };
}
