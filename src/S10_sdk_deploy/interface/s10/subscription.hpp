#pragma once

#include <memory>
#ifndef S10_RCL
#include <functional>
#include <string>
#endif
#ifdef S10_RCL
#include <rosidl_runtime_c/message_type_support_struct.h>
#include "message_types.hpp"
#elif defined(S10_HUMBLE)
#include <rosidl_typesupport_cpp/message_type_support.hpp>
#else
#include <rclcpp/node.hpp>
#endif

#include "ros.hpp"
#ifdef S10_RCL
namespace s10 { class Subscription; }
#else
namespace rclcpp { class SubscriptionBase; }
namespace s10 { using Subscription = rclcpp::SubscriptionBase; }
#endif

namespace s10 {
using SubscriptionPtr = std::shared_ptr<s10::Subscription>;

#ifdef S10_RCL
SubscriptionPtr subscribe_typed(Node& node, const char* topic, size_t depth,
    const rosidl_message_type_support_t& type, std::shared_ptr<void> (*create)(),
    void* target, void (*callback)(void*, std::shared_ptr<void>));

// Each binding pairs a generated C type support handle with its own
// allocator and destructor. The callback keeps ownership through dispatch.
struct Binding {
    const rosidl_message_type_support_t* type;
    std::shared_ptr<void> (*create)();
};
Binding binding(msg::JointsData*);
Binding binding(msg::ImuData*);
Binding binding(msg::BatteryData*);
Binding binding(msg::String*);
Binding binding(msg::Steer*);

template<class Message, auto Handler, class Receiver>
SubscriptionPtr subscribe(Node& node, const char* topic, size_t depth, Receiver* receiver) {
    auto info = binding(static_cast<Message*>(nullptr));
    return subscribe_typed(node, topic, depth, *info.type, info.create, receiver,
        [](void* ptr, std::shared_ptr<void> msg) {
            (static_cast<Receiver*>(ptr)->*Handler)(std::static_pointer_cast<Message>(msg));
        });
}
#else
#ifdef S10_HUMBLE
SubscriptionPtr subscribe_typed(s10::Node& node, const std::string& topic, size_t depth,
    const rosidl_message_type_support_t& type, std::shared_ptr<void> (*create)(),
    std::function<void(std::shared_ptr<void>)> callback);
#endif

template<class Message, auto Handler, class Receiver>
SubscriptionPtr subscribe(Node& node, const char* topic, size_t depth, Receiver* receiver) {
    auto callback = [receiver](std::shared_ptr<Message> msg) { (receiver->*Handler)(msg); };
#ifdef S10_HUMBLE
    return subscribe_typed(node, topic, depth,
        *rosidl_typesupport_cpp::get_message_type_support_handle<Message>(),
        []() -> std::shared_ptr<void> { return std::make_shared<Message>(); },
        [callback](std::shared_ptr<void> msg) { callback(std::static_pointer_cast<Message>(msg)); });
#else
    return node.create_subscription<Message>(topic, depth, std::move(callback));
#endif
}
#endif
}  // namespace s10
