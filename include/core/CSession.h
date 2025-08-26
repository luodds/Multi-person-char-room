#pragma once
#include <boost/asio.hpp>
#include <boost/uuid/uuid.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include <boost/uuid/uuid_io.hpp>
#include <memory>
#include <string>
#include <queue>
#include <mutex>
#include <chrono> // 用于心跳机制
#include "../network/Message.h"

// 前向声明 CServer，避免循环依赖
class CServer;

using namespace boost::asio;
using ip::tcp;

class CSession : public std::enable_shared_from_this<CSession>
{
public:
    CSession(io_context& io_context, CServer* server);
    ~CSession();

    // 获取与此会話关联的io_context
    io_context& GetIoContext();
    // 获取与此会話关联的socket
    tcp::socket& GetSocket();
    // 获取此会話的唯一标识符UUID
    std::string GetUuid() const;
    // 启动会話，开始异步读取数据
    void Start();
    // 关闭会話，关闭socket并通知Server清理资源
    void Close();

    /**
     * @brief 向客户端异步发送数据。
     * @param msg_id 消息ID。
     * @param data 要发送的字符串数据。
     */
    void Send(uint16_t msg_id, const std::string& data);

    // --- 心跳机制 ---
    /**
     * @brief 更新会话的最后活跃时间。
     * 在每次成功收到客户端数据时调用。
     */
    void HeartBeat();

    /**
     * @brief 检查会话是否仍然存活。
     * @param timeout_seconds 超时秒数。
     * @return 如果在超时时间内有过活动，则返回true；否则返回false。
     */
    bool IsAlive(int timeout_seconds = 60) const;

    // --- 用户信息 ---
    /**
     * @brief 设置该会话关联的用户名。
     * @param username 登录的用户名。
     */
    void SetUsername(const std::string& username);

    /**
     * @brief 获取该会话关联的用户名。
     * @return 如果已登录则返回用户名，否则返回空字符串。
     */
    const std::string& GetUsername() const;

    /**
     * @brief 检查会话是否已经登录。
     * @return 如果已登录则返回true，否则返回false。
     */
    bool IsLoggedIn() const;

private:
    // --- 异步读取逻辑 ---
    void DoReadHeader();
    void HandleReadHeader(const boost::system::error_code& error, size_t bytes_transferred);
    void DoReadBody();
    void HandleReadBody(const boost::system::error_code& error, size_t bytes_transferred);

    // --- 异步发送逻辑 ---
    void DoWrite();
    void HandleWrite(const boost::system::error_code& error, size_t bytes_transferred);

    io_context& _io_context;
    tcp::socket _socket;
    CServer* _server;
    std::string _uuid;
    bool _is_closed;

    // --- 用户状态 ---
    std::string _username;
    bool _is_logged_in;

    // --- 接收数据相关 ---
    MsgHeader _recv_header;
    std::vector<char> _recv_body_buffer;

    // --- 发送数据相关 ---
    std::deque<MessagePtr> _send_queue; 
    std::mutex _send_mutex;

    // --- 心跳机制相关 ---
    std::chrono::steady_clock::time_point _last_active_time;
};