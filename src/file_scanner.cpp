#include "file_scanner.h"

#include <stdexcept>
#include <system_error>

namespace fs = std::filesystem;

std::vector<FileEntry> FileScanner::scan(const fs::path& directory) const
{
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
        const bool isRegular = !entryEc && !isSymlink && entry.is_regular_file(entryEc);

        if (isRegular && !entryEc)
        {
            const auto size = entry.file_size(entryEc);
            if (!entryEc)
            {
                files.push_back(FileEntry{ entry.path(), size });
            }
        }
        // entryEc != 0 或不是普通文件：跳过该项，不中断整体扫描

        it.increment(ec);
        if (ec)
        {
            ec.clear(); // 单个子项出错，清掉错误码继续
        }
    }

    return files;
}
