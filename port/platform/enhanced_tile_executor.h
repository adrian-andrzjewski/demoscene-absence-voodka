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

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    uint32_t activeTaskCount() const;
    void setFailNextStartForTesting();
#endif

private:
    void stop();
    void runClaimedTasks();
    void workerLoop();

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
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    std::atomic<uint32_t> activeTasks_{0};
    std::atomic<bool> failNextStart_{false};
#endif
};

}  // namespace tiles
}  // namespace enhanced
}  // namespace voodka

#endif
