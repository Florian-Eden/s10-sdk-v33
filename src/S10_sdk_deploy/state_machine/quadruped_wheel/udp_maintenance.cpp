#include "udp_server.hpp"
#include "multi_pkt_frame.hpp"

std::shared_ptr<MultiPktFrame> UdpServer::make_frames() {
    return std::make_shared<MultiPktFrame>();
}
