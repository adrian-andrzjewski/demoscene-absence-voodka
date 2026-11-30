#include "enhanced_lighting_contract.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace {

constexpr double kMetersLimit =
    static_cast<double>(VK_ENHANCED_LIGHTING_MAX_WORLD_METERS);
constexpr double kRadiometricLimit =
    static_cast<double>(VK_ENHANCED_LIGHTING_MAX_RADIOMETRIC_VALUE);
constexpr double kEmissiveLimit =
    static_cast<double>(VK_ENHANCED_LIGHTING_MAX_EMISSIVE_FACTOR);
constexpr double kUvLimit =
    static_cast<double>(VK_ENHANCED_LIGHTING_MAX_ABS_UV);
constexpr double kUnitTolerance =
    static_cast<double>(VK_ENHANCED_LIGHTING_UNIT_VECTOR_TOLERANCE);
constexpr double kSlopeBiasLimit =
    static_cast<double>(VK_ENHANCED_LIGHTING_MAX_SLOPE_BIAS_SCALE);

bool finite(float value) {
    return std::isfinite(value);
}

template <std::size_t N>
bool finiteArray(const float (&values)[N]) {
    for (float value : values) {
        if (!finite(value))
            return false;
    }
    return true;
}

template <std::size_t N>
bool zeroArray(const float (&values)[N]) {
    for (float value : values) {
        if (value != 0.0f)
            return false;
    }
    return true;
}

template <std::size_t N>
bool zeroArray(const uint32_t (&values)[N]) {
    for (uint32_t value : values) {
        if (value != 0)
            return false;
    }
    return true;
}

bool within(float value, double minimum, double maximum) {
    return finite(value) && static_cast<double>(value) >= minimum &&
           static_cast<double>(value) <= maximum;
}

bool zeroVector(const float (&value)[3]) {
    return value[0] == 0.0f && value[1] == 0.0f && value[2] == 0.0f;
}

bool boundedPosition(const float (&position)[3]) {
    return finiteArray(position) && within(position[0], -kMetersLimit,
                                            kMetersLimit) &&
           within(position[1], -kMetersLimit, kMetersLimit) &&
           within(position[2], -kMetersLimit, kMetersLimit);
}

double dot3(const float (&a)[3], const float (&b)[3]) {
    return static_cast<double>(a[0]) * b[0] +
           static_cast<double>(a[1]) * b[1] +
           static_cast<double>(a[2]) * b[2];
}

bool unitVector(const float (&value)[3]) {
    if (!finiteArray(value))
        return false;
    const double lengthSquared = dot3(value, value);
    if (!(lengthSquared > 0.0) || !std::isfinite(lengthSquared))
        return false;
    return std::abs(std::sqrt(lengthSquared) - 1.0) <= kUnitTolerance;
}

bool byteRangeValid(const void* pointer, uint64_t requiredBytes,
                    uint32_t alignment) {
    if (!pointer || alignment == 0)
        return false;
    const uintptr_t address = reinterpret_cast<uintptr_t>(pointer);
    const uintptr_t maxAddress = std::numeric_limits<uintptr_t>::max();
    return address % alignment == 0 && requiredBytes <= maxAddress - address;
}

uint32_t validateArray(const void* pointer, uint64_t byteLength,
                       uint32_t count, uint32_t elementSize,
                       uint32_t alignment) {
    if (count == 0) {
        return pointer == nullptr && byteLength == 0
                   ? VK_ENHANCED_LIGHTING_VALID
                   : VK_ENHANCED_LIGHTING_INCONSISTENT;
    }
    if (!pointer)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    const uint64_t requiredBytes =
        static_cast<uint64_t>(count) * elementSize;
    if (byteLength < requiredBytes)
        return VK_ENHANCED_LIGHTING_BUFFER_TOO_SMALL;
    if (!byteRangeValid(pointer, requiredBytes, alignment))
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    return VK_ENHANCED_LIGHTING_VALID;
}

bool dataTextureAbsent(const VoodkaEnhancedDataTextureViewV1& texture) {
    return texture.struct_size == 0 && texture.version == 0 &&
        texture.pixels == nullptr && texture.byte_length == 0 &&
        texture.width == 0 && texture.height == 0 &&
        texture.row_stride_bytes == 0 && texture.format == 0 &&
        texture.wrap_u == 0 && texture.wrap_v == 0 && texture.filter == 0 &&
        zeroArray(texture.reserved);
}

