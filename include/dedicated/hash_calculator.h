#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>

#include "dedup_options.h"

// 计算文件内容的 64 位哈希。
// 使用自研 FastHash64（64 字节 8 路并行 + 128 位乘法折叠），零第三方依赖；
// 非加密哈希，仅用于查重分桶，最终以逐字节确认兜底。
class HashCalculator
{
public:
    // 读取 filePath 的全部内容并返回哈希值。
    // 文件打不开或读取失败：抛出 std::runtime_error。
    // 若 cancel 非空且已取消：抛出 OperationCancelled。
    std::uint64_t compute(const std::filesystem::path& filePath,
                          const CancelToken* cancel = nullptr) const;

    // 快速指纹：读取文件头部 sampleSize 字节与尾部 sampleSize 字节拼接后的哈希。
    // 仅用于同大小文件的粗筛：内容相同的文件首尾必然相同，不会漏判；
    // 文件尾定位失败/读取失败抛 std::runtime_error；取消时抛 OperationCancelled。
    std::uint64_t computeQuick(const std::filesystem::path& filePath,
                               std::uintmax_t fileSize,
                               std::size_t sampleSize,
                               const CancelToken* cancel = nullptr) const;
};
