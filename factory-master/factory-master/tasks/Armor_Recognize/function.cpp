/*
 * SPDX-FileCopyrightText: 2026 buzheng
 * SPDX-License-Identifier: AGPL-3.0-only
 * Full license see root LICENSE file
 */
#include "function.hpp"

namespace rm_auto_aim
{

ArmorProcessor::ArmorProcessor(const DetectorConfig& cfg) : detector_cfg_(cfg) {}
ArmorProcessor::~ArmorProcessor() {
    tools::logger()->info("ArmorProcessor destroyed");
}

Armors& get_classifier(const DetectorConfig& detector_cfg_) {
    static Armors classifier(detector_cfg_.engine_path, detector_cfg_);
    return classifier;
}

std::list<ArmorObject> ArmorProcessor::armors_function(cv::Mat& img) {
    if(img.empty()) {
        tools::logger()->warn("输入图像为空，无法进行推理");
        return std::list<ArmorObject>();
    }

    Armors& classifier = get_classifier(detector_cfg_);
    auto output = classifier.infer(img);
    std::list<ArmorObject> Armors_list;

    for(const auto& obj : output) {
        ArmorObject item;
        item.landmarks[0] = obj.landmarks[0];
        item.landmarks[1] = obj.landmarks[1];
        item.landmarks[2] = obj.landmarks[2];
        item.landmarks[3] = obj.landmarks[3];
        item.landmarks[4] = obj.landmarks[4];
        item.landmarks[5] = obj.landmarks[5];
        item.landmarks[6] = obj.landmarks[6];
        item.landmarks[7] = obj.landmarks[7];
        item.label = obj.label;
        item.prob = obj.prob;
        item.color = obj.color;

        set_points(item, obj);
        set_center(item);
        set_center_norm(item, img);
        set_type(item, obj);
        draw_armor_info(img, item, obj);

        Armors_list.push_back(item);
    }

    return Armors_list;
}

void ArmorProcessor::set_points(ArmorObject& item, const ArmorObject& obj) {
    item.points ={
        cv::Point2f(obj.landmarks[0], obj.landmarks[1]),
        cv::Point2f(obj.landmarks[6], obj.landmarks[7]),
        cv::Point2f(obj.landmarks[4], obj.landmarks[5]),
        cv::Point2f(obj.landmarks[2], obj.landmarks[3])
    };
}

void ArmorProcessor::set_center(ArmorObject& item) {
    item.center = (item.points.at(0) + 
        item.points.at(1) + 
        item.points.at(2) + 
        item.points.at(3)) / 4.0f;
}

void ArmorProcessor::set_center_norm(ArmorObject& item, cv::Mat& img) {
    item.center_norm = cv::Point2f(item.center.x / img.cols, 
        item.center.y / img.rows);
}

void ArmorProcessor::set_type(ArmorObject& item, const ArmorObject& obj) {
    item.type = ( (obj.label == ArmorName::hero || 
    obj.label == ArmorName::BaseLargeArmor) ? 
    ArmorType::big : ArmorType::small);
}

void ArmorProcessor::draw_armor_info(cv::Mat& img, const ArmorObject& item, const ArmorObject& obj) {
    if(item.points.size() != 4) {
        tools::logger()->warn("装甲板点数为{}，无法绘制检测框", item.points.size());
        return;
    }
        cv::line(img, item.points.at(0), item.points.at(1), cv::Scalar(255, 0, 0), 2);
        cv::line(img, item.points.at(1), item.points.at(2), cv::Scalar(255, 0, 0), 2);
        cv::line(img, item.points.at(2), item.points.at(3), cv::Scalar(255, 0, 0), 2);
        cv::line(img, item.points.at(3), item.points.at(0), cv::Scalar(255, 0, 0), 2);

        cv::line(img, item.points.at(0), item.points.at(2), cv::Scalar(0, 255, 0), 1);
        cv::line(img, item.points.at(1), item.points.at(3), cv::Scalar(0, 255, 0), 1);
        cv::circle(img, item.center, 3, cv::Scalar(0, 255, 0), -1);

    cv::circle(img, cv::Point(720, 540), 5, cv::Scalar(50, 250, 250), -1);
    std::string label_txt = "ID: " + std::to_string(static_cast<int>(item.label)) + " Prob: " + std::to_string(obj.prob);
    cv::putText(img, label_txt, cv::Point(item.center.x, item.center.y - 5), cv::FONT_HERSHEY_SIMPLEX, 1, cv::Scalar(0, 255, 0), 1);
}

} // namespace rm_auto_aim
