#ifdef S10_RCL
#include "drdds/msg/detail/imu_data__struct.h"
#elif defined(S10_HUMBLE)
#include "drdds/msg/detail/imu_data__struct.hpp"
#include "drdds/msg/detail/imu_data__type_support.hpp"
#else
#include "drdds/msg/imu_data.hpp"
#endif
#include "hardware/dds_interface.hpp"

void DdsInterface::subscribe_imu() {
    imu_data_sub_ = s10::subscribe<s10::msg::ImuData, &DdsInterface::HandlerIMU>(*node_,
            "/IMU_DATA", 10, this);
}

void DdsInterface::HandlerIMU(const std::shared_ptr<s10::msg::ImuData> msg) {
    rpy_ = Vec3f(Deg2Rad(msg->data.roll), Deg2Rad(msg->data.pitch), Deg2Rad(msg->data.yaw));
    acc_ << msg->data.acc_x, msg->data.acc_y, msg->data.acc_z;
    omega_body_ << msg->data.omega_x, msg->data.omega_y, msg->data.omega_z;
    imu_ts_ = s10::seconds(msg->header.stamp.sec, msg->header.stamp.nanosec);
}
