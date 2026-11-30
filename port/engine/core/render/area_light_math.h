#ifndef VOODKA_AREA_LIGHT_MATH_H
#define VOODKA_AREA_LIGHT_MATH_H

#include "lighting_math.h"

namespace voodka::render::lighting {

struct RectangleAreaLight {
    Vec3d center_world_m;
    Vec3d axis_u_world;
    Vec3d axis_v_world;
    double width_m;
    double height_m;
    Rgbd radiance;
};

struct LtcCoefficients {
    /* Inverse matrix rows are [m11, 0, m13; 0, 1, 0; m31, 0, m33]. */
    double inverse_matrix[4]{};
    double fresnel_scale;
    double fresnel_bias;
};

/* Bilinear lookup in the authors' 64x64 perceptual-roughness / view-angle
 * tables. Values are unpacked once from embedded half-float data. */
void prewarmGgxLtcTable() noexcept;
MathResult lookupGgxLtc(double perceptualRoughness, double normalViewCosine,
                       LtcCoefficients& output) noexcept;

/* Integrates one-sided, uniform rectangular radiance over a polygonal light.
 * The LTC fitted GGX specular integral and analytic cosine diffuse integral
 * share the same horizon clipping and spherical edge integration. */
MathResult evaluateRectangleGgxLtc(
    const PreparedGgxMaterial& material, const Rgbd& baseColorLinear,
    Vec3d position_world_m, Vec3d normal, Vec3d viewDirection,
    const RectangleAreaLight& light, Rgbd& output) noexcept;

/* High-accuracy scalar oracle used to bound the fast polygon-edge fit. */
MathResult evaluateRectangleGgxLtcReference(
    const PreparedGgxMaterial& material, const Rgbd& baseColorLinear,
    Vec3d position_world_m, Vec3d normal, Vec3d viewDirection,
    const RectangleAreaLight& light, Rgbd& output) noexcept;

/* Exact Lambertian form factor of the rectangle, normalized by pi. Exposed
 * separately for the scalar oracle and analytic fixture checks. */
MathResult evaluateRectangleDiffuseFormFactor(
    Vec3d position_world_m, Vec3d normal,
    const RectangleAreaLight& light, double& output) noexcept;

}  // namespace voodka::render::lighting

#endif
