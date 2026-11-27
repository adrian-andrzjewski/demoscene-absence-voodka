#include "../../engine/core/water/water_types.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

extern "C" const uint32_t vk_water_types_abi_manifest[];

namespace {

#define ABI_OFFSET(type, field) static_cast<uint32_t>(offsetof(type, field))

std::vector<uint32_t> expectedManifest() {
    return {
        VK_WATER_FIELD_VIEW_V1_SIZE, VK_WATER_SOURCE_VIEW_V1_SIZE,
        VK_WATER_TARGET_VIEW_V1_SIZE, VK_WATER_PROFILE_V1_SIZE,
        VK_WATER_COMMAND_V1_SIZE, VK_WATER_SCENE_STATE_V1_SIZE,
        VK_WATER_ORACLE_ARGS_V1_SIZE,

        VK_WATER_FIELD_FORMAT_I16, VK_WATER_PIXEL_FORMAT_INDEX8,
        VK_WATER_BORDER_LEGACY_WRAP16, VK_WATER_BORDER_WRAP_MODULO_ASSET,
        VK_WATER_DOMAIN_SCREEN_RECT, VK_WATER_SHADING_EXACT_INDEX,
        VK_WATER_SCENE_P2, VK_WATER_SCENE_P5, VK_WATER_SCENE_P7,

        ABI_OFFSET(VoodkaWaterSceneStateV1, version),
        ABI_OFFSET(VoodkaWaterSceneStateV1, struct_size),
        ABI_OFFSET(VoodkaWaterSceneStateV1, scene_id),
        ABI_OFFSET(VoodkaWaterSceneStateV1, flags),
        ABI_OFFSET(VoodkaWaterSceneStateV1, page),
        ABI_OFFSET(VoodkaWaterSceneStateV1, drop_cursor),
        ABI_OFFSET(VoodkaWaterSceneStateV1, retrace_delta),
        ABI_OFFSET(VoodkaWaterSceneStateV1, reserved0),

        ABI_OFFSET(VoodkaWaterRippleOracleArgsV1, version),
        ABI_OFFSET(VoodkaWaterRippleOracleArgsV1, struct_size),
        ABI_OFFSET(VoodkaWaterRippleOracleArgsV1, profile_id),
        ABI_OFFSET(VoodkaWaterRippleOracleArgsV1, damping_shift),
        ABI_OFFSET(VoodkaWaterRippleOracleArgsV1, source_stride_bytes),
        ABI_OFFSET(VoodkaWaterRippleOracleArgsV1, reserved0),
        ABI_OFFSET(VoodkaWaterRippleOracleArgsV1, source_center),
        ABI_OFFSET(VoodkaWaterRippleOracleArgsV1, destination),

        ABI_OFFSET(VoodkaWaterFieldViewV1, version),
        ABI_OFFSET(VoodkaWaterFieldViewV1, struct_size),
        ABI_OFFSET(VoodkaWaterFieldViewV1, format),
        ABI_OFFSET(VoodkaWaterFieldViewV1, border_mode),
        ABI_OFFSET(VoodkaWaterFieldViewV1, width),
        ABI_OFFSET(VoodkaWaterFieldViewV1, height),
        ABI_OFFSET(VoodkaWaterFieldViewV1, row_stride_bytes),
        ABI_OFFSET(VoodkaWaterFieldViewV1, allocation_bytes),
        ABI_OFFSET(VoodkaWaterFieldViewV1, halo_cells),
        ABI_OFFSET(VoodkaWaterFieldViewV1, reserved0),
        ABI_OFFSET(VoodkaWaterFieldViewV1, identity),
        ABI_OFFSET(VoodkaWaterFieldViewV1, reserved1),
        ABI_OFFSET(VoodkaWaterFieldViewV1, samples),

        ABI_OFFSET(VoodkaWaterSourceViewV1, version),
        ABI_OFFSET(VoodkaWaterSourceViewV1, struct_size),
        ABI_OFFSET(VoodkaWaterSourceViewV1, pixel_format),
        ABI_OFFSET(VoodkaWaterSourceViewV1, address_mode),
        ABI_OFFSET(VoodkaWaterSourceViewV1, width),
        ABI_OFFSET(VoodkaWaterSourceViewV1, height),
        ABI_OFFSET(VoodkaWaterSourceViewV1, row_stride_bytes),
        ABI_OFFSET(VoodkaWaterSourceViewV1, allocation_bytes),
        ABI_OFFSET(VoodkaWaterSourceViewV1, pixels),
        ABI_OFFSET(VoodkaWaterSourceViewV1, palette_identity),
        ABI_OFFSET(VoodkaWaterSourceViewV1, palette_epoch),
        ABI_OFFSET(VoodkaWaterSourceViewV1, reserved0),

        ABI_OFFSET(VoodkaWaterTargetViewV1, version),
        ABI_OFFSET(VoodkaWaterTargetViewV1, struct_size),
        ABI_OFFSET(VoodkaWaterTargetViewV1, format),
        ABI_OFFSET(VoodkaWaterTargetViewV1, depth_policy),
        ABI_OFFSET(VoodkaWaterTargetViewV1, width),
        ABI_OFFSET(VoodkaWaterTargetViewV1, height),
        ABI_OFFSET(VoodkaWaterTargetViewV1, row_stride_bytes),
        ABI_OFFSET(VoodkaWaterTargetViewV1, allocation_bytes),
        ABI_OFFSET(VoodkaWaterTargetViewV1, pixels),
        ABI_OFFSET(VoodkaWaterTargetViewV1, reserved0),
        ABI_OFFSET(VoodkaWaterTargetViewV1, reserved1),

        ABI_OFFSET(VoodkaWaterEffectProfileV1, version),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, struct_size),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, scene_id),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, domain_kind),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, field_format),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, field_border),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, source_format),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, source_address),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, tick_policy),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, shading_tier),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, damping_shift),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, drop_map_id),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, field_width),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, field_height),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, source_width),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, source_height),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, field_stride_bytes),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, field_allocation_bytes),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, source_stride_bytes),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, source_allocation_bytes),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, target_width),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, target_height),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, target_depth_policy),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, flags),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, target_stride_bytes),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, target_allocation_bytes),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, displacement_scale),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, gradient_scale),
        ABI_OFFSET(VoodkaWaterEffectProfileV1, reserved0),

        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, version),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, struct_size),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, scene_id),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, profile_id),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, phase),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, domain_kind),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, tick_policy),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, shading_tier),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, depth_policy),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, reflection_mode),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, field_count),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, wave_count),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, flags),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, tick_delta),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, palette_epoch),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, clip_left),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, clip_top),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, clip_right),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, clip_bottom),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, reserved0),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, field),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, source),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, target),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, depth),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, reflection),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, refraction),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, palette),
        ABI_OFFSET(VoodkaWaterSurfaceCommandV1, reserved1),
    };
}

