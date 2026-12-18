#include "test_common.h"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#include "file_scanner.h"

int main()
{
    namespace fs = std::filesystem;

    test::TempDir dir;
    const auto root = dir.path() / "root";
    test::writeFile(root / "a.txt", "hello");
    test::writeFile(root / "sub" / "b.txt", "world!");
    const fs::path chineseDir = root / fs::u8path(u8"子目录");
    const fs::path chineseFile = chineseDir / fs::u8path(u8"中文 文件.txt");
    test::writeFile(chineseFile, "hello");
    fs::create_directories(root / "empty_sub");

    const FileScanner scanner;

    std::vector<std::string> warnings;
    const std::vector<FileEntry> files = scanner.scan(root, &warnings);
    CHECK(warnings.empty());
    CHECK(files.size() == 3);

    std::uintmax_t totalSize = 0;
    for (const FileEntry& file : files)
    {
        totalSize += file.size;
        CHECK(fs::is_regular_file(file.path));
        CHECK(fs::file_size(file.path) == file.size);
    }
    CHECK(totalSize == 5 + 6 + 5);

    // 空目录正常返回空列表
    const fs::path emptyDir = dir.path() / "empty_scan";
    fs::create_directories(emptyDir);
    CHECK(scanner.scan(emptyDir).empty());

    // 非法目录参数应抛 std::invalid_argument
    bool threw = false;
    try
    {
        scanner.scan(dir.path() / "does_not_exist");
    }
    catch (const std::invalid_argument&)
    {
        threw = true;
    }
    CHECK(threw);

    threw = false;
    try
    {
        scanner.scan(root / "a.txt");
    }
    catch (const std::invalid_argument&)
    {
        threw = true;
    }
    CHECK(threw);

    threw = false;
    try
    {
        scanner.scan(fs::path());
    }
    catch (const std::invalid_argument&)
    {
        threw = true;
    }
    CHECK(threw);

    return test::finish("test_file_scanner");
}
