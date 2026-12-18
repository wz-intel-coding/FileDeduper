#include "hash_calculator.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "fast_hash64.h"

namespace
{
    constexpr std::size_t kBufferSize = 256 * 1024;   // 256 KB 分块读取
    constexpr std::uint64_t kQuickSeedMagic = 0x9E3779B97F4A7C15ULL;

    void checkCancelled(const CancelToken* cancel)
    {
        if (cancel != nullptr && cancel->isCancelled())
        {
            throw OperationCancelled();
        }
    }
} // namespace

std::uint64_t HashCalculator::compute(const std::filesystem::path& filePath,
                                      const CancelToken* cancel) const
{
    checkCancelled(cancel);

    std::ifstream in(filePath, std::ios::binary);
    if (!in)
    {
        throw std::runtime_error("无法打开文件: " + filePath.u8string());
    }

    std::vector<unsigned char> buffer(kBufferSize);

    // 第一次读取就命中末尾（文件不超过一个缓冲区）：直接走一次性快速路径
    in.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
    std::streamsize got = in.gcount();
    if (in.bad())
    {
        throw std::runtime_error("读取文件失败: " + filePath.u8string());
    }
    if (in.eof())
    {
        return fastHash64(buffer.data(), static_cast<std::size_t>(got), 0);
    }

    FastHash64 hasher;
    if (got > 0)
    {
        hasher.update(buffer.data(), static_cast<std::size_t>(got));
    }

    while (in)
    {
        checkCancelled(cancel);
        in.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
        got = in.gcount();
        if (got > 0)
        {
            hasher.update(buffer.data(), static_cast<std::size_t>(got));
        }
    }

    if (!in.eof())
    {
        throw std::runtime_error("读取文件失败: " + filePath.u8string());
    }

    return hasher.digest();
}

std::uint64_t HashCalculator::computeQuick(const std::filesystem::path& filePath,
                                           std::uintmax_t fileSize,
                                           std::size_t sampleSize,
                                           const CancelToken* cancel) const
{
    if (sampleSize == 0)
    {
        throw std::invalid_argument("快速指纹采样大小不能为 0");
    }
    checkCancelled(cancel);

    std::ifstream in(filePath, std::ios::binary);
    if (!in)
    {
        throw std::runtime_error("无法打开文件: " + filePath.u8string());
    }

    FastHash64 hasher(static_cast<std::uint64_t>(fileSize) ^ kQuickSeedMagic);
    std::vector<unsigned char> buffer(sampleSize);

    const std::uintmax_t headSize = std::min<std::uintmax_t>(fileSize, sampleSize);
    if (headSize > 0)
    {
        checkCancelled(cancel);
        in.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(headSize));
        if (in.gcount() != static_cast<std::streamsize>(headSize))
        {
            throw std::runtime_error("读取文件失败: " + filePath.u8string());
        }
        hasher.update(buffer.data(), static_cast<std::size_t>(headSize));
    }

    if (fileSize > sampleSize)
    {
        checkCancelled(cancel);
        in.clear();
        const std::uintmax_t tailOffset = fileSize - static_cast<std::uintmax_t>(sampleSize);
        in.seekg(static_cast<std::streamoff>(tailOffset), std::ios::beg);
        if (!in)
        {
            throw std::runtime_error("定位文件尾部失败: " + filePath.u8string());
        }
        in.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(sampleSize));
        if (in.gcount() != static_cast<std::streamsize>(sampleSize))
        {
            throw std::runtime_error("读取文件失败: " + filePath.u8string());
        }
        hasher.update(buffer.data(), sampleSize);
    }

    return hasher.digest();
}
