#include "runtime.hpp"
#include "check.hpp"
#include <rcl/init.h>
#include <rcl/logging.h>
#if !defined(__GNUC__)
#include <atomic>
#endif

namespace s10 {
namespace {
// The main thread owns initialization and teardown. A signal only sets a
// lock-free flag. Both loops check it, and the RCL wait is bounded to 20 ms.
#if defined(__GNUC__)
// These operations match the relaxed signal access and sequentially
// consistent lifecycle stores used by std::atomic<bool>. Never use a
// non-lock-free primitive in the signal handler.
bool active = false;
static_assert(__atomic_always_lock_free(sizeof(active), &active));
void request_stop(int) { __atomic_store_n(&active, false, __ATOMIC_RELAXED); }
void set_running(bool value) { __atomic_store_n(&active, value, __ATOMIC_SEQ_CST); }
bool is_running() { return __atomic_load_n(&active, __ATOMIC_RELAXED); }
#else
std::atomic<bool> active{false};
static_assert(std::atomic<bool>::is_always_lock_free);
void request_stop(int) { active.store(false, std::memory_order_relaxed); }
void set_running(bool value) { active = value; }
bool is_running() { return active.load(std::memory_order_relaxed); }
#endif
}  // namespace

bool running() { return is_running(); }
void RclContext::deactivate() noexcept { set_running(false); }

void RclContext::start() {
    auto opts = rcl_get_zero_initialized_init_options();
    auto allocator = rcl_get_default_allocator();
    check_rcl(rcl_init_options_init(&opts, allocator));
    auto rc = rcl_init(0, nullptr, &opts, &handle);
    (void)!rcl_init_options_fini(&opts);
    check_rcl(rc);
    initialized = true;
    check_rcl(rcl_logging_configure(&handle.global_arguments, &allocator));
    logging = true;
    struct sigaction action{};
    action.sa_handler = request_stop;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    set_running(true);
    interrupt = sigaction(SIGINT, &action, &previous_int) == 0;
    terminate = sigaction(SIGTERM, &action, &previous_term) == 0;
    if (!interrupt || !terminate) throw_error("Cannot install ROS signal handlers");
}

void RclContext::stop() {
    if (interrupt) sigaction(SIGINT, &previous_int, nullptr);
    if (terminate) sigaction(SIGTERM, &previous_term, nullptr);
    interrupt = terminate = false;
    if (initialized && rcl_context_is_valid(&handle)) (void)!rcl_shutdown(&handle);
    if (logging) (void)!rcl_logging_fini();
    logging = false;
}

RclContext::~RclContext() {
    stop();
    if (initialized) (void)!rcl_context_fini(&handle);
}
}  // namespace s10
