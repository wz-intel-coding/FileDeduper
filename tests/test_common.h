#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <system_error>

namespace test
{
    inline int g_failures = 0;

    inline void check(bool condition, const char* expression, const char* file, int line)
    {
        if (!condition)
        {
            ++g_failures;
            std::cerr << file << ":" << line << ": 检查失败: " << expression << '\n';
        }
    }

    inline int finish(const char* name)
    {
        if (g_failures == 0)
        {
            std::cout << name << ": 全部通过\n";
            return 0;
        }
        std::cerr << name << ": " << g_failures << " 项检查失败\n";
        return 1;
    }

    inline std::filesystem::path makeTempDir()
    {
        static int counter = 0;
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const std::filesystem::path dir = std::filesystem::temp_directory_path() /
            ("FileDeduperTest_" + std::to_string(stamp) + "_" + std::to_string(++counter));
        std::filesystem::create_directories(dir);
        return dir;
    }

    class TempDir
    {
    public:
        TempDir() : path_(makeTempDir()) {}
        ~TempDir()
        {
            std::error_code ec;
            std::filesystem::remove_all(path_, ec);
        }

        TempDir(const TempDir&) = delete;
        TempDir& operator=(const TempDir&) = delete;

        const std::filesystem::path& path() const { return path_; }

    private:
        std::filesystem::path path_;
    };

    inline void writeFile(const std::filesystem::path& file, const std::string& content)
    {
        std::error_code ec;
        if (!file.parent_path().empty())
        {
            std::filesystem::create_directories(file.parent_path(), ec);
        }
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
    }
} // namespace test

#define CHECK(expr) ::test::check((expr), #expr, __FILE__, __LINE__)
