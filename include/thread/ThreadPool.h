#pragma once
#include <vector>
#include <thread>
#include <functional>
#include "../network/SafeQueue.h"
#include "../core/CSession.h"
#include "../network/Message.h"

// 前向声明 LogicSystem，避免循环依赖
class LogicSystem;

// 定义任务结构体
// 这个结构体包装了需要业务逻辑线程处理的所有信息
struct Task {
    std::shared_ptr<CSession> session; // 哪个会话发来的任务
    MessagePtr request;                // 任务的具体内容
};

class ThreadPool {
public:
    // 禁止拷贝和移动
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    // 获取线程池单例
    static ThreadPool& getInstance() {
        static ThreadPool instance;
        return instance;
    }

    // 启动线程池
    void Start(unsigned int numThreads, LogicSystem* logicSystem) {
        _logicSystem = logicSystem;
        for (unsigned int i = 0; i < numThreads; ++i) {
            // 创建工作线程，每个线程都运行 WorkerThread 函数
            _workers.emplace_back(&ThreadPool::WorkerThread, this);
        }
    }

    // 停止线程池
    void Stop() {
        // 向任务队列中放入足够多的空任务，以唤醒所有等待的线程
        for (size_t i = 0; i < _workers.size(); ++i) {
            PostTask(Task{nullptr, nullptr});
        }

        // 等待所有工作线程执行完毕
        for (auto& worker : _workers) {
            if (worker.joinable()) {
                worker.join();
            }
        }
    }

    // 向线程池提交任务
    void PostTask(Task task) {
        _taskQueue.push(std::move(task));
    }

private:
    // 私有构造函数，确保单例模式
    ThreadPool() = default;
    ~ThreadPool() {
        // 在析构时确保线程池已停止
        if (!_workers.empty()) {
            Stop();
        }
    }

    // 工作线程的执行函数
    void WorkerThread();

    std::vector<std::thread> _workers; // 存储所有工作线程
    SafeQueue<Task> _taskQueue;        // 线程安全的任务队列
    LogicSystem* _logicSystem;         // 指向业务逻辑系统
};