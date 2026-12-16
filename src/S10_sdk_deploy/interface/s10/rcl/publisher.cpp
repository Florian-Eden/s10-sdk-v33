#include "drdds/msg/joints_data_cmd.h"
#include "../publisher.hpp"
#include "rcl_node.hpp"

namespace s10 {
class Publisher {
    std::shared_ptr<Node> owner;
    rcl_publisher_t pub = rcl_get_zero_initialized_publisher();
public:
    explicit Publisher(Node& node) : owner(node.shared_from_this()) {
        auto opts = rcl_publisher_get_default_options();
        opts.qos.depth = 10;
        auto ts = ROSIDL_GET_MSG_TYPE_SUPPORT(drdds, msg, JointsDataCmd);
        check_rcl(rcl_publisher_init(&pub,&owner->handle,ts,"/JOINTS_CMD",&opts));
        try { owner->command_event.observe(pub); }
        catch (...) { (void)!rcl_publisher_fini(&pub, &owner->handle); throw; }
    }
    ~Publisher() {
        owner->command_event.reset();
        (void)!rcl_publisher_fini(&pub, &owner->handle);
    }
    void publish(const s10::msg::JointsDataCmd& msg) {
        auto status = rcl_publish(&pub, &msg, nullptr);
        if (status == RCL_RET_PUBLISHER_INVALID && !rcl_context_is_valid(owner->context.get())) {
            rcl_reset_error();
            return;
        }
        check_rcl(status);
    }
};
CommandPublisher command_publisher(Node& node) {
    return {std::make_shared<Publisher>(node)};
}
void CommandPublisher::operator()(const s10::msg::JointsDataCmd& msg) const {
    handle->publish(msg);
}
}  // namespace s10
