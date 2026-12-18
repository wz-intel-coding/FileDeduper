#include "file_scanner.h"

#include <stdexcept>
#include <system_error>

namespace fs = std::filesystem;

std::vector<FileEntry> FileScanner::scan(const fs::path& directory,
                                         std::vector<std::string>* warnings) const
{
    auto addWarning = [warnings](const std::string& message)
    {
        if (warnings != nullptr)
        {
            warnings->push_back(message);
        }
    };

    if (directory.empty())
    {
        throw std::invalid_argument("扫描目录不能为空");
    }

    std::error_code ec;
    const bool exists = fs::exists(directory, ec);
    if (ec)
    {
        throw std::invalid_argument("无法访问目录: " + directory.u8string() + " (" + ec.message() + ")");
    }
    if (!exists)
    {
        throw std::invalid_argument("目录不存在: " + directory.u8string());
    }
    if (!fs::is_directory(directory, ec) || ec)
    {
        throw std::invalid_argument("路径不是目录: " + directory.u8string());
    }

    std::vector<FileEntry> files;

    // skip_permission_denied：遇到无权限的子目录直接跳过，而不是抛异常
    fs::recursive_directory_iterator it(directory, fs::directory_options::skip_permission_denied, ec);
    const fs::recursive_directory_iterator end;
    if (ec)
    {
        throw std::invalid_argument("无法打开目录: " + directory.u8string() + " (" + ec.message() + ")");
    }

    while (it != end)
    {
        const fs::directory_entry& entry = *it;

        std::error_code entryEc;
        const bool isSymlink = entry.is_symlink(entryEc);
        if (entryEc)
        {
            addWarning("无法读取文件类型，已跳过: " + entry.path().u8string() + " (" + entryEc.message() + ")");
        }
        else if (!isSymlink)
        {
            const bool isRegular = entry.is_regular_file(entryEc);
            if (entryEc)
            {
                addWarning("无法读取文件类型，已跳过: " + entry.path().u8string() + " (" + entryEc.message() + ")");
            }
            else if (isRegular)
            {
                const auto size = entry.file_size(entryEc);
                if (entryEc)
                {
                    addWarning("无法读取文件大小，已跳过: " + entry.path().u8string() + " (" + entryEc.message() + ")");
                }
                else
                {
                    files.push_back(FileEntry{ entry.path(), size });
                }
            }
        }
        // 符号链接、目录：按设计跳过

        it.increment(ec);
        if (ec)
        {
            // 递增失败后迭代器可能已到末尾，不能假设清掉错误码就能继续
            addWarning("遍历目录出错，扫描结果可能不完整: " + ec.message());
            break;
        }
    }

    return files;
}
