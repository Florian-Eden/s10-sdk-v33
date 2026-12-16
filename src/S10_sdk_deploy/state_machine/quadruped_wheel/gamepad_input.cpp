#include <chrono>
#include "user_command_interface.h"
using namespace interface;
#include "gamepad_interface.hpp"

void GamepadInterface::Handle_Steer(const s10::GamepadItems& items, std::string& res, const CmdInfo& cmd_info) {
    if (!items.has_x || !items.has_y) {
        res = buildResponse(cmd_info, 2, "Missing fields");
        return;
    }

    if (items.x) usr_cmd_->forward_vel_scale = *items.x;
    if (items.y) usr_cmd_->side_vel_scale = *items.y;
    if (items.yaw) usr_cmd_->turnning_vel_scale = *items.yaw;

    s10::cout << "[CMD] Steer from " << cmd_info.ip
              << " X=" << usr_cmd_->forward_vel_scale
              << " Y=" << usr_cmd_->side_vel_scale
              << " Yaw=" << usr_cmd_->turnning_vel_scale << s10::endl;

    static std::string LastPerIp = "";
    static int64_t LastPerTime = 0;
    auto now = std::chrono::steady_clock::now();
    auto timestamp = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();

    if (LastPerIp == "" || LastPerIp == cmd_info.ip) {
        LastPerIp = cmd_info.ip;
        LastPerTime = timestamp;
    } else if (timestamp - LastPerTime > 2) {
        LastPerIp = cmd_info.ip;
        LastPerTime = timestamp;
    } else {
        s10::cout << "IP Conflict" << s10::endl;
        res = buildResponse(cmd_info, 4, "IP Conflict");
        return;
    }
}

void GamepadInterface::Handle_Key(const s10::GamepadItems& items, std::string& res, const CmdInfo& cmd_info) {
    if (items.keys) {
        s10::cout << "[CMD] Key from " << cmd_info.ip << " keys=[";
        for (size_t i = 0; i < items.keys->size(); i++) {
            if (i > 0) s10::cout << ",";
            s10::cout << (*items.keys)[i];
        }
        s10::cout << "]" << s10::endl;

        for (const auto& keyStr : *items.keys) {
            if (const auto code = gamepad_key(keyStr, false); code != KeyCode::UNKNOWN) {
                switch (code) {
                    case KeyCode::L1:
                        if (msfb_->GetCurrentState() == RobotMotionState::WaitingForStand
                            || msfb_->GetCurrentState() == RobotMotionState::LieDown) {
                            usr_cmd_->target_mode = uint8_t(RobotMotionState::StandingUp);
                            s10::cout << "[MODE] Standing Up\n";
                        }
                        break;
                    case KeyCode::L2:
                        if (msfb_->GetCurrentState() == RobotMotionState::StandingUp) {
                            usr_cmd_->target_mode = uint8_t(RobotMotionState::RLControlMode);
                            s10::cout << "[MODE] RL Control\n";
                        }
                        break;
                    case KeyCode::R1:
                        if (msfb_->GetCurrentState() == RobotMotionState::StandingUp
                            || msfb_->GetCurrentState() == RobotMotionState::RLControlMode) {
                            usr_cmd_->target_mode = uint8_t(RobotMotionState::LieDown);
                            s10::cout << "[MODE] Lie Down\n";
                        }
                        break;
                    case KeyCode::R2:
                        usr_cmd_->target_mode = uint8_t(RobotMotionState::JointDamping);
                        s10::cout << "[MODE] Joint Damping\n";
                        break;
                    default:
                        break;
                }
            }
        }
    }
    res = buildResponse(cmd_info, 0);
}
