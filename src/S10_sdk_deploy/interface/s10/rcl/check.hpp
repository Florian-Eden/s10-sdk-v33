#pragma once
#include <rcl/types.h>

namespace s10 {
[[noreturn]] void throw_error();
[[noreturn]] void throw_error(const char* reason);
inline void check_rcl(rcl_ret_t code) {
    if (code != RCL_RET_OK) throw_error();
}
}  // namespace s10
