#include "hash_calculator.h"

#include <array>
#include <cstddef>
#include <fstream>
#include <stdexcept>

namespace
{
    constexpr std::uint64_t kFnvOffsetBasis = 14695981039346656037ULL;
    constexpr std::uint64_t kFnvPrime = 1099511628211ULL;
    constexpr std::size_t kBufferSize = 64 * 1024;   // 64 KB 分块读取
} // namespace

std::uint64_t HashCalculator::compute(const std::filesystem::path& filePath) const
{
    std::ifstream in(filePath, std::ios::binary);
    if (!in)
    {
        throw std::runtime_error("无法打开文件: " + filePath.u8string());
    }

    std::uint64_t hash = kFnvOffsetBasis;
    std::array<char, kBufferSize> buffer{};

    while (in)
    {
        in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize got = in.gcount();
        for (std::streamsize i = 0; i < got; ++i)
        {
            hash ^= static_cast<std::uint8_t>(buffer[static_cast<std::size_t>(i)]);
            hash *= kFnvPrime;
        }
    }

    if (!in.eof())
    {
        throw std::runtime_error("读取文件失败: " + filePath.u8string());
    }

    return hash;
}
