#include "protocol/detection_message.h"

#include <sstream>

#include <boost/property_tree/json_parser.hpp>
#include <boost/property_tree/ptree.hpp>

namespace svss::client {

namespace {

using boost::property_tree::ptree;

BoundingBox parseBoundingBox(const ptree& node) {
    BoundingBox bbox;
    bbox.x = node.get<double>("x", 0.0);
    bbox.y = node.get<double>("y", 0.0);
    bbox.width = node.get<double>("w", 0.0);
    bbox.height = node.get<double>("h", 0.0);
    return bbox;
}

DetectedObject parseObject(const ptree& node) {
    DetectedObject object;
    object.track_id = node.get<int>("track_id", -1);
    object.class_id = node.get<int>("class_id", -1);
    object.class_name = node.get<std::string>("class_name", "");
    object.confidence = node.get<double>("confidence", 0.0);

    const auto bbox_node = node.get_child_optional("bbox");
    if (bbox_node.has_value()) {
        object.bbox = parseBoundingBox(bbox_node.value());
    }
    return object;
}

}  // namespace

bool parseDetectionMessage(const std::string& json,
                           DetectionMessage& message,
                           std::string& error) {
    message = DetectionMessage{};
    error.clear();

    try {
        std::istringstream input(json);
        ptree root;
        boost::property_tree::read_json(input, root);

        message.version = root.get<std::string>("version");
        message.type = root.get<std::string>("type");
        message.camera_id = root.get<int>("camera_id");
        message.timestamp = root.get<std::string>("timestamp");
        message.sequence = root.get<std::int64_t>("sequence");

        if (message.type != "detection") {
            error = "unsupported message type: " + message.type;
            return false;
        }

        const ptree& payload = root.get_child("payload");
        const ptree& frame = payload.get_child("frame");
        message.frame.width = frame.get<int>("width");
        message.frame.height = frame.get<int>("height");
        message.frame.pts_ms = frame.get<std::int64_t>("pts_ms", 0);
        message.frame.sequence = frame.get<std::int64_t>("sequence", 0);

        const auto objects = payload.get_child_optional("objects");
        if (objects.has_value()) {
            for (const auto& item : objects.value()) {
                message.objects.push_back(parseObject(item.second));
            }
        }

        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

}  // namespace svss::client
