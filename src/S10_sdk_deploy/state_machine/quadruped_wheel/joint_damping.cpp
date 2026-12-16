#include "components.h"
#include "joint_damping_state.hpp"

namespace qw {
std::shared_ptr<StateBase> make_joint_damping(RobotName name, const std::shared_ptr<ControllerData>& data) {
    return std::make_shared<JointDampingState>(name, "joint_damping", data);
}
}  // namespace qw
