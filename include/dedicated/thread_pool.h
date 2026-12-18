#pragma once

#include <condition_variable>
#include <cstddef>
#include <exception>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

#include "dedup_options.h"

// 解析线程数：requested == 0 时自动取 min(hardware_concurrency, kAutoThreadCap)；
// 显式值钳制在 1..kMaxThreadCount。
std::size_t resolveThreadCount(std::size_t requested) noexcept;

// 轻量固定线程池：parallelFor 把 count 个索引任务分发给工作线程并等待全部完成。
// 任务内部应自行捕获业务异常；若仍抛出，捕获第一个 std::exception_ptr 并在 parallelFor 返回时重抛。
// 不可在池的工作线程内递归调用 parallelFor。
class ThreadPool
{
public:
    explicit ThreadPool(std::size_t threadCount);
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    std::size_t threadCount() const noexcept { return workers_.size(); }

    void parallelFor(std::size_t count, const std::function<void(std::size_t)>& task);

private:
    void workerLoop();

    std::vector<std::thread> workers_;
    std::mutex mutex_;
    std::condition_variable workCv_;
    std::condition_variable doneCv_;
    std::queue<std::function<void()>> tasks_;
    bool stop_ = false;
    std::size_t pending_ = 0;
    std::exception_ptr firstException_;
};
