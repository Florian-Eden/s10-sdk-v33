#include "udp_server.hpp"
#include "multi_pkt_frame.hpp"

void UdpServer::dealMultiPacket(int socket, frameInfo_t& frameInfo, std::shared_ptr<std::vector<char>> data,
                     const sockaddr_in& clientAddr) {
    if (!data || data->size() != size_t(frameInfo.packetLen)) return;
    std::shared_ptr<char> charData(data, data->data());

    if (mPktFrame_->dealMultiPacket(frameInfo, charData)) {
        auto message = mPktFrame_->assembleAndProcessFrame(frameInfo.frameId);
        if (message) {
            dataHandle(socket,
                       copy_bytes(message.get(), frameInfo.frameLen + kHeaderSize),
                       frameInfo.frameLen + kHeaderSize, clientAddr);
        }
        mPktFrame_->clearFrameBuffer(frameInfo.frameId);
    }
}
