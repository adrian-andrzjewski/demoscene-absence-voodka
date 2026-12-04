#include "lighting_math.h"

#include <algorithm>
#include <cmath>
#include <limits>

#if defined(_M_X64)
#include <emmintrin.h>
#endif

namespace voodka::render::lighting {
namespace {

constexpr double kSrgbDecodeThreshold = 0.04045;
constexpr double kSrgbEncodeThreshold = 0.0031308;
constexpr double kSrgbSlope = 12.92;
constexpr double kSrgbOffset = 0.055;
constexpr double kSrgbScale = 1.055;
constexpr double kSrgbGamma = 2.4;
constexpr float kRsqrtNewtonInitialScale = 1.5f;
constexpr float kRsqrtNewtonHalfInputScale = 0.5f;
constexpr double kMinimumMagnitudeWithFiniteReciprocal =
    1.0 / std::numeric_limits<double>::max();

bool finite(double value) noexcept {
    return std::isfinite(value);
}

bool finite(const Vec3d& value) noexcept {
    return finite(value.x) && finite(value.y) && finite(value.z);
}

bool finite(const Rgbd& value) noexcept {
    return finite(value.r) && finite(value.g) && finite(value.b);
}

bool unitRange(const Rgbd& value) noexcept {
    return finite(value) && value.r >= 0.0 && value.r <= 1.0 &&
           value.g >= 0.0 && value.g <= 1.0 && value.b >= 0.0 &&
           value.b <= 1.0;
}

MathResult normalize(Vec3d input, Vec3d& output) noexcept {
    output = {};
    if (!finite(input))
        return MathResult::NonFinite;
    const double length = std::hypot(input.x, input.y, input.z);
    if (!finite(length))
        return MathResult::NonFinite;
    if (!(length > 0.0))
        return MathResult::DegenerateDirection;
    output = {input.x / length, input.y / length, input.z / length};
    return MathResult::Success;
}

double dot(const Vec3d& a, const Vec3d& b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

double clampUnit(double value) noexcept {
    return std::max(0.0, std::min(1.0, value));
}

MathResult normalizeTriplet(Vec3d normal, Vec3d lightDirection,
                            Vec3d viewDirection, Vec3d& n, Vec3d& l,
                            Vec3d& v) noexcept {
    MathResult result = normalize(normal, n);
    if (result != MathResult::Success)
        return result;
    result = normalize(lightDirection, l);
    if (result != MathResult::Success)
        return result;
    return normalize(viewDirection, v);
}

bool validBrdfMaterial(const BrdfMaterial& material) noexcept {
    return unitRange(material.base_color_linear) && finite(material.metallic) &&
           material.metallic >= 0.0 && material.metallic <= 1.0 &&
           finite(material.perceptual_roughness) &&
           material.perceptual_roughness >= 0.0 &&
           material.perceptual_roughness <= 1.0 &&
           finite(material.index_of_refraction) &&
           material.index_of_refraction >= 1.0 &&
           material.index_of_refraction <= 3.0;
}

double schlickFresnel(double f0, double viewHalfCosine) noexcept {
    const double oneMinus = 1.0 - clampUnit(viewHalfCosine);
    const double square = oneMinus * oneMinus;
    return f0 + (1.0 - f0) * square * square * oneMinus;
}

double ggxDistribution(double alpha, double normalHalfCosine) noexcept {
    const double alphaSquared = alpha * alpha;
    const double cosine = clampUnit(normalHalfCosine);
    const double denominatorBase =
        cosine * cosine * (alphaSquared - 1.0) + 1.0;
    const double denominator = kPi * denominatorBase * denominatorBase;
    return alphaSquared / denominator;
}

double correlatedSmithSpecularScale(double alpha, double normalLightCosine,
                                   double normalViewCosine) noexcept {
    const double noL = std::max(normalLightCosine, kMinimumCosine);
    const double noV = std::max(normalViewCosine, kMinimumCosine);
    const double alphaSquared = alpha * alpha;
    const double oneMinusAlphaSquared = 1.0 - alphaSquared;
    const double lightRoot = std::sqrt(
        alphaSquared + oneMinusAlphaSquared * noL * noL);
    const double viewRoot = std::sqrt(
        alphaSquared + oneMinusAlphaSquared * noV * noV);
    const double denominator = noL * viewRoot + noV * lightRoot;
    return 1.0 / (2.0 * denominator);
}

double reciprocalSquareRootPositive(double value) noexcept {
#if defined(_M_X64)
    if (value >= std::numeric_limits<float>::min() &&
        value <= std::numeric_limits<float>::max()) {
        const __m128 input = _mm_set_ss(static_cast<float>(value));
        __m128 estimate = _mm_rsqrt_ss(input);
        const __m128 squaredEstimate = _mm_mul_ss(estimate, estimate);
        const __m128 correction = _mm_sub_ss(
            _mm_set_ss(kRsqrtNewtonInitialScale),
            _mm_mul_ss(
                _mm_set_ss(kRsqrtNewtonHalfInputScale),
                _mm_mul_ss(input, squaredEstimate)));
        estimate = _mm_mul_ss(estimate, correction);
        return static_cast<double>(_mm_cvtss_f32(estimate));
    }
#endif
    return 1.0 / std::sqrt(value);
}

double fresnelChannel(double dielectricF0, double baseColor,
                      double metallic, double viewHalfCosine) noexcept {
    const double mixedF0 = dielectricF0 * (1.0 - metallic) +
                           baseColor * metallic;
    return schlickFresnel(mixedF0, viewHalfCosine);
}

}  // namespace

MathResult evaluateLambertBrdf(const Rgbd& baseColorLinear, Vec3d normal,
                               Vec3d lightDirection, Vec3d viewDirection,
                               Rgbd& output) noexcept {
    output = {};
    if (!unitRange(baseColorLinear))
        return finite(baseColorLinear) ? MathResult::OutOfRange
                                       : MathResult::NonFinite;
    Vec3d n{}, l{}, v{};
    const MathResult normalizedResult = normalizeTriplet(
        normal, lightDirection, viewDirection, n, l, v);
    if (normalizedResult != MathResult::Success)
        return normalizedResult;
    if (!(dot(n, l) > 0.0) || !(dot(n, v) > 0.0))
        return MathResult::Success;
    output = {baseColorLinear.r / kPi, baseColorLinear.g / kPi,
              baseColorLinear.b / kPi};
    return MathResult::Success;
}

MathResult evaluateCookTorranceGgx(const BrdfMaterial& material,
                                   Vec3d normal, Vec3d lightDirection,
                                   Vec3d viewDirection,
                                   Rgbd& output) noexcept {
    output = {};
    if (!validBrdfMaterial(material)) {
        if (!finite(material.base_color_linear) ||
            !finite(material.metallic) ||
            !finite(material.perceptual_roughness) ||
            !finite(material.index_of_refraction))
            return MathResult::NonFinite;
        return MathResult::OutOfRange;
    }

    Vec3d n{}, l{}, v{};
    const MathResult normalizedResult = normalizeTriplet(
        normal, lightDirection, viewDirection, n, l, v);
    if (normalizedResult != MathResult::Success)
        return normalizedResult;
    const double normalLightCosine = dot(n, l);
    const double normalViewCosine = dot(n, v);
    if (!(normalLightCosine > 0.0) || !(normalViewCosine > 0.0))
        return MathResult::Success;

    Vec3d halfVector{};
    const MathResult halfResult = normalize(
        {l.x + v.x, l.y + v.y, l.z + v.z}, halfVector);
    if (halfResult != MathResult::Success)
        return halfResult;

    const double normalHalfCosine = clampUnit(dot(n, halfVector));
    const double viewHalfCosine = clampUnit(dot(v, halfVector));
    const double alpha = std::max(
        material.perceptual_roughness * material.perceptual_roughness,
        kMinimumGgxAlpha);
    const double distribution = ggxDistribution(alpha, normalHalfCosine);
    const double geometryScale = correlatedSmithSpecularScale(
        alpha, normalLightCosine, normalViewCosine);
    const double specularScale = distribution * geometryScale;
    const double dielectricF0 = std::pow(
        (material.index_of_refraction - 1.0) /
            (material.index_of_refraction + 1.0),
        2.0);

    const double fresnel[3] = {
        fresnelChannel(dielectricF0, material.base_color_linear.r,
                       material.metallic, viewHalfCosine),
        fresnelChannel(dielectricF0, material.base_color_linear.g,
                       material.metallic, viewHalfCosine),
        fresnelChannel(dielectricF0, material.base_color_linear.b,
                       material.metallic, viewHalfCosine),
    };
    /* Diffuse energy crosses the dielectric interface in both directions.
     * This symmetric transmission factor keeps the BRDF reciprocal while
     * leaving metallic materials without a diffuse lobe. */
    const double viewTransmission =
        1.0 - schlickFresnel(dielectricF0, normalViewCosine);
    const double lightTransmission =
        1.0 - schlickFresnel(dielectricF0, normalLightCosine);
    const double diffuseWeight = (1.0 - material.metallic) *
                                 viewTransmission * lightTransmission;
    output = {
        material.base_color_linear.r * (1.0 - fresnel[0]) * diffuseWeight /
                kPi +
            fresnel[0] * specularScale,
        material.base_color_linear.g * (1.0 - fresnel[1]) * diffuseWeight /
                kPi +
            fresnel[1] * specularScale,
        material.base_color_linear.b * (1.0 - fresnel[2]) * diffuseWeight /
                kPi +
            fresnel[2] * specularScale,
    };
    if (!finite(output)) {
        output = {};
        return MathResult::OutOfRange;
    }
    return MathResult::Success;
}

MathResult prepareCookTorranceGgx(const BrdfMaterial& material,
                                  PreparedGgxMaterial& output) noexcept {
    output = {};
    if (!validBrdfMaterial(material)) {
        if (!finite(material.base_color_linear) ||
            !finite(material.metallic) ||
            !finite(material.perceptual_roughness) ||
            !finite(material.index_of_refraction))
            return MathResult::NonFinite;
        return MathResult::OutOfRange;
    }
    const double iorRatio = (material.index_of_refraction - 1.0) /
                           (material.index_of_refraction + 1.0);
    const double alpha = std::max(
        material.perceptual_roughness * material.perceptual_roughness,
        kMinimumGgxAlpha);
    output = {material.metallic, alpha, alpha * alpha,
              iorRatio * iorRatio};
    return MathResult::Success;
}

MathResult makeUnitDirection(Vec3d direction,
                             UnitVec3d& output) noexcept {
    double length = 0.0;
    return makeUnitDirectionWithLength(direction, output, length);
}

MathResult makeUnitDirectionWithLength(Vec3d direction,
                                       UnitVec3d& output,
                                       double& length) noexcept {
    output = {};
    length = 0.0;
    if (!finite(direction)) return MathResult::NonFinite;
    const double magnitude =
        std::hypot(direction.x, direction.y, direction.z);
    if (!finite(magnitude)) return MathResult::NonFinite;
    if (!(magnitude > 0.0)) return MathResult::DegenerateDirection;
    output = {direction.x / magnitude,
              direction.y / magnitude,
              direction.z / magnitude};
    length = magnitude;
    return MathResult::Success;
}

namespace {

MathResult evaluateCookTorranceGgxPreparedCore(
    const PreparedGgxMaterial& material, const Rgbd& baseColorLinear,
    Vec3d normal, UnitVec3d unitLightDirection, Vec3d viewDirection,
    const UnitVec3d* coAlignedUnitViewDirection, Rgbd& output,
    double* normalLightCosineOutput,
    DielectricGgxResponse* dielectricResponseOutput = nullptr) noexcept {
    output = {};
    if (normalLightCosineOutput) *normalLightCosineOutput = 0.0;
    if (dielectricResponseOutput) *dielectricResponseOutput = {};
    if (!unitRange(baseColorLinear))
        return finite(baseColorLinear) ? MathResult::OutOfRange
                                       : MathResult::NonFinite;
    if (!finite(material.metallic) || !finite(material.alpha) ||
        !finite(material.alpha_squared) || !finite(material.dielectric_f0) ||
        !finite(normal) || !finite(unitLightDirection.value) ||
        (!coAlignedUnitViewDirection && !finite(viewDirection)) ||
        (coAlignedUnitViewDirection &&
         !finite(coAlignedUnitViewDirection->value)))
        return MathResult::NonFinite;
    if (material.metallic < 0.0 || material.metallic > 1.0 ||
        material.alpha < kMinimumGgxAlpha || material.alpha > 1.0 ||
        material.alpha_squared <= 0.0 || material.alpha_squared > 1.0 ||
        material.dielectric_f0 < 0.0 || material.dielectric_f0 > 0.25)
        return MathResult::OutOfRange;
    if (dielectricResponseOutput && material.metallic != 0.0)
        return MathResult::OutOfRange;

    const double normalLengthSquared = dot(normal, normal);
    const Vec3d& viewInput = coAlignedUnitViewDirection
        ? coAlignedUnitViewDirection->value : viewDirection;
    const double viewLengthSquared = dot(viewInput, viewInput);
    if (!finite(normalLengthSquared) || !finite(viewLengthSquared))
        return MathResult::OutOfRange;
    if (!(normalLengthSquared > 0.0) || !(viewLengthSquared > 0.0))
        return MathResult::DegenerateDirection;
    const double inverseNormalLength =
        reciprocalSquareRootPositive(normalLengthSquared);
    const double inverseViewLength = coAlignedUnitViewDirection
        ? 1.0 : reciprocalSquareRootPositive(viewLengthSquared);
    const Vec3d n{normal.x * inverseNormalLength,
                  normal.y * inverseNormalLength,
                  normal.z * inverseNormalLength};
    const Vec3d v = coAlignedUnitViewDirection
        ? coAlignedUnitViewDirection->value
        : Vec3d{viewDirection.x * inverseViewLength,
                viewDirection.y * inverseViewLength,
                viewDirection.z * inverseViewLength};
    const Vec3d& light = unitLightDirection.value;
    const double normalLightCosine = coAlignedUnitViewDirection
        ? dot(n, v) : dot(n, light);
    const double normalViewCosine = coAlignedUnitViewDirection
        ? normalLightCosine : dot(n, v);
    if (normalLightCosineOutput)
        *normalLightCosineOutput = std::max(normalLightCosine, 0.0);
    if (!(normalLightCosine > 0.0) || !(normalViewCosine > 0.0))
        return MathResult::Success;

    // For normalized L and V, H = normalize(L + V). These scalar identities
    // avoid constructing and normalizing a third vector in the pixel kernel.
    double normalHalfCosine = 0.0;
    double viewHalfCosine = 1.0;
    if (coAlignedUnitViewDirection) {
        normalHalfCosine = clampUnit(normalViewCosine);
    } else {
        const double viewLightCosine = std::clamp(
            dot(v, light), -1.0, 1.0);
        const double halfLengthSquared = 2.0 * (1.0 + viewLightCosine);
        if (!(halfLengthSquared > 0.0))
            return MathResult::DegenerateDirection;
        const double inverseHalfLength =
            reciprocalSquareRootPositive(halfLengthSquared);
        normalHalfCosine = clampUnit(
            (normalLightCosine + normalViewCosine) * inverseHalfLength);
        viewHalfCosine = reciprocalSquareRootPositive(
            2.0 / std::max(1.0 + viewLightCosine,
                           std::numeric_limits<double>::min()));
    }

    const double denominatorBase =
        normalHalfCosine * normalHalfCosine *
            (material.alpha_squared - 1.0) +
        1.0;
    const double distribution = material.alpha_squared /
        (kPi * denominatorBase * denominatorBase);
    const double lightRoot = 1.0 / reciprocalSquareRootPositive(
        material.alpha_squared +
        (1.0 - material.alpha_squared) *
            normalLightCosine * normalLightCosine);
    const double viewRoot = coAlignedUnitViewDirection
        ? lightRoot
        : 1.0 / reciprocalSquareRootPositive(
              material.alpha_squared +
              (1.0 - material.alpha_squared) *
                  normalViewCosine * normalViewCosine);
    const double geometryDenominator = coAlignedUnitViewDirection
        ? 4.0 * normalLightCosine * lightRoot
        : 2.0 * (normalLightCosine * viewRoot +
                 normalViewCosine * lightRoot);
    const double specularScale = distribution / geometryDenominator;
    const double viewTransmission = 1.0 - schlickFresnel(
        material.dielectric_f0, normalViewCosine);
    const double lightTransmission = coAlignedUnitViewDirection
        ? viewTransmission
        : 1.0 - schlickFresnel(
              material.dielectric_f0, normalLightCosine);
    const double diffuseWeight = (1.0 - material.metallic) *
        viewTransmission * lightTransmission;
    double fresnelR = 0.0;
    double fresnelG = 0.0;
    double fresnelB = 0.0;
    if (dielectricResponseOutput) {
        const double dielectricFresnel = coAlignedUnitViewDirection
            ? material.dielectric_f0
            : material.dielectric_f0 +
                  (1.0 - material.dielectric_f0) *
                      std::pow(1.0 - viewHalfCosine, 5.0);
        const double diffuseResponse =
            (1.0 - dielectricFresnel) * diffuseWeight / kPi;
        const double specularResponse =
            dielectricFresnel * specularScale;
        if (!finite(dielectricFresnel) || !finite(diffuseResponse) ||
            !finite(specularResponse) || diffuseResponse < 0.0 ||
            specularResponse < 0.0) {
            *dielectricResponseOutput = {};
            return MathResult::OutOfRange;
        }
        dielectricResponseOutput->base_independent = {
            specularResponse, specularResponse, specularResponse};
        dielectricResponseOutput->diffuse_per_unit_albedo = {
            diffuseResponse, diffuseResponse, diffuseResponse};
        fresnelR = dielectricFresnel;
        fresnelG = dielectricFresnel;
        fresnelB = dielectricFresnel;
    } else {
        const double fresnelBase = material.dielectric_f0 *
            (1.0 - material.metallic);
        fresnelR = coAlignedUnitViewDirection
            ? fresnelBase + baseColorLinear.r * material.metallic
            : fresnelChannel(material.dielectric_f0, baseColorLinear.r,
                             material.metallic, viewHalfCosine);
        fresnelG = coAlignedUnitViewDirection
            ? fresnelBase + baseColorLinear.g * material.metallic
            : fresnelChannel(material.dielectric_f0, baseColorLinear.g,
                             material.metallic, viewHalfCosine);
        fresnelB = coAlignedUnitViewDirection
            ? fresnelBase + baseColorLinear.b * material.metallic
            : fresnelChannel(material.dielectric_f0, baseColorLinear.b,
                             material.metallic, viewHalfCosine);
    }
    output = {
        baseColorLinear.r * (1.0 - fresnelR) * diffuseWeight / kPi +
            fresnelR * specularScale,
        baseColorLinear.g * (1.0 - fresnelG) * diffuseWeight / kPi +
            fresnelG * specularScale,
        baseColorLinear.b * (1.0 - fresnelB) * diffuseWeight / kPi +
            fresnelB * specularScale,
    };
    if (!finite(output)) {
        output = {};
        return MathResult::OutOfRange;
    }
    return MathResult::Success;
}

}  // namespace

MathResult evaluateCookTorranceGgxPrepared(
    const PreparedGgxMaterial& material, const Rgbd& baseColorLinear,
    Vec3d normal, UnitVec3d unitLightDirection, Vec3d viewDirection,
    Rgbd& output, double* normalLightCosineOutput) noexcept {
    return evaluateCookTorranceGgxPreparedCore(
        material, baseColorLinear, normal, unitLightDirection, viewDirection,
        nullptr, output, normalLightCosineOutput);
}

MathResult evaluateCookTorranceGgxPreparedCoAligned(
    const PreparedGgxMaterial& material, const Rgbd& baseColorLinear,
    Vec3d normal, UnitVec3d unitLightAndViewDirection, Rgbd& output,
    double* normalLightCosineOutput) noexcept {
    return evaluateCookTorranceGgxPreparedCore(
        material, baseColorLinear, normal, unitLightAndViewDirection,
        unitLightAndViewDirection.value, &unitLightAndViewDirection, output,
        normalLightCosineOutput);
}

void evaluateCookTorranceGgxPreparedCoAlignedPair(
    const PreparedGgxMaterial& material,
    const CoAlignedGgxSample samples[2], Rgbd output[2],
    double normalLightCosine[2], MathResult results[2]) noexcept {
    if (!samples || !output || !normalLightCosine || !results) return;
    const auto scalarFallback = [&]() noexcept {
        for (size_t lane = 0; lane < 2; ++lane) {
            results[lane] = evaluateCookTorranceGgxPreparedCoAligned(
                material, samples[lane].base_color_linear,
                samples[lane].normal,
                samples[lane].unit_light_and_view_direction,
                output[lane], &normalLightCosine[lane]);
        }
    };
#if defined(_M_X64)
    const bool validMaterial =
        finite(material.metallic) && finite(material.alpha) &&
        finite(material.alpha_squared) && finite(material.dielectric_f0) &&
        material.metallic >= 0.0 && material.metallic <= 1.0 &&
        material.alpha >= kMinimumGgxAlpha && material.alpha <= 1.0 &&
        material.alpha_squared > 0.0 && material.alpha_squared <= 1.0 &&
        material.dielectric_f0 >= 0.0 && material.dielectric_f0 <= 0.25;
    if (!validMaterial) {
        scalarFallback();
        return;
    }

    double normalLengthSquared[2]{};
    for (size_t lane = 0; lane < 2; ++lane) {
        output[lane] = {};
        normalLightCosine[lane] = 0.0;
        if (!unitRange(samples[lane].base_color_linear) ||
            !finite(samples[lane].normal) ||
            !finite(samples[lane].unit_light_and_view_direction.value)) {
            scalarFallback();
            return;
        }
        const Vec3d& n = samples[lane].normal;
        normalLengthSquared[lane] = dot(n, n);
        if (!finite(normalLengthSquared[lane]) ||
            !(normalLengthSquared[lane] > 0.0) ||
            normalLengthSquared[lane] < std::numeric_limits<float>::min() ||
            normalLengthSquared[lane] > std::numeric_limits<float>::max()) {
            scalarFallback();
            return;
        }
    }

    const auto lanes = [](double lane0, double lane1) noexcept {
        return _mm_set_pd(lane1, lane0);
    };
    const __m128d zero = _mm_setzero_pd();
    const __m128d one = _mm_set1_pd(1.0);
    const __m128d normalLength2 =
        lanes(normalLengthSquared[0], normalLengthSquared[1]);
    __m128 floatLengthEstimate = _mm_rsqrt_ps(_mm_cvtpd_ps(normalLength2));
    const __m128 squaredLengthEstimate = _mm_mul_ps(
        floatLengthEstimate, floatLengthEstimate);
    const __m128 correction = _mm_sub_ps(
        _mm_set1_ps(static_cast<float>(kRsqrtNewtonInitialScale)),
        _mm_mul_ps(
            _mm_set1_ps(static_cast<float>(kRsqrtNewtonHalfInputScale)),
            _mm_mul_ps(_mm_cvtpd_ps(normalLength2), squaredLengthEstimate)));
    floatLengthEstimate = _mm_mul_ps(floatLengthEstimate, correction);
    const __m128d inverseNormalLength = _mm_cvtps_pd(floatLengthEstimate);

    const Vec3d& n0 = samples[0].normal;
    const Vec3d& n1 = samples[1].normal;
    const Vec3d& d0 = samples[0].unit_light_and_view_direction.value;
    const Vec3d& d1 = samples[1].unit_light_and_view_direction.value;
    const __m128d normalX = _mm_mul_pd(lanes(n0.x, n1.x), inverseNormalLength);
    const __m128d normalY = _mm_mul_pd(lanes(n0.y, n1.y), inverseNormalLength);
    const __m128d normalZ = _mm_mul_pd(lanes(n0.z, n1.z), inverseNormalLength);
    const __m128d directionX = lanes(d0.x, d1.x);
    const __m128d directionY = lanes(d0.y, d1.y);
    const __m128d directionZ = lanes(d0.z, d1.z);
    const __m128d rawCosine = _mm_add_pd(
        _mm_add_pd(_mm_mul_pd(normalX, directionX),
                   _mm_mul_pd(normalY, directionY)),
        _mm_mul_pd(normalZ, directionZ));
    const __m128d activeMask = _mm_cmpgt_pd(rawCosine, zero);
    const __m128d normalCosine = _mm_max_pd(zero, rawCosine);
    const __m128d clampedNormalCosine = _mm_min_pd(
        one, _mm_max_pd(zero, rawCosine));
    const __m128d safeCosine = _mm_max_pd(
        rawCosine, _mm_set1_pd(kMinimumCosine));
    const __m128d alphaSquared = _mm_set1_pd(material.alpha_squared);
    const __m128d oneMinusAlphaSquared = _mm_sub_pd(one, alphaSquared);
    const __m128d cosineSquared = _mm_mul_pd(
        clampedNormalCosine, clampedNormalCosine);
    const __m128d rawCosineSquared = _mm_mul_pd(rawCosine, rawCosine);
    const __m128d denominatorBase = _mm_add_pd(
        _mm_mul_pd(cosineSquared,
                   _mm_set1_pd(material.alpha_squared - 1.0)),
        one);
    const __m128d distribution = _mm_div_pd(
        alphaSquared,
        _mm_mul_pd(_mm_set1_pd(kPi),
                   _mm_mul_pd(denominatorBase, denominatorBase)));
    const __m128d rootArgument = _mm_add_pd(
        alphaSquared,
        _mm_mul_pd(oneMinusAlphaSquared, rawCosineSquared));
    __m128 rootInverseEstimate = _mm_rsqrt_ps(_mm_cvtpd_ps(rootArgument));
    const __m128 rootInverseSquared = _mm_mul_ps(
        rootInverseEstimate, rootInverseEstimate);
    const __m128 rootCorrection = _mm_sub_ps(
        _mm_set1_ps(static_cast<float>(kRsqrtNewtonInitialScale)),
        _mm_mul_ps(
            _mm_set1_ps(static_cast<float>(kRsqrtNewtonHalfInputScale)),
            _mm_mul_ps(_mm_cvtpd_ps(rootArgument), rootInverseSquared)));
    rootInverseEstimate = _mm_mul_ps(rootInverseEstimate, rootCorrection);
    const __m128d lightRoot = _mm_div_pd(
        one, _mm_cvtps_pd(rootInverseEstimate));
    const __m128d geometryDenominator = _mm_mul_pd(
        _mm_set1_pd(4.0), _mm_mul_pd(safeCosine, lightRoot));
    const __m128d specularScale =
        _mm_div_pd(distribution, geometryDenominator);

    const __m128d oneMinusCosine = _mm_sub_pd(
        one, clampedNormalCosine);
    const __m128d cosine2 = _mm_mul_pd(oneMinusCosine, oneMinusCosine);
    const __m128d cosine4 = _mm_mul_pd(cosine2, cosine2);
    const __m128d fresnel = _mm_add_pd(
        _mm_set1_pd(material.dielectric_f0),
        _mm_mul_pd(_mm_set1_pd(1.0 - material.dielectric_f0),
                   _mm_mul_pd(cosine4, oneMinusCosine)));
    const __m128d viewTransmission = _mm_sub_pd(one, fresnel);
    const __m128d diffuseWeight = _mm_mul_pd(
        _mm_set1_pd(1.0 - material.metallic),
        _mm_mul_pd(viewTransmission, viewTransmission));
    const __m128d fresnelBase = _mm_set1_pd(
        material.dielectric_f0 * (1.0 - material.metallic));
    const __m128d metallic = _mm_set1_pd(material.metallic);
    const auto evaluateChannel = [&](double base0, double base1) noexcept {
        const __m128d base = lanes(base0, base1);
        const __m128d channelFresnel = _mm_add_pd(
            fresnelBase, _mm_mul_pd(base, metallic));
        const __m128d diffuse = _mm_div_pd(
            _mm_mul_pd(_mm_mul_pd(base,
                _mm_sub_pd(one, channelFresnel)), diffuseWeight),
            _mm_set1_pd(kPi));
        const __m128d specular = _mm_mul_pd(channelFresnel, specularScale);
        return _mm_and_pd(activeMask, _mm_add_pd(diffuse, specular));
    };
    const Rgbd& color0 = samples[0].base_color_linear;
    const Rgbd& color1 = samples[1].base_color_linear;
    const __m128d red = evaluateChannel(color0.r, color1.r);
    const __m128d green = evaluateChannel(color0.g, color1.g);
    const __m128d blue = evaluateChannel(color0.b, color1.b);
    alignas(16) double cosineValues[2]{};
    alignas(16) double redValues[2]{};
    alignas(16) double greenValues[2]{};
    alignas(16) double blueValues[2]{};
    _mm_store_pd(cosineValues, normalCosine);
    _mm_store_pd(redValues, red);
    _mm_store_pd(greenValues, green);
    _mm_store_pd(blueValues, blue);
    for (size_t lane = 0; lane < 2; ++lane) {
        output[lane] = {redValues[lane], greenValues[lane], blueValues[lane]};
        normalLightCosine[lane] = cosineValues[lane];
        results[lane] = finite(output[lane])
            ? MathResult::Success : MathResult::OutOfRange;
        if (results[lane] != MathResult::Success) output[lane] = {};
    }
#else
    scalarFallback();
#endif
}

MathResult evaluateCookTorranceGgxPreparedDielectricResponse(
    const PreparedGgxMaterial& material, Vec3d normal,
    UnitVec3d unitLightDirection, Vec3d viewDirection,
    DielectricGgxResponse& output,
    double* normalLightCosineOutput) noexcept {
    output = {};
    Rgbd ignored{};
    return evaluateCookTorranceGgxPreparedCore(
        material, {}, normal, unitLightDirection, viewDirection, nullptr,
        ignored, normalLightCosineOutput, &output);
}

MathResult evaluateCookTorranceGgxPreparedDielectricResponseCoAligned(
    const PreparedGgxMaterial& material, Vec3d normal,
    UnitVec3d unitLightAndViewDirection, DielectricGgxResponse& output,
    double* normalLightCosineOutput) noexcept {
    output = {};
    Rgbd ignored{};
    return evaluateCookTorranceGgxPreparedCore(
        material, {}, normal, unitLightAndViewDirection,
        unitLightAndViewDirection.value, &unitLightAndViewDirection,
        ignored, normalLightCosineOutput, &output);
}

MathResult evaluateCookTorranceGgxPreparedDielectricResponseWithAlbedo(
    const PreparedGgxMaterial& material, const Rgbd& baseColorLinear,
    Vec3d normal, UnitVec3d unitLightDirection, Vec3d viewDirection,
    Rgbd& brdfOutput, DielectricGgxResponse& responseOutput,
    double* normalLightCosineOutput) noexcept {
    responseOutput = {};
    return evaluateCookTorranceGgxPreparedCore(
        material, baseColorLinear, normal, unitLightDirection, viewDirection,
        nullptr, brdfOutput, normalLightCosineOutput, &responseOutput);
}

MathResult evaluateCookTorranceGgxPreparedDielectricResponseWithAlbedoCoAligned(
    const PreparedGgxMaterial& material, const Rgbd& baseColorLinear,
    Vec3d normal, UnitVec3d unitLightAndViewDirection, Rgbd& brdfOutput,
    DielectricGgxResponse& responseOutput,
    double* normalLightCosineOutput) noexcept {
    responseOutput = {};
    return evaluateCookTorranceGgxPreparedCore(
        material, baseColorLinear, normal, unitLightAndViewDirection,
        unitLightAndViewDirection.value, &unitLightAndViewDirection,
        brdfOutput, normalLightCosineOutput, &responseOutput);
}

MathResult pointSpotAttenuation(double distanceMeters,
                                double sourceRadiusMeters,
                                double rangeMeters,
                                double& output) noexcept {
    output = 0.0;
    if (!finite(distanceMeters) || !finite(sourceRadiusMeters) ||
        !finite(rangeMeters))
        return MathResult::NonFinite;
    if (distanceMeters < 0.0 || !(sourceRadiusMeters > 0.0) ||
        rangeMeters < 0.0)
        return MathResult::OutOfRange;
    if (rangeMeters > 0.0 && distanceMeters >= rangeMeters)
        return MathResult::Success;

    const double effectiveDistance =
        std::max(distanceMeters, sourceRadiusMeters);
    output = 1.0 / effectiveDistance / effectiveDistance;
    if (rangeMeters > 0.0) {
        const double normalizedDistance = distanceMeters / rangeMeters;
        const double square = normalizedDistance * normalizedDistance;
        const double window = std::max(1.0 - square * square, 0.0);
        output *= window * window;
    }
    if (!finite(output)) {
        output = 0.0;
        return MathResult::OutOfRange;
    }
    return MathResult::Success;
}

MathResult evaluatePointSpotLightSample(
    Vec3d lightToSurfaceDelta, double sourceRadiusMeters, double rangeMeters,
    UnitVec3d& incomingDirection, double& distanceMeters,
    double& attenuation) noexcept {
    incomingDirection = {};
    distanceMeters = 0.0;
    attenuation = 0.0;
    if (!finite(lightToSurfaceDelta) || !finite(sourceRadiusMeters) ||
        !finite(rangeMeters))
        return MathResult::NonFinite;
    if (!(sourceRadiusMeters > 0.0) || rangeMeters < 0.0)
        return MathResult::OutOfRange;

    const double squaredMagnitude =
        dot(lightToSurfaceDelta, lightToSurfaceDelta);
    const bool squaredMagnitudeUsable =
        finite(squaredMagnitude) &&
        squaredMagnitude >= std::numeric_limits<double>::min();
    const double magnitude = squaredMagnitudeUsable
        ? std::sqrt(squaredMagnitude)
        : std::hypot(lightToSurfaceDelta.x, lightToSurfaceDelta.y,
                     lightToSurfaceDelta.z);
    if (!finite(magnitude)) return MathResult::NonFinite;
    if (!(magnitude > 0.0)) return MathResult::DegenerateDirection;

    const bool reciprocalValid =
        magnitude >= kMinimumMagnitudeWithFiniteReciprocal;
    const double inverseMagnitude = reciprocalValid ? 1.0 / magnitude : 0.0;
    if (reciprocalValid) {
        incomingDirection.value = {
            lightToSurfaceDelta.x * inverseMagnitude,
            lightToSurfaceDelta.y * inverseMagnitude,
            lightToSurfaceDelta.z * inverseMagnitude};
    } else {
        incomingDirection.value = {
            lightToSurfaceDelta.x / magnitude,
            lightToSurfaceDelta.y / magnitude,
            lightToSurfaceDelta.z / magnitude};
    }
    distanceMeters = magnitude;

    if (rangeMeters > 0.0 && magnitude >= rangeMeters)
        return MathResult::Success;

    const double effectiveDistance =
        std::max(magnitude, sourceRadiusMeters);
    if (magnitude >= sourceRadiusMeters && reciprocalValid) {
        attenuation = inverseMagnitude * inverseMagnitude;
    } else {
        attenuation = 1.0 / effectiveDistance / effectiveDistance;
    }
    if (rangeMeters > 0.0) {
        const double normalizedDistance = magnitude / rangeMeters;
        const double square = normalizedDistance * normalizedDistance;
        const double window = std::max(1.0 - square * square, 0.0);
        attenuation *= window * window;
    }
    if (!finite(attenuation)) {
        attenuation = 0.0;
        return MathResult::OutOfRange;
    }
    return MathResult::Success;
}

void evaluatePointSpotLightSamplePair(
    const Vec3d lightToSurfaceDelta[2], double sourceRadiusMeters,
    double rangeMeters, UnitVec3d incomingDirection[2],
    double distanceMeters[2], double attenuation[2],
    MathResult results[2]) noexcept {
    if (!lightToSurfaceDelta || !incomingDirection || !distanceMeters ||
        !attenuation || !results)
        return;

    const auto scalarFallback = [&]() noexcept {
        for (size_t lane = 0; lane < 2; ++lane) {
            results[lane] = evaluatePointSpotLightSample(
                lightToSurfaceDelta[lane], sourceRadiusMeters, rangeMeters,
                incomingDirection[lane], distanceMeters[lane],
                attenuation[lane]);
        }
    };

#if defined(_M_X64)
    if (!(sourceRadiusMeters > 0.0) || rangeMeters < 0.0 ||
        !finite(sourceRadiusMeters) || !finite(rangeMeters) ||
        !finite(lightToSurfaceDelta[0]) ||
        !finite(lightToSurfaceDelta[1])) {
        scalarFallback();
        return;
    }

    const auto lanes = [](double lane0, double lane1) noexcept {
        return _mm_set_pd(lane1, lane0);
    };
    const __m128d dx = lanes(lightToSurfaceDelta[0].x,
                             lightToSurfaceDelta[1].x);
    const __m128d dy = lanes(lightToSurfaceDelta[0].y,
                             lightToSurfaceDelta[1].y);
    const __m128d dz = lanes(lightToSurfaceDelta[0].z,
                             lightToSurfaceDelta[1].z);
    const __m128d squared = _mm_add_pd(
        _mm_add_pd(_mm_mul_pd(dx, dx), _mm_mul_pd(dy, dy)),
        _mm_mul_pd(dz, dz));
    alignas(16) double squaredValues[2]{};
    _mm_store_pd(squaredValues, squared);
    const double minimumSafeSquared =
        std::numeric_limits<double>::min();
    if (!finite(squaredValues[0]) || !finite(squaredValues[1]) ||
        squaredValues[0] < minimumSafeSquared ||
        squaredValues[1] < minimumSafeSquared) {
        scalarFallback();
        return;
    }

    const __m128d magnitude = _mm_sqrt_pd(squared);
    const __m128d inverseMagnitude = _mm_div_pd(
        _mm_set1_pd(1.0), magnitude);
    alignas(16) double magnitudeValues[2]{};
    alignas(16) double inverseMagnitudeValues[2]{};
    _mm_store_pd(magnitudeValues, magnitude);
    _mm_store_pd(inverseMagnitudeValues, inverseMagnitude);
    if (!(magnitudeValues[0] > 0.0) || !(magnitudeValues[1] > 0.0) ||
        !finite(magnitudeValues[0]) || !finite(magnitudeValues[1]) ||
        magnitudeValues[0] < kMinimumMagnitudeWithFiniteReciprocal ||
        magnitudeValues[1] < kMinimumMagnitudeWithFiniteReciprocal ||
        !finite(inverseMagnitudeValues[0]) ||
        !finite(inverseMagnitudeValues[1])) {
        scalarFallback();
        return;
    }

    alignas(16) double directionX[2]{};
    alignas(16) double directionY[2]{};
    alignas(16) double directionZ[2]{};
    _mm_store_pd(directionX, _mm_mul_pd(dx, inverseMagnitude));
    _mm_store_pd(directionY, _mm_mul_pd(dy, inverseMagnitude));
    _mm_store_pd(directionZ, _mm_mul_pd(dz, inverseMagnitude));
    for (size_t lane = 0; lane < 2; ++lane) {
        incomingDirection[lane].value = {
            directionX[lane], directionY[lane], directionZ[lane]};
        distanceMeters[lane] = magnitudeValues[lane];
        attenuation[lane] = 0.0;
        results[lane] = MathResult::Success;
        if (rangeMeters > 0.0 && magnitudeValues[lane] >= rangeMeters)
            continue;

        const double effectiveDistance =
            std::max(magnitudeValues[lane], sourceRadiusMeters);
        if (magnitudeValues[lane] >= sourceRadiusMeters) {
            attenuation[lane] = inverseMagnitudeValues[lane] *
                                inverseMagnitudeValues[lane];
        } else {
            attenuation[lane] =
                1.0 / effectiveDistance / effectiveDistance;
        }
        if (rangeMeters > 0.0) {
            const double normalizedDistance =
                magnitudeValues[lane] / rangeMeters;
            const double square = normalizedDistance * normalizedDistance;
            const double window = std::max(1.0 - square * square, 0.0);
            attenuation[lane] *= window * window;
        }
        if (!finite(attenuation[lane])) {
            attenuation[lane] = 0.0;
            results[lane] = MathResult::OutOfRange;
        }
    }
#else
    scalarFallback();
#endif
}

MathResult spotConeResponse(double cosineTheta, double innerCosine,
                            double outerCosine,
                            double& output) noexcept {
    output = 0.0;
    if (!finite(cosineTheta) || !finite(innerCosine) ||
        !finite(outerCosine))
        return MathResult::NonFinite;
    if (cosineTheta < -1.0 || cosineTheta > 1.0 ||
        innerCosine < -1.0 || innerCosine > 1.0 ||
        outerCosine < -1.0 || outerCosine > 1.0)
        return MathResult::OutOfRange;
    if (!(innerCosine > outerCosine))
        return MathResult::OutOfRange;
    const double mu = clampUnit((cosineTheta - outerCosine) /
                                (innerCosine - outerCosine));
    output = mu * mu * (3.0 - 2.0 * mu);
    return MathResult::Success;
}

MathResult evaluateShBasis9(Vec3d direction,
                            std::array<double, 9>& output) noexcept {
    output.fill(0.0);
    Vec3d n{};
    const MathResult result = normalize(direction, n);
    if (result != MathResult::Success)
        return result;
    constexpr double kL00 = 0.28209479177387814347;
    constexpr double kL1 = 0.48860251190291992159;
    constexpr double kL2A = 1.0925484305920790705;
    constexpr double kL20 = 0.31539156525252000603;
    constexpr double kL22 = 0.54627421529603953527;
    output = {
        kL00,
        kL1 * n.y,
        kL1 * n.z,
        kL1 * n.x,
        kL2A * n.x * n.y,
        kL2A * n.y * n.z,
        kL20 * (3.0 * n.z * n.z - 1.0),
        kL2A * n.x * n.z,
        kL22 * (n.x * n.x - n.y * n.y),
    };
    return MathResult::Success;
}

MathResult evaluateDiffuseIrradianceSh9(const Sh9Rgbd& radianceCoefficients,
                                        Vec3d normal,
                                        Rgbd& output) noexcept {
    output = {};
    for (const Rgbd& coefficient : radianceCoefficients) {
        if (!finite(coefficient))
            return MathResult::NonFinite;
    }
    std::array<double, 9> basis{};
    const MathResult basisResult = evaluateShBasis9(normal, basis);
    if (basisResult != MathResult::Success)
        return basisResult;
    constexpr double kBand0Convolution = kPi;
    constexpr double kBand1Convolution = 2.0 * kPi / 3.0;
    constexpr double kBand2Convolution = kPi / 4.0;
    for (uint32_t i = 0; i < basis.size(); ++i) {
        const double convolution = i == 0 ? kBand0Convolution
                                  : i <= 3 ? kBand1Convolution
                                           : kBand2Convolution;
        output.r += radianceCoefficients[i].r * basis[i] * convolution;
        output.g += radianceCoefficients[i].g * basis[i] * convolution;
        output.b += radianceCoefficients[i].b * basis[i] * convolution;
    }
    if (!finite(output)) {
        output = {};
        return MathResult::OutOfRange;
    }
    output.r = std::max(0.0, output.r);
    output.g = std::max(0.0, output.g);
    output.b = std::max(0.0, output.b);
    return MathResult::Success;
}

MathResult compareShadowDepth(double receiverDepthMeters,
                              double casterDepthMeters,
                              bool casterValid,
                              double biasMeters,
                              bool& visible) noexcept {
    visible = true;
    if (!finite(receiverDepthMeters) || !finite(biasMeters) ||
        (casterValid && !finite(casterDepthMeters)))
        return MathResult::NonFinite;
    if (receiverDepthMeters < 0.0 || biasMeters < 0.0 ||
        (casterValid && casterDepthMeters < 0.0))
        return MathResult::OutOfRange;
    if (casterValid)
        visible = receiverDepthMeters - biasMeters <= casterDepthMeters;
    return MathResult::Success;
}

MathResult decodeSrgb8Reference(uint8_t encoded, double& linear) noexcept {
    const double value = static_cast<double>(encoded) / 255.0;
    linear = value <= kSrgbDecodeThreshold
                 ? value / kSrgbSlope
                 : std::pow((value + kSrgbOffset) / kSrgbScale,
                            kSrgbGamma);
    return finite(linear) ? MathResult::Success : MathResult::OutOfRange;
}

MathResult encodeSrgb8Reference(double linear, uint8_t& encoded) noexcept {
    encoded = 0;
    if (!finite(linear))
        return MathResult::NonFinite;
    if (linear < 0.0 || linear > 1.0)
        return MathResult::OutOfRange;
    const double value = linear <= kSrgbEncodeThreshold
                             ? kSrgbSlope * linear
                             : kSrgbScale *
                                       std::pow(linear, 1.0 / kSrgbGamma) -
                                   kSrgbOffset;
    const double quantized = std::floor(value * 255.0 + 0.5);
    if (!finite(quantized) || quantized < 0.0 || quantized > 255.0)
        return MathResult::OutOfRange;
    encoded = static_cast<uint8_t>(quantized);
    return MathResult::Success;
}

}  // namespace voodka::render::lighting
