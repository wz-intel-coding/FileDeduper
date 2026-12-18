#include "test_common.h"

#include <cstdint>
#include <filesystem>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "dedup_result.h"
#include "duplicate_finder.h"
#include "file_mover.h"

namespace
{
    namespace fs = std::filesystem;

    DuplicateGroup makeGroup(std::size_t groupNo, const std::vector<fs::path>& paths, std::uintmax_t size)
    {
        DuplicateGroup group;
        group.groupNo = groupNo;
        group.singleSize = size;
        const std::uintmax_t count = static_cast<std::uintmax_t>(paths.size());
        group.totalSize = size * count;
        group.reclaimable = size * (count - 1);
        for (const fs::path& path : paths)
        {
            group.files.push_back(FileEntry{ path, size });
        }
        return group;
    }

    std::string readFile(const fs::path& file)
    {
        std::ifstream in(file, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    }
} // namespace

int main()
{
    test::TempDir dir;
    const FileMover mover;

    // 场景 1：dry-run 不改动磁盘，计划路径保留相对目录
    const fs::path scan1 = dir.path() / "scan1";
    test::writeFile(scan1 / "a.txt", "same");
    test::writeFile(scan1 / "sub" / "a_copy.txt", "same");
    test::writeFile(scan1 / "b.txt", "same");
    const std::vector<DuplicateGroup> groups1 = {
        makeGroup(1, { scan1 / "a.txt", scan1 / "sub" / "a_copy.txt", scan1 / "b.txt" }, 4),
    };
    const fs::path backup1 = dir.path() / "backup1";

    const MoveOutcome preview = mover.move(groups1, scan1, backup1, true);
    CHECK(preview.items.size() == 2);
    CHECK(preview.keptCount == 1);
    CHECK(preview.movedCount == 0);
    CHECK(preview.failedCount == 0);
    if (preview.items.size() == 2)
    {
        CHECK(preview.items[0].source == scan1 / "sub" / "a_copy.txt");
        CHECK(preview.items[0].target == backup1 / "sub" / "a_copy.txt");
        CHECK(!preview.items[0].moved);
        CHECK(preview.items[0].error.empty());
        CHECK(preview.items[1].target == backup1 / "b.txt");
    }
    CHECK(!fs::exists(backup1));
    CHECK(fs::exists(scan1 / "sub" / "a_copy.txt"));
    CHECK(fs::exists(scan1 / "b.txt"));

    // 实际移动：保留第一个文件，其余按相对路径移动，中间目录自动创建
    const MoveOutcome moved = mover.move(groups1, scan1, backup1, false);
    CHECK(moved.items.size() == 2);
    CHECK(moved.movedCount == 2);
    CHECK(moved.failedCount == 0);
    CHECK(fs::exists(scan1 / "a.txt"));
    CHECK(!fs::exists(scan1 / "sub" / "a_copy.txt"));
    CHECK(!fs::exists(scan1 / "b.txt"));
    CHECK(readFile(backup1 / "sub" / "a_copy.txt") == "same");
    CHECK(readFile(backup1 / "b.txt") == "same");

    // 场景 2：目标已存在时不覆盖，自动加序号
    const fs::path scan2 = dir.path() / "scan2";
    test::writeFile(scan2 / "a.txt", "new");
    test::writeFile(scan2 / "b.txt", "new");
    const fs::path backup2 = dir.path() / "backup2";
    test::writeFile(backup2 / "b.txt", "old");
    const std::vector<DuplicateGroup> groups2 = {
        makeGroup(1, { scan2 / "a.txt", scan2 / "b.txt" }, 3),
    };
    const MoveOutcome conflict = mover.move(groups2, scan2, backup2, false);
    CHECK(conflict.movedCount == 1);
    CHECK(conflict.failedCount == 0);
    CHECK(readFile(backup2 / "b.txt") == "old");
    CHECK(readFile(backup2 / "b.1.txt") == "new");
    CHECK(!fs::exists(scan2 / "b.txt"));

    // 场景 3：单个文件缺失只记录失败，不中断后续文件
    const fs::path scan3 = dir.path() / "scan3";
    test::writeFile(scan3 / "a.txt", "keep");
    test::writeFile(scan3 / "c.txt", "copy");
    const fs::path backup3 = dir.path() / "backup3";
    const std::vector<DuplicateGroup> groups3 = {
        makeGroup(1, { scan3 / "a.txt", scan3 / "missing.txt", scan3 / "c.txt" }, 4),
    };
    const MoveOutcome partial = mover.move(groups3, scan3, backup3, false);
    CHECK(partial.items.size() == 2);
    CHECK(partial.movedCount == 1);
    CHECK(partial.failedCount == 1);
    if (partial.items.size() == 2)
    {
        CHECK(!partial.items[0].moved);
        CHECK(!partial.items[0].error.empty());
        CHECK(partial.items[1].moved);
    }
    CHECK(fs::exists(scan3 / "a.txt"));
    CHECK(!fs::exists(scan3 / "c.txt"));
    CHECK(fs::exists(backup3 / "c.txt"));

    // 场景 4：备份目录参数为空时抛 invalid_argument
    bool threw = false;
    try
    {
        mover.move({}, scan1, fs::path(), false);
    }
    catch (const std::invalid_argument&)
    {
        threw = true;
    }
    CHECK(threw);

    return test::finish("test_file_mover");
}
