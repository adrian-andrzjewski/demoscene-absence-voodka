#ifndef VOODKA_SURFACE_MAPPING_MATH_H
#define VOODKA_SURFACE_MAPPING_MATH_H

#include "lighting_math.h"

#include <cstdint>

namespace voodka::render::lighting {

constexpr double kMaximumSurfaceMapUv = 1048576.0;
constexpr double kMaximumSurfaceMapStrength = 16.0;
constexpr uint32_t kMaximumSurfaceMapDimension = 16384;

enum class DataTextureFormat : uint32_t { R8 = 1, RGB8 = 3 };
enum class DataTextureWrap : uint32_t { Repeat = 0, Clamp = 1 };
enum class DataTextureFilter : uint32_t { Nearest = 0, Bilinear = 1 };

struct LinearDataTextureView {
    const uint8_t* pixels = nullptr;
    uint64_t byte_length = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t row_stride_bytes = 0;
    DataTextureFormat format = DataTextureFormat::R8;
    DataTextureWrap wrap_u = DataTextureWrap::Repeat;
    DataTextureWrap wrap_v = DataTextureWrap::Repeat;
    DataTextureFilter filter = DataTextureFilter::Bilinear;
};

struct SurfaceMapBinding {
    LinearDataTextureView normal_map;
    LinearDataTextureView height_map;
    double normal_strength = 0.0;
    double height_strength = 0.0;
};

struct OcclusionMapBinding {
    LinearDataTextureView texture;
    double strength = 0.0;
};

/* Applies linear RGB8 normal and/or R8 height maps in a validated binding.
 * A missing or degenerate tangent frame returns the geometric normal. */
MathResult evaluateMappedSurfaceNormal(
    const SurfaceMapBinding* maps, double u, double v,
    Vec3d geometricNormal, Vec3d tangentWorld, double handedness,
    Vec3d& shadingNormal) noexcept;

MathResult evaluateOcclusionMap(const OcclusionMapBinding* map, double u,
                                double v, double& output) noexcept;

}  // namespace voodka::render::lighting

#endif
