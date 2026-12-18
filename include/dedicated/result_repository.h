#pragma once

#include <cstddef>
#include <filesystem>

#include "dedup_result.h"

// load() 的返回：解析出来的结果 + 因格式有误被跳过的数据行数
struct LoadOutcome
{
    DedupResult data;
    std::size_t skippedLineCount = 0;
};

// 负责扫描结果的保存与加载（自定义文本格式）。不参与业务逻辑。
class ResultRepository
{
public:
    // 把结果保存为自定义文本格式。写文件失败抛 std::runtime_error。
    void save(const DedupResult& result, const std::filesystem::path& filePath) const;

    // 从文件加载结果。
    // 文件打不开、文件头不合法、版本不支持：抛 std::runtime_error。
    // 数据行格式有误：跳过该行并计入 skippedLineCount，不崩溃。
    // 重复组号、缺少文件的组、声明文件数与实际 FILE 行数不符的组：整组丢弃并计 1 行。
    // 汇总字段（totalSize / reclaimable）按实际文件重新计算，不信任文件中的值。
    LoadOutcome load(const std::filesystem::path& filePath) const;
};
