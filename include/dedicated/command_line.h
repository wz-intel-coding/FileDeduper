// command_line.h
#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>

// 命令行解析结果
struct CommandLineOptions
{
    std::filesystem::path scanDir;                  // --dir <目录>
    std::optional<std::filesystem::path> moveDir;   // --move <备份目录>
    std::optional<std::filesystem::path> savePath;  // --save <结果文件>
    std::optional<std::filesystem::path> loadPath;  // --load <结果文件>
    std::size_t threadCount = 0;                    // --threads <N>，0 = 自动
    bool dryRun = true;                             // true = 只预览，不改动磁盘
    bool showHelp = false;                          // --help / -h
    bool showVersion = false;                       // --version
};

// 负责解析命令行参数并生成帮助文本，不调用任何业务模块。
class CommandLine
{
public:
    // 解析 argc/argv（argv[0] 是程序名，不参与解析）。
    // --help / -h 优先：出现即返回 showHelp，不校验其余参数；
    // 否则若出现 --version 则返回 showVersion。
    // 参数非法（未知选项、缺值、空值、选项值像选项、重复的值选项、非法组合）时
    // 抛出 std::invalid_argument，消息写明原因。
    CommandLineOptions parse(int argc, char* argv[]) const;

    // 返回帮助文本
    static std::string helpText();
};
