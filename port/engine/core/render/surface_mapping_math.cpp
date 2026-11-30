#include "surface_mapping_math.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace voodka::render::lighting {
namespace {

constexpr double kByteScale = 1.0 / 255.0;
constexpr double kHalfTexel = 0.5;
constexpr double kMinimumTangentLengthSquared = 1.0e-24;

struct Vec3 {
    double x;
    double y;
    double z;
};

Vec3 toVec(Vec3d value) noexcept { return {value.x, value.y, value.z}; }
Vec3 add(Vec3 a, Vec3 b) noexcept {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
Vec3 subtract(Vec3 a, Vec3 b) noexcept {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
Vec3 multiply(Vec3 a, double scalar) noexcept {
    return {a.x * scalar, a.y * scalar, a.z * scalar};
}
double dot(Vec3 a, Vec3 b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
Vec3 cross(Vec3 a, Vec3 b) noexcept {
    return {a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x};
}
bool finite(Vec3 value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y) &&
           std::isfinite(value.z);
}
bool normalize(Vec3& value) noexcept {
    const double lengthSquared = dot(value, value);
    if (!(lengthSquared > kMinimumTangentLengthSquared) ||
        !std::isfinite(lengthSquared))
        return false;
    value = multiply(value, 1.0 / std::sqrt(lengthSquared));
    return finite(value);
}

int64_t wrapIndex(int64_t coordinate, uint32_t extent,
                  DataTextureWrap wrapMode) noexcept {
    if (wrapMode == DataTextureWrap::Clamp)
        return std::clamp<int64_t>(coordinate, 0,
                                   static_cast<int64_t>(extent) - 1);
    const int64_t signedExtent = static_cast<int64_t>(extent);
    int64_t wrapped = coordinate % signedExtent;
    if (wrapped < 0) wrapped += signedExtent;
    return wrapped;
}

double texel(const LinearDataTextureView& texture,
             int64_t x, int64_t y, uint32_t channel) noexcept {
    const uint32_t bytesPerPixel = static_cast<uint32_t>(texture.format);
    const int64_t wrappedX = wrapIndex(x, texture.width, texture.wrap_u);
    const int64_t wrappedY = wrapIndex(y, texture.height, texture.wrap_v);
    const size_t index = static_cast<size_t>(wrappedY) *
        texture.row_stride_bytes + static_cast<size_t>(wrappedX) *
        bytesPerPixel + channel;
    return static_cast<double>(texture.pixels[index]) * kByteScale;
}

double sample(const LinearDataTextureView& texture,
              double u, double v, uint32_t channel) noexcept {
    const double x = u * texture.width - kHalfTexel;
    const double y = v * texture.height - kHalfTexel;
    if (texture.filter == DataTextureFilter::Nearest) {
        const int64_t nearestX = static_cast<int64_t>(std::floor(x + 0.5));
        const int64_t nearestY = static_cast<int64_t>(std::floor(y + 0.5));
        return texel(texture, nearestX, nearestY, channel);
    }
    const double floorX = std::floor(x);
    const double floorY = std::floor(y);
    const int64_t x0 = static_cast<int64_t>(floorX);
    const int64_t y0 = static_cast<int64_t>(floorY);
    const double fx = x - floorX;
    const double fy = y - floorY;
    const double top = texel(texture, x0, y0, channel) +
        (texel(texture, x0 + 1, y0, channel) -
         texel(texture, x0, y0, channel)) * fx;
    const double bottom = texel(texture, x0, y0 + 1, channel) +
        (texel(texture, x0 + 1, y0 + 1, channel) -
         texel(texture, x0, y0 + 1, channel)) * fx;
    return top + (bottom - top) * fy;
}

bool validTexture(const LinearDataTextureView& texture,
                  DataTextureFormat expectedFormat) noexcept {
    if (!texture.pixels || texture.width == 0 || texture.height == 0 ||
        texture.width > kMaximumSurfaceMapDimension ||
        texture.height > kMaximumSurfaceMapDimension ||
        texture.format != expectedFormat ||
        texture.wrap_u > DataTextureWrap::Clamp ||
        texture.wrap_v > DataTextureWrap::Clamp ||
        texture.filter > DataTextureFilter::Bilinear)
        return false;
    const uint64_t bytesPerPixel = static_cast<uint32_t>(texture.format);
    const uint64_t minimumStride =
        static_cast<uint64_t>(texture.width) * bytesPerPixel;
    if (texture.row_stride_bytes < minimumStride)
        return false;
    const uint64_t precedingRows =
        static_cast<uint64_t>(texture.row_stride_bytes) *
        (texture.height - 1u);
    const uint64_t requiredBytes = precedingRows + minimumStride;
    return requiredBytes <= texture.byte_length;
}

}  // namespace

MathResult evaluateMappedSurfaceNormal(
    const SurfaceMapBinding* maps, double u, double v,
    Vec3d geometricNormalInput, Vec3d tangentInput, double handedness,
    Vec3d& shadingNormal) noexcept {
    shadingNormal = geometricNormalInput;
    if (!std::isfinite(u) || !std::isfinite(v) ||
        !finite(toVec(geometricNormalInput)) ||
        !finite(toVec(tangentInput)) || !std::isfinite(handedness))
        return MathResult::NonFinite;
    if (std::abs(u) > kMaximumSurfaceMapUv ||
        std::abs(v) > kMaximumSurfaceMapUv)
        return MathResult::OutOfRange;
    if (!maps || (!maps->normal_map.pixels && !maps->height_map.pixels))
        return MathResult::Success;
    if ((maps->normal_map.pixels &&
         !validTexture(maps->normal_map, DataTextureFormat::RGB8)) ||
        (maps->height_map.pixels &&
         !validTexture(maps->height_map, DataTextureFormat::R8)) ||
        !std::isfinite(maps->normal_strength) ||
        !std::isfinite(maps->height_strength) ||
        maps->normal_strength < 0.0 || maps->height_strength < 0.0 ||
        maps->normal_strength > kMaximumSurfaceMapStrength ||
        maps->height_strength > kMaximumSurfaceMapStrength)
        return MathResult::OutOfRange;

    Vec3 geometricNormal = toVec(geometricNormalInput);
    if (!normalize(geometricNormal)) return MathResult::DegenerateDirection;
    Vec3 tangent = toVec(tangentInput);
    tangent = subtract(tangent, multiply(geometricNormal,
                                         dot(geometricNormal, tangent)));
    if (!normalize(tangent) || std::abs(handedness) < 0.5 ||
        std::abs(handedness) > 1.5)
        return MathResult::Success;
    Vec3 bitangent = multiply(cross(geometricNormal, tangent),
                              handedness < 0.0 ? -1.0 : 1.0);
    if (!normalize(bitangent)) return MathResult::Success;

    Vec3 tangentNormal{0.0, 0.0, 1.0};
    if (maps->normal_map.pixels) {
        tangentNormal = {
            (sample(maps->normal_map, u, v, 0) * 2.0 - 1.0) *
                maps->normal_strength,
            (sample(maps->normal_map, u, v, 1) * 2.0 - 1.0) *
                maps->normal_strength,
            sample(maps->normal_map, u, v, 2) * 2.0 - 1.0};
        if (!normalize(tangentNormal))
            tangentNormal = {0.0, 0.0, 1.0};
    }
    if (maps->height_map.pixels) {
        const double deltaU = 1.0 / maps->height_map.width;
        const double deltaV = 1.0 / maps->height_map.height;
        const double derivativeU =
            (sample(maps->height_map, u + deltaU, v, 0) -
             sample(maps->height_map, u - deltaU, v, 0)) /
            (2.0 * deltaU);
        const double derivativeV =
            (sample(maps->height_map, u, v + deltaV, 0) -
             sample(maps->height_map, u, v - deltaV, 0)) /
            (2.0 * deltaV);
        tangentNormal.x -= maps->height_strength * derivativeU;
        tangentNormal.y -= maps->height_strength * derivativeV;
        if (!normalize(tangentNormal))
            tangentNormal = {0.0, 0.0, 1.0};
    }

    Vec3 mapped = add(add(multiply(tangent, tangentNormal.x),
                          multiply(bitangent, tangentNormal.y)),
                      multiply(geometricNormal, tangentNormal.z));
    if (!normalize(mapped) || dot(mapped, geometricNormal) <= 0.0)
        mapped = geometricNormal;
    shadingNormal = {mapped.x, mapped.y, mapped.z};
    return MathResult::Success;
}

MathResult evaluateOcclusionMap(const OcclusionMapBinding* map, double u,
                                double v, double& output) noexcept {
    output = 1.0;
    if (!std::isfinite(u) || !std::isfinite(v))
        return MathResult::NonFinite;
    if (std::abs(u) > kMaximumSurfaceMapUv ||
        std::abs(v) > kMaximumSurfaceMapUv)
        return MathResult::OutOfRange;
    if (!map || !map->texture.pixels) return MathResult::Success;
    if (!validTexture(map->texture, DataTextureFormat::R8) ||
        !std::isfinite(map->strength) || map->strength < 0.0 ||
        map->strength > 1.0)
        return MathResult::OutOfRange;
    const double source = sample(map->texture, u, v, 0);
    output = 1.0 + (source - 1.0) * map->strength;
    return std::isfinite(output) && output >= 0.0 && output <= 1.0
        ? MathResult::Success : MathResult::OutOfRange;
}

}  // namespace voodka::render::lighting
