#include "test_common.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#include "dedup_options.h"
#include "duplicate_finder.h"
#include "file_scanner.h"
#include "thread_pool.h"

namespace
{
    namespace fs = std::filesystem;

    std::string makePattern(std::size_t size, unsigned int delta)
    {
        std::string data(size, '\0');
        for (std::size_t i = 0; i < size; ++i)
        {
            data[i] = static_cast<char>(static_cast<unsigned char>((i * 131 + delta) & 0xFF));
        }
        return data;
    }

    struct GroupKey
    {
        std::size_t groupNo = 0;
        std::uintmax_t singleSize = 0;
        std::uintmax_t totalSize = 0;
        std::uintmax_t reclaimable = 0;
        std::vector<std::string> paths;

        bool operator==(const GroupKey& other) const
        {
            return groupNo == other.groupNo && singleSize == other.singleSize &&
                   totalSize == other.totalSize && reclaimable == other.reclaimable &&
                   paths == other.paths;
        }
    };

    std::vector<GroupKey> toKeys(const std::vector<DuplicateGroup>& groups)
    {
        std::vector<GroupKey> keys;
        keys.reserve(groups.size());
        for (const DuplicateGroup& group : groups)
        {
            GroupKey key;
            key.groupNo = group.groupNo;
            key.singleSize = group.singleSize;
            key.totalSize = group.totalSize;
            key.reclaimable = group.reclaimable;
            for (const FileEntry& file : group.files)
            {
                key.paths.push_back(file.path.u8string());
            }
            keys.push_back(std::move(key));
        }
        return keys;
    }
} // namespace