uint32_t validateDataTexture(
    const VoodkaEnhancedDataTextureViewV1& texture,
    uint32_t expectedFormat, bool allowAbsent, bool* present) {
    if (present) *present = false;
    if (dataTextureAbsent(texture))
        return allowAbsent ? VK_ENHANCED_LIGHTING_VALID
                           : VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (texture.struct_size != sizeof(texture))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (texture.version != VK_ENHANCED_DATA_TEXTURE_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (!zeroArray(texture.reserved))
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if (texture.format != VK_ENHANCED_DATA_TEXTURE_R8 &&
        texture.format != VK_ENHANCED_DATA_TEXTURE_RGB8)
        return VK_ENHANCED_LIGHTING_INVALID_ENUM;
    if (expectedFormat != 0 && texture.format != expectedFormat)
        return VK_ENHANCED_LIGHTING_INCONSISTENT;
    if (texture.wrap_u > VK_ENHANCED_DATA_TEXTURE_CLAMP ||
        texture.wrap_v > VK_ENHANCED_DATA_TEXTURE_CLAMP ||
        texture.filter > VK_ENHANCED_DATA_TEXTURE_BILINEAR)
        return VK_ENHANCED_LIGHTING_INVALID_ENUM;
    if (!texture.pixels)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (texture.width == 0 || texture.height == 0 ||
        texture.width > VK_ENHANCED_DATA_TEXTURE_MAX_DIMENSION ||
        texture.height > VK_ENHANCED_DATA_TEXTURE_MAX_DIMENSION)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    const uint64_t bytesPerPixel = texture.format;
    const uint64_t minimumRow =
        static_cast<uint64_t>(texture.width) * bytesPerPixel;
    if (texture.row_stride_bytes < minimumRow)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    const uint64_t precedingRows =
        static_cast<uint64_t>(texture.height - 1u) *
        texture.row_stride_bytes;
    if (minimumRow > std::numeric_limits<uint64_t>::max() - precedingRows)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    const uint64_t requiredBytes = precedingRows + minimumRow;
    if (texture.byte_length < requiredBytes)
        return VK_ENHANCED_LIGHTING_BUFFER_TOO_SMALL;
    if (!byteRangeValid(texture.pixels, requiredBytes, 1))
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    if (present) *present = true;
    return VK_ENHANCED_LIGHTING_VALID;
}

uint32_t validateEnvironmentMip(
    const VoodkaEnhancedLightingEnvironmentMipV1& mip) {
    if (mip.struct_size != sizeof(mip))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (mip.version != VK_ENHANCED_LIGHTING_ENVIRONMENT_MIP_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (!zeroArray(mip.reserved))
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if (!finite(mip.perceptual_roughness))
        return VK_ENHANCED_LIGHTING_NON_FINITE;
    if (!within(mip.perceptual_roughness, 0.0, 1.0) || !mip.pixels ||
        mip.width == 0 || mip.height == 0 ||
        mip.width > VK_ENHANCED_DATA_TEXTURE_MAX_DIMENSION ||
        mip.height > VK_ENHANCED_DATA_TEXTURE_MAX_DIMENSION ||
        mip.row_stride_bytes % alignof(float) != 0)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    const uint64_t minimumRow =
        static_cast<uint64_t>(mip.width) * 3u * sizeof(float);
    if (mip.row_stride_bytes < minimumRow)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    const uint64_t precedingRows =
        static_cast<uint64_t>(mip.height - 1u) * mip.row_stride_bytes;
    if (minimumRow > std::numeric_limits<uint64_t>::max() - precedingRows)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    const uint64_t requiredBytes = precedingRows + minimumRow;
    if (mip.byte_length < requiredBytes)
        return VK_ENHANCED_LIGHTING_BUFFER_TOO_SMALL;
    if (!byteRangeValid(mip.pixels, requiredBytes, alignof(float)))
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    return VK_ENHANCED_LIGHTING_VALID;
}

}  // namespace

extern "C" uint32_t vk_enhanced_lighting_validate_depth_v1(
    const VoodkaEnhancedLightingDepthV1* depth) {
    if (!depth)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (depth->struct_size != sizeof(*depth))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (depth->version != VK_ENHANCED_LIGHTING_DEPTH_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (depth->flags != 0 || !zeroArray(depth->reserved))
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if ((depth->space != VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS &&
         depth->space != VK_ENHANCED_LIGHTING_DEPTH_LIGHT_VIEW_METERS) ||
        depth->compare !=
            VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID)
        return VK_ENHANCED_LIGHTING_INVALID_ENUM;
    if (!finite(depth->near_m) || !finite(depth->far_m) ||
        !finite(depth->constant_bias_m) ||
        !finite(depth->slope_bias_scale) || !finite(depth->max_bias_m))
        return VK_ENHANCED_LIGHTING_NON_FINITE;
    if (!(depth->near_m > 0.0f) ||
        depth->far_m > VK_ENHANCED_LIGHTING_MAX_WORLD_METERS ||
        depth->near_m > VK_ENHANCED_LIGHTING_MAX_WORLD_METERS ||
        !(depth->far_m > depth->near_m) ||
        depth->constant_bias_m < 0.0f || depth->max_bias_m < 0.0f ||
        depth->max_bias_m > VK_ENHANCED_LIGHTING_MAX_WORLD_METERS ||
        depth->constant_bias_m > depth->max_bias_m ||
        depth->slope_bias_scale < 0.0f ||
        depth->slope_bias_scale > VK_ENHANCED_LIGHTING_MAX_SLOPE_BIAS_SCALE)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    return VK_ENHANCED_LIGHTING_VALID;
}

extern "C" uint32_t vk_enhanced_lighting_validate_shadow_settings_v1(
    const VoodkaEnhancedShadowSettingsV1* settings) {
    if (!settings)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (settings->struct_size != sizeof(*settings))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (settings->version != VK_ENHANCED_SHADOW_SETTINGS_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (!zeroArray(settings->reserved))
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if (!within(settings->directional_padding_m, 0.000001,
                kMetersLimit) ||
        !within(settings->spot_near_m, 0.000001, kMetersLimit))
        return finite(settings->directional_padding_m) &&
                       finite(settings->spot_near_m)
                   ? VK_ENHANCED_LIGHTING_OUT_OF_RANGE
                   : VK_ENHANCED_LIGHTING_NON_FINITE;
    if (settings->map_width < VK_ENHANCED_SHADOW_MIN_MAP_DIMENSION ||
        settings->map_width > VK_ENHANCED_SHADOW_MAX_MAP_DIMENSION ||
        settings->map_height < VK_ENHANCED_SHADOW_MIN_MAP_DIMENSION ||
        settings->map_height > VK_ENHANCED_SHADOW_MAX_MAP_DIMENSION)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    return VK_ENHANCED_LIGHTING_VALID;
}

extern "C" uint32_t vk_enhanced_lighting_validate_shadow_settings_v2(
    const VoodkaEnhancedShadowSettingsV2* settings) {
    if (!settings)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (settings->struct_size != sizeof(*settings))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (settings->version != VK_ENHANCED_SHADOW_SETTINGS_VERSION_2)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (!zeroArray(settings->reserved))
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if (!finite(settings->cascade_split_lambda) ||
        !finite(settings->cascade_overlap_fraction) ||
        !finite(settings->directional_padding_m) ||
        !finite(settings->spot_near_m))
        return VK_ENHANCED_LIGHTING_NON_FINITE;
    if (settings->directional_cascade_count < 1 ||
        settings->directional_cascade_count > 4 ||
        settings->pcf_radius_texels > 1 ||
        !within(settings->cascade_split_lambda, 0.0, 1.0) ||
        !within(settings->cascade_overlap_fraction, 0.0, 0.25) ||
        !within(settings->directional_padding_m, 0.000001, kMetersLimit) ||
        !within(settings->spot_near_m, 0.000001, kMetersLimit) ||
        settings->map_width < VK_ENHANCED_SHADOW_MIN_MAP_DIMENSION ||
        settings->map_width > VK_ENHANCED_SHADOW_MAX_MAP_DIMENSION ||
        settings->map_height < VK_ENHANCED_SHADOW_MIN_MAP_DIMENSION ||
        settings->map_height > VK_ENHANCED_SHADOW_MAX_MAP_DIMENSION)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    return VK_ENHANCED_LIGHTING_VALID;
}

extern "C" uint32_t vk_enhanced_lighting_validate_ray_shadow_settings_v1(
    const VoodkaEnhancedRayShadowSettingsV1* settings) {
    if (!settings)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (settings->struct_size != sizeof(*settings))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (settings->version != VK_ENHANCED_RAY_SHADOW_SETTINGS_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (!zeroArray(settings->reserved))
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if (settings->enabled > 1)
        return VK_ENHANCED_LIGHTING_INVALID_ENUM;
    if ((settings->maximum_area_samples != 4u &&
         settings->maximum_area_samples != 8u &&
         settings->maximum_area_samples != 16u) ||
        settings->maximum_rays_per_tile >
            VK_ENHANCED_RAY_SHADOW_MAX_RAYS_PER_TILE ||
        (settings->enabled != 0 &&
         settings->maximum_rays_per_tile == 0) ||
        (settings->enabled == 0 && settings->maximum_rays_per_tile != 0))
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    return VK_ENHANCED_LIGHTING_VALID;
}

extern "C" uint32_t vk_enhanced_lighting_validate_environment_v1(
    const VoodkaEnhancedLightingEnvironmentV1* environment) {
    if (!environment)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (environment->struct_size != sizeof(*environment))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (environment->version != VK_ENHANCED_LIGHTING_ENVIRONMENT_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (environment->reserved0 != 0 || !zeroArray(environment->reserved))
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    constexpr uint32_t knownFlags =
        VK_ENHANCED_LIGHTING_ENVIRONMENT_DIFFUSE_SH9 |
        VK_ENHANCED_LIGHTING_ENVIRONMENT_SPECULAR_GGX;
    if ((environment->flags & ~knownFlags) != 0)
        return VK_ENHANCED_LIGHTING_INVALID_ENUM;

    for (const auto& coefficient : environment->diffuse_radiance_sh9_rgb) {
        for (float channel : coefficient) {
            if (!finite(channel)) return VK_ENHANCED_LIGHTING_NON_FINITE;
            if (std::abs(static_cast<double>(channel)) > kRadiometricLimit)
                return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
            if ((environment->flags &
                 VK_ENHANCED_LIGHTING_ENVIRONMENT_DIFFUSE_SH9) == 0 &&
                channel != 0.0f)
                return VK_ENHANCED_LIGHTING_INCONSISTENT;
        }
    }

    const bool hasSpecular = (environment->flags &
        VK_ENHANCED_LIGHTING_ENVIRONMENT_SPECULAR_GGX) != 0;
    const uint32_t arrayResult = validateArray(
        environment->specular_mips,
        environment->specular_mips_byte_length,
        environment->specular_mip_count,
        sizeof(VoodkaEnhancedLightingEnvironmentMipV1),
        alignof(VoodkaEnhancedLightingEnvironmentMipV1));
    if (arrayResult != VK_ENHANCED_LIGHTING_VALID) return arrayResult;
    if (hasSpecular) {
        if (environment->specular_mip_count < 2 ||
            environment->specular_mip_count >
                VK_ENHANCED_LIGHTING_ENVIRONMENT_MAX_MIPS)
            return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
        uint32_t previousWidth = std::numeric_limits<uint32_t>::max();
        uint32_t previousHeight = std::numeric_limits<uint32_t>::max();
        float previousRoughness = -1.0f;
        for (uint32_t index = 0;
             index < environment->specular_mip_count; ++index) {
            const VoodkaEnhancedLightingEnvironmentMipV1& mip =
                environment->specular_mips[index];
            const uint32_t result = validateEnvironmentMip(mip);
            if (result != VK_ENHANCED_LIGHTING_VALID) return result;
            if ((index == 0 && mip.perceptual_roughness != 0.0f) ||
                mip.perceptual_roughness <= previousRoughness ||
                mip.width > previousWidth || mip.height > previousHeight)
                return VK_ENHANCED_LIGHTING_INCONSISTENT;
            previousWidth = mip.width;
            previousHeight = mip.height;
            previousRoughness = mip.perceptual_roughness;
        }
        if (previousRoughness != 1.0f)
            return VK_ENHANCED_LIGHTING_INCONSISTENT;
    } else if (environment->specular_mip_count != 0 ||
               environment->specular_mips != nullptr ||
               environment->specular_mips_byte_length != 0) {
        return VK_ENHANCED_LIGHTING_INCONSISTENT;
    }
    return VK_ENHANCED_LIGHTING_VALID;
}

extern "C" uint32_t vk_enhanced_lighting_validate_occlusion_map_v1(
    const VoodkaEnhancedLightingOcclusionMapV1* map) {
    if (!map)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (map->struct_size != sizeof(*map))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (map->version != VK_ENHANCED_LIGHTING_OCCLUSION_MAP_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (!zeroArray(map->reserved))
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if (map->material_stable_id == 0)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    if (!finite(map->strength))
        return VK_ENHANCED_LIGHTING_NON_FINITE;
    if (!within(map->strength, 0.0, 1.0))
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    return validateDataTexture(map->texture, VK_ENHANCED_DATA_TEXTURE_R8,
                               false, nullptr);
}

extern "C" uint32_t vk_enhanced_lighting_validate_gtao_settings_v1(
    const VoodkaEnhancedLightingGtaoSettingsV1* settings) {
    if (!settings)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (settings->struct_size != sizeof(*settings))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (settings->version != VK_ENHANCED_LIGHTING_GTAO_SETTINGS_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (!zeroArray(settings->reserved))
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if (settings->enabled > 1)
        return VK_ENHANCED_LIGHTING_INVALID_ENUM;
    if (settings->enabled == 0) {
        return settings->sample_count == 0 && settings->radius_m == 0.0f &&
                       settings->intensity == 0.0f && settings->bias_m == 0.0f &&
                       settings->depth_sigma_m == 0.0f &&
                       settings->normal_power == 0.0f
                   ? VK_ENHANCED_LIGHTING_VALID
                   : VK_ENHANCED_LIGHTING_INCONSISTENT;
    }
    if (!finite(settings->radius_m) || !finite(settings->intensity) ||
        !finite(settings->bias_m) || !finite(settings->depth_sigma_m) ||
        !finite(settings->normal_power))
        return VK_ENHANCED_LIGHTING_NON_FINITE;
    if (settings->sample_count !=
            VK_ENHANCED_LIGHTING_GTAO_SAMPLE_COUNT_16 &&
        settings->sample_count !=
            VK_ENHANCED_LIGHTING_GTAO_SAMPLE_COUNT_32 &&
        settings->sample_count !=
            VK_ENHANCED_LIGHTING_GTAO_SAMPLE_COUNT_64)
        return VK_ENHANCED_LIGHTING_INVALID_ENUM;
    if (!within(settings->radius_m,
                VK_ENHANCED_LIGHTING_GTAO_MIN_RADIUS_M,
                VK_ENHANCED_LIGHTING_GTAO_MAX_RADIUS_M) ||
        !within(settings->intensity, 0.0,
                VK_ENHANCED_LIGHTING_GTAO_MAX_INTENSITY) ||
        !within(settings->bias_m, 0.0, settings->radius_m) ||
        !(settings->bias_m < settings->radius_m) ||
        !within(settings->depth_sigma_m, 0.0001,
                VK_ENHANCED_LIGHTING_GTAO_MAX_RADIUS_M * 2.0) ||
        !within(settings->normal_power, 1.0, 16.0))
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    return VK_ENHANCED_LIGHTING_VALID;
}

extern "C" uint32_t vk_enhanced_lighting_validate_temporal_settings_v1(
    const VoodkaEnhancedTemporalLightingSettingsV1* settings) {
    if (!settings)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (settings->struct_size != sizeof(*settings))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (settings->version != VK_ENHANCED_TEMPORAL_LIGHTING_SETTINGS_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (settings->reserved != 0)
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if (settings->enabled > 1)
        return VK_ENHANCED_LIGHTING_INVALID_ENUM;
    if (settings->enabled == 0) {
        return settings->maximum_history_length == 0 &&
                       settings->maximum_history_weight == 0.0f &&
                       settings->absolute_depth_tolerance_m == 0.0f &&
                       settings->relative_depth_tolerance == 0.0f &&
                       settings->minimum_normal_dot == 0.0f &&
                       settings->maximum_motion_pixels == 0.0f
                   ? VK_ENHANCED_LIGHTING_VALID
                   : VK_ENHANCED_LIGHTING_INCONSISTENT;
    }
    if (!finite(settings->maximum_history_weight) ||
        !finite(settings->absolute_depth_tolerance_m) ||
        !finite(settings->relative_depth_tolerance) ||
        !finite(settings->minimum_normal_dot) ||
        !finite(settings->maximum_motion_pixels))
        return VK_ENHANCED_LIGHTING_NON_FINITE;
    if (settings->maximum_history_length == 0 ||
        settings->maximum_history_length >
            VK_ENHANCED_TEMPORAL_MAX_HISTORY_LENGTH ||
        !within(settings->maximum_history_weight, 0.0, 1.0) ||
        settings->maximum_history_weight >= 1.0f ||
        !within(settings->absolute_depth_tolerance_m, 0.0,
                VK_ENHANCED_LIGHTING_MAX_WORLD_METERS) ||
        !within(settings->relative_depth_tolerance, 0.0, 1.0) ||
        settings->relative_depth_tolerance >= 1.0f ||
        !within(settings->minimum_normal_dot, -1.0, 1.0) ||
        !within(settings->maximum_motion_pixels, 0.001,
                VK_ENHANCED_TEMPORAL_MAX_MOTION_PIXELS))
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    return VK_ENHANCED_LIGHTING_VALID;
}

extern "C" uint32_t vk_enhanced_lighting_validate_temporal_motion_map_v1(
    const VoodkaEnhancedTemporalMotionMapV1* motionMap) {
    if (!motionMap)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (motionMap->struct_size != sizeof(*motionMap))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (motionMap->version != VK_ENHANCED_TEMPORAL_MOTION_MAP_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (motionMap->reserved != 0)
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if (!motionMap->pixels || motionMap->width == 0 ||
        motionMap->height == 0 ||
        motionMap->width > VK_ENHANCED_DATA_TEXTURE_MAX_DIMENSION ||
        motionMap->height > VK_ENHANCED_DATA_TEXTURE_MAX_DIMENSION)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    const uint64_t minimumStride =
        static_cast<uint64_t>(motionMap->width) *
        sizeof(VoodkaEnhancedTemporalMotionV1);
    if (motionMap->row_stride_bytes < minimumStride ||
        (motionMap->row_stride_bytes % alignof(float)) != 0)
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (motionMap->row_stride_bytes >
        std::numeric_limits<uint64_t>::max() / motionMap->height)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    const uint64_t requiredBytes =
        static_cast<uint64_t>(motionMap->row_stride_bytes) *
        motionMap->height;
    if (motionMap->byte_length < requiredBytes)
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    return VK_ENHANCED_LIGHTING_VALID;
}

extern "C" uint32_t vk_enhanced_lighting_validate_data_texture_v1(
    const VoodkaEnhancedDataTextureViewV1* texture,
    uint32_t expectedFormat) {
    if (!texture)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (expectedFormat != 0 && expectedFormat != VK_ENHANCED_DATA_TEXTURE_R8 &&
        expectedFormat != VK_ENHANCED_DATA_TEXTURE_RGB8)
        return VK_ENHANCED_LIGHTING_INVALID_ENUM;
    return validateDataTexture(*texture, expectedFormat, false, nullptr);
}

extern "C" uint32_t vk_enhanced_lighting_validate_surface_maps_v1(
    const VoodkaEnhancedLightingSurfaceMapsV1* maps) {
    if (!maps)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (maps->struct_size != sizeof(*maps))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (maps->version != VK_ENHANCED_SURFACE_MAPS_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (maps->flags != 0 || maps->reserved != 0)
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if (maps->material_stable_id == 0)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    if (!finite(maps->normal_strength) || !finite(maps->height_strength))
        return VK_ENHANCED_LIGHTING_NON_FINITE;
    if (!within(maps->normal_strength, 0.0,
                VK_ENHANCED_SURFACE_MAP_STRENGTH_MAX) ||
        !within(maps->height_strength, 0.0,
                VK_ENHANCED_SURFACE_MAP_STRENGTH_MAX))
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    bool hasNormal = false;
    bool hasHeight = false;
    uint32_t result = validateDataTexture(
        maps->normal_map, VK_ENHANCED_DATA_TEXTURE_RGB8, true, &hasNormal);
    if (result != VK_ENHANCED_LIGHTING_VALID) return result;
    result = validateDataTexture(
        maps->height_map, VK_ENHANCED_DATA_TEXTURE_R8, true, &hasHeight);
    if (result != VK_ENHANCED_LIGHTING_VALID) return result;
    if ((!hasNormal && maps->normal_strength != 0.0f) ||
        (hasNormal && !(maps->normal_strength > 0.0f)) ||
        (!hasHeight && maps->height_strength != 0.0f) ||
        (hasHeight && !(maps->height_strength > 0.0f)) ||
        (!hasNormal && !hasHeight))
        return VK_ENHANCED_LIGHTING_INCONSISTENT;
    return VK_ENHANCED_LIGHTING_VALID;
}

extern "C" uint32_t vk_enhanced_lighting_validate_material_v1(
    const VoodkaEnhancedLightingMaterialV1* material) {
    if (!material)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (material->struct_size != sizeof(*material))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (material->version != VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (material->flags != 0 || material->reserved0 != 0 ||
        material->reserved1 != 0 || !zeroArray(material->reserved))
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if ((material->shading_model !=
             VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS &&
         material->shading_model != VK_ENHANCED_LIGHTING_MODEL_UNLIT) ||
        material->alpha_mode < VK_ENHANCED_LIGHTING_ALPHA_OPAQUE ||
        material->alpha_mode > VK_ENHANCED_LIGHTING_ALPHA_BLEND ||
        material->cull_mode > VK_ENHANCED_LIGHTING_CULL_FRONT)
        return VK_ENHANCED_LIGHTING_INVALID_ENUM;
    if (material->stable_id == 0 || material->revision == 0)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    if (!finiteArray(material->base_color_linear_rgba) ||
        !finiteArray(material->emissive_linear_rgb) ||
        !finite(material->metallic_factor) ||
        !finite(material->roughness_factor) ||
        !finite(material->index_of_refraction) ||
        !finite(material->alpha_cutoff))
        return VK_ENHANCED_LIGHTING_NON_FINITE;
    for (float component : material->base_color_linear_rgba) {
        if (!within(component, 0.0, 1.0))
            return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    }
    for (float component : material->emissive_linear_rgb) {
        if (!within(component, 0.0, kEmissiveLimit))
            return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    }
    if (!within(material->metallic_factor, 0.0, 1.0) ||
        !within(material->roughness_factor, 0.0, 1.0) ||
        !within(material->index_of_refraction,
                VK_ENHANCED_LIGHTING_MIN_IOR,
                VK_ENHANCED_LIGHTING_MAX_IOR) ||
        !within(material->alpha_cutoff, 0.0, 1.0))
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    if ((material->alpha_mode == VK_ENHANCED_LIGHTING_ALPHA_OPAQUE &&
         (material->base_color_linear_rgba[3] != 1.0f ||
          material->alpha_cutoff != 0.0f)) ||
        (material->alpha_mode != VK_ENHANCED_LIGHTING_ALPHA_MASK &&
         material->alpha_cutoff != 0.0f))
        return VK_ENHANCED_LIGHTING_INCONSISTENT;
    return VK_ENHANCED_LIGHTING_VALID;
}

extern "C" uint32_t vk_enhanced_lighting_validate_light_v1(
    const VoodkaEnhancedLightingLightV1* light) {
    if (!light)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (light->struct_size != sizeof(*light))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (light->version != VK_ENHANCED_LIGHTING_LIGHT_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (light->flags != 0 || light->reserved0 != 0 || light->reserved1 != 0 ||
        !zeroArray(light->reserved))
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if (light->type < VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE ||
        light->type > VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE ||
        (light->mobility != VK_ENHANCED_LIGHTING_MOBILITY_STATIC &&
         light->mobility != VK_ENHANCED_LIGHTING_MOBILITY_DYNAMIC) ||
        light->casts_shadow > 1)
        return VK_ENHANCED_LIGHTING_INVALID_ENUM;
    if (light->stable_id == 0 || light->revision == 0)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    if (!finiteArray(light->position_world_m) ||
        !finiteArray(light->direction_world) ||
        !finiteArray(light->color_linear_rgb) ||
        !finite(light->radiometric_value) || !finite(light->range_m) ||
        !finite(light->source_radius_m) || !finite(light->inner_cone_cos) ||
        !finite(light->outer_cone_cos) || !finiteArray(light->axis_u_world) ||
        !finiteArray(light->axis_v_world) || !finiteArray(light->area_size_m))
        return VK_ENHANCED_LIGHTING_NON_FINITE;
    if (!boundedPosition(light->position_world_m))
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    for (float component : light->color_linear_rgb) {
        if (!within(component, 0.0, 1.0))
            return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    }
    if (!within(light->radiometric_value, 0.0, kRadiometricLimit) ||
        !within(light->range_m, 0.0, kMetersLimit) ||
        !within(light->source_radius_m, 0.0, kMetersLimit))
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;

    const bool noArea = zeroArray(light->axis_u_world) &&
                        zeroArray(light->axis_v_world) &&
                        zeroArray(light->area_size_m);
    const bool noCone = light->inner_cone_cos == 0.0f &&
                        light->outer_cone_cos == 0.0f;
    switch (light->type) {
        case VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE:
            if (!zeroVector(light->position_world_m) ||
                !zeroVector(light->direction_world) || light->casts_shadow ||
                light->range_m != 0.0f || light->source_radius_m != 0.0f ||
                !noCone || !noArea)
                return VK_ENHANCED_LIGHTING_INCONSISTENT;
            break;
        case VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL:
            if (!zeroVector(light->position_world_m) ||
                !unitVector(light->direction_world) || light->range_m != 0.0f ||
                light->source_radius_m != 0.0f || !noCone || !noArea)
                return VK_ENHANCED_LIGHTING_INCONSISTENT;
            break;
        case VK_ENHANCED_LIGHTING_LIGHT_POINT:
            if (!zeroVector(light->direction_world) ||
                !(light->source_radius_m > 0.0f) || !noCone || !noArea)
                return VK_ENHANCED_LIGHTING_INCONSISTENT;
            break;
        case VK_ENHANCED_LIGHTING_LIGHT_SPOT:
            if (!unitVector(light->direction_world) ||
                !(light->source_radius_m > 0.0f) ||
                !noArea)
                return VK_ENHANCED_LIGHTING_INCONSISTENT;
            if (!within(light->inner_cone_cos, -1.0, 1.0) ||
                !within(light->outer_cone_cos, -1.0, 1.0))
                return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
            if (!(light->inner_cone_cos > light->outer_cone_cos))
                return VK_ENHANCED_LIGHTING_INCONSISTENT;
            break;
        case VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE:
            if (!zeroVector(light->direction_world) ||
                light->range_m != 0.0f || light->source_radius_m != 0.0f ||
                !noCone || !unitVector(light->axis_u_world) ||
                !unitVector(light->axis_v_world) ||
                std::abs(dot3(light->axis_u_world, light->axis_v_world)) >
                    kUnitTolerance)
                return VK_ENHANCED_LIGHTING_INCONSISTENT;
            if (!within(light->area_size_m[0], 0.0, kMetersLimit) ||
                !within(light->area_size_m[1], 0.0, kMetersLimit) ||
                !(light->area_size_m[0] > 0.0f) ||
                !(light->area_size_m[1] > 0.0f))
                return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
            break;
        default:
            return VK_ENHANCED_LIGHTING_INVALID_ENUM;
    }
    return VK_ENHANCED_LIGHTING_VALID;
}

extern "C" uint32_t vk_enhanced_lighting_validate_vertex_v1(
    const VoodkaEnhancedLightingVertexV1* vertex) {
    if (!vertex)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (!finiteArray(vertex->position_world_m) ||
        !finiteArray(vertex->normal_world) ||
        !finiteArray(vertex->tangent_world_handedness) ||
        !finiteArray(vertex->uv0) || !finiteArray(vertex->uv1))
        return VK_ENHANCED_LIGHTING_NON_FINITE;
    if (!boundedPosition(vertex->position_world_m))
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    if (!unitVector(vertex->normal_world))
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    for (float value : vertex->uv0) {
        if (!within(value, -kUvLimit, kUvLimit))
            return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    }
    for (float value : vertex->uv1) {
        if (!within(value, -kUvLimit, kUvLimit))
            return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    }
    const float (&tangent)[4] = vertex->tangent_world_handedness;
    const bool missingTangent = tangent[0] == 0.0f && tangent[1] == 0.0f &&
                                tangent[2] == 0.0f && tangent[3] == 0.0f;
    if (missingTangent)
        return VK_ENHANCED_LIGHTING_VALID;
    if (tangent[3] != -1.0f && tangent[3] != 1.0f)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    const float tangentDirection[3] = {tangent[0], tangent[1], tangent[2]};
    if (!unitVector(tangentDirection) ||
        std::abs(dot3(vertex->normal_world, tangentDirection)) >
            kUnitTolerance)
        return VK_ENHANCED_LIGHTING_INCONSISTENT;
    return VK_ENHANCED_LIGHTING_VALID;
}

extern "C" uint32_t vk_enhanced_lighting_validate_triangle_v1(
    const VoodkaEnhancedLightingTriangleV1* triangle,
    uint32_t materialCount) {
    if (!triangle)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (triangle->struct_size != sizeof(*triangle))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (triangle->version != VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (triangle->flags != 0 || !zeroArray(triangle->reserved))
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if (materialCount == 0 || triangle->material_index >= materialCount ||
        triangle->instance_id == 0 || triangle->primitive_id == 0 ||
        triangle->geometry_revision == 0)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    for (const VoodkaEnhancedLightingVertexV1& vertex : triangle->vertex) {
        const uint32_t result = vk_enhanced_lighting_validate_vertex_v1(&vertex);
        if (result != VK_ENHANCED_LIGHTING_VALID)
            return result;
    }
    const bool hasTangent =
        triangle->vertex[0].tangent_world_handedness[3] != 0.0f;
    for (uint32_t i = 1; i < 3; ++i) {
        const bool vertexHasTangent =
            triangle->vertex[i].tangent_world_handedness[3] != 0.0f;
        if (hasTangent != vertexHasTangent)
            return VK_ENHANCED_LIGHTING_INCONSISTENT;
    }
    return VK_ENHANCED_LIGHTING_VALID;
}

extern "C" uint32_t vk_enhanced_lighting_validate_frame_v1(
    const VoodkaEnhancedLightingFrameV1* frame) {
    if (!frame)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (frame->struct_size != sizeof(*frame))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (frame->version != VK_ENHANCED_LIGHTING_FRAME_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (frame->coordinate_system !=
            VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD ||
        frame->world_unit != VK_ENHANCED_LIGHTING_WORLD_UNIT_METER ||
        frame->radiometry != VK_ENHANCED_LIGHTING_RADIOMETRY_SI)
        return VK_ENHANCED_LIGHTING_INVALID_ENUM;
    if (frame->flags != 0 || frame->reserved0 != 0 || frame->reserved1 != 0)
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if (frame->frame_id == 0 || frame->scene_revision == 0 ||
        frame->lighting_revision == 0)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    if (frame->light_count > VK_ENHANCED_LIGHTING_MAX_FRAME_LIGHTS)
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;

    uint32_t result = validateArray(
        frame->materials, frame->materials_byte_length, frame->material_count,
        VK_ENHANCED_LIGHTING_MATERIAL_V1_SIZE,
        static_cast<uint32_t>(alignof(VoodkaEnhancedLightingMaterialV1)));
    if (result != VK_ENHANCED_LIGHTING_VALID)
        return result;
    result = validateArray(frame->lights, frame->lights_byte_length,
                           frame->light_count,
                           VK_ENHANCED_LIGHTING_LIGHT_V1_SIZE,
                           static_cast<uint32_t>(
                               alignof(VoodkaEnhancedLightingLightV1)));
    if (result != VK_ENHANCED_LIGHTING_VALID)
        return result;

    result = vk_enhanced_lighting_validate_depth_v1(&frame->depth);
    if (result != VK_ENHANCED_LIGHTING_VALID)
        return result;
    for (uint32_t i = 0; i < frame->material_count; ++i) {
        result = vk_enhanced_lighting_validate_material_v1(
            frame->materials + i);
        if (result != VK_ENHANCED_LIGHTING_VALID)
            return result;
        if (i != 0 && frame->materials[i - 1].stable_id >=
                          frame->materials[i].stable_id)
            return VK_ENHANCED_LIGHTING_INCONSISTENT;
    }
    for (uint32_t i = 0; i < frame->light_count; ++i) {
        result = vk_enhanced_lighting_validate_light_v1(frame->lights + i);
        if (result != VK_ENHANCED_LIGHTING_VALID)
            return result;
        if (i != 0 && frame->lights[i - 1].stable_id >=
                          frame->lights[i].stable_id)
            return VK_ENHANCED_LIGHTING_INCONSISTENT;
    }
    return VK_ENHANCED_LIGHTING_VALID;
}

extern "C" uint32_t vk_enhanced_lighting_validate_resolve_v1(
    const VoodkaEnhancedLightingResolveV1* resolve) {
    if (!resolve)
        return VK_ENHANCED_LIGHTING_INVALID_ARGUMENT;
    if (resolve->struct_size != sizeof(*resolve))
        return VK_ENHANCED_LIGHTING_INVALID_SIZE;
    if (resolve->version != VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1)
        return VK_ENHANCED_LIGHTING_UNSUPPORTED_VERSION;
    if (resolve->reserved0 != 0 || !zeroArray(resolve->reserved))
        return VK_ENHANCED_LIGHTING_RESERVED_NONZERO;
    if (resolve->tone_map < VK_ENHANCED_LIGHTING_TONE_MAP_LINEAR_CLAMP ||
        resolve->tone_map > VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED)
        return VK_ENHANCED_LIGHTING_INVALID_ENUM;
    if (!finiteArray(resolve->camera_position_world_m) ||
        !finite(resolve->exposure_scale))
        return VK_ENHANCED_LIGHTING_NON_FINITE;
    if (!boundedPosition(resolve->camera_position_world_m) ||
        !within(resolve->exposure_scale,
                VK_ENHANCED_LIGHTING_MIN_EXPOSURE_SCALE,
                VK_ENHANCED_LIGHTING_MAX_EXPOSURE_SCALE))
        return VK_ENHANCED_LIGHTING_OUT_OF_RANGE;
    return VK_ENHANCED_LIGHTING_VALID;
}
