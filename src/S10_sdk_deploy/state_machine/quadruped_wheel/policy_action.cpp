#include "s10_policy_runner.hpp"

void S10PolicyRunner::OnEnter() {
    run_cnt_ = 0;
    cmd_vel_input_.setZero();
    last_action_eigen.setZero(action_dim);
    tmp_action_eigen.setZero(action_dim);
    motor_p_eigen.setZero(12);
    motor_v_eigen.setZero(motor_num);
}

RobotAction S10PolicyRunner::getRobotAction(const RobotBasicState &ro, const UserCommand &uc) {

    Vec3f base_omgea = ro.base_omega * omega_scale_;
    Vec3f projected_gravity = ro.base_rot_mat.inverse() * gravity_direction;
    Vec3f command = Vec3f(uc.forward_vel_scale * 1.5, uc.side_vel_scale * 0.5, uc.turnning_vel_scale * 0.6);

    for (int i = 0; i < action_dim; ++i){
        joint_pos_rl(i) = ro.joint_pos(robot2policy_idx[i]);
        joint_vel_rl(i) = ro.joint_vel(robot2policy_idx[i]) * dof_vel_scale_;
    }
    joint_pos_rl.segment(12, 4).setZero();

    joint_pos_rl -= dof_default_eigen_policy;
    current_observation_<<base_omgea,
                          projected_gravity,
                          command,
                          joint_pos_rl,
                          joint_vel_rl,
                          last_action_eigen;

    current_action_eigen = Onnx_infer(current_observation_);
    last_action_eigen = current_action_eigen;

    if (run_cnt_ < 150){
        float ratio = run_cnt_/ 150.0;
        current_action_eigen *= ratio;
        robot_action.kp = kp_ * (0.2 + 0.8 * ratio);
        robot_action.kd = kd_ * 1.5;
    }
    else{
        robot_action.kp = kp_;
        robot_action.kd = kd_;
    }


    for (int i = 0; i < action_dim; ++i){
        tmp_action_eigen(i) = current_action_eigen(policy2robot_idx[i]);
        tmp_action_eigen(i) *= action_scale_robot[i];
    }
    tmp_action_eigen += dof_default_eigen_robot;

    for (int i = 0; i < 4; ++i){
        robot_action.goal_joint_pos.segment(i*4, 3) = tmp_action_eigen.segment(i*4, 3);
        robot_action.goal_joint_vel(i*4+3) = tmp_action_eigen(i*4+3);
    }


    ++run_cnt_;
    ++time_step;
    return robot_action;
}
