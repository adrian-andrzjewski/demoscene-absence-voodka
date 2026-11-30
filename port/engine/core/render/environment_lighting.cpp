#include "environment_lighting.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace voodka::render::lighting {
namespace {

constexpr double kTwoPi = 2.0 * kPi;
constexpr double kLongitudeOffset = 0.5;
constexpr uint32_t kSplitSumTableDimension = 64;
constexpr uint32_t kSplitSumIntegrationSamples = 128;
constexpr double kSplitSumMinimumViewCosine = 0.001;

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
Vec3 multiply(Vec3 value, double scalar) noexcept {
    return {value.x * scalar, value.y * scalar, value.z * scalar};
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

uint64_t requiredImageBytes(uint32_t width, uint32_t height,
                            uint32_t rowStrideBytes) noexcept {
    if (width == 0 || height == 0) return 0;
    const uint64_t minimumRow =
        static_cast<uint64_t>(width) * 3u * sizeof(float);
    if (rowStrideBytes < minimumRow) return 0;
    const uint64_t precedingRows =
        static_cast<uint64_t>(height - 1u) * rowStrideBytes;
    if (minimumRow > std::numeric_limits<uint64_t>::max() - precedingRows)
        return 0;
    return precedingRows + minimumRow;
}
bool finite(Rgbd value) noexcept {
    return std::isfinite(value.r) && std::isfinite(value.g) &&
           std::isfinite(value.b);
}
bool normalize(Vec3& value) noexcept {
    const double length = std::hypot(value.x, value.y, value.z);
    if (!(length > 0.0) || !std::isfinite(length)) return false;
    value = multiply(value, 1.0 / length);
    return finite(value);
}

bool validImage(const Rgb32fEnvironmentView& image) noexcept {
    if (!image.pixels || image.width == 0 || image.height == 0 ||
        image.width > kMaximumEnvironmentDimension ||
        image.height > kMaximumEnvironmentDimension ||
        image.row_stride_bytes % sizeof(float) != 0)
        return false;
    const uint64_t requiredBytes = requiredImageBytes(
        image.width, image.height, image.row_stride_bytes);
    const uintptr_t address = reinterpret_cast<uintptr_t>(image.pixels);
    return image.byte_length >= requiredBytes &&
        address % alignof(float) == 0 &&
        requiredBytes <= std::numeric_limits<uintptr_t>::max() - address;
}

bool validImage(const Rgb32fEnvironmentOutputView& image) noexcept {
    if (!image.pixels || image.width == 0 || image.height == 0 ||
        image.width > kMaximumEnvironmentDimension ||
        image.height > kMaximumEnvironmentDimension ||
        image.row_stride_bytes % sizeof(float) != 0)
        return false;
    const uint64_t requiredBytes = requiredImageBytes(
        image.width, image.height, image.row_stride_bytes);
    const uintptr_t address = reinterpret_cast<uintptr_t>(image.pixels);
    return image.byte_length >= requiredBytes &&
        address % alignof(float) == 0 &&
        requiredBytes <= std::numeric_limits<uintptr_t>::max() - address;
}

float readChannel(const Rgb32fEnvironmentView& image, uint32_t x,
                  uint32_t y, uint32_t channel) noexcept {
    const auto* row = reinterpret_cast<const uint8_t*>(image.pixels) +
        static_cast<size_t>(y) * image.row_stride_bytes;
    const auto* values = reinterpret_cast<const float*>(row);
    return values[static_cast<size_t>(x) * 3u + channel];
}

void writePixel(const Rgb32fEnvironmentOutputView& image, uint32_t x,
                uint32_t y, Rgbd value) noexcept {
    auto* row = reinterpret_cast<uint8_t*>(image.pixels) +
        static_cast<size_t>(y) * image.row_stride_bytes;
    auto* values = reinterpret_cast<float*>(row);
    const size_t offset = static_cast<size_t>(x) * 3u;
    values[offset] = static_cast<float>(value.r);
    values[offset + 1u] = static_cast<float>(value.g);
    values[offset + 2u] = static_cast<float>(value.b);
}

int64_t wrapX(int64_t x, uint32_t width) noexcept {
    const int64_t extent = static_cast<int64_t>(width);
    int64_t wrapped = x % extent;
    if (wrapped < 0) wrapped += extent;
    return wrapped;
}

Rgbd texel(const Rgb32fEnvironmentView& image, int64_t x,
           int64_t y) noexcept {
    const uint32_t wrappedY = static_cast<uint32_t>(
        std::clamp<int64_t>(y, 0, static_cast<int64_t>(image.height) - 1));
    const uint32_t wrappedX = static_cast<uint32_t>(
        wrapX(x, image.width));
    const Rgbd value{readChannel(image, wrappedX, wrappedY, 0),
                     readChannel(image, wrappedX, wrappedY, 1),
                     readChannel(image, wrappedX, wrappedY, 2)};
    return value;
}

MathResult sampleLatLong(const Rgb32fEnvironmentView& image, double u,
                         double v, Rgbd& output) noexcept {
    output = {};
    if (!validImage(image) || !std::isfinite(u) || !std::isfinite(v))
        return MathResult::OutOfRange;
    u -= std::floor(u);
    v = std::clamp(v, 0.0, 1.0);
    const double x = u * image.width - 0.5;
    const double y = v * image.height - 0.5;
    const double floorX = std::floor(x);
    const double floorY = std::floor(y);
    const int64_t x0 = static_cast<int64_t>(floorX);
    const int64_t y0 = static_cast<int64_t>(floorY);
    const double fractionX = x - floorX;
    const double fractionY = y - floorY;
    const Rgbd topLeft = texel(image, x0, y0);
    const Rgbd topRight = texel(image, x0 + 1, y0);
    const Rgbd bottomLeft = texel(image, x0, y0 + 1);
    const Rgbd bottomRight = texel(image, x0 + 1, y0 + 1);
    const auto interpolate = [fractionX, fractionY](double tl, double tr,
                                                      double bl, double br) {
        const double top = tl + (tr - tl) * fractionX;
        const double bottom = bl + (br - bl) * fractionX;
        return top + (bottom - top) * fractionY;
    };
    output = {interpolate(topLeft.r, topRight.r, bottomLeft.r,
                          bottomRight.r),
              interpolate(topLeft.g, topRight.g, bottomLeft.g,
                          bottomRight.g),
              interpolate(topLeft.b, topRight.b, bottomLeft.b,
                          bottomRight.b)};
    if (!finite(output)) {
        output = {};
        return MathResult::OutOfRange;
    }
    if (output.r < 0.0 || output.g < 0.0 || output.b < 0.0) {
        output = {};
        return MathResult::OutOfRange;
    }
    return MathResult::Success;
}

Vec3 latLongDirection(double u, double v) noexcept {
    const double latitude = kPi * v;
    const double longitude = kTwoPi * (u - kLongitudeOffset);
    const double sineLatitude = std::sin(latitude);
    return {sineLatitude * std::cos(longitude), std::cos(latitude),
            sineLatitude * std::sin(longitude)};
}

uint32_t reverseBits(uint32_t value) noexcept {
    value = (value << 16) | (value >> 16);
    value = ((value & 0x00ff00ffu) << 8) |
            ((value & 0xff00ff00u) >> 8);
    value = ((value & 0x0f0f0f0fu) << 4) |
            ((value & 0xf0f0f0f0u) >> 4);
    value = ((value & 0x33333333u) << 2) |
            ((value & 0xccccccccu) >> 2);
    value = ((value & 0x55555555u) << 1) |
            ((value & 0xaaaaaaaau) >> 1);
    return value;
}

Vec3 importanceSampleGgx(uint32_t sampleIndex, uint32_t sampleCount,
                         double alpha, Vec3 normal) noexcept {
    const double xiX = static_cast<double>(sampleIndex) / sampleCount;
    const double xiY = static_cast<double>(reverseBits(sampleIndex)) *
        (1.0 / 4294967296.0);
    const double alphaSquared = alpha * alpha;
    const double cosineTheta = std::sqrt(
        (1.0 - xiY) / (1.0 + (alphaSquared - 1.0) * xiY));
    const double sineTheta = std::sqrt(
        std::max(0.0, 1.0 - cosineTheta * cosineTheta));
    const double phi = kTwoPi * xiX;
    const Vec3 up = std::abs(normal.y) < 0.999
        ? Vec3{0.0, 1.0, 0.0} : Vec3{1.0, 0.0, 0.0};
    Vec3 tangent = cross(up, normal);
    if (!normalize(tangent)) return normal;
    const Vec3 bitangent = cross(normal, tangent);
    Vec3 halfway = add(
        add(multiply(tangent, std::cos(phi) * sineTheta),
            multiply(bitangent, std::sin(phi) * sineTheta)),
        multiply(normal, cosineTheta));
    if (!normalize(halfway)) return normal;
    return halfway;
}

bool imageRangesOverlap(const Rgb32fEnvironmentView& input,
                        const Rgb32fEnvironmentOutputView& output) noexcept {
    const uint64_t inputBytes = requiredImageBytes(
        input.width, input.height, input.row_stride_bytes);
    const uint64_t outputBytes = requiredImageBytes(
        output.width, output.height, output.row_stride_bytes);
    const uintptr_t inputBegin = reinterpret_cast<uintptr_t>(input.pixels);
    const uintptr_t outputBegin = reinterpret_cast<uintptr_t>(output.pixels);
    if (inputBytes == 0 || outputBytes == 0 ||
        inputBytes > std::numeric_limits<uintptr_t>::max() - inputBegin ||
        outputBytes > std::numeric_limits<uintptr_t>::max() - outputBegin)
        return true;
    const uintptr_t inputEnd = inputBegin +
        static_cast<uintptr_t>(inputBytes);
    const uintptr_t outputEnd = outputBegin +
        static_cast<uintptr_t>(outputBytes);
    return inputBegin < outputEnd && outputBegin < inputEnd;
}

bool imageRangesOverlap(const Rgb32fEnvironmentOutputView& first,
                        const Rgb32fEnvironmentOutputView& second) noexcept {
    const uint64_t firstBytes = requiredImageBytes(
        first.width, first.height, first.row_stride_bytes);
    const uint64_t secondBytes = requiredImageBytes(
        second.width, second.height, second.row_stride_bytes);
    const uintptr_t firstBegin = reinterpret_cast<uintptr_t>(first.pixels);
    const uintptr_t secondBegin = reinterpret_cast<uintptr_t>(second.pixels);
    if (firstBytes == 0 || secondBytes == 0 ||
        firstBytes > std::numeric_limits<uintptr_t>::max() - firstBegin ||
        secondBytes > std::numeric_limits<uintptr_t>::max() - secondBegin)
        return true;
    const uintptr_t firstEnd = firstBegin + static_cast<uintptr_t>(firstBytes);
    const uintptr_t secondEnd =
        secondBegin + static_cast<uintptr_t>(secondBytes);
    return firstBegin < secondEnd && secondBegin < firstEnd;
}

struct SplitSumCoefficients {
    float scale;
    float bias;
};

using SplitSumTable = std::array<SplitSumCoefficients,
    static_cast<size_t>(kSplitSumTableDimension) *
    kSplitSumTableDimension>;

SplitSumTable buildSplitSumTable() noexcept {
    SplitSumTable table{};
    constexpr double kViewCosineRange =
        1.0 - kSplitSumMinimumViewCosine;
    const Vec3 normal{0.0, 0.0, 1.0};
    for (uint32_t roughnessIndex = 0;
         roughnessIndex < kSplitSumTableDimension; ++roughnessIndex) {
        const double roughness = static_cast<double>(roughnessIndex) /
            (kSplitSumTableDimension - 1u);
        const double alpha = std::max(roughness * roughness,
                                      kMinimumGgxAlpha);
        for (uint32_t viewIndex = 0;
             viewIndex < kSplitSumTableDimension; ++viewIndex) {
            const double noV = kSplitSumMinimumViewCosine +
                kViewCosineRange * viewIndex /
                    (kSplitSumTableDimension - 1u);
            const Vec3 view{std::sqrt(std::max(0.0, 1.0 - noV * noV)),
                            0.0, noV};
            double scale = 0.0;
            double bias = 0.0;
            for (uint32_t sample = 0;
                 sample < kSplitSumIntegrationSamples; ++sample) {
                const Vec3 halfway = importanceSampleGgx(
                    sample, kSplitSumIntegrationSamples, alpha, normal);
                const double voH = std::max(0.0, dot(view, halfway));
                if (!(voH > 0.0)) continue;
                Vec3 light = subtract(
                    multiply(halfway, 2.0 * voH), view);
                if (!normalize(light)) continue;
                const double noL = std::max(light.z, 0.0);
                const double noH = std::max(halfway.z, 0.0);
                if (!(noL > 0.0) || !(noH > 0.0)) continue;
                const double alphaSquared = alpha * alpha;
                const double rootL = std::sqrt(
                    alphaSquared + (1.0 - alphaSquared) * noL * noL);
                const double rootV = std::sqrt(
                    alphaSquared + (1.0 - alphaSquared) * noV * noV);
                const double denominator = noL * rootV + noV * rootL;
                if (!(denominator > 0.0)) continue;
                const double geometry = 2.0 * noL * noV / denominator;
                const double visibility = geometry * voH /
                    (noH * noV);
                const double oneMinusVoH = 1.0 - voH;
                const double fresnelComplement = oneMinusVoH *
                    oneMinusVoH * oneMinusVoH * oneMinusVoH *
                    oneMinusVoH;
                scale += (1.0 - fresnelComplement) * visibility;
                bias += fresnelComplement * visibility;
            }
            const double reciprocalSamples =
                1.0 / kSplitSumIntegrationSamples;
            table[static_cast<size_t>(roughnessIndex) *
                      kSplitSumTableDimension + viewIndex] = {
                static_cast<float>(scale * reciprocalSamples),
                static_cast<float>(bias * reciprocalSamples)};
        }
    }
    return table;
}

const SplitSumTable& splitSumTable() noexcept {
    static const SplitSumTable table = buildSplitSumTable();
    return table;
}

}  // namespace

MathResult sampleEnvironmentLatLong(const Rgb32fEnvironmentView& image,
                                    Vec3d direction,
                                    Rgbd& output) noexcept {
    output = {};
    if (!validImage(image)) return MathResult::OutOfRange;
    Vec3 unit = toVec(direction);
    if (!finite(unit)) return MathResult::NonFinite;
    if (!normalize(unit)) return MathResult::DegenerateDirection;
    const double u = std::atan2(unit.z, unit.x) / kTwoPi +
                     kLongitudeOffset;
    const double v = std::acos(std::clamp(unit.y, -1.0, 1.0)) / kPi;
    return sampleLatLong(image, u, v, output);
}

MathResult projectEnvironmentToSh9(const Rgb32fEnvironmentView& image,
                                   Sh9Rgbd& output) noexcept {
    output = {};
    if (!validImage(image)) return MathResult::OutOfRange;
    double sums[9][3]{};
    double corrections[9][3]{};
    const double deltaLongitude = kTwoPi / image.width;
    for (uint32_t y = 0; y < image.height; ++y) {
        const double thetaTop = kPi * y / image.height;
        const double thetaBottom = kPi * (y + 1u) / image.height;
        const double solidAngle = deltaLongitude *
            (std::cos(thetaTop) - std::cos(thetaBottom));
        const double v = (static_cast<double>(y) + 0.5) / image.height;
        for (uint32_t x = 0; x < image.width; ++x) {
            const Rgbd radiance{readChannel(image, x, y, 0),
                                readChannel(image, x, y, 1),
                                readChannel(image, x, y, 2)};
            if (!finite(radiance)) return MathResult::NonFinite;
            if (radiance.r < 0.0 || radiance.g < 0.0 || radiance.b < 0.0)
                return MathResult::OutOfRange;
            const double u = (static_cast<double>(x) + 0.5) / image.width;
            const Vec3 direction = latLongDirection(u, v);
            std::array<double, 9> basis{};
            const MathResult basisResult = evaluateShBasis9(
                {direction.x, direction.y, direction.z}, basis);
            if (basisResult != MathResult::Success) return basisResult;
            const double channels[3]{radiance.r, radiance.g, radiance.b};
            for (size_t coefficient = 0; coefficient < basis.size();
                 ++coefficient) {
                for (size_t channel = 0; channel < 3; ++channel) {
                    const double term = channels[channel] *
                        basis[coefficient] * solidAngle -
                        corrections[coefficient][channel];
                    const double next = sums[coefficient][channel] + term;
                    corrections[coefficient][channel] =
                        (next - sums[coefficient][channel]) - term;
                    sums[coefficient][channel] = next;
                }
            }
        }
    }
    for (size_t coefficient = 0; coefficient < output.size(); ++coefficient)
        output[coefficient] = {sums[coefficient][0], sums[coefficient][1],
                               sums[coefficient][2]};
    return MathResult::Success;
}

MathResult prefilterEnvironmentGgx(
    const Rgb32fEnvironmentView& source,
    EnvironmentSpecularMipOutput* outputMips, size_t mipCount,
    uint32_t sampleCount) noexcept {
    if (!validImage(source) || !outputMips || mipCount < 2 ||
        mipCount > kMaximumEnvironmentMipCount ||
        sampleCount < kMinimumEnvironmentPrefilterSamples ||
        sampleCount > kMaximumEnvironmentPrefilterSamples)
        return MathResult::OutOfRange;
    for (size_t mip = 0; mip < mipCount; ++mip) {
        const EnvironmentSpecularMipOutput& target = outputMips[mip];
        if (!validImage(target.image) ||
            !std::isfinite(target.perceptual_roughness) ||
            target.perceptual_roughness < 0.0 ||
            target.perceptual_roughness > 1.0 ||
            imageRangesOverlap(source, target.image) ||
            (mip != 0 && imageRangesOverlap(
                outputMips[mip - 1u].image, target.image)) ||
            (mip != 0 &&
             (!(target.perceptual_roughness >
                outputMips[mip - 1u].perceptual_roughness) ||
              target.image.width > outputMips[mip - 1u].image.width ||
              target.image.height > outputMips[mip - 1u].image.height)))
            return MathResult::OutOfRange;
    }
    if (outputMips[0].perceptual_roughness != 0.0 ||
        outputMips[mipCount - 1u].perceptual_roughness != 1.0)
        return MathResult::OutOfRange;

    for (size_t mip = 0; mip < mipCount; ++mip) {
        const EnvironmentSpecularMipOutput& target = outputMips[mip];
        const double roughness = target.perceptual_roughness;
        const double alpha = std::max(roughness * roughness,
                                      kMinimumGgxAlpha);
        for (uint32_t y = 0; y < target.image.height; ++y) {
            for (uint32_t x = 0; x < target.image.width; ++x) {
                const double u =
                    (static_cast<double>(x) + 0.5) / target.image.width;
                const double v =
                    (static_cast<double>(y) + 0.5) / target.image.height;
                Vec3 normal = latLongDirection(u, v);
                if (!normalize(normal)) return MathResult::OutOfRange;
                if (roughness == 0.0) {
                    Rgbd sourceRadiance{};
                    const MathResult sampleResult = sampleLatLong(
                        source, u, v, sourceRadiance);
                    if (sampleResult != MathResult::Success)
                        return sampleResult;
                    writePixel(target.image, x, y, sourceRadiance);
                    continue;
                }

                double accumulated[3]{};
                double totalWeight = 0.0;
                for (uint32_t sample = 0; sample < sampleCount; ++sample) {
                    const Vec3 halfway = importanceSampleGgx(
                        sample, sampleCount, alpha, normal);
                    Vec3 lightDirection = subtract(
                        multiply(halfway, 2.0 * dot(normal, halfway)),
                        normal);
                    if (!normalize(lightDirection)) continue;
                    const double normalLight = std::max(
                        dot(normal, lightDirection), 0.0);
                    if (!(normalLight > 0.0)) continue;
                    Rgbd radiance{};
                    const MathResult sampleResult = sampleEnvironmentLatLong(
                        source, {lightDirection.x, lightDirection.y,
                                 lightDirection.z}, radiance);
                    if (sampleResult != MathResult::Success)
                        return sampleResult;
                    accumulated[0] += radiance.r * normalLight;
                    accumulated[1] += radiance.g * normalLight;
                    accumulated[2] += radiance.b * normalLight;
                    totalWeight += normalLight;
                }
                if (!(totalWeight > 0.0) || !std::isfinite(totalWeight))
                    return MathResult::OutOfRange;
                const Rgbd result{accumulated[0] / totalWeight,
                                  accumulated[1] / totalWeight,
                                  accumulated[2] / totalWeight};
                if (!finite(result) || result.r < 0.0 || result.g < 0.0 ||
                    result.b < 0.0 ||
                    result.r > std::numeric_limits<float>::max() ||
                    result.g > std::numeric_limits<float>::max() ||
                    result.b > std::numeric_limits<float>::max())
                    return MathResult::OutOfRange;
                writePixel(target.image, x, y, result);
            }
        }
    }
    return MathResult::Success;
}

MathResult selectEnvironmentMip(const double* roughnessValues,
                                size_t mipCount, double roughness,
                                EnvironmentMipSelection& output) noexcept {
    output = {};
    if (!roughnessValues || mipCount == 0 ||
        mipCount > kMaximumEnvironmentMipCount ||
        !std::isfinite(roughness))
        return MathResult::OutOfRange;
    if (roughness < 0.0 || roughness > 1.0)
        return MathResult::OutOfRange;
    double previous = -1.0;
    for (size_t index = 0; index < mipCount; ++index) {
        const double value = roughnessValues[index];
        if (!std::isfinite(value)) return MathResult::NonFinite;
        if (value < 0.0 || value > 1.0 || !(value > previous))
            return MathResult::OutOfRange;
        previous = value;
    }
    if (roughness <= roughnessValues[0]) {
        output = {0, 0, 0.0};
        return MathResult::Success;
    }
    if (roughness >= roughnessValues[mipCount - 1u]) {
        output = {mipCount - 1u, mipCount - 1u, 0.0};
        return MathResult::Success;
    }
    size_t lower = 0;
    size_t upper = mipCount - 1u;
    while (upper - lower > 1u) {
        const size_t middle = lower + (upper - lower) / 2u;
        if (roughnessValues[middle] <= roughness)
            lower = middle;
        else
            upper = middle;
    }
    const double interval = roughnessValues[upper] -
                           roughnessValues[lower];
    output = {lower, upper,
              (roughness - roughnessValues[lower]) / interval};
    return MathResult::Success;
}

void prewarmGgxSplitSumTable() noexcept {
    (void)splitSumTable();
}

MathResult evaluateGgxSplitSumBrdf(double normalViewCosine,
                                  double perceptualRoughness,
                                  double& outputScale,
                                  double& outputBias) noexcept {
    outputScale = 0.0;
    outputBias = 0.0;
    if (!std::isfinite(normalViewCosine) ||
        !std::isfinite(perceptualRoughness))
        return MathResult::NonFinite;
    if (normalViewCosine < 0.0 || normalViewCosine > 1.0 ||
        perceptualRoughness < 0.0 || perceptualRoughness > 1.0)
        return MathResult::OutOfRange;
    if (perceptualRoughness == 0.0) {
        outputScale = 1.0;
        return MathResult::Success;
    }
    const double noV = std::max(normalViewCosine,
                                kSplitSumMinimumViewCosine);
    const double viewCoordinate = (noV - kSplitSumMinimumViewCosine) /
        (1.0 - kSplitSumMinimumViewCosine) *
        (kSplitSumTableDimension - 1u);
    const double roughnessCoordinate = perceptualRoughness *
        (kSplitSumTableDimension - 1u);
    const uint32_t view0 = static_cast<uint32_t>(std::floor(viewCoordinate));
    const uint32_t roughness0 = static_cast<uint32_t>(
        std::floor(roughnessCoordinate));
    const uint32_t view1 = std::min(view0 + 1u,
                                    kSplitSumTableDimension - 1u);
    const uint32_t roughness1 = std::min(
        roughness0 + 1u, kSplitSumTableDimension - 1u);
    const double viewFraction = viewCoordinate - view0;
    const double roughnessFraction =
        roughnessCoordinate - roughness0;
    const SplitSumTable& table = splitSumTable();
    const auto sample = [&table](uint32_t roughnessIndex,
                                 uint32_t viewIndex) {
        return table[static_cast<size_t>(roughnessIndex) *
                         kSplitSumTableDimension + viewIndex];
    };
    const SplitSumCoefficients topLeft = sample(roughness0, view0);
    const SplitSumCoefficients topRight = sample(roughness0, view1);
    const SplitSumCoefficients bottomLeft = sample(roughness1, view0);
    const SplitSumCoefficients bottomRight = sample(roughness1, view1);
    const auto interpolate = [viewFraction, roughnessFraction](
                                 float tl, float tr, float bl, float br) {
        const double top = tl + (tr - tl) * viewFraction;
        const double bottom = bl + (br - bl) * viewFraction;
        return top + (bottom - top) * roughnessFraction;
    };
    outputScale = interpolate(topLeft.scale, topRight.scale,
                              bottomLeft.scale, bottomRight.scale);
    outputBias = interpolate(topLeft.bias, topRight.bias,
                             bottomLeft.bias, bottomRight.bias);
    if (!std::isfinite(outputScale) || !std::isfinite(outputBias)) {
        outputScale = 0.0;
        outputBias = 0.0;
        return MathResult::OutOfRange;
    }
    return MathResult::Success;
}

MathResult evaluateSpecularIblSplitSum(const Rgbd& prefilteredRadiance,
                                       const Rgbd& f0,
                                       double normalViewCosine,
                                       double perceptualRoughness,
                                       Rgbd& output) noexcept {
    output = {};
    if (!finite(prefilteredRadiance) || !finite(f0))
        return MathResult::NonFinite;
    if (prefilteredRadiance.r < 0.0 || prefilteredRadiance.g < 0.0 ||
        prefilteredRadiance.b < 0.0 || f0.r < 0.0 || f0.r > 1.0 ||
        f0.g < 0.0 || f0.g > 1.0 || f0.b < 0.0 || f0.b > 1.0)
        return MathResult::OutOfRange;
    double scale = 0.0;
    double bias = 0.0;
    const MathResult fitResult = evaluateGgxSplitSumBrdf(
        normalViewCosine, perceptualRoughness, scale, bias);
    if (fitResult != MathResult::Success) return fitResult;
    output = {prefilteredRadiance.r * (f0.r * scale + bias),
              prefilteredRadiance.g * (f0.g * scale + bias),
              prefilteredRadiance.b * (f0.b * scale + bias)};
    if (!finite(output) || output.r < 0.0 || output.g < 0.0 ||
        output.b < 0.0) {
        output = {};
        return MathResult::OutOfRange;
    }
    output.r = std::max(0.0, output.r);
    output.g = std::max(0.0, output.g);
    output.b = std::max(0.0, output.b);
    return MathResult::Success;
}

}  // namespace voodka::render::lighting
