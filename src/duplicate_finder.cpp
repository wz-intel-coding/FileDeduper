#include "duplicate_finder.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <fstream>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "hash_calculator.h"
#include "thread_pool.h"

namespace
{
    constexpr std::size_t kCompareBufferSize = 64 * 1024;

    // 按块逐字节比较两个文件内容是否完全相同；打开失败/读取失败抛 std::runtime_error，
    // 取消时抛 OperationCancelled。
    bool filesEqual(const std::filesystem::path& a,
                    const std::filesystem::path& b,
                    const CancelToken* cancel)
    {
        std::ifstream fa(a, std::ios::binary);
        std::ifstream fb(b, std::ios::binary);
        if (!fa || !fb)
        {
            throw std::runtime_error("无法打开文件进行比较: " + a.u8string() + " / " + b.u8string());
        }

        std::vector<char> bufA(kCompareBufferSize);
        std::vector<char> bufB(kCompareBufferSize);

        while (true)
        {
            if (cancel != nullptr && cancel->isCancelled())
            {
                throw OperationCancelled();
            }

            fa.read(bufA.data(), static_cast<std::streamsize>(bufA.size()));
            fb.read(bufB.data(), static_cast<std::streamsize>(bufB.size()));
            if (fa.bad() || fb.bad())
            {
                throw std::runtime_error("读取文件失败: " + a.u8string() + " / " + b.u8string());
            }

            const std::streamsize gotA = fa.gcount();
            const std::streamsize gotB = fb.gcount();
            if (gotA != gotB)
            {
                return false;
            }
            if (gotA == 0)
            {
                return true;   // 两边同时读到末尾
            }
            if (std::memcmp(bufA.data(), bufB.data(), static_cast<std::size_t>(gotA)) != 0)
            {
                return false;
            }
        }
    }

    struct WorkGroup
    {
        std::vector<FileEntry> files;
    };

    struct Bucket
    {
        std::size_t workGroup = 0;
        std::uint64_t hash = 0;
        std::vector<std::size_t> positions;   // 组内原始下标，升序
    };

    struct VerifyOutcome
    {
        bool equal = false;
        std::string error;
    };
} // namespace

std::vector<FileGroup> DuplicateFinder::groupBySize(const std::vector<FileEntry>& files) const
{
    std::vector<FileEntry> sorted = files;

    std::sort(sorted.begin(), sorted.end(),
        [](const FileEntry& a, const FileEntry& b) { return a.size < b.size; });

    std::vector<FileGroup> groups;
    auto groupBegin = sorted.begin();
    while (groupBegin != sorted.end())
    {
        auto groupEnd = groupBegin + 1;
        while (groupEnd != sorted.end() && groupEnd->size == groupBegin->size)
        {
            ++groupEnd;
        }

        if (groupEnd - groupBegin >= 2)
        {
            groups.emplace_back(groupBegin, groupEnd);
        }
        groupBegin = groupEnd;
    }

    return groups;
}

