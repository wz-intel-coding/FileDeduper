#pragma once

#include <cstdint>
#include <filesystem>

struct FileEntry
{
    std::filesystem::path path;
    std::uintmax_t size = 0;
};
