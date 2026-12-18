#include "thread_pool.h"

#include <algorithm>

std::size_t resolveThreadCount(std::size_t requested) noexcept
{
    if (requested != 0)
    {
        return requested < kMaxThreadCount ? requested : kMaxThreadCount;
    }

    const unsigned hardware = std::thread::hardware_concurrency();
    const std::size_t available = hardware == 0 ? 1 : static_cast<std::size_t>(hardware);
    return available < kAutoThreadCap ? available : kAutoThreadCap;
}

ThreadPool::ThreadPool(std::size_t threadCount)
{
    const std::size_t count = resolveThreadCount(threadCount);
    workers_.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        workers_.emplace_back([this] { workerLoop(); });
    }
}

ThreadPool::~ThreadPool()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    workCv_.notify_all();
    for (std::thread& worker : workers_)
    {
        if (worker.joinable())
        {
            worker.join();
        }
    }
}

void ThreadPool::workerLoop()
{
    while (true)
    {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            workCv_.wait(lock, [this] { return stop_ || !tasks_.empty(); });
            if (stop_ && tasks_.empty())
            {
                return;
            }
            task = std::move(tasks_.front());
            tasks_.pop();
        }
        task();
    }
}

void ThreadPool::parallelFor(std::size_t count, const std::function<void(std::size_t)>& task)
{
    if (count == 0)
    {
        return;
    }

    // 单任务或单线程直接在当前线程执行，避免线程切换开销
    if (count == 1 || workers_.size() <= 1)
    {
        for (std::size_t i = 0; i < count; ++i)
        {
            task(i);
        }
        return;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        firstException_ = nullptr;
        pending_ = count;
        for (std::size_t i = 0; i < count; ++i)
        {
            tasks_.push([this, i, &task] {
                try
                {
                    task(i);
                }
                catch (...)
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (!firstException_)
                    {
                        firstException_ = std::current_exception();
                    }
                }
                std::lock_guard<std::mutex> lock(mutex_);
                if (--pending_ == 0)
                {
                    doneCv_.notify_one();
                }
            });
        }
    }
    workCv_.notify_all();

    std::unique_lock<std::mutex> lock(mutex_);
    doneCv_.wait(lock, [this] { return pending_ == 0; });
    const std::exception_ptr exception = firstException_;
    firstException_ = nullptr;
    lock.unlock();

    if (exception)
    {
        std::rethrow_exception(exception);
    }
}
