#pragma once

#include <string>
#include <cstdint>

// 全局常量定义

const short SERVER_PORT = 8080; // 服务器端口号

const size_t MSG_HEADER_ID_LEN = 2; // 消息头ID长度,2字节
const size_t MSG_HEADER_DATA_LEN = 2; // 消息头中的消息体的长度，2字节
const size_t MSG_HEADER_TOTAL_LEN = MSG_HEADER_ID_LEN + MSG_HEADER_DATA_LEN; // 消息头总长度

enum MSG_IDS : uint16_t{
    // --- 客户端请求 ---
    MSG_ID_LOGIN_REQ = 1001,      // 登录请求
    MSG_ID_HEARTBEAT = 1002,  // 心跳请求

    // --- 服务器响应 ---
    MSG_ID_LOGIN_RSP = 2001,     // 登录响应
    MSG_ID_HEARTBEAT_RSP = 2002, // 心跳响应
};

// 示例：登录请求的消息体结构
struct LoginRequest {
    char username[32];
    char password[32];
};

// 示例：登录响应的消息体结构
struct LoginResponse {
    int result; // 0表示成功，其他表示失败
};