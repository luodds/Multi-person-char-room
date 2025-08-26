#include "../../include/core/MsgHandler.h"
#include "../../include/utils/Constants.h"
#include "../../include/utils/MessageDef.h"
#include "../../include/core/UserManager.h"
#include <iostream>
#include <vector>
#include <sstream>

// 引入 CSession 以便在处理函数中使用
#include "../../include/core/CSession.h"

// 辅助函数：检查会话是否已登录
static bool CheckLogin(const SessionPtr& session) {
    if (!session->IsLoggedIn()) {
        std::cout << "Warning: Received message from non-logged-in session " << session->GetUuid() << std::endl;
        return false;
    }
    return true;
}

void MsgHandler::RegisterHandlers(LogicSystem& logicSystem) {
    
    // 注册登录请求处理函数
    logicSystem.RegisterHandler(MSG_ID_LOGIN_REQ, [](SessionPtr session, const char* body_data, int body_len) {
        if (body_len != sizeof(LoginRequest)) {
            std::cerr << "Login request body length error from session: " << session->GetUuid() << std::endl;
            return;
        }

        LoginRequest req;
        std::memcpy(&req, body_data, sizeof(req));
        req.username[sizeof(req.username) - 1] = '\0';
        req.password[sizeof(req.password) - 1] = '\0';
        std::string username_str(req.username);

        std::cout << "Received login request from " << session->GetUuid() 
                  << ", Username: " << username_str << std::endl;

        // 简单的登录逻辑：密码为 "123456" 且用户名不为空则成功
        LoginResponse rsp;
        if (username_str.empty() || strcmp(req.password, "123456") != 0) {
            rsp.result = 1; // 1 代表失败
            session->Send(MSG_ID_LOGIN_RSP, std::string(reinterpret_cast<const char*>(&rsp), sizeof(rsp)));
            return;
        }

        // 尝试将用户添加到 UserManager
        if (!UserManager::GetInstance().AddUser(username_str, session)) {
            rsp.result = 2; // 2 代表用户已在线
            session->Send(MSG_ID_LOGIN_RSP, std::string(reinterpret_cast<const char*>(&rsp), sizeof(rsp)));
            return;
        }

        // 登录成功
        session->SetUsername(username_str);
        rsp.result = 0; // 0 代表成功
        session->Send(MSG_ID_LOGIN_RSP, std::string(reinterpret_cast<const char*>(&rsp), sizeof(rsp)));

        // 广播用户上线通知
        UserLoginNotify ntf;
        strncpy_s(ntf.username, sizeof(ntf.username), username_str.c_str(), _TRUNCATE);
        UserManager::GetInstance().BroadcastMessage(MSG_ID_USER_LOGIN_NTF, 
            std::string(reinterpret_cast<const char*>(&ntf), sizeof(ntf)),
            username_str); // 广播给除自己外的所有人
    });

    // 注册心跳请求处理函数
    logicSystem.RegisterHandler(MSG_ID_HEARTBEAT_REQ, [](SessionPtr session, const char* body_data, int body_len) {
        if (!CheckLogin(session)) return;
        session->Send(MSG_ID_HEARTBEAT_RSP, "");
    });

    // 注册广播聊天请求处理函数
    logicSystem.RegisterHandler(MSG_ID_BROADCAST_CHAT_REQ, [](SessionPtr session, const char* body_data, int body_len) {
        if (!CheckLogin(session)) return;
        if (body_len != sizeof(BroadcastChatRequest)) return;

        BroadcastChatRequest req;
        std::memcpy(&req, body_data, sizeof(req));
        req.content[sizeof(req.content) - 1] = '\0';

        BroadcastChatNotify ntf;
        strncpy_s(ntf.sender_name, sizeof(ntf.sender_name), session->GetUsername().c_str(), _TRUNCATE);
        strncpy_s(ntf.content, sizeof(ntf.content), req.content, _TRUNCATE);

        UserManager::GetInstance().BroadcastMessage(MSG_ID_BROADCAST_CHAT_NTF,
            std::string(reinterpret_cast<const char*>(&ntf), sizeof(ntf)),
            session->GetUsername());
    });

    // 注册私聊请求处理函数
    logicSystem.RegisterHandler(MSG_ID_PRIVATE_CHAT_REQ, [](SessionPtr session, const char* body_data, int body_len) {
        if (!CheckLogin(session)) return;
        if (body_len != sizeof(PrivateChatRequest)) return;

        PrivateChatRequest req;
        std::memcpy(&req, body_data, sizeof(req));
        req.target_name[sizeof(req.target_name) - 1] = '\0';
        req.content[sizeof(req.content) - 1] = '\0';
        std::string target_name_str(req.target_name);

        SessionPtr target_session = UserManager::GetInstance().GetUserSession(target_name_str);
        
        PrivateChatResponse rsp;
        if (target_session) {
            // 对方在线，转发消息
            PrivateChatNotify ntf;
            strncpy_s(ntf.sender_name, sizeof(ntf.sender_name), session->GetUsername().c_str(), _TRUNCATE);
            strncpy_s(ntf.content, sizeof(ntf.content), req.content, _TRUNCATE);
            target_session->Send(MSG_ID_PRIVATE_CHAT_NTF, std::string(reinterpret_cast<const char*>(&ntf), sizeof(ntf)));
            rsp.result = 0; // 发送成功
        } else {
            rsp.result = 1; // 对方不在线
        }
        session->Send(MSG_ID_PRIVATE_CHAT_RSP, std::string(reinterpret_cast<const char*>(&rsp), sizeof(rsp)));
    });

    // 注册获取在线用户列表请求处理函数
    logicSystem.RegisterHandler(MSG_ID_GET_USER_LIST_REQ, [](SessionPtr session, const char* body_data, int body_len) {
        if (!CheckLogin(session)) return;
        
        auto users = UserManager::GetInstance().GetOnlineUsers();
        std::stringstream ss;
        for (size_t i = 0; i < users.size(); ++i) {
            ss << users[i] << (i == users.size() - 1 ? "" : ",");
        }

        GetUserListResponse rsp;
        strncpy_s(rsp.user_list, sizeof(rsp.user_list), ss.str().c_str(), _TRUNCATE);
        session->Send(MSG_ID_GET_USER_LIST_RSP, std::string(reinterpret_cast<const char*>(&rsp), sizeof(rsp)));
    });
}
