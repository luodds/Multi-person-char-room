#pragma once
#include <boost/asio.hpp>
#include <memory>
#include <string>
#include <map>
#include <mutex>
#include "CSession.h"

using namespace boost::asio;
using ip::tcp;

class CServer
{
public:
    /**
     * @brief 构造函数。
     * @param io_context Boost.Asio的io_context，是所有I/O操作的中心。
     * @param port 服务器要监听的端口号。
     */
    CServer(io_context& io_context, short port);
    ~CServer();

    /**
     * @brief 当一个会话关闭时，从服务器的会话列表中安全地移除它。
     * @param uuid 要移除的会话的唯一标识符。
     */
    void ClearSession(const std::string& uuid);

    /**
     * @brief 启动心跳检测定时器。
     * @param check_interval_seconds 定时器触发间隔（秒）。
     */
    void StartHeartbeatCheck(int check_interval_seconds = 15);

private:
    // 开始一个异步接受连接的操作
    void DoAccept();
    // 处理一个新接受的连接的回调函数
    void HandleAccept(std::shared_ptr<CSession> session, const boost::system::error_code& error);
    // 定期检查所有会话的心跳
    void CheckHeartbeat();

    io_context& _io_context; // io_context的引用，由外部（如main函数）传入和管理
    tcp::acceptor _acceptor; // 接受器，用于监听和接受新的TCP连接

    // 存储所有活动会话的map。
    // key是CSession的UUID，value是CSession的共享指针。
    std::map<std::string, std::shared_ptr<CSession>> _sessions;
    
    // 互斥锁，用于保护对_sessions map的并发访问。
    std::mutex _sessions_mutex;

    // 心跳检测定时器
    steady_timer _heartbeat_timer;
    int _heartbeat_interval;
};