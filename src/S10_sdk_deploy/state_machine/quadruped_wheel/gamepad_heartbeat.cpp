#include "gamepad_heartbeat.hpp"
#include "heartbeat.hpp"
#include <cstdio>
#include <ctime>

namespace s10 {
GamepadHeartbeat::GamepadHeartbeat() : worker_(std::make_unique<Heartbeat>()) {}
GamepadHeartbeat::~GamepadHeartbeat() = default;
void GamepadHeartbeat::received() { worker_->received(); }
void GamepadHeartbeat::wakeUp(const types::NetInfo& client) { worker_->wakeUp(client); }

std::string gamepadTimestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t currentTime = std::chrono::system_clock::to_time_t(now);
    std::tm localTime{};
    localtime_r(&currentTime, &localTime);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;
    char buffer[64];
    size_t n = std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &localTime);
    std::snprintf(buffer + n, sizeof(buffer) - n, ".%03d", int(ms.count()));
    return buffer;
}
}  // namespace s10
