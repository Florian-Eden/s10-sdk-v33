/**
 * @file dds_command_interface.hpp
 * @brief DDS-based user command interface via ROS 2 topic subscription
 *        参考 basic_server 发出端，订阅 /STEER 和 /GAMEPAD_KEY 话题
 * @author DeepRobotics
 * @version 2.0
 * @date 2026-08-27
 *
 * @copyright Copyright (c) 2026  DeepRobotics
 *
 */
#pragma once

#include "user_command_interface.h"
#include "s10/message_types.hpp"

#include "s10/subscription.hpp"

#include <chrono>
#include <cstring>
#include <mutex>
#include <string>

using namespace interface;
using namespace types;

class DdsCommandInterface : public UserCommandInterface {
private:
    std::shared_ptr<s10::Node> node_;
    s10::SubscriptionPtr steer_sub_;
    s10::SubscriptionPtr key_sub_;

    std::mutex cmd_mutex_;

    void subscribe_steer();
    void SteerCallback(std::shared_ptr<s10::msg::Steer> msg);
    void KeyCallback(std::shared_ptr<s10::msg::String> msg);

public:
    DdsCommandInterface(RobotName robot_name) : UserCommandInterface(robot_name) {
        std::memset(usr_cmd_, 0, sizeof(UserCommand));
    }

    ~DdsCommandInterface() {
        Stop();
    }

    /**
     * @brief 设置 ROS 2 节点（需在 Start 前调用）
     * @param node  共享的 rclcpp 节点指针
     */
    void SetNode(std::shared_ptr<s10::Node> node) {
        node_ = node;
    }

    void Start() override;

    void Stop() override {
        if (steer_sub_) steer_sub_.reset();
        if (key_sub_) key_sub_.reset();
        usr_cmd_->forward_vel_scale = 0.0f;
        usr_cmd_->side_vel_scale = 0.0f;
        usr_cmd_->turnning_vel_scale = 0.0f;
    }

    UserCommand* GetUserCommand() override {
        return usr_cmd_;
    }
};
