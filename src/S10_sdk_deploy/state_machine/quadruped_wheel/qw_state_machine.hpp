/**
 * @file quadruped_state_machine.hpp
 * @brief for robot to switch control state by user command input
 * @author DeepRobotics
 * @version 1.0
 * @date 2025-11-07
 * 
 * @copyright Copyright (c) 2025  DeepRobotics
 * 
 */
#pragma once

#include "state_base.h"
#include "state_machine_base.h"
#include "components.h"

namespace qw{
class QwStateMachine : public StateMachineBase{
private:
    void initialize();

    std::shared_ptr<StateBase> idle_controller_;
    std::shared_ptr<StateBase> standup_controller_;
    std::shared_ptr<StateBase> rl_controller_;
    std::shared_ptr<StateBase> joint_damping_controller_;
    std::shared_ptr<StateBase> car_move_controller_;
    std::shared_ptr<StateBase> liedown_controller_;

    std::shared_ptr<UdpServer> udp_server_;

public:
    const RobotName robot_name_;
    const RemoteCommandType remote_cmd_type_;

    QwStateMachine(RobotName robot_name, RemoteCommandType rct):StateMachineBase(RobotType::QuadrupedWheel),
    robot_name_(robot_name),
    remote_cmd_type_(rct) {}
    ~QwStateMachine(){}

    void Start() override { initialize(); }

    std::shared_ptr<StateBase> GetStateControllerPtr(StateName state_name){
        switch(state_name){
            case StateName::kInvalid:{
                return nullptr;
            }
            case StateName::kIdle:{
                return idle_controller_;
            }
            case StateName::kStandUp:{
                return standup_controller_;
            }
            case StateName::kRLControl:{
                return rl_controller_;
            }
            case StateName::kJointDamping:{
                return joint_damping_controller_;
            }
            case StateName::kLieDown:
            {
                return liedown_controller_;
            }
            default:{
                s10::cerr << "error state name" << s10::endl;
                return joint_damping_controller_;
            }
        }
        return nullptr;
    }

    void Stop(){
        stop_monitor(*sc_ptr_);
        uc_ptr_->Stop();
        ri_ptr_->Stop();
    }

};
};
