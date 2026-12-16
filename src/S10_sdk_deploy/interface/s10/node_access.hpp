#pragma once
#include <memory>

namespace rclcpp {
class Node;
class PublisherBase;
class SubscriptionBase;
namespace node_interfaces { class NodeBaseInterface; }
}

namespace s10 {
rclcpp::node_interfaces::NodeBaseInterface* node_base(rclcpp::Node& node);
void attach(rclcpp::Node& node, const std::shared_ptr<rclcpp::PublisherBase>& pub);
void attach(rclcpp::Node& node, const std::shared_ptr<rclcpp::SubscriptionBase>& sub);
}  // namespace s10
