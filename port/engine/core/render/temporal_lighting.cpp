#include "temporal_lighting.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace voodka::engine::render::temporal_lighting {
namespace {

constexpr float kMinimumNormalLengthSquared = 1.0e-12f;

bool finiteNonnegative(float value) noexcept {
    return std::isfinite(value) && value >= 0.0f;
}

bool validCurrent(const CurrentPixel& pixel) noexcept {
    if (pixel.valid != 1 || pixel.instance_id == 0 || pixel.primitive_id == 0 ||
        pixel.geometry_revision == 0 ||
        !finiteNonnegative(pixel.radiance_linear_rgb[0]) ||
        !finiteNonnegative(pixel.radiance_linear_rgb[1]) ||
        !finiteNonnegative(pixel.radiance_linear_rgb[2]) ||
        !std::isfinite(pixel.shadow_visibility) ||
        pixel.shadow_visibility < 0.0f || pixel.shadow_visibility > 1.0f ||
        !std::isfinite(pixel.view_depth_m) || pixel.view_depth_m <= 0.0f ||
        !std::isfinite(pixel.motion_to_previous_pixels[0]) ||
        !std::isfinite(pixel.motion_to_previous_pixels[1]))
        return false;
    const float nx = pixel.normal_world[0];
    const float ny = pixel.normal_world[1];
    const float nz = pixel.normal_world[2];
    const float lengthSquared = nx * nx + ny * ny + nz * nz;
    return std::isfinite(lengthSquared) &&
           lengthSquared > kMinimumNormalLengthSquared;
}

void normalizeNormal(const float input[3], float output[3]) noexcept {
    const float inverseLength =
        1.0f / std::sqrt(input[0] * input[0] + input[1] * input[1] +
                         input[2] * input[2]);
    output[0] = input[0] * inverseLength;
    output[1] = input[1] * inverseLength;
    output[2] = input[2] * inverseLength;
}

bool validHistory(const HistoryPixel& pixel) noexcept {
    return pixel.valid == 1 && pixel.age != 0 && pixel.instance_id != 0 &&
           pixel.primitive_id != 0 && pixel.geometry_revision != 0 &&
           finiteNonnegative(pixel.radiance_linear_rgb[0]) &&
           finiteNonnegative(pixel.radiance_linear_rgb[1]) &&
           finiteNonnegative(pixel.radiance_linear_rgb[2]) &&
           std::isfinite(pixel.shadow_visibility) &&
           pixel.shadow_visibility >= 0.0f &&
           pixel.shadow_visibility <= 1.0f &&
           std::isfinite(pixel.view_depth_m) && pixel.view_depth_m > 0.0f &&
           std::isfinite(pixel.normal_world[0]) &&
           std::isfinite(pixel.normal_world[1]) &&
           std::isfinite(pixel.normal_world[2]);
}

void writeCurrent(const CurrentPixel& input, uint16_t age,
                  ResolvedPixel& output, HistoryPixel& next) noexcept {
    for (size_t channel = 0; channel < 3; ++channel) {
        output.radiance_linear_rgb[channel] = input.radiance_linear_rgb[channel];
        next.radiance_linear_rgb[channel] = input.radiance_linear_rgb[channel];
    }
    output.shadow_visibility = input.shadow_visibility;
    next.shadow_visibility = input.shadow_visibility;
    next.view_depth_m = input.view_depth_m;
    normalizeNormal(input.normal_world, next.normal_world);
    next.instance_id = input.instance_id;
    next.primitive_id = input.primitive_id;
    next.geometry_revision = input.geometry_revision;
    next.age = age;
    next.valid = age == 0 ? 0 : 1;
    next.reserved = 0;
}

void writeInvalid(const CurrentPixel& input, ResolvedPixel& output,
                  HistoryPixel& next) noexcept {
    for (size_t channel = 0; channel < 3; ++channel)
        output.radiance_linear_rgb[channel] =
            finiteNonnegative(input.radiance_linear_rgb[channel])
                ? input.radiance_linear_rgb[channel] : 0.0f;
    output.shadow_visibility = std::isfinite(input.shadow_visibility)
        ? std::clamp(input.shadow_visibility, 0.0f, 1.0f)
        : 1.0f;
    next = {};
}

enum class HistoryLookup : uint8_t {
    Reusable,
    InvalidCurrent,
    MotionRejected,
    NoHistory,
    OutOfBounds,
    IdentityRejected,
    DepthRejected,
    NormalRejected,
};

HistoryLookup lookupHistory(const FrameContext& context,
                            const CurrentPixel& input, uint32_t x,
                            uint32_t y,
                            const HistoryPixel*& outputHistory) noexcept {
    outputHistory = nullptr;
    if (!context.valid || x >= context.key.width || y >= context.key.height ||
        !validCurrent(input))
        return HistoryLookup::InvalidCurrent;

    const float motionX = input.motion_to_previous_pixels[0];
    const float motionY = input.motion_to_previous_pixels[1];
    const float maximumMotion = context.settings.maximum_motion_pixels;
    const float motionMagnitudeSquared = motionX * motionX + motionY * motionY;
    if (!std::isfinite(motionMagnitudeSquared) ||
        motionMagnitudeSquared > maximumMotion * maximumMotion)
        return HistoryLookup::MotionRejected;

    if (context.history_valid == 0 || !context.previous)
        return HistoryLookup::NoHistory;

    const double previousX = static_cast<double>(x) + motionX;
    const double previousY = static_cast<double>(y) + motionY;
    if (!std::isfinite(previousX) || !std::isfinite(previousY) ||
        previousX < -0.5 || previousY < -0.5 ||
        previousX >= static_cast<double>(context.key.width) - 0.5 ||
        previousY >= static_cast<double>(context.key.height) - 0.5)
        return HistoryLookup::OutOfBounds;

    const uint32_t previousPixelX = static_cast<uint32_t>(
        std::floor(previousX + 0.5));
    const uint32_t previousPixelY = static_cast<uint32_t>(
        std::floor(previousY + 0.5));
    const size_t previousIndex =
        static_cast<size_t>(previousPixelY) * context.key.width +
        previousPixelX;
    if (previousIndex >= context.previous_count)
        return HistoryLookup::NoHistory;
    const HistoryPixel& old = context.previous[previousIndex];
    if (!validHistory(old) || old.instance_id != input.instance_id ||
        old.primitive_id != input.primitive_id ||
        old.geometry_revision != input.geometry_revision)
        return HistoryLookup::IdentityRejected;

    const float depthTolerance = std::max(
        context.settings.absolute_depth_tolerance_m,
        context.settings.relative_depth_tolerance * input.view_depth_m);
    if (std::abs(old.view_depth_m - input.view_depth_m) > depthTolerance)
        return HistoryLookup::DepthRejected;

    float currentNormal[3]{};
    normalizeNormal(input.normal_world, currentNormal);
    const float normalDot =
        old.normal_world[0] * currentNormal[0] +
        old.normal_world[1] * currentNormal[1] +
        old.normal_world[2] * currentNormal[2];
    if (!std::isfinite(normalDot) ||
        normalDot < context.settings.minimum_normal_dot)
        return HistoryLookup::NormalRejected;

    outputHistory = &old;
    return HistoryLookup::Reusable;
}

void processSample(const FrameContext& context, const CurrentPixel& input,
                   uint32_t x, uint32_t y, ResolvedPixel& output,
                   HistoryPixel& nextPixel, Stats& stats) noexcept {
    ++stats.samples;
    const HistoryPixel* old = nullptr;
    const HistoryLookup lookup =
        lookupHistory(context, input, x, y, old);
    if (lookup == HistoryLookup::InvalidCurrent) {
        writeInvalid(input, output, nextPixel);
        ++stats.invalid_current;
        return;
    }
    if (lookup == HistoryLookup::MotionRejected) {
        writeCurrent(input, 1, output, nextPixel);
        ++stats.motion_rejected;
        return;
    }
    if (lookup == HistoryLookup::NoHistory) {
        writeCurrent(input, 1, output, nextPixel);
        if (context.frame_key_changed) ++stats.frame_key_reset;
        return;
    }
    if (lookup == HistoryLookup::OutOfBounds) {
        writeCurrent(input, 1, output, nextPixel);
        ++stats.out_of_bounds;
        return;
    }
    if (lookup == HistoryLookup::IdentityRejected) {
        writeCurrent(input, 1, output, nextPixel);
        ++stats.identity_rejected;
        return;
    }
    if (lookup == HistoryLookup::DepthRejected) {
        writeCurrent(input, 1, output, nextPixel);
        ++stats.depth_rejected;
        return;
    }
    if (lookup == HistoryLookup::NormalRejected || !old) {
        writeCurrent(input, 1, output, nextPixel);
        ++stats.normal_rejected;
        return;
    }

    const float ageWeight = static_cast<float>(old->age) /
                            static_cast<float>(old->age + 1u);
    const float historyWeight = std::min(
        context.settings.maximum_history_weight, ageWeight);
    for (size_t channel = 0; channel < 3; ++channel) {
        output.radiance_linear_rgb[channel] =
            input.radiance_linear_rgb[channel] * (1.0f - historyWeight) +
            old->radiance_linear_rgb[channel] * historyWeight;
        nextPixel.radiance_linear_rgb[channel] =
            output.radiance_linear_rgb[channel];
    }
    output.shadow_visibility =
        input.shadow_visibility * (1.0f - historyWeight) +
        old->shadow_visibility * historyWeight;
    nextPixel.shadow_visibility = output.shadow_visibility;
    nextPixel.view_depth_m = input.view_depth_m;
    float currentNormal[3]{};
    normalizeNormal(input.normal_world, currentNormal);
    std::copy_n(currentNormal, 3, nextPixel.normal_world);
    nextPixel.instance_id = input.instance_id;
    nextPixel.primitive_id = input.primitive_id;
    nextPixel.geometry_revision = input.geometry_revision;
    nextPixel.age = static_cast<uint16_t>(std::min<uint32_t>(
        static_cast<uint32_t>(old->age) + 1u,
        context.settings.maximum_history_length));
    nextPixel.valid = 1;
    nextPixel.reserved = 0;
    ++stats.reused;
}

} // namespace

