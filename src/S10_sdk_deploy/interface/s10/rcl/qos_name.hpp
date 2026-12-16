#pragma once
#include <rmw/qos_policy_kind.h>
#include <rclcpp/visibility_control.hpp>
#include <string>

// Humble free function, implemented by the linked rclcpp library. Forward
// declaring it avoids importing QoS, Duration and exception class definitions.
// The colcon path uses the public headers directly.
namespace rclcpp {
RCLCPP_PUBLIC std::string qos_policy_name_from_kind(rmw_qos_policy_kind_t);
}
