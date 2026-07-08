/*
 * SPDX-FileCopyrightText: 2026 buzheng
 * SPDX-License-Identifier: AGPL-3.0-only
 * Full license see root LICENSE file
 */
#pragma once
#include <opencv2/opencv.hpp>
#include <vector>
#include <list>
#include "armors.hpp"
#include "config.hpp"
#include "logger.hpp"


namespace rm_auto_aim
{

Armors& get_classifier(const DetectorConfig& cfg);

class ArmorProcessor {
    
public:
    explicit ArmorProcessor(const DetectorConfig& cfg);
    ~ArmorProcessor();

    std::list<ArmorObject> armors_function(cv::Mat& img);

private:
    DetectorConfig detector_cfg_;
    
    void set_points(ArmorObject& item, const ArmorObject& obj);
    void set_center(ArmorObject& item);
    void set_center_norm(ArmorObject& item, cv::Mat& img);
    void set_type(ArmorObject& item, const ArmorObject& obj);
    void draw_armor_info(cv::Mat& img, const ArmorObject& item, const ArmorObject& obj);
};

} // namespace rm_auto_aim
