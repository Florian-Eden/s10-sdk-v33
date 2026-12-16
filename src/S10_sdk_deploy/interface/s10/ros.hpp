#pragma once

#include <cstdint>
#include <memory>

#ifdef S10_RCL
namespace s10 { class Node; }
#else
namespace rclcpp { class Node; }
namespace s10 { using Node = rclcpp::Node; }
#endif

namespace s10 {
void init();
bool running();
void shutdown();
double seconds(int32_t sec, uint32_t nanosec);
std::shared_ptr<s10::Node> make_node();
void spin(const std::shared_ptr<s10::Node>& node);
void spin_some(const std::shared_ptr<s10::Node>& node);
}  // namespace s10
