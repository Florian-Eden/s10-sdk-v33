#include "hardware/s10_interface.hpp"

S10Interface::~S10Interface() = default;

void S10Interface::SetJointCommand(JointMatrix input) {
    s10::publish_joints(joint_cmd_pub_, dof_num_, joint_config_, joint_dir_, input, true);
}
