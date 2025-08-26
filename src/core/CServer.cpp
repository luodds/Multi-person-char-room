#include "../../include/core/CServer.h"
#include <iostream>

/**
 * @brief CServer的构造函数。
 * @param io_context Asio的I/O上下文。
 * @param port 服务器监听的端口。
 */
CServer::CServer(io_context& io_context, short port)
    : _io_context(io_context),
      // 初始化acceptor，使其监听在指定端口的IPv4地址上
      _acceptor(io_context, tcp::endpoint(tcp::v4(), port)),
      _heartbeat_timer(io_context) { // 初始化定时器
    std::cout << "Server started on port " << port << std::endl;
    // 开始接受第一个连接
    DoAccept();
}

CServer::~CServer() {
    // 1. 停止接受新连接
    _acceptor.close();

    // 2. 取消心跳定时器，防止其回调在对象销毁后触发
    _heartbeat_timer.cancel();

    std::cout << "Server destructed" << std::endl;
}

/**
 * @brief 从会话管理器中移除一个指定的会话。
 * @param uuid 要移除的会话的UUID。
 */
void CServer::ClearSession(const std::string& uuid) {
    // 使用 lock_guard 来自动管理互斥锁的加锁和解锁，确保线程安全
    std::lock_guard<std::mutex> lock(_sessions_mutex);
    _sessions.erase(uuid);
    std::cout << "Session cleared: " << uuid << ", current sessions: " << _sessions.size() << std::endl;
}

/**
 * @brief 启动心跳检测。
 * @param check_interval_seconds 检查间隔（秒）。
 */
void CServer::StartHeartbeatCheck(int check_interval_seconds) {
    _heartbeat_interval = check_interval_seconds;
    std::cout << "Heartbeat check started with interval: " << _heartbeat_interval << " seconds." << std::endl;
    
    // 设置定时器的首次到期时间
    _heartbeat_timer.expires_after(std::chrono::seconds(_heartbeat_interval));
    
    // 异步等待定时器到期，到期后调用 CheckHeartbeat
    _heartbeat_timer.async_wait([this](const boost::system::error_code& ec) {
        if (!ec) {
            CheckHeartbeat();
        }
    });
}

/**
 * @brief 启动一个异步接受操作。
 */
void CServer::DoAccept() {
    // 创建一个新的CSession对象来准备接收下一个连接。
    auto new_session = std::make_shared<CSession>(_io_context, this);
    
    // 调用acceptor的async_accept方法，开始异步等待新连接。
    _acceptor.async_accept(new_session->GetSocket(),
        [this, new_session](const boost::system::error_code& error) {
            HandleAccept(new_session, error);
        });
}

/**
 * @brief 处理异步接受操作完成后的结果。
 * @param session 为这个新连接创建的会话对象。
 * @param error 操作的错误码。
 */
void CServer::HandleAccept(std::shared_ptr<CSession> session, const boost::system::error_code& error) {
    if (!error) {
        session->Start();
        std::lock_guard<std::mutex> lock(_sessions_mutex);
        _sessions.emplace(session->GetUuid(), session);
        std::cout << "Accepted new connection, uuid: " << session->GetUuid() << ", total sessions: " << _sessions.size() << std::endl;
    } else {
        std::cerr << "Accept error: " << error.message() << std::endl;
    }
    DoAccept();
}

/**
 * @brief 检查所有会话的心跳。
 */
void CServer::CheckHeartbeat() {
    std::cout << "Checking heartbeats..." << std::endl;
    std::vector<std::string> timeout_sessions;

    // 遍历所有会话，找出超时的
    {
        std::lock_guard<std::mutex> lock(_sessions_mutex);
        for (const auto& pair : _sessions) {
            // 假设超时时间为心跳间隔的两倍
            if (!pair.second->IsAlive(_heartbeat_interval * 2)) {
                timeout_sessions.push_back(pair.first);
            }
        }
    }

    // 关闭所有超时的会话
    for (const auto& uuid : timeout_sessions) {
        std::lock_guard<std::mutex> lock(_sessions_mutex);
        auto it = _sessions.find(uuid);
        if (it != _sessions.end()) {
            std::cout << "Session timeout, closing: " << uuid << std::endl;
            it->second->Close(); // Close会调用ClearSession来移除
        }
    }

    // 重新设置定时器，形成循环
    _heartbeat_timer.expires_after(std::chrono::seconds(_heartbeat_interval));
    _heartbeat_timer.async_wait([this](const boost::system::error_code& ec) {
        if (!ec) {
            CheckHeartbeat();
        }
    });
}