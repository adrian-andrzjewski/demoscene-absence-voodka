#include "enhanced_tile_executor.h"

#include <algorithm>

#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
#include <Windows.h>
#endif

namespace voodka {
namespace enhanced {
namespace tiles {

namespace {

constexpr uint32_t kLargeStageClaimThreshold = 2048u;
constexpr uint32_t kSmallStageClaimBatch = 1u;
constexpr uint32_t kLargeStageClaimBatch = 8u;

}  // namespace

#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
namespace {

uint64_t currentThreadCpuTime100ns() {
    FILETIME creation{};
    FILETIME exit{};
    FILETIME kernel{};
    FILETIME user{};
    if (!GetThreadTimes(GetCurrentThread(), &creation, &exit, &kernel, &user))
        return 0;
    ULARGE_INTEGER kernelValue{};
    ULARGE_INTEGER userValue{};
    kernelValue.LowPart = kernel.dwLowDateTime;
    kernelValue.HighPart = kernel.dwHighDateTime;
    userValue.LowPart = user.dwLowDateTime;
    userValue.HighPart = user.dwHighDateTime;
    return kernelValue.QuadPart + userValue.QuadPart;
}

uint64_t currentWallTime100ns() {
    static const uint64_t frequency = [] {
        LARGE_INTEGER value{};
        return QueryPerformanceFrequency(&value) && value.QuadPart > 0
            ? static_cast<uint64_t>(value.QuadPart) : 0u;
    }();
    LARGE_INTEGER counter{};
    if (frequency == 0 || !QueryPerformanceCounter(&counter) ||
        counter.QuadPart < 0)
        return 0;
    const uint64_t ticks = static_cast<uint64_t>(counter.QuadPart);
    constexpr uint64_t kHundredNanosecondsPerSecond = 10000000u;
    return (ticks / frequency) * kHundredNanosecondsPerSecond +
        ((ticks % frequency) * kHundredNanosecondsPerSecond) / frequency;
}

uint64_t currentThreadCycles() {
    ULONG64 cycles = 0;
    return QueryThreadCycleTime(GetCurrentThread(), &cycles)
        ? static_cast<uint64_t>(cycles) : 0u;
}

}  // namespace
#endif

TileExecutor::~TileExecutor() {
    stop();
}

void TileExecutor::start(uint32_t backgroundThreads) {
    stop();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        generation_ = 0;
    }
#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    claimBatchSize_ = 0;
    workerDiagnosticsEnabled_ = false;
    workerDiagnostics_.clear();
#endif
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    if (backgroundThreads != 0 &&
        failNextStart_.exchange(false, std::memory_order_acq_rel))
        return;
#endif
    try {
        for (uint32_t i = 0; i < backgroundThreads; ++i)
            threads_.emplace_back([this, i] { workerLoop(i + 1u); });
    } catch (...) {
        stop();
    }
}

uint32_t TileExecutor::workerCount() const {
    return 1u + static_cast<uint32_t>(threads_.size());
}

#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
bool TileExecutor::setBatchSizeForBenchmark(uint32_t batchSize) {
    if (batchSize != 0u && batchSize != 1u && batchSize != 2u &&
        batchSize != 4u &&
        batchSize != 8u)
        return false;
    claimBatchSize_ = batchSize;
    return true;
}

bool TileExecutor::setDiagnosticsEnabledForBenchmark(bool enabled) {
    if (!enabled) {
        workerDiagnosticsEnabled_ = false;
        workerDiagnostics_.clear();
        return true;
    }
    try {
        workerDiagnostics_.assign(workerCount(), WorkerDiagnostics{});
    } catch (...) {
        workerDiagnostics_.clear();
        return false;
    }
    workerDiagnosticsEnabled_ = true;
    return true;
}

void TileExecutor::resetDiagnosticsForBenchmark() {
    if (!workerDiagnosticsEnabled_) return;
    std::fill(workerDiagnostics_.begin(), workerDiagnostics_.end(),
              WorkerDiagnostics{});
}

uint32_t TileExecutor::getDiagnosticsForBenchmark(
    uint64_t* taskCounts, uint64_t* cpuTime100ns,
    uint64_t* wallTime100ns, uint64_t* cpuCycles,
    uint32_t capacity) const {
    if (!workerDiagnosticsEnabled_ || !taskCounts || !cpuTime100ns ||
        !wallTime100ns || !cpuCycles)
        return 0;
    const uint32_t count = std::min<uint32_t>(
        static_cast<uint32_t>(workerDiagnostics_.size()), capacity);
    for (uint32_t i = 0; i < count; ++i) {
        taskCounts[i] = workerDiagnostics_[i].task_count;
        cpuTime100ns[i] = workerDiagnostics_[i].cpu_time_100ns;
        wallTime100ns[i] = workerDiagnostics_[i].wall_time_100ns;
        cpuCycles[i] = workerDiagnostics_[i].cpu_cycles;
    }
    return count;
}
#endif

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
uint32_t TileExecutor::activeTaskCount() const {
    return activeTasks_.load(std::memory_order_acquire);
}

void TileExecutor::setFailNextStartForTesting() {
    failNextStart_.store(true, std::memory_order_release);
}
#endif

void TileExecutor::run(uint32_t count,
                       const std::function<void(uint32_t)>& task,
                       bool parallel) {
    if (count == 0) return;
    if (!parallel || threads_.empty()) {
#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
        if (workerDiagnosticsEnabled_ && !workerDiagnostics_.empty()) {
            const uint64_t cpuStart = currentThreadCpuTime100ns();
            const uint64_t wallStart = currentWallTime100ns();
            const uint64_t cyclesStart = currentThreadCycles();
            for (uint32_t i = 0; i < count; ++i) task(i);
            const uint64_t cpuEnd = currentThreadCpuTime100ns();
            const uint64_t wallEnd = currentWallTime100ns();
            const uint64_t cyclesEnd = currentThreadCycles();
            workerDiagnostics_[0].task_count += count;
            if (cpuEnd >= cpuStart)
                workerDiagnostics_[0].cpu_time_100ns += cpuEnd - cpuStart;
            if (wallEnd >= wallStart)
                workerDiagnostics_[0].wall_time_100ns += wallEnd - wallStart;
            if (cyclesEnd >= cyclesStart)
                workerDiagnostics_[0].cpu_cycles += cyclesEnd - cyclesStart;
            return;
        }
#endif
        for (uint32_t i = 0; i < count; ++i) task(i);
        return;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        task_ = task;
        count_ = count;
        next_.store(0, std::memory_order_relaxed);
        remaining_ = static_cast<uint32_t>(threads_.size());
        ++generation_;
    }
    startCv_.notify_all();
    runClaimedTasks(0);
    std::unique_lock<std::mutex> lock(mutex_);
    doneCv_.wait(lock, [this] { return remaining_ == 0; });
    task_ = {};
}

void TileExecutor::stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
        ++generation_;
    }
    startCv_.notify_all();
    for (auto& thread : threads_) {
        if (thread.joinable()) thread.join();
    }
    threads_.clear();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = false;
        task_ = {};
        count_ = 0;
        remaining_ = 0;
    }
