#include "udp_server.hpp"

std::shared_ptr<std::vector<char>> UdpServer::copy_bytes(const char* first, size_t size) {
    return std::make_shared<std::vector<char>>(first, first + size);
}

void UdpServer::RecvLoop() {
    struct sockaddr_in client_addr;
    socklen_t client_addr_len = sizeof(client_addr);

    std::vector<char> buffer(UDP_BUFFER_SIZE);

    while (mIsRunning_) {
        ssize_t recvLen =
            recvfrom(mFd, buffer.data(), UDP_BUFFER_SIZE, 0, (struct sockaddr*)&client_addr, &client_addr_len);

        if (recvLen > 0) {
            auto data = copy_bytes(buffer.data(), recvLen);

            // 使用 ParseHeaderInfo 解析帧信息（支持多包）
            frameInfo_t frameInfo = parse_frame_header(data->data(), recvLen);
            if (frameInfo.frameLen <= 0) {
                continue;
            }

            // 单包：直接处理
            if (frameInfo.frameLen + kHeaderSize == recvLen) {
                dataHandle(mFd, data, frameInfo.frameLen + kHeaderSize, client_addr);
                continue;
            }

            // 多包：交给 MultiPktFrame 处理
            dealMultiPacket(mFd, frameInfo, data, client_addr);
        } else if (recvLen < 0) {
            // 超时或错误也打印，便于排查
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                s10::cout << "[UDP] Recv error: " << strerror(errno) << s10::endl;
            }
        }
    }
}
