#include "enhanced_tile_executor.h"

namespace voodka {
namespace enhanced {
namespace tiles {

TileExecutor::~TileExecutor() {
    stop();
}

void TileExecutor::start(uint32_t backgroundThreads) {
    stop();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        generation_ = 0;
    }
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    if (backgroundThreads != 0 &&
        failNextStart_.exchange(false, std::memory_order_acq_rel))
        return;
#endif
    try {
        for (uint32_t i = 0; i < backgroundThreads; ++i)
            threads_.emplace_back([this] { workerLoop(); });
    } catch (...) {
        stop();
    }
}

uint32_t TileExecutor::workerCount() const {
    return 1u + static_cast<uint32_t>(threads_.size());
}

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
    runClaimedTasks();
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
}

void TileExecutor::runClaimedTasks() {
    const uint32_t count = count_;
    while (true) {
        const uint32_t index = next_.fetch_add(1, std::memory_order_relaxed);
        if (index >= count) break;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
        activeTasks_.fetch_add(1, std::memory_order_acq_rel);
#endif
        task_(index);
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
        activeTasks_.fetch_sub(1, std::memory_order_acq_rel);
#endif
    }
}

void TileExecutor::workerLoop() {
    std::unique_lock<std::mutex> lock(mutex_);
    uint64_t observedGeneration = 0;
    while (true) {
        startCv_.wait(lock, [this, observedGeneration] {
            return stopping_ || generation_ != observedGeneration;
        });
        if (stopping_) return;
        observedGeneration = generation_;
        lock.unlock();
        runClaimedTasks();
        lock.lock();
        if (--remaining_ == 0) doneCv_.notify_one();
    }
}

}  // namespace tiles
}  // namespace enhanced
}  // namespace voodka
