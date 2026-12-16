#include "events.hpp"
#include "check.hpp"
#include <rcl/error_handling.h>
#include <rcutils/logging_macros.h>

#include "qos_name.hpp"
namespace s10 {
double seconds(int32_t sec, uint32_t nanosec) {
    if (sec < 0) throw_error("cannot store a negative time point in rclcpp::Time");
    const int64_t ticks = int64_t(sec) * 1000000000 + nanosec;
    return static_cast<double>(ticks) / 1e9;
}

void Event::reset() {
    if (topic) (void)!rcl_event_fini(&handle);
    handle = rcl_get_zero_initialized_event();
    topic = nullptr;
}
void Event::init(rcl_ret_t ret, const char* name, bool pub) {
    if (ret == RCL_RET_UNSUPPORTED) {
        rcl_reset_error();
        return;
    }
    check_rcl(ret);
    topic = name;
    publisher = pub;
}
void Event::observe(const rcl_publisher_t& pub) {
    init(rcl_publisher_event_init(&handle, &pub, RCL_PUBLISHER_OFFERED_INCOMPATIBLE_QOS),
         rcl_publisher_get_topic_name(&pub), true);
}
void Event::observe(const rcl_subscription_t& sub) {
    init(rcl_subscription_event_init(&handle, &sub, RCL_SUBSCRIPTION_REQUESTED_INCOMPATIBLE_QOS),
         rcl_subscription_get_topic_name(&sub), false);
}
void Event::add(rcl_wait_set_t& wait) {
    if (topic) check_rcl(rcl_wait_set_add_event(&wait, &handle, &index));
}
void Event::dispatch(rcl_wait_set_t& wait) {
    if (!topic || !wait.events[index]) return;
    rmw_qos_incompatible_event_status_t status{};
    auto ret = rcl_take_event(&handle, &status);
    if (ret == RCL_RET_EVENT_TAKE_FAILED) return;
    check_rcl(ret);
    auto policy = rclcpp::qos_policy_name_from_kind(status.last_policy_kind);
    RCUTILS_LOG_WARN_NAMED("rl_deploy",
        "New %s discovered on topic '%s', %s incompatible QoS. "
        "No messages will be sent to it. Last incompatible policy: %s",
        publisher ? "subscription" : "publisher", topic,
        publisher ? "requesting" : "offering", policy.c_str());
}
}  // namespace s10
