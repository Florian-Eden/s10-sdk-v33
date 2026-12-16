#ifdef S10_RCL
#include "std_msgs/msg/detail/string__struct.h"
#elif defined(S10_HUMBLE)
#include "std_msgs/msg/detail/string__struct.hpp"
#include "std_msgs/msg/detail/string__type_support.hpp"
#else
#include "std_msgs/msg/string.hpp"
#endif
#include "dds_command_interface.hpp"

void DdsCommandInterface::Start() {
    if (!node_) {
        s10::cerr << "[DDS] Error: node not set! Call SetNode() first." << s10::endl;
        return;
    }

    subscribe_steer();

    // 订阅 /GAMEPAD_KEY 话题（按键），参考 basic_server 发出端
    key_sub_ = s10::subscribe<s10::msg::String, &DdsCommandInterface::KeyCallback>(*node_,
        "/GAMEPAD_KEY", 10, this);

    s10::cout << "\n╔════════════════════════════════════════════════╗\n"
              << "║              DDS COMMAND INTERFACE              ║\n"
              << "╚════════════════════════════════════════════════╝\n"
              << "  Topics:\n"
              << "    /STEER      → x=Forward, y=Side, yaw=Yaw\n"
              << "    /GAMEPAD_KEY → key name string\n"
              << "  Keys: L1=Stand  L2=RL Ctrl  R1=Lie Down  R2=Damping\n"
              << "\n";
}

void DdsCommandInterface::KeyCallback(const std::shared_ptr<s10::msg::String> msg) {
    std::lock_guard<std::mutex> lock(cmd_mutex_);
#ifdef S10_RCL
    const std::string keyStr(msg->data.data, msg->data.size);
#else
    const std::string& keyStr = msg->data;
#endif
    s10::cout << "[DDS] Key: " << keyStr << s10::endl;

    if (const auto code = gamepad_key(keyStr, true); code != KeyCode::UNKNOWN) {
        switch (code) {
            case KeyCode::L1:
                if (msfb_->GetCurrentState() == RobotMotionState::WaitingForStand
                    || msfb_->GetCurrentState() == RobotMotionState::LieDown) {
                    usr_cmd_->target_mode = uint8_t(RobotMotionState::StandingUp);
                    s10::cout << "[DDS][MODE] Standing Up" << s10::endl;
                }
                break;
            case KeyCode::L2:
                if (msfb_->GetCurrentState() == RobotMotionState::StandingUp) {
                    usr_cmd_->target_mode = uint8_t(RobotMotionState::RLControlMode);
                    s10::cout << "[DDS][MODE] RL Control" << s10::endl;
                }
                break;
            case KeyCode::R1:
                if (msfb_->GetCurrentState() == RobotMotionState::StandingUp
                    || msfb_->GetCurrentState() == RobotMotionState::RLControlMode) {
                    usr_cmd_->target_mode = uint8_t(RobotMotionState::LieDown);
                    s10::cout << "[DDS][MODE] Lie Down" << s10::endl;
                }
                break;
            case KeyCode::R2:
                usr_cmd_->target_mode = uint8_t(RobotMotionState::JointDamping);
                s10::cout << "[DDS][MODE] Joint Damping" << s10::endl;
                break;
            default:
                break;
        }
    }
}

namespace qw {
std::shared_ptr<UserCommandInterface> make_dds(RobotName name) {
    return std::make_shared<DdsCommandInterface>(name);
}

void set_dds_node(const std::shared_ptr<UserCommandInterface>& input, std::shared_ptr<s10::Node> node) {
    if (auto dds = std::dynamic_pointer_cast<DdsCommandInterface>(input)) {
        dds->SetNode(node);
    }
}
}  // namespace qw
