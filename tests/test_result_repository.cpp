#include "test_common.h"

#include <filesystem>
#include <stdexcept>
#include <string>

#include "dedup_result.h"
#include "duplicate_finder.h"
#include "result_repository.h"

namespace
{
    namespace fs = std::filesystem;

    DedupResult makeResult()
    {
        DedupResult result;
        result.scanDir = fs::u8path(u8"D:/数据/钢板 样本");
        result.scannedFileCount = 5;

        DuplicateGroup group;
        group.groupNo = 1;
        group.singleSize = 5;
        group.totalSize = 15;
        group.reclaimable = 10;
        group.files = {
            FileEntry{ fs::u8path(u8"D:/数据/钢板 样本/a.txt"), 5 },
            FileEntry{ fs::u8path(u8"D:/数据/钢板 样本/副本.txt"), 5 },
            FileEntry{ fs::u8path(u8"D:/数据/钢板 样本/sub/a copy.txt"), 5 },
        };
        result.groups.push_back(group);
        return result;
    }

    bool loadThrows(const ResultRepository& repository, const fs::path& file)
    {
        try
        {
            repository.load(file);
        }
        catch (const std::runtime_error&)
        {
            return true;
        }
        return false;
    }
} // namespace

int main()
{
    test::TempDir dir;
    const ResultRepository repository;

    // 保存 -> 加载 往返一致（含中文与空格路径）
    const DedupResult original = makeResult();
    const fs::path saved = dir.path() / "result.txt";
    repository.save(original, saved);

    const LoadOutcome roundTrip = repository.load(saved);
    CHECK(roundTrip.skippedLineCount == 0);
    CHECK(roundTrip.data.scanDir == original.scanDir);
    CHECK(roundTrip.data.scannedFileCount == original.scannedFileCount);
    CHECK(roundTrip.data.groups.size() == 1);
    if (roundTrip.data.groups.size() == 1)
    {
        const DuplicateGroup& loaded = roundTrip.data.groups[0];
        const DuplicateGroup& expected = original.groups[0];
        CHECK(loaded.groupNo == expected.groupNo);
        CHECK(loaded.singleSize == expected.singleSize);
        CHECK(loaded.totalSize == expected.totalSize);
        CHECK(loaded.reclaimable == expected.reclaimable);
        CHECK(loaded.files.size() == expected.files.size());
        if (loaded.files.size() == expected.files.size())
        {
            for (std::size_t i = 0; i < expected.files.size(); ++i)
            {
                CHECK(loaded.files[i].path == expected.files[i].path);
                CHECK(loaded.files[i].size == expected.files[i].size);
            }
        }
    }

    // 文件头错误
    const fs::path notResult = dir.path() / "not_result.txt";
    test::writeFile(notResult, "hello world\n");
    CHECK(loadThrows(repository, notResult));

    const fs::path unsupported = dir.path() / "unsupported.txt";
    test::writeFile(unsupported, "FILEDEDUPER\t2\t2026-01-01\nSCAN_DIR\tD:/x\n");
    CHECK(loadThrows(repository, unsupported));

    const fs::path emptyFile = dir.path() / "empty.txt";
    test::writeFile(emptyFile, "");
    CHECK(loadThrows(repository, emptyFile));

    CHECK(loadThrows(repository, dir.path() / "missing.txt"));

    // 坏行跳过并计数，其余数据仍可加载
    const fs::path withBadLine = dir.path() / "bad_line.txt";
    test::writeFile(withBadLine,
        "FILEDEDUPER\t1\t2026-01-01\n"
        "SCAN_DIR\tD:/x\n"
        "SCANNED_FILES\t4\n"
        "GROUP\t1\t5\t15\t10\t3\n"
        "FILE\t1\tD:/a.txt\n"
        "GARBAGE\n"
        "FILE\t1\tD:/b.txt\n"
        "FILE\t1\tD:/c.txt\n");
    const LoadOutcome badLineOutcome = repository.load(withBadLine);
    CHECK(badLineOutcome.skippedLineCount == 1);
    CHECK(badLineOutcome.data.groups.size() == 1);
    if (badLineOutcome.data.groups.size() == 1)
    {
        CHECK(badLineOutcome.data.groups[0].files.size() == 3);
    }

    // 重复组号的 GROUP 行视为坏行
    const fs::path duplicateGroup = dir.path() / "duplicate_group.txt";
    test::writeFile(duplicateGroup,
        "FILEDEDUPER\t1\t2026-01-01\n"
        "SCAN_DIR\tD:/x\n"
        "SCANNED_FILES\t2\n"
        "GROUP\t1\t5\t10\t5\t2\n"
        "FILE\t1\tD:/a.txt\n"
        "FILE\t1\tD:/b.txt\n"
        "GROUP\t1\t5\t10\t5\t2\n");
    const LoadOutcome duplicateOutcome = repository.load(duplicateGroup);
    CHECK(duplicateOutcome.skippedLineCount == 1);
    CHECK(duplicateOutcome.data.groups.size() == 1);

    // 超大 fileCount 不应导致巨额预分配/崩溃，按不完整组丢弃并计 1 行
    const fs::path hugeCount = dir.path() / "huge_count.txt";
    test::writeFile(hugeCount,
        "FILEDEDUPER\t1\t2026-01-01\n"
        "SCAN_DIR\tD:/x\n"
        "SCANNED_FILES\t3\n"
        "GROUP\t1\t5\t10\t5\t999999999999999\n"
        "FILE\t1\tD:/a.txt\n");
    const LoadOutcome hugeOutcome = repository.load(hugeCount);
    CHECK(hugeOutcome.skippedLineCount == 1);
    CHECK(hugeOutcome.data.groups.empty());

    // 声明 3 个文件但只有 2 行 FILE：整组丢弃并计 1 行
    const fs::path incomplete = dir.path() / "incomplete.txt";
    test::writeFile(incomplete,
        "FILEDEDUPER\t1\t2026-01-01\n"
        "SCAN_DIR\tD:/x\n"
        "SCANNED_FILES\t3\n"
        "GROUP\t1\t5\t15\t10\t3\n"
        "FILE\t1\tD:/a.txt\n"
        "FILE\t1\tD:/b.txt\n");
    const LoadOutcome incompleteOutcome = repository.load(incomplete);
    CHECK(incompleteOutcome.skippedLineCount == 1);
    CHECK(incompleteOutcome.data.groups.empty());

    // 汇总字段不信任文件里的值，按实际文件重算
    const fs::path tamperedTotals = dir.path() / "tampered_totals.txt";
    test::writeFile(tamperedTotals,
        "FILEDEDUPER\t1\t2026-01-01\n"
        "SCAN_DIR\tD:/x\n"
        "SCANNED_FILES\t2\n"
        "GROUP\t1\t5\t999\t999\t2\n"
        "FILE\t1\tD:/a.txt\n"
        "FILE\t1\tD:/b.txt\n");
    const LoadOutcome tamperedOutcome = repository.load(tamperedTotals);
    CHECK(tamperedOutcome.skippedLineCount == 0);
    CHECK(tamperedOutcome.data.groups.size() == 1);
    if (tamperedOutcome.data.groups.size() == 1)
    {
        CHECK(tamperedOutcome.data.groups[0].totalSize == 10);
        CHECK(tamperedOutcome.data.groups[0].reclaimable == 5);
    }

    // 声明少于 2 个文件的 GROUP 行非法
    const fs::path singleFileGroup = dir.path() / "single_file_group.txt";
    test::writeFile(singleFileGroup,
        "FILEDEDUPER\t1\t2026-01-01\n"
        "SCAN_DIR\tD:/x\n"
        "SCANNED_FILES\t1\n"
        "GROUP\t1\t5\t5\t0\t1\n");
    const LoadOutcome singleOutcome = repository.load(singleFileGroup);
    CHECK(singleOutcome.skippedLineCount == 1);
    CHECK(singleOutcome.data.groups.empty());

    return test::finish("test_result_repository");
}
