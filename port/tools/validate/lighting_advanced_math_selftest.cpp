#include "area_light_math.h"
#include "surface_mapping_math.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>

namespace lighting = voodka::render::lighting;

namespace {

int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

double length(lighting::Vec3d value) {
    return std::sqrt(value.x * value.x + value.y * value.y + value.z * value.z);
}

lighting::Vec3d normalize(lighting::Vec3d value) {
    const double inverseLength = 1.0 / length(value);
    return {value.x * inverseLength, value.y * inverseLength,
            value.z * inverseLength};
}

lighting::Rgbd integrateRectangleReference(
    const lighting::BrdfMaterial& material, lighting::Vec3d position,
    lighting::Vec3d normal, lighting::Vec3d view,
    const lighting::RectangleAreaLight& light, uint32_t samplesPerAxis) {
    lighting::Rgbd output{};
    const lighting::Vec3d axisU = normalize(light.axis_u_world);
    const lighting::Vec3d axisV = normalize(light.axis_v_world);
    const lighting::Vec3d emitterNormal{
        axisU.y * axisV.z - axisU.z * axisV.y,
        axisU.z * axisV.x - axisU.x * axisV.z,
        axisU.x * axisV.y - axisU.y * axisV.x};
    const double inverseSamples = 1.0 / samplesPerAxis;
    const double texelArea = light.width_m * light.height_m *
                             inverseSamples * inverseSamples;
    for (uint32_t y = 0; y < samplesPerAxis; ++y) {
        const double offsetV =
            ((static_cast<double>(y) + 0.5) * inverseSamples - 0.5) *
            light.height_m;
        for (uint32_t x = 0; x < samplesPerAxis; ++x) {
            const double offsetU =
                ((static_cast<double>(x) + 0.5) * inverseSamples - 0.5) *
                light.width_m;
            const lighting::Vec3d sample{
                light.center_world_m.x + axisU.x * offsetU + axisV.x * offsetV,
                light.center_world_m.y + axisU.y * offsetU + axisV.y * offsetV,
                light.center_world_m.z + axisU.z * offsetU + axisV.z * offsetV};
            const lighting::Vec3d delta{sample.x - position.x,
                                        sample.y - position.y,
                                        sample.z - position.z};
            const double distanceSquared = delta.x * delta.x +
                delta.y * delta.y + delta.z * delta.z;
            if (!(distanceSquared > 0.0)) continue;
            const double inverseDistance = 1.0 / std::sqrt(distanceSquared);
            const lighting::Vec3d incoming{delta.x * inverseDistance,
                                            delta.y * inverseDistance,
                                            delta.z * inverseDistance};
            const double noL = normal.x * incoming.x + normal.y * incoming.y +
                               normal.z * incoming.z;
            const lighting::Vec3d emitterToReceiver{
                position.x - sample.x, position.y - sample.y,
                position.z - sample.z};
            const double noEmitter = emitterNormal.x * emitterToReceiver.x +
                emitterNormal.y * emitterToReceiver.y +
                emitterNormal.z * emitterToReceiver.z;
            if (!(noL > 0.0) || !(noEmitter > 0.0)) continue;
            lighting::Rgbd brdf{};
            if (lighting::evaluateCookTorranceGgx(
                    material, normal, incoming, view, brdf) !=
                lighting::MathResult::Success)
                continue;
            const double weight = texelArea * noL * noEmitter *
                                  inverseDistance / distanceSquared;
            output.r += brdf.r * light.radiance.r * weight;
            output.g += brdf.g * light.radiance.g * weight;
            output.b += brdf.b * light.radiance.b * weight;
        }
    }
    return output;
}

double integrateLambertRectangleReference(
    lighting::Vec3d position, lighting::Vec3d normal,
    const lighting::RectangleAreaLight& light, uint32_t samplesPerAxis) {
    const lighting::Vec3d axisU = normalize(light.axis_u_world);
    const lighting::Vec3d axisV = normalize(light.axis_v_world);
    const lighting::Vec3d emitterNormal{
        axisU.y * axisV.z - axisU.z * axisV.y,
        axisU.z * axisV.x - axisU.x * axisV.z,
        axisU.x * axisV.y - axisU.y * axisV.x};
    const double inverseSamples = 1.0 / samplesPerAxis;
    const double texelArea = light.width_m * light.height_m *
                             inverseSamples * inverseSamples;
    double output = 0.0;
    for (uint32_t y = 0; y < samplesPerAxis; ++y) {
        const double offsetV =
            ((static_cast<double>(y) + 0.5) * inverseSamples - 0.5) *
            light.height_m;
        for (uint32_t x = 0; x < samplesPerAxis; ++x) {
            const double offsetU =
                ((static_cast<double>(x) + 0.5) * inverseSamples - 0.5) *
                light.width_m;
            const lighting::Vec3d sample{
                light.center_world_m.x + axisU.x * offsetU + axisV.x * offsetV,
                light.center_world_m.y + axisU.y * offsetU + axisV.y * offsetV,
                light.center_world_m.z + axisU.z * offsetU + axisV.z * offsetV};
            const lighting::Vec3d delta{sample.x - position.x,
                                        sample.y - position.y,
                                        sample.z - position.z};
            const double distanceSquared = delta.x * delta.x +
                delta.y * delta.y + delta.z * delta.z;
            const double inverseDistance = 1.0 / std::sqrt(distanceSquared);
            const double noL = (normal.x * delta.x + normal.y * delta.y +
                                normal.z * delta.z) * inverseDistance;
            const double noEmitter =
                (emitterNormal.x * -delta.x + emitterNormal.y * -delta.y +
                 emitterNormal.z * -delta.z) * inverseDistance;
            if (noL > 0.0 && noEmitter > 0.0)
                output += texelArea * noL * noEmitter /
                          (lighting::kPi * distanceSquared);
        }
    }
    return output;
}

void testLtcLookupAndLambertIntegral() {
    const double roughnesses[]{0.0, 0.05, 0.25, 0.5, 0.75, 1.0};
    const double viewCosines[]{0.0, 0.05, 0.25, 0.5, 0.75, 1.0};
    for (double roughness : roughnesses) {
        for (double noV : viewCosines) {
            lighting::LtcCoefficients coefficients{};
            check(lighting::lookupGgxLtc(roughness, noV, coefficients) ==
                      lighting::MathResult::Success,
                  "LTC table lookup accepts every closed-domain endpoint");
            for (double matrixValue : coefficients.inverse_matrix)
                check(std::isfinite(matrixValue),
                      "LTC matrix coefficients are finite");
            check(std::isfinite(coefficients.fresnel_scale) &&
                      std::isfinite(coefficients.fresnel_bias),
                  "LTC amplitude coefficients are finite");
        }
    }

    const lighting::RectangleAreaLight light{
        {0.0, 0.0, 2.0}, {1.0, 0.0, 0.0}, {0.0, -1.0, 0.0},
        2.0, 2.0, {1.0, 1.0, 1.0}};
    double analytic = 0.0;
    check(lighting::evaluateRectangleDiffuseFormFactor(
              {0.0, 0.0, 0.0}, {0.0, 0.0, 1.0}, light, analytic) ==
              lighting::MathResult::Success,
          "one-sided rectangle diffuse integral succeeds");
    const double quadrature = integrateLambertRectangleReference(
        {0.0, 0.0, 0.0}, {0.0, 0.0, 1.0}, light, 256);
    check(std::abs(analytic - quadrature) < 2.0e-6,
          "LTC cosine polygon integral matches area quadrature");
    check(analytic > 0.0 && analytic < 1.0,
          "rectangle diffuse form factor is bounded in the unit interval");

    lighting::RectangleAreaLight backFacing = light;
    backFacing.axis_v_world = {0.0, 1.0, 0.0};
    double backValue = -1.0;
    check(lighting::evaluateRectangleDiffuseFormFactor(
              {0.0, 0.0, 0.0}, {0.0, 0.0, 1.0}, backFacing, backValue) ==
              lighting::MathResult::Success && backValue == 0.0,
          "one-sided rectangle emits zero from its rear side");
}

void testLtcAgainstGgxAreaQuadrature() {
    const lighting::RectangleAreaLight light{
        {0.0, 0.0, 2.0}, {1.0, 0.0, 0.0}, {0.0, -1.0, 0.0},
        2.0, 2.0, {3.0, 2.0, 1.0}};
    const double roughnesses[]{0.1, 0.25, 0.5, 0.8};
    const double viewCosines[]{0.15, 0.4, 0.7, 1.0};
    double maximumRelativeError = 0.0;
    double maximumAbsoluteError = 0.0;
    double worstRoughness = 0.0;
    double worstViewCosine = 0.0;
    size_t worstChannel = 0;
    double worstPredicted = 0.0;
    double worstExpected = 0.0;
    double maximumFastReferenceError = 0.0;
    for (double roughness : roughnesses) {
        for (double noV : viewCosines) {
            const lighting::Vec3d normal{0.0, 0.0, 1.0};
            const lighting::Vec3d view{
                std::sqrt(1.0 - noV * noV), 0.0, noV};
            const lighting::BrdfMaterial material{
                {0.7, 0.35, 0.12}, 0.2, roughness, 1.5};
            lighting::PreparedGgxMaterial prepared{};
            check(lighting::prepareCookTorranceGgx(material, prepared) ==
                      lighting::MathResult::Success,
                  "GGX material prepares for LTC comparison");
            lighting::Rgbd ltc{};
            check(lighting::evaluateRectangleGgxLtc(
                      prepared, material.base_color_linear,
                      {0.0, 0.0, 0.0}, normal, view, light, ltc) ==
                      lighting::MathResult::Success,
                  "LTC rectangle evaluator succeeds for valid fit inputs");
            lighting::Rgbd exactLtc{};
            check(lighting::evaluateRectangleGgxLtcReference(
                      prepared, material.base_color_linear,
                      {0.0, 0.0, 0.0}, normal, view, light, exactLtc) ==
                      lighting::MathResult::Success,
                  "exact scalar LTC edge oracle succeeds");
            const lighting::Rgbd reference = integrateRectangleReference(
                material, {0.0, 0.0, 0.0}, normal, view, light, 192);
            const double predicted[3]{ltc.r, ltc.g, ltc.b};
            const double exactPredicted[3]{
                exactLtc.r, exactLtc.g, exactLtc.b};
            const double expected[3]{reference.r, reference.g, reference.b};
            for (size_t channel = 0; channel < 3; ++channel) {
                const double error = std::abs(predicted[channel] -
                                              expected[channel]);
                maximumFastReferenceError = std::max(
                    maximumFastReferenceError,
                    std::abs(predicted[channel] - exactPredicted[channel]));
                maximumAbsoluteError = std::max(maximumAbsoluteError, error);
                const double relativeError =
                    error / std::max(0.02, expected[channel]);
                if (relativeError > maximumRelativeError) {
                    maximumRelativeError = relativeError;
                    worstRoughness = roughness;
                    worstViewCosine = noV;
                    worstChannel = channel;
                    worstPredicted = predicted[channel];
                    worstExpected = expected[channel];
                }
                check(std::isfinite(predicted[channel]) &&
                          predicted[channel] >= 0.0,
                      "LTC output stays finite and nonnegative");
            }
        }
    }
    std::printf("LTC deterministic grid: max_abs_error=%.9g "
                "max_floor_relative_error=%.9g fast_reference_abs=%.9g "
                "worst=(roughness=%.3f "
                "NoV=%.3f channel=%zu predicted=%.9g reference=%.9g)\n",
                maximumAbsoluteError, maximumRelativeError,
                maximumFastReferenceError, worstRoughness,
                worstViewCosine, worstChannel, worstPredicted, worstExpected);
    check(maximumRelativeError <= 0.38 && maximumAbsoluteError <= 0.05,
          "LTC RGB differs from 192x192 GGX area quadrature by at most 38% "
          "with a 0.02 radiance error floor and 0.05 absolute radiance");
    check(maximumFastReferenceError <= 2.5e-5,
          "fast LTC polygon edge fit stays within 2.5e-5 radiance of exact edges");
}

void testSurfaceMapsAndMirroredTangents() {
    const std::array<uint8_t, 12> tangentPositiveY{
        128, 255, 128, 128, 255, 128,
        128, 255, 128, 128, 255, 128};
    lighting::SurfaceMapBinding maps{};
    maps.normal_map = {
        tangentPositiveY.data(), tangentPositiveY.size(), 2, 2, 6,
        lighting::DataTextureFormat::RGB8,
        lighting::DataTextureWrap::Repeat,
        lighting::DataTextureWrap::Repeat,
        lighting::DataTextureFilter::Bilinear};
    maps.normal_strength = 1.0;
    const lighting::Vec3d normal{0.0, 0.0, 1.0};
    const lighting::Vec3d tangent{1.0, 0.0, 0.0};
    lighting::Vec3d positiveHand{};
    lighting::Vec3d mirroredHand{};
    check(lighting::evaluateMappedSurfaceNormal(
              &maps, 0.37, 0.63, normal, tangent, 1.0, positiveHand) ==
              lighting::MathResult::Success,
          "normal map evaluates with positive tangent handedness");
    check(lighting::evaluateMappedSurfaceNormal(
              &maps, 0.37, 0.63, normal, tangent, -1.0, mirroredHand) ==
              lighting::MathResult::Success,
          "normal map evaluates with mirrored tangent handedness");
    check(positiveHand.y > 0.99 && mirroredHand.y < -0.99 &&
              std::abs(positiveHand.z - mirroredHand.z) < 1.0e-12,
          "mirrored UV handedness flips bitangent response only");

    const std::array<uint8_t, 4> linearHeight{0, 255, 0, 255};
    maps = {};
    maps.height_map = {
        linearHeight.data(), linearHeight.size(), 2, 2, 2,
        lighting::DataTextureFormat::R8,
        lighting::DataTextureWrap::Clamp,
        lighting::DataTextureWrap::Clamp,
        lighting::DataTextureFilter::Bilinear};
    maps.height_strength = 0.5;
    lighting::Vec3d heightMapped{};
    check(lighting::evaluateMappedSurfaceNormal(
              &maps, 0.5, 0.5, normal, tangent, 1.0, heightMapped) ==
              lighting::MathResult::Success,
          "finite-difference height map evaluates");
    check(heightMapped.x < -0.44 && heightMapped.x > -0.45 &&
              heightMapped.z > 0.89 && heightMapped.z < 0.90,
          "linear height ramp produces the analytic tangent-space slope");

    const std::array<uint8_t, 4> flatNormal{128, 128, 255, 255};
    maps = {};
    maps.normal_map.pixels = flatNormal.data();
    maps.normal_map.byte_length = flatNormal.size();
    maps.normal_map.row_stride_bytes = 6;
    lighting::Vec3d defensive{};
    check(lighting::evaluateMappedSurfaceNormal(
              &maps, 0.5, 0.5, normal, tangent, 1.0, defensive) ==
              lighting::MathResult::OutOfRange,
          "surface map rejects byte ranges shorter than row-stride extent");

    maps = {};
    check(lighting::evaluateMappedSurfaceNormal(
              &maps, 0.5, 0.5, normal, tangent, 1.0, defensive) ==
              lighting::MathResult::Success && defensive.z == 1.0,
          "missing maps preserve the geometric normal");
}

}  // namespace

int main() {
    testLtcLookupAndLambertIntegral();
    testLtcAgainstGgxAreaQuadrature();
    testSurfaceMapsAndMirroredTangents();
    if (failures != 0) {
        std::fprintf(stderr, "%d advanced lighting math checks failed\n",
                     failures);
        return 1;
    }
    std::puts("advanced lighting math checks passed");
    return 0;
}