VoodkaWaterFieldViewV1 makeField(uint16_t width, uint16_t height,
                                 uint32_t stride, uint32_t allocation,
                                 uint16_t halo) {
    VoodkaWaterFieldViewV1 view{};
    view.version = VK_WATER_TYPES_VERSION_1;
    view.struct_size = VK_WATER_FIELD_VIEW_V1_SIZE;
    view.format = VK_WATER_FIELD_FORMAT_I16;
    view.border_mode = VK_WATER_BORDER_LEGACY_WRAP16;
    view.width = width;
    view.height = height;
    view.row_stride_bytes = stride;
    view.allocation_bytes = allocation;
    view.halo_cells = halo;
    return view;
}

VoodkaWaterSourceViewV1 makeSource(uint16_t width, uint16_t height,
                                   uint32_t stride, uint32_t allocation) {
    VoodkaWaterSourceViewV1 view{};
    view.version = VK_WATER_TYPES_VERSION_1;
    view.struct_size = VK_WATER_SOURCE_VIEW_V1_SIZE;
    view.pixel_format = VK_WATER_PIXEL_FORMAT_INDEX8;
    view.address_mode = VK_WATER_BORDER_WRAP_MODULO_ASSET;
    view.width = width;
    view.height = height;
    view.row_stride_bytes = stride;
    view.allocation_bytes = allocation;
    return view;
}

