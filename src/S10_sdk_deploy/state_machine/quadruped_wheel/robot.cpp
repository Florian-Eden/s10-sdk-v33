#include "hardware/s10_interface.hpp"

namespace qw {
std::shared_ptr<RobotInterface> make_s10() {
    return std::make_shared<S10Interface>("S10");
}
}  // namespace qw
