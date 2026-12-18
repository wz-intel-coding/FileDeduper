// reporter.h
#pragma once

#include <ostream>

#include "dedup_result.h"

// 把查重结果按人类可读的表格打印出来。只读数据，不修改。
class Reporter
{
public:
    // 打印重复组表格和汇总信息到 os。
    void print(const DedupResult& result, std::ostream& os) const;
};
