#pragma once

#include <rcl/context.h>
#include <signal.h>

namespace s10 {
// Keep the native lifecycle independent of the node's shared ownership.
// A stopped context can still have a node waiting to release its handle.
class RclContext {
    struct sigaction previous_int{}, previous_term{};
    bool initialized = false, logging = false, interrupt = false, terminate = false;
public:
    rcl_context_t handle = rcl_get_zero_initialized_context();
    RclContext() = default;
    RclContext(const RclContext&) = delete;
    RclContext& operator=(const RclContext&) = delete;
    ~RclContext();
    void start();
    void stop();
    static void deactivate() noexcept;
};
bool running();
}  // namespace s10
