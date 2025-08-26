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
    MSG_ID_HEARTBEAT_REQ = 1002,  // 心跳请求
    MSG_ID_BROADCAST_CHAT_REQ = 1003, // 广播聊天请求
    MSG_ID_PRIVATE_CHAT_REQ = 1004,   // 私聊请求
    MSG_ID_GET_USER_LIST_REQ = 1005,  // 获取在线用户列表请求

    // --- 服务器响应/通知 ---
    MSG_ID_LOGIN_RSP = 2001,     // 登录响应
    MSG_ID_HEARTBEAT_RSP = 2002, // 心跳响应
    MSG_ID_BROADCAST_CHAT_NTF = 2003, // 广播聊天通知
    MSG_ID_PRIVATE_CHAT_RSP = 2004,   // 私聊响应
    MSG_ID_PRIVATE_CHAT_NTF = 2005,   // 私聊通知
    MSG_ID_GET_USER_LIST_RSP = 2006,  // 获取在线用户列表响应
    MSG_ID_USER_LOGIN_NTF = 2007,     // 用户上线通知
    MSG_ID_USER_LOGOUT_NTF = 2008,    // 用户下线通知
};