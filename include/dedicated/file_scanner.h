#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

#include "file_entry.h"

class FileScanner
{
public:
    std::vector<FileEntry> scan(const std::filesystem::path& directory) const;
};
