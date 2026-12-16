#ifdef S10_RCL
#include "drdds/msg/detail/steer__struct.h"
#elif defined(S10_HUMBLE)
#include "drdds/msg/detail/steer__struct.hpp"
#include "drdds/msg/detail/steer__type_support.hpp"
#else
#include "drdds/msg/steer.hpp"
#endif
#include "dds_command_interface.hpp"

void DdsCommandInterface::SteerCallback(const std::shared_ptr<s10::msg::Steer> msg) {
    std::lock_guard<std::mutex> lock(cmd_mutex_);
    // 轴指令映射：参考 basic_server cmdHandle_Steer
    //   x → 前后(forward), y → 左右(side), yaw → 偏航(turnning)
    usr_cmd_->forward_vel_scale = msg->data.x;
    usr_cmd_->side_vel_scale = msg->data.y;
    usr_cmd_->turnning_vel_scale = msg->data.yaw;

    // 周期性打印轴指令（降频）
    static auto last_print = std::chrono::steady_clock::now();
    auto now = std::chrono::steady_clock::now();
    if (std::chrono::duration<double>(now - last_print).count() >= 0.5) {
        last_print = now;
        s10::cout << "[DDS] Steer X=" << usr_cmd_->forward_vel_scale
                  << " Y=" << usr_cmd_->side_vel_scale
                  << " Yaw=" << usr_cmd_->turnning_vel_scale << s10::endl;
    }
}

void DdsCommandInterface::subscribe_steer() {
    // 订阅 /STEER 话题（轴指令），参考 basic_server 发出端
    steer_sub_ = s10::subscribe<s10::msg::Steer, &DdsCommandInterface::SteerCallback>(*node_,
        "/STEER", 10, this);
}
