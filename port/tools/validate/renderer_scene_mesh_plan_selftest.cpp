// Validate static P4/P8 mesh-group and material adapters emitted by NASM.
#include "../../engine/core/render/render_state.h"
#include "../../demo/voodka/render/demo_scene_ids.h"
#include "../../demo/voodka/render/demo_render_contract.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace {

struct ExpectedGroup {
    uint32_t id;
    uint32_t transformGroupId;
    uint32_t firstFace;
    uint32_t faceCount;
    uint32_t firstVertex;
    uint32_t vertexCount;
    uint32_t materialId;
    uint32_t uvKind;
    uint32_t flags;
};

struct ExpectedMaterial {
    uint32_t id;
    uint32_t textureSlot;
    int32_t indexOffset;
};

int fail(const char* message, uint32_t scene = 0) {
    std::fprintf(stderr, "renderer_contract.mesh_plan: %s (scene=%u)\n",
                 message, scene);
    return 1;
}

bool validatePlan(const VoodkaRenderSceneMeshPlanV1& plan,
                  uint32_t sceneId, uint32_t faceCount,
                  uint32_t vertexCount, const ExpectedGroup* expectedGroups,
                  uint32_t expectedGroupCount,
                  const ExpectedMaterial* expectedMaterials,
                  uint32_t expectedMaterialCount) {
    if (plan.struct_size != VK_RENDER_SCENE_MESH_PLAN_V1_SIZE ||
        plan.version != VK_RENDER_SCENE_MESH_PLAN_VERSION_1 ||
        plan.scene_id != sceneId || plan.group_count != expectedGroupCount ||
        plan.material_count != expectedMaterialCount ||
        plan.face_count != faceCount || plan.vertex_count != vertexCount ||
        plan.reserved != 0 || !plan.groups || !plan.materials)
        return false;

    uint32_t nextFace = 0;
    for (uint32_t i = 0; i < plan.group_count; ++i) {
        const VoodkaRenderMeshGroupV1& group = plan.groups[i];
        const ExpectedGroup& expected = expectedGroups[i];
        if (group.struct_size != VK_RENDER_MESH_GROUP_V1_SIZE ||
            group.version != VK_RENDER_MESH_GROUP_VERSION_1 ||
            group.group_id != expected.id ||
            group.transform_group_id != expected.transformGroupId ||
            group.first_face != nextFace ||
            group.first_face != expected.firstFace ||
            group.face_count != expected.faceCount || group.face_count == 0 ||
            group.first_vertex != expected.firstVertex ||
            group.vertex_count != expected.vertexCount ||
            group.vertex_count == 0 ||
            group.first_vertex > plan.vertex_count ||
            group.vertex_count > plan.vertex_count - group.first_vertex ||
            group.material_id != expected.materialId ||
            group.uv_kind != expected.uvKind ||
            group.uv_kind > VK_RENDER_MESH_UV_KIND_NORMAL_DERIVED ||
            group.flags != expected.flags ||
            (group.flags & ~VK_RENDER_MESH_GROUP_FLAG_BACKFACE_CULL) != 0 ||
            group.reserved != 0)
            return false;
        nextFace += group.face_count;
    }
    if (nextFace != plan.face_count)
        return false;

    for (uint32_t i = 0; i < plan.material_count; ++i) {
        const VoodkaRenderMeshMaterialV1& material = plan.materials[i];
        const ExpectedMaterial& expected = expectedMaterials[i];
        if (material.struct_size != VK_RENDER_MESH_MATERIAL_V1_SIZE ||
            material.version != VK_RENDER_MESH_MATERIAL_VERSION_1 ||
            material.material_id != expected.id ||
            material.texture_slot >= VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY ||
            material.texture_slot != expected.textureSlot ||
            material.shading_operation != VK_RENDER_MATERIAL_OP_INDEX_OFFSET ||
            material.sampler_filter != VK_RENDER_SAMPLER_FILTER_NEAREST ||
            material.wrap_u != VK_RENDER_WRAP_REPEAT ||
            material.wrap_v != VK_RENDER_WRAP_REPEAT || material.flags != 0 ||
            material.index_offset != expected.indexOffset ||
            material.reserved != 0)
            return false;
    }
    return true;
}

}  // namespace

