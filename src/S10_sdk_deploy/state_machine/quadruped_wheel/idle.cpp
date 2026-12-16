#include "components.h"
#include "idle_state.hpp"

namespace qw {
std::shared_ptr<StateBase> make_idle(RobotName name, const std::shared_ptr<ControllerData>& data) {
    return std::make_shared<IdleState>(name, "idle_state", data);
}
}  // namespace qw
