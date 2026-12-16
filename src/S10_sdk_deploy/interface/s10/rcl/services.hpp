#pragma once

#include <rcl/rcl.h>
#include "events.hpp"

struct rcl_interfaces__msg__Parameter__Sequence;

namespace s10 {
// ROS services provided by a default Humble node with no application parameters.
class Services {
    rcl_node_t& node;
    rcl_service_t services[6]{};
    rcl_publisher_t publisher{};
    rcl_subscription_t events{}, clock{};
    Event published, requested, time_event;
    size_t events_index{}, clock_index{};
    rcl_clock_t time{};
    bool use_sim_time = false, declared = false;
    void stop_clock();
    void init_services();
    void take_request(size_t i);
    void on_event();
    void publish(int id, bool created, const rcl_interfaces__msg__Parameter__Sequence* changes = nullptr);
    void update_clock(bool enabled);
public:
    explicit Services(rcl_node_t& n) : node(n) {}
    Services(const Services&) = delete;
    ~Services();
    void start();
    void add(rcl_wait_set_t& wait);
    void dispatch(rcl_wait_set_t& wait);
};
}  // namespace s10
