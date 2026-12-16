#include "user_command_interface.h"
using namespace interface;
#include "gamepad_interface.hpp"
#include "udp_server.hpp"

namespace qw {
std::shared_ptr<UserCommandInterface> make_gamepad(RobotName name, std::shared_ptr<UdpServer>& server) {
    auto input = std::make_shared<GamepadInterface>(name);
    server = std::make_shared<UdpServer>(input);
    return input;
}
}  // namespace qw
