#include "rcl_node.hpp"
#include "context.hpp"
#include "runtime.hpp"
#include "../ros.hpp"

namespace s10 {
namespace {
std::shared_ptr<RclContext> current;
}  // namespace

void init() {
    if (current) throw_error("ROS context already initialized");
    auto session = std::make_shared<RclContext>();
    try {
        session->start();
    } catch (...) {
        RclContext::deactivate();
        throw;
    }
    current = std::move(session);
}

void shutdown() {
    RclContext::deactivate();
    if (current) current->stop();
    current.reset();
}

std::shared_ptr<rcl_context_t> default_context() {
    if (!current) throw_error("ROS context is not initialized");
    // Keep the backing storage alive until the final node is destroyed.
    return {current, &current->handle};
}

Node::Node(std::shared_ptr<rcl_context_t> c) : context(std::move(c)) {
    auto options = rcl_node_get_default_options();
    auto rc = rcl_node_init(&handle, "rl_deploy", "", context.get(), &options);
    (void)!rcl_node_options_fini(&options);
    check_rcl(rc);
    rc = rcl_wait_set_init(&wait, 7, 0, 0, 0, 6, 9, context.get(), rcl_get_default_allocator());
    if (rc != RCL_RET_OK) {
        (void)!rcl_node_fini(&handle);
        check_rcl(rc);
    }
    try {
        services = std::make_unique<Services>(handle);
        services->start();
    } catch (...) {
        services.reset();
        (void)!rcl_wait_set_fini(&wait);
        (void)!rcl_node_fini(&handle);
        throw;
    }
}

Node::~Node() {
    services.reset();
    (void)!rcl_wait_set_fini(&wait);
    (void)!rcl_node_fini(&handle);
}

std::shared_ptr<Node> make_node() {
    return std::make_shared<Node>(default_context());
}

void spin(const std::shared_ptr<Node>& node) {
    while (running()) node->dispatch(20000000);
}
void spin_some(const std::shared_ptr<Node>& node) { node->dispatch(0); }
}  // namespace s10