VoodkaWaterTargetViewV1 makeTarget(uint16_t width, uint16_t height,
                                   uint32_t stride, uint32_t allocation) {
    VoodkaWaterTargetViewV1 view{};
    view.version = VK_WATER_TYPES_VERSION_1;
    view.struct_size = VK_WATER_TARGET_VIEW_V1_SIZE;
    view.format = VK_WATER_PIXEL_FORMAT_INDEX8;
    view.depth_policy = VK_WATER_DEPTH_NONE;
    view.width = width;
    view.height = height;
    view.row_stride_bytes = stride;
    view.allocation_bytes = allocation;
    return view;
}

bool validField(const VoodkaWaterFieldViewV1& view) {
    if (view.version != VK_WATER_TYPES_VERSION_1 ||
        view.struct_size != VK_WATER_FIELD_VIEW_V1_SIZE ||
        view.row_stride_bytes < static_cast<uint32_t>(view.width) * 2u)
        return false;
    const uint64_t needed = static_cast<uint64_t>(view.height - 1) *
                                view.row_stride_bytes +
                            static_cast<uint64_t>(view.width) * 2u +
                            static_cast<uint64_t>(view.halo_cells) * 2u;
    return needed <= view.allocation_bytes;
}

bool validImage(const VoodkaWaterSourceViewV1& view) {
    if (view.version != VK_WATER_TYPES_VERSION_1 ||
        view.struct_size != VK_WATER_SOURCE_VIEW_V1_SIZE ||
        view.pixel_format != VK_WATER_PIXEL_FORMAT_INDEX8 ||
        view.row_stride_bytes < view.width)
        return false;
    return static_cast<uint64_t>(view.height - 1) * view.row_stride_bytes +
               view.width <=
           view.allocation_bytes;
}

bool validImage(const VoodkaWaterTargetViewV1& view) {
    if (view.version != VK_WATER_TYPES_VERSION_1 ||
        view.struct_size != VK_WATER_TARGET_VIEW_V1_SIZE ||
        view.format != VK_WATER_PIXEL_FORMAT_INDEX8 ||
        view.row_stride_bytes < view.width)
        return false;
    return static_cast<uint64_t>(view.height - 1) * view.row_stride_bytes +
               view.width <=
           view.allocation_bytes;
}

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.profile_bounds: %s\n", message);
    return condition;
}

}  // namespace

int main() {
    const std::vector<uint32_t> expected = expectedManifest();
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (!expect(vk_water_types_abi_manifest[i] == expected[i],
                    "C and NASM water ABI records differ"))
            return 1;
    }

    const VoodkaWaterFieldViewV1 p2Field = makeField(320, 200, 640, 128000, 0);
    const VoodkaWaterFieldViewV1 p5Field = makeField(128, 128, 256, 33024, 128);
    const VoodkaWaterFieldViewV1 p7Field = makeField(160, 100, 320, 32640, 320);
    if (!expect(validField(p2Field), "P2 field view exceeds its allocation")) return 1;
    if (!expect(validField(p5Field), "P5 field view exceeds its allocation")) return 1;
    if (!expect(validField(p7Field), "P7 field view exceeds its allocation")) return 1;

    const VoodkaWaterSourceViewV1 p2Source = makeSource(320, 200, 320, 64000);
    const VoodkaWaterSourceViewV1 p5Source = makeSource(128, 128, 128, 16384);
    const VoodkaWaterSourceViewV1 p7Source = makeSource(160, 100, 160, 16000);
    if (!expect(validImage(p2Source), "P2 source view exceeds its allocation")) return 1;
    if (!expect(validImage(p5Source), "P5 source view exceeds its allocation")) return 1;
    if (!expect(validImage(p7Source), "P7 source view exceeds its allocation")) return 1;

    const VoodkaWaterTargetViewV1 p2Target = makeTarget(320, 200, 320, 64000);
    const VoodkaWaterTargetViewV1 p5Target = makeTarget(256, 256, 256, 65536);
    const VoodkaWaterTargetViewV1 p7Target = makeTarget(320, 200, 320, 64000);
    if (!expect(validImage(p2Target), "P2 target view exceeds its allocation")) return 1;
    if (!expect(validImage(p5Target), "P5 target view exceeds its allocation")) return 1;
    if (!expect(validImage(p7Target), "P7 target view exceeds its allocation")) return 1;

    std::printf("water.profile_bounds: %u C/NASM size and offset values matched; "
                "P2/P5/P7 field, source, and target extents in range\n",
                static_cast<unsigned>(expected.size()));
    return 0;
}