bool validateSettings(const Settings& settings) noexcept {
    return settings.maximum_history_length > 0 &&
           settings.maximum_history_length <= 64 &&
           std::isfinite(settings.maximum_history_weight) &&
           settings.maximum_history_weight >= 0.0f &&
           settings.maximum_history_weight < 1.0f &&
           std::isfinite(settings.absolute_depth_tolerance_m) &&
           settings.absolute_depth_tolerance_m >= 0.0f &&
           std::isfinite(settings.relative_depth_tolerance) &&
           settings.relative_depth_tolerance >= 0.0f &&
           settings.relative_depth_tolerance < 1.0f &&
           std::isfinite(settings.minimum_normal_dot) &&
           settings.minimum_normal_dot >= -1.0f &&
           settings.minimum_normal_dot <= 1.0f &&
           std::isfinite(settings.maximum_motion_pixels) &&
           settings.maximum_motion_pixels > 0.0f;
}

bool requiredHistoryBytes(uint32_t width, uint32_t height,
                          size_t& outputBytes) noexcept {
    outputBytes = 0;
    if (width == 0 || height == 0 ||
        static_cast<size_t>(width) >
            std::numeric_limits<size_t>::max() / height)
        return false;
    const size_t sampleCount = static_cast<size_t>(width) * height;
    if (sampleCount > std::numeric_limits<size_t>::max() /
                          (2 * sizeof(HistoryPixel)))
        return false;
    outputBytes = sampleCount * 2 * sizeof(HistoryPixel);
    return true;
}

