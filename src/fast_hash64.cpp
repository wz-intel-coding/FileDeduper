#include "fast_hash64.h"

#include <cstring>

#if (defined(_MSC_VER) && defined(_M_X64)) || defined(__SSE2__)
#include <emmintrin.h>
#endif

#if defined(_MSC_VER) && defined(_M_X64)
#include <intrin.h>
#endif

namespace
{
    constexpr std::uint64_t kSecret[8] = {
        0x9E3779B185EBCA87ULL, 0xC2B2AE3D27D4EB4FULL, 0x165667B19E3779F9ULL, 0x85EBCA77C2B2AE63ULL,
        0x27D4EB2F165667C5ULL, 0xD6E8FEB86659FD93ULL, 0xA5A3564E27F8862FULL, 0x9E3779B97F4A7C15ULL
    };

    constexpr std::uint64_t kGolden = 0x9E3779B97F4A7C15ULL;

    inline std::uint64_t rotl64(std::uint64_t x, int bits) noexcept
    {
        return (x << bits) | (x >> (64 - bits));
    }

    inline void mul128(std::uint64_t a, std::uint64_t b, std::uint64_t& low, std::uint64_t& high) noexcept
    {
#if defined(_MSC_VER) && defined(_M_X64)
        low = _umul128(a, b, &high);
#elif defined(__SIZEOF_INT128__)
        const unsigned __int128 product = static_cast<unsigned __int128>(a) * static_cast<unsigned __int128>(b);
        low = static_cast<std::uint64_t>(product);
        high = static_cast<std::uint64_t>(product >> 64);
#else
        const std::uint64_t aLow = a & 0xFFFFFFFFULL;
        const std::uint64_t aHigh = a >> 32;
        const std::uint64_t bLow = b & 0xFFFFFFFFULL;
        const std::uint64_t bHigh = b >> 32;

        const std::uint64_t p00 = aLow * bLow;
        const std::uint64_t p01 = aLow * bHigh;
        const std::uint64_t p10 = aHigh * bLow;
        const std::uint64_t p11 = aHigh * bHigh;

        const std::uint64_t middle = (p00 >> 32) + (p01 & 0xFFFFFFFFULL) + (p10 & 0xFFFFFFFFULL);
        low = (p00 & 0xFFFFFFFFULL) | (middle << 32);
        high = p11 + (p01 >> 32) + (p10 >> 32) + (middle >> 32);
#endif
    }

    // 64x64->128 乘法折叠：低 64 位异或高 64 位
    inline std::uint64_t foldMul(std::uint64_t a, std::uint64_t b) noexcept
    {
        std::uint64_t low = 0;
        std::uint64_t high = 0;
        mul128(a, b, low, high);
        return low ^ high;
    }

    inline std::uint64_t read64(const unsigned char* p) noexcept
    {
        std::uint64_t value = 0;
        std::memcpy(&value, p, sizeof(value));
        return value;
    }

    inline std::uint32_t read32(const unsigned char* p) noexcept
    {
        std::uint32_t value = 0;
        std::memcpy(&value, p, sizeof(value));
        return value;
    }

    inline std::uint64_t avalanche64(std::uint64_t h) noexcept
    {
        h ^= h >> 33;
        h *= 0xFF51AFD7ED558CCDULL;
        h ^= h >> 33;
        h *= 0xC4CEB9FE1A85EC53ULL;
        h ^= h >> 33;
        return h;
    }

    inline void accumulateStripe(std::uint64_t (&acc)[8], const unsigned char* p) noexcept
    {
#if (defined(_MSC_VER) && defined(_M_X64)) || defined(__SSE2__)
        // SSE2 基线：每 16 字节一次 32x32 双路乘法（pmuludq），64 字节仅 4 次乘法
        __m128i* const accVec = reinterpret_cast<__m128i*>(acc);
        for (std::size_t i = 0; i < 4; ++i)
        {
            const __m128i dataVec = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p + i * 16));
            const __m128i keyVec = _mm_loadu_si128(reinterpret_cast<const __m128i*>(kSecret + i * 2));
            const __m128i mixed = _mm_xor_si128(dataVec, keyVec);
            const __m128i mixedHigh = _mm_srli_epi64(mixed, 32);
            const __m128i product = _mm_mul_epu32(mixed, mixedHigh);
            const __m128i swapped = _mm_shuffle_epi32(dataVec, _MM_SHUFFLE(1, 0, 3, 2));
            const __m128i added = _mm_add_epi64(product, swapped);
            accVec[i] = _mm_add_epi64(accVec[i], added);
        }
