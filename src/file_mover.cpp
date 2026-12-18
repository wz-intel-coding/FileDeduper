#include "file_mover.h"

#include <exception>
#include <set>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace
{
    namespace fs = std::filesystem;

    // 把 filePath 转成相对 scanDir 的路径；无法安全转换时退化为仅文件名
    fs::path relativePathUnder(const fs::path& filePath, const fs::path& scanDir)
    {
        const fs::path base = scanDir.lexically_normal();
        const fs::path full = filePath.lexically_normal();
        fs::path rel = full.lexically_relative(base);
        if (rel.empty() || rel == "." || rel.is_absolute())
        {
            return filePath.filename();
        }
        if (*rel.begin() == fs::path(".."))
        {
            return filePath.filename();
        }
        return rel;
    }

    bool targetIsTaken(const fs::path& path, const std::set<fs::path>& reserved)
    {
        if (reserved.find(path) != reserved.end())
        {
            return true;
        }
        std::error_code ec;
        const bool exists = fs::exists(path, ec);
        return !ec && exists;
    }

    // 生成不与磁盘已有文件、也不与本次已规划目标冲突的路径
    bool makeUniqueTarget(const fs::path& desired, const std::set<fs::path>& reserved, fs::path& out)
    {
        if (!targetIsTaken(desired, reserved))
        {
            out = desired;
            return true;
        }

        const fs::path parent = desired.parent_path();
        const fs::path extension = desired.extension();
        for (int n = 1; n <= 100000; ++n)
        {
            fs::path name = desired.stem();
            name += fs::path("." + std::to_string(n));
            name += extension;
            const fs::path candidate = parent / name;
            if (!targetIsTaken(candidate, reserved))
            {
                out = candidate;
                return true;
            }
        }
        return false;
    }
} // namespace

MoveOutcome FileMover::move(const std::vector<DuplicateGroup>& groups,
                            const std::filesystem::path& scanDir,
                            const std::filesystem::path& backupDir,
                            bool dryRun) const
{
    if (backupDir.empty())
    {
        throw std::invalid_argument("备份目录不能为空");
    }

    MoveOutcome outcome;
    outcome.keptCount = groups.size();
    std::set<fs::path> reserved;

    for (const DuplicateGroup& group : groups)
    {
        if (group.files.empty())
        {
            continue;
        }

        // 每组保留第一个文件，从第二个开始移动
        for (std::size_t i = 1; i < group.files.size(); ++i)
        {
            MoveItem item;
            item.source = group.files[i].path;

            const fs::path desired = backupDir / relativePathUnder(item.source, scanDir);
            if (!makeUniqueTarget(desired, reserved, item.target))
            {
                item.error = "无法生成不冲突的目标文件名: " + desired.u8string();
                ++outcome.failedCount;
                outcome.items.push_back(std::move(item));
                continue;
            }
            reserved.insert(item.target);

            if (!dryRun)
            {
                try
                {
                    std::error_code ec;
                    fs::create_directories(item.target.parent_path(), ec);
                    if (ec)
                    {
                        item.error = "无法创建备份目录: " + ec.message();
                    }
                    else
                    {
                        const bool targetExists = fs::exists(item.target, ec);
                        if (ec)
                        {
                            item.error = "无法检查目标文件: " + ec.message();
                        }
                        else if (targetExists)
                        {
                            item.error = "目标文件已存在，拒绝覆盖: " + item.target.u8string();
                        }
                        else
                        {
                            fs::rename(item.source, item.target, ec);
                            if (ec)
                            {
                                item.error = "移动失败: " + ec.message();
                            }
                            else
                            {
                                item.moved = true;
                                ++outcome.movedCount;
                            }
                        }
                    }
                }
                catch (const std::exception& ex)
                {
                    item.error = std::string("移动失败: ") + ex.what();
                }

                if (!item.moved)
                {
                    ++outcome.failedCount;
                }
            }

            outcome.items.push_back(std::move(item));
        }
    }

    return outcome;
}
