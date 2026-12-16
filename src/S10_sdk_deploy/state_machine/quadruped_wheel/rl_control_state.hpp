/**
 * @file rl_control_state.hpp
 * @brief rl policy runnning state for quadruped-wheel robot
 * @author DeepRobotics
 * @version 1.0
 * @date 2025-11-07
 * 
 * @copyright Copyright (c) 2025  DeepRobotics
 * 
 */
#pragma once
#include <thread>
#include "state_base.h"
#include "policy_runner_base.hpp"
#include "robot_interface.h"
#include "user_command_interface.h"
#include <cstdlib>
#include "basic_function.hpp"

namespace qw {
    class RLControlState : public StateBase {
    private:
        RobotBasicState rbs_[2];
        std::atomic<int> rbs_write_index_{0};
        int getrbsReadIndex() const { return 1 - rbs_write_index_.load(std::memory_order_acquire); }

        int state_run_cnt_;

        std::shared_ptr<PolicyRunnerBase> policy_ptr_;

        std::thread run_policy_thread_;
        bool start_flag_ = true;

        float policy_cost_time_ = 1;

        MatXf acc_rot = MatXf::Zero(20, 3);
        int acc_rot_count = 0;

        void UpdateRobotObservation();

        void PolicyRunner();

    public:
        RLControlState(const RobotName &robot_name, const std::string &state_name,
                       const std::shared_ptr<ControllerData>& data_ptr) : StateBase(robot_name, state_name, data_ptr) {
            if (robot_name_ == RobotName::S10) {
                const std::string here = __FILE__;
                auto relative = here.substr(0, here.rfind('/') + 1) + "../../policy/policy.onnx";
                std::unique_ptr<char, decltype(&std::free)> path(realpath(relative.c_str(), nullptr), std::free);
                if (!path) throw std::runtime_error("Cannot resolve policy model " + relative);
                policy_ptr_ = make_s10_policy(path.get());
            }

            if (!policy_ptr_) {
                s10::cerr << "error policy" << s10::endl;
                exit(0);
            }
            policy_ptr_->DisplayPolicyInfo();
        }

        ~RLControlState() {}

        virtual void OnEnter() {
            state_run_cnt_ = -1;
            start_flag_ = true;
            run_policy_thread_ = std::thread(&RLControlState::PolicyRunner, this);
            policy_ptr_->OnEnter();
            StateBase::msfb_.UpdateCurrentState(RobotMotionState::RLControlMode);
        };

        virtual void OnExit() {
            start_flag_ = false;
            run_policy_thread_.join();
            state_run_cnt_ = -1;
        }

        virtual void Run() {
            UpdateRobotObservation();
            state_run_cnt_++;
        }

        virtual bool LoseControlJudge() {
            if (uc_ptr_->GetUserCommand()->target_mode == uint8_t(RobotMotionState::JointDamping)) return true;
            return PostureUnsafeCheck();
        }

        bool PostureUnsafeCheck() {
            // Vec3f rpy = ri_ptr_->GetImuRpy();
            // if(rpy(0) > 30./180*s10::numeric::pi || rpy(1) > 45./180*s10::numeric::pi){
            //     s10::cout << "posture value: " << 180./s10::numeric::pi*rpy.transpose() << s10::endl;
            //     return true;
            // }
            return false;
        }

        virtual StateName GetNextStateName() {
            if (uc_ptr_->GetUserCommand()->safe_control_mode != 0) 
                return StateName::kJointDamping;
            if (uc_ptr_->GetUserCommand()->target_mode == uint8_t(RobotMotionState::LieDown))
                return StateName::kLieDown;
            
            return StateName::kRLControl;
        }
    };
};