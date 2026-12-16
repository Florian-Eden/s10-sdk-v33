/**
 * @file multi_pkt_frame.hpp
 * @brief 多包帧合并处理（与 basic_server MultiPktFrame 对齐）
 * @author DeepRobotics
 * @version 1.0
 * @date 2026-01-07
 *
 * @copyright Copyright (c) 2025  DeepRobotics
 *
 */
#pragma once

#include <chrono>
#include <condition_variable>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>
#include <array>
#include <vector>

#include "gamepad_types.h"
#include "s10_console.h"
using namespace types;

class MultiPktFrame {
public:
    struct FrameBuffer {
        int frame_Id{0};
        size_t total_length{0};
        size_t received_length{0};
        struct Packet {
            std::unique_ptr<char[]> bytes;
            size_t size = 0;
        };
        // packetId is uint8_t. Keep a non-null buffer even for empty
        // data segments and keep gaps visible until the whole frame arrives.
        std::vector<Packet> packets;
        bool has_header{false};
        uint64_t lastTime{0};
    };

    MultiPktFrame() : worker_(&MultiPktFrame::clearBuffer, this) {}
    ~MultiPktFrame() {
        {
            std::lock_guard<std::mutex> lock(mBufferMutex_);
            stopping_ = true;
        }
        wake_.notify_one();
        worker_.join();
    }

    /**
     * @brief 处理一个分包，返回 true 表示该帧已完整
     */
    bool dealMultiPacket(frameInfo_t& frameInfo, std::shared_ptr<char> data) {
        int recvFrameId = frameInfo.frameId;
        int recvPacketId = frameInfo.packetId;
        if (!data || frameInfo.packetLen < kHeaderSize || frameInfo.frameLen < 0 ||
            frameInfo.frameLen > UINT16_MAX) return false;

        auto now = std::chrono::system_clock::now();
        auto timestamp = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();

        std::lock_guard<std::mutex> lock(mBufferMutex_);
        auto& page = pages_[recvFrameId >> 8];
        if (!page) page = std::make_unique<Page>();
        auto& slot = (*page)[recvFrameId & 255];
        if (!slot) slot = std::make_unique<FrameBuffer>();
        auto& frame_buffer = *slot;
        const size_t total = frameInfo.frameLen + kHeaderSize;
        if (!frame_buffer.packets.empty() && frame_buffer.total_length != total) return false;
        if (frame_buffer.packets.size() <= size_t(recvPacketId))
            frame_buffer.packets.resize(recvPacketId + 1);
        auto& packet = frame_buffer.packets[recvPacketId];
        if (packet.bytes) {
            s10::cout << "[MultiPkt] Duplicate packet ID: " << recvPacketId << s10::endl;
            return false;
        }
        frame_buffer.frame_Id = recvFrameId;
        frame_buffer.total_length = total;
        frame_buffer.lastTime = timestamp;
        if (recvPacketId == 0) frame_buffer.has_header = true;
        const int offset = recvPacketId == 0 ? 0 : kHeaderSize;
        packet.size = frameInfo.packetLen - offset;
        packet.bytes.reset(new char[packet.size ? packet.size : 1]);
        if (packet.size) memcpy(packet.bytes.get(), data.get() + offset, packet.size);
        frame_buffer.received_length += packet.size;
        return checkFrameComplete(frame_buffer);
    }

    /**
     * @brief 将已完整的帧拼接为连续 buffer
     */
    std::shared_ptr<char> assembleAndProcessFrame(int frame_id) {
        std::lock_guard<std::mutex> lock(mBufferMutex_);
        auto slot = find(frame_id);
        if (!slot || !checkFrameComplete(**slot)) return nullptr;
        auto& frame_buffer = **slot;
        std::shared_ptr<char> complete_buffer =
            std::shared_ptr<char>(new char[frame_buffer.total_length], [](char* p) { delete[] p; });

        size_t current_pos = 0;
        for (const auto& packet_pair : frame_buffer.packets) {
            if (!packet_pair.bytes) continue;
            size_t packet_size = packet_pair.size;

            if (current_pos + packet_size > frame_buffer.total_length) {
                s10::cout << "[MultiPkt] Assembly overflow!" << s10::endl;
                return nullptr;
            }

            if (packet_size) memcpy(complete_buffer.get() + current_pos, packet_pair.bytes.get(), packet_size);
            current_pos += packet_size;
        }

        if (current_pos != frame_buffer.total_length) {
            s10::cout << "[MultiPkt] Length mismatch: expected=" << frame_buffer.total_length
                      << " actual=" << current_pos << s10::endl;
            return nullptr;
        }

        return complete_buffer;
    }

    void clearFrameBuffer(int frame_id) {
        std::lock_guard<std::mutex> lock(mBufferMutex_);
        if (auto slot = find(frame_id)) slot->reset();
    }

private:
    // Index the two bytes of a frame id separately. Only populated
    // ranges need storage or a timeout scan. Callers hold mBufferMutex_.
    using Slot = std::unique_ptr<FrameBuffer>;
    using Page = std::array<Slot, 256>;
    std::array<std::unique_ptr<Page>, 256> pages_{};
    Slot* find(int id) {
        if (id < 0 || id > UINT16_MAX) return nullptr;
        const auto& page = pages_[id >> 8];
        if (!page) return nullptr;
        auto& slot = (*page)[id & 255];
        return slot ? &slot : nullptr;
    }
    bool checkFrameComplete(const FrameBuffer& frame_buffer) {
        if (frame_buffer.received_length < frame_buffer.total_length) return false;

        // 检查包编号连续性
        int expected_packet = 0;
        for (size_t i = 0; i < frame_buffer.packets.size(); ++i) {
            if (!frame_buffer.packets[i].bytes) continue;
            if (int(i) != expected_packet) {
                s10::cout << "[MultiPkt] Packet ID not contiguous, expected=" << expected_packet
                          << " actual=" << i << s10::endl;
                return false;
            }
            expected_packet++;
        }

        if (!frame_buffer.has_header) {
            s10::cout << "[MultiPkt] Missing header packet (ID=0)" << s10::endl;
            return false;
        }

        return true;
    }

    /**
     * @brief 后台线程：清理超时帧缓冲区（>3秒未更新）
     */
    void clearBuffer() {
        std::unique_lock<std::mutex> lock(mBufferMutex_);
        while (!wake_.wait_for(lock, std::chrono::seconds(1), [this] { return stopping_; })) {
            auto now = std::chrono::system_clock::now();
            auto timestamp = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();

            for (auto& page : pages_) {
                if (!page) continue;
                bool active = false;
                for (auto& slot : *page) {
                    if (!slot) continue;
                    if (timestamp - slot->lastTime > 3) {
                        s10::cout << "[MultiPkt] Frame " << slot->frame_Id
                                  << " timeout, auto-cleared" << s10::endl;
                        slot.reset();
                    } else {
                        active = true;
                    }
                }
                if (!active) page.reset();
            }
        }
    }

    std::mutex mBufferMutex_;
    std::condition_variable wake_;
    bool stopping_ = false;
    std::thread worker_;
};
