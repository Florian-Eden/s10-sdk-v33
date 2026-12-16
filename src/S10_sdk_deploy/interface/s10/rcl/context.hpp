#pragma once
#include <memory>
#include <rcl/context.h>

namespace s10 {
std::shared_ptr<rcl_context_t> default_context();
}