int main()
{
    test::TempDir dir;
    const auto root = dir.path() / "data";
    const std::size_t bigSize = 200 * 1024;
    const std::string bigBase = makePattern(bigSize, 1);

    // 大文件（> 64KB 快速指纹阈值）
    test::writeFile(root / "big" / "one.bin", bigBase);
    test::writeFile(root / "big" / "copy.bin", bigBase);

    // 同大小、尾部不同：快速指纹即可过滤
    std::string tailDiff = bigBase;
    tailDiff[tailDiff.size() - 1] = static_cast<char>(tailDiff[tailDiff.size() - 1] ^ 0x01);
    test::writeFile(root / "big" / "tail_diff.bin", tailDiff);

    // 同大小、首尾相同但中部不同：需全量哈希/字节确认排除
    std::string middleDiff = bigBase;
    middleDiff[middleDiff.size() / 2] = static_cast<char>(middleDiff[middleDiff.size() / 2] ^ 0x01);
    test::writeFile(root / "big" / "middle_diff.bin", middleDiff);

    // 小文件：同内容、同大小不同内容
    test::writeFile(root / "small" / "a.txt", "same\n");
    test::writeFile(root / "small" / "b.txt", "same\n");
    test::writeFile(root / "small" / "c.txt", "diff\n");

    // 0 字节文件
    test::writeFile(root / "empty" / "e1.bin", "");
    test::writeFile(root / "empty" / "e2.bin", "");

    // 唯一大小文件
    test::writeFile(root / "notes.txt", "unique-content");

    const FileScanner scanner;
    std::vector<std::string> scanWarnings;
    const std::vector<FileEntry> files = scanner.scan(root, &scanWarnings);
    CHECK(scanWarnings.empty());
    CHECK(files.size() == 10);

    const DuplicateFinder finder;
    DedupOptions singleOptions;
    singleOptions.threadCount = 1;
    DedupOptions multiOptions;
    multiOptions.threadCount = 4;

    std::vector<std::string> warningsSingle;
    std::vector<std::string> warningsMulti;
    const std::vector<DuplicateGroup> groupsSingle = finder.findDuplicates(files, &warningsSingle, singleOptions);
    const std::vector<DuplicateGroup> groupsMulti = finder.findDuplicates(files, &warningsMulti, multiOptions);

    CHECK(warningsSingle.empty());
    CHECK(warningsMulti.empty());
    CHECK(groupsSingle.size() == 3);
    CHECK(toKeys(groupsSingle) == toKeys(groupsMulti));

    if (groupsSingle.size() == 3)
    {
        CHECK(groupsSingle[0].singleSize == 0);
        CHECK(groupsSingle[0].files.size() == 2);
        CHECK(groupsSingle[0].reclaimable == 0);
        CHECK(groupsSingle[1].singleSize == 5);
        CHECK(groupsSingle[1].files.size() == 2);
        CHECK(groupsSingle[1].reclaimable == 5);
        CHECK(groupsSingle[2].singleSize == bigSize);
        CHECK(groupsSingle[2].files.size() == 2);
        CHECK(groupsSingle[2].totalSize == bigSize * 2);
        CHECK(groupsSingle[2].reclaimable == bigSize);
    }

    // 关闭快速指纹时结果必须一致（路径只是优化，不改变判定）
    DedupOptions noQuick = multiOptions;
    noQuick.useQuickSignature = false;
    const std::vector<DuplicateGroup> groupsNoQuick = finder.findDuplicates(files, nullptr, noQuick);
    CHECK(toKeys(groupsNoQuick) == toKeys(groupsSingle));

    // 大文件快速指纹阶段缺失文件：降级为警告并跳过，结果不变
    std::vector<FileEntry> withMissing = files;
    withMissing.push_back(FileEntry{ root / "big" / "missing.bin", static_cast<std::uintmax_t>(bigSize) });
    std::vector<std::string> missingWarningsSingle;
    std::vector<std::string> missingWarningsMulti;
    const std::vector<DuplicateGroup> missingSingle =
        finder.findDuplicates(withMissing, &missingWarningsSingle, singleOptions);
    const std::vector<DuplicateGroup> missingMulti =
        finder.findDuplicates(withMissing, &missingWarningsMulti, multiOptions);
    CHECK(missingWarningsSingle.size() == 1);
    CHECK(missingWarningsMulti.size() == 1);
    CHECK(toKeys(missingSingle) == toKeys(groupsSingle));
    CHECK(toKeys(missingMulti) == toKeys(groupsSingle));

    // 进度事件：阶段顺序、回调串行、completed 单调且完整
    std::vector<ProgressInfo> events;
    const std::vector<DuplicateGroup> progressGroups =
        finder.findDuplicates(files, nullptr, multiOptions, nullptr,
                              [&](const ProgressInfo& info) { events.push_back(info); });
    CHECK(toKeys(progressGroups) == toKeys(groupsSingle));
    CHECK(!events.empty());
    CHECK(events.back().phase == DedupPhase::Completed);
    CHECK(events.back().completed == files.size());
    CHECK(events.back().total == files.size());

    std::size_t phaseEvents[4] = { 0, 0, 0, 0 };
    std::size_t phaseTotals[4] = { 0, 0, 0, 0 };
    int lastPhase = -1;
    bool phasesOrdered = true;
    bool phaseProgressMonotonic = true;
    for (const ProgressInfo& info : events)
    {
        const int phase = static_cast<int>(info.phase);
        if (phase < lastPhase)
        {
            phasesOrdered = false;
        }
        if (phase != lastPhase)
        {
            lastPhase = phase;
            phaseEvents[phase] = 0;
            phaseTotals[phase] = info.total;
        }
        if (info.phase == DedupPhase::Completed)
        {
            continue;
        }
        ++phaseEvents[phase];
        if (info.completed != phaseEvents[phase] || info.total != phaseTotals[phase])
        {
            phaseProgressMonotonic = false;
        }
    }
    CHECK(phasesOrdered);
    CHECK(phaseProgressMonotonic);
    CHECK(phaseTotals[0] == 4);   // 4 个大文件进入快速指纹
    CHECK(phaseEvents[0] == phaseTotals[0]);
    CHECK(phaseTotals[1] > 0);    // 哈希阶段
    CHECK(phaseEvents[1] == phaseTotals[1]);
    CHECK(phaseTotals[2] > 0);    // 字节确认阶段
    CHECK(phaseEvents[2] == phaseTotals[2]);

    // 取消令牌：在第一个进度回调中取消，应抛 OperationCancelled
    CancelToken token;
    std::size_t cancelEvents = 0;
    bool threwCancelled = false;
    try
    {
        finder.findDuplicates(files, nullptr, multiOptions, &token,
                              [&](const ProgressInfo&) {
                                  ++cancelEvents;
                                  token.cancel();
                              });
    }
    catch (const OperationCancelled&)
    {
        threwCancelled = true;
    }
    CHECK(threwCancelled);
    CHECK(cancelEvents >= 1);

    // ThreadPool 基础行为与异常传播
    CHECK(resolveThreadCount(0) >= 1);
    CHECK(resolveThreadCount(0) <= 8);
    CHECK(resolveThreadCount(3) == 3);
    CHECK(resolveThreadCount(1000) == kMaxThreadCount);

    ThreadPool pool(4);
    CHECK(pool.threadCount() == 4);
    std::vector<int> values(100, 0);
    pool.parallelFor(values.size(), [&](std::size_t i) {
        values[i] = static_cast<int>(i * 2);
    });
    bool poolResultsOk = true;
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        if (values[i] != static_cast<int>(i * 2))
        {
            poolResultsOk = false;
            break;
        }
    }
    CHECK(poolResultsOk);

    bool poolThrew = false;
    try
    {
        pool.parallelFor(8, [](std::size_t i) {
            if (i == 3)
            {
                throw OperationCancelled();
            }
        });
    }
    catch (const OperationCancelled&)
    {
        poolThrew = true;
    }
    CHECK(poolThrew);

    return test::finish("test_parallel_pipeline");
}
