#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "file_entry.h"

class FileScanner
{
public:
    // 递归扫描 directory 下的普通文件（符号链接跳过）。
    // 目录本身不合法（空、不存在、不是目录、无法打开）抛 std::invalid_argument。
    // 单个子项读取失败或遍历中断时跳过并记录到 *warnings（若提供），
    // 返回结果可能不完整但不会静默。
    std::vector<FileEntry> scan(const std::filesystem::path& directory,
                                std::vector<std::string>* warnings = nullptr) const;
};
