#include "../../include/core/UserManager.h"

/**
 * @brief 添加一个新用户。
 * 
 * 使用 std::lock_guard 确保对 _online_users 的访问是线程安全的。
 * emplace 方法比 insert 更高效，因为它直接在 map 中构造对象，避免了临时对象的创建。
 */
bool UserManager::AddUser(const std::string& username, SessionPtr session) {
    std::lock_guard<std::mutex> lock(_mutex);
    // 尝试插入新用户，如果用户名已存在则插入失败
    auto result = _online_users.emplace(username, session);
    return result.second; // .second 是一个bool值，表示插入是否成功
}

/**
 * @brief 移除一个用户。
 */
void UserManager::RemoveUser(const std::string& username) {
    std::lock_guard<std::mutex> lock(_mutex);
    _online_users.erase(username);
}

/**
 * @brief 查找用户的会话。
 */
SessionPtr UserManager::GetUserSession(const std::string& username) {
    std::lock_guard<std::mutex> lock(_mutex);
    auto it = _online_users.find(username);
    if (it != _online_users.end()) {
        return it->second; // 返回找到的会话指针
    }
    return nullptr; // 未找到用户
}

/**
 * @brief 向所有用户广播消息。
 * 
 * 为了避免在持有锁的情况下进行网络发送（这可能会阻塞其他线程），
 * 我们先在锁内复制一份会话列表，然后在锁外进行发送。
 */
void UserManager::BroadcastMessage(uint16_t msg_id, const std::string& data, const std::string& exclude_username) {
    std::vector<SessionPtr> sessions_to_send;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        sessions_to_send.reserve(_online_users.size());
        for (const auto& pair : _online_users) {
            if (pair.first != exclude_username) {
                sessions_to_send.push_back(pair.second);
            }
        }
    }

    // 在锁外进行网络发送
    for (const auto& session : sessions_to_send) {
        if (session) {
            session->Send(msg_id, data);
        }
    }
}

/**
 * @brief 获取在线用户列表。
 */
std::vector<std::string> UserManager::GetOnlineUsers() const {
    std::vector<std::string> usernames;
    std::lock_guard<std::mutex> lock(_mutex);
    usernames.reserve(_online_users.size());
    for (const auto& pair : _online_users) {
        usernames.push_back(pair.first);
    }
    return usernames;
}