#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    workerDiagnosticsEnabled_ = false;
    workerDiagnostics_.clear();
#endif
}

#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
void TileExecutor::runClaimedTasks(uint32_t workerIndex) {
    const bool trackWorker = workerDiagnosticsEnabled_ &&
                             workerIndex < workerDiagnostics_.size();
    const uint64_t cpuStart = trackWorker ? currentThreadCpuTime100ns() : 0;
    const uint64_t wallStart = trackWorker ? currentWallTime100ns() : 0;
    const uint64_t cyclesStart = trackWorker ? currentThreadCycles() : 0;
    uint64_t localTaskCount = 0;
#else
void TileExecutor::runClaimedTasks(uint32_t workerIndex) {
    (void)workerIndex;
#endif
    const uint32_t count = count_;
    uint32_t batchSize = 0;
#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    batchSize = claimBatchSize_;
#endif
    if (batchSize == 0)
        batchSize = count >= kLargeStageClaimThreshold
            ? kLargeStageClaimBatch : kSmallStageClaimBatch;
    const auto executeTask = [this](uint32_t index) {
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
        activeTasks_.fetch_add(1, std::memory_order_acq_rel);
#endif
        task_(index);
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
        activeTasks_.fetch_sub(1, std::memory_order_acq_rel);
#endif
    };
#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    if (trackWorker) {
        while (true) {
            const uint32_t begin = next_.fetch_add(batchSize,
                                                   std::memory_order_relaxed);
            if (begin >= count) break;
            const uint32_t end = count - begin < batchSize
                ? count : begin + batchSize;
            for (uint32_t index = begin; index < end; ++index) {
                executeTask(index);
                ++localTaskCount;
            }
        }
    } else
#endif
    {
        while (true) {
            const uint32_t begin = next_.fetch_add(batchSize,
                                                   std::memory_order_relaxed);
            if (begin >= count) break;
            const uint32_t end = count - begin < batchSize
                ? count : begin + batchSize;
            for (uint32_t index = begin; index < end; ++index)
                executeTask(index);
        }
    }
#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    if (trackWorker) {
        const uint64_t cpuEnd = currentThreadCpuTime100ns();
        const uint64_t wallEnd = currentWallTime100ns();
        const uint64_t cyclesEnd = currentThreadCycles();
        WorkerDiagnostics& diagnostics = workerDiagnostics_[workerIndex];
        diagnostics.task_count += localTaskCount;
        if (cpuEnd >= cpuStart)
            diagnostics.cpu_time_100ns += cpuEnd - cpuStart;
        if (wallEnd >= wallStart)
            diagnostics.wall_time_100ns += wallEnd - wallStart;
        if (cyclesEnd >= cyclesStart)
            diagnostics.cpu_cycles += cyclesEnd - cyclesStart;
    }
#endif
}

void TileExecutor::workerLoop(uint32_t workerIndex) {
    std::unique_lock<std::mutex> lock(mutex_);
    uint64_t observedGeneration = 0;
    while (true) {
        startCv_.wait(lock, [this, observedGeneration] {
            return stopping_ || generation_ != observedGeneration;
        });
        if (stopping_) return;
        observedGeneration = generation_;
        lock.unlock();
        runClaimedTasks(workerIndex);
        lock.lock();
        if (--remaining_ == 0) doneCv_.notify_one();
    }
}

}  // namespace tiles
}  // namespace enhanced
}  // namespace voodka
