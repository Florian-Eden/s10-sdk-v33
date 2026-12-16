#pragma once
#include <memory>
#include <string>

class Heartbeat;
namespace types { struct NetInfo; }
namespace s10 {
// Packet handling does not need the heartbeat thread, list or mutex headers.
class GamepadHeartbeat {
    std::unique_ptr<Heartbeat> worker_;
public:
    GamepadHeartbeat();
    ~GamepadHeartbeat();
    void received();
    void wakeUp(const types::NetInfo& client);
};
std::string gamepadTimestamp();
}  // namespace s10
