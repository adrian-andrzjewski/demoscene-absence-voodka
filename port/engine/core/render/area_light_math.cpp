#include "area_light_math.h"

#include "ltc_tables_data.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

namespace voodka::render::lighting {
namespace {

constexpr double kLtcUvMaximum = 63.0;
constexpr double kMinimumEdgeSine = 1.0e-12;
constexpr double kMinimumFrameLengthSquared = 1.0e-24;
constexpr double kSchlickHemisphericalAverage = 1.0 / 21.0;
constexpr double kAreaAxisOrthogonalityTolerance = 1.0e-3;
/* Positive-domain acos fit used by the fast polygon-edge integral. */
constexpr std::array<double, 4> kAcosPositivePolynomial{
    1.5707288, -0.2121144, 0.0742610, -0.0187293};

struct Vec3 {
    double x;
    double y;
    double z;
};

struct Texel {
    float matrix[4];
    float fresnelScale;
    float fresnelBias;
};
static_assert(sizeof(Texel) == 24);
static_assert(area_ltc::data::kTableTexelCount == 64u * 64u);

Vec3 toVec(Vec3d v) noexcept { return {v.x, v.y, v.z}; }
Vec3 add(Vec3 a, Vec3 b) noexcept {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
Vec3 subtract(Vec3 a, Vec3 b) noexcept {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
Vec3 multiply(Vec3 a, double value) noexcept {
    return {a.x * value, a.y * value, a.z * value};
}
double dot(Vec3 a, Vec3 b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
Vec3 cross(Vec3 a, Vec3 b) noexcept {
    return {a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x};
}
bool finite(Vec3 v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
bool finite(Vec3d v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) &&
           std::isfinite(v.z);
}
bool finite(Rgbd v) noexcept {
    return std::isfinite(v.r) && std::isfinite(v.g) && std::isfinite(v.b);
}
bool normalize(Vec3& value) noexcept {
    const double lengthSquared = dot(value, value);
    if (!(lengthSquared > kMinimumFrameLengthSquared) ||
        !std::isfinite(lengthSquared))
        return false;
    const double inverseLength = 1.0 / std::sqrt(lengthSquared);
    value = multiply(value, inverseLength);
    return finite(value);
}

float decodeHalf(uint16_t bits) noexcept {
    const bool negative = (bits & 0x8000u) != 0;
    const uint16_t exponent = static_cast<uint16_t>((bits >> 10) & 0x1fu);
    const uint16_t mantissa = static_cast<uint16_t>(bits & 0x03ffu);
    double magnitude = 0.0;
    if (exponent == 0) {
        magnitude = std::ldexp(static_cast<double>(mantissa), -24);
    } else if (exponent != 0x1fu) {
        magnitude = std::ldexp(1024.0 + mantissa,
                               static_cast<int>(exponent) - 25);
    } else {
        return std::numeric_limits<float>::quiet_NaN();
    }
    const double value = negative ? -magnitude : magnitude;
    return static_cast<float>(value);
}

const std::array<Texel, area_ltc::data::kTableTexelCount>& decodedTable() noexcept {
    static const std::array<Texel, area_ltc::data::kTableTexelCount> table = [] {
        std::array<Texel, area_ltc::data::kTableTexelCount> decoded{};
        for (size_t texel = 0; texel < decoded.size(); ++texel) {
            for (size_t channel = 0; channel < 4; ++channel) {
                decoded[texel].matrix[channel] = decodeHalf(
                    area_ltc::data::kMatrixHalf[texel * 4u + channel]);
            }
            decoded[texel].fresnelScale =
                decodeHalf(area_ltc::data::kAmplitudeHalf[texel * 2u]);
            decoded[texel].fresnelBias =
                decodeHalf(area_ltc::data::kAmplitudeHalf[texel * 2u + 1u]);
        }
        return decoded;
    }();
    return table;
}

Texel interpolate(const Texel& a, const Texel& b, const Texel& c,
                  const Texel& d, double x, double y) noexcept {
    Texel result{};
    const auto blend = [x, y](double aValue, double bValue,
                              double cValue, double dValue) {
        const double top = aValue + (bValue - aValue) * x;
        const double bottom = cValue + (dValue - cValue) * x;
        return top + (bottom - top) * y;
    };
    for (size_t channel = 0; channel < 4; ++channel)
        result.matrix[channel] = static_cast<float>(blend(
            a.matrix[channel], b.matrix[channel], c.matrix[channel],
            d.matrix[channel]));
    result.fresnelScale = static_cast<float>(blend(
        a.fresnelScale, b.fresnelScale, c.fresnelScale, d.fresnelScale));
    result.fresnelBias = static_cast<float>(blend(
        a.fresnelBias, b.fresnelBias, c.fresnelBias, d.fresnelBias));
    return result;
}

bool makeLightCorners(const RectangleAreaLight& light,
                      std::array<Vec3, 4>& corners) noexcept {
    Vec3 axisU = toVec(light.axis_u_world);
    Vec3 axisV = toVec(light.axis_v_world);
    if (!finite(axisU) || !finite(axisV) ||
        !normalize(axisU) || !normalize(axisV))
        return false;
    if (std::abs(dot(axisU, axisV)) > kAreaAxisOrthogonalityTolerance)
        return false;
    const Vec3 center = toVec(light.center_world_m);
    const Vec3 halfU = multiply(axisU, light.width_m * 0.5);
    const Vec3 halfV = multiply(axisV, light.height_m * 0.5);
    corners = {subtract(subtract(center, halfU), halfV),
               add(subtract(center, halfV), halfU),
               add(add(center, halfU), halfV),
               add(subtract(center, halfU), halfV)};
    return std::all_of(corners.begin(), corners.end(),
                       [](Vec3 p) { return finite(p); });
}

size_t clipToPositiveZ(const Vec3* input, size_t inputCount,
                       std::array<Vec3, 5>& output) noexcept {
    if (inputCount == 0 || inputCount > output.size()) return 0;
    size_t outputCount = 0;
    Vec3 previous = input[inputCount - 1u];
    bool previousInside = previous.z > 0.0;
    for (size_t index = 0; index < inputCount; ++index) {
        const Vec3 current = input[index];
        const bool currentInside = current.z > 0.0;
        if (currentInside != previousInside) {
            const double denominator = previous.z - current.z;
            if (denominator == 0.0 || outputCount >= output.size()) return 0;
            const double t = previous.z / denominator;
            output[outputCount++] = add(previous,
                multiply(subtract(current, previous), t));
        }
        if (currentInside) {
            if (outputCount >= output.size()) return 0;
            output[outputCount++] = current;
        }
        previous = current;
        previousInside = currentInside;
    }
    return outputCount;
}

double acosPositivePolynomial(double cosineMagnitude) noexcept {
    return
        ((kAcosPositivePolynomial[3] * cosineMagnitude +
          kAcosPositivePolynomial[2]) * cosineMagnitude +
         kAcosPositivePolynomial[1]) * cosineMagnitude +
        kAcosPositivePolynomial[0];
}

template <bool ApproximateEdges>
double integrateCosinePolygonImpl(const Vec3* input,
                                  size_t inputCount) noexcept {
    std::array<Vec3, 5> clipped{};
    const size_t count = clipToPositiveZ(input, inputCount, clipped);
    if (count < 3) return 0.0;
    for (size_t index = 0; index < count; ++index)
        if (!normalize(clipped[index])) return 0.0;
    double edgeSumZ = 0.0;
    for (size_t index = 0; index < count; ++index) {
        const Vec3 a = clipped[index];
        const Vec3 b = clipped[(index + 1u) % count];
        const double cosine = std::clamp(dot(a, b), -1.0, 1.0);
        const Vec3 edgeCross = cross(a, b);
        double thetaOverSine = 1.0;
        if constexpr (ApproximateEdges) {
            const double magnitude = std::abs(cosine);
            const double sqrtOnePlus = std::sqrt(1.0 + magnitude);
            if (cosine >= 0.0) {
                thetaOverSine =
                    acosPositivePolynomial(magnitude) / sqrtOnePlus;
            } else {
                const double sineSquared =
                    std::max(0.0, dot(edgeCross, edgeCross));
                if (sineSquared <=
                    kMinimumEdgeSine * kMinimumEdgeSine)
                    return 0.0;
                const double sqrtOneMinus = std::sqrt(1.0 - magnitude);
                const double acosCosineMagnitude =
                    sqrtOneMinus * acosPositivePolynomial(magnitude);
                const double angle = kPi - acosCosineMagnitude;
                const double sine = std::sqrt(sineSquared);
                thetaOverSine = angle / sine;
            }
        } else {
            const double sine = std::sqrt(
                std::max(0.0, dot(edgeCross, edgeCross)));
            if (sine > kMinimumEdgeSine)
                thetaOverSine = std::atan2(sine, cosine) / sine;
            else if (cosine < 0.0)
                return 0.0;
        }
        edgeSumZ += edgeCross.z * thetaOverSine;
    }
    return std::clamp(edgeSumZ / (2.0 * kPi), 0.0, 1.0);
}

double integrateCosinePolygon(const Vec3* input, size_t inputCount) noexcept {
    return integrateCosinePolygonImpl<true>(input, inputCount);
}

double integrateCosinePolygonReference(const Vec3* input,
                                       size_t inputCount) noexcept {
    return integrateCosinePolygonImpl<false>(input, inputCount);
}

bool makeShadingFrame(Vec3 normal, Vec3 view, Vec3& tangent,
                      Vec3& bitangent) noexcept {
    if (!normalize(normal) || !normalize(view)) return false;
    tangent = subtract(view, multiply(normal, dot(normal, view)));
    if (!normalize(tangent)) {
        const Vec3 reference = std::abs(normal.z) < 0.999
            ? Vec3{0.0, 0.0, 1.0}
            : Vec3{0.0, 1.0, 0.0};
        tangent = cross(reference, normal);
        if (!normalize(tangent)) return false;
    }
    bitangent = multiply(cross(normal, tangent), -1.0);
    return normalize(bitangent);
}

Vec3 transformLtcDirection(Vec3 worldDelta, Vec3 tangent, Vec3 bitangent,
                           Vec3 normal,
                           const LtcCoefficients& coefficients) noexcept {
    const double localX = dot(worldDelta, tangent);
    const double localY = dot(worldDelta, bitangent);
    const double localZ = dot(worldDelta, normal);
    const double (&m)[4] = coefficients.inverse_matrix;
    return {m[0] * localX + m[2] * localZ,
            localY,
            m[1] * localX + m[3] * localZ};
}

double fresnelSchlick(double f0, double cosine) noexcept {
    const double oneMinus = 1.0 - std::clamp(cosine, 0.0, 1.0);
    const double square = oneMinus * oneMinus;
    return f0 + (1.0 - f0) * square * square * oneMinus;
}

bool validLight(const RectangleAreaLight& light) noexcept {
    return finite(light.center_world_m) && finite(light.radiance) &&
        std::isfinite(light.width_m) && std::isfinite(light.height_m) &&
        light.width_m > 0.0 && light.height_m > 0.0 &&
        light.radiance.r >= 0.0 && light.radiance.g >= 0.0 &&
        light.radiance.b >= 0.0;
}

}  // namespace

void prewarmGgxLtcTable() noexcept {
    (void)decodedTable();
}

MathResult lookupGgxLtc(double perceptualRoughness, double normalViewCosine,
                        LtcCoefficients& output) noexcept {
    output = {};
    if (!std::isfinite(perceptualRoughness) ||
        !std::isfinite(normalViewCosine))
        return MathResult::NonFinite;
    if (perceptualRoughness < 0.0 || perceptualRoughness > 1.0 ||
        normalViewCosine < 0.0 || normalViewCosine > 1.0)
        return MathResult::OutOfRange;
    const double x = perceptualRoughness * kLtcUvMaximum;
    const double y = std::sqrt(1.0 - normalViewCosine) * kLtcUvMaximum;
    const uint32_t x0 = static_cast<uint32_t>(std::floor(x));
    const uint32_t y0 = static_cast<uint32_t>(std::floor(y));
    const uint32_t x1 = std::min(
        x0 + 1u, area_ltc::data::kTableSize - 1u);
    const uint32_t y1 = std::min(
        y0 + 1u, area_ltc::data::kTableSize - 1u);
    const double xBlend = x - x0;
    const double yBlend = y - y0;
    const auto& table = decodedTable();
    const Texel texel = interpolate(
        table[static_cast<size_t>(y0) * area_ltc::data::kTableSize + x0],
        table[static_cast<size_t>(y0) * area_ltc::data::kTableSize + x1],
        table[static_cast<size_t>(y1) * area_ltc::data::kTableSize + x0],
        table[static_cast<size_t>(y1) * area_ltc::data::kTableSize + x1],
        xBlend, yBlend);
    for (size_t channel = 0; channel < 4; ++channel) {
        output.inverse_matrix[channel] = texel.matrix[channel];
        if (!std::isfinite(output.inverse_matrix[channel]))
            return MathResult::NonFinite;
    }
    output.fresnel_scale = texel.fresnelScale;
    output.fresnel_bias = texel.fresnelBias;
    if (!std::isfinite(output.fresnel_scale) ||
        !std::isfinite(output.fresnel_bias))
        return MathResult::NonFinite;
    return MathResult::Success;
}

MathResult evaluateRectangleDiffuseFormFactor(
    Vec3d positionWorld, Vec3d normal,
    const RectangleAreaLight& light, double& output) noexcept {
    output = 0.0;
    if (!finite(positionWorld) || !finite(normal) || !validLight(light))
        return MathResult::NonFinite;
    Vec3 unitNormal = toVec(normal);
    if (!normalize(unitNormal)) return MathResult::DegenerateDirection;
    Vec3 tangent{};
    Vec3 bitangent{};
    if (!makeShadingFrame(unitNormal, unitNormal, tangent, bitangent))
        return MathResult::DegenerateDirection;
    std::array<Vec3, 4> corners{};
    if (!makeLightCorners(light, corners)) return MathResult::OutOfRange;
    Vec3 axisU = toVec(light.axis_u_world);
    Vec3 axisV = toVec(light.axis_v_world);
    normalize(axisU);
    normalize(axisV);
    const Vec3 lightNormal = cross(axisU, axisV);
    if (dot(lightNormal, subtract(toVec(positionWorld), toVec(light.center_world_m))) <= 0.0)
        return MathResult::Success;
    std::array<Vec3, 4> directions{};
    for (size_t index = 0; index < corners.size(); ++index) {
        const Vec3 worldDelta = subtract(corners[index], toVec(positionWorld));
        directions[index] = {dot(worldDelta, tangent),
                             dot(worldDelta, bitangent),
                             dot(worldDelta, unitNormal)};
    }
    output = integrateCosinePolygonReference(
        directions.data(), directions.size());
    return std::isfinite(output) ? MathResult::Success : MathResult::NonFinite;
}

template <bool ApproximateEdges>
MathResult evaluateRectangleGgxLtcImpl(
    const PreparedGgxMaterial& material, const Rgbd& baseColor,
    Vec3d positionInput, Vec3d normalInput, Vec3d viewInput,
    const RectangleAreaLight& light, Rgbd& output) noexcept {
    output = {};
    if (!finite(baseColor) || !finite(positionInput) ||
        !finite(normalInput) || !finite(viewInput) ||
        !validLight(light) || !std::isfinite(material.metallic) ||
        !std::isfinite(material.alpha) ||
        !std::isfinite(material.alpha_squared) ||
        !std::isfinite(material.dielectric_f0))
        return MathResult::NonFinite;
    if (baseColor.r < 0.0 || baseColor.r > 1.0 ||
        baseColor.g < 0.0 || baseColor.g > 1.0 ||
        baseColor.b < 0.0 || baseColor.b > 1.0 ||
        material.metallic < 0.0 || material.metallic > 1.0 ||
        !(material.alpha > 0.0) || material.alpha > 1.0 ||
        material.alpha_squared < 0.0 || material.alpha_squared > 1.0 ||
        material.dielectric_f0 < 0.0 ||
        material.dielectric_f0 > 1.0)
        return MathResult::OutOfRange;

    Vec3 normal = toVec(normalInput);
    Vec3 view = toVec(viewInput);
    if (!normalize(normal) || !normalize(view))
        return MathResult::DegenerateDirection;
    const double normalView = std::clamp(dot(normal, view), 0.0, 1.0);
    if (!(normalView > 0.0)) return MathResult::Success;

    std::array<Vec3, 4> corners{};
    if (!makeLightCorners(light, corners)) return MathResult::OutOfRange;
    Vec3 axisU = toVec(light.axis_u_world);
    Vec3 axisV = toVec(light.axis_v_world);
    normalize(axisU);
    normalize(axisV);
    if (dot(cross(axisU, axisV),
            subtract(toVec(positionInput), toVec(light.center_world_m))) <= 0.0)
        return MathResult::Success;
    const Vec3 position = toVec(positionInput);
    const double roughness = std::clamp(std::sqrt(material.alpha), 0.0, 1.0);
    LtcCoefficients coefficients{};
    const MathResult lookupResult = lookupGgxLtc(
        roughness, normalView, coefficients);
    if (lookupResult != MathResult::Success) return lookupResult;

    Vec3 tangent{};
    Vec3 bitangent{};
    if (!makeShadingFrame(normal, view, tangent, bitangent))
        return MathResult::DegenerateDirection;
    std::array<Vec3, 4> specularDirections{};
    std::array<Vec3, 4> diffuseDirections{};
    for (size_t index = 0; index < corners.size(); ++index) {
        const Vec3 worldDelta = subtract(corners[index], position);
        specularDirections[index] = transformLtcDirection(
            worldDelta, tangent, bitangent, normal, coefficients);
        diffuseDirections[index] = {
            dot(worldDelta, tangent), dot(worldDelta, bitangent),
            dot(worldDelta, normal)};
    }
    double specularIntegral = 0.0;
    double diffuseIntegral = 0.0;
    if constexpr (ApproximateEdges) {
        specularIntegral = integrateCosinePolygon(
            specularDirections.data(), specularDirections.size());
        diffuseIntegral = integrateCosinePolygon(
            diffuseDirections.data(), diffuseDirections.size());
    } else {
        specularIntegral = integrateCosinePolygonReference(
            specularDirections.data(), specularDirections.size());
        diffuseIntegral = integrateCosinePolygonReference(
            diffuseDirections.data(), diffuseDirections.size());
    }
    const double f0[3]{
        (1.0 - material.metallic) * material.dielectric_f0 +
            material.metallic * baseColor.r,
        (1.0 - material.metallic) * material.dielectric_f0 +
            material.metallic * baseColor.g,
        (1.0 - material.metallic) * material.dielectric_f0 +
            material.metallic * baseColor.b};
    const double colors[3]{baseColor.r, baseColor.g, baseColor.b};
    const double lightColors[3]{light.radiance.r, light.radiance.g,
                                light.radiance.b};
    double* outputChannels[3]{&output.r, &output.g, &output.b};
    for (size_t channel = 0; channel < 3; ++channel) {
        const double fView = fresnelSchlick(f0[channel], normalView);
        const double fHemi = f0[channel] +
            (1.0 - f0[channel]) * kSchlickHemisphericalAverage;
        const double diffuseWeight =
            (1.0 - material.metallic) * (1.0 - fView) * (1.0 - fHemi);
        const double specularWeight =
            f0[channel] * coefficients.fresnel_scale +
            (1.0 - f0[channel]) * coefficients.fresnel_bias;
        *outputChannels[channel] = lightColors[channel] * (
            colors[channel] * diffuseWeight * diffuseIntegral +
            specularWeight * specularIntegral);
    }
    return finite(output) ? MathResult::Success : MathResult::NonFinite;
}

MathResult evaluateRectangleGgxLtc(
    const PreparedGgxMaterial& material, const Rgbd& baseColorLinear,
    Vec3d positionWorld, Vec3d normal, Vec3d viewDirection,
    const RectangleAreaLight& light, Rgbd& output) noexcept {
    return evaluateRectangleGgxLtcImpl<true>(
        material, baseColorLinear, positionWorld, normal, viewDirection,
        light, output);
}

MathResult evaluateRectangleGgxLtcReference(
    const PreparedGgxMaterial& material, const Rgbd& baseColorLinear,
    Vec3d positionWorld, Vec3d normal, Vec3d viewDirection,
    const RectangleAreaLight& light, Rgbd& output) noexcept {
    return evaluateRectangleGgxLtcImpl<false>(
        material, baseColorLinear, positionWorld, normal, viewDirection,
        light, output);
}

}  // namespace voodka::render::lighting
