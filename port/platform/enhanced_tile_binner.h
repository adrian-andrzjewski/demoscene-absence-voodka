#ifndef VOODKA_ENHANCED_TILE_BINNER_H
#define VOODKA_ENHANCED_TILE_BINNER_H

#include <cstddef>
#include <cstdint>
#include <limits>

namespace voodka::enhanced::tiles {

struct PrimitiveBounds {
    int32_t minX = 0;
    int32_t minY = 0;
    int32_t maxX = -1;
    int32_t maxY = -1;
};

/* Count each bounded primitive into every overlapped tile. Counts are written
 * to caller-owned, preflighted storage so the frame allocator remains the
 * authority for the renderer memory budget. */
template<class BoundsProvider>
bool countReferences(size_t primitiveCount, BoundsProvider boundsAt,
                     uint32_t width, uint32_t height, uint32_t tileSize,
                     uint32_t tilesX, uint32_t tilesY,
                     uint64_t maximumReferences, uint32_t* tileCounts,
                     size_t tileCountCapacity, uint64_t& referenceCount) {
    referenceCount = 0;
    if (tileSize == 0 || width == 0 || height == 0 || tilesX == 0 ||
        tilesY == 0 || !tileCounts || primitiveCount >
            std::numeric_limits<uint32_t>::max())
        return false;
    const uint64_t tileCount = static_cast<uint64_t>(tilesX) * tilesY;
    if (tileCount > tileCountCapacity ||
        tileCount > std::numeric_limits<uint32_t>::max())
        return false;

    for (size_t primitiveIndex = 0; primitiveIndex < primitiveCount;
         ++primitiveIndex) {
        const PrimitiveBounds bounds = boundsAt(primitiveIndex);
        if (bounds.minX < 0 || bounds.minY < 0 ||
            bounds.minX > bounds.maxX || bounds.minY > bounds.maxY ||
            static_cast<uint32_t>(bounds.maxX) >= width ||
            static_cast<uint32_t>(bounds.maxY) >= height)
            return false;
        const uint32_t tx0 = static_cast<uint32_t>(bounds.minX) / tileSize;
        const uint32_t tx1 = static_cast<uint32_t>(bounds.maxX) / tileSize;
        const uint32_t ty0 = static_cast<uint32_t>(bounds.minY) / tileSize;
        const uint32_t ty1 = static_cast<uint32_t>(bounds.maxY) / tileSize;
        if (tx1 >= tilesX || ty1 >= tilesY) return false;
        for (uint32_t ty = ty0; ty <= ty1; ++ty) {
            for (uint32_t tx = tx0; tx <= tx1; ++tx) {
                const uint32_t tile = ty * tilesX + tx;
                if (referenceCount >= maximumReferences ||
                    tileCounts[tile] == std::numeric_limits<uint32_t>::max())
                    return false;
                ++referenceCount;
                ++tileCounts[tile];
            }
        }
    }
    return true;
}

/* Exclusive prefix sum; offsets has tileCount+1 entries. The expected total
 * is checked so malformed counts cannot wrap the 32-bit scatter indices. */
inline bool buildOffsets(const uint32_t* tileCounts, size_t tileCount,
                         uint32_t* offsets, size_t offsetCapacity,
                         uint64_t expectedReferenceCount) {
    if (!tileCounts || !offsets || offsetCapacity < tileCount + 1 ||
        expectedReferenceCount > std::numeric_limits<uint32_t>::max())
        return false;
    uint64_t total = 0;
    offsets[0] = 0;
    for (size_t tile = 0; tile < tileCount; ++tile) {
        total += tileCounts[tile];
        if (total > std::numeric_limits<uint32_t>::max()) return false;
        offsets[tile + 1] = static_cast<uint32_t>(total);
    }
    return total == expectedReferenceCount;
}

/* Scatter in ascending primitive submission order. Each tile therefore
 * retains deterministic painter order without a per-tile sort. */
template<class BoundsProvider>
bool scatterReferences(size_t primitiveCount, BoundsProvider boundsAt,
                       uint32_t width, uint32_t height, uint32_t tileSize,
                       uint32_t tilesX, uint32_t tilesY,
                       const uint32_t* offsets, size_t offsetCount,
                       uint32_t* cursor, size_t cursorCount,
                       uint32_t* references, size_t referenceCapacity) {
    const uint64_t tileCount = static_cast<uint64_t>(tilesX) * tilesY;
    if (tileSize == 0 || width == 0 || height == 0 || tilesX == 0 ||
        tilesY == 0 || !offsets || !cursor ||
        offsetCount < tileCount + 1 || cursorCount < tileCount + 1 ||
        tileCount > std::numeric_limits<uint32_t>::max() ||
        primitiveCount > std::numeric_limits<uint32_t>::max() ||
        offsets[tileCount] > referenceCapacity)
        return false;
    if (offsets[tileCount] != 0 && !references) return false;

    for (size_t primitiveIndex = 0; primitiveIndex < primitiveCount;
         ++primitiveIndex) {
        const PrimitiveBounds bounds = boundsAt(primitiveIndex);
        if (bounds.minX < 0 || bounds.minY < 0 ||
            bounds.minX > bounds.maxX || bounds.minY > bounds.maxY ||
            static_cast<uint32_t>(bounds.maxX) >= width ||
            static_cast<uint32_t>(bounds.maxY) >= height)
            return false;
        const uint32_t tx0 = static_cast<uint32_t>(bounds.minX) / tileSize;
        const uint32_t tx1 = static_cast<uint32_t>(bounds.maxX) / tileSize;
        const uint32_t ty0 = static_cast<uint32_t>(bounds.minY) / tileSize;
        const uint32_t ty1 = static_cast<uint32_t>(bounds.maxY) / tileSize;
        if (tx1 >= tilesX || ty1 >= tilesY) return false;
        for (uint32_t ty = ty0; ty <= ty1; ++ty) {
            for (uint32_t tx = tx0; tx <= tx1; ++tx) {
                const uint32_t tile = ty * tilesX + tx;
                if (cursor[tile] < offsets[tile] ||
                    cursor[tile] >= offsets[tile + 1])
                    return false;
                references[cursor[tile]++] =
                    static_cast<uint32_t>(primitiveIndex);
            }
        }
    }
    for (size_t tile = 0; tile < tileCount; ++tile)
        if (cursor[tile] != offsets[tile + 1]) return false;
    return true;
}

}  // namespace voodka::enhanced::tiles

#endif
