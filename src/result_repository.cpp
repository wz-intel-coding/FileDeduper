#include "result_repository.h"

#include <charconv>
#include <cstdint>
#include <ctime>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{
    constexpr const char* kMagic = "FILEDEDUPER";
    constexpr std::uintmax_t kFormatVersion = 1;

    std::string nowText()
    {
        const std::time_t now = std::time(nullptr);
        std::tm tm{};
#ifdef _WIN32
        localtime_s(&tm, &now);
#else
        tm = *std::localtime(&now);
#endif
        char buf[32]{};
        std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);
        return buf;
    }

    // 去掉行尾的 \r，以及文件开头的 UTF-8 BOM
    void cleanLine(std::string& line, bool isFirstLine)
    {
        if (isFirstLine && line.size() >= 3 &&
            static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB &&
            static_cast<unsigned char>(line[2]) == 0xBF)
        {
            line.erase(0, 3);
        }
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
    }

    std::vector<std::string> splitTabs(const std::string& line)
    {
        std::vector<std::string> parts;
        std::size_t start = 0;
        while (true)
        {
            const std::size_t pos = line.find('\t', start);
            if (pos == std::string::npos)
            {
                parts.push_back(line.substr(start));
                break;
            }
            parts.push_back(line.substr(start, pos - start));
            start = pos + 1;
        }
        return parts;
    }

    bool parseUint(const std::string& text, std::uintmax_t& out)
    {
        if (text.empty())
        {
            return false;
        }
        std::uintmax_t value = 0;
        const char* begin = text.data();
        const char* end = begin + text.size();
        const std::from_chars_result res = std::from_chars(begin, end, value);
        if (res.ec != std::errc() || res.ptr != end)
        {
            return false;
        }
        out = value;
        return true;
    }
} // namespace

void ResultRepository::save(const DedupResult& result, const std::filesystem::path& filePath) const
{
    std::ofstream out(filePath, std::ios::binary | std::ios::trunc);
    if (!out)
    {
        throw std::runtime_error("无法打开结果文件写入: " + filePath.u8string());
    }

    // 文件头：魔数、格式版本号、生成时间
    out << kMagic << '\t' << kFormatVersion << '\t' << nowText() << '\n';
    out << "SCAN_DIR\t" << result.scanDir.u8string() << '\n';
    out << "SCANNED_FILES\t" << result.scannedFileCount << '\n';

    for (const DuplicateGroup& group : result.groups)
    {
        out << "GROUP\t" << group.groupNo << '\t' << group.singleSize << '\t'
            << group.totalSize << '\t' << group.reclaimable << '\t'
            << group.files.size() << '\n';
        for (const FileEntry& file : group.files)
        {
            out << "FILE\t" << group.groupNo << '\t' << file.path.u8string() << '\n';
        }
    }

    if (!out)
    {
        throw std::runtime_error("写入结果文件失败: " + filePath.u8string());
    }
}

