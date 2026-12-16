#include "components.h"
#include "standup_state.hpp"

namespace qw {
std::shared_ptr<StateBase> make_standup(RobotName name, const std::shared_ptr<ControllerData>& data) {
    return std::make_shared<StandUpState>(name, "standup_state", data);
}
}  // namespace qw
