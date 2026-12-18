#pragma once

#include <cstddef>
#include <ostream>
#include <vector>

#include "duplicate_finder.h"

// 把查重结果按人类可读的表格打印出来。只读数据，不修改。
class Reporter
{
public:
    // 打印重复组表格和汇总信息到 os。
    void print(const std::vector<DuplicateGroup>& groups,
        std::size_t scannedFileCount,
        std::ostream& os) const;
};
