#include "hardware/dds_interface.hpp"

DdsInterface::~DdsInterface() {
    delete[] pos_offset_;
    delete[] joint_dir_;
    delete[] data_updated_;
    delete[] joint_config_;
    delete[] control_word;
}

void DdsInterface::ResetJointError() {
    s10::reset_joints(joint_cmd_pub_, dof_num_, control_word);
}

void DdsInterface::SetJointCommand(JointMatrix input) {
    joint_cmd_ = input;
    s10::publish_joints(joint_cmd_pub_, dof_num_, joint_config_, joint_dir_, input, false);
}
