#ifdef S10_RCL
#include "drdds/msg/detail/joints_data_cmd__struct.h"
#elif defined(S10_HUMBLE)
#include "drdds/msg/detail/joints_data_cmd__struct.hpp"
#include "drdds/msg/detail/joints_data_cmd__type_support.hpp"
#else
#include "drdds/msg/joints_data_cmd.hpp"
#endif
#include "s10/joint_command.hpp"
#include "dds_types.h"

namespace s10 {
void reset_joints(const CommandPublisher& publish, int count, const uint16_t* words) {
    auto msg = s10::msg::JointsDataCmd();
    for (int j = 0; j < 4; ++j) {
        for (int i = 0; i < count; ++i) {
            auto& joint = msg.data.joints_data[i];
            joint.position = joint.velocity = joint.torque = joint.kp = joint.kd = 0;
            joint.control_word = words[j];
        }
        s10::cout << "ResetJointError publish!! \n" << s10::endl;
        publish(msg);
        usleep(10 * 1000);
    }
}

void publish_joints(const CommandPublisher& publish, int count, const JointConfig* config,
                    const float* direction, const types::JointMatrix& input, bool wheels) {
    auto msg = s10::msg::JointsDataCmd();
    for (int i = 0; i < count; ++i) {
        auto& joint = msg.data.joints_data[i];
        joint.position = (input(i, 1) - config[i].offset) * config[i].dir;
        joint.velocity = input(i, 3) * direction[i];
        joint.torque = input(i, 4) * direction[i];
        joint.kp = wheels && i % 4 == 3 ? 0.f : input(i, 0);
        joint.kd = input(i, 2);
        joint.control_word = dds::kIndexMotorControl;
    }
    if (!wheels) s10::cout << "SetJointCommand publish!! \n" << s10::endl;
    publish(msg);
}
}  // namespace s10
