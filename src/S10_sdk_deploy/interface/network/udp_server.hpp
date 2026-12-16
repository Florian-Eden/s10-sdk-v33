/**
 * @file udp_server.hpp
 * @brief udp server
 * @author DeepRobotics
 * @version 1.0
 * @date 2026-01-07
 *
 * @copyright Copyright (c) 2025  DeepRobotics
 *
 */

#pragma once

#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>

#include <atomic>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "gamepad_types.h"
#include "s10_console.h"

#define UDP_PORT 30004
#define IP "0.0.0.0"
#define UDP_BUFFER_SIZE 1024 * 32

using namespace types;
class MultiPktFrame;
class GamepadInterface;

class UdpServer {
public:
    UdpServer(std::shared_ptr<GamepadInterface> gp);

    ~UdpServer();

private:
    bool Init() {
        mFd = socket(AF_INET, SOCK_DGRAM, 0);
        if (mFd < 0) {
            perror("Create socket failed");
            return false;
        }

        int bufSize = 1024 * 1024 * 25;
        setsockopt(mFd, SOL_SOCKET, SO_RCVBUF, &bufSize, sizeof(bufSize));
        setsockopt(mFd, SOL_SOCKET, SO_SNDBUF, &bufSize, sizeof(bufSize));

        struct timeval timeout;
        timeout.tv_sec = 5;
        timeout.tv_usec = 0;
        if (setsockopt(mFd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
            perror("Set timeout failed");
            close(mFd);
            mFd = -1;
            return false;
        }

        int opt = 1;
        setsockopt(mFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        sockaddr_in serverAddr{};
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_addr.s_addr = inet_addr(IP);
        serverAddr.sin_port = htons(UDP_PORT);

        if (bind(mFd, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
            perror("Bind failed");
            close(mFd);
            mFd = -1;
            return false;
        }

        return true;
    }

    struct Request;
    class Pool;
    static std::shared_ptr<Pool> make_pool();
    static std::shared_ptr<MultiPktFrame> make_frames();
    static std::shared_ptr<std::vector<char>> copy_bytes(const char* first, size_t size);
    void RecvLoop();
    void process(int socket, const std::shared_ptr<std::vector<char>>& data, int dataLen,
                 const sockaddr_in& clientAddr);

    void dealMultiPacket(int socket, frameInfo_t& frameInfo, std::shared_ptr<std::vector<char>> data,
                         const sockaddr_in& clientAddr);

    void dataHandle(int socket, std::shared_ptr<std::vector<char>> data, int dataLen, const sockaddr_in& clientAddr);

    void sendData(int socket, const char* data, int dataLen, const sockaddr_in& clientAddr) {
        if (dataLen > 0) {
            ssize_t sentBytes = 0;
            while (sentBytes < dataLen) {
                ssize_t sendNum = sendto(socket, data + sentBytes, dataLen - sentBytes, 0,
                                         (struct sockaddr*)&clientAddr, sizeof(clientAddr));
                if (sendNum < 0) {
                    s10::cout << "Send data failure: " << strerror(errno) << s10::endl;
                    return;
                }
                sentBytes += sendNum;
            }
        }
    }

private:
    int mFd = -1;
    std::atomic<bool> mIsRunning_{false};
    std::thread mServerThread_;

    std::shared_ptr<GamepadInterface> mGamepadInterface_;
    std::shared_ptr<Pool> mThreadPool_;
    std::shared_ptr<MultiPktFrame> mPktFrame_;
};