#include "config.hpp"
#include "yaml.hpp"

namespace rm_auto_aim {

DetectorConfig DetectorConfig::load(const YAML::Node& node) {
    auto color = tools::read<std::string>(node, "enemy_color");
    return { (color == "red") ? Color::red :
             (color == "blue") ? Color::blue : Color::black,
             tools::read<float>(node, "conf_threshold"),
             tools::read<float>(node, "iou_threshold"),
             tools::read<std::string>(node, "engine_path") };
}

Config Config::load(const std::string& path) {
    auto root = tools::load(path);
    return { DetectorConfig::load(root["detector"]) };
}

} // namespace rm_auto_aim
