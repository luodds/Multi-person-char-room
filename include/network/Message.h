#pragma once
#include "../utils/Constants.h"
#include <vector>
#include <memory>
#include <cstring>

// 消息头结构体
// 使用 #pragma pack(push, 1) 是为了告诉编译器，结构体内的成员要按1字节对齐。
// 这可以确保结构体在内存中是紧凑的，没有因为编译器的优化而插入填充字节。
// 这对于网络编程至关重要，因为它保证了发送方和接收方对数据包大小的理解是一致的。
#pragma pack(push, 1)
struct MsgHeader {
    uint16_t msg_id;   // 消息ID (2字节)
    uint16_t body_len; // 消息体长度 (2字节)
};
#pragma pack(pop) // 恢复默认的对齐方式

// 完整的消息结构体
struct Message {
    MsgHeader header;           // 消息头
    std::vector<char> body;     // 消息体，使用 std::vector<char> 灵活存储二进制数据

    // 默认构造函数
    Message() : header{0, 0} {}

    // 带参数的构造函数
    Message(uint16_t msg_id, uint16_t body_len, const char* body_data = nullptr) {
        header.msg_id = msg_id;
        header.body_len = body_len;
        
        if (body_data != nullptr && body_len > 0) {
            body.resize(body_len);
            std::memcpy(body.data(), body_data, body_len);
        }
    }

    // 辅助函数，方便地获取整个消息的总长度（头 + 体）
    size_t TotalLength() const {
        return MSG_HEADER_TOTAL_LEN + body.size();
    }
};

using MessagePtr = std::shared_ptr<Message>;