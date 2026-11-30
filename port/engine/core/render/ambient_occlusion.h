#ifndef VOODKA_AMBIENT_OCCLUSION_H
#define VOODKA_AMBIENT_OCCLUSION_H

#include <cstddef>
#include <cstdint>

namespace voodka::render::lighting {

struct GtaoSurfacePoint {
    float position_relative_to_camera[3];
    float normal_world[3];
    float view_depth_m;
    uint32_t valid;
};

struct GtaoSettings {
    double radius_m;
    double intensity;
    double bias_m;
    double depth_sigma_m;
    double normal_power;
    double focal_x;
    double focal_y;
    uint32_t sample_count;
};

struct GtaoStats {
    uint64_t surface_samples;
    uint64_t horizon_samples;
    uint64_t accepted_horizon_samples;
};

/* Computes deterministic half-resolution horizon obscurance from a completed
 * opaque visibility buffer. Input/output rows are tightly packed. */
bool computeHalfResolutionGtao(
    const GtaoSurfacePoint* surfaces, uint32_t half_width,
    uint32_t half_height, uint32_t full_width, uint32_t full_height,
    const GtaoSettings& settings, uint8_t* output_factors,
    GtaoStats* stats = nullptr) noexcept;

/* Computes a disjoint row-major output interval. This is the parallel entry
 * point: callers give each worker a non-overlapping [first, end) range and
 * combine the optional local counters after the dispatch barrier. */
bool computeHalfResolutionGtaoRange(
    const GtaoSurfacePoint* surfaces, uint32_t half_width,
    uint32_t half_height, uint32_t full_width, uint32_t full_height,
    const GtaoSettings& settings, uint8_t* output_factors,
    size_t first, size_t end, GtaoStats* stats = nullptr) noexcept;

/* Depth/normal-aware bilinear reconstruction. The half-resolution input point
 * and AO planes have identical tightly-packed dimensions. */
bool upsampleGtaoAtPixel(
    const GtaoSurfacePoint& full_resolution_surface,
    const GtaoSurfacePoint* half_resolution_surfaces,
    const uint8_t* half_resolution_factors, uint32_t half_width,
    uint32_t half_height, uint32_t full_x, uint32_t full_y,
    const GtaoSettings& settings, double& output_factor) noexcept;

}  // namespace voodka::render::lighting

#endif
