#include "udp_server.hpp"

UdpServer::UdpServer(std::shared_ptr<GamepadInterface> gp) : mGamepadInterface_(std::move(gp)) {
    mThreadPool_ = make_pool();
    mPktFrame_ = make_frames();

    if (!Init()) {
        s10::cerr << "[UdpServer] Init Failed!" << s10::endl;
        return;
    }

    mIsRunning_ = true;
    mServerThread_ = std::thread(&UdpServer::RecvLoop, this);
    s10::cout << "UDP Server started, listening on port: " << UDP_PORT << s10::endl;
}

UdpServer::~UdpServer() {
    mIsRunning_ = false;

    if (mServerThread_.joinable()) {
        mServerThread_.join();
    }

    mThreadPool_.reset();  // Finish pending replies before closing the socket.
    mPktFrame_.reset();
    if (mFd >= 0) {
        s10::cout << "Closing UDP socket..." << s10::endl;
        close(mFd);
        mFd = -1;
    }
}
