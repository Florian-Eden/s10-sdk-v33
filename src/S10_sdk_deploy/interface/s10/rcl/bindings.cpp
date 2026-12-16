#include "../subscription.hpp"
#include <new>
#include "drdds/msg/joints_data.h"
#include "drdds/msg/imu_data.h"
#include "drdds/msg/battery_data.h"
#include "drdds/msg/steer.h"
#include "std_msgs/msg/string.h"

namespace s10 {
template<class Message, Message* (*Create)(), void (*Destroy)(Message*)>
std::shared_ptr<void> new_message() {
    auto* message = Create();
    if (!message) throw std::bad_alloc();
    return std::shared_ptr<void>(message, Destroy);
}

Binding binding(msg::JointsData*) {
    return {ROSIDL_GET_MSG_TYPE_SUPPORT(drdds, msg, JointsData),
            new_message<msg::JointsData, drdds__msg__JointsData__create, drdds__msg__JointsData__destroy>};
}

Binding binding(msg::ImuData*) {
    return {ROSIDL_GET_MSG_TYPE_SUPPORT(drdds, msg, ImuData),
            new_message<msg::ImuData, drdds__msg__ImuData__create, drdds__msg__ImuData__destroy>};
}

Binding binding(msg::BatteryData*) {
    return {ROSIDL_GET_MSG_TYPE_SUPPORT(drdds, msg, BatteryData),
            new_message<msg::BatteryData, drdds__msg__BatteryData__create, drdds__msg__BatteryData__destroy>};
}

Binding binding(msg::Steer*) {
    return {ROSIDL_GET_MSG_TYPE_SUPPORT(drdds, msg, Steer),
            new_message<msg::Steer, drdds__msg__Steer__create, drdds__msg__Steer__destroy>};
}

Binding binding(msg::String*) {
    return {ROSIDL_GET_MSG_TYPE_SUPPORT(std_msgs, msg, String),
            new_message<msg::String, std_msgs__msg__String__create, std_msgs__msg__String__destroy>};
}
}  // namespace s10
