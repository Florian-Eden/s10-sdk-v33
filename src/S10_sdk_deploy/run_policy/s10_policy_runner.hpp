/**
 * @file s10_policy_runner.hpp
 * @brief s10_policy_runner
 * @author Bo (Percy) Peng
 * @version 1.0
 * @date 2025-11-07
 * 
 * @copyright Copyright (c) 2025  DeepRobotics
 * 
 */

#pragma once
#define PI 3.14159265358979323846

#include "policy_runner_base.hpp"
#include "s10_gains.h"
#include <ctime>
#include <string_view>
#include "s10_numeric.h"
#include <utility>
#include "s10_session.hpp"

class S10PolicyRunner : public PolicyRunnerBase {
private:
    VecXf kp_, kd_;
    VecXf dof_default_eigen_policy, dof_default_eigen_robot;
    Vec3f max_cmd_vel_, gravity_direction = Vec3f(0., 0., -1.);
    VecXf dof_pos_default_;
    timespec system_time;

    const int motor_num = 16;
    const int observation_dim = 57;
    const int action_dim = 16;
    float agent_timestep = 0.02;
    float current_time;
    bool is_fallen = true;

    VecXf joint_pos_rl = VecXf(action_dim);// in rl squenece
    VecXf joint_vel_rl = VecXf(action_dim);
    
    const std::string policy_path_;

    float omega_scale_ = 0.25;
    float dof_vel_scale_ = 0.05;
    VecXf imu_w_eigen, base_acc_eigen, motor_p_eigen, motor_v_eigen,
          current_action_eigen, last_action_eigen, current_observation_, projected_gravity,
          tmp_action_eigen;

    RobotAction robot_action;
    static constexpr std::array<std::string_view, 16> robot_order = {
        "fl_hipx_joint", "fl_hipy_joint", "fl_knee_joint", "fl_wheel_joint",
        "fr_hipx_joint", "fr_hipy_joint", "fr_knee_joint", "fr_wheel_joint",
        "hl_hipx_joint", "hl_hipy_joint", "hl_knee_joint", "hl_wheel_joint",
        "hr_hipx_joint", "hr_hipy_joint", "hr_knee_joint", "hr_wheel_joint"};


    static constexpr std::array<std::string_view, 16> policy_order = {
        "fl_hipx_joint", "fl_hipy_joint", "fl_knee_joint",
        "fr_hipx_joint", "fr_hipy_joint", "fr_knee_joint",
        "hl_hipx_joint", "hl_hipy_joint", "hl_knee_joint",
        "hr_hipx_joint", "hr_hipy_joint", "hr_knee_joint",
        "fl_wheel_joint", "fr_wheel_joint", "hl_wheel_joint", "hr_wheel_joint",
    };


    static constexpr std::array<float, 16> action_scale_robot = {0.125, 0.25, 0.25, 5,
                                             0.125, 0.25, 0.25, 5,
                                             0.125, 0.25, 0.25, 5,
                                             0.125, 0.25, 0.25, 5};


    s10::Session session_;
    std::array<int, 16> robot2policy_idx, policy2robot_idx;

    VecXf command;
    float time_step = 0.;
    int stop_count = 1000;

public:
    S10PolicyRunner(const std::string &policy_name, const std::string &policy_path) :
            PolicyRunnerBase(policy_name), policy_path_(policy_path) {

        dof_default_eigen_policy.setZero(action_dim);
        dof_default_eigen_robot.setZero(action_dim);
        dof_default_eigen_policy << 0.05, -0.35,  0.65, 
                                    -0.05, -0.35,  0.65,  
                                    0.05,  0.35, -0.65,  
                                    -0.05,  0.35, -0.65, 
                                    0.0, 0.0, 0.0, 0.0;
        dof_default_eigen_robot << 0.05, -0.35,  0.65, 0.0,
                                   -0.05, -0.35,  0.65, 0.0,
                                   0.05,  0.35, -0.65, 0.0,
                                   -0.05,  0.35, -0.65, 0.0;
        SetDecimation(4);
        if (access(policy_path_.c_str(), F_OK) != 0) {
            s10::cerr << "Model file not found: " << policy_path_ << s10::endl;
            throw std::runtime_error("Model file missing");
            }

        // 加载模型
        session_.load(policy_path_.c_str());
#if defined(S10_RCL) && !defined(S10_EMBED_GAINS)
        const auto gains = s10::load_gains();
        kp_ = Vec4f(gains.kp).replicate(4, 1);
        kd_ = Vec4f(gains.kd).replicate(4, 1);
#else
        kp_ = Vec4f(s10::kp).replicate(4, 1);
        kd_ = Vec4f(s10::kd).replicate(4, 1);
#endif
        
        robot2policy_idx = generate_permutation(robot_order, policy_order);
        policy2robot_idx = generate_permutation(policy_order, robot_order);
        // for (int i = 0; i < action_dim; ++i){
        //     s10::cout << "robot2policy_idx[" << i << "]: " << robot2policy_idx[i] << s10::endl;
        //     s10::cout << "policy2robot_idx[" << i << "]: " << policy2robot_idx[i] << s10::endl;
        // }

        robot_action.kp = kp_;
        robot_action.kd = kd_;
        robot_action.tau_ff = VecXf::Zero(motor_num);
        robot_action.goal_joint_pos = VecXf::Zero(motor_num);
        robot_action.goal_joint_vel = VecXf::Zero(motor_num);


        current_observation_.setZero(observation_dim);
        last_action_eigen.setZero(action_dim);
        tmp_action_eigen.setZero(action_dim);
        current_action_eigen.setZero(action_dim);

    }

    ~S10PolicyRunner() override = default;

    // The model has two fixed joint orders. A short linear scan avoids
    // constructing two hash tables and dozens of owning strings at startup.
    static constexpr std::array<int, 16> generate_permutation(
        const std::array<std::string_view, 16>& from,
        const std::array<std::string_view, 16>& to,
        int default_index = 0)
    {
        std::array<int, 16> perm{};
        for (int i = 0; i < 16; ++i) {
            perm[i] = default_index;
            for (int j = 0; j < 16; ++j) {
                if (from[j] == to[i]) perm[i] = j;
            }
        }
        return perm;
    }

    void DisplayPolicyInfo(){}

    void OnEnter();

    VecXf Onnx_infer(VecXf current_observation) {
        VecXf result(action_dim);
        session_.infer(current_observation.data(), current_observation.size(), observation_dim, result.data(), action_dim);
        return result;
    }

    RobotAction getRobotAction(const RobotBasicState &ro, const UserCommand &uc);

    void setDefaultJointPos(const VecXf& pos){
        dof_pos_default_.setZero(motor_num); 
        for(int i=0;i<motor_num;++i) {
            dof_pos_default_(i) = pos(i);
        }
    }

    double getCurrentTime() {
        clock_gettime(1, &system_time);
        return system_time.tv_sec + system_time.tv_nsec / 1e9;
    }
};
