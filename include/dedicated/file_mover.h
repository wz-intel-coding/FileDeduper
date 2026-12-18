#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

#include "duplicate_finder.h"

// 一个待移动副本的计划 / 执行结果
struct MoveItem
{
    std::filesystem::path source;   // 源文件
    std::filesystem::path target;   // 备份目录中的目标路径
    bool moved = false;             // dry-run 模式下恒为 false
    std::string error;              // 成功或 dry-run 时为空
};

struct MoveOutcome
{
    std::vector<MoveItem> items;    // 所有计划移动的副本（按组、按组内顺序）
    std::size_t keptCount = 0;      // 每组保留的第一个文件数
    std::size_t movedCount = 0;     // 实际移动成功数（dry-run 时恒为 0）
    std::size_t failedCount = 0;    // 实际移动失败数（dry-run 时恒为 0）
};

// 把重复组中多余的副本安全移动到备份目录。
// 规则：
//   - 每组保留第一个文件，其余文件按相对扫描目录的路径移动到 backupDir；
//   - 目标重名时自动在扩展名前追加序号（如 copy.1.txt），绝不覆盖已有文件；
//   - 备份目录（含中间子目录）不存在时自动创建；
//   - 逐个处理，单个失败记录原因后继续，不中断其余文件；
//   - dryRun=true 时只生成计划并检查目标文件名，不创建目录、不移动文件。
// 不修改传入的 groups。
class FileMover
{
public:
    MoveOutcome move(const std::vector<DuplicateGroup>& groups,
                     const std::filesystem::path& scanDir,
                     const std::filesystem::path& backupDir,
                     bool dryRun) const;
};