int main() {
    static constexpr ExpectedGroup p4Groups[] = {
        {VK_RENDER_MESH_GROUP_P4_BASE_SHAPE,
         VK_RENDER_MESH_TRANSFORM_GROUP_STATIC, 0, 440, 0, 222,
         VK_RENDER_MESH_MATERIAL_P4_SW_BASE,
         VK_RENDER_MESH_UV_KIND_CON2_POSITION, 0},
        {VK_RENDER_MESH_GROUP_P4_AUXILIARY_PLATE,
         VK_RENDER_MESH_TRANSFORM_GROUP_P4_ANIMATED, 440, 144, 222, 81,
         VK_RENDER_MESH_MATERIAL_P4_V_TXR1,
         VK_RENDER_MESH_UV_KIND_CON2_POSITION,
         VK_RENDER_MESH_GROUP_FLAG_BACKFACE_CULL},
        {VK_RENDER_MESH_GROUP_P4_PLANE,
         VK_RENDER_MESH_TRANSFORM_GROUP_P4_ANIMATED, 584, 14, 222, 81,
         VK_RENDER_MESH_MATERIAL_P4_SW_PLANE,
         VK_RENDER_MESH_UV_KIND_PROJECTED_PLANE,
         VK_RENDER_MESH_GROUP_FLAG_BACKFACE_CULL},
        {VK_RENDER_MESH_GROUP_P4_CPU_DETAIL,
         VK_RENDER_MESH_TRANSFORM_GROUP_P4_ANIMATED, 598, 12, 303, 8,
         VK_RENDER_MESH_MATERIAL_P4_PROC,
         VK_RENDER_MESH_UV_KIND_CON2_POSITION,
         VK_RENDER_MESH_GROUP_FLAG_BACKFACE_CULL},
        {VK_RENDER_MESH_GROUP_P4_CHROME,
         VK_RENDER_MESH_TRANSFORM_GROUP_P4_ANIMATED, 610, 384, 311, 256,
         VK_RENDER_MESH_MATERIAL_P4_METAL,
         VK_RENDER_MESH_UV_KIND_NORMAL_DERIVED,
         VK_RENDER_MESH_GROUP_FLAG_BACKFACE_CULL},
    };
    static constexpr ExpectedMaterial p4Materials[] = {
        {VK_RENDER_MESH_MATERIAL_P4_SW_BASE, 0, 0},
        {VK_RENDER_MESH_MATERIAL_P4_V_TXR1, 1, 128},
        {VK_RENDER_MESH_MATERIAL_P4_SW_PLANE, 0, 64},
        {VK_RENDER_MESH_MATERIAL_P4_PROC, 2, 144},
        {VK_RENDER_MESH_MATERIAL_P4_METAL, 3, 192},
    };

    static constexpr ExpectedGroup p8Groups[] = {
        {VK_RENDER_MESH_GROUP_P8_UPPER_RING,
         VK_RENDER_MESH_TRANSFORM_GROUP_STATIC, 0, 40, 0, 40,
         VK_RENDER_MESH_MATERIAL_P8_SW_BASE,
         VK_RENDER_MESH_UV_KIND_CON2_POSITION, 0},
        {VK_RENDER_MESH_GROUP_P8_CAP_PLANE,
         VK_RENDER_MESH_TRANSFORM_GROUP_STATIC, 40, 16, 40, 33,
         VK_RENDER_MESH_MATERIAL_P8_SW_PLANE,
         VK_RENDER_MESH_UV_KIND_PROJECTED_PLANE,
         VK_RENDER_MESH_GROUP_FLAG_BACKFACE_CULL},
        {VK_RENDER_MESH_GROUP_P8_CAP_TRANSITION,
         VK_RENDER_MESH_TRANSFORM_GROUP_STATIC, 56, 32, 40, 33,
         VK_RENDER_MESH_MATERIAL_P8_SW_CAP,
         VK_RENDER_MESH_UV_KIND_CON2_POSITION,
         VK_RENDER_MESH_GROUP_FLAG_BACKFACE_CULL},
        {VK_RENDER_MESH_GROUP_P8_HERO_1,
         VK_RENDER_MESH_TRANSFORM_GROUP_P8_HERO_1, 88, 224, 73, 114,
         VK_RENDER_MESH_MATERIAL_P8_METAL,
         VK_RENDER_MESH_UV_KIND_NORMAL_DERIVED,
         VK_RENDER_MESH_GROUP_FLAG_BACKFACE_CULL},
        {VK_RENDER_MESH_GROUP_P8_HERO_2,
         VK_RENDER_MESH_TRANSFORM_GROUP_P8_HERO_2, 312, 256, 187, 128,
         VK_RENDER_MESH_MATERIAL_P8_METAL,
         VK_RENDER_MESH_UV_KIND_NORMAL_DERIVED,
         VK_RENDER_MESH_GROUP_FLAG_BACKFACE_CULL},
        {VK_RENDER_MESH_GROUP_P8_HERO_3,
         VK_RENDER_MESH_TRANSFORM_GROUP_P8_HERO_3, 568, 256, 315, 128,
         VK_RENDER_MESH_MATERIAL_P8_METAL,
         VK_RENDER_MESH_UV_KIND_NORMAL_DERIVED,
         VK_RENDER_MESH_GROUP_FLAG_BACKFACE_CULL},
        {VK_RENDER_MESH_GROUP_P8_LOWER_CLOSURE,
         VK_RENDER_MESH_TRANSFORM_GROUP_STATIC, 824, 40, 443, 40,
         VK_RENDER_MESH_MATERIAL_P8_SW_BASE,
         VK_RENDER_MESH_UV_KIND_CON2_POSITION, 0},
    };
    static constexpr ExpectedMaterial p8Materials[] = {
        {VK_RENDER_MESH_MATERIAL_P8_SW_BASE, 0, 0},
        {VK_RENDER_MESH_MATERIAL_P8_SW_PLANE, 0, 128},
        {VK_RENDER_MESH_MATERIAL_P8_SW_CAP, 0, 64},
        {VK_RENDER_MESH_MATERIAL_P8_METAL, 1, 192},
    };

    const VoodkaRenderSceneMeshPlanV1* p4 =
        vk_render_get_scene_mesh_plan_v1(VK_RENDER_SCENE_P4);
    const VoodkaRenderSceneMeshPlanV1* p8 =
        vk_render_get_scene_mesh_plan_v1(VK_RENDER_SCENE_P8);
    if (!p4 || !validatePlan(*p4, VK_RENDER_SCENE_P4, 994, 567, p4Groups,
                             sizeof(p4Groups) / sizeof(p4Groups[0]),
                             p4Materials,
                             sizeof(p4Materials) / sizeof(p4Materials[0])))
        return fail("P4 groups or materials differ from source contract",
                    VK_RENDER_SCENE_P4);
    if (!p8 || !validatePlan(*p8, VK_RENDER_SCENE_P8, 864, 483, p8Groups,
                             sizeof(p8Groups) / sizeof(p8Groups[0]),
                             p8Materials,
                             sizeof(p8Materials) / sizeof(p8Materials[0])))
        return fail("P8 groups or materials differ from source contract",
                    VK_RENDER_SCENE_P8);

    for (uint32_t scene = VK_RENDER_SCENE_P1; scene <= VK_RENDER_SCENE_P8;
         ++scene) {
        if (scene != VK_RENDER_SCENE_P4 && scene != VK_RENDER_SCENE_P8 &&
            vk_render_get_scene_mesh_plan_v1(scene) != nullptr)
            return fail("mesh plan exposed for a non-composite scene", scene);
    }
    if (vk_render_get_scene_mesh_plan_v1(0) != nullptr ||
        vk_render_get_scene_mesh_plan_v1(VK_RENDER_SCENE_P8 + 1) != nullptr)
        return fail("out-of-range scene ID returned a mesh plan");

    std::puts("renderer_contract.mesh_plan: P4/P8 group ranges, transform groups, UV policies and indexed materials passed");
    return 0;
}
