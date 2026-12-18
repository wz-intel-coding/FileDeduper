#include "test_common.h"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

#include "hash_calculator.h"

namespace
{
    std::uint64_t referenceFnv1a(const std::string& data)
    {
        std::uint64_t hash = 14695981039346656037ULL;
        for (const char ch : data)
        {
            hash ^= static_cast<std::uint8_t>(ch);
            hash *= 1099511628211ULL;
        }
        return hash;
    }
} // namespace

int main()
{
    test::TempDir dir;
    const HashCalculator hasher;

    const auto helloPath = dir.path() / "hello.txt";
    test::writeFile(helloPath, "hello");
    CHECK(hasher.compute(helloPath) == 0xa430d84680aabd0bULL);

    const auto emptyPath = dir.path() / "empty.bin";
    test::writeFile(emptyPath, "");
    CHECK(hasher.compute(emptyPath) == 14695981039346656037ULL);

    // 正好 64KB：验证缓冲区边界不会漏读或多读
    std::string exact(64 * 1024, '\0');
    for (std::size_t i = 0; i < exact.size(); ++i)
    {
        exact[i] = static_cast<char>(i * 31 + 7);
    }
    const auto exactPath = dir.path() / "exact_64k.bin";
    test::writeFile(exactPath, exact);
    CHECK(hasher.compute(exactPath) == referenceFnv1a(exact));

    // 略大于 64KB，跨缓冲区
    const std::string larger = exact + "tail-data";
    const auto largerPath = dir.path() / "larger.bin";
    test::writeFile(largerPath, larger);
    CHECK(hasher.compute(largerPath) == referenceFnv1a(larger));

    bool threw = false;
    try
    {
        hasher.compute(dir.path() / "missing.bin");
    }
    catch (const std::runtime_error&)
    {
        threw = true;
    }
    CHECK(threw);

    return test::finish("test_hash_calculator");
}