std::vector<DuplicateGroup> DuplicateFinder::findDuplicates(const std::vector<FileEntry>& files,
                                                            std::vector<std::string>* warnings,
                                                            const DedupOptions& options,
                                                            const CancelToken* cancel,
                                                            const ProgressCallback& progress) const
{
    auto addWarning = [warnings](const std::string& message)
    {
        if (warnings != nullptr)
        {
            warnings->push_back(message);
        }
    };

    auto checkCancelled = [cancel]()
    {
        if (cancel != nullptr && cancel->isCancelled())
        {
            throw OperationCancelled();
        }
    };

    std::mutex progressMutex;
    std::size_t stageCompleted = 0;

    auto report = [&progress, &progressMutex](DedupPhase phase, std::size_t completed, std::size_t total)
    {
        if (!progress)
        {
            return;
        }
        std::lock_guard<std::mutex> lock(progressMutex);
        progress(ProgressInfo{ phase, completed, total });
    };

    // 每个阶段的进度在锁内递增并回调，保证 GUI 看到的 completed 单调递增、不跳号
    auto resetStage = [&stageCompleted]()
    {
        stageCompleted = 0;
    };

    auto bumpStage = [&progress, &progressMutex, &stageCompleted](DedupPhase phase, std::size_t total)
    {
        if (!progress)
        {
            return;
        }
        std::lock_guard<std::mutex> lock(progressMutex);
        ++stageCompleted;
        progress(ProgressInfo{ phase, stageCompleted, total });
    };

    checkCancelled();

    const std::vector<FileGroup> sizeGroups = groupBySize(files);
    if (sizeGroups.empty())
    {
        report(DedupPhase::Completed, files.size(), files.size());
        return {};
    }

    const std::size_t threadCount = resolveThreadCount(options.threadCount);
    ThreadPool pool(threadCount);
    const HashCalculator hasher;

    // ---------------- 阶段 1：快速指纹（大文件首尾采样，先少读文件） ----------------
    const bool quickEnabled = options.useQuickSignature && options.quickSignatureSampleSize > 0;

    struct QuickWork
    {
        std::size_t groupIndex = 0;
        std::size_t fileIndex = 0;
    };

    std::vector<std::vector<std::ptrdiff_t>> quickSlot(sizeGroups.size());
    for (std::size_t g = 0; g < sizeGroups.size(); ++g)
    {
        quickSlot[g].assign(sizeGroups[g].size(), -1);
    }

    std::vector<QuickWork> quickWork;
    if (quickEnabled)
    {
        for (std::size_t g = 0; g < sizeGroups.size(); ++g)
        {
            for (std::size_t f = 0; f < sizeGroups[g].size(); ++f)
            {
                if (static_cast<std::uintmax_t>(sizeGroups[g][f].size) > options.quickSignatureThreshold)
                {
                    quickSlot[g][f] = static_cast<std::ptrdiff_t>(quickWork.size());
                    quickWork.push_back(QuickWork{ g, f });
                }
            }
        }
    }

    std::vector<std::uint64_t> quickKeys(quickWork.size(), 0);
    std::vector<std::string> quickErrors(quickWork.size());

    if (!quickWork.empty())
    {
        const std::size_t total = quickWork.size();
        resetStage();
        pool.parallelFor(total, [&](std::size_t index) {
            checkCancelled();
            const QuickWork& work = quickWork[index];
            const FileEntry& entry = sizeGroups[work.groupIndex][work.fileIndex];
            try
            {
                quickKeys[index] = hasher.computeQuick(entry.path, entry.size,
                                                       options.quickSignatureSampleSize, cancel);
            }
            catch (const OperationCancelled&)
            {
                throw;
            }
            catch (const std::exception& ex)
            {
                quickErrors[index] = ex.what();
            }
            bumpStage(DedupPhase::Fingerprinting, total);
        });

        for (std::size_t i = 0; i < quickWork.size(); ++i)
        {
            if (!quickErrors[i].empty())
            {
                addWarning(quickErrors[i]);
            }
        }
    }

    // 按（大小组 -> 快速指纹升序）生成进入全量哈希的候选组
    std::vector<WorkGroup> workGroups;
    for (std::size_t g = 0; g < sizeGroups.size(); ++g)
    {
        std::vector<FileEntry> direct;
        std::map<std::uint64_t, std::vector<FileEntry>> buckets;
        for (std::size_t f = 0; f < sizeGroups[g].size(); ++f)
        {
            const std::ptrdiff_t slot = quickSlot[g][f];
            if (slot < 0)
            {
                direct.push_back(sizeGroups[g][f]);
            }
            else
            {
                const std::size_t index = static_cast<std::size_t>(slot);
                if (!quickErrors[index].empty())
                {
                    continue;   // 快速指纹失败的文件已记警告并跳过
                }
                buckets[quickKeys[index]].push_back(sizeGroups[g][f]);
            }
        }
        if (direct.size() >= 2)
        {
            workGroups.push_back(WorkGroup{ std::move(direct) });
        }
        for (auto& bucket : buckets)
        {
            if (bucket.second.size() >= 2)
            {
                workGroups.push_back(WorkGroup{ std::move(bucket.second) });
            }
        }
    }

    // ---------------- 阶段 2：并行全量哈希 ----------------
    struct HashWork
    {
        std::size_t workGroup = 0;
        std::size_t position = 0;
    };

    std::vector<HashWork> hashWork;
    for (std::size_t g = 0; g < workGroups.size(); ++g)
    {
        for (std::size_t p = 0; p < workGroups[g].files.size(); ++p)
        {
            hashWork.push_back(HashWork{ g, p });
        }
    }

    std::vector<std::uint64_t> fullHashes(hashWork.size(), 0);
    std::vector<std::string> hashErrors(hashWork.size());

    if (!hashWork.empty())
    {
        const std::size_t total = hashWork.size();
        resetStage();
        pool.parallelFor(total, [&](std::size_t index) {
            checkCancelled();
            const HashWork& work = hashWork[index];
            const FileEntry& entry = workGroups[work.workGroup].files[work.position];
            try
            {
                fullHashes[index] = hasher.compute(entry.path, cancel);
            }
            catch (const OperationCancelled&)
            {
                throw;
            }
            catch (const std::exception& ex)
            {
                hashErrors[index] = ex.what();
            }
            bumpStage(DedupPhase::Hashing, total);
        });

        for (std::size_t i = 0; i < hashWork.size(); ++i)
        {
            if (!hashErrors[i].empty())
            {
                addWarning(hashErrors[i]);
            }
        }
    }

    // 在每个候选组内按哈希分桶
    std::vector<Bucket> allBuckets;
    std::size_t hashCursor = 0;
    for (std::size_t g = 0; g < workGroups.size(); ++g)
    {
        std::vector<std::pair<std::uint64_t, std::size_t>> hashed;
        hashed.reserve(workGroups[g].files.size());
        for (std::size_t p = 0; p < workGroups[g].files.size(); ++p)
        {
            if (hashErrors[hashCursor].empty())
            {
                hashed.emplace_back(fullHashes[hashCursor], p);
            }
            ++hashCursor;
        }

        std::sort(hashed.begin(), hashed.end(),
            [](const std::pair<std::uint64_t, std::size_t>& lhs,
                const std::pair<std::uint64_t, std::size_t>& rhs)
            {
                if (lhs.first != rhs.first)
                {
                    return lhs.first < rhs.first;
                }
                return lhs.second < rhs.second;
            });

        std::size_t begin = 0;
        while (begin < hashed.size())
        {
            std::size_t end = begin + 1;
            while (end < hashed.size() && hashed[end].first == hashed[begin].first)
            {
                ++end;
            }
            if (end - begin >= 2)
            {
                Bucket bucket;
                bucket.workGroup = g;
                bucket.hash = hashed[begin].first;
                bucket.positions.reserve(end - begin);
                for (std::size_t i = begin; i < end; ++i)
                {
                    bucket.positions.push_back(hashed[i].second);
                }
                allBuckets.push_back(std::move(bucket));
            }
            begin = end;
        }
    }

    // ---------------- 阶段 3：并行逐字节确认 ----------------
    struct VerifyTask
    {
        std::size_t bucket = 0;
        std::size_t positionIndex = 0;
    };

    std::vector<std::vector<VerifyOutcome>> verifyOutcomes(allBuckets.size());
    std::vector<VerifyTask> verifyTasks;
    for (std::size_t b = 0; b < allBuckets.size(); ++b)
    {
        const std::size_t count = allBuckets[b].positions.size();
        verifyOutcomes[b].resize(count);
        for (std::size_t i = 1; i < count; ++i)
        {
            verifyTasks.push_back(VerifyTask{ b, i });
        }
    }

    if (!verifyTasks.empty())
    {
        const std::size_t total = verifyTasks.size();
        resetStage();
        pool.parallelFor(total, [&](std::size_t index) {
            checkCancelled();
            const VerifyTask& task = verifyTasks[index];
            const Bucket& bucket = allBuckets[task.bucket];
            const std::vector<FileEntry>& groupFiles = workGroups[bucket.workGroup].files;
            const FileEntry& representative = groupFiles[bucket.positions.front()];
            const FileEntry& other = groupFiles[bucket.positions[task.positionIndex]];
            try
            {
                verifyOutcomes[task.bucket][task.positionIndex].equal =
                    filesEqual(representative.path, other.path, cancel);
            }
            catch (const OperationCancelled&)
            {
                throw;
            }
            catch (const std::exception& ex)
            {
                verifyOutcomes[task.bucket][task.positionIndex].error = ex.what();
            }
            bumpStage(DedupPhase::Verifying, total);
        });
    }

    // ---------------- 汇总结果（顺序确定，与线程调度无关） ----------------
    std::vector<DuplicateGroup> result;
    std::size_t nextGroupNo = 1;

    auto addGroup = [&](const std::vector<FileEntry>& groupFiles, std::vector<std::size_t> positions)
    {
        if (positions.size() < 2)
        {
            return;
        }
        std::sort(positions.begin(), positions.end());
        DuplicateGroup group;
        group.groupNo = nextGroupNo++;
        group.files.reserve(positions.size());
        for (const std::size_t pos : positions)
        {
            group.files.push_back(groupFiles[pos]);
        }
        group.singleSize = group.files.front().size;
        const std::uintmax_t fileCount = static_cast<std::uintmax_t>(group.files.size());
        group.totalSize = group.singleSize * fileCount;
        group.reclaimable = group.singleSize * (fileCount - 1);
        result.push_back(std::move(group));
    };

    for (std::size_t b = 0; b < allBuckets.size(); ++b)
    {
        checkCancelled();
        const Bucket& bucket = allBuckets[b];
        const std::vector<FileEntry>& groupFiles = workGroups[bucket.workGroup].files;
        const std::size_t count = bucket.positions.size();

        std::vector<std::size_t> equalPositions;
        std::vector<std::size_t> otherPositions;
        for (std::size_t i = 1; i < count; ++i)
        {
            const VerifyOutcome& outcome = verifyOutcomes[b][i];
            if (!outcome.error.empty())
            {
                addWarning(outcome.error);
            }
            else if (outcome.equal)
            {
                equalPositions.push_back(bucket.positions[i]);
            }
            else
            {
                otherPositions.push_back(bucket.positions[i]);
            }
        }

        if (!equalPositions.empty())
        {
            std::vector<std::size_t> subgroup;
            subgroup.reserve(equalPositions.size() + 1);
            subgroup.push_back(bucket.positions.front());
            subgroup.insert(subgroup.end(), equalPositions.begin(), equalPositions.end());
            addGroup(groupFiles, std::move(subgroup));
        }

        // 哈希碰撞兜底：与代表文件不同的文件彼此之间继续逐字节分组
        if (!otherPositions.empty())
        {
            std::vector<std::vector<std::size_t>> collisionGroups;
            for (const std::size_t pos : otherPositions)
            {
                bool placed = false;
                bool failed = false;
                for (auto& sub : collisionGroups)
                {
                    try
                    {
                        if (filesEqual(groupFiles[pos].path, groupFiles[sub.front()].path, cancel))
                        {
                            sub.push_back(pos);
                            placed = true;
                            break;
                        }
                    }
                    catch (const OperationCancelled&)
                    {
                        throw;
                    }
                    catch (const std::exception& ex)
                    {
                        addWarning(ex.what());
                        failed = true;
                        break;
                    }
                }
                if (!placed && !failed)
                {
                    collisionGroups.push_back({ pos });
                }
            }
            for (auto& sub : collisionGroups)
            {
                addGroup(groupFiles, std::move(sub));
            }
        }
    }

    report(DedupPhase::Completed, files.size(), files.size());
    return result;
}
