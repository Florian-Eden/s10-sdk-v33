#include "components.h"
#include "rl_control_state.hpp"

namespace qw {
std::shared_ptr<StateBase> make_rl(RobotName name, const std::shared_ptr<ControllerData>& data) {
    return std::make_shared<RLControlState>(name, "rl_control", data);
}
}  // namespace qw
