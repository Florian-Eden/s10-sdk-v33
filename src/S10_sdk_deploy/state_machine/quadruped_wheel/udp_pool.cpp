#include "udp_server.hpp"
#include "worker_queue.hpp"

// The server drains the queue before closing its socket or destroying
// the gamepad. Store each request directly in its single queue node.
struct UdpServer::Request {
    UdpServer* server;
    int fd;
    std::shared_ptr<std::vector<char>> bytes;
    int length;
    sockaddr_in peer;
    void operator()() { server->process(fd, bytes, length, peer); }
};
class UdpServer::Pool : public WorkerQueue<Request> {
public:
    using WorkerQueue::WorkerQueue;
};

std::shared_ptr<UdpServer::Pool> UdpServer::make_pool() {
    return std::make_shared<Pool>(10);
}

void UdpServer::dataHandle(int socket, std::shared_ptr<std::vector<char>> data, int dataLen,
                           const sockaddr_in& clientAddr) {
    mThreadPool_->enqueue({this, socket, std::move(data), dataLen, clientAddr});
}
