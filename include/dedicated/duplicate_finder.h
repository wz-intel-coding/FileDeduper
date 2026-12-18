#pragma once

#include <vector>

#include "file_entry.h"

// 一组"大小相同、可能重复"的文件
using FileGroup = std::vector<FileEntry>;

// 负责找出重复候选：阶段 2 先按大小分组，阶段 3 再加哈希与逐字节确认。
// 不做输入输出。
class DuplicateFinder
{
public:
    // 按文件大小分组，返回所有"组内文件数 >= 2"的组。
    // 组按大小升序排列；组内文件顺序不保证（std::sort 不稳定）。
    // 不修改传入的 files。
    std::vector<FileGroup> groupBySize(const std::vector<FileEntry>& files) const;
};

