// Immutable adapters for the P4/P8 source-order mesh groups. The group and
// material arrays are emitted by the NASM scene includes, beside the exact
// con3 constants they describe. This query is metadata-only and is called at
// adapter/setup boundaries, never from the face or pixel loops.
#include "../demo/voodka/render/demo_render_contract.h"
#include "../demo/voodka/render/demo_scene_ids.h"

extern "C" {
extern const VoodkaRenderMeshGroupV1 vk_render_p4_mesh_groups_v1[];
extern const VoodkaRenderMeshMaterialV1 vk_render_p4_mesh_materials_v1[];
extern const VoodkaRenderMeshGroupV1 vk_render_p8_mesh_groups_v1[];
extern const VoodkaRenderMeshMaterialV1 vk_render_p8_mesh_materials_v1[];
}
namespace {

const VoodkaRenderSceneMeshPlanV1 kP4Plan = {
    VK_RENDER_SCENE_MESH_PLAN_V1_SIZE,
    VK_RENDER_SCENE_MESH_PLAN_VERSION_1,
    VK_RENDER_SCENE_P4,
    5,
    5,
    994,
    567,
    0,
    vk_render_p4_mesh_groups_v1,
    vk_render_p4_mesh_materials_v1,
};

const VoodkaRenderSceneMeshPlanV1 kP8Plan = {
    VK_RENDER_SCENE_MESH_PLAN_V1_SIZE,
    VK_RENDER_SCENE_MESH_PLAN_VERSION_1,
    VK_RENDER_SCENE_P8,
    7,
    4,
    864,
    483,
    0,
    vk_render_p8_mesh_groups_v1,
    vk_render_p8_mesh_materials_v1,
};

}  // namespace

extern "C" const VoodkaRenderSceneMeshPlanV1*
vk_render_get_scene_mesh_plan_v1(uint32_t scene_id) {
    switch (scene_id) {
        case VK_RENDER_SCENE_P4:
            return &kP4Plan;
        case VK_RENDER_SCENE_P8:
            return &kP8Plan;
        default:
            return nullptr;
    }
}
