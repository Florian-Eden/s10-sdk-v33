#include <memory>
#include "keyboard_interface.hpp"

namespace qw {
std::shared_ptr<UserCommandInterface> make_keyboard(RobotName name) {
    return std::make_shared<KeyboardInterface>(name);
}
}  // namespace qw
