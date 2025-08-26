#pragma once
#include <queue>
#include <mutex>
#include <condition_variable>

/**
 * @brief 线程安全的队列（生产者-消费者模型）
 * 
 * 使用 std::mutex 保证多线程对队列的安全访问，
 * 使用 std::condition_variable 实现阻塞等待（适合任务队列、线程池等场景）。
 * 
 * 模板参数：
 *   T - 队列中存放的数据类型（例如 std::function<void()> 用于线程池的任务）。
 */
template<typename T>
class SafeQueue {
public:
    /**
     * @brief 向队列中推入一个任务（生产者）
     * @param task 要加入队列的元素
     * 
     * 这里使用 std::lock_guard 自动加锁解锁，
     * 确保 push 操作在多线程下不会出现竞争条件。
     * 
     * push 后调用 notify_one()，唤醒一个正在等待 pop() 的消费者线程。
     */
    void push(T task) {
        std::lock_guard<std::mutex> lock(_mutex);
        _queue.push(std::move(task)); // 使用 std::move 避免不必要的拷贝
        _cond.notify_one();           // 通知一个等待中的线程
    }

    /**
     * @brief 从队列中取出一个任务（消费者）
     * @return 返回队列中的一个元素
     * 
     * 如果队列为空，会阻塞等待，直到有新的元素被 push()。
     * 使用 condition_variable::wait 来避免忙等。
     */
    T pop() {
        std::unique_lock<std::mutex> lock(_mutex);
        // 如果队列为空，则阻塞等待，直到 _cond 被 notify
        _cond.wait(lock, [this] { return !_queue.empty(); });
        // 取出队列头元素
        T task = std::move(_queue.front());
        _queue.pop();
        return task;
    }

    /**
     * @brief 判断队列是否为空
     * @return true 表示队列为空，false 表示队列中有数据
     * 
     * 注意：即使返回 false，也不能保证随后的 pop() 一定不会阻塞，
     * 因为队列状态可能在函数返回后立刻被其他线程修改。
     */
    bool empty() {
        std::lock_guard<std::mutex> lock(_mutex);
        return _queue.empty();
    }

private:
    std::queue<T> _queue;              // 实际存放数据的标准队列
    std::mutex _mutex;                 // 互斥锁，保证多线程安全访问
    std::condition_variable _cond;     // 条件变量，用于线程同步（等待和唤醒）
};
