#include "node_access.hpp"
#include "subscription.hpp"
#ifdef S10_HUMBLE
#include <rclcpp/subscription_base.hpp>
#include <rclcpp/subscription_options.hpp>
namespace s10 {
// S10 uses typed SharedPtr callbacks, default options and a single
// inter-process node. Share the executor adapter across the five types.
class HumbleSubscription final : public rclcpp::SubscriptionBase {
    using Create = std::shared_ptr<void> (*)();
    using Callback = std::function<void(std::shared_ptr<void>)>;
    Create create_;
    Callback callback_;

public:
    HumbleSubscription(rclcpp::Node& node, const std::string& topic, size_t depth,
                 const rosidl_message_type_support_t& type, Create create, Callback callback)
        : SubscriptionBase(node_base(node), type, topic,
                           rclcpp::SubscriptionOptions().to_rcl_subscription_options<void>(depth)),
          create_(create), callback_(std::move(callback)) {
        try {
            add_event_handler([this](rclcpp::QOSRequestedIncompatibleQoSInfo& info) {
                default_incompatible_qos_callback(info);
            }, RCL_SUBSCRIPTION_REQUESTED_INCOMPATIBLE_QOS);
        } catch (const rclcpp::UnsupportedEventTypeException&) {
            // Some RMW implementations do not expose this event.
        }
    }

    std::shared_ptr<void> create_message() override { return create_(); }
    void return_message(std::shared_ptr<void>& msg) override { msg.reset(); }
    void handle_message(std::shared_ptr<void>& msg, const rclcpp::MessageInfo&) override {
        callback_(msg);
    }
    void handle_loaned_message(void* msg, const rclcpp::MessageInfo&) override {
        callback_(std::shared_ptr<void>(msg, [](void*) {}));
    }
    std::shared_ptr<rclcpp::SerializedMessage> create_serialized_message() override {
        return std::make_shared<rclcpp::SerializedMessage>();
    }
    void return_serialized_message(std::shared_ptr<rclcpp::SerializedMessage>& msg) override {
        msg.reset();
    }
    void handle_serialized_message(const std::shared_ptr<rclcpp::SerializedMessage>&,
                                   const rclcpp::MessageInfo&) override {
        throw std::logic_error("S10 subscriptions require deserialized messages");
    }
};

SubscriptionPtr subscribe_typed(rclcpp::Node& node, const std::string& topic, size_t depth,
    const rosidl_message_type_support_t& type, std::shared_ptr<void> (*create)(),
    std::function<void(std::shared_ptr<void>)> callback) {
    auto sub = std::make_shared<HumbleSubscription>(node, topic, depth, type, create, std::move(callback));
    attach(node, sub);
    return sub;
}
}  // namespace s10
#endif
