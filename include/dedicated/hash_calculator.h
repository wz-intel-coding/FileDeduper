#pragma once

#include <cstdint>
#include <filesystem>

// 计算文件内容的 64 位哈希。
// 当前实现：FNV-1a 64 位。调用方只依赖 compute()，以后换算法不影响调用方代码。
class HashCalculator
{
public:
    // 读取 filePath 的全部内容并返回哈希值。
    // 文件打不开或读取失败：抛出 std::runtime_error。
    std::uint64_t compute(const std::filesystem::path& filePath) const;
};
