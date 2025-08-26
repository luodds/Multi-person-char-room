#pragma once
#include "LogicSystem.h"

/**
 * @class MsgHandler
 * @brief 负责注册所有服务器端的消息处理函数。
 *
 * 这种设计的目的是将消息注册的逻辑与服务器的主流程（main.cpp）分离，
 * 使得消息处理部分可以独立地进行扩展和维护，提高了代码的模块化和可读性。
 * 当需要添加新的消息处理时，只需要修改这个类的 RegisterHandlers 方法即可。
 */
class MsgHandler {
public:
    /**
     * @brief 向LogicSystem注册所有的消息处理回调函数。
     * @param logicSystem 对业务逻辑系统的引用。
     */
    static void RegisterHandlers(LogicSystem& logicSystem);
};
