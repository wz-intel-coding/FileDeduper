#include "command_line.h"

#include <stdexcept>
#include <string>

namespace
{
    // 取选项后面的那个参数值；后面没有东西就报错
    std::string requireValue(int argc, char* argv[], int& i, const std::string& optionName)
    {
        if (i + 1 >= argc)
        {
            throw std::invalid_argument("选项 " + optionName + " 缺少参数值");
        }
        ++i;
        return argv[i];
    }
} // namespace

CommandLineOptions CommandLine::parse(int argc, char* argv[]) const
{
    CommandLineOptions options;
    bool sawMove = false;
    bool sawDryRun = false;

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];

        if (arg == "--help" || arg == "-h")
        {
            options.showHelp = true;
        }
        else if (arg == "--dir")
        {
            options.scanDir = requireValue(argc, argv, i, arg);
        }
        else if (arg == "--move")
        {
            options.moveDir = requireValue(argc, argv, i, arg);
            sawMove = true;
        }
        else if (arg == "--dry-run")
        {
            sawDryRun = true;
        }
        else
        {
            throw std::invalid_argument("未知参数: " + arg);
        }
    }

    if (options.showHelp)
    {
        return options;   // --help 优先，不要求 --dir
    }

    if (options.scanDir.empty())
    {
        throw std::invalid_argument("缺少必需参数 --dir <目录>");
    }

    // 优先级：默认只预览；只有显式给了 --move 且没给 --dry-run 才允许真正移动
    // （--move 与 --dry-run 同时出现时，--dry-run 生效）
    options.dryRun = !sawMove || sawDryRun;

    return options;
}

std::string CommandLine::helpText()
{
    return
        "用法:\n"
        "  FileDeduper --dir <目录> [--dry-run] [--move <备份目录>]\n"
        "  FileDeduper --help\n"
        "\n"
        "选项:\n"
        "  --dir <目录>        要扫描的目录（必填）\n"
        "  --dry-run           只预览结果，不改动任何文件（默认行为）\n"
        "  --move <备份目录>   把每组中多余的副本移动到该目录；\n"
        "                      与 --dry-run 同时给出时，以 --dry-run 为准\n"
        "  --help, -h          显示本帮助并退出\n"
        "\n"
        "退出码:\n"
        "  0  成功\n"
        "  1  运行错误（目录不存在、文件读取失败等）\n"
        "  2  命令行参数错误\n";
}
