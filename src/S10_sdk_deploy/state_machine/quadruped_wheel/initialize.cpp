#include "qw_state_machine.hpp"

// Keep the common lifetime code in one unit alongside controller setup.
// The constructor takes its own references before the derived state runs.
StateBase::StateBase(const RobotName& name, const std::string& state,
                     const std::shared_ptr<ControllerData>& data)
    : state_name_(state), robot_name_(name), data_ptr_(data),
      ri_ptr_(data->ri_ptr), uc_ptr_(data->uc_ptr), cp_ptr_(data->cp_ptr) {
    std::memset(&msfb_, 0, sizeof(msfb_));
}

StateBase::~StateBase() = default;

namespace qw {
void QwStateMachine::initialize() {
    if(remote_cmd_type_ == RemoteCommandType::kKeyBoard){
        uc_ptr_ = make_keyboard(robot_name_);
    }else if(remote_cmd_type_ == RemoteCommandType::kGamepad){
        uc_ptr_ = make_gamepad(robot_name_, udp_server_);
    }else if(remote_cmd_type_ == RemoteCommandType::kDDS){
        uc_ptr_ = make_dds(robot_name_);
    }else{
        s10::cerr << "error user command interface! " << s10::endl;
        exit(0);
    }
    uc_ptr_->SetMotionStateFeedback(&StateBase::msfb_);

    if(robot_name_ == RobotName::S10){

        ri_ptr_ = make_s10();

        cp_ptr_ = std::make_shared<ControlParameters>(robot_name_);
    }

    // DDS 模式需要共享 ROS 2 节点
    if(remote_cmd_type_ == RemoteCommandType::kDDS){
        set_dds_node(uc_ptr_, ri_ptr_->get_node());
    }

    std::shared_ptr<ControllerData> data_ptr = std::make_shared<ControllerData>();
    data_ptr->ri_ptr = ri_ptr_;
    data_ptr->uc_ptr = uc_ptr_;
    data_ptr->cp_ptr = cp_ptr_;

    sc_ptr_ = make_monitor(*data_ptr);

    idle_controller_ = make_idle(robot_name_, data_ptr);
    standup_controller_ = make_standup(robot_name_, data_ptr);
    rl_controller_ = make_rl(robot_name_, data_ptr);
    joint_damping_controller_ = make_joint_damping(robot_name_, data_ptr);
    liedown_controller_ = make_liedown(robot_name_, data_ptr);

    current_controller_ = idle_controller_;
    current_state_name_ = kIdle;
    next_state_name_ = kIdle;

    ri_ptr_->Start();
    uc_ptr_->Start();
    start_monitor(*sc_ptr_);
    current_controller_->OnEnter();
}
}  // namespace qw
