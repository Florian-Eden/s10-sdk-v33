/**
 * @file gamepad_interface.hpp
 * @brief gamepad
 * @author DeepRobotics
 * @version 1.0
 * @date 2026-01-07
 *
 * @copyright Copyright (c) 2025  DeepRobotics
 *
 */

#pragma once

#include <arpa/inet.h>
#include <unistd.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "common_types.h"
#include "custom_types.h"
#include "gamepad_heartbeat.hpp"
#include "s10/gamepad_json.hpp"
#include "user_command_interface.h"


class GamepadInterface : public UserCommandInterface {
public:
    GamepadInterface(RobotName robot_name) : UserCommandInterface(robot_name) {}
    ~GamepadInterface() override = default;

    void Start() override {
        s10::cout << "\n╔════════════════════════════════════════════════╗\n"
                  << "║                GAMEPAD TELEOP                  ║\n"
                  << "╚════════════════════════════════════════════════╝\n"
                  << "  Movement:  Left joystick\n"
                  << "  Rotation:  Right joystick\n"
                  << "  Mode:      R2 (damping)  L1 (stand)  L2 (control)\n"
                  << "\n";
    }

    void Stop() override {}
    UserCommand* GetUserCommand() override { return usr_cmd_; }
    /**
     * @brief 解析协议头，返回整帧长度（头+体）
     *
     * 协议头格式（16字节，与实际手柄设备对齐）:
     *   [0] 0xeb  [1] FromType(0x90/0x91)  [2] 0xeb  [3] 0x90
     *   [4-5] bodyLen(LE)  [6-7] dataId(LE)
     *   [8] dataFlag  [9-15] reserved
     */
    int ParseHeader(const char* buffer, int len) {
        const auto info = parse_frame_header(buffer, len);
        return info.frameLen < 0 ? -1 : info.frameLen + kHeaderSize;
    }

    /**
     * @brief 解析协议头并提取帧信息（用于多包合并）
     */
    frameInfo_t ParseHeaderInfo(const char* buffer, int len) {
        return parse_frame_header(buffer, len);
    }

    bool ParseHeader(const char* buffer, int len, int& data_id, char* body, FromType& fromType) {
        const auto info = parse_frame_header(buffer, len);
        if (!body || info.frameLen < 0 || info.frameLen != len - kHeaderSize) return false;
        data_id = info.frameId;
        fromType = uint8_t(buffer[IDX_FROM_TYPE_BYTE]) == kFromTypeInside
                 ? FromType::inside : FromType::user;
        // UDP passes the same storage for the datagram and the extracted body.
        std::memmove(body, buffer + kHeaderSize, info.frameLen);
        body[info.frameLen] = '\0';
        return true;
    }

    bool ParseData(const DataInfo& dataInfo, std::string& response) {
        int type = 0, command = 0;
        bool ret = false;

        mHeartbeat_.received();

        s10::GamepadItems items;
        ret = s10::parse(dataInfo.buffer, dataInfo.len, type, command, items);
        if (!ret) {
            response = "JSON format parsing failed";
            return false;
        }

        CmdInfo cmd_info;
        cmd_info.ip = dataInfo.ip;
        cmd_info.port = dataInfo.port;
        cmd_info.fromType = dataInfo.fromType;
        cmd_info.type = type;
        cmd_info.command = command;

        // 实际手柄设备使用 M系列 ProductID(0x0010) 作为 Type 高位
        constexpr uint32_t kCA9BasicType = (CA9TypeHigh << 16) | BasicTypeLow;   // 1048676
        constexpr uint32_t kCA9MotionType = (CA9TypeHigh << 16) | MotionTypeLow; // 1048577
        constexpr uint32_t kCA9SDKType   = (CA9TypeHigh << 16) | SDKTypeLow;     // 1048581

        if (type == kCA9BasicType && command == kCmdHeartbeat) {
            Handle_Heartbeat(items, response, cmd_info);
        } else if (type == kCA9MotionType && command == kCmdSteer) {
            Handle_Steer(items, response, cmd_info);
        } else if (type == kCA9SDKType && command == kCmdSteer) {
            Handle_Key(items, response, cmd_info);
        } else {
            // s10::cout << "[CMD] Unknown command from " << cmd_info.ip
            //           << " Type=" << type << " Command=" << command << s10::endl;
            response = buildResponse(cmd_info, 1, "Unknown command");
        }
        return true;
    }

