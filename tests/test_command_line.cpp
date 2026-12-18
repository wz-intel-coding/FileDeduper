#include "test_common.h"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#include "command_line.h"

namespace
{
    namespace fs = std::filesystem;

    CommandLineOptions parseArgs(std::vector<std::string> args)
    {
        args.insert(args.begin(), "FileDeduper");
        std::vector<char*> argv;
        argv.reserve(args.size());
        for (std::string& arg : args)
        {
            argv.push_back(arg.data());
        }
        return CommandLine().parse(static_cast<int>(argv.size()), argv.data());
    }

    template <typename Fn>
    bool throwsInvalid(Fn fn)
    {
        try
        {
            fn();
        }
        catch (const std::invalid_argument&)
        {
            return true;
        }
        return false;
    }
} // namespace

int main()
{
    // 基本扫描：默认 dry-run
    const CommandLineOptions scan = parseArgs({ "--dir", "data/sample" });
    CHECK(scan.scanDir == fs::path("data/sample"));
    CHECK(scan.dryRun);
    CHECK(!scan.moveDir.has_value());
    CHECK(!scan.savePath.has_value());
    CHECK(!scan.loadPath.has_value());
    CHECK(!scan.showHelp);

    // --save 不改变 dry-run
    const CommandLineOptions withSave = parseArgs({ "--dir", "data", "--save", "out.txt" });
    CHECK(withSave.savePath.has_value() && *withSave.savePath == fs::path("out.txt"));
    CHECK(withSave.dryRun);

    // --move 单独出现 -> 真正移动；与 --dry-run 同用 -> 仅预览
    const CommandLineOptions moveReal = parseArgs({ "--dir", "data", "--move", "backup" });
    CHECK(moveReal.moveDir.has_value() && *moveReal.moveDir == fs::path("backup"));
    CHECK(!moveReal.dryRun);

    const CommandLineOptions movePreview = parseArgs({ "--dir", "data", "--move", "backup", "--dry-run" });
    CHECK(movePreview.dryRun);

    // --load 不需要 --dir
    const CommandLineOptions loadOnly = parseArgs({ "--load", "result.txt" });
    CHECK(loadOnly.loadPath.has_value() && *loadOnly.loadPath == fs::path("result.txt"));
    CHECK(loadOnly.scanDir.empty());
    CHECK(loadOnly.dryRun);

    // --threads：0/省略为自动，1~64 显式
    const CommandLineOptions defaultThreads = parseArgs({ "--dir", "data" });
    CHECK(defaultThreads.threadCount == 0);
    const CommandLineOptions autoThreads = parseArgs({ "--dir", "data", "--threads", "0" });
    CHECK(autoThreads.threadCount == 0);
    const CommandLineOptions fixedThreads = parseArgs({ "--dir", "data", "--threads", "4" });
    CHECK(fixedThreads.threadCount == 4);
    CHECK(CommandLine::helpText().find("--threads") != std::string::npos);

    // --help 优先，即使其余参数非法
    const CommandLineOptions helpFirst = parseArgs({ "--help", "--unknown" });
    CHECK(helpFirst.showHelp);
    const CommandLineOptions helpLater = parseArgs({ "--dir", "--weird", "-h" });
    CHECK(helpLater.showHelp);
    CHECK(CommandLine::helpText().find("--move") != std::string::npos);
    CHECK(CommandLine::helpText().find("--threads") != std::string::npos);
    CHECK(CommandLine::helpText().find("--version") != std::string::npos);

    // --version：单独或与其他参数混用时直接输出版本；--help 优先于 --version
    const CommandLineOptions versionOnly = parseArgs({ "--version" });
    CHECK(versionOnly.showVersion);
    CHECK(!versionOnly.showHelp);
    const CommandLineOptions versionFirst = parseArgs({ "--version", "--unknown" });
    CHECK(versionFirst.showVersion);
    const CommandLineOptions helpBeatsVersion = parseArgs({ "--version", "--help" });
    CHECK(helpBeatsVersion.showHelp);
    CHECK(!helpBeatsVersion.showVersion);

    // 非法参数
    CHECK(throwsInvalid([] { (void)parseArgs({}); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--dir" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--dir", "" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--dir", "--dry-run" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--dir", "a", "--dir", "b" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--dir", "a", "--save", "--load" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--dir", "a", "--move", "--dry-run" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--dir", "a", "--save", "s1", "--save", "s2" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--dir", "a", "--move", "m1", "--move", "m2" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--dir", "a", "--unknown" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--load", "r.txt", "--dir", "a" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--load", "r.txt", "--save", "s.txt" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--load", "r.txt", "--move", "m" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--load", "r1.txt", "--load", "r2.txt" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--dir", "a", "--threads", "abc" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--dir", "a", "--threads", "65" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--dir", "a", "--threads", "-1" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--dir", "a", "--threads", "2", "--threads", "3" }); }));
    CHECK(throwsInvalid([] { (void)parseArgs({ "--load", "r.txt", "--threads", "2" }); }));

    return test::finish("test_command_line");
}
