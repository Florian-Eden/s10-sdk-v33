#include "user_command_interface.h"
using namespace interface;
#include "gamepad_interface.hpp"
#include "udp_server.hpp"

void UdpServer::process(int socket, const std::shared_ptr<std::vector<char>>& data, int dataLen,
                        const sockaddr_in& clientAddr) {
    FromType from_type;
    int data_id = -1;
    std::string res;
    DataInfo dataInfo{};

    if (mGamepadInterface_->ParseHeader(data->data(), dataLen, data_id, data->data(), from_type)) {
        std::string ip = inet_ntoa(clientAddr.sin_addr);
        int port = ntohs(clientAddr.sin_port);

        dataInfo.ip = ip;
        dataInfo.port = port;
        dataInfo.fromType = from_type;
        dataInfo.buffer = data->data();
        dataInfo.len = dataLen - kHeaderSize;  // body 长度

        mGamepadInterface_->ParseData(dataInfo, res);
    } else {
        res = "Protocol header error,error code:0x2";
        // 从原始数据中提取 FROM_TYPE，保证错误回复与请求协议头一致
        if (dataLen > IDX_FROM_TYPE_BYTE) {
            uint8_t rawFromType = static_cast<uint8_t>(data->data()[IDX_FROM_TYPE_BYTE]);
            if (rawFromType == kFromTypeUser) {
                dataInfo.fromType = FromType::user;
            }
        }
    }

    // Keep only one reply fragment at a time. The protocol uses a
    // 32 KiB payload limit and the full response length in every header.
    constexpr size_t limit = 32 * 1024;
    std::string packet;
    for (size_t offset = 0; offset < res.size(); offset += limit) {
        mGamepadInterface_->PackingHeaderWithData(res.substr(offset, limit), packet, data_id,
                                                 dataInfo, res.size(), offset / limit);
        sendData(socket, packet.data(), packet.size(), clientAddr);
    }
}