    /**
     * @brief 打包协议头（与实际手柄设备协议对齐）
     *
     * @param in         响应 body 数据
     * @param out        输出：头 + body
     * @param data_id    数据ID
     * @param perNetInfo 对端网络信息
     * @param totalSize  分包场景下原始总大小（0 表示不分包）
     * @param packetId   分包序号
     */
    void PackingHeaderWithData(const std::string& in, std::string& out, int data_id = 0,
                                NetInfo perNetInfo = {0}, size_t totalSize = 0, uint8_t packetId = 0) {
        out.resize(kHeaderSize);

        // 魔数: [0]=0xeb, [2]=0xeb, [3]=0x90
        out[IDX_MAGIC0] = kMagicByte0;
        out[IDX_MAGIC1] = kMagicByte2;  // 0xeb
        out[IDX_MAGIC2] = kMagicByte3;  // 0x90

        // FromType: [1]=0x90/0x91
        if (perNetInfo.fromType == FromType::inside) {
            out[IDX_FROM_TYPE_BYTE] = kFromTypeInside;
        } else {
            out[IDX_FROM_TYPE_BYTE] = kFromTypeUser;
        }

        // body 长度（分包场景使用 totalSize）
        size_t size = (totalSize > 0) ? totalSize : in.size();
        out[IDX_BODYLEN_LO] = (uint8_t)(size & 0xFF);
        out[IDX_BODYLEN_HI] = (uint8_t)((size >> 8) & 0xFF);

        // data_id
        out[IDX_DATAID_LO] = (uint8_t)(data_id & 0xFF);
        out[IDX_DATAID_HI] = (uint8_t)((data_id >> 8) & 0xFF);

        // 数据类型：JSON
        out[IDX_DATATYPE] = 0x01;

        // 保留字节清零
        for (int i = IDX_FRAME_PACKETID; i < kHeaderSize; i++) {
            out[i] = 0x00;
        }

        out += in;
    }

    /**
     * @brief 将大响应拆分为多个分包（每个包体最大 max_packet_size）
     */
    void SplitRes(const std::string& in, std::vector<std::string>& out, size_t max_packet_size = 32 * 1024) {
        out.clear();
        if (in.size() <= max_packet_size) {
            out.push_back(in);
            return;
        }
        size_t offset = 0;
        while (offset < in.size()) {
            size_t chunkLen = std::min(max_packet_size, in.size() - offset);
            out.push_back(in.substr(offset, chunkLen));
            offset += chunkLen;
        }
    }

private:
    s10::GamepadHeartbeat mHeartbeat_;

    std::string buildResponse(const CmdInfo& cmd, int code, const std::string& error = "") {
        return s10::reply(cmd.type, cmd.command, s10::gamepadTimestamp(), code, error);
    }

    void Handle_Heartbeat(const s10::GamepadItems& items, std::string& res, const CmdInfo& cmd_info) {
        NetInfo netInfo;
        netInfo.ip = cmd_info.ip;
        netInfo.port = cmd_info.port;
        netInfo.fromType = cmd_info.fromType;
        mHeartbeat_.wakeUp(netInfo);

        // s10::cout << "[CMD] Heartbeat from " << cmd_info.ip << ":" << cmd_info.port << s10::endl;
        res = buildResponse(cmd_info, 0);
    }

    void Handle_Steer(const s10::GamepadItems& items, std::string& res, const CmdInfo& cmd_info);
    void Handle_Key(const s10::GamepadItems& items, std::string& res, const CmdInfo& cmd_info);

};
