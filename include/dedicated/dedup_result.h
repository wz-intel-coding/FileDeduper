#pragma once

#include <cstddef>
#include <filesystem>
#include <vector>

#include "duplicate_finder.h"

// 一次扫描 + 查重的完整结果，也是结果文件要保存的内容
struct DedupResult
{
    std::filesystem::path scanDir;       // 被扫描的目录
    std::size_t scannedFileCount = 0;    // 扫描到的普通文件总数
    std::vector<DuplicateGroup> groups;  // 所有重复组
};
