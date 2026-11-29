#ifndef VOODKA_ENHANCED_GENERATED_MIP_CACHE_H
#define VOODKA_ENHANCED_GENERATED_MIP_CACHE_H

#include "enhanced_renderer.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <list>
#include <utility>
#include <vector>

namespace voodka {
namespace enhanced {

struct GeneratedMipCacheKey {
    uint64_t byteLength = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t rowStride = 0;
    uint32_t format = 0;
    uint64_t textureIdentity = 0;
    uint64_t producerPaletteEpoch = 0;
    uint64_t rendererPaletteEpoch = 0;
    int32_t indexOffset = 0;
    uint32_t transformFlags = 0;
    uint32_t wrapU = 0;
    uint32_t wrapV = 0;
    uint32_t colorSpace = 0;

    bool operator==(const GeneratedMipCacheKey &other) const noexcept {
        return byteLength == other.byteLength && width == other.width && height == other.height &&
               rowStride == other.rowStride && format == other.format &&
               textureIdentity == other.textureIdentity &&
               producerPaletteEpoch == other.producerPaletteEpoch &&
               rendererPaletteEpoch == other.rendererPaletteEpoch &&
               indexOffset == other.indexOffset && transformFlags == other.transformFlags &&
               wrapU == other.wrapU && wrapV == other.wrapV && colorSpace == other.colorSpace;
    }
};

struct GeneratedMipExtent {
    uint32_t width = 0;
    uint32_t height = 0;
};

struct GeneratedMipLevel {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint8_t> rgb8;
    std::vector<uint16_t> linearQ16;
};

struct GeneratedMipChain {
    GeneratedMipCacheKey key{};
    std::vector<GeneratedMipLevel> levels;
    size_t payloadBytes = 0;
    uint64_t lastUsed = 0;
    bool pinnedThisFrame = false;
};

// Owns generated mip chains and their bounded LRU lifecycle. Reservation and
// insertion accept a renderer storage-budget predicate so cache eviction uses
// the same whole-frame cap without coupling this component to renderer buffers.
class GeneratedMipCache {
public:
    static constexpr size_t kPayloadBudgetBytes = 8u * 1024u * 1024u;

    void beginFrame() noexcept;
    const GeneratedMipChain *find(const GeneratedMipCacheKey &key) noexcept {
        for (GeneratedMipChain &chain : chains_) {
            if (!(chain.key == key))
                continue;
            chain.lastUsed = nextUseStamp();
            chain.pinnedThisFrame = true;
            ++hits_;
            return &chain;
        }
        return nullptr;
    }

    size_t payloadBytes() const noexcept { return payloadBytes_; }
    size_t storageBytes() const noexcept { return storageBytes_; }
    size_t size() const noexcept { return chains_.size(); }

    template <typename CanFitFrameStorage>
    bool reserveSpace(size_t payloadBytes, size_t projectedAllocationBytes,
                      CanFitFrameStorage &&canFitFrameStorage) {
        if (payloadBytes > kPayloadBudgetBytes)
            return false;
        while (payloadBytes_ > kPayloadBudgetBytes - payloadBytes ||
               chains_.size() >= kMaximumEntries || !canFitFrameStorage(projectedAllocationBytes)) {
            auto oldest = chains_.end();
            for (auto it = chains_.begin(); it != chains_.end(); ++it) {
                if (it->pinnedThisFrame)
                    continue;
                if (oldest == chains_.end() || it->lastUsed < oldest->lastUsed)
                    oldest = it;
            }
            if (oldest == chains_.end())
                return false;

            size_t allocationBytes = 0;
            if (!chainStorageBytes(*oldest, allocationBytes) || allocationBytes > storageBytes_ ||
                oldest->payloadBytes > payloadBytes_)
                return false;
            storageBytes_ -= allocationBytes;
            payloadBytes_ -= oldest->payloadBytes;
            chains_.erase(oldest);
        }
        return true;
    }

    template <typename CanFitFrameStorage>
    const GeneratedMipChain *insert(GeneratedMipChain &&candidate,
                                    CanFitFrameStorage &&canFitFrameStorage) {
        candidate.lastUsed = nextUseStamp();
        candidate.pinnedThisFrame = true;

        size_t allocationBytes = 0;
        if (!chainStorageBytes(candidate, allocationBytes) ||
            allocationBytes > std::numeric_limits<size_t>::max() - storageBytes_ ||
            candidate.payloadBytes > std::numeric_limits<size_t>::max() - payloadBytes_)
            return nullptr;

        chains_.push_front(std::move(candidate));
        if (!canFitFrameStorage(allocationBytes)) {
            chains_.pop_front();
            return nullptr;
        }
        storageBytes_ += allocationBytes;
        payloadBytes_ += chains_.front().payloadBytes;
        ++builds_;
        return &chains_.front();
    }

#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    void getStats(VoodkaEnhancedMipCacheStats *stats) const noexcept;
#endif

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    uint32_t testGetLevel(uint64_t textureIdentity, uint32_t levelIndex, uint32_t *width,
                          uint32_t *height, uint32_t *componentBytes, const void **data,
                          uint64_t *byteLength) const noexcept;
#endif

private:
    static constexpr size_t kMaximumEntries = 128;
    static bool chainStorageBytes(const GeneratedMipChain &chain, size_t &bytes) noexcept;
    uint64_t nextUseStamp() noexcept {
        if (useStamp_ == std::numeric_limits<uint64_t>::max()) {
            for (GeneratedMipChain &chain : chains_)
                chain.lastUsed = 0;
            useStamp_ = 0;
        }
        return ++useStamp_;
    }

    std::list<GeneratedMipChain> chains_;
    size_t payloadBytes_ = 0;
    size_t storageBytes_ = 0;
    uint64_t useStamp_ = 0;
    uint64_t builds_ = 0;
    uint64_t hits_ = 0;
};

} // namespace enhanced
} // namespace voodka

#endif
