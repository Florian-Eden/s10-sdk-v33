#ifdef S10_RCL
#include "drdds/msg/detail/battery_data__struct.h"
#elif defined(S10_HUMBLE)
#include "drdds/msg/detail/battery_data__struct.hpp"
#include "drdds/msg/detail/battery_data__type_support.hpp"
#else
#include "drdds/msg/battery_data.hpp"
#endif
#include "hardware/dds_interface.hpp"

void DdsInterface::subscribe_battery() {
    health_data_sub_ = s10::subscribe<s10::msg::BatteryData, &DdsInterface::HandlerHealth>(*node_,
            "/BATTERY_DATA", 10, this);
}

void DdsInterface::HandlerHealth(const std::shared_ptr<s10::msg::BatteryData> msg) {
#ifdef S10_RCL
    if (!msg->data.size) return;
    const auto& first = msg->data.data[0];
#else
    if (msg->data.empty()) return;
    const auto& first = msg->data[0];
#endif
    battery_data_[0] = uint8_t(first.battery_level);
    remain_bat = battery_data_[0] / 100;
    battery_info_[0].battery_level = first.battery_level;
}
