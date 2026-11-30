#ifndef VOODKA_ENHANCED_SHADOW_MAP_H
#define VOODKA_ENHANCED_SHADOW_MAP_H

#include "enhanced_lighting_contract.h"

#include <cstddef>
#include <cstdint>

namespace voodka::enhanced::shadows {

struct View {
    uint32_t projection_type = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    bool valid = false;
    double position[3]{};
    double right[3]{};
    double up[3]{};
    double forward[3]{};
    double minimum_x = 0.0;
    double maximum_x = 0.0;
    double minimum_y = 0.0;
    double maximum_y = 0.0;
    double near_depth = 0.0;
    double far_depth = 0.0;
    double tangent_half_vertical_fov = 0.0;
    double aspect = 1.0;
    double texel_width_scale = 0.0;
    double texel_height_scale = 0.0;
};

struct BuildStats {
    uint64_t source_triangles = 0;
    uint64_t clipped_triangles = 0;
    uint64_t rasterized_triangles = 0;
    uint64_t depth_writes = 0;
};

bool buildMap(const void* triangle_data, size_t triangle_stride,
              size_t triangle_count,
              const VoodkaEnhancedLightingLightV1& light,
              const VoodkaEnhancedShadowSettingsV1& settings,
              float* depth, size_t depth_count, View& view,
              BuildStats& stats) noexcept;
bool sampleVisible(const View& view, const float* depth,
                   size_t depth_count, const double world_position[3],
                   const double receiver_normal[3],
                   double constant_bias_m, double slope_bias_scale,
                   double maximum_bias_m, bool& visible) noexcept;

}  // namespace voodka::enhanced::shadows

#endif
