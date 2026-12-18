#include "duplicate_finder.h"
#include<vector>
#include <algorithm>

std::vector<FileGroup> DuplicateFinder::groupBySize(const std::vector<FileEntry>& files) const
{
    // 1. 拷贝一份再排序：不修改调用方的数据
    std::vector<FileEntry> sorted = files;

    // 2. 按大小升序排；lambda 是比较器，写 < 表达"严格弱序"
    std::sort(sorted.begin(), sorted.end(),
        [](const FileEntry& a, const FileEntry& b) { return a.size < b.size; });

    // 3. 线性扫描：大小相同的文件排在一起，形成连续区段
    std::vector<FileGroup> groups;
    auto groupBegin = sorted.begin();
    while (groupBegin != sorted.end())
    {
        auto groupEnd = groupBegin + 1;
        while (groupEnd != sorted.end() && groupEnd->size == groupBegin->size)
        {
            ++groupEnd;
        }

        // 区段内文件数 >= 2 才算候选组，只有 1 个切掉
        if (groupEnd - groupBegin >= 2)
        {
            groups.emplace_back(groupBegin, groupEnd);  // 用迭代器区间构造 vector<FileEntry>
        }

        groupBegin = groupEnd;
    }

    return groups;
}
