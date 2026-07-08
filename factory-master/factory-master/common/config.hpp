/*
 * SPDX-FileCopyrightText: 2026 buzheng
 * SPDX-License-Identifier: AGPL-3.0-only
 * Full license see root LICENSE file
 */
#pragma once
#include <string>
#include "types.hpp"

namespace YAML { class Node; }

namespace rm_auto_aim {

struct DetectorConfig {
    Color enemy_color = Color::red;
    float conf_threshold = 0.65f;
    float iou_threshold = 0.5f;
    std::string engine_path;

    static DetectorConfig load(const YAML::Node& node);
};

struct Config {
    DetectorConfig Detector;

    static Config load(const std::string& path);
};

} // namespace rm_auto_aim
