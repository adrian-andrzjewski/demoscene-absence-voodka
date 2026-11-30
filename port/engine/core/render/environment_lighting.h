#ifndef VOODKA_ENVIRONMENT_LIGHTING_H
#define VOODKA_ENVIRONMENT_LIGHTING_H

#include "lighting_math.h"

#include <cstddef>
#include <cstdint>

namespace voodka::render::lighting {

constexpr uint32_t kMaximumEnvironmentDimension = 16384;
constexpr uint32_t kMaximumEnvironmentMipCount = 15;
constexpr uint32_t kMinimumEnvironmentPrefilterSamples = 64;
constexpr uint32_t kMaximumEnvironmentPrefilterSamples = 65536;

struct Rgb32fEnvironmentView {
    const float* pixels = nullptr;
    uint64_t byte_length = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t row_stride_bytes = 0;
};

struct Rgb32fEnvironmentOutputView {
    float* pixels = nullptr;
    uint64_t byte_length = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t row_stride_bytes = 0;
};

struct EnvironmentSpecularMipOutput {
    Rgb32fEnvironmentOutputView image;
    double perceptual_roughness = 0.0;
};

struct EnvironmentMipSelection {
    size_t lower;
    size_t upper;
    double blend;
};

/* Input and output images are top-down equirectangular RGB32F in linear
 * radiance. The longitude convention is u=atan2(z,x)/(2*pi)+0.5 and latitude
 * is v=acos(y)/pi for the renderer's Y-up world coordinates. */
MathResult sampleEnvironmentLatLong(const Rgb32fEnvironmentView& image,
                                    Vec3d direction,
                                    Rgbd& output) noexcept;

/* Projects texel-center radiance with exact per-row equirectangular solid
 * angles. This is an asset-build operation; it performs no heap allocation. */
MathResult projectEnvironmentToSh9(const Rgb32fEnvironmentView& image,
                                   Sh9Rgbd& output) noexcept;

/* Builds a caller-owned GGX-prefiltered environment pyramid. Output mip
 * roughness values must increase strictly from zero to one. The deterministic
 * Hammersley sequence and fixed accumulation order make generated assets
 * reproducible on a given floating-point implementation. */
MathResult prefilterEnvironmentGgx(
    const Rgb32fEnvironmentView& source,
    EnvironmentSpecularMipOutput* output_mips, size_t mip_count,
    uint32_t sample_count) noexcept;

MathResult selectEnvironmentMip(const double* roughness_values,
                                size_t mip_count, double perceptual_roughness,
                                EnvironmentMipSelection& output) noexcept;

/* Builds the fixed, allocation-free split-sum DFG table before worker
 * dispatch. The first call performs the deterministic CPU integration. */
void prewarmGgxSplitSumTable() noexcept;

/* Fast split-sum fit used with the GGX-prefiltered environment. The scalar
 * integral remains the oracle; this fit is tested against that integral. */
MathResult evaluateGgxSplitSumBrdf(double normal_view_cosine,
                                  double perceptual_roughness,
                                  double& output_scale,
                                  double& output_bias) noexcept;

MathResult evaluateSpecularIblSplitSum(const Rgbd& prefiltered_radiance,
                                       const Rgbd& f0,
                                       double normal_view_cosine,
                                       double perceptual_roughness,
                                       Rgbd& output) noexcept;

}  // namespace voodka::render::lighting

#endif