bool sameFrameKey(const FrameKey& first, const FrameKey& second) noexcept {
    return first.width == second.width && first.height == second.height &&
           first.scene_revision == second.scene_revision &&
           first.material_revision == second.material_revision &&
           first.lighting_revision == second.lighting_revision &&
           first.palette_revision == second.palette_revision &&
           first.environment_revision == second.environment_revision &&
           first.caller_epoch == second.caller_epoch;
}

Result processRange(const CurrentPixel* current, size_t currentCount,
                    const HistoryPixel* previous, size_t previousCount,
                    const HistoryMetadata* previousMetadata,
                    const FrameKey& currentKey, const Settings& settings,
                    size_t begin, size_t end, ResolvedPixel* resolved,
                    size_t resolvedCount, HistoryPixel* next,
                    size_t nextCount, Stats& outputStats) noexcept {
    outputStats = {};
    if (!current || !resolved || !next || currentKey.width == 0 ||
        currentKey.height == 0 || begin > end || end > currentCount ||
        end > resolvedCount || end > nextCount ||
        (previous && end > previousCount))
        return Result::InvalidArgument;
    const size_t sampleCount =
        static_cast<size_t>(currentKey.width) * currentKey.height;
    if (currentCount < sampleCount || resolvedCount < sampleCount ||
        nextCount < sampleCount || (previous && previousCount < sampleCount))
        return Result::InvalidArgument;
    FrameContext context{};
    if (!prepareFrame(previous, previousCount, previousMetadata, currentKey,
                      settings, context))
        return Result::InvalidArgument;
    for (size_t index = begin; index < end; ++index) {
        const uint32_t x = static_cast<uint32_t>(index % currentKey.width);
        const uint32_t y = static_cast<uint32_t>(index / currentKey.width);
        processSample(context, current[index], x, y, resolved[index],
                      next[index], outputStats);
    }
    return Result::Success;
}

