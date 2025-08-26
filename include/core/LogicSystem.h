#pragma once
#include "../network/Message.h"
#include <functional>
#include <unordered_map>
#include <memory>

// 前向声明 CSession 类，避免头文件循环依赖。
// 在这里我们只需要 CSession 的指针类型，不需要它的完整定义。
class CSession; 

// 使用类型别名定义会话指针，方便使用。
using SessionPtr = std::shared_ptr<CSession>;

// 定义消息处理函数的类型。
// 这是一个 std::function 对象，可以包装任何可调用对象（如普通函数、lambda表达式、成员函数等）。
// 它接受一个会话指针、一个指向消息体数据的常量指针和消息体的长度作为参数。
// using MsgHandler = std::function<void(SessionPtr, const char*, int)>;

/**
 * @class LogicSystem
 * @brief 业务逻辑系统，负责分发和处理消息。
 *
 * 该类作为网络层和具体业务逻辑之间的桥梁。
 * 它维护一个从消息ID到处理函数的映射表。
 * 当网络层（CSession）收到一个完整的消息后，会将其投递到本系统。
 * 本系统根据消息ID查找并调用对应的处理函数，从而执行具体的业务逻辑。
 * 这种设计使得网络IO与业务逻辑完全解耦，便于扩展和维护。
 */
class LogicSystem {
public:
    // 为消息处理函数定义一个清晰的类型别名
    using MsgHandler = std::function<void(SessionPtr, const char*, int)>;

    ~LogicSystem();

    /**
     * @brief 注册消息处理函数。
     * @param msg_id 要处理的消息ID。
     * @param handler 用于处理该消息的函数。
     */
    void RegisterHandler(uint16_t msg_id, MsgHandler handler);

    /**
     * @brief 投递逻辑消息。
     * 当CSession收到一个消息后，会调用此函数。
     * @param msg_id 消息的ID。
     * @param session 收到该消息的会话。
     * @param body_data 指向消息体数据的指针。
     * @param body_len 消息体的长度。
     */
    void PostLogicMessage(uint16_t msg_id, SessionPtr session, const char* body_data, int body_len);

private:
    // 存储消息ID到其处理函数的映射表。
    // 使用 std::unordered_map 是因为它提供了平均O(1)的快速查找性能。
    std::unordered_map<uint16_t, MsgHandler> _handlers;
};