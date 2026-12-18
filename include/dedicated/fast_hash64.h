#pragma once

#include <cstddef>
#include <cstdint>

// 自研 64 位高速非加密哈希（零第三方依赖，面向大文件顺序读取）：
// - 128 字节以内走短输入快速路径；更长输入每 64 字节为一组，
//   4 路 SSE2 128 位累加器并行更新（每 16 字节一次 32x32 双路乘法），
//   非 SSE2 平台退化为 8 路标量 64x64->128 乘法折叠；
// - 尾部按 8/4/1 字节混合，结尾做 64 位雪崩混淆并混入总长度与种子；
// - 支持流式 update，同一字节流/同一平台无论分块方式，digest 结果一致；
// - 非加密哈希，仅用于查重分桶，最终由逐字节确认兜底；哈希值不持久化。
class FastHash64
{
public:
    explicit FastHash64(std::uint64_t seed = 0) noexcept;

    void update(const void* data, std::size_t size) noexcept;

    // 返回当前累计内容的 64 位哈希；不改变对象状态，可继续 update
    std::uint64_t digest() const noexcept;

    void reset(std::uint64_t seed = 0) noexcept;

private:
    void initializeAccumulators() noexcept;

    alignas(16) std::uint64_t acc_[8];
    std::uint64_t seed_;
    std::uint64_t totalSize_;
    unsigned char buffer_[128];
    std::size_t buffered_;
    bool accReady_;
};

// 一次性计算整块数据的哈希
std::uint64_t fastHash64(const void* data, std::size_t size, std::uint64_t seed = 0) noexcept;
