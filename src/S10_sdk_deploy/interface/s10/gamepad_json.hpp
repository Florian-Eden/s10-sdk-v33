#pragma once

#include <optional>
#include <string>
#include <vector>

namespace s10 {
struct GamepadItems {
    bool has_x = false, has_y = false;
    std::optional<float> x, y, yaw;
    std::optional<std::vector<std::string>> keys;
};
bool parse(const char* buf, int len, int& type, int& command, GamepadItems& items);
std::string reply(int type, int command, const std::string& time, int code, const std::string& message);
}  // namespace s10
