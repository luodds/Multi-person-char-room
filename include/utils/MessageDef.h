// 文件路径: include/utils/MessageDef.h

#pragma once
#include <cstdint>

// 使用1字节对齐，这对于网络数据包至关重要，确保发送和接收端对数据大小的理解一致
#pragma pack(push, 1)

// 登录请求结构体
struct LoginRequest {
    char username[32];
    char password[32];
};

// 登录响应结构体
struct LoginResponse {
    int result; // 0代表成功，其他代表失败
};

// 你可以在这里继续添加其他消息的结构体定义...

// --- 聊天消息 ---

// 广播聊天请求 (C -> S)
struct BroadcastChatRequest {
    char content[256];
};

// 广播聊天通知 (S -> C)
struct BroadcastChatNotify {
    char sender_name[32];
    char content[256];
};

// 私聊请求 (C -> S)
struct PrivateChatRequest {
    char target_name[32];
    char content[256];
};

// 私聊响应 (S -> C)
struct PrivateChatResponse {
    int result; // 0=成功, 1=对方不在线
};

// 私聊通知 (S -> C)
struct PrivateChatNotify {
    char sender_name[32];
    char content[256];
};

// --- 用户管理 ---

// 获取在线用户列表响应 (S -> C)
// 使用一个较大的缓冲区来存储用逗号分隔的用户名列表
struct GetUserListResponse {
    char user_list[1024]; 
};

// 用户上线通知 (S -> C)
struct UserLoginNotify {
    char username[32];
};

// 用户下线通知 (S -> C)
struct UserLogoutNotify {
    char username[32];
};

#pragma pack(pop) // 恢复默认的对齐方式