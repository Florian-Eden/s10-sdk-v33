#include "components.h"
#include "safe_controller.hpp"

namespace qw {
std::shared_ptr<SafeController> make_monitor(const ControllerData& data) {
    auto monitor = std::make_shared<SafeController>(QuadrupedWheel, "");
    monitor->SetRobotDataSource(data.ri_ptr);
    monitor->SetUserCommandDataSource(data.uc_ptr);
    return monitor;
}
void start_monitor(SafeController& monitor) { monitor.Start(); }
void stop_monitor(SafeController& monitor) { monitor.Stop(); }
}  // namespace qw
