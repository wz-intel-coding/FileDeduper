#include "test_common.h"

#include <filesystem>
#include <string>
#include <vector>

#include "duplicate_finder.h"
#include "file_entry.h"

int main()
{
    namespace fs = std::filesystem;

    test::TempDir dir;
    const auto sample = dir.path() / "sample";
    test::writeFile(sample / "a.txt", "same\n");      // 5 字节，内容与 b 相同
    test::writeFile(sample / "b.txt", "same\n");      // 5 字节
    test::writeFile(sample / "c.txt", "diff\n");      // 5 字节，内容不同
    test::writeFile(sample / "d.txt", "another\n");   // 8 字节，唯一
    test::writeFile(sample / "e1.bin", "");           // 0 字节
    test::writeFile(sample / "e2.bin", "");           // 0 字节

    std::vector<FileEntry> files;
    for (const char* name : { "a.txt", "b.txt", "c.txt", "d.txt", "e1.bin", "e2.bin" })
    {
        const fs::path path = sample / name;
        files.push_back(FileEntry{ path, fs::file_size(path) });
    }

    const DuplicateFinder finder;

    // 第一层：按大小分组，只保留 >= 2 个文件的大小组，按大小升序
    const std::vector<FileGroup> sizeGroups = finder.groupBySize(files);
    CHECK(sizeGroups.size() == 2);
    if (sizeGroups.size() == 2)
    {
        CHECK(sizeGroups[0].size() == 2);
        CHECK(sizeGroups[0][0].size == 0);
        CHECK(sizeGroups[1].size() == 3);
        CHECK(sizeGroups[1][0].size == 5);
    }

    // 完整判定：0 字节一组，5 字节中只有 a/b 相同
    const std::vector<DuplicateGroup> groups = finder.findDuplicates(files);
    CHECK(groups.size() == 2);
    if (groups.size() == 2)
    {
        CHECK(groups[0].groupNo == 1);
        CHECK(groups[0].files.size() == 2);
        CHECK(groups[0].singleSize == 0);
        CHECK(groups[0].totalSize == 0);
        CHECK(groups[0].reclaimable == 0);

        CHECK(groups[1].groupNo == 2);
        CHECK(groups[1].files.size() == 2);
        CHECK(groups[1].singleSize == 5);
        CHECK(groups[1].totalSize == 10);
        CHECK(groups[1].reclaimable == 5);
    }

    // 单个文件读不了（同大小候选但路径不存在）：跳过并记警告，不影响其余组
    std::vector<FileEntry> withMissing = files;
    withMissing.push_back(FileEntry{ sample / "missing.txt", 5 });
    std::vector<std::string> warnings;
    const std::vector<DuplicateGroup> degraded = finder.findDuplicates(withMissing, &warnings);
    CHECK(degraded.size() == 2);
    CHECK(warnings.size() == 1);

    // 不传 warnings 也不应受影响
    const std::vector<DuplicateGroup> withoutWarnings = finder.findDuplicates(withMissing);
    CHECK(withoutWarnings.size() == 2);

    return test::finish("test_duplicate_finder");
}
