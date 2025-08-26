#include "../include/core/CServer.h"
#include "../include/utils/Constants.h"
#include "../include/core/LogicSystem.h"
#include "../include/thread/ThreadPool.h"
#include "../include/core/MsgHandler.h" // 引入新的消息处理模块
#include <iostream>
#include <string>
#include <boost/asio.hpp>

int main() {
    try {
        // 1. 创建业务逻辑系统
        LogicSystem logic_system;
        
        // 2. 注册所有消息处理器
        MsgHandler::RegisterHandlers(logic_system);
        std::cout << "Message handlers registered." << std::endl;

        // 3. 启动业务逻辑线程池
        unsigned int thread_count = std::thread::hardware_concurrency();
        if (thread_count == 0) {
            thread_count = 2; // 备用值
        }
        ThreadPool::getInstance().Start(thread_count, &logic_system);
        std::cout << "Logic thread pool started with " << thread_count << " threads." << std::endl;

        // 4. 创建Boost.Asio的核心I/O对象
        boost::asio::io_context io_context;

        // 5. 创建CServer服务器对象
        CServer server(io_context, SERVER_PORT);

        // 6. 启动服务器心跳检测
        server.StartHeartbeatCheck();

        // 7. 启动服务器的事件循环
        io_context.run();

    } catch (const std::exception& e) {
        // 捕获并打印所有标准异常
        std::cerr << "Exception: " << e.what() << std::endl;
    }

    return 0;
}