LoadOutcome ResultRepository::load(const std::filesystem::path& filePath) const
{
    std::ifstream in(filePath, std::ios::binary);
    if (!in)
    {
        throw std::runtime_error("无法打开结果文件: " + filePath.u8string());
    }

    std::string line;
    if (!std::getline(in, line))
    {
        throw std::runtime_error("结果文件为空或无法读取: " + filePath.u8string());
    }
    cleanLine(line, true);

    // 文件头校验：魔数 + 版本号
    const std::vector<std::string> header = splitTabs(line);
    if (header.size() < 2 || header[0] != kMagic)
    {
        throw std::runtime_error("不是 FileDeduper 结果文件: " + filePath.u8string());
    }
    std::uintmax_t version = 0;
    if (!parseUint(header[1], version))
    {
        throw std::runtime_error("结果文件头损坏（版本号无效）: " + filePath.u8string());
    }
    if (version != kFormatVersion)
    {
        throw std::runtime_error("不支持的结果文件版本: " + header[1]);
    }

    LoadOutcome outcome;
    DedupResult& data = outcome.data;
    std::unordered_map<std::size_t, std::size_t> groupIndexByNo;   // 组号 -> 在 data.groups 中的下标
    std::vector<std::size_t> expectedFileCounts;                   // 与 data.groups 一一对应的声明文件数

    while (std::getline(in, line))
    {
        cleanLine(line, false);
        if (line.empty())
        {
            continue;
        }

        const std::vector<std::string> cols = splitTabs(line);
        const std::string& type = cols[0];

        if (type == "SCAN_DIR")
        {
            if (cols.size() != 2 || cols[1].empty())
            {
                ++outcome.skippedLineCount;
                continue;
            }
            data.scanDir = std::filesystem::u8path(cols[1]);   // 文件里是 UTF-8，必须按 UTF-8 解释
        }
        else if (type == "SCANNED_FILES")
        {
            std::uintmax_t n = 0;
            if (cols.size() != 2 || !parseUint(cols[1], n))
            {
                ++outcome.skippedLineCount;
                continue;
            }
            data.scannedFileCount = static_cast<std::size_t>(n);
        }
        else if (type == "GROUP")
        {
            // GROUP \t groupNo \t singleSize \t totalSize \t reclaimable \t fileCount
            std::uintmax_t no = 0;
            std::uintmax_t singleSize = 0;
            std::uintmax_t totalSize = 0;
            std::uintmax_t reclaimable = 0;
            std::uintmax_t fileCount = 0;
            if (cols.size() != 6 ||
                !parseUint(cols[1], no) || !parseUint(cols[2], singleSize) ||
                !parseUint(cols[3], totalSize) || !parseUint(cols[4], reclaimable) ||
                !parseUint(cols[5], fileCount) || fileCount < 2)
            {
                ++outcome.skippedLineCount;
                continue;
            }

            const std::size_t groupNo = static_cast<std::size_t>(no);
            if (groupIndexByNo.find(groupNo) != groupIndexByNo.end())
            {
                ++outcome.skippedLineCount;   // 重复组号视为坏行
                continue;
            }

            DuplicateGroup group;
            group.groupNo = groupNo;
            group.singleSize = singleSize;
            // totalSize / reclaimable 暂存，收尾时按实际文件重算
            group.totalSize = totalSize;
            group.reclaimable = reclaimable;

            // 不信任未校验的文件数，避免畸形数据导致巨额预分配
            constexpr std::uintmax_t kMaxReserve = 4096;
            group.files.reserve(static_cast<std::size_t>(fileCount < kMaxReserve ? fileCount : kMaxReserve));

            groupIndexByNo[groupNo] = data.groups.size();
            expectedFileCounts.push_back(static_cast<std::size_t>(fileCount));
            data.groups.push_back(std::move(group));
        }
        else if (type == "FILE")
        {
            // FILE \t groupNo \t path
            std::uintmax_t no = 0;
            if (cols.size() != 3 || !parseUint(cols[1], no) || cols[2].empty())
            {
                ++outcome.skippedLineCount;
                continue;
            }
            const auto it = groupIndexByNo.find(static_cast<std::size_t>(no));
            if (it == groupIndexByNo.end())
            {
                ++outcome.skippedLineCount;
                continue;
            }
            DuplicateGroup& group = data.groups[it->second];
            group.files.push_back(FileEntry{ std::filesystem::u8path(cols[2]), group.singleSize });
        }
        else
        {
            ++outcome.skippedLineCount;
        }
    }

    // 收尾校验：文件数不完整或缺文件的组整组丢弃，并计 1 行坏数据；
    // 汇总字段按实际文件数据重新计算，不信任文件里的值。
    std::vector<DuplicateGroup> validGroups;
    validGroups.reserve(data.groups.size());
    for (std::size_t i = 0; i < data.groups.size(); ++i)
    {
        DuplicateGroup& group = data.groups[i];
        const bool countMatches = i < expectedFileCounts.size() &&
            group.files.size() == expectedFileCounts[i];
        if (!countMatches || group.files.size() < 2)
        {
            ++outcome.skippedLineCount;
            continue;
        }

        const std::uintmax_t fileCount = static_cast<std::uintmax_t>(group.files.size());
        group.totalSize = group.singleSize * fileCount;
        group.reclaimable = group.singleSize * (fileCount - 1);
        validGroups.push_back(std::move(group));
    }
    data.groups = std::move(validGroups);

    return outcome;
}