Result processPixel(const CurrentPixel& current,
                    const HistoryPixel* previous, size_t previousCount,
                    const HistoryMetadata* previousMetadata,
                    const FrameKey& currentKey, const Settings& settings,
                    uint32_t x, uint32_t y, ResolvedPixel& resolved,
                    HistoryPixel& next, Stats& outputStats) noexcept {
    outputStats = {};
    FrameContext context{};
    if (!prepareFrame(previous, previousCount, previousMetadata, currentKey,
                      settings, context) ||
        x >= currentKey.width || y >= currentKey.height)
        return Result::InvalidArgument;
    processSample(context, current, x, y, resolved, next, outputStats);
    return Result::Success;
}

bool prepareFrame(const HistoryPixel* previous, size_t previousCount,
                  const HistoryMetadata* previousMetadata,
                  const FrameKey& currentKey, const Settings& settings,
                  FrameContext& outputContext) noexcept {
    outputContext = {};
    size_t requiredBytes = 0;
    if (currentKey.width == 0 || currentKey.height == 0 ||
        !requiredHistoryBytes(currentKey.width, currentKey.height,
                              requiredBytes) ||
        !validateSettings(settings))
        return false;
    const size_t sampleCount =
        static_cast<size_t>(currentKey.width) * currentKey.height;
    if (previous && previousCount < sampleCount) return false;
    (void)requiredBytes;
    outputContext.previous = previous;
    outputContext.previous_count = previousCount;
    outputContext.previous_metadata = previousMetadata;
    outputContext.key = currentKey;
    outputContext.settings = settings;
    outputContext.history_valid = previous && previousMetadata &&
            previousMetadata->valid == 1 &&
            sameFrameKey(previousMetadata->key, currentKey)
        ? 1u : 0u;
    outputContext.frame_key_changed = previousMetadata &&
            previousMetadata->valid == 1 &&
            !sameFrameKey(previousMetadata->key, currentKey)
        ? 1u : 0u;
    outputContext.valid = 1;
    return true;
}

bool findReusableHistory(const FrameContext& context,
                         const CurrentPixel& current, uint32_t x,
                         uint32_t y,
                         const HistoryPixel*& outputHistory) noexcept {
    return lookupHistory(context, current, x, y, outputHistory) ==
           HistoryLookup::Reusable;
}

Result processPixelAccumulate(const FrameContext& context,
                              const CurrentPixel& current, uint32_t x,
                              uint32_t y, ResolvedPixel& resolved,
                              HistoryPixel& next,
                              Stats& accumulatedStats) noexcept {
    if (context.valid != 1 || x >= context.key.width ||
        y >= context.key.height)
        return Result::InvalidArgument;
    processSample(context, current, x, y, resolved, next,
                  accumulatedStats);
    return Result::Success;
}

} // namespace voodka::engine::render::temporal_lighting
