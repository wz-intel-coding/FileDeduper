// command_line.cpp
#include "command_line.h"

#include <charconv>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <system_error>

#include "dedup_options.h"

namespace
{
    bool looksLikeOption(const std::string& text)
    {
        return text.size() > 1 && text.front() == '-';
    }

    std::size_t parseThreadCount(const std::string& text, const std::string& optionName)
    {
        std::uintmax_t value = 0;
        const char* begin = text.data();
        const char* end = begin + text.size();
        const std::from_chars_result res = std::from_chars(begin, end, value);
        if (res.ec != std::errc() || res.ptr != end || value > kMaxThreadCount)
        {
            throw std::invalid_argument("选项 " + optionName + " 需要 0~" + std::to_string(kMaxThreadCount) +
                                        " 的整数（0 表示自动）: " + text);
        }
        return static_cast<std::size_t>(value);
    }

    // 取选项后面的那个参数值；缺值、空值或下一个参数是选项时报错
    std::string requireValue(int argc, char* argv[], int& i, const std::string& optionName)
    {
        if (i + 1 >= argc)
        {
            throw std::invalid_argument("选项 " + optionName + " 缺少参数值");
        }
        const std::string value = argv[i + 1];
        if (value.empty())
        {
            throw std::invalid_argument("选项 " + optionName + " 的参数值不能为空");
        }
        if (looksLikeOption(value))
        {
            throw std::invalid_argument("选项 " + optionName + " 缺少参数值（下一个参数是选项: " + value + "）");
        }
        ++i;
        return value;
    }
} // namespace

CommandLineOptions CommandLine::parse(int argc, char* argv[]) const
{
    CommandLineOptions options;

    // --help 优先：只要出现就打印帮助，不校验其余参数
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h")
        {
            options.showHelp = true;
            return options;
        }
    }

    // 其次 --version：只要出现就打印版本，不校验其余参数
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--version")
        {
            options.showVersion = true;
            return options;
        }
    }

    bool sawDir = false;
    bool sawMove = false;
    bool sawSave = false;
    bool sawLoad = false;
    bool sawThreads = false;
    bool sawDryRun = false;

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];

        if (arg == "--dir")
        {
            if (sawDir)
            {
                throw std::invalid_argument("--dir 只能指定一次");
            }
            options.scanDir = requireValue(argc, argv, i, arg);
            sawDir = true;
        }
        else if (arg == "--move")
        {
            if (sawMove)
            {
                throw std::invalid_argument("--move 只能指定一次");
            }
            options.moveDir = requireValue(argc, argv, i, arg);
            sawMove = true;
        }
        else if (arg == "--save")
        {
            if (sawSave)
            {
                throw std::invalid_argument("--save 只能指定一次");
            }
            options.savePath = requireValue(argc, argv, i, arg);
            sawSave = true;
        }
        else if (arg == "--load")
        {
            if (sawLoad)
            {
                throw std::invalid_argument("--load 只能指定一次");
            }
            options.loadPath = requireValue(argc, argv, i, arg);
            sawLoad = true;
        }
        else if (arg == "--threads")
        {
            if (sawThreads)
            {
                throw std::invalid_argument("--threads 只能指定一次");
            }
            options.threadCount = parseThreadCount(requireValue(argc, argv, i, arg), arg);
            sawThreads = true;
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
        if (sawThreads)
        {
            throw std::invalid_argument("--threads 不能与 --load 同时使用");
        }
        options.dryRun = true;
        return options;
    }

    if (options.scanDir.empty())
    {
        throw std::invalid_argument("缺少必需参数 --dir <目录>（或 --load <结果文件>）");
    }

    // 优先级：默认只预览；只有显式给了 --move 且没给 --dry-run 才真正移动
    options.dryRun = !sawMove || sawDryRun;

    return options;
}

std::string CommandLine::helpText()
{
    return
        "用法:\n"
        "  FileDeduper --dir <目录> [--dry-run] [--threads <N>] [--save <结果文件>] [--move <备份目录>]\n"
        "  FileDeduper --load <结果文件>\n"
        "  FileDeduper --version\n"
        "  FileDeduper --help\n"
        "\n"
        "选项:\n"
        "  --dir <目录>        要扫描的目录（--load 时不需要）\n"
        "  --dry-run           只预览结果，不改动任何文件（默认行为）；\n"
        "                      与 --move 同时给出时只打印将移动的文件，不实际移动\n"
        "  --threads <N>       并行工作线程数（1~64）；0 或省略 = 自动（硬件线程数，上限 8）\n"
        "  --move <备份目录>   把每组中除第一个以外的副本移动到该目录；\n"
        "                      保留相对扫描目录的路径，重名自动加序号，不覆盖已有文件\n"
        "  --save <结果文件>   把本次扫描结果保存到文件，之后可用 --load 直接查看\n"
        "  --load <结果文件>   加载之前保存的结果文件并显示报告（不重新扫描）\n"
        "  --version           显示版本号并退出\n"
        "  --help, -h          显示本帮助并退出\n"
        "\n"
        "退出码:\n"
        "  0    成功\n"
        "  1    运行错误（目录不存在、文件读取/移动失败等）\n"
        "  2    命令行参数错误\n"
        "  130  操作被取消\n";
}
