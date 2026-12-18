// reporter.cpp
#include "reporter.h"

#include <cstdint>
#include <iomanip>
#include <ostream>

void Reporter::print(const DedupResult& result, std::ostream& os) const
{
    os << '\n';

    std::uintmax_t totalReclaimable = 0;

    if (result.groups.empty())
    {
        os << "未发现重复文件。\n";
    }
    else
    {
        os << "组号  " << "大小(字节)  " << "文件路径\n";
        os << "------------------------------------------------------------------------\n";

        for (const DuplicateGroup& group : result.groups)
        {
            for (const FileEntry& file : group.files)
            {
                os << std::left << std::setw(6) << group.groupNo
                    << std::setw(12) << file.size
                    << file.path.u8string() << '\n';
            }
            totalReclaimable += group.reclaimable;
        }
        os << "------------------------------------------------------------------------\n";
    }

    os << "扫描文件数: " << result.scannedFileCount << '\n';
    os << "重复组数:   " << result.groups.size() << '\n';
    os << "可释放空间: " << totalReclaimable << " 字节\n";
}
