#include "ros.hpp"
#include "node_access.hpp"
#include <rclcpp/executors.hpp>

#include <rclcpp/time.hpp>
namespace s10 {
double seconds(int32_t sec, uint32_t nanosec) {
    return rclcpp::Time(sec, nanosec, RCL_ROS_TIME).seconds();
}

void init() { rclcpp::init(0, nullptr); }
bool running() { return rclcpp::ok(); }
void shutdown() { rclcpp::shutdown(); }

std::shared_ptr<rclcpp::Node> make_node() {
    return std::make_shared<rclcpp::Node>("rl_deploy");
}

void spin(const std::shared_ptr<rclcpp::Node>& node) { rclcpp::spin(node); }
void spin_some(const std::shared_ptr<rclcpp::Node>& node) { rclcpp::spin_some(node); }

#ifdef S10_HUMBLE
rclcpp::node_interfaces::NodeBaseInterface* node_base(rclcpp::Node& node) {
    return node.get_node_base_interface().get();
}
void attach(rclcpp::Node& node, const std::shared_ptr<rclcpp::PublisherBase>& pub) {
    node.get_node_topics_interface()->add_publisher(pub, nullptr);
}
void attach(rclcpp::Node& node, const std::shared_ptr<rclcpp::SubscriptionBase>& sub) {
    node.get_node_topics_interface()->add_subscription(sub, nullptr);
}
#endif
}  // namespace s10
