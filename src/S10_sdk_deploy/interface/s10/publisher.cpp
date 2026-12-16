#ifdef S10_HUMBLE
#include "drdds/msg/detail/joints_data_cmd__struct.hpp"
#include "drdds/msg/detail/joints_data_cmd__type_support.hpp"
#else
#include "drdds/msg/joints_data_cmd.hpp"
#endif
#include "publisher.hpp"
#ifdef S10_HUMBLE
#include "node_access.hpp"
#include <rclcpp/publisher_base.hpp>
#include <rclcpp/exceptions.hpp>
#include <rosidl_typesupport_cpp/message_type_support.hpp>
#include <tracetools/tracetools.h>

namespace s10 {
namespace {
// The only publisher in S10 uses inter-process delivery, a fixed topic,
// KEEP_LAST(10), no overrides, a default allocator and the default QoS events.
class JointPublisher final : public rclcpp::PublisherBase {
    static rcl_publisher_options_t options() {
        auto opts = rcl_publisher_get_default_options();
        opts.qos = rclcpp::QoS(10).get_rmw_qos_profile();
        return opts;
    }

public:
    explicit JointPublisher(rclcpp::Node& node)
        : PublisherBase(node_base(node), "/JOINTS_CMD",
            *rosidl_typesupport_cpp::get_message_type_support_handle<drdds::msg::JointsDataCmd>(),
            options()) {
        try {
            add_event_handler([this](rclcpp::QOSOfferedIncompatibleQoSInfo& info) {
                default_incompatible_qos_callback(info);
            }, RCL_PUBLISHER_OFFERED_INCOMPATIBLE_QOS);
        } catch (const rclcpp::UnsupportedEventTypeException&) {
            // The middleware may not implement this event.
        }
    }

    void publish(const drdds::msg::JointsDataCmd& msg) const {
        TRACEPOINT(rclcpp_publish, nullptr, static_cast<const void*>(&msg));
        auto* handle = publisher_handle_.get();
        auto status = rcl_publish(handle, &msg, nullptr);
        if (status == RCL_RET_OK) return;
        if (status == RCL_RET_PUBLISHER_INVALID && rcl_publisher_is_valid_except_context(handle)) {
            auto* context = rcl_publisher_get_context(handle);
            if (context && !rcl_context_is_valid(context)) {
                rcl_reset_error();
                return;
            }
        }
        rclcpp::exceptions::throw_from_rcl_error(status, "failed to publish message");
    }
};
}

CommandPublisher command_publisher(rclcpp::Node& node) {
    auto pub = std::make_shared<JointPublisher>(node);
    attach(node, pub);
    return [pub](const drdds::msg::JointsDataCmd& msg) { pub->publish(msg); };
}
}  // namespace s10
#else
#include <rclcpp/node.hpp>
namespace s10 {
CommandPublisher command_publisher(rclcpp::Node& node) {
    auto pub = node.create_publisher<drdds::msg::JointsDataCmd>("/JOINTS_CMD", 10);
    return [pub](const drdds::msg::JointsDataCmd& msg) { pub->publish(msg); };
}
}  // namespace s10
#endif
