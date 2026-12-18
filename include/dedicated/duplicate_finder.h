#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "dedup_options.h"
#include "file_entry.h"

// 一组"大小相同、可能重复"的文件
using FileGroup = std::vector<FileEntry>;

// 一组内容完全相同的文件（至少 2 个）
struct DuplicateGroup
{
    std::size_t groupNo = 0;         // 组编号，从 1 开始
    std::vector<FileEntry> files;    // 组内文件
    std::uintmax_t singleSize = 0;   // 单个文件的大小（组内一致）
    std::uintmax_t totalSize = 0;    // 组内全部文件的总大小
    std::uintmax_t reclaimable = 0;  // 可释放空间 = singleSize * (files.size() - 1)
};

// 负责找出重复文件：先按大小粗筛，再比哈希，最后逐字节确认。
// 不做输入输出。
class DuplicateFinder
{
public:
    // 第一层粗筛：按大小分组，返回所有"组内文件数 >= 2"的候选组。
    // 组按大小升序排列；组内文件顺序不保证。
    std::vector<FileGroup> groupBySize(const std::vector<FileEntry>& files) const;

    // 完整判定：大小相同 -> 快速指纹（大文件首尾采样）-> 全量哈希 -> 逐字节确认，
    // 返回所有真正的重复组。组编号从 1 开始；不修改传入的 files。
    // - 线程数由 options.threadCount 控制（0 = 自动，上限 8）；结果顺序与线程数无关。
    // - 单个文件读取/比较失败时跳过该文件并继续，不中断整体；
    //   若提供 warnings，每条跳过原因会追加到 *warnings（顺序确定）。
    // - 若 cancel 非空且被取消，抛出 OperationCancelled。
    // - 若提供 progress，会收到各阶段进度与最终 Completed 事件（内部已串行化）。
    std::vector<DuplicateGroup> findDuplicates(const std::vector<FileEntry>& files,
                                               std::vector<std::string>* warnings = nullptr,
                                               const DedupOptions& options = {},
                                               const CancelToken* cancel = nullptr,
                                               const ProgressCallback& progress = nullptr) const;
};
