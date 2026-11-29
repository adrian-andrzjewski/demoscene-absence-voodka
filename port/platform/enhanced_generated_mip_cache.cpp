#include "enhanced_generated_mip_cache.h"
#include "enhanced_frame_budget.h"

namespace voodka {
namespace enhanced {

void GeneratedMipCache::beginFrame() noexcept {
    for (GeneratedMipChain &chain : chains_)
        chain.pinnedThisFrame = false;
}

bool GeneratedMipCache::chainStorageBytes(const GeneratedMipChain &chain, size_t &bytes) noexcept {
    bytes = sizeof(GeneratedMipChain);
    if (!budget::addStorageBytes(bytes, chain.levels.capacity(), sizeof(GeneratedMipLevel)))
        return false;
    for (const GeneratedMipLevel &level : chain.levels)
        if (!budget::addStorageBytes(bytes, level.rgb8.capacity(), sizeof(uint8_t)) ||
            !budget::addStorageBytes(bytes, level.linearQ16.capacity(), sizeof(uint16_t)))
            return false;
    return true;
}

#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
void GeneratedMipCache::getStats(VoodkaEnhancedMipCacheStats *stats) const noexcept {
    if (!stats)
        return;
    stats->entries = chains_.size();
    stats->bytes = payloadBytes_;
    stats->builds = builds_;
    stats->hits = hits_;
}
#endif

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
uint32_t GeneratedMipCache::testGetLevel(uint64_t textureIdentity, uint32_t levelIndex,
                                         uint32_t *width, uint32_t *height,
                                         uint32_t *componentBytes, const void **data,
                                         uint64_t *byteLength) const noexcept {
    if (!width || !height || !componentBytes || !data || !byteLength)
        return 0;
    for (const GeneratedMipChain &chain : chains_) {
        if (chain.key.textureIdentity != textureIdentity || levelIndex >= chain.levels.size())
            continue;
        const GeneratedMipLevel &mip = chain.levels[levelIndex];
        *width = mip.width;
        *height = mip.height;
        if (!mip.rgb8.empty()) {
            *componentBytes = 1;
            *data = mip.rgb8.data();
            *byteLength = mip.rgb8.size();
        } else {
            *componentBytes = 2;
            *data = mip.linearQ16.data();
            *byteLength = mip.linearQ16.size() * sizeof(uint16_t);
        }
        return 1;
    }
    return 0;
}
#endif

} // namespace enhanced
} // namespace voodka
