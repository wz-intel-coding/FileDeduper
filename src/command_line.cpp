// command_line.cpp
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
        else if (arg == "--save")
        {
            options.savePath = requireValue(argc, argv, i, arg);
        }
        else if (arg == "--load")
        {
            options.loadPath = requireValue(argc, argv, i, arg);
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

    // --load 模式不需要 --dir，但不能和 --dir / --save / --move 混用
    if (options.loadPath.has_value())
    {
        if (!options.scanDir.empty())
        {
            throw std::invalid_argument("--load 不能与 --dir 同时使用");
        }
        if (options.savePath.has_value())
        {
            throw std::invalid_argument("--save 不能与 --load 同时使用");
        }
        if (options.moveDir.has_value())
        {
            throw std::invalid_argument("--move 不能与 --load 同时使用");
        }
        options.dryRun = true;
        return options;
    }

    if (options.scanDir.empty())
    {
        throw std::invalid_argument("缺少必需参数 --dir <目录>（或 --load <结果文件>）");
    }

    // 优先级：默认只预览；只有显式给了 --move 且没给 --dry-run 才允许真正移动
    options.dryRun = !sawMove || sawDryRun;

    return options;
}

std::string CommandLine::helpText()
{
    return
        "用法:\n"
        "  FileDeduper --dir <目录> [--dry-run] [--save <结果文件>] [--move <备份目录>]\n"
        "  FileDeduper --load <结果文件>\n"
        "  FileDeduper --help\n"
        "\n"
        "选项:\n"
        "  --dir <目录>        要扫描的目录（--load 时不需要）\n"
        "  --dry-run           只预览结果，不改动任何文件（默认行为）\n"
        "  --move <备份目录>   把每组中多余的副本移动到该目录；\n"
        "                      与 --dry-run 同时给出时，以 --dry-run 为准\n"
        "  --save <结果文件>   把本次扫描结果保存到文件，之后可用 --load 直接查看\n"
        "  --load <结果文件>   加载之前保存的结果文件并显示报告（不重新扫描）\n"
        "  --help, -h          显示本帮助并退出\n"
        "\n"
        "退出码:\n"
        "  0  成功\n"
        "  1  运行错误（目录不存在、文件读取失败等）\n"
        "  2  命令行参数错误\n";
}
