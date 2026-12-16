#pragma once

#ifndef S10_RCL
#include <functional>
#endif
#include <memory>
#include "s10/message_types.hpp"

#include "ros.hpp"

namespace s10 {
#ifdef S10_RCL
class Publisher;
struct CommandPublisher {
    std::shared_ptr<Publisher> handle;
    void operator()(const s10::msg::JointsDataCmd&) const;
};
#else
using CommandPublisher = std::function<void(const s10::msg::JointsDataCmd&)>;
#endif
CommandPublisher command_publisher(s10::Node& node);
}  // namespace s10
