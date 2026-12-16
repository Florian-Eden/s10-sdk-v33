#include "services.hpp"
#include "check.hpp"
#include <rcl/error_handling.h>
#include <stdexcept>
#include "message.hpp"
#include <initializer_list>
#include <cstring>
#include <rcl_interfaces/msg/parameter_event.h>
#include <rosgraph_msgs/msg/clock.h>
#include <rosidl_runtime_c/string_functions.h>
#include <rmw/qos_profiles.h>

namespace s10 {
[[noreturn]] void throw_error(const char* reason) { throw std::runtime_error(reason); }
[[noreturn]] void throw_error() {
    auto error = rcl_get_error_string();
    rcl_reset_error();
    throw std::runtime_error(error.str);
}

void Services::start() {
    auto allocator = rcl_get_default_allocator();
    check_rcl(rcl_clock_init(RCL_ROS_TIME, &time, &allocator));
    auto pub = rcl_publisher_get_default_options();
    auto sub = rcl_subscription_get_default_options();
    pub.qos = sub.qos = rmw_qos_profile_parameter_events;
    auto type = ROSIDL_GET_MSG_TYPE_SUPPORT(rcl_interfaces, msg, ParameterEvent);
    check_rcl(rcl_publisher_init(&publisher, &node, type, "/parameter_events", &pub));
    published.observe(publisher);
    init_services();
    for (int id : {8, 5, 6, 4, 7}) publish(id, true);
    check_rcl(rcl_subscription_init(&events, &node, type, "/parameter_events", &sub));
    requested.observe(events);
}
void Services::stop_clock() {
    if (!clock.impl) return;
    time_event.reset();
    (void)!rcl_subscription_fini(&clock, &node);
    clock = rcl_get_zero_initialized_subscription();
}
Services::~Services() {
    stop_clock();
    requested.reset();
    published.reset();
    if (events.impl) (void)!rcl_subscription_fini(&events, &node);
    if (publisher.impl) (void)!rcl_publisher_fini(&publisher, &node);
    for (auto& s : services) if (s.impl) (void)!rcl_service_fini(&s, &node);
    if (rcl_clock_valid(&time)) (void)!rcl_clock_fini(&time);
}
void Services::update_clock(bool enabled) {
    if (enabled == bool(clock.impl)) return;
    if (!enabled) {
        stop_clock();
        check_rcl(rcl_disable_ros_time_override(&time));
        return;
    }
    check_rcl(rcl_enable_ros_time_override(&time));
    if (!declared) {
        declared = true;
        for (int id : {1, 2, 0, 3}) publish(id, true);
    }
    auto sub = rcl_subscription_get_default_options();
    sub.qos.depth = 1;
    sub.qos.reliability = RMW_QOS_POLICY_RELIABILITY_BEST_EFFORT;
    check_rcl(rcl_subscription_init(&clock, &node,
        ROSIDL_GET_MSG_TYPE_SUPPORT(rosgraph_msgs, msg, Clock), "/clock", &sub));
    time_event.observe(clock);
}
void Services::on_event() {
    Message<rcl_interfaces__msg__ParameterEvent, rcl_interfaces__msg__ParameterEvent__destroy>
        msg(rcl_interfaces__msg__ParameterEvent__create());
    auto rc = rcl_take(&events, msg.get(), nullptr, nullptr);
    if (rc == RCL_RET_SUBSCRIPTION_TAKE_FAILED) return;
    check_rcl(rc);
    if (strcmp(msg->node.data, rcl_node_get_fully_qualified_name(&node))) return;
    for (auto seq : {msg->new_parameters, msg->changed_parameters}) {
        for (size_t i = 0; i < seq.size; ++i) {
            auto& param = seq.data[i];
            if (!strcmp(param.name.data, "use_sim_time") && param.value.type == 1)
                update_clock(param.value.bool_value);
        }
    }
}
void Services::add(rcl_wait_set_t& wait) {
    for (auto& s : services) check_rcl(rcl_wait_set_add_service(&wait, &s, nullptr));
    check_rcl(rcl_wait_set_add_subscription(&wait, &events, &events_index));
    if (clock.impl) check_rcl(rcl_wait_set_add_subscription(&wait, &clock, &clock_index));
    published.add(wait);
    requested.add(wait);
    time_event.add(wait);
}
void Services::dispatch(rcl_wait_set_t& wait) {
    published.dispatch(wait);
    requested.dispatch(wait);
    time_event.dispatch(wait);
    if (clock.impl && wait.subscriptions[clock_index]) {
        rosgraph_msgs__msg__Clock value{};
        auto rc = rcl_take(&clock, &value, nullptr, nullptr);
        if (rc != RCL_RET_SUBSCRIPTION_TAKE_FAILED) {
            check_rcl(rc);
            auto ns = int64_t(value.clock.sec) * 1000000000 + value.clock.nanosec;
            check_rcl(rcl_set_ros_time_override(&time, ns));
        }
    }
    for (size_t i = 0; i < 6; ++i) if (wait.services[i]) take_request(i);
    if (wait.subscriptions[events_index]) on_event();
}
}  // namespace s10
