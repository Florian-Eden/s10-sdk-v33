#pragma once

#include <memory>

#ifdef S10_RCL
struct drdds__msg__JointsData;
struct drdds__msg__ImuData;
struct drdds__msg__BatteryData;
struct drdds__msg__JointsDataCmd;
struct drdds__msg__Steer;
struct std_msgs__msg__String;
namespace s10::msg {
using JointsData = drdds__msg__JointsData;
using ImuData = drdds__msg__ImuData;
using BatteryData = drdds__msg__BatteryData;
using JointsDataCmd = drdds__msg__JointsDataCmd;
using Steer = drdds__msg__Steer;
using String = std_msgs__msg__String;
}  // namespace s10::msg
#else
namespace drdds::msg {
template<class Allocator> struct JointsData_;
using JointsData = JointsData_<std::allocator<void>>;
template<class Allocator> struct ImuData_;
using ImuData = ImuData_<std::allocator<void>>;
template<class Allocator> struct BatteryData_;
using BatteryData = BatteryData_<std::allocator<void>>;
template<class Allocator> struct JointsDataCmd_;
using JointsDataCmd = JointsDataCmd_<std::allocator<void>>;
template<class Allocator> struct Steer_;
using Steer = Steer_<std::allocator<void>>;
}
namespace std_msgs::msg {
template<class Allocator> struct String_;
using String = String_<std::allocator<void>>;
}
namespace s10::msg {
using drdds::msg::JointsData;
using drdds::msg::ImuData;
using drdds::msg::BatteryData;
using drdds::msg::JointsDataCmd;
using drdds::msg::Steer;
using std_msgs::msg::String;
}  // namespace s10::msg
#endif
