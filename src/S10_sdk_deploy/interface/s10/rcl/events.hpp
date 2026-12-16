#pragma once
#include <rcl/event.h>
#include <rcl/wait.h>

namespace s10 {
class Event {
    rcl_event_t handle = rcl_get_zero_initialized_event();
    const char* topic = nullptr;
    bool publisher = false;
    size_t index = 0;
    void init(rcl_ret_t ret, const char* name, bool pub);
public:
    Event() = default;
    Event(const Event&) = delete;
    ~Event() { reset(); }
    void reset();
    void observe(const rcl_publisher_t&);
    void observe(const rcl_subscription_t&);
    void add(rcl_wait_set_t&);
    void dispatch(rcl_wait_set_t&);
};
}  // namespace s10
