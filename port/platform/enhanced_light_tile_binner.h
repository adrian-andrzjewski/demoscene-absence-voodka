#ifndef VOODKA_ENHANCED_LIGHT_TILE_BINNER_H
#define VOODKA_ENHANCED_LIGHT_TILE_BINNER_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace voodka::enhanced::lights {

struct WorldAabb {
    double minimum[3]{};
    double maximum[3]{};
};

struct InfluenceSphere {
    double center[3]{};
    double radius = 0.0;
};

struct TileReceiverBounds {
    WorldAabb world{};
    bool valid = false;
};

enum class PrimitiveBoundsResult : uint32_t {
    NoLightingAttributes,
    Valid,
    Invalid,
};

enum class ListBuildResult : uint32_t {
    Ready,
    InvalidInput,
    WorkBudgetExceeded,
    ReferenceBudgetExceeded,
};

inline bool isValid(const WorldAabb& bounds) noexcept {
    for (size_t axis = 0; axis < 3; ++axis) {
        if (!std::isfinite(bounds.minimum[axis]) ||
            !std::isfinite(bounds.maximum[axis]) ||
            bounds.minimum[axis] > bounds.maximum[axis])
            return false;
    }
    return true;
}

inline bool isValid(const InfluenceSphere& sphere) noexcept {
    if (!std::isfinite(sphere.radius) || !(sphere.radius > 0.0))
        return false;
    for (double component : sphere.center)
        if (!std::isfinite(component)) return false;
    return true;
}

/* A point/spot influence sphere enclosing the light's finite smooth range is
 * conservative for every receiver point inside that range. Expand bounds by
 * one representable step so a receiver on a computed triangle bound cannot be
 * lost to a rounding tie. */
inline bool intersects(const WorldAabb& bounds,
                       const InfluenceSphere& sphere) noexcept {
    if (!isValid(bounds) || !isValid(sphere)) return false;
    double distanceSquared = 0.0;
    for (size_t axis = 0; axis < 3; ++axis) {
        const double minimum = std::nextafter(
            bounds.minimum[axis], -std::numeric_limits<double>::infinity());
        const double maximum = std::nextafter(
            bounds.maximum[axis], std::numeric_limits<double>::infinity());
        const double delta = sphere.center[axis] < minimum
            ? minimum - sphere.center[axis]
            : sphere.center[axis] > maximum
                ? sphere.center[axis] - maximum : 0.0;
        distanceSquared += delta * delta;
    }
    const double radius = std::nextafter(
        sphere.radius, std::numeric_limits<double>::infinity());
    return distanceSquared <= radius * radius;
}

/* Count against a conservative world-space union of the lighting receivers
 * that actually overlap each screen tile. This avoids revisiting every
 * triangle for every light, while retaining false positives for depth-
 * separated geometry in the same tile. */
template<class IsGlobalAt, class SphereAt>
ListBuildResult countTileBounds(
    const TileReceiverBounds* tileBounds, size_t tileCount,
    size_t lightCount, uint64_t maximumIntersectionTests,
    uint64_t maximumReferences, IsGlobalAt isGlobalAt, SphereAt sphereAt,
    uint32_t* lightCounts, size_t lightCountCapacity,
    uint64_t& referenceCount, uint64_t& intersectionTests) noexcept {
    referenceCount = 0;
    intersectionTests = 0;
    if (!tileBounds || !lightCounts || lightCountCapacity < tileCount ||
        tileCount > std::numeric_limits<uint32_t>::max() ||
        lightCount > std::numeric_limits<uint32_t>::max())
        return ListBuildResult::InvalidInput;
    std::fill_n(lightCounts, tileCount, 0u);
    for (size_t tile = 0; tile < tileCount; ++tile) {
        if (!tileBounds[tile].valid) continue;
        if (!isValid(tileBounds[tile].world))
            return ListBuildResult::InvalidInput;
        for (size_t light = 0; light < lightCount; ++light) {
            bool candidate = isGlobalAt(light);
            if (!candidate) {
                const InfluenceSphere sphere = sphereAt(light);
                if (!isValid(sphere)) return ListBuildResult::InvalidInput;
                if (intersectionTests >= maximumIntersectionTests)
                    return ListBuildResult::WorkBudgetExceeded;
                ++intersectionTests;
                candidate = intersects(tileBounds[tile].world, sphere);
            }
            if (!candidate) continue;
            if (referenceCount >= maximumReferences ||
                lightCounts[tile] == std::numeric_limits<uint32_t>::max())
                return ListBuildResult::ReferenceBudgetExceeded;
            ++referenceCount;
            ++lightCounts[tile];
        }
    }
    return ListBuildResult::Ready;
}