#else
        acc[0] += foldMul(read64(p + 0), kSecret[0]);
        acc[1] += foldMul(read64(p + 8), kSecret[1]);
        acc[2] += foldMul(read64(p + 16), kSecret[2]);
        acc[3] += foldMul(read64(p + 24), kSecret[3]);
        acc[4] += foldMul(read64(p + 32), kSecret[4]);
        acc[5] += foldMul(read64(p + 40), kSecret[5]);
        acc[6] += foldMul(read64(p + 48), kSecret[6]);
        acc[7] += foldMul(read64(p + 56), kSecret[7]);
#endif
    }

    // 128 字节以内（含恰好 128 字节）的短输入快速路径：
    // 使用两路独立的 64x64->128 乘法折叠，减少依赖链长度
    inline std::uint64_t shortHash(const unsigned char* p, std::size_t len, std::uint64_t seed) noexcept
    {
        const std::uint64_t lengthMix = static_cast<std::uint64_t>(len) * kGolden;
        if (len <= 16)
        {
            std::uint64_t h = seed ^ lengthMix ^ 0x243F6A8885A308D3ULL;
            if (len >= 8)
            {
                h ^= foldMul(read64(p) ^ kSecret[0], read64(p + len - 8) ^ kSecret[1]);
            }
            else if (len >= 4)
            {
                const std::uint64_t a = read32(p);
                const std::uint64_t b = read32(p + len - 4);
                h ^= foldMul(a ^ kSecret[2], b ^ kSecret[3]);
            }
            else if (len > 0)
            {
                std::uint64_t packed = 0;
                for (std::size_t i = 0; i < len; ++i)
                {
                    packed |= static_cast<std::uint64_t>(p[i]) << (i * 8);
                }
                h ^= foldMul(packed ^ kSecret[4], kSecret[5]);
            }
            // 单次乘法雪崩，缩短短输入延迟链
            h ^= h >> 37;
            h *= 0x165667919E3779F9ULL;
            h ^= h >> 32;
            return h;
        }

        std::uint64_t h1 = seed ^ lengthMix ^ 0x243F6A8885A308D3ULL;
        std::uint64_t h2 = (seed ^ 0x517CC1B727220A95ULL) + lengthMix;
        std::size_t offset = 0;
        while (offset + 32 <= len)
        {
            h1 ^= foldMul(read64(p + offset) ^ kSecret[0], read64(p + offset + 8) ^ kSecret[1]);
            h2 += foldMul(read64(p + offset + 16) ^ kSecret[2], read64(p + offset + 24) ^ kSecret[3]);
            offset += 32;
        }

        const std::size_t remaining = len - offset;
        const unsigned char* const tail = p + offset;
        if (remaining >= 16)
        {
            h1 ^= foldMul(read64(tail) ^ kSecret[4], read64(tail + 8) ^ kSecret[5]);
            const unsigned char* const last = p + len - 16;
            h2 ^= foldMul(read64(last) ^ kSecret[6], read64(last + 8) ^ kSecret[7]);
        }
        else if (remaining >= 8)
        {
            h1 ^= foldMul(read64(tail) ^ kSecret[4], read64(tail + remaining - 8) ^ kSecret[5]);
        }
        else if (remaining >= 4)
        {
            const std::uint64_t a = read32(tail);
            const std::uint64_t b = read32(tail + remaining - 4);
            h2 ^= foldMul(a ^ kSecret[6], b ^ kSecret[7]);
        }
        else if (remaining > 0)
        {
            std::uint64_t packed = 0;
            for (std::size_t i = 0; i < remaining; ++i)
            {
                packed |= static_cast<std::uint64_t>(tail[i]) << (i * 8);
            }
            h1 ^= foldMul(packed ^ kSecret[4], kSecret[7]);
        }

        std::uint64_t h = h1 ^ rotl64(h2, 29) ^ foldMul(h1, h2);
        h ^= h >> 37;
        h *= 0x165667919E3779F9ULL;
        h ^= h >> 32;
        return h;
    }
} // namespace

FastHash64::FastHash64(std::uint64_t seed) noexcept
{
    reset(seed);
}

