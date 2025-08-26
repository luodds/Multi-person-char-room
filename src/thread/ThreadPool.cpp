#include "../../include/thread/ThreadPool.h"
#include "../../include/core/LogicSystem.h"

// WorkerThread 是每个工作线程的主循环函数
void ThreadPool::WorkerThread() {
    while (true) {
        // 从任务队列中弹出一个任务，如果队列为空，则线程会在此阻塞等待
        Task task = _taskQueue.pop();

        // 检查任务是否为空任务（停止信号）
        // session 和 request 都为 nullptr 是我们定义的停止信号
        if (task.session == nullptr && task.request == nullptr) {
            // 收到停止信号，退出循环
            break;
        }

        // 确保任务有效
        if (task.session && task.request) {
            // 将任务投递给业务逻辑系统进行处理
            // 访问 task.request 的 header.msg_id 来替代原来的 task.request->msg_id
            _logicSystem->PostLogicMessage(task.request->header.msg_id, task.session, task.request->body.data(), task.request->body.size());
        }
    }
}
