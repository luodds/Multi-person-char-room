#include "../../include/core/LogicSystem.h"
#include <iostream>



LogicSystem::~LogicSystem() {
    std::cout << "LogicSystem destructed" << std::endl;
}

/**
 * @brief 注册指定消息ID的处理函数。
 * @param msg_id 消息ID。
 * @param handler 处理该消息的回调函数。
 */
void LogicSystem::RegisterHandler(uint16_t msg_id, MsgHandler handler) {
    // 检查是否已经为该msg_id注册了处理函数
    if (_handlers.find(msg_id) != _handlers.end()) {
        // 如果已经存在，打印一个警告，因为旧的处理函数将被覆盖。
        std::cout << "Warning: Msg ID " << msg_id << " handler is being replaced." << std::endl;
    }
    _handlers[msg_id] = handler; // 注册或更新处理函数
    std::cout << "Registered handler for Msg ID " << msg_id << std::endl;
}

/**
 * @brief 投递消息给对应的处理函数。
 * @param msg_id 消息ID。
 * @param session 产生该消息的会话指针。
 * @param body_data 指向消息体数据的指针。
 * @param body_len 消息体的长度。
 */
void LogicSystem::PostLogicMessage(uint16_t msg_id, SessionPtr session, const char* body_data, int body_len) {
    auto it = _handlers.find(msg_id);
    if (it != _handlers.end()) {
        // 如果找到了对应的处理函数，则调用它
        // it->second 就是注册的 MsgHandler
        it->second(session, body_data, body_len);
    } else {
        // 如果没有找到处理函数，打印错误日志。
        // 在实际项目中，这里可能需要更复杂的错误处理逻辑。
        std::cout << "Error: No handler found for Msg ID " << msg_id << std::endl;
    }
}                     