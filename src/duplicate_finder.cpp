#include "duplicate_finder.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <fstream>
#include <string>
#include <stdexcept>
#include <utility>
#include <vector>

#include "hash_calculator.h"

namespace
{
    constexpr std::size_t kCompareBufferSize = 64 * 1024;

    // 按块逐字节比较两个文件内容是否完全相同；打开失败抛 std::runtime_error。
    bool filesEqual(const std::filesystem::path& a, const std::filesystem::path& b)
    {
        std::ifstream fa(a, std::ios::binary);
        std::ifstream fb(b, std::ios::binary);
        if (!fa || !fb)
        {
            throw std::runtime_error("无法打开文件进行比较: " + a.u8string() + " / " + b.u8string());
        }

        std::vector<char> bufA(kCompareBufferSize);
        std::vector<char> bufB(kCompareBufferSize);

        while (true)
        {
            fa.read(bufA.data(), static_cast<std::streamsize>(bufA.size()));
            fb.read(bufB.data(), static_cast<std::streamsize>(bufB.size()));
            const std::streamsize gotA = fa.gcount();
            const std::streamsize gotB = fb.gcount();

            if (gotA != gotB)
            {
                return false;
            }
            if (gotA == 0)
            {
                return true;   // 两边同时读到末尾
            }
            if (std::memcmp(bufA.data(), bufB.data(), static_cast<std::size_t>(gotA)) != 0)
            {
                return false;
            }
        }
    }
} // namespace

std::vector<FileGroup> DuplicateFinder::groupBySize(const std::vector<FileEntry>& files) const
{
    std::vector<FileEntry> sorted = files;

    std::sort(sorted.begin(), sorted.end(),
        [](const FileEntry& a, const FileEntry& b) { return a.size < b.size; });

    std::vector<FileGroup> groups;
    auto groupBegin = sorted.begin();
    while (groupBegin != sorted.end())
    {
        auto groupEnd = groupBegin + 1;
        while (groupEnd != sorted.end() && groupEnd->size == groupBegin->size)
        {
            ++groupEnd;
        }

        if (groupEnd - groupBegin >= 2)
        {
            groups.emplace_back(groupBegin, groupEnd);
        }
        groupBegin = groupEnd;
    }

    return groups;
}

std::vector<DuplicateGroup> DuplicateFinder::findDuplicates(const std::vector<FileEntry>& files,
                                                            std::vector<std::string>* warnings) const
{
    auto addWarning = [warnings](const std::string& message)
    {
        if (warnings != nullptr)
        {
            warnings->push_back(message);
        }
    };

    const HashCalculator hasher;
    std::vector<DuplicateGroup> result;
    std::size_t nextGroupNo = 1;

    const std::vector<FileGroup> candidateGroups = groupBySize(files);

    for (const FileGroup& sizeGroup : candidateGroups)
    {
        // 第二层：对同大小文件算哈希，记录 (哈希值, 在 sizeGroup 中的下标)
        std::vector<std::pair<std::uint64_t, std::size_t>> hashed;
        hashed.reserve(sizeGroup.size());
        for (std::size_t i = 0; i < sizeGroup.size(); ++i)
        {
            try
            {
                hashed.emplace_back(hasher.compute(sizeGroup[i].path), i);
            }
            catch (const std::exception& ex)
            {
                // 单个文件读不了：跳过该文件，继续处理其余文件
                addWarning(ex.what());
            }
        }

        std::sort(hashed.begin(), hashed.end(),
            [](const std::pair<std::uint64_t, std::size_t>& lhs,
                const std::pair<std::uint64_t, std::size_t>& rhs)
            {
                return lhs.first < rhs.first;
            });

        // 逐个处理哈希相同的桶
        auto bucketBegin = hashed.begin();
        while (bucketBegin != hashed.end())
        {
            auto bucketEnd = bucketBegin + 1;
            while (bucketEnd != hashed.end() && bucketEnd->first == bucketBegin->first)
            {
                ++bucketEnd;
            }

            if (bucketEnd - bucketBegin >= 2)
            {
                // 第三层：桶内逐字节确认。哈希相同不代表内容相同，按真实内容再分一次子组
                std::vector<std::vector<std::size_t>> subgroups;
                for (auto it = bucketBegin; it != bucketEnd; ++it)
                {
                    const std::size_t fileIndex = it->second;
                    bool placed = false;
                    bool comparisonFailed = false;
                    for (auto& sub : subgroups)
                    {
                        try
                        {
                            if (filesEqual(sizeGroup[fileIndex].path, sizeGroup[sub.front()].path))
                            {
                                sub.push_back(fileIndex);
                                placed = true;
                                break;
                            }
                        }
                        catch (const std::exception& ex)
                        {
                            // 单个文件无法打开/比较：跳过该文件并记为警告
                            addWarning(ex.what());
                            comparisonFailed = true;
                            break;
                        }
                    }
                    if (!placed && !comparisonFailed)
                    {
                        subgroups.push_back({ fileIndex });
                    }
                }

                for (const auto& sub : subgroups)
                {
                    if (sub.size() < 2)
                    {
                        continue;
                    }

                    DuplicateGroup group;
                    group.groupNo = nextGroupNo++;
                    for (std::size_t idx : sub)
                    {
                        group.files.push_back(sizeGroup[idx]);
                    }
                    group.singleSize = group.files.front().size;
                    group.totalSize = group.singleSize * static_cast<std::uintmax_t>(group.files.size());
                    group.reclaimable = group.singleSize * static_cast<std::uintmax_t>(group.files.size() - 1);
                    result.push_back(std::move(group));
                }
            }

            bucketBegin = bucketEnd;
        }
    }

    return result;
}