template<class IsGlobalAt, class SphereAt>
bool scatterTileBounds(
    const TileReceiverBounds* tileBounds, size_t tileCount,
    size_t lightCount, const uint32_t* lightOffsets,
    size_t lightOffsetCount, uint32_t* lightReferences,
    size_t lightReferenceCapacity, IsGlobalAt isGlobalAt,
    SphereAt sphereAt) noexcept {
    if (!tileBounds || !lightOffsets || lightOffsetCount < tileCount + 1 ||
        (lightOffsets[tileCount] != 0 && !lightReferences) ||
        lightOffsets[tileCount] > lightReferenceCapacity ||
        lightOffsets[0] != 0)
        return false;
    for (size_t tile = 0; tile < tileCount; ++tile) {
        const uint32_t begin = lightOffsets[tile];
        const uint32_t end = lightOffsets[tile + 1];
        if (begin > end || end > lightReferenceCapacity ||
            (tileBounds[tile].valid &&
             !isValid(tileBounds[tile].world)))
            return false;
        uint32_t cursor = begin;
        if (tileBounds[tile].valid) {
            for (size_t light = 0; light < lightCount; ++light) {
                bool candidate = isGlobalAt(light);
                if (!candidate) {
                    const InfluenceSphere sphere = sphereAt(light);
                    if (!isValid(sphere)) return false;
                    candidate = intersects(tileBounds[tile].world, sphere);
                }
                if (!candidate) continue;
                if (cursor >= end) return false;
                lightReferences[cursor++] = static_cast<uint32_t>(light);
            }
        }
        if (cursor != end) return false;
    }
    return true;
}

/* Count one light at most once per tile. A local light is included when its
 * influence sphere intersects any lighting-capable primitive AABB referenced
 * by the tile. This can retain false positives, but cannot reject a receiver
 * point inside the finite light range. Global lights use the same lists and
 * are appended in stable frame-array order. */
template<class BoundsAt, class IsGlobalAt, class SphereAt>
ListBuildResult countReferences(
    size_t tileCount, const uint32_t* primitiveOffsets,
    size_t primitiveOffsetCount, const uint32_t* primitiveReferences,
    size_t primitiveReferenceCount, size_t lightCount,
    uint64_t maximumIntersectionTests, uint64_t maximumReferences,
    BoundsAt boundsAt, IsGlobalAt isGlobalAt, SphereAt sphereAt,
    uint32_t* lightCounts, size_t lightCountCapacity,
    uint64_t& referenceCount, uint64_t& intersectionTests) noexcept {
    referenceCount = 0;
    intersectionTests = 0;
    if (!primitiveOffsets || !lightCounts ||
        primitiveOffsetCount < tileCount + 1 ||
        lightCountCapacity < tileCount ||
        (primitiveReferenceCount != 0 && !primitiveReferences) ||
        tileCount > std::numeric_limits<uint32_t>::max() ||
        lightCount > std::numeric_limits<uint32_t>::max() ||
        primitiveOffsets[0] != 0 ||
        primitiveOffsets[tileCount] != primitiveReferenceCount)
        return ListBuildResult::InvalidInput;
    std::fill_n(lightCounts, tileCount, 0u);

    for (size_t tile = 0; tile < tileCount; ++tile) {
        const uint32_t begin = primitiveOffsets[tile];
        const uint32_t end = primitiveOffsets[tile + 1];
        if (begin > end || end > primitiveReferenceCount)
            return ListBuildResult::InvalidInput;
        bool hasLightingPrimitive = false;
        for (uint32_t reference = begin; reference < end; ++reference) {
            WorldAabb bounds{};
            const PrimitiveBoundsResult result =
                boundsAt(primitiveReferences[reference], bounds);
            if (result == PrimitiveBoundsResult::Invalid ||
                (result == PrimitiveBoundsResult::Valid && !isValid(bounds)))
                return ListBuildResult::InvalidInput;
            hasLightingPrimitive |= result == PrimitiveBoundsResult::Valid;
        }
        if (!hasLightingPrimitive) continue;

        for (size_t light = 0; light < lightCount; ++light) {
            bool candidate = isGlobalAt(light);
            if (!candidate) {
                const InfluenceSphere sphere = sphereAt(light);
                if (!isValid(sphere)) return ListBuildResult::InvalidInput;
                for (uint32_t reference = begin; reference < end;
                     ++reference) {
                    WorldAabb bounds{};
                    const PrimitiveBoundsResult result =
                        boundsAt(primitiveReferences[reference], bounds);
                    if (result == PrimitiveBoundsResult::Invalid)
                        return ListBuildResult::InvalidInput;
                    if (result != PrimitiveBoundsResult::Valid) continue;
                    if (intersectionTests >= maximumIntersectionTests)
                        return ListBuildResult::WorkBudgetExceeded;
                    ++intersectionTests;
                    if (intersects(bounds, sphere)) {
                        candidate = true;
                        break;
                    }
                }
            }
            if (!candidate) continue;
            if (referenceCount >= maximumReferences ||
                lightCounts[tile] == std::numeric_limits<uint32_t>::max())
                return ListBuildResult::ReferenceBudgetExceeded;
            ++referenceCount;
            ++lightCounts[tile];
        }
    }
    return ListBuildResult::Ready;
}

