#pragma once

#include <rcl/rcl.h>
#include <rcl/error_handling.h>
#include <memory>
#include "services.hpp"
#include <vector>
#include "check.hpp"

namespace s10 {
class Subscription;

class Node : public std::enable_shared_from_this<Node> {
public:
    std::shared_ptr<rcl_context_t> context;
    rcl_node_t handle = rcl_get_zero_initialized_node();
    rcl_wait_set_t wait = rcl_get_zero_initialized_wait_set();
    std::vector<std::weak_ptr<Subscription>> subscriptions;
    std::unique_ptr<Services> services;
    Event command_event;
    explicit Node(std::shared_ptr<rcl_context_t> c);
    ~Node();
    void dispatch(int64_t timeout);
};
class Subscription {
public:
    rcl_subscription_t handle = rcl_get_zero_initialized_subscription();
    std::shared_ptr<Node> node;
    Event event;
    std::shared_ptr<void> (*create)();
    void* target;
    void (*callback)(void*, std::shared_ptr<void>);
    explicit Subscription(Node& owner) : node(owner.shared_from_this()) {}
    ~Subscription();
};
}  // namespace s10
