#pragma once
#include <string>
#include <unordered_map>
#include <mutex>
#include <memory>
#include <vector>
#include "CSession.h"

// 使用前向声明替代头文件包含，减少编译依赖
class CSession;
using SessionPtr = std::shared_ptr<CSession>;

/**
 * @class UserManager
 * @brief 管理所有在线用户的单例类。
 *
 * 负责处理用户的登录、登出，并维护一个在线用户列表。
 * 提供向所有用户或特定用户发送消息的功能。
 * 所有公共方法都设计为线程安全的。
 */
class UserManager {
public:
    // 禁止拷贝和赋值
    UserManager(const UserManager&) = delete;
    UserManager& operator=(const UserManager&) = delete;

    // 获取单例实例
    static UserManager& GetInstance() {
        static UserManager instance;
        return instance;
    }

    /**
     * @brief 添加一个新用户到在线列表。
     * @param username 用户的唯一标识符。
     * @param session 指向该用户会话的共享指针。
     * @return 如果成功添加返回true，如果用户已存在则返回false。
     */
    bool AddUser(const std::string& username, SessionPtr session);

    /**
     * @brief 从在线列表中移除一个用户。
     * @param username 要移除的用户的标识符。
     */
    void RemoveUser(const std::string& username);

    /**
     * @brief 根据用户名查找用户的会话。
     * @param username 要查找的用户的标识符。
     * @return 如果找到，返回指向该用户会话的共享指针；否则返回nullptr。
     */
    SessionPtr GetUserSession(const std::string& username);

    /**
     * @brief 向所有在线用户广播消息。
     * @param msg_id 消息ID。
     * @param data 要广播的消息内容。
     * @param exclude_username (可选) 广播时需要排除的用户名。
     */
    void BroadcastMessage(uint16_t msg_id, const std::string& data, const std::string& exclude_username = "");

    /**
     * @brief 获取所有在线用户的用户名列表。
     * @return 一个包含所有用户名的vector。
     */
    std::vector<std::string> GetOnlineUsers() const;

private:
    // 私有构造函数，确保单例
    UserManager() = default;
    ~UserManager() = default;

    // 存储在线用户，key为用户名，value为会话指针
    std::unordered_map<std::string, SessionPtr> _online_users;
    // 读写锁，用于保护_online_users的并发访问
    // 在这里使用互斥锁简化实现，但在高读写比场景下，读写锁更优
    mutable std::mutex _mutex;
};
