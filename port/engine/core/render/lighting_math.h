#ifndef VOODKA_LIGHTING_MATH_H
#define VOODKA_LIGHTING_MATH_H

#include <array>
#include <cstdint>

namespace voodka::render::lighting {

struct Vec3d {
    double x;
    double y;
    double z;
};

struct UnitVec3d {
    Vec3d value;
};

struct Rgbd {
    double r;
    double g;
    double b;
};

struct CoAlignedGgxSample {
    Rgbd base_color_linear;
    Vec3d normal;
    UnitVec3d unit_light_and_view_direction;
};

struct BrdfMaterial {
    Rgbd base_color_linear;
    double metallic;
    double perceptual_roughness;
    double index_of_refraction;
};

struct PreparedGgxMaterial {
    double metallic;
    double alpha;
    double alpha_squared;
    double dielectric_f0;
};

/* Exact affine GGX response for a dielectric material. For metallic == 0,
 * changing base color only scales the diffuse lobe; the specular response is
 * independent of albedo. This is useful when a cached surface is recolored by
 * a later indexed-palette update. */
struct DielectricGgxResponse {
    Rgbd base_independent;
    Rgbd diffuse_per_unit_albedo;
};

using Sh9Rgbd = std::array<Rgbd, 9>;

enum class MathResult : uint32_t {
    Success = 0,
    NonFinite = 1,
    OutOfRange = 2,
    DegenerateDirection = 3,
};

/* Numeric floors are shared by the scalar oracle and optimized kernels. */
constexpr double kPi = 3.141592653589793238462643383279502884;
constexpr double kMinimumGgxAlpha = 1.0e-4;
constexpr double kMinimumCosine = 1.0e-12;

/* Pure reference kernels. Directions are normalized internally. Output is zero
 * on failure and for BRDF samples outside the visible hemisphere. */
MathResult evaluateLambertBrdf(const Rgbd& baseColorLinear, Vec3d normal,
                               Vec3d lightDirection, Vec3d viewDirection,
                               Rgbd& output) noexcept;
MathResult evaluateCookTorranceGgx(const BrdfMaterial& material,
                                   Vec3d normal, Vec3d lightDirection,
                                   Vec3d viewDirection,
                                   Rgbd& output) noexcept;
/* Runtime kernel for validated frame data. Material constants are prepared
 * once, the light direction must already be unit length, and only normal and
 * view are normalized per sample. The reference API above remains the oracle. */
MathResult prepareCookTorranceGgx(const BrdfMaterial& material,
                                  PreparedGgxMaterial& output) noexcept;
MathResult makeUnitDirection(Vec3d direction, UnitVec3d& output) noexcept;
MathResult makeUnitDirectionWithLength(Vec3d direction,
                                       UnitVec3d& output,
                                       double& length) noexcept;
MathResult evaluateCookTorranceGgxPrepared(
    const PreparedGgxMaterial& material, const Rgbd& baseColorLinear,
    Vec3d normal, UnitVec3d unitLightDirection, Vec3d viewDirection,
    Rgbd& output, double* normalLightCosine = nullptr) noexcept;
/* Exact co-located point-light/view specialization. The supplied direction
 * must be a unit vector shared by light and view. */
MathResult evaluateCookTorranceGgxPreparedCoAligned(
    const PreparedGgxMaterial& material, const Rgbd& baseColorLinear,
    Vec3d normal, UnitVec3d unitLightAndViewDirection, Rgbd& output,
    double* normalLightCosine = nullptr) noexcept;
/* Two-sample co-aligned GGX kernel. The scalar function above is the
 * correctness oracle and is used as the portable fallback. */
void evaluateCookTorranceGgxPreparedCoAlignedPair(
    const PreparedGgxMaterial& material,
    const CoAlignedGgxSample samples[2], Rgbd output[2],
    double normalLightCosine[2], MathResult results[2]) noexcept;
/* Computes the base-independent specular and unit-albedo diffuse terms for a
 * prepared dielectric GGX material. Recompose with
 * base_independent + diffuse_per_unit_albedo * baseColorLinear. */
MathResult evaluateCookTorranceGgxPreparedDielectricResponse(
    const PreparedGgxMaterial& material, Vec3d normal,
    UnitVec3d unitLightDirection, Vec3d viewDirection,
    DielectricGgxResponse& output,
    double* normalLightCosine = nullptr) noexcept;
MathResult evaluateCookTorranceGgxPreparedDielectricResponseCoAligned(
    const PreparedGgxMaterial& material, Vec3d normal,
    UnitVec3d unitLightAndViewDirection, DielectricGgxResponse& output,
    double* normalLightCosine = nullptr) noexcept;
/* Fused form for shading: returns the current BRDF and the same exact
 * recolorable response terms from one evaluation. */
MathResult evaluateCookTorranceGgxPreparedDielectricResponseWithAlbedo(
    const PreparedGgxMaterial& material, const Rgbd& baseColorLinear,
    Vec3d normal, UnitVec3d unitLightDirection, Vec3d viewDirection,
    Rgbd& brdfOutput, DielectricGgxResponse& responseOutput,
    double* normalLightCosine = nullptr) noexcept;
MathResult evaluateCookTorranceGgxPreparedDielectricResponseWithAlbedoCoAligned(
    const PreparedGgxMaterial& material, const Rgbd& baseColorLinear,
    Vec3d normal, UnitVec3d unitLightAndViewDirection, Rgbd& brdfOutput,
    DielectricGgxResponse& responseOutput,
    double* normalLightCosine = nullptr) noexcept;

/* Point/spot geometry term in inverse square meters. Zero range disables the
 * smooth range window. A nonzero range uses max(1-(d/r)^4,0)^2. */
MathResult pointSpotAttenuation(double distanceMeters,
                                double sourceRadiusMeters,
                                double rangeMeters,
                                double& output) noexcept;
/* Fused hot path for local point/spot lighting. Returns a normalized incoming
 * direction, distance, and inverse-square attenuation from one validated
 * light-to-surface vector. */
MathResult evaluatePointSpotLightSample(
    Vec3d lightToSurfaceDelta, double sourceRadiusMeters,
    double rangeMeters, UnitVec3d& incomingDirection,
    double& distanceMeters, double& attenuation) noexcept;

/* Evaluates the same local-light sample for two adjacent shading lanes.
 * SSE2 is used for ordinary finite magnitudes on x64; inputs outside that
 * safe range are evaluated by the scalar oracle independently per lane. */
void evaluatePointSpotLightSamplePair(
    const Vec3d lightToSurfaceDelta[2], double sourceRadiusMeters,
    double rangeMeters, UnitVec3d incomingDirection[2],
    double distanceMeters[2], double attenuation[2],
    MathResult results[2]) noexcept;
MathResult spotConeResponse(double cosineTheta, double innerCosine,
                            double outerCosine,
                            double& output) noexcept;

/* Real SH basis order is [Y00, Y1-1, Y10, Y11, Y2-2, Y2-1, Y20, Y21, Y22].
 * Coefficients contain incident radiance; this function applies the exact
 * Lambert convolution factors for bands 0, 1, and 2, then clamps negative
 * truncated-SH ringing to zero irradiance. */
MathResult evaluateShBasis9(Vec3d direction,
                            std::array<double, 9>& output) noexcept;
MathResult evaluateDiffuseIrradianceSh9(const Sh9Rgbd& radianceCoefficients,
                                        Vec3d normal,
                                        Rgbd& output) noexcept;

/* Linear metric shadow comparison: unoccupied texels are visible; a receiver
 * is visible when receiverDepth - bias <= casterDepth. */
MathResult compareShadowDepth(double receiverDepthMeters,
                              double casterDepthMeters,
                              bool casterValid,
                              double biasMeters,
                              bool& visible) noexcept;

/* High-precision IEC sRGB transfer references. Production palette/output paths
 * continue to use the shared Q16 lookup tables in sprite_color_q16. */
MathResult decodeSrgb8Reference(uint8_t encoded, double& linear) noexcept;
MathResult encodeSrgb8Reference(double linear, uint8_t& encoded) noexcept;

}  // namespace voodka::render::lighting

#endif
