#include "../subscription.hpp"
#include "rcl_node.hpp"
#include <array>

namespace s10 {
Subscription::~Subscription() {
    event.reset();
    if (handle.impl) (void)!rcl_subscription_fini(&handle, &node->handle);
}

SubscriptionPtr subscribe_typed(Node& node, const char* topic, size_t depth,
        const rosidl_message_type_support_t& type, std::shared_ptr<void> (*create)(),
        void* target, void (*callback)(void*, std::shared_ptr<void>)) {
    auto sub = std::make_shared<Subscription>(node);
    auto opts = rcl_subscription_get_default_options();
    opts.qos.depth = depth;
    check_rcl(rcl_subscription_init(&sub->handle, &node.handle, &type, topic, &opts));
    sub->event.observe(sub->handle);
    sub->create = create;
    sub->target = target;
    sub->callback = callback;
    node.subscriptions.emplace_back(sub);
    return sub;
}
void Node::dispatch(int64_t timeout) {
    std::array<SubscriptionPtr, 5> active;
    size_t count = 0;
    check_rcl(rcl_wait_set_clear(&wait));
    for (auto& w : subscriptions) {
        auto sub = w.lock();
        if (sub) {
            check_rcl(rcl_wait_set_add_subscription(&wait, &sub->handle, nullptr));
            sub->event.add(wait);
            active.at(count++) = std::move(sub);
        }
    }
    command_event.add(wait);
    services->add(wait);
    auto ret = rcl_wait(&wait, timeout);
    if (ret == RCL_RET_TIMEOUT || !rcl_context_is_valid(context.get())) return;
    check_rcl(ret);
    command_event.dispatch(wait);
    services->dispatch(wait);
    for (size_t i=0; i<count; ++i) {
        active[i]->event.dispatch(wait);
        if (!wait.subscriptions[i]) continue;
        auto msg = active[i]->create();
        ret = rcl_take(&active[i]->handle, msg.get(), nullptr, nullptr);
        if (ret == RCL_RET_SUBSCRIPTION_TAKE_FAILED) continue;
        check_rcl(ret);
        active[i]->callback(active[i]->target, std::move(msg));
    }
}
}  // namespace s10
