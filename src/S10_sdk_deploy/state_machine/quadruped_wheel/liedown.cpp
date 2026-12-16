#include "components.h"
#include "liedown_state.hpp"

namespace qw {
std::shared_ptr<StateBase> make_liedown(RobotName name, const std::shared_ptr<ControllerData>& data) {
    return std::make_shared<LieDownState>(name, "liedown_state", data);
}
}  // namespace qw
