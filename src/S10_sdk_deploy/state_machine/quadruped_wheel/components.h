#pragma once

#include "state_base.h"

class UdpServer;
class SafeController;

namespace qw {
std::shared_ptr<SafeController> make_monitor(const ControllerData& data);
void start_monitor(SafeController& monitor);
void stop_monitor(SafeController& monitor);
std::shared_ptr<UserCommandInterface> make_gamepad(RobotName name, std::shared_ptr<UdpServer>& server);
std::shared_ptr<UserCommandInterface> make_dds(RobotName name);
void set_dds_node(const std::shared_ptr<UserCommandInterface>& input, std::shared_ptr<s10::Node> node);
std::shared_ptr<RobotInterface> make_s10();
std::shared_ptr<StateBase> make_rl(RobotName name, const std::shared_ptr<ControllerData>& data);
std::shared_ptr<StateBase> make_idle(RobotName name, const std::shared_ptr<ControllerData>& data);
std::shared_ptr<StateBase> make_standup(RobotName name, const std::shared_ptr<ControllerData>& data);
std::shared_ptr<StateBase> make_joint_damping(RobotName name, const std::shared_ptr<ControllerData>& data);
std::shared_ptr<StateBase> make_liedown(RobotName name, const std::shared_ptr<ControllerData>& data);
std::shared_ptr<UserCommandInterface> make_keyboard(RobotName name);
}  // namespace qw