void FastHash64::reset(std::uint64_t seed) noexcept
{
    seed_ = seed;
    totalSize_ = 0;
    buffered_ = 0;
    accReady_ = false;
}

void FastHash64::initializeAccumulators() noexcept
{
    for (std::size_t i = 0; i < 8; ++i)
    {
        acc_[i] = kSecret[i] ^ (seed_ + static_cast<std::uint64_t>(i) * kGolden);
    }
    accReady_ = true;
}

void FastHash64::update(const void* data, std::size_t size) noexcept
{
    if (size == 0 || data == nullptr)
    {
        return;
    }

    const unsigned char* p = static_cast<const unsigned char*>(data);
    totalSize_ += static_cast<std::uint64_t>(size);

    // 短输入阶段：全部数据留在 128 字节缓冲内，digest 走短输入快速路径
    if (totalSize_ <= sizeof(buffer_))
    {
        std::memcpy(buffer_ + buffered_, p, size);
        buffered_ += size;
        return;
    }

    // 进入长输入路径：累加器按需初始化一次
    if (!accReady_)
    {
        initializeAccumulators();
    }

    // 从短输入切换到长输入：先把缓冲中已有的整 64 字节条带处理掉
    if (buffered_ >= 64)
    {
        std::size_t offset = 0;
        while (buffered_ - offset >= 64)
        {
            accumulateStripe(acc_, buffer_ + offset);
            offset += 64;
        }
        const std::size_t remaining = buffered_ - offset;
        if (remaining > 0)
        {
            std::memmove(buffer_, buffer_ + offset, remaining);
        }
        buffered_ = remaining;
    }

    // 长输入阶段：始终保持 buffered_ < 64
    if (buffered_ > 0)
    {
        const std::size_t needed = 64 - buffered_;
        if (size < needed)
        {
            std::memcpy(buffer_ + buffered_, p, size);
            buffered_ += size;
            return;
        }
        std::memcpy(buffer_ + buffered_, p, needed);
        accumulateStripe(acc_, buffer_);
        p += needed;
        size -= needed;
        buffered_ = 0;
    }

    while (size >= 64)
    {
        accumulateStripe(acc_, p);
        p += 64;
        size -= 64;
    }

    if (size > 0)
    {
        std::memcpy(buffer_, p, size);
        buffered_ = size;
    }
}

std::uint64_t FastHash64::digest() const noexcept
{
    if (totalSize_ <= sizeof(buffer_))
    {
        return shortHash(buffer_, buffered_, seed_);
    }

    // 合并 4 路 SSE 累加器（8 个 64 位 lane）；保持位扩散
    std::uint64_t h = acc_[0] + rotl64(acc_[1], 11);
    h ^= rotl64(acc_[2], 23);
    h += rotl64(acc_[3], 37);
    h ^= rotl64(acc_[4], 41);
    h += rotl64(acc_[5], 53);
    h ^= rotl64(acc_[6], 59);
    h += rotl64(acc_[7], 61);

    // 处理不足 64 字节的尾部（不修改对象状态）
    const unsigned char* p = buffer_;
    std::size_t remaining = buffered_;
    while (remaining >= 8)
    {
        const std::uint64_t value = read64(p);
        h ^= foldMul(value ^ kSecret[7], kGolden);
        h = rotl64(h, 27) * 0xC2B2AE3D27D4EB4FULL;
        p += 8;
        remaining -= 8;
    }
    if (remaining >= 4)
    {
        const std::uint32_t value = read32(p);
        h ^= foldMul(static_cast<std::uint64_t>(value) ^ kSecret[5], 0x165667B19E3779F9ULL);
        h = rotl64(h, 23) * 0x9E3779B185EBCA87ULL;
        p += 4;
        remaining -= 4;
    }
    while (remaining > 0)
    {
        h ^= static_cast<std::uint64_t>(*p) * 0x27D4EB2F165667C5ULL;
        h = rotl64(h, 11) * 0x85EBCA77C2B2AE63ULL;
        ++p;
        --remaining;
    }

    h ^= totalSize_ * kGolden;
    h ^= seed_;
    return avalanche64(h);
}

std::uint64_t fastHash64(const void* data, std::size_t size, std::uint64_t seed) noexcept
{
    if (size <= 128)
    {
        return shortHash(static_cast<const unsigned char*>(data), size, seed);
    }
    FastHash64 hasher(seed);
    hasher.update(data, size);
    return hasher.digest();
}
