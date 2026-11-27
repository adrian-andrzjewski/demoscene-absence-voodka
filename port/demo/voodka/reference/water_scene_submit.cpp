#include "water_scene_submit.h"
#include "../../platform/enhanced_renderer.h"
#include "../../engine/core/water/water_types.h"

#include <unordered_map>
#include <vector>

namespace {

std::unordered_map<uint32_t, std::vector<float>>& fieldPool() {
    static std::unordered_map<uint32_t, std::vector<float>> pool;
    return pool;
}

}  // namespace

extern "C" uint32_t vk_water_submit_scene_v1(
    const VoodkaWaterSceneSubmitV1* submit) {
    if (!vk_enhanced_renderer_tiled()) return 0;
    if (!submit || submit->version != VK_WATER_SCENE_SUBMIT_VERSION_1 ||
        submit->struct_size != VK_WATER_SCENE_SUBMIT_V1_SIZE ||
        submit->field_width == 0 || submit->field_height == 0 ||
        submit->field_stride_words < submit->field_width || !submit->worker ||
        !submit->field || !submit->source || !submit->palette || !submit->target)
        return 0;

    const uint32_t count = submit->field_width * submit->field_height;
    auto& buffer = fieldPool()[submit->scene_id];
    if (buffer.size() != count) buffer.assign(count, 0.0f);
    const auto* sourceField = reinterpret_cast<const int16_t*>(submit->field);
    for (uint32_t row = 0; row < submit->field_height; ++row) {
        for (uint32_t column = 0; column < submit->field_width; ++column)
            buffer[row * submit->field_width + column] =
                static_cast<float>(sourceField[row * submit->field_stride_words +
                                               column]) /
                8.0f;
    }

    VoodkaWaterSurfaceCommandV1 command{};
    command.version = VK_WATER_TYPES_VERSION_1;
    command.struct_size = VK_WATER_COMMAND_V1_SIZE;
    command.scene_id = static_cast<uint16_t>(submit->scene_id);
    command.domain_kind = submit->domain_kind;
    command.tick_policy = VK_WATER_TICK_FRAME;
    command.shading_tier = VK_WATER_SHADING_CORE;
    command.depth_policy = VK_WATER_DEPTH_TEST_NO_WRITE;
    command.reflection_mode = VK_WATER_REFLECTION_PLANAR_HALF;
    command.field_count = 1;
    command.flags = submit->flags;
    command.phase = static_cast<uint16_t>(submit->phase);
    command.tick_delta = static_cast<uint32_t>(submit->retrace_delta);
    command.palette_epoch =
        static_cast<uint32_t>(vk_enhanced_get_palette_epoch());
    command.clip_right = 320;
    command.clip_bottom = 200;
    command.field = buffer.data();
    command.source = reinterpret_cast<void*>(submit->source);
    command.target = reinterpret_cast<void*>(submit->target);
    command.palette = reinterpret_cast<void*>(submit->palette);
    return vk_enhanced_submit_water_v1(
        reinterpret_cast<VoodkaRenderWorkerContext*>(submit->worker), &command);
}
