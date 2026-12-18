#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>

// 线程数上限与自动模式（0）的硬件线程数上限
inline constexpr std::size_t kMaxThreadCount = 64;
inline constexpr std::size_t kAutoThreadCap = 8;

// 操作取消令牌：线程安全，可在任意线程调用 cancel()
class CancelToken
{
public:
    void cancel() noexcept
    {
        cancelled_.store(true, std::memory_order_relaxed);
    }

    bool isCancelled() const noexcept
    {
        return cancelled_.load(std::memory_order_relaxed);
    }

    void reset() noexcept
    {
        cancelled_.store(false, std::memory_order_relaxed);
    }

private:
    std::atomic<bool> cancelled_{ false };
};

// 用户主动取消时抛出的异常；不能被当作普通文件读取失败而忽略
class OperationCancelled : public std::exception
{
public:
    const char* what() const noexcept override
    {
        return "操作已取消";
    }
};

// 查重流水线阶段
enum class DedupPhase
{
    Fingerprinting,  // 同大小文件的首尾采样快速指纹
    Hashing,         // 全量哈希
    Verifying,       // 同哈希桶逐字节确认
    Completed        // 全部完成
};

struct ProgressInfo
{
    DedupPhase phase = DedupPhase::Completed;
    std::size_t completed = 0;
    std::size_t total = 0;
};

// 进度回调：可能在工作线程中被调用（框架内部已串行化，不会并发进入同一回调）
using ProgressCallback = std::function<void(const ProgressInfo&)>;

struct DedupOptions
{
    std::size_t threadCount = 0;                         // 0 = 自动（硬件线程数，上限 8）
    bool useQuickSignature = true;                       // 同大小文件先用首尾采样指纹粗筛
    std::uintmax_t quickSignatureThreshold = 64 * 1024;  // 文件大于该值才启用快速指纹
    std::size_t quickSignatureSampleSize = 4 * 1024;     // 首尾各采样的字节数
};
