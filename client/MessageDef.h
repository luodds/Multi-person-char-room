#pragma once
#include <cstdint>

#pragma pack(push, 1)

// --- 认证消息 ---
struct LoginRequest {
    char username[32];
    char password[32];
};

struct LoginResponse {
    int result; // 0=成功, 1=密码错误, 2=用户已在线
};

// --- 聊天消息 ---
struct BroadcastChatRequest {
    char content[256];
};

struct BroadcastChatNotify {
    char sender_name[32];
    char content[256];
};

struct PrivateChatRequest {
    char target_name[32];
    char content[256];
};

struct PrivateChatResponse {
    int result; // 0=成功, 1=对方不在线
};

struct PrivateChatNotify {
    char sender_name[32];
    char content[256];
};

// --- 用户管理 ---
struct GetUserListResponse {
    char user_list[1024]; 
};

struct UserLoginNotify {
    char username[32];
};

struct UserLogoutNotify {
    char username[32];
};

#pragma pack(pop)