inline bool buildOffsets(const uint32_t* lightCounts, size_t tileCount,
                         uint32_t* offsets, size_t offsetCapacity,
                         uint64_t expectedReferenceCount) noexcept {
    if (!lightCounts || !offsets || offsetCapacity < tileCount + 1 ||
        expectedReferenceCount > std::numeric_limits<uint32_t>::max())
        return false;
    uint64_t total = 0;
    offsets[0] = 0;
    for (size_t tile = 0; tile < tileCount; ++tile) {
        total += lightCounts[tile];
        if (total > std::numeric_limits<uint32_t>::max()) return false;
        offsets[tile + 1] = static_cast<uint32_t>(total);
    }
    return total == expectedReferenceCount;
}

template<class BoundsAt, class IsGlobalAt, class SphereAt>
bool scatterReferences(
    size_t tileCount, const uint32_t* primitiveOffsets,
    size_t primitiveOffsetCount, const uint32_t* primitiveReferences,
    size_t primitiveReferenceCount, size_t lightCount,
    const uint32_t* lightOffsets, size_t lightOffsetCount,
    uint32_t* lightReferences, size_t lightReferenceCapacity,
    BoundsAt boundsAt, IsGlobalAt isGlobalAt, SphereAt sphereAt) noexcept {
    if (!primitiveOffsets || !lightOffsets ||
        primitiveOffsetCount < tileCount + 1 ||
        lightOffsetCount < tileCount + 1 ||
        (primitiveReferenceCount != 0 && !primitiveReferences) ||
        (lightOffsets[tileCount] != 0 && !lightReferences) ||
        lightOffsets[tileCount] > lightReferenceCapacity ||
        primitiveOffsets[0] != 0 ||
        primitiveOffsets[tileCount] != primitiveReferenceCount ||
        lightOffsets[0] != 0)
        return false;

    for (size_t tile = 0; tile < tileCount; ++tile) {
        const uint32_t primitiveBegin = primitiveOffsets[tile];
        const uint32_t primitiveEnd = primitiveOffsets[tile + 1];
        const uint32_t lightBegin = lightOffsets[tile];
        const uint32_t lightEnd = lightOffsets[tile + 1];
        if (primitiveBegin > primitiveEnd ||
            primitiveEnd > primitiveReferenceCount ||
            lightBegin > lightEnd || lightEnd > lightReferenceCapacity)
            return false;
        bool hasLightingPrimitive = false;
        for (uint32_t reference = primitiveBegin;
             reference < primitiveEnd; ++reference) {
            WorldAabb bounds{};
            const PrimitiveBoundsResult result =
                boundsAt(primitiveReferences[reference], bounds);
            if (result == PrimitiveBoundsResult::Invalid ||
                (result == PrimitiveBoundsResult::Valid && !isValid(bounds)))
                return false;
            hasLightingPrimitive |= result == PrimitiveBoundsResult::Valid;
        }

        uint32_t cursor = lightBegin;
        if (hasLightingPrimitive) {
            for (size_t light = 0; light < lightCount; ++light) {
                bool candidate = isGlobalAt(light);
                if (!candidate) {
                    const InfluenceSphere sphere = sphereAt(light);
                    if (!isValid(sphere)) return false;
                    for (uint32_t reference = primitiveBegin;
                         reference < primitiveEnd; ++reference) {
                        WorldAabb bounds{};
                        const PrimitiveBoundsResult result =
                            boundsAt(primitiveReferences[reference], bounds);
                        if (result == PrimitiveBoundsResult::Invalid)
                            return false;
                        if (result == PrimitiveBoundsResult::Valid &&
                            intersects(bounds, sphere)) {
                            candidate = true;
                            break;
                        }
                    }
                }
                if (!candidate) continue;
                if (cursor >= lightEnd) return false;
                lightReferences[cursor++] = static_cast<uint32_t>(light);
            }
        }
        if (cursor != lightEnd) return false;
    }
    return true;
}

}  // namespace voodka::enhanced::lights

#endif
