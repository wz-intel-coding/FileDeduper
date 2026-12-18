#include "test_common.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "dedup_options.h"
#include "fast_hash64.h"
#include "hash_calculator.h"

namespace
{
    std::string makePattern(std::size_t size, unsigned int delta = 0)
    {
        std::string data(size, '\0');
        for (std::size_t i = 0; i < size; ++i)
        {
            data[i] = static_cast<char>(static_cast<unsigned char>(i * 31 + 7 + delta));
        }
        return data;
    }
} // namespace

int main()
{
    test::TempDir dir;
    const HashCalculator hasher;

    // FastHash64 已知向量：覆盖空输入、短输入、128 字节边界、129 字节进入长输入路径
    CHECK(fastHash64("", 0, 0) == 0x87a7b051ebdd1d1eULL);
    CHECK(fastHash64("hello", 5, 0) == 0xc9a27665e933915eULL);
    CHECK(fastHash64("world", 5, 0) == 0x515d27361f46d14eULL);
    CHECK(fastHash64("abcdefghijklmnopqrstuvwxyz", 26, 0) == 0xd04b644f57afd5b9ULL);

    std::string bytes128(128, '\0');
    for (std::size_t i = 0; i < bytes128.size(); ++i)
    {
        bytes128[i] = static_cast<char>(i);
    }
    CHECK(fastHash64(bytes128.data(), bytes128.size(), 0) == 0x6185e9aee9f48a9eULL);

    const std::string bytes129 = bytes128 + "x";
    CHECK(fastHash64(bytes129.data(), bytes129.size(), 0) == 0xaa5644253fa8675dULL);

    // 流式一致性：分块方式不影响结果，digest 可重复调用且不改变状态
    const std::string large = makePattern(600 * 1024);
    const std::uint64_t oneShot = fastHash64(large.data(), large.size(), 0);

    FastHash64 streaming;
    std::size_t offset = 0;
    while (offset < large.size())
    {
        std::size_t chunk = (offset % 137) + 1;
        if (offset + chunk > large.size())
        {
            chunk = large.size() - offset;
        }
        streaming.update(large.data() + offset, chunk);
        offset += chunk;
    }
    CHECK(streaming.digest() == oneShot);
    CHECK(streaming.digest() == oneShot);

    // 不同 seed 得到不同结果；单字节变化改变结果
    CHECK(fastHash64(large.data(), large.size(), 1) != oneShot);
    std::string mutated = large;
    mutated[mutated.size() / 2] = static_cast<char>(mutated[mutated.size() / 2] ^ 0x01);
    CHECK(fastHash64(mutated.data(), mutated.size(), 0) != oneShot);

    // 分布粗检：连续整数输入哈希无重复
    std::set<std::uint64_t> seen;
    for (std::uint64_t i = 0; i < 2000; ++i)
    {
        unsigned char bytes[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
        for (int b = 0; b < 8; ++b)
        {
            bytes[b] = static_cast<unsigned char>((i >> (b * 8)) & 0xFF);
        }
        seen.insert(fastHash64(bytes, sizeof(bytes), 0));
    }
    CHECK(seen.size() == 2000);

    // HashCalculator：小文件（一次性快速路径）、空文件、大文件（流式路径）
    const auto helloPath = dir.path() / "hello.txt";
    test::writeFile(helloPath, "hello");
    CHECK(hasher.compute(helloPath) == fastHash64("hello", 5, 0));

    const auto emptyPath = dir.path() / "empty.bin";
    test::writeFile(emptyPath, "");
    CHECK(hasher.compute(emptyPath) == fastHash64("", 0, 0));

    const auto largePath = dir.path() / "large.bin";
    test::writeFile(largePath, large);
    CHECK(hasher.compute(largePath) == oneShot);

    // 快速指纹：内容相同则相同；尾巴不同则不同
    const std::string sample = makePattern(10000);
    const auto quickA = dir.path() / "quick_a.bin";
    const auto quickB = dir.path() / "quick_b.bin";
    std::string sampleB = sample;
    sampleB[sampleB.size() - 1] = static_cast<char>(sampleB[sampleB.size() - 1] ^ 0x5A);
    const auto quickC = dir.path() / "quick_c.bin";
    test::writeFile(quickA, sample);
    test::writeFile(quickB, sample);
    test::writeFile(quickC, sampleB);
    const std::uint64_t keyA = hasher.computeQuick(quickA, sample.size(), 4096);
    const std::uint64_t keyB = hasher.computeQuick(quickB, sample.size(), 4096);
    const std::uint64_t keyC = hasher.computeQuick(quickC, sample.size(), 4096);
    CHECK(keyA == keyB);
    CHECK(keyA != keyC);

    // 取消令牌：已取消时直接抛 OperationCancelled
    CancelToken token;
    token.cancel();
    bool cancelled = false;
    try
    {
        hasher.compute(helloPath, &token);
    }
    catch (const OperationCancelled&)
    {
        cancelled = true;
    }
    CHECK(cancelled);

    cancelled = false;
    try
    {
        hasher.computeQuick(helloPath, 5, 4, &token);
    }
    catch (const OperationCancelled&)
    {
        cancelled = true;
    }
    CHECK(cancelled);

    // 缺失文件抛 runtime_error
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
