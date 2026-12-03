#ifndef VOODKA_ENHANCED_TILE_EXECUTOR_H
#define VOODKA_ENHANCED_TILE_EXECUTOR_H

#include <stdint.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace voodka {
namespace enhanced {
namespace tiles {

class TileExecutor {
public:
    ~TileExecutor();

    void start(uint32_t backgroundThreads);
    uint32_t workerCount() const;
    void run(uint32_t count, const std::function<void(uint32_t)>& task,
             bool parallel);

#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    bool setBatchSizeForBenchmark(uint32_t batchSize);
    bool setDiagnosticsEnabledForBenchmark(bool enabled);
    void resetDiagnosticsForBenchmark();
    uint32_t getDiagnosticsForBenchmark(uint64_t* taskCounts,
                                        uint64_t* cpuTime100ns,
                                        uint64_t* wallTime100ns,
                                        uint64_t* cpuCycles,
                                        uint32_t capacity) const;
#endif

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    uint32_t activeTaskCount() const;
    void setFailNextStartForTesting();
#endif

private:
    void stop();
    void runClaimedTasks(uint32_t workerIndex);
    void workerLoop(uint32_t workerIndex);

    std::vector<std::thread> threads_;
    std::mutex mutex_;
    std::condition_variable startCv_;
    std::condition_variable doneCv_;
    std::function<void(uint32_t)> task_;
    std::atomic<uint32_t> next_{0};
    uint32_t count_ = 0;
    uint32_t remaining_ = 0;
    uint64_t generation_ = 0;
    bool stopping_ = false;
#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4324)
#endif
    struct alignas(64) WorkerDiagnostics {
        uint64_t task_count = 0;
        uint64_t cpu_time_100ns = 0;
        uint64_t wall_time_100ns = 0;
        uint64_t cpu_cycles = 0;
    };
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
    std::vector<WorkerDiagnostics> workerDiagnostics_;
    uint32_t claimBatchSize_ = 0;  // Zero uses the stage-size auto policy.
    bool workerDiagnosticsEnabled_ = false;
#endif
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    std::atomic<uint32_t> activeTasks_{0};
    std::atomic<bool> failNextStart_{false};
#endif
};

}  // namespace tiles
}  // namespace enhanced
}  // namespace voodka

#endif
