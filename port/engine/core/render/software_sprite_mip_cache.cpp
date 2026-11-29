#include "software_sprite_mip_cache.h"

#include <algorithm>
#include <list>
#include <mutex>

namespace voodka::render::detail {
namespace {

constexpr size_t kSpriteMipCacheBudgetBytes = 8u * 1024u * 1024u;

struct SpriteMipKey {
    const uint8_t* pixels = nullptr;
    const uint8_t* palette = nullptr;
    uint64_t byteLength = 0;
    uint64_t contentIdentity = 0;
    uint64_t paletteByteLength = 0;
    uint64_t paletteIdentity = 0;
    uint64_t paletteEpoch = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t rowStride = 0;
    uint32_t pixelFormat = 0;
    uint32_t alphaMode = 0;
    uint32_t colorEncoding = 0;
    uint32_t keyIndex = 0;
    uint32_t paletteFormat = 0;
    uint32_t sourceX = 0;
    uint32_t sourceY = 0;
    uint32_t sourceWidth = 0;
    uint32_t sourceHeight = 0;
    uint32_t indexOperation = 0;
    int32_t indexOffset = 0;

    bool operator==(const SpriteMipKey& other) const noexcept {
        return pixels == other.pixels && palette == other.palette &&
               byteLength == other.byteLength &&
               contentIdentity == other.contentIdentity &&
               paletteByteLength == other.paletteByteLength &&
               paletteIdentity == other.paletteIdentity &&
               paletteEpoch == other.paletteEpoch && width == other.width &&
               height == other.height && rowStride == other.rowStride &&
               pixelFormat == other.pixelFormat && alphaMode == other.alphaMode &&
               colorEncoding == other.colorEncoding &&
               keyIndex == other.keyIndex && paletteFormat == other.paletteFormat &&
               sourceX == other.sourceX && sourceY == other.sourceY &&
               sourceWidth == other.sourceWidth &&
               sourceHeight == other.sourceHeight &&
               indexOperation == other.indexOperation &&
               indexOffset == other.indexOffset;
    }
};

struct SpriteMipCacheEntry {
    SpriteMipKey key{};
    std::shared_ptr<const SpriteMipChain> chain;
};

struct SpriteMipCache {
    std::mutex mutex;
    std::list<SpriteMipCacheEntry> entries;
    size_t payloadBytes = 0;
};

SpriteMipCache& spriteMipCache() {
    static SpriteMipCache cache;
    return cache;
}

SpriteMipKey makeSpriteMipKey(const VoodkaSpriteAssetViewV1& asset,
                              const VoodkaSpriteCommandV1& command) noexcept {
    return {asset.pixels, asset.palette, asset.byte_length,
            asset.content_identity, asset.palette_byte_length,
            asset.palette_identity, asset.palette_epoch, asset.width,
            asset.height, asset.row_stride_bytes, asset.pixel_format,
            asset.alpha_mode, asset.color_encoding, asset.key_index,
            asset.palette_format, command.source_x, command.source_y,
            command.source_width, command.source_height,
            command.index_operation, command.index_offset};
}

std::list<SpriteMipCacheEntry>::iterator findEntry(
    SpriteMipCache& cache, const SpriteMipKey& key) noexcept {
    return std::find_if(cache.entries.begin(), cache.entries.end(),
                        [&](const SpriteMipCacheEntry& entry) {
                            return entry.key == key;
                        });
}

} // namespace

std::shared_ptr<const SpriteMipChain> getOrBuildSpriteMipChain(
    const VoodkaSpriteAssetViewV1& asset,
    const VoodkaSpriteCommandV1& command,
    SpriteMipBuilder builder) noexcept {
    if (!builder || asset.content_identity == 0 ||
        (asset.pixel_format == VOODKA_SPRITE_PIXEL_INDEX8 &&
         (asset.palette_identity == 0 || asset.palette_epoch == 0)))
        return {};

    const SpriteMipKey key = makeSpriteMipKey(asset, command);
    SpriteMipCache& cache = spriteMipCache();
    try {
        std::lock_guard<std::mutex> lock(cache.mutex);
        const auto found = findEntry(cache, key);
        if (found != cache.entries.end()) {
            cache.entries.splice(cache.entries.begin(), cache.entries, found);
            return cache.entries.front().chain;
        }
    } catch (...) {
        // A cache-lock failure must not prevent an uncached mip build.
    }

    std::shared_ptr<const SpriteMipChain> candidate = builder(asset, command);
    if (!candidate || candidate->byteSize > kSpriteMipCacheBudgetBytes)
        return candidate;

    try {
        std::lock_guard<std::mutex> lock(cache.mutex);
        const auto found = findEntry(cache, key);
        if (found != cache.entries.end()) {
            cache.entries.splice(cache.entries.begin(), cache.entries, found);
            return cache.entries.front().chain;
        }
        while (!cache.entries.empty() &&
               cache.payloadBytes >
                   kSpriteMipCacheBudgetBytes - candidate->byteSize) {
            cache.payloadBytes -= cache.entries.back().chain->byteSize;
            cache.entries.pop_back();
        }
        cache.entries.push_front({key, candidate});
        cache.payloadBytes += candidate->byteSize;
    } catch (...) {
        // Keep a successful build usable if LRU bookkeeping cannot allocate.
    }
    return candidate;
}

} // namespace voodka::render::detail
