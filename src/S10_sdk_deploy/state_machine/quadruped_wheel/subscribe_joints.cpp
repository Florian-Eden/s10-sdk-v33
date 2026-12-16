#ifdef S10_RCL
#include "drdds/msg/detail/joints_data__struct.h"
#elif defined(S10_HUMBLE)
#include "drdds/msg/detail/joints_data__struct.hpp"
#include "drdds/msg/detail/joints_data__type_support.hpp"
#else
#include "drdds/msg/joints_data.hpp"
#endif
#include "hardware/dds_interface.hpp"

void DdsInterface::subscribe_joints() {
    joint_data_sub_ = s10::subscribe<s10::msg::JointsData, &DdsInterface::Handler>(*node_,
            "/JOINTS_DATA", 10, this);
}

void DdsInterface::Handler(const std::shared_ptr<s10::msg::JointsData> msg) {
    ++run_cnt_;
    for (int i = 0; i < dof_num_; ++i) {
        joint_pos_(i) = msg->data.joints_data[i].position * joint_dir_[i] + pos_offset_[i] / 180. * s10::numeric::pi;
        joint_vel_(i) = msg->data.joints_data[i].velocity * joint_dir_[i];
        joint_tau_(i) = msg->data.joints_data[i].torque * joint_dir_[i];
        motor_temperture_(i) = float(msg->data.joints_data[i].motion_temp);
        driver_temperture_(i) = float(msg->data.joints_data[i].driver_temp);
        driver_status_[i] = msg->data.joints_data[i].status_word;
        joint_data_id_[i] = uint16_t(run_cnt_);
    }
    ri_ts_ = s10::seconds(msg->header.stamp.sec, msg->header.stamp.nanosec);
}
