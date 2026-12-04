#include "enhanced_renderer_test_support.h"
#include "geometry_pipeline.h"
#include "scene_geometry_policy.h"
#include "engine_memory_abi.h"
#include "demo_render_contract.h"
#include "demo_compatibility_abi.h"
#include "area_light_math.h"
#include "lighting_math.h"
#include "surface_mapping_math.h"
#include "enhanced_shadow_map.h"
#include "../../demo/voodka/reference/scene_lighting_profiles.h"
#include "../../platform/enhanced_lighting_contract.h"
#include "../../engine/core/render/software_sprite_compositor.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace voodka::test::enhanced_renderer {
namespace {
namespace lighting = voodka::render::lighting;
namespace sceneLightingProfile =
    voodka::demo::reference::lighting_profile;
// BEGIN unchanged scene-depth test bodies
bool testFloatingSceneTransformAndCameraInput() {
    RendererStatsScope statsScope;
    setGrayPalette();
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0 &&
                   vk_enhanced_configure_aa_v1(&aaConfig) != 0 &&
                   vk_enhanced_configure(&config) != 0,
               "floating scene transform", "renderer configuration failed") ||
        !check(vk_enhanced_set_scene_input_mode_v1(
                   VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0 &&
                   vk_enhanced_set_scene_transform_mode_v1(
                       VK_ENHANCED_SCENE_TRANSFORM_MODE_FLOATING) != 0,
               "floating scene transform", "camera/floating mode was rejected"))
        return false;

    const std::array<int16_t, 6> positions{{100, 0, 10, 0, 100, 0}};
    const std::array<int16_t, 6> normals{{100, 0, 0, 0, 100, 0}};
    std::array<double, 6> cameraPositions{};
    std::array<double, 4> normalUv{};
    VoodkaEnhancedSceneTransformInputV1 transform{};
    transform.struct_size = sizeof(transform);
    transform.version = VK_ENHANCED_SCENE_TRANSFORM_VERSION_1;
    transform.scene_id = VK_RENDER_SCENE_P1;
    transform.vertex_count = 2;
    transform.source_stride_bytes = 3 * sizeof(int16_t);
    transform.flags = VK_ENHANCED_SCENE_TRANSFORM_FLAG_NORMAL_UV0;
    transform.source_positions = positions.data();
    transform.camera_positions = cameraPositions.data();
    transform.source_normals = normals.data();
    transform.normal_uv0 = normalUv.data();
    transform.object_angle[2] = 256;
    transform.translation_x = 0.25;
    transform.translation_y = 0.5;
    transform.translation_z = 0.125;
    transform.normal_uv_bias_u = 128.25;
    transform.normal_uv_bias_v = 108.5;
    if (!check(vk_enhanced_transform_scene_vertices_v1(&transform) != 0 &&
                   std::abs(cameraPositions[0] - 0.25) < 1.0e-10 &&
                   std::abs(cameraPositions[1] - 100.5) < 1.0e-10 &&
                   std::abs(cameraPositions[2] - 10.125) < 1.0e-10 &&
                   std::abs(cameraPositions[3] + 99.75) < 1.0e-10 &&
                   std::abs(cameraPositions[4] - 0.5) < 1.0e-10 &&
                   std::abs(normalUv[0] - 128.25) < 1.0e-10 &&
                   std::abs(normalUv[1] - 8.5) < 1.0e-10,
               "floating scene transform",
               "Euler pose, fractional translation, or normal UV precision changed"))
        return false;

    std::array<double, 6> cameraNormals{};
    VoodkaEnhancedSceneTransformInputV2 transformV2{};
    transformV2.struct_size = sizeof(transformV2);
    transformV2.version = VK_ENHANCED_SCENE_TRANSFORM_VERSION_2;
    transformV2.scene_id = transform.scene_id;
    transformV2.vertex_count = transform.vertex_count;
    transformV2.source_stride_bytes = transform.source_stride_bytes;
    transformV2.flags =
        VK_ENHANCED_SCENE_TRANSFORM_FLAG_NORMAL_UV0 |
        VK_ENHANCED_SCENE_TRANSFORM_FLAG_CAMERA_NORMALS;
    transformV2.source_positions = transform.source_positions;
    transformV2.camera_positions = transform.camera_positions;
    transformV2.source_normals = transform.source_normals;
    transformV2.normal_uv0 = transform.normal_uv0;
    std::copy(std::begin(transform.object_angle),
              std::end(transform.object_angle),
              std::begin(transformV2.object_angle));
    std::copy(std::begin(transform.camera_angle),
              std::end(transform.camera_angle),
              std::begin(transformV2.camera_angle));
    transformV2.translation_x = transform.translation_x;
    transformV2.translation_y = transform.translation_y;
    transformV2.translation_z = transform.translation_z;
    transformV2.normal_uv_bias_u = transform.normal_uv_bias_u;
    transformV2.normal_uv_bias_v = transform.normal_uv_bias_v;
    transformV2.camera_normals = cameraNormals.data();
    if (!check(vk_enhanced_transform_scene_vertices_v2(&transformV2) != 0 &&
                   std::abs(cameraNormals[0]) < 1.0e-10 &&
                   std::abs(cameraNormals[1] - 100.0) < 1.0e-10 &&
                   std::abs(cameraNormals[2]) < 1.0e-10 &&
                   std::abs(cameraNormals[3] + 100.0) < 1.0e-10 &&
                   std::abs(cameraNormals[4]) < 1.0e-10 &&
                   std::abs(cameraNormals[5]) < 1.0e-10 &&
                   normalUv[1] == 8.5,
               "camera-space smooth-normal transform",
               "camera normals did not use the position rotation while the UV convention stayed intact"))
        return false;

    const std::array<int16_t, 3> p4Position{{0, 0, 3666}};
    std::array<double, 3> p4Camera{};
    VoodkaEnhancedSceneTransformInputV1 p4Transform{};
    p4Transform.struct_size = sizeof(p4Transform);
    p4Transform.version = VK_ENHANCED_SCENE_TRANSFORM_VERSION_1;
    p4Transform.scene_id = VK_RENDER_SCENE_P4;
    p4Transform.vertex_count = 1;
    p4Transform.source_stride_bytes = 3 * sizeof(int16_t);
    p4Transform.source_positions = p4Position.data();
    p4Transform.camera_positions = p4Camera.data();
    p4Transform.object_angle[0] = 328;
    constexpr double kPi = 3.14159265358979323846;
    const double p4Sine = std::sin(328.0 * 2.0 * kPi / 1024.0);
    const uint32_t eulerScenes[]{VK_RENDER_SCENE_P1, VK_RENDER_SCENE_P3,
                                 VK_RENDER_SCENE_P4, VK_RENDER_SCENE_P8};
    for (uint32_t sceneId : eulerScenes) {
        p4Transform.scene_id = sceneId;
        if (!check(vk_enhanced_transform_scene_vertices_v1(&p4Transform) != 0 &&
                       p4Camera[1] < 0.0 &&
                       std::abs(p4Camera[1] + p4Sine * 3666.0) < 1.0,
                   "scene Euler matrix compatibility",
                   "the floating matrix does not match the source ob6 sign"))
            return false;
    }

    VoodkaEnhancedSceneTransformInputV1 invalidTransform = transform;
    invalidTransform.normal_uv0 = nullptr;
    if (!check(vk_enhanced_transform_scene_vertices_v1(
                   &invalidTransform) == 0,
               "floating scene transform validation",
               "unpaired normal and UV output pointers were accepted"))
        return false;

    VoodkaEnhancedSceneTransformInputV1 sceneAwareTransform = transform;
    if (!check(vk_enhanced_set_scene_transform_mode_v1(
                   VK_ENHANCED_SCENE_TRANSFORM_MODE_SCENE_AWARE) != 0 &&
                   vk_enhanced_transform_scene_vertices_v1(
                       &sceneAwareTransform) == 0,
               "scene-aware transform policy",
               "P1 did not retain its legacy transform route"))
        return false;
    sceneAwareTransform.scene_id = VK_RENDER_SCENE_P3;
    if (!check(vk_enhanced_transform_scene_vertices_v1(
                   &sceneAwareTransform) != 0,
               "scene-aware transform policy",
               "P3 did not retain the floating transform route"))
        return false;
    sceneAwareTransform.scene_id = VK_RENDER_SCENE_P4;
    transformV2.scene_id = VK_RENDER_SCENE_P4;
    if (!check(vk_enhanced_transform_scene_vertices_v1(
                   &sceneAwareTransform) != 0 &&
                   vk_enhanced_transform_scene_vertices_v2(
                       &transformV2) != 0,
               "scene-aware transform policy",
               "P4 did not retain the floating transform route"))
        return false;
    transformV2.scene_id = VK_RENDER_SCENE_P1;
    if (!check(vk_enhanced_transform_scene_vertices_v2(&transformV2) == 0,
               "scene-aware transform policy",
               "P1 V2 transform did not retain its legacy route"))
        return false;
    transformV2.scene_id = VK_RENDER_SCENE_P8;
    sceneAwareTransform.scene_id = VK_RENDER_SCENE_P8;
    if (!check(vk_enhanced_transform_scene_vertices_v1(
                   &sceneAwareTransform) == 0 &&
                   vk_enhanced_transform_scene_vertices_v2(&transformV2) == 0,
               "scene-aware transform policy",
               "P8 V1/V2 did not retain the legacy transform route"))
        return false;
    if (!check(vk_enhanced_set_scene_transform_mode_v1(
                   VK_ENHANCED_SCENE_TRANSFORM_MODE_FLOATING) != 0,
               "scene-aware transform policy",
               "floating mode was not restored"))
        return false;

    if (!check(vk_enhanced_set_scene_transform_mode_v1(
                   VK_ENHANCED_SCENE_TRANSFORM_MODE_LEGACY) != 0 &&
                   vk_enhanced_transform_scene_vertices_v1(&transform) == 0 &&
                   vk_enhanced_set_scene_transform_mode_v1(
                       VK_ENHANCED_SCENE_TRANSFORM_MODE_FLOATING) != 0,
               "floating scene transform compatibility",
               "legacy transform selection did not preserve the old route"))
        return false;

    Surface surface(5);
    const VoodkaEnhancedCameraProjectionV1 projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1,
        0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    if (!check(vk_enhanced_begin_scene_input_frame_v1(
                   &surface.frame, surface.worker.get(), &projection) == 2,
               "double camera input", "camera-space frame was not selected"))
        return false;

    std::vector<uint8_t> texture(256u * 200u, 37);
    VoodkaRenderMaterial material{};
    material.texture0 = texture.data();
    VoodkaRenderTriangle exactTriangle{};
    exactTriangle.material_index = 0;
    exactTriangle.flags = 1;
    VoodkaEnhancedCameraTriangleInputV2 input{};
    input.struct_size = sizeof(input);
    input.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
    input.vertex[0] = {-100.25, -40.25, 100.5, 31.25, 42.75,
                       0.0, 0.0};
    input.vertex[1] = {-20.25, -40.25, 100.5, 31.25, 42.75,
                       0.0, 0.0};
    input.vertex[2] = {-80.25, 39.75, 100.5, 31.25, 42.75,
                       0.0, 0.0};
    vk_enhanced_submit_camera_triangle_v2(
        surface.worker.get(), &exactTriangle, &material, &input);
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());

    VoodkaEnhancedRendererStats stats{};
    const bool statsRead = vk_enhanced_get_last_stats(&stats) != 0;
    VoodkaEnhancedDepthStatsV1 cameraDepthStats{};
    const bool cameraDepthStatsRead =
        vk_enhanced_get_last_depth_stats_v1(&cameraDepthStats) != 0;
    const bool rendered = statsRead && stats.primitive_count == 1 &&
        stats.fallback == 0 && surface.at(90, 80) == 37 &&
        surface.at(10, 10) == 5 && surface.guardsIntact() &&
        cameraDepthStatsRead && cameraDepthStats.frame_id == stats.frame_id &&
        cameraDepthStats.zbuffer_configured == 1 &&
        cameraDepthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
        cameraDepthStats.prepared_depth_test_primitives == 1 &&
        cameraDepthStats.effective_depth_test_primitives == 1;
    if (!check(rendered, "double camera input depth policy",
               "camera-space projected geometry did not enable effective depth testing"))
        return false;

    std::vector<uint8_t> nearTexture(256u * 200u, 180);
    std::vector<uint8_t> farTexture(256u * 200u, 60);
    const double farDepth = 200.5;
    const double nearDepth = 100.5;
    const double farScale = farDepth / nearDepth;
    const auto makeCameraTriangle = [](double depth, double xyScale) {
        VoodkaEnhancedCameraTriangleInputV2 camera{};
        camera.struct_size = sizeof(camera);
        camera.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
        camera.vertex[0] = {-30.0 * xyScale, -30.0 * xyScale, depth,
                            31.25, 42.75, 0.0, 0.0};
        camera.vertex[1] = { 30.0 * xyScale, -30.0 * xyScale, depth,
                            31.25, 42.75, 0.0, 0.0};
        camera.vertex[2] = {  0.0 * xyScale,  30.0 * xyScale, depth,
                            31.25, 42.75, 0.0, 0.0};
        return camera;
    };
    const auto nearCameraTriangle = makeCameraTriangle(nearDepth, 1.0);
    const auto farCameraTriangle = makeCameraTriangle(farDepth, farScale);
    VoodkaRenderMaterial nearMaterial{};
    nearMaterial.texture0 = nearTexture.data();
    VoodkaRenderMaterial farMaterial{};
    farMaterial.texture0 = farTexture.data();
    VoodkaRenderTriangle depthTriangle{};
    depthTriangle.material_index = 0;
    depthTriangle.flags = 1;
    const auto renderCameraDepthOrder = [&](bool nearFirst, Surface& target) {
        if (vk_enhanced_begin_scene_input_frame_v1(
                &target.frame, target.worker.get(), &projection) != 2)
            return false;
        const auto submitNear = [&]() {
            vk_enhanced_submit_camera_triangle_v2(
                target.worker.get(), &depthTriangle, &nearMaterial,
                &nearCameraTriangle);
        };
        const auto submitFar = [&]() {
            vk_enhanced_submit_camera_triangle_v2(
                target.worker.get(), &depthTriangle, &farMaterial,
                &farCameraTriangle);
        };
        if (nearFirst) {
            submitNear();
            submitFar();
        } else {
            submitFar();
            submitNear();
        }
        vk_enhanced_end_frame(&target.frame, target.worker.get());
        VoodkaEnhancedDepthStatsV1 depthStats{};
        VoodkaEnhancedRendererStats rendererStats{};
        const bool depthStatsRead =
            vk_enhanced_get_last_depth_stats_v1(&depthStats) != 0;
        const bool rendererStatsRead =
            vk_enhanced_get_last_stats(&rendererStats) != 0;
        const bool valid = depthStatsRead && rendererStatsRead &&
            depthStats.frame_id == rendererStats.frame_id &&
            depthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
            depthStats.prepared_depth_test_primitives == 2 &&
            depthStats.effective_depth_test_primitives == 2 &&
            rendererStats.fallback == 0 && target.guardsIntact();
        if (!valid) {
            std::fprintf(stderr,
                "[enhanced_renderer] camera-depth fixture nearFirst=%u depthRead=%u rendererRead=%u depthFrame=%llu rendererFrame=%llu status=%u prepared=%llu effective=%llu fallback=%llu primitives=%llu\n",
                nearFirst ? 1u : 0u, depthStatsRead ? 1u : 0u,
                rendererStatsRead ? 1u : 0u,
                static_cast<unsigned long long>(depthStats.frame_id),
                static_cast<unsigned long long>(rendererStats.frame_id),
                depthStats.status,
                static_cast<unsigned long long>(
                    depthStats.prepared_depth_test_primitives),
                static_cast<unsigned long long>(
                    depthStats.effective_depth_test_primitives),
                static_cast<unsigned long long>(rendererStats.fallback),
                static_cast<unsigned long long>(rendererStats.primitive_count));
        }
        return valid;
    };
    Surface nearThenFar(5), farThenNear(5);
    const bool nearThenFarRendered =
        renderCameraDepthOrder(true, nearThenFar);
    const bool farThenNearRendered =
        renderCameraDepthOrder(false, farThenNear);
    if (nearThenFar.at(160, 90) != 180 || farThenNear.at(160, 90) != 180)
        std::fprintf(stderr,
            "[enhanced_renderer] camera-depth fixture center indices nearThenFar=%u farThenNear=%u\n",
            nearThenFar.at(160, 90), farThenNear.at(160, 90));
    if (!check(nearThenFarRendered && farThenNearRendered &&
                   nearThenFar.at(160, 90) == 180 &&
                   farThenNear.at(160, 90) == 180,
               "camera-space depth ordering",
               "nearest projected surface depended on submission order"))
        return false;

    VoodkaEnhancedCameraTriangleInputV2 clippedDoubleInput{};
    clippedDoubleInput.struct_size = sizeof(clippedDoubleInput);
    clippedDoubleInput.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
    clippedDoubleInput.vertex[0] = {
        -0.125, -0.375, 0.5, 10.125, 20.875, 30.25, 40.625};
    clippedDoubleInput.vertex[1] = {
        30.125, -20.375, 100.5, 80.75, 30.125, 70.25, 10.5};
    clippedDoubleInput.vertex[2] = {
        0.25, 30.625, 100.5, 40.375, 90.875, 11.25, 100.75};
    Surface clippedDoubleSurface(5);
    if (!check(vk_enhanced_begin_scene_input_frame_v1(
                   &clippedDoubleSurface.frame,
                   clippedDoubleSurface.worker.get(), &projection) == 2,
               "double camera clipping",
               "fractional V2 clip fixture did not select camera input"))
        return false;
    vk_enhanced_submit_camera_triangle_v2(
        clippedDoubleSurface.worker.get(), &depthTriangle, &nearMaterial,
        &clippedDoubleInput);
    vk_enhanced_end_frame(&clippedDoubleSurface.frame,
                          clippedDoubleSurface.worker.get());
    VoodkaEnhancedRendererStats clippedDoubleStats{};
    VoodkaEnhancedDepthStatsV1 clippedDoubleDepthStats{};
    VoodkaEnhancedGeometryProfileV1 clippedDoubleGeometry{};
    const auto clippedDoublePixels = clippedDoubleSurface.logicalPixels();
    if (!check(vk_enhanced_get_last_stats(&clippedDoubleStats) != 0 &&
                   vk_enhanced_get_last_depth_stats_v1(
                       &clippedDoubleDepthStats) != 0 &&
                   vk_enhanced_get_last_geometry_profile_v1(
                       &clippedDoubleGeometry) != 0 &&
                   clippedDoubleStats.fallback == 0 &&
                   clippedDoubleDepthStats.status ==
                       VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
                   clippedDoubleDepthStats.effective_depth_test_primitives > 0 &&
                   clippedDoubleGeometry.clipped_triangles == 1 &&
                   clippedDoubleStats.covered_samples > 0 &&
                   std::any_of(clippedDoublePixels.begin(),
                               clippedDoublePixels.end(),
                               [](uint8_t value) { return value != 5; }) &&
                   clippedDoubleSurface.guardsIntact(),
               "double camera clipping",
               "fractional camera-space geometry failed near clipping or depth submission"))
        return false;

    const std::vector<uint8_t> zeroTexture(256u * 200u, 0);
    nearMaterial.texture1 = zeroTexture.data();
    farMaterial.texture1 = zeroTexture.data();
    const std::vector<uint8_t> worldNearTexture(256u * 256u, 180);
    const std::vector<uint8_t> worldFarTexture(256u * 256u, 60);
    VoodkaRenderMaterial worldNearMaterial{};
    worldNearMaterial.texture0 = worldNearTexture.data();
    VoodkaRenderMaterial worldFarMaterial{};
    worldFarMaterial.texture0 = worldFarTexture.data();
    const auto worldNearInput = simpleTriangle(5000);
    const auto worldFarInput = simpleTriangle(7000);
    const auto renderWorldDepthOrder = [&](bool nearFirst, bool includeFar,
                                           Surface& target,
                                           uint64_t* coveredSamples) {
        if (!check(vk_enhanced_begin_frame(
                       &target.frame, target.worker.get()) != 0,
                   "world depth convention", "world frame did not start"))
            return false;
        const auto submitNear = [&]() {
            vk_enhanced_submit_triangle(
                target.worker.get(), &depthTriangle, &worldNearMaterial,
                &worldNearInput);
        };
        const auto submitFar = [&]() {
            vk_enhanced_submit_triangle(
                target.worker.get(), &depthTriangle, &worldFarMaterial,
                &worldFarInput);
        };
        if (!includeFar) {
            submitNear();
        } else if (nearFirst) {
            submitNear();
            submitFar();
        } else {
            submitFar();
            submitNear();
        }
        vk_enhanced_end_frame(&target.frame, target.worker.get());
        VoodkaEnhancedDepthStatsV1 depthStats{};
        VoodkaEnhancedRendererStats rendererStats{};
        const bool statsRead =
            vk_enhanced_get_last_depth_stats_v1(&depthStats) != 0 &&
            vk_enhanced_get_last_stats(&rendererStats) != 0;
        const uint64_t expectedPrimitives = includeFar ? 2u : 1u;
        const bool valid = statsRead &&
            depthStats.frame_id == rendererStats.frame_id &&
            depthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
            depthStats.prepared_depth_test_primitives == expectedPrimitives &&
            depthStats.effective_depth_test_primitives == expectedPrimitives &&
            rendererStats.primitive_count == expectedPrimitives &&
            rendererStats.fallback == 0 && target.guardsIntact();
        if (coveredSamples) *coveredSamples = rendererStats.covered_samples;
        if (!valid)
            std::fprintf(stderr,
                "[enhanced_renderer] world adapter depthStatus=%u prepared=%llu effective=%llu primitives=%llu fallback=%llu center=%u guards=%u\n",
                depthStats.status,
                static_cast<unsigned long long>(
                    depthStats.prepared_depth_test_primitives),
                static_cast<unsigned long long>(
                    depthStats.effective_depth_test_primitives),
                static_cast<unsigned long long>(rendererStats.primitive_count),
                static_cast<unsigned long long>(rendererStats.fallback),
                target.at(160, 100), target.guardsIntact() ? 1u : 0u);
        return check(
            valid,
            "world depth convention",
            "default world adapter did not keep the nearest surface");
    };
    Surface worldNearReference(5), worldNearThenFar(5), worldFarThenNear(5);
    uint64_t worldCoveredSamples = 0;
    if (!renderWorldDepthOrder(true, false, worldNearReference,
                               &worldCoveredSamples) ||
        !renderWorldDepthOrder(true, true, worldNearThenFar, nullptr) ||
        !renderWorldDepthOrder(false, true, worldFarThenNear, nullptr) ||
        !check(worldNearThenFar.logicalPixels() ==
                   worldNearReference.logicalPixels() &&
                   worldFarThenNear.logicalPixels() ==
                   worldNearReference.logicalPixels(),
               "world depth convention",
               "world visibility depended on painter submission direction"))
        return false;

    struct CameraDepthAdapterCase {
        uint32_t sceneId;
        double depthScale;
        double depthOffset;
        const char* name;
    };
    constexpr CameraDepthAdapterCase depthAdapters[]{
        {VK_RENDER_SCENE_P1, -1.0, 3600.0, "P1"},
        {VK_RENDER_SCENE_P3, -1.0, 6200.0, "P3"},
        {VK_RENDER_SCENE_P4, 1.0, 7600.0, "P4"},
        {VK_RENDER_SCENE_P8, -1.0, 7600.0, "P8"},
    };
    const auto makeAdaptedCameraTriangle = [](
        const VoodkaEnhancedTriangleInput& source, double viewDepth,
        const CameraDepthAdapterCase& adapter) {
        VoodkaEnhancedCameraTriangleInputV2 camera{};
        camera.struct_size = sizeof(camera);
        camera.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
        for (size_t i = 0; i < 3; ++i) {
            const VoodkaEnhancedVertexInput& vertex = source.vertex[i];
            camera.vertex[i] = {
                static_cast<double>(vertex.camera_x),
                static_cast<double>(vertex.camera_y),
                (viewDepth - adapter.depthOffset) / adapter.depthScale,
                static_cast<double>(vertex.uv_8_8 & 0xffffu) / 256.0,
                static_cast<double>(vertex.uv_8_8 >> 16) / 256.0,
                0.0, 0.0};
        }
        return camera;
    };
    const auto renderAdaptedDepthOrder = [&](
        const CameraDepthAdapterCase& adapter, bool nearFirst,
        bool includeFar, Surface& target, uint64_t* coveredSamples) {
        const VoodkaEnhancedCameraProjectionV1 sceneProjection{
            sizeof(VoodkaEnhancedCameraProjectionV1),
            VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
            adapter.sceneId, 0,
            185.0, 185.0, 160.0, 100.0,
            adapter.depthScale, adapter.depthOffset, 1.0, 262144.0};
        if (!check(vk_enhanced_begin_scene_input_frame_v1(
                       &target.frame, target.worker.get(),
                       &sceneProjection) == 2,
                   "common view-depth convention",
                   "camera scene did not select the shared depth path"))
            return false;
        const auto nearCamera = makeAdaptedCameraTriangle(
            worldNearInput, 5000.0, adapter);
        const auto farCamera = makeAdaptedCameraTriangle(
            worldFarInput, 7000.0, adapter);
        const auto submitNear = [&]() {
            vk_enhanced_submit_camera_triangle_v2(
                target.worker.get(), &depthTriangle, &nearMaterial,
                &nearCamera);
        };
        const auto submitFar = [&]() {
            vk_enhanced_submit_camera_triangle_v2(
                target.worker.get(), &depthTriangle, &farMaterial,
                &farCamera);
        };
        if (!includeFar) {
            submitNear();
        } else if (nearFirst) {
            submitNear();
            submitFar();
        } else {
            submitFar();
            submitNear();
        }
        vk_enhanced_end_frame(&target.frame, target.worker.get());
        VoodkaEnhancedDepthStatsV1 depthStats{};
        VoodkaEnhancedRendererStats rendererStats{};
        const uint64_t expectedPrimitives = includeFar ? 2u : 1u;
        const bool rendered =
            vk_enhanced_get_last_depth_stats_v1(&depthStats) != 0 &&
            vk_enhanced_get_last_stats(&rendererStats) != 0 &&
            depthStats.frame_id == rendererStats.frame_id &&
            depthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
            depthStats.prepared_depth_test_primitives == expectedPrimitives &&
            depthStats.effective_depth_test_primitives == expectedPrimitives &&
            rendererStats.primitive_count == expectedPrimitives &&
            rendererStats.fallback == 0 && target.guardsIntact();
        if (coveredSamples) *coveredSamples = rendererStats.covered_samples;
        if (!rendered)
            std::fprintf(stderr,
                "[enhanced_renderer] view-depth adapter %s depthStatus=%u prepared=%llu effective=%llu fallback=%llu primitives=%llu\n",
                adapter.name, depthStats.status,
                static_cast<unsigned long long>(
                    depthStats.prepared_depth_test_primitives),
                static_cast<unsigned long long>(
                    depthStats.effective_depth_test_primitives),
                static_cast<unsigned long long>(rendererStats.fallback),
                static_cast<unsigned long long>(rendererStats.primitive_count));
        return check(rendered,
                     "common view-depth convention",
                     "scene depth adapter did not prepare the expected primitives");
    };
    for (const CameraDepthAdapterCase& adapter : depthAdapters) {
        Surface reference(5), nearFirst(5), farFirst(5);
        uint64_t adaptedCoveredSamples = 0;
        if (!renderAdaptedDepthOrder(adapter, true, false, reference,
                                     &adaptedCoveredSamples) ||
            !renderAdaptedDepthOrder(adapter, true, true, nearFirst, nullptr) ||
            !renderAdaptedDepthOrder(adapter, false, true, farFirst, nullptr) ||
            !check(nearFirst.logicalPixels() == reference.logicalPixels() &&
                       farFirst.logicalPixels() == reference.logicalPixels() &&
                       adaptedCoveredSamples == worldCoveredSamples,
                   "common view-depth convention",
                   "scene depth sign/offset changed visibility, projection, or coverage"))
            return false;
    }

    const CameraDepthAdapterCase& p4Adapter = depthAdapters[2];
    const VoodkaEnhancedCameraProjectionV1 p4Projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        p4Adapter.sceneId, 0,
        185.0, 185.0, 160.0, 100.0,
        p4Adapter.depthScale, p4Adapter.depthOffset, 1.0, 262144.0};
    const auto p4Coplanar = makeAdaptedCameraTriangle(
        worldNearInput, 3000.0, p4Adapter);
    VoodkaRenderMaterial p4MaterialA = worldNearMaterial;
    VoodkaRenderMaterial p4MaterialB = worldNearMaterial;
    p4MaterialA.color_offset = 13;
    p4MaterialB.color_offset = 41;
    const auto renderP4MaterialTie = [&](bool submitBFirst, bool includeSecond,
                                         const VoodkaRenderMaterial& first,
                                         const VoodkaRenderMaterial& second,
                                         Surface& target) {
        if (vk_enhanced_begin_scene_input_frame_v1(
                &target.frame, target.worker.get(), &p4Projection) != 2)
            return false;
        const auto submit = [&](const VoodkaRenderMaterial& material) {
            vk_enhanced_submit_camera_triangle_v2(
                target.worker.get(), &depthTriangle, &material, &p4Coplanar);
        };
        if (!submitBFirst) {
            submit(first);
            if (includeSecond) submit(second);
        } else {
            submit(second);
            if (includeSecond) submit(first);
        }
        vk_enhanced_end_frame(&target.frame, target.worker.get());
        VoodkaEnhancedDepthStatsV1 depthStats{};
        VoodkaEnhancedRendererStats rendererStats{};
        const uint64_t minimumPrimitives = includeSecond ? 2u : 1u;
        const bool valid = vk_enhanced_get_last_depth_stats_v1(&depthStats) != 0 &&
            vk_enhanced_get_last_stats(&rendererStats) != 0 &&
            depthStats.frame_id == rendererStats.frame_id &&
            depthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
            depthStats.effective_depth_test_primitives >= minimumPrimitives &&
            rendererStats.primitive_count >= minimumPrimitives &&
            rendererStats.fallback == 0 && target.guardsIntact();
        if (!valid)
            std::fprintf(stderr,
                "[enhanced_renderer] P4 material tie stats second=%u depthStatus=%u effective=%llu fallback=%llu primitives=%llu guards=%u\n",
                includeSecond ? 1u : 0u, depthStats.status,
                static_cast<unsigned long long>(
                    depthStats.effective_depth_test_primitives),
                static_cast<unsigned long long>(rendererStats.fallback),
                static_cast<unsigned long long>(rendererStats.primitive_count),
                target.guardsIntact() ? 1u : 0u);
        return valid;
    };
    Surface p4MaterialAOnly(5), p4MaterialBOnly(5),
        p4MaterialAB(5), p4MaterialBA(5);
    if (!check(renderP4MaterialTie(false, false, p4MaterialA, p4MaterialB,
                                   p4MaterialAOnly) &&
                   renderP4MaterialTie(false, false, p4MaterialB, p4MaterialA,
                                       p4MaterialBOnly) &&
                   renderP4MaterialTie(false, true, p4MaterialA, p4MaterialB,
                                       p4MaterialAB) &&
                   renderP4MaterialTie(true, true, p4MaterialA, p4MaterialB,
                                       p4MaterialBA),
               "P4 material tie setup",
               "palette-offset coplanar camera faces failed to render"))
        return false;
    if (!check(p4MaterialAOnly.at(160, 100) !=
                   p4MaterialBOnly.at(160, 100),
               "P4 palette-offset material fixture",
               "the P4 material offsets did not produce different indexed texels") ||
        !check(p4MaterialAB.logicalPixels() ==
                   p4MaterialAOnly.logicalPixels() &&
                   p4MaterialBA.logicalPixels() ==
                   p4MaterialBOnly.logicalPixels(),
               "P4 palette-offset tie",
               "equal-depth material overlay did not preserve its first face"))
        return false;

    Surface fallbackSurface(5);
    if (!check(vk_enhanced_begin_scene_input_frame_v1(
                   &fallbackSurface.frame, fallbackSurface.worker.get(),
                   &projection) == 2,
               "camera-space exact fallback",
               "camera-space fallback frame was not selected"))
        return false;
    VoodkaRenderTriangle firstFallbackTriangle = depthTriangle;
    firstFallbackTriangle.attr0[0] = 111;
    VoodkaRenderTriangle secondFallbackTriangle = depthTriangle;
    secondFallbackTriangle.attr0[0] = 222;
    VoodkaEnhancedCameraTriangleInputV2 invalidCameraTriangle =
        nearCameraTriangle;
    invalidCameraTriangle.vertex[0].camera_x =
        std::numeric_limits<double>::quiet_NaN();
    g_projectedFallbackOrder.clear();
    vk_enhanced_submit_camera_triangle_v2(
        fallbackSurface.worker.get(), &firstFallbackTriangle, &nearMaterial,
        &nearCameraTriangle);
    vk_enhanced_submit_camera_triangle_v2(
        fallbackSurface.worker.get(), &secondFallbackTriangle, &nearMaterial,
        &invalidCameraTriangle);
    vk_enhanced_end_frame(&fallbackSurface.frame,
                          fallbackSurface.worker.get());
    VoodkaEnhancedRendererStats fallbackRendererStats{};
    VoodkaEnhancedDepthStatsV1 fallbackDepthStats{};
    if (!check(vk_enhanced_get_last_stats(&fallbackRendererStats) != 0 &&
                   vk_enhanced_get_last_depth_stats_v1(&fallbackDepthStats) != 0 &&
                   fallbackRendererStats.fallback == 1 &&
                   fallbackDepthStats.status ==
                       VK_ENHANCED_DEPTH_STATUS_FALLBACK &&
                   fallbackDepthStats.effective_depth_test_primitives == 0 &&
                   g_projectedFallbackOrder ==
                       std::vector<uint32_t>{111, 222},
               "camera-space exact fallback",
               "invalid camera input did not replay the exact painter list in order"))
        return false;

    const bool restored =
        vk_enhanced_set_scene_input_mode_v1(
            VK_ENHANCED_SCENE_INPUT_MODE_PROJECTED) != 0 &&
        vk_enhanced_set_scene_transform_mode_v1(
            VK_ENHANCED_SCENE_TRANSFORM_MODE_LEGACY) != 0;
    return check(restored,
                 "double camera input",
                 "double camera/UV triangle did not clip, project, and rasterize cleanly");
}

bool testDepthProjectionNumericLimits() {
    RendererStatsScope statsScope;
    using namespace voodka::engine::render;
    setGrayPalette();
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1,
        VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0 &&
                   vk_enhanced_configure_aa_v1(&aaConfig) != 0 &&
                   vk_enhanced_configure(&config) != 0 &&
                   vk_enhanced_set_scene_input_mode_v1(
                       VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0,
               "depth numeric limits", "renderer configuration failed"))
        return false;

    const voodka::engine::render::ProjectionParameters projection =
        voodka::demo::reference::makeVoodkaCameraProfileProjection(
            VK_RENDER_WIDTH, VK_RENDER_HEIGHT, 185.0, 185.0, 160.0, 100.0,
            1.0, 262144.0);
    const auto referenceDistance = [&](const ClipVertex& vertex,
                                       unsigned plane) {
        switch (plane) {
        case 0: return vertex.depth - projection.nearDepth;
        case 1: return projection.farDepth - vertex.depth;
        case 2: return projection.centerX * vertex.depth +
                       projection.focalX * vertex.x;
        case 3: return (VK_RENDER_WIDTH - projection.centerX) *
                           vertex.depth - projection.focalX * vertex.x;
        case 4: return projection.centerY * vertex.depth +
                       projection.focalY * vertex.y;
        case 5: return (VK_RENDER_HEIGHT - projection.centerY) *
                           vertex.depth - projection.focalY * vertex.y;
        default: return std::numeric_limits<double>::quiet_NaN();
        }
    };
    const auto referenceInterpolate = [](const ClipVertex& a,
                                         const ClipVertex& b, double t) {
        const auto lerp = [t](double av, double bv) {
            return av + (bv - av) * t;
        };
        return ClipVertex{
            lerp(a.x, b.x), lerp(a.y, b.y), lerp(a.depth, b.depth),
            lerp(a.u, b.u), lerp(a.v, b.v),
            lerp(a.u1, b.u1), lerp(a.v1, b.v1)};
    };
    const auto close = [](double actual, double expected, double tolerance) {
        return std::abs(actual - expected) <= tolerance *
            std::max(1.0, std::abs(expected));
    };
    const auto sameAttributes = [&](const ClipVertex& actual,
                                    const ClipVertex& expected) {
        return close(actual.x, expected.x, 2.0e-11) &&
               close(actual.y, expected.y, 2.0e-11) &&
               close(actual.depth, expected.depth, 2.0e-11) &&
               close(actual.u, expected.u, 2.0e-11) &&
               close(actual.v, expected.v, 2.0e-11) &&
               close(actual.u1, expected.u1, 2.0e-11) &&
               close(actual.v1, expected.v1, 2.0e-11);
    };
    const auto verifyExtremeClip = [&](unsigned plane,
                                       const double depths[3],
                                       const char* name) {
        ClipVertex input[3]{};
        for (size_t i = 0; i < std::size(input); ++i) {
            input[i] = {
                -0.125 + static_cast<double>(i) * 0.375,
                0.25 - static_cast<double>(i) * 0.625,
                depths[i],
                11.125 + static_cast<double>(i) * 127.375,
                3.75 + static_cast<double>(i) * 41.625,
                251.5 - static_cast<double>(i) * 61.875,
                9.25 + static_cast<double>(i) * 93.125};
        }
        ClipVertex clipped[kClipVertexCapacity]{};
        size_t clippedCount = 0;
        if (!check(clipPolygonAgainstPlane(
                       input, std::size(input), clipped, clippedCount, plane,
                       projection) && clippedCount == 4,
                   name, "extreme-depth edge did not produce a clipped quad"))
            return false;

        double distances[3]{};
        for (size_t i = 0; i < std::size(input); ++i)
            distances[i] = referenceDistance(input[i], plane);
        ClipVertex expected[2]{};
        size_t expectedCount = 0;
        size_t previous = std::size(input) - 1;
        for (size_t current = 0; current < std::size(input); ++current) {
            if ((distances[previous] >= 0.0) !=
                (distances[current] >= 0.0)) {
                const double t = distances[previous] /
                    (distances[previous] - distances[current]);
                expected[expectedCount++] = referenceInterpolate(
                    input[previous], input[current], t);
            }
            previous = current;
        }
        if (!check(expectedCount == 2, name,
                   "double reference did not find two plane crossings"))
            return false;
        for (size_t i = 0; i < expectedCount; ++i) {
            if (!check(std::any_of(
                           clipped, clipped + clippedCount,
                           [&](const ClipVertex& candidate) {
                               return sameAttributes(candidate, expected[i]);
                           }),
                       name,
                       "extreme or near-parallel crossing diverged from double reference"))
                return false;
        }
        return true;
    };

    const double nearParallelDepths[]{
        1.0 - 1.0e-10, 1.0 + 1.0e-10, 1.0 + 1.0e-9};
    const double farExtremeDepths[]{
        262144.0 + 0.125, 262144.0 - 0.25, 262144.0 - 1.0};
    if (!verifyExtremeClip(0, nearParallelDepths,
                           "near-plane parallel-edge stability") ||
        !verifyExtremeClip(1, farExtremeDepths,
                           "far-plane extreme-depth stability"))
        return false;

    struct DepthAdapter {
        uint32_t sceneId;
        double scale;
        double offset;
        const char* name;
    };
    constexpr DepthAdapter adapters[]{
        {VK_RENDER_SCENE_P1, -1.0, 3600.0, "P1"},
        {VK_RENDER_SCENE_P3, -1.0, 6200.0, "P3"},
        {VK_RENDER_SCENE_P4, 1.0, 7600.0, "P4"},
        {VK_RENDER_SCENE_P8, -1.0, 7600.0, "P8"},
    };
    constexpr double nearDepth = 1.01;
    constexpr double farDepth = 262143.0;
    constexpr double screenX[]{160.2, 160.9, 160.2};
    constexpr double screenY[]{100.2, 100.2, 100.9};
    const auto texel0 = solidTexture(180);
    const auto texel1 = solidTexture(0);
    VoodkaRenderMaterial material{};
    material.texture0 = texel0.data();
    material.texture1 = texel1.data();
    VoodkaRenderTriangle triangle{};
    triangle.material_index = 0;
    triangle.flags = 1;
    std::vector<uint8_t> commonReference;

    const auto renderAtDepth = [&](const DepthAdapter& adapter, double depth,
                                   Surface& target,
                                   VoodkaEnhancedRendererStats& rendererStats) {
        VoodkaEnhancedCameraProjectionV1 cameraProjection{
            sizeof(VoodkaEnhancedCameraProjectionV1),
            VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
            adapter.sceneId, 0,
            185.0, 185.0, 160.0, 100.0,
            adapter.scale, adapter.offset, 1.0, 262144.0};
        VoodkaEnhancedCameraTriangleInputV2 input{};
        input.struct_size = sizeof(input);
        input.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
        for (size_t i = 0; i < 3; ++i) {
            input.vertex[i] = {
                (screenX[i] - 160.0) * depth / 185.0,
                (screenY[i] - 100.0) * depth / 185.0,
                (depth - adapter.offset) / adapter.scale,
                17.125 + static_cast<double>(i) * 0.375,
                31.25 + static_cast<double>(i) * 0.625,
                71.75 - static_cast<double>(i) * 0.25,
                19.125 + static_cast<double>(i) * 1.125};
        }
        if (vk_enhanced_begin_scene_input_frame_v1(
                &target.frame, target.worker.get(), &cameraProjection) != 2)
            return false;
        vk_enhanced_submit_camera_triangle_v2(
            target.worker.get(), &triangle, &material, &input);
        vk_enhanced_end_frame(&target.frame, target.worker.get());
        VoodkaEnhancedDepthStatsV1 depthStats{};
        const auto pixels = target.logicalPixels();
        return vk_enhanced_get_last_stats(&rendererStats) != 0 &&
            vk_enhanced_get_last_depth_stats_v1(&depthStats) != 0 &&
            depthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
            depthStats.effective_depth_test_primitives > 0 &&
            rendererStats.primitive_count > 0 &&
            rendererStats.covered_samples == 1 &&
            rendererStats.shaded_samples == 1 && rendererStats.fallback == 0 &&
            target.at(160, 100) == 180 &&
            std::count(pixels.begin(), pixels.end(), uint8_t{180}) == 1 &&
            std::count(pixels.begin(), pixels.end(), uint8_t{5}) + 1 ==
                pixels.size() && target.guardsIntact();
    };

    for (const DepthAdapter& adapter : adapters) {
        const double nearSourceZ = (nearDepth - adapter.offset) / adapter.scale;
        const double farSourceZ = (farDepth - adapter.offset) / adapter.scale;
        const bool sourceSignsMatch = adapter.scale < 0.0
            ? nearSourceZ > 0.0 && farSourceZ < 0.0
            : nearSourceZ < 0.0 && farSourceZ > 0.0;
        Surface nearSurface(5), farSurface(5);
        VoodkaEnhancedRendererStats nearStats{}, farStats{};
        if (!check(sourceSignsMatch,
                   "scene depth source sign",
                   "adapter no longer spans its source-coordinate depth signs") ||
            !check(renderAtDepth(adapter, nearDepth, nearSurface, nearStats) &&
                       renderAtDepth(adapter, farDepth, farSurface, farStats),
                   "depth numeric limits",
                   "small triangle failed at a near/far depth extreme") ||
            !check(nearSurface.logicalPixels() == farSurface.logicalPixels() &&
                       nearStats.covered_samples == farStats.covered_samples,
                   "depth numeric limits",
                   "view-depth scaling or camera sign changed projected coverage"))
            return false;
        if (commonReference.empty())
            commonReference = nearSurface.logicalPixels();
        else if (!check(commonReference == nearSurface.logicalPixels(),
                        "scene depth adapter parity",
                        "P1/P3/P4/P8 source depth signs changed the projected result"))
            return false;
        std::printf(
            "[enhanced_renderer] %s near/far sourceZ=%+.8f/%+.8f samples=%llu/%llu\n",
            adapter.name, nearSourceZ, farSourceZ,
            static_cast<unsigned long long>(nearStats.covered_samples),
            static_cast<unsigned long long>(farStats.covered_samples));
    }

    const bool restored = vk_enhanced_set_scene_input_mode_v1(
        VK_ENHANCED_SCENE_INPUT_MODE_PROJECTED) != 0;
    return check(restored,
                 "depth numeric limits",
                 "camera input mode was not restored after depth range probes");
}

bool testDepthReorderedSceneMaterials() {
    RendererStatsScope statsScope;
    setGrayPalette();
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1,
        VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0 &&
                   vk_enhanced_configure_aa_v1(&aaConfig) != 0 &&
                   vk_enhanced_configure(&config) != 0 &&
                   vk_enhanced_set_scene_input_mode_v1(
                       VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0,
               "depth material ordering", "renderer configuration failed"))
        return false;

    struct DepthAdapter {
        uint32_t sceneId;
        double scale;
        double offset;
        const char* name;
    };
    constexpr DepthAdapter p3Adapter{VK_RENDER_SCENE_P3, -1.0, 6200.0,
                                     "P3"};
    constexpr DepthAdapter p4Adapter{VK_RENDER_SCENE_P4, 1.0, 7600.0,
                                     "P4"};
    constexpr DepthAdapter p8Adapter{VK_RENDER_SCENE_P8, -1.0, 7600.0,
                                     "P8"};
    constexpr double screenX[]{60.25, 260.125, 160.5};
    constexpr double screenY[]{60.375, 60.25, 160.625};
    using UvQuad = std::array<double, 4>;
    const std::array<UvQuad, 3> nearUv{{
        UvQuad{10.125, 20.75, 41.75, 8.125},
        UvQuad{70.875, 25.375, 8.625, 78.5},
        UvQuad{33.5, 91.25, 122.125, 111.875},
    }};
    const auto makeInput = [&](const DepthAdapter& adapter, double depth,
                               const std::array<UvQuad, 3>& uv) {
        VoodkaEnhancedCameraTriangleInputV2 input{};
        input.struct_size = sizeof(input);
        input.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
        for (size_t i = 0; i < 3; ++i) {
            input.vertex[i] = {
                (screenX[i] - 160.0) * depth / 185.0,
                (screenY[i] - 100.0) * depth / 185.0,
                (depth - adapter.offset) / adapter.scale,
                uv[i][0], uv[i][1], uv[i][2], uv[i][3]};
        }
        return input;
    };
    const auto makeProfile = [&](const DepthAdapter& adapter) {
        return VoodkaEnhancedCameraProjectionV1{
            sizeof(VoodkaEnhancedCameraProjectionV1),
            VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
            adapter.sceneId, 0,
            185.0, 185.0, 160.0, 100.0,
            adapter.scale, adapter.offset, 1.0, 262144.0};
    };
    VoodkaRenderTriangle triangle{};
    triangle.material_index = 0;
    triangle.flags = 1;

    const auto renderOrdered = [&](const DepthAdapter& adapter,
                                   const VoodkaEnhancedCameraTriangleInputV2& firstInput,
                                   const VoodkaRenderMaterial& firstMaterial,
                                   const VoodkaEnhancedCameraTriangleInputV2* secondInput,
                                   const VoodkaRenderMaterial* secondMaterial,
                                   bool secondFirst, Surface& target) {
        const VoodkaEnhancedCameraProjectionV1 profile =
            makeProfile(adapter);
        if (vk_enhanced_begin_scene_input_frame_v1(
                &target.frame, target.worker.get(), &profile) != 2)
            return false;
        const auto submit = [&](
            const VoodkaEnhancedCameraTriangleInputV2& input,
            const VoodkaRenderMaterial& material) {
            vk_enhanced_submit_camera_triangle_v2(
                target.worker.get(), &triangle, &material, &input);
        };
        if (secondInput && secondMaterial && secondFirst) {
            submit(*secondInput, *secondMaterial);
            submit(firstInput, firstMaterial);
        } else {
            submit(firstInput, firstMaterial);
            if (secondInput && secondMaterial)
                submit(*secondInput, *secondMaterial);
        }
        vk_enhanced_end_frame(&target.frame, target.worker.get());
        VoodkaEnhancedDepthStatsV1 depthStats{};
        VoodkaEnhancedRendererStats rendererStats{};
        const uint64_t minimumPrimitives =
            secondInput && secondMaterial ? 2u : 1u;
        return vk_enhanced_get_last_depth_stats_v1(&depthStats) != 0 &&
            vk_enhanced_get_last_stats(&rendererStats) != 0 &&
            depthStats.frame_id == rendererStats.frame_id &&
            depthStats.status == VK_ENHANCED_DEPTH_STATUS_ACTIVE &&
            depthStats.effective_depth_test_primitives >= minimumPrimitives &&
            rendererStats.primitive_count >= minimumPrimitives &&
            rendererStats.fallback == 0 && target.guardsIntact();
    };

    std::vector<uint8_t> p3Map(256u * 152u);
    std::vector<uint8_t> p3LightMap(256u * 200u);
    std::vector<uint8_t> p3FarMap(256u * 152u, 0);
    std::vector<uint8_t> p3FarLightMap(256u * 200u, 0);
    for (uint32_t y = 0; y < 152; ++y)
        for (uint32_t x = 0; x < 256; ++x)
            p3Map[static_cast<size_t>(y) * 256u + x] =
                static_cast<uint8_t>((x * 13u + y * 7u + 19u) & 255u);
    for (uint32_t y = 0; y < 200; ++y)
        for (uint32_t x = 0; x < 256; ++x)
            p3LightMap[static_cast<size_t>(y) * 256u + x] =
                static_cast<uint8_t>((x * 5u + y * 17u + 71u) & 255u);
    VoodkaRenderMaterial p3NearMaterial{};
    p3NearMaterial.texture0 = p3Map.data();
    p3NearMaterial.texture1 = p3LightMap.data();
    VoodkaRenderMaterial p3FarMaterial{};
    p3FarMaterial.texture0 = p3FarMap.data();
    p3FarMaterial.texture1 = p3FarLightMap.data();
    const auto p3Near = makeInput(p3Adapter, 5000.0, nearUv);
    const auto p3Far = makeInput(p3Adapter, 7000.0, nearUv);

    const auto expectedP3AtCenter = [&](
        const VoodkaEnhancedCameraTriangleInputV2& input) {
        double px[3]{};
        double py[3]{};
        for (size_t i = 0; i < 3; ++i) {
            const auto& vertex = input.vertex[i];
            const double viewDepth =
                vertex.camera_z * p3Adapter.scale + p3Adapter.offset;
            px[i] = std::llround((160.0 + 185.0 * vertex.camera_x /
                                  viewDepth) * 256.0) / 256.0;
            py[i] = std::llround((100.0 + 185.0 * vertex.camera_y /
                                  viewDepth) * 256.0) / 256.0;
        }
        const double sampleX = 160.5;
        const double sampleY = 100.5;
        const double denominator =
            (py[1] - py[2]) * (px[0] - px[2]) +
            (px[2] - px[1]) * (py[0] - py[2]);
        const double weight0 =
            ((py[1] - py[2]) * (sampleX - px[2]) +
             (px[2] - px[1]) * (sampleY - py[2])) / denominator;
        const double weight1 =
            ((py[2] - py[0]) * (sampleX - px[2]) +
             (px[0] - px[2]) * (sampleY - py[2])) / denominator;
        const double weight2 = 1.0 - weight0 - weight1;
        const double attr0U = weight0 * input.vertex[0].uv0_u +
                          weight1 * input.vertex[1].uv0_u +
                          weight2 * input.vertex[2].uv0_u;
        const double attr0V = weight0 * input.vertex[0].uv0_v +
                          weight1 * input.vertex[1].uv0_v +
                          weight2 * input.vertex[2].uv0_v;
        const double attr1U = weight0 * input.vertex[0].uv1_u +
                          weight1 * input.vertex[1].uv1_u +
                          weight2 * input.vertex[2].uv1_u;
        const double attr1V = weight0 * input.vertex[0].uv1_v +
                          weight1 * input.vertex[1].uv1_v +
                          weight2 * input.vertex[2].uv1_v;
        // P3 routes attr1 to map and attr0 to lgmap. The exact face swaps
        // each packed U/V word and forms row-major V * 256 + U addresses.
        const uint32_t x0 = static_cast<uint32_t>(std::floor(attr1U)) & 255u;
        const uint32_t y0 = static_cast<uint32_t>(std::floor(attr1V)) % 152u;
        const uint32_t x1 = static_cast<uint32_t>(std::floor(attr0U)) & 255u;
        const uint32_t y1 = static_cast<uint32_t>(std::floor(attr0V)) % 200u;
        return static_cast<uint8_t>(
            static_cast<uint32_t>(p3Map[static_cast<size_t>(y0) * 256u + x0]) +
            static_cast<uint32_t>(p3LightMap[
                static_cast<size_t>(y1) * 256u + x1]));
    };

    Surface p3NearOnly(5), p3FarOnly(5), p3NearFar(5), p3FarNear(5);
    if (!check(renderOrdered(p3Adapter, p3Near, p3NearMaterial,
                             nullptr, nullptr, false, p3NearOnly) &&
                   renderOrdered(p3Adapter, p3Far, p3FarMaterial,
                                 nullptr, nullptr, false, p3FarOnly) &&
                   renderOrdered(p3Adapter, p3Near, p3NearMaterial,
                                 &p3Far, &p3FarMaterial, false, p3NearFar) &&
                   renderOrdered(p3Adapter, p3Near, p3NearMaterial,
                                 &p3Far, &p3FarMaterial, true, p3FarNear),
               "P3 dual-map depth ordering",
               "P3 camera material or depth-order frame failed") ||
        !check(p3NearOnly.at(160, 100) == expectedP3AtCenter(p3Near) &&
                   p3NearOnly.at(160, 100) != p3FarOnly.at(160, 100) &&
                   p3NearFar.logicalPixels() == p3NearOnly.logicalPixels() &&
                   p3FarNear.logicalPixels() == p3NearOnly.logicalPixels(),
               "P3 dual-map depth ordering",
               "dual-map nearest surface differed from the double UV reference"))
        return false;

    auto uv0Variant = nearUv;
    auto uv1Variant = nearUv;
    for (UvQuad& uv : uv0Variant) {
        uv[0] += 19.25;
        uv[1] += 7.5;
    }
    for (UvQuad& uv : uv1Variant) {
        uv[2] += 23.125;
        uv[3] += 11.75;
    }
    const auto p3Uv0Variant = makeInput(p3Adapter, 5000.0, uv0Variant);
    const auto p3Uv1Variant = makeInput(p3Adapter, 5000.0, uv1Variant);
    Surface p3Uv0Surface(5), p3Uv1Surface(5);
    if (!check(renderOrdered(p3Adapter, p3Uv0Variant, p3NearMaterial,
                             nullptr, nullptr, false, p3Uv0Surface) &&
                   renderOrdered(p3Adapter, p3Uv1Variant, p3NearMaterial,
                                 nullptr, nullptr, false, p3Uv1Surface),
               "P3 dual-map UV lanes", "UV-lane variants failed to render") ||
        !check(p3Uv0Surface.at(160, 100) ==
                   expectedP3AtCenter(p3Uv0Variant) &&
                   p3Uv1Surface.at(160, 100) ==
                   expectedP3AtCenter(p3Uv1Variant) &&
                   p3Uv0Surface.at(160, 100) != p3NearOnly.at(160, 100) &&
                   p3Uv1Surface.at(160, 100) != p3NearOnly.at(160, 100),
               "P3 dual-map UV lanes",
               "either UV lane was ignored or failed the independent texel oracle"))
        return false;

    const auto offsetTexture = solidTexture(90);
    for (const DepthAdapter& adapter : {p4Adapter, p8Adapter}) {
        VoodkaRenderMaterial nearMaterial{};
        VoodkaRenderMaterial farMaterial{};
        nearMaterial.texture0 = offsetTexture.data();
        farMaterial.texture0 = offsetTexture.data();
        nearMaterial.color_offset = 13;
        farMaterial.color_offset = 41;
        const auto nearInput = makeInput(adapter, 5000.0, nearUv);
        const auto farInput = makeInput(adapter, 7000.0, nearUv);
        Surface nearOnly(5), farOnly(5), nearFar(5), farNear(5);
        if (!check(renderOrdered(adapter, nearInput, nearMaterial,
                                 nullptr, nullptr, false, nearOnly) &&
                       renderOrdered(adapter, farInput, farMaterial,
                                     nullptr, nullptr, false, farOnly) &&
                       renderOrdered(adapter, nearInput, nearMaterial,
                                     &farInput, &farMaterial, false, nearFar) &&
                       renderOrdered(adapter, nearInput, nearMaterial,
                                     &farInput, &farMaterial, true, farNear),
                   "palette-offset depth ordering",
                   "scene material or depth-order frame failed") ||
            !check(nearOnly.at(160, 100) == 103 &&
                       farOnly.at(160, 100) == 131 &&
                       nearFar.logicalPixels() == nearOnly.logicalPixels() &&
                       farNear.logicalPixels() == nearOnly.logicalPixels(),
                   "palette-offset depth ordering",
                   "scene palette offsets changed or far material won depth"))
            return false;
        std::printf("[enhanced_renderer] %s palette offsets 13/41 preserve near material under both submission orders\n",
                    adapter.name);
    }

    const bool restored = vk_enhanced_set_scene_input_mode_v1(
        VK_ENHANCED_SCENE_INPUT_MODE_PROJECTED) != 0;
    return check(restored,
                 "depth material ordering",
                 "camera input mode was not restored after material tests");
}

bool testP2LightingAttributeAdapter() {
    RendererStatsScope statsScope;
    setGrayPalette();
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    const std::vector<uint8_t> texture(256u * 256u, 73);
    std::array<uint64_t, VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY> textureBases{};
    textureBases.fill(reinterpret_cast<uintptr_t>(texture.data()));
    Surface surface(5);
    surface.frame.camera_position[0] = -160;
    surface.frame.camera_position[1] = 32;
    surface.frame.camera_position[2] = 480;
    struct OutputModeReset {
        ~OutputModeReset() {
            vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
        }
    } outputModeReset;
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0 &&
                   vk_enhanced_configure_aa_v1(&aaConfig) != 0 &&
                   vk_enhanced_configure(&config) != 0 &&
                   vk_enhanced_test_capture_lighting_samples(1) != 0,
               "P2 lighting adapter setup",
               "renderer or attribute capture configuration failed"))
        return false;
    struct CaptureReset {
        ~CaptureReset() { vk_enhanced_test_capture_lighting_samples(0); }
    } captureReset;
    if (!check(vk_enhanced_begin_scene_frame_v1(
                   &surface.frame, surface.worker.get(), VK_RENDER_SCENE_P2,
                   0x0400, 1, textureBases.data(),
                   static_cast<uint32_t>(textureBases.size()),
                   &vk_vr_world_profile_p2) == 1,
               "P2 lighting adapter frame",
               "the P2 scene-frame contract was rejected"))
        return false;
    float cameraPositionMeters[3]{-99.0f, -99.0f, -99.0f};
    if (!check(vk_enhanced_get_p2_camera_position_world_m_v1(
                   surface.worker.get(), cameraPositionMeters) == 1 &&
                   cameraPositionMeters[0] == -10.0f &&
                   cameraPositionMeters[1] == 2.0f &&
                   cameraPositionMeters[2] == 30.0f,
               "P2 lighting camera",
               "source-unit scene camera was not converted to meters"))
        return false;
    if (!check(vk_enhanced_lighting_frame_active_v1(
                   surface.worker.get()) == 0,
               "P2 lighting-frame state",
               "an unlit scene frame reported active lighting"))
        return false;

    VoodkaEnhancedLightingMaterialV1 p2Material{};
    p2Material.struct_size = sizeof(p2Material);
    p2Material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
    p2Material.shading_model =
        VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS;
    p2Material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
    p2Material.cull_mode = VK_ENHANCED_LIGHTING_CULL_NONE;
    p2Material.stable_id = 1;
    p2Material.revision = 1;
    p2Material.base_color_linear_rgba[0] = 0.8f;
    p2Material.base_color_linear_rgba[1] = 0.7f;
    p2Material.base_color_linear_rgba[2] = 0.6f;
    p2Material.base_color_linear_rgba[3] = 1.0f;
    p2Material.roughness_factor = 0.55f;
    p2Material.index_of_refraction = 1.5f;
    VoodkaEnhancedLightingLightV1 p2Light{};
    p2Light.struct_size = sizeof(p2Light);
    p2Light.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    p2Light.type = VK_ENHANCED_LIGHTING_LIGHT_POINT;
    p2Light.mobility = VK_ENHANCED_LIGHTING_MOBILITY_DYNAMIC;
    p2Light.stable_id = 1;
    p2Light.revision = 1;
    p2Light.position_world_m[0] = cameraPositionMeters[0];
    p2Light.position_world_m[1] = cameraPositionMeters[1];
    p2Light.position_world_m[2] = cameraPositionMeters[2];
    p2Light.range_m = 1000.0f;
    p2Light.source_radius_m = 1.0f;
    p2Light.color_linear_rgb[0] = 1.0f;
    p2Light.color_linear_rgb[1] = 1.0f;
    p2Light.color_linear_rgb[2] = 1.0f;
    p2Light.radiometric_value = 2.0f;
    VoodkaEnhancedLightingFrameV1 p2LightingFrame{};
    p2LightingFrame.struct_size = sizeof(p2LightingFrame);
    p2LightingFrame.version = VK_ENHANCED_LIGHTING_FRAME_VERSION_1;
    p2LightingFrame.coordinate_system =
        VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD;
    p2LightingFrame.world_unit = VK_ENHANCED_LIGHTING_WORLD_UNIT_METER;
    p2LightingFrame.radiometry = VK_ENHANCED_LIGHTING_RADIOMETRY_SI;
    p2LightingFrame.material_count = 1;
    p2LightingFrame.light_count = 1;
    p2LightingFrame.frame_id = 1;
    p2LightingFrame.scene_revision = 1;
    p2LightingFrame.lighting_revision = 1;
    p2LightingFrame.materials = &p2Material;
    p2LightingFrame.materials_byte_length = sizeof(p2Material);
    p2LightingFrame.lights = &p2Light;
    p2LightingFrame.lights_byte_length = sizeof(p2Light);
    p2LightingFrame.depth.struct_size = sizeof(p2LightingFrame.depth);
    p2LightingFrame.depth.version = VK_ENHANCED_LIGHTING_DEPTH_VERSION_1;
    p2LightingFrame.depth.space =
        VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS;
    p2LightingFrame.depth.compare =
        VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID;
    p2LightingFrame.depth.near_m = 0.1f;
    p2LightingFrame.depth.far_m = 1000.0f;
    VoodkaEnhancedLightingResolveV1 p2Resolve{};
    p2Resolve.struct_size = sizeof(p2Resolve);
    p2Resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    p2Resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    std::copy_n(cameraPositionMeters, 3,
                p2Resolve.camera_position_world_m);
    p2Resolve.exposure_scale = 1.0f;
    if (!check(vk_enhanced_set_lighting_frame_v1(
                   surface.worker.get(), &p2LightingFrame, &p2Resolve) != 0,
               "P2 linear HDR frame",
               "the P2 adapter rejected the valid directional lighting snapshot"))
        return false;
    if (!check(vk_enhanced_lighting_frame_active_v1(
                   surface.worker.get()) == 1,
               "P2 lighting-frame state",
               "a valid lighting snapshot was not visible to the scene adapter"))
        return false;

    constexpr uint32_t kObjectOffset = 0x1000;
    constexpr uint32_t kFaceOffset = 0x2000;
    std::vector<uint8_t> arena(ENGINE_MEMORY_ARENA_SIZE_BYTES, 0);
    constexpr std::array<std::array<int32_t, 3>, 3> positions{{
        {{-32, -24, 2992}}, {{32, -24, 2992}}, {{0, 24, 2992}}}};
    constexpr std::array<uint32_t, 6> faces{{0, 2, 1, 0, 1, 2}};
    constexpr uint32_t vertexCount = 3;
    constexpr uint32_t faceCount = 2;
    std::memcpy(arena.data() + kObjectOffset + 4, &vertexCount,
                sizeof(vertexCount));
    std::memcpy(arena.data() + kObjectOffset + 8, &faceCount,
                sizeof(faceCount));
    std::memcpy(arena.data() + kObjectOffset + 40, &kFaceOffset,
                sizeof(kFaceOffset));
    std::memcpy(arena.data() + kFaceOffset, faces.data(), sizeof(faces));
    auto* worldHeader = surface.worker->scratch + RWS_VR_WORLD_POSITIONS;
    std::memcpy(worldHeader + VRW_COUNT, &vertexCount, sizeof(vertexCount));
    const uint32_t worldStatus = 1;
    std::memcpy(worldHeader + VRW_STATUS, &worldStatus, sizeof(worldStatus));
    auto* capturedPositions = reinterpret_cast<int32_t*>(
        worldHeader + VRW_POSITIONS);
    for (size_t vertex = 0; vertex < positions.size(); ++vertex)
        std::copy(positions[vertex].begin(), positions[vertex].end(),
                  capturedPositions + vertex * 3u);
    if (!check(vk_enhanced_prepare_vr_world_normals_v1(
                   surface.worker.get(), arena.data(), kObjectOffset) == 1,
               "P2 indexed mesh normals",
               "valid indexed world geometry with a cancelling smooth normal did not produce normals"))
        return false;
    auto* worldNormals = reinterpret_cast<double*>(
        surface.worker->scratch + RWS_VR_WORLD_NORMALS);
    for (size_t vertex = 0; vertex < positions.size(); ++vertex) {
        if (!check(std::abs(worldNormals[vertex * 3u + 0u]) < 1.0e-12 &&
                       std::abs(worldNormals[vertex * 3u + 1u]) < 1.0e-12 &&
                       std::abs(worldNormals[vertex * 3u + 2u] + 1.0) <
                           1.0e-12,
                   "P2 indexed mesh normals",
                   "area-weighted face normal or winding differs"))
            return false;
    }
    for (size_t vertex = 0; vertex < positions.size(); ++vertex)
        worldNormals[vertex * 3u + 2u] = 1.0;

    VoodkaEnhancedTriangleInputV2 camera{};
    camera.struct_size = sizeof(camera);
    camera.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
    // Cover most of the output so timing emphasizes pixel lighting work.
    constexpr int32_t kPairCoverageScale = 64;
    camera.vertex[0] = {-32 * kPairCoverageScale,
                        -24 * kPairCoverageScale, 32, 0};
    camera.vertex[1] = {0, 24 * kPairCoverageScale, 32, 0};
    camera.vertex[2] = {32 * kPairCoverageScale,
                        -24 * kPairCoverageScale, 32, 0};
    VoodkaEnhancedVrWorldLightingTriangleV1 p2Lighting{};
    p2Lighting.struct_size = sizeof(p2Lighting);
    p2Lighting.version =
        VK_ENHANCED_VR_WORLD_LIGHTING_TRIANGLE_VERSION_1;
    p2Lighting.vertex_index[0] = 0;
    p2Lighting.vertex_index[1] = 2;
    p2Lighting.vertex_index[2] = 1;
    p2Lighting.instance_id = 7;
    p2Lighting.primitive_id = (p2Lighting.instance_id << 32) | 1u;
    p2Lighting.geometry_revision = 1;
    VoodkaRenderMaterial material{};
    material.texture0 = texture.data();
    VoodkaRenderTriangle exactTriangle{};
    exactTriangle.material_index = 0;
    exactTriangle.flags = 1;
    const uint64_t cameraPairBatchesBefore =
        vk_enhanced_test_lighting_pair_batches();
    vk_enhanced_submit_vr_world_lighting_triangle_v1(
        surface.worker.get(), &exactTriangle, &material, &camera, &p2Lighting);
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    float inactiveCameraPosition[3]{-99.0f, -99.0f, -99.0f};
    if (!check(vk_enhanced_get_p2_camera_position_world_m_v1(
                   surface.worker.get(), inactiveCameraPosition) == 0 &&
                   inactiveCameraPosition[0] == -99.0f,
               "P2 lighting camera",
               "camera query succeeded or changed output after frame end"))
        return false;
    if (!check(vk_enhanced_lighting_frame_active_v1(
                   surface.worker.get()) == 0,
               "P2 lighting-frame state",
               "lighting remained active after frame completion"))
        return false;

    VoodkaEnhancedLightingSampleTestV1 sample{};
    VoodkaEnhancedRendererStats stats{};
    VoodkaEnhancedGeometryProfileV1 geometryStats{};
    VoodkaEnhancedVisibilityStatsV1 visibilityStats{};
    const bool sampleRead =
        vk_enhanced_test_get_lighting_sample(160, 100, &sample) != 0;
    VoodkaEnhancedLightingRadianceTestV1 radiance{};
    const bool radianceRead =
        vk_enhanced_test_get_lighting_radiance(160, 100, &radiance) != 0;
    const bool statsRead = vk_enhanced_get_last_stats(&stats) != 0;
    const bool geometryStatsRead =
        vk_enhanced_get_last_geometry_profile_v1(&geometryStats) != 0;
    const bool visibilityStatsRead =
        vk_enhanced_get_last_visibility_stats_v1(&visibilityStats) != 0;
    const double expectedWorldX =
        (160.5 - 160.0) * 2992.0 / 185.0 /
        static_cast<double>(kPairCoverageScale) /
        VK_ENHANCED_VR_WORLD_SOURCE_UNITS_PER_METER;
    const bool valid = sampleRead && sample.valid == 1 &&
                   sample.primitive_id == p2Lighting.primitive_id &&
                   std::abs(sample.position_world_m[0] - expectedWorldX) <
                       6.0e-4 &&
                   std::abs(sample.position_world_m[2] - 187.0f) < 1.0e-6f &&
                   std::abs(sample.normal_world[2] - 1.0f) < 1.0e-6f &&
                   std::abs(sample.view_depth_m - 187.0f) < 1.0e-6f &&
                   radianceRead &&
                   std::isfinite(radiance.radiance_linear_rgb[0]) &&
                   radiance.radiance_linear_rgb[0] > 0.0f &&
                   statsRead && stats.primitive_count == 1 &&
                   stats.fallback == 0 && surface.guardsIntact();
    if (!valid)
        std::fprintf(stderr,
            "[enhanced_renderer] P2 sample read=%u valid=%u id=%llu xyz=(%.7f,%.7f,%.7f) normal=(%.7f,%.7f,%.7f) depth=%.7f statsRead=%u primitives=%llu fallback=%llu pixel=%u guards=%u expectedX=%.7f\n",
            sampleRead ? 1u : 0u, sample.valid,
            static_cast<unsigned long long>(sample.primitive_id),
            sample.position_world_m[0], sample.position_world_m[1],
            sample.position_world_m[2], sample.normal_world[0],
            sample.normal_world[1], sample.normal_world[2],
            sample.view_depth_m, statsRead ? 1u : 0u,
            static_cast<unsigned long long>(stats.primitive_count),
            static_cast<unsigned long long>(stats.fallback),
            surface.at(160, 100), surface.guardsIntact() ? 1u : 0u,
            expectedWorldX);
    if (!valid)
        std::fprintf(stderr,
            "[enhanced_renderer] P2 radiance read=%u rgb=(%.9g,%.9g,%.9g) stats=%u primitiveCount=%llu fallback=%llu\n",
            radianceRead ? 1u : 0u, radiance.radiance_linear_rgb[0],
            radiance.radiance_linear_rgb[1], radiance.radiance_linear_rgb[2],
            statsRead ? 1u : 0u,
            static_cast<unsigned long long>(stats.primitive_count),
            static_cast<unsigned long long>(stats.fallback));
    if (!valid)
        std::fprintf(stderr,
            "[enhanced_renderer] P2 geometry read=%u input=%llu prepared=%llu clipped=%llu rejected=%llu visibilityRead=%u outcode=%llu trivial=%llu\n",
            geometryStatsRead ? 1u : 0u,
            static_cast<unsigned long long>(geometryStats.input_triangles),
            static_cast<unsigned long long>(geometryStats.prepared_triangles),
            static_cast<unsigned long long>(geometryStats.clipped_triangles),
            static_cast<unsigned long long>(geometryStats.rejected_triangles),
            visibilityStatsRead ? 1u : 0u,
            static_cast<unsigned long long>(visibilityStats.triangles_instance_rejected),
            static_cast<unsigned long long>(visibilityStats.triangles_trivially_rejected));
    if (!check(valid,
               "P2 perspective lighting attributes",
               "the P2 adapter changed world units, normal, depth, identity, or coverage"))
        return false;

    uint8_t paletteRgb[3]{};
    uint16_t paletteLinearQ16[3]{};
    vk_enhanced_test_get_palette_entry(73, paletteRgb, paletteLinearQ16);
    const voodka::render::lighting::BrdfMaterial p2BrdfMaterial{
        {paletteLinearQ16[0] / 65535.0 * p2Material.base_color_linear_rgba[0],
         paletteLinearQ16[1] / 65535.0 * p2Material.base_color_linear_rgba[1],
         paletteLinearQ16[2] / 65535.0 * p2Material.base_color_linear_rgba[2]},
        p2Material.metallic_factor, p2Material.roughness_factor,
        p2Material.index_of_refraction};
    double p2View[3]{
        cameraPositionMeters[0] - sample.position_world_m[0],
        cameraPositionMeters[1] - sample.position_world_m[1],
        cameraPositionMeters[2] - sample.position_world_m[2]};
    const double p2ViewLength = std::sqrt(
        p2View[0] * p2View[0] + p2View[1] * p2View[1] +
        p2View[2] * p2View[2]);
    for (double& component : p2View) component /= p2ViewLength;
    voodka::render::lighting::Rgbd p2Brdf{};
    const double faceForwardedP2Normal[3]{
        -sample.normal_world[0], -sample.normal_world[1],
        -sample.normal_world[2]};
    if (!check(voodka::render::lighting::evaluateCookTorranceGgx(
                   p2BrdfMaterial,
                   {faceForwardedP2Normal[0], faceForwardedP2Normal[1],
                    faceForwardedP2Normal[2]},
                   {0.0, 0.0, -1.0},
                   {p2View[0], p2View[1], p2View[2]}, p2Brdf) ==
                   voodka::render::lighting::MathResult::Success,
               "P2 linear HDR scalar oracle",
               "the adapted P2 surface was rejected by the GGX reference"))
        return false;
    voodka::render::lighting::UnitVec3d cameraLightDirection{};
    double cameraLightDistance = 0.0;
    double cameraLightAttenuation = 0.0;
    voodka::render::lighting::PreparedGgxMaterial preparedP2Material{};
    double normalLightCosine = 0.0;
    if (!check(voodka::render::lighting::prepareCookTorranceGgx(
                   p2BrdfMaterial, preparedP2Material) ==
                   voodka::render::lighting::MathResult::Success &&
                   voodka::render::lighting::evaluatePointSpotLightSample(
                       {p2Light.position_world_m[0] - sample.position_world_m[0],
                        p2Light.position_world_m[1] - sample.position_world_m[1],
                        p2Light.position_world_m[2] - sample.position_world_m[2]},
                       p2Light.source_radius_m, p2Light.range_m,
                       cameraLightDirection, cameraLightDistance,
                       cameraLightAttenuation) ==
                       voodka::render::lighting::MathResult::Success &&
                   voodka::render::lighting::evaluateCookTorranceGgxPreparedCoAligned(
                       preparedP2Material,
                       p2BrdfMaterial.base_color_linear,
                       {faceForwardedP2Normal[0], faceForwardedP2Normal[1],
                        faceForwardedP2Normal[2]},
                       cameraLightDirection, p2Brdf,
                       &normalLightCosine) ==
                       voodka::render::lighting::MathResult::Success,
               "P2 camera-source scalar oracle",
               "the camera-coincident point source or co-aligned GGX oracle failed"))
        return false;
    const double radiometricScale = p2Light.radiometric_value *
        cameraLightAttenuation * normalLightCosine;
    const double expectedRadiance[3]{
        p2Brdf.r * radiometricScale,
        p2Brdf.g * radiometricScale,
        p2Brdf.b * radiometricScale};
    if (!check(vk_enhanced_test_lighting_pair_batches() >
                   cameraPairBatchesBefore,
               "P2 paired co-aligned GGX",
               "eligible adjacent camera-source pixels did not use the pair kernel"))
        return false;
    for (size_t channel = 0; channel < 3; ++channel) {
        if (!check(std::abs(radiance.radiance_linear_rgb[channel] -
                            expectedRadiance[channel]) <=
                        2.0e-5 * std::max(1.0, expectedRadiance[channel]),
                    "P2 linear HDR scalar oracle",
                    "the P2 adapter's directional result differs from GGX"))
            return false;
    }
    VoodkaEnhancedRgbaFrameV1 p2Rgba{};
    if (!check(vk_enhanced_take_rgba_frame(&p2Rgba) != 0 && p2Rgba.pixels &&
                   p2Rgba.width == kWidth && p2Rgba.height == kHeight &&
                   p2Rgba.format == VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB &&
                   p2Rgba.pixels[(100u * p2Rgba.width + 160u) * 4u + 3u] ==
                       255,
               "P2 linear HDR output",
               "the P2 adapter did not resolve an opaque linear-HDR frame"))
        return false;

    vk_enhanced_test_capture_lighting_samples(0);
    const auto renderLightingPairMode = [&](bool scalarOracle,
                                            std::vector<uint8_t>* image,
                                            double* rasterFrameMs,
                                            uint64_t* pairBatches) {
        if (!vk_enhanced_begin_scene_frame_v1(
                &surface.frame, surface.worker.get(), VK_RENDER_SCENE_P2,
                0x0400, 1, textureBases.data(),
                static_cast<uint32_t>(textureBases.size()),
                &vk_vr_world_profile_p2) ||
            !vk_enhanced_set_lighting_frame_v1(
                surface.worker.get(), &p2LightingFrame, &p2Resolve))
            return false;
        vk_enhanced_test_set_scalar_lighting_pair_oracle(
            scalarOracle ? 1 : 0);
        const uint64_t batchesBefore =
            vk_enhanced_test_lighting_pair_batches();
        const auto start = std::chrono::steady_clock::now();
        vk_enhanced_submit_vr_world_lighting_triangle_v1(
            surface.worker.get(), &exactTriangle, &material, &camera,
            &p2Lighting);
        vk_enhanced_end_frame(&surface.frame, surface.worker.get());
        const auto end = std::chrono::steady_clock::now();
        if (rasterFrameMs)
            *rasterFrameMs = std::chrono::duration<double, std::milli>(
                end - start).count();
        const uint64_t batchesAfter =
            vk_enhanced_test_lighting_pair_batches();
        if (pairBatches) *pairBatches = batchesAfter - batchesBefore;
        if (image) {
            VoodkaEnhancedRgbaFrameV1 frame{};
            if (!vk_enhanced_take_rgba_frame(&frame) || !frame.pixels ||
                frame.width != kWidth || frame.height != kHeight ||
                frame.format != VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB)
                return false;
            image->assign(frame.pixels,
                          frame.pixels + static_cast<size_t>(frame.width) *
                                             frame.height * 4u);
        }
        return true;
    };
    struct LightingPairOracleReset {
        ~LightingPairOracleReset() {
            vk_enhanced_test_set_scalar_lighting_pair_oracle(0);
        }
    } lightingPairOracleReset;
    std::vector<uint8_t> pairedReferenceImage;
    std::vector<uint8_t> scalarReferenceImage;
    uint64_t pairedReferenceBatches = 0;
    uint64_t scalarReferenceBatches = 0;
    if (!check(renderLightingPairMode(false, &pairedReferenceImage, nullptr,
                                      &pairedReferenceBatches) &&
                   pairedReferenceBatches > 0,
               "P2 paired/scalar full-frame parity",
               "the paired control frame did not use the pair kernel") ||
        !check(renderLightingPairMode(true, &scalarReferenceImage, nullptr,
                                      &scalarReferenceBatches),
               "P2 paired/scalar full-frame parity",
               "the scalar control frame failed to render") ||
        !check(scalarReferenceBatches == 0,
               "P2 paired/scalar full-frame parity",
               "the scalar control unexpectedly used the pair kernel"))
        return false;
    size_t differingBytes = 0;
    uint32_t maximumByteDelta = 0;
    for (size_t byte = 0; byte < pairedReferenceImage.size(); ++byte) {
        const uint32_t delta = static_cast<uint32_t>(std::abs(
            static_cast<int>(pairedReferenceImage[byte]) -
            static_cast<int>(scalarReferenceImage[byte])));
        if (delta != 0) ++differingBytes;
        maximumByteDelta = std::max(maximumByteDelta, delta);
    }
    if (!check(differingBytes == 0,
               "P2 paired/scalar full-frame parity",
               ("paired and scalar RGBA differ in " +
                std::to_string(differingBytes) + " bytes; max delta=" +
                std::to_string(maximumByteDelta)).c_str()))
        return false;

    const auto medianMs = [](std::vector<double> values) {
        std::sort(values.begin(), values.end());
        return values[values.size() / 2u];
    };
    const auto benchmarkLightingPairModes = [&](
        size_t sampleCount, uint32_t workerCount,
        std::vector<double>& pairedRasterFrameMs,
        std::vector<double>& scalarRasterFrameMs) {
        uint64_t pairedTimedBatchTotal = 0;
        pairedRasterFrameMs.reserve(sampleCount);
        scalarRasterFrameMs.reserve(sampleCount);
        for (size_t sampleIndex = 0; sampleIndex < sampleCount; ++sampleIndex) {
            const bool pairFirst = (sampleIndex & 1u) == 0;
            for (size_t pass = 0; pass < 2; ++pass) {
                const bool scalarOracle = (pass == 0) != pairFirst;
                double elapsedMs = 0.0;
                uint64_t pairBatches = 0;
                if (!renderLightingPairMode(scalarOracle, nullptr, &elapsedMs,
                                            &pairBatches) ||
                    (scalarOracle && pairBatches != 0) ||
                    (!scalarOracle && pairBatches == 0))
                    return check(false, "P2 paired/scalar raster benchmark",
                                 "a timed run selected the wrong shading path");
                (scalarOracle ? scalarRasterFrameMs : pairedRasterFrameMs)
                    .push_back(elapsedMs);
                if (!scalarOracle) pairedTimedBatchTotal += pairBatches;
            }
        }
        const double pairedMedianMs = medianMs(pairedRasterFrameMs);
        const double scalarMedianMs = medianMs(scalarRasterFrameMs);
        const double pairedRatio = pairedMedianMs / scalarMedianMs;
        if (!check(std::isfinite(pairedRatio) && pairedRatio > 0.0,
                   "P2 paired/scalar raster benchmark",
                   "timing samples were invalid"))
            return false;
        std::printf(
            "[enhanced_renderer] P2 paired/scalar identical-frame benchmark: "
            "workers=%u n=%zu avg_pair_batches=%.1f "
            "paired/scalar median=%.3f/%.3f ms ratio=%.4f "
            "paired_max/scalar_max=%.3f/%.3f ms "
            "(diagnostic fixture, not full-scene FPS)\n",
            workerCount, sampleCount,
            static_cast<double>(pairedTimedBatchTotal) /
                static_cast<double>(sampleCount),
            pairedMedianMs, scalarMedianMs, pairedRatio,
            *std::max_element(pairedRasterFrameMs.begin(),
                              pairedRasterFrameMs.end()),
            *std::max_element(scalarRasterFrameMs.begin(),
                              scalarRasterFrameMs.end()));
        return true;
    };
    std::vector<double> pairedRasterFrameMs;
    std::vector<double> scalarRasterFrameMs;
    constexpr size_t kLightingPairTimingSamples = 11;
    if (!benchmarkLightingPairModes(kLightingPairTimingSamples, 1,
                                    pairedRasterFrameMs,
                                    scalarRasterFrameMs))
        return false;

    VoodkaEnhancedRendererOptions fourWorkerConfig = config;
    fourWorkerConfig.workers = 4;
    if (!check(vk_enhanced_configure(&fourWorkerConfig) != 0,
               "P2 paired/scalar worker scaling",
               "the renderer rejected a four-worker comparison"))
        return false;
    std::vector<uint8_t> pairedFourWorkerImage;
    std::vector<uint8_t> scalarFourWorkerImage;
    uint64_t pairedFourWorkerBatches = 0;
    uint64_t scalarFourWorkerBatches = 0;
    if (!check(renderLightingPairMode(false, &pairedFourWorkerImage, nullptr,
                                      &pairedFourWorkerBatches) &&
                   pairedFourWorkerBatches > 0 &&
                   renderLightingPairMode(true, &scalarFourWorkerImage,
                                          nullptr,
                                          &scalarFourWorkerBatches) &&
                   scalarFourWorkerBatches == 0 &&
                   pairedFourWorkerImage == scalarFourWorkerImage,
               "P2 paired/scalar four-worker parity",
               "four-worker output differs or selected the wrong shading path"))
        return false;
    std::vector<double> pairedFourWorkerRasterFrameMs;
    std::vector<double> scalarFourWorkerRasterFrameMs;
    if (!benchmarkLightingPairModes(kLightingPairTimingSamples, 4,
                                    pairedFourWorkerRasterFrameMs,
                                    scalarFourWorkerRasterFrameMs))
        return false;
    if (!check(vk_enhanced_configure(&config) != 0,
               "P2 paired/scalar worker scaling",
               "the renderer failed to restore the single-worker fixture"))
        return false;
    vk_enhanced_test_set_scalar_lighting_pair_oracle(0);

    if (!check(vk_enhanced_begin_scene_frame_v1(
                   &surface.frame, surface.worker.get(), VK_RENDER_SCENE_P5,
                   0x1600, 1, textureBases.data(),
                   static_cast<uint32_t>(textureBases.size()),
                   &vk_vr_world_profile_p5) == 1,
               "P5 world-camera frame",
               "the P5 scene-frame contract was rejected"))
        return false;
    float p5CameraPositionMeters[3]{-99.0f, -99.0f, -99.0f};
    float p2OnlyCameraPosition[3]{-99.0f, -99.0f, -99.0f};
    if (!check(vk_enhanced_get_vr_world_camera_position_world_m_v1(
                   surface.worker.get(), p5CameraPositionMeters) == 1 &&
                   p5CameraPositionMeters[0] == -10.0f &&
                   p5CameraPositionMeters[1] == 2.0f &&
                   p5CameraPositionMeters[2] == 30.0f &&
                   vk_enhanced_get_p2_camera_position_world_m_v1(
                       surface.worker.get(), p2OnlyCameraPosition) == 0 &&
                   p2OnlyCameraPosition[0] == -99.0f,
               "P5 world camera",
               "the shared query failed conversion or the P2-only query accepted P5"))
        return false;
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    float inactiveWorldCamera[3]{-99.0f, -99.0f, -99.0f};
    if (!check(vk_enhanced_get_vr_world_camera_position_world_m_v1(
                   surface.worker.get(), inactiveWorldCamera) == 0 &&
                   inactiveWorldCamera[0] == -99.0f,
               "inactive VR world camera",
               "the shared camera query succeeded or wrote output after frame end"))
        return false;

    std::puts("[enhanced_renderer] P2 camera-source shading flips an opposing smooth normal, exercises paired SSE2 GGX, and matches the scalar linear HDR oracle");
    return true;
}

bool testP2ProductionLightingProfileRouting() {
    RendererStatsScope statsScope;
    setGrayPalette();
    constexpr std::array<float, 3> cameraPositionA{-10.0f, 2.0f, 30.0f};
    constexpr std::array<float, 3> cameraPositionB{4.0f, 1.5f, 18.0f};
    sceneLightingProfile::P2DaylightPreviewFrameV1 profileFrameA{};
    sceneLightingProfile::P2DaylightPreviewFrameV1 profileFrameB{};
    if (!check(sceneLightingProfile::buildP2DaylightPreviewFrameV1(
                   VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY, 1,
                   cameraPositionA.data(), profileFrameA) &&
                   sceneLightingProfile::buildP2DaylightPreviewFrameV1(
                       VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY, 2,
                       cameraPositionB.data(), profileFrameB),
               "P2 camera light frame builder",
               "the camera-light preview frame was rejected"))
        return false;
    const VoodkaEnhancedLightingLightV1& cameraLightA =
        profileFrameA.lights[1];
    const VoodkaEnhancedLightingLightV1& cameraLightB =
        profileFrameB.lights[1];
    if (!check(cameraLightA.type == VK_ENHANCED_LIGHTING_LIGHT_POINT &&
                   cameraLightA.mobility ==
                       VK_ENHANCED_LIGHTING_MOBILITY_DYNAMIC &&
                   cameraLightA.casts_shadow == 0 &&
                   cameraLightA.radiometric_value > 0.0f &&
                   cameraLightA.range_m > 0.0f &&
                   cameraLightA.source_radius_m > 0.0f &&
                   profileFrameA.resolve.camera_position_world_m[0] ==
                       cameraPositionA[0] &&
                   profileFrameA.resolve.camera_position_world_m[1] ==
                       cameraPositionA[1] &&
                   profileFrameA.resolve.camera_position_world_m[2] ==
                       cameraPositionA[2] &&
                   cameraLightA.range_m == profileFrameA.frame.depth.far_m &&
                   cameraLightA.position_world_m[0] == cameraPositionA[0] &&
                   cameraLightA.position_world_m[1] == cameraPositionA[1] &&
                   cameraLightA.position_world_m[2] == cameraPositionA[2] &&
                   cameraLightB.position_world_m[0] == cameraPositionB[0] &&
                   cameraLightB.position_world_m[1] == cameraPositionB[1] &&
                   cameraLightB.position_world_m[2] == cameraPositionB[2],
               "P2 camera light follows frame camera",
               "the dynamic point emitter did not track camera position or enabled redundant on-axis shadows"))
        return false;

    sceneLightingProfile::VrWorldCameraLightPreviewFrameV1 p5ProfileFrame{};
    if (!check(sceneLightingProfile::buildP5CameraLightPreviewFrameV1(
                   VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY, 3,
                   cameraPositionA.data(), p5ProfileFrame),
               "P5 camera light frame builder",
               "the P5 camera-light preview frame was rejected"))
        return false;

    constexpr uint32_t cameraScenes[]{
        VK_RENDER_SCENE_P1, VK_RENDER_SCENE_P3,
        VK_RENDER_SCENE_P4, VK_RENDER_SCENE_P8};
    constexpr uint32_t cameraMaterialCounts[]{1, 1, 4, 2};
    for (size_t scene = 0; scene < std::size(cameraScenes); ++scene) {
        sceneLightingProfile::CameraGeometrySourcePreviewFrameV1 frame{};
        if (!check(sceneLightingProfile::buildCameraGeometrySourcePreviewFrameV1(
                       cameraScenes[scene], cameraMaterialCounts[scene], 4,
                       0.001f, 262.144f, frame) &&
                       frame.frame.material_count ==
                           cameraMaterialCounts[scene] &&
                       frame.frame.light_count == 2 &&
                       frame.frame.depth.near_m == 0.001f &&
                       frame.frame.depth.far_m == 262.144f &&
                       frame.resolve.camera_position_world_m[0] == 0.0f &&
                       frame.resolve.camera_position_world_m[1] == 0.0f &&
                       frame.resolve.camera_position_world_m[2] == 0.0f &&
                       frame.resolve.exposure_scale ==
                           (cameraScenes[scene] == VK_RENDER_SCENE_P1
                                ? sceneLightingProfile::
                                      kP1CameraGeometryExposureScaleV1
                                : 1.0f) &&
                       frame.resolve.tone_map ==
                           (cameraScenes[scene] == VK_RENDER_SCENE_P3
                                ? VK_ENHANCED_LIGHTING_TONE_MAP_LINEAR_CLAMP
                                : VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED) &&
                       frame.lights[1].type ==
                           VK_ENHANCED_LIGHTING_LIGHT_POINT &&
                       frame.lights[1].casts_shadow == 0 &&
                       frame.lights[1].position_world_m[0] == 0.0f &&
                       frame.lights[1].position_world_m[1] == 0.0f &&
                       frame.lights[1].position_world_m[2] == 0.0f &&
                       frame.lights[1].radiometric_value ==
                           (cameraScenes[scene] == VK_RENDER_SCENE_P3
                                ? sceneLightingProfile::
                                      kP3CameraGeometryLightIntensityWattsPerSteradianV1
                                : sceneLightingProfile::
                                      kCameraGeometryLightIntensityWattsPerSteradianV1) &&
                       frame.lights[0].radiometric_value ==
                            (cameraScenes[scene] == VK_RENDER_SCENE_P1
                                 ? sceneLightingProfile::
                                       kP1CameraGeometryAmbientIrradianceWattsPerSquareMeterV1
                             : cameraScenes[scene] == VK_RENDER_SCENE_P3
                                 ? sceneLightingProfile::
                                       kP3CameraGeometryAmbientIrradianceWattsPerSquareMeterV1
                                 : sceneLightingProfile::
                                       kCameraGeometryAmbientIrradianceWattsPerSquareMeterV1) &&
                        frame.lights[0].color_linear_rgb[0] ==
                            (cameraScenes[scene] == VK_RENDER_SCENE_P1
                                 ? sceneLightingProfile::
                                       kP1CameraGeometryAmbientColorLinearV1[0]
                             : cameraScenes[scene] == VK_RENDER_SCENE_P8
                                 ? sceneLightingProfile::
                                       kP8CameraGeometryAmbientColorLinearV1[0]
                                 : sceneLightingProfile::
                                       kCameraGeometryAmbientColorLinearV1[0]) &&
                        frame.lights[0].color_linear_rgb[1] ==
                            (cameraScenes[scene] == VK_RENDER_SCENE_P1
                                 ? sceneLightingProfile::
                                       kP1CameraGeometryAmbientColorLinearV1[1]
                             : cameraScenes[scene] == VK_RENDER_SCENE_P8
                                 ? sceneLightingProfile::
                                       kP8CameraGeometryAmbientColorLinearV1[1]
                                 : sceneLightingProfile::
                                       kCameraGeometryAmbientColorLinearV1[1]) &&
                        frame.lights[0].color_linear_rgb[2] ==
                            (cameraScenes[scene] == VK_RENDER_SCENE_P1
                                 ? sceneLightingProfile::
                                       kP1CameraGeometryAmbientColorLinearV1[2]
                             : cameraScenes[scene] == VK_RENDER_SCENE_P8
                                 ? sceneLightingProfile::
                                       kP8CameraGeometryAmbientColorLinearV1[2]
                                 : sceneLightingProfile::
                                       kCameraGeometryAmbientColorLinearV1[2]) &&
                       frame.materials[0].metallic_factor == 0.0f &&
                       frame.materials[0].base_color_linear_rgba[0] == 1.0f &&
                       frame.materials[0].base_color_linear_rgba[1] == 1.0f &&
                       frame.materials[0].base_color_linear_rgba[2] == 1.0f &&
                       frame.materials[0].shading_model ==
                           VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS,
                   "camera-source scene profile",
                   "a supported 3D camera scene did not receive a camera point light and dielectric materials"))
            return false;
    }
    sceneLightingProfile::CameraGeometrySourcePreviewFrameV1 unsupported{};
    if (!check(!sceneLightingProfile::buildCameraGeometrySourcePreviewFrameV1(
                   VK_RENDER_SCENE_P6, 1, 5, 0.001f, 262.144f,
                   unsupported),
               "camera-source 2D scene boundary",
               "the mesh-light profile accepted the indexed-only P6 effect"))
        return false;
    const VoodkaEnhancedLightingLightV1& p5CameraLight =
        p5ProfileFrame.lights[1];
    if (!check(p5CameraLight.type == VK_ENHANCED_LIGHTING_LIGHT_POINT &&
                   p5CameraLight.mobility ==
                       VK_ENHANCED_LIGHTING_MOBILITY_DYNAMIC &&
                   p5CameraLight.casts_shadow == 0 &&
                   p5CameraLight.position_world_m[0] == cameraPositionA[0] &&
                   p5CameraLight.position_world_m[1] == cameraPositionA[1] &&
                   p5CameraLight.position_world_m[2] == cameraPositionA[2] &&
                   p5CameraLight.range_m == p5ProfileFrame.frame.depth.far_m &&
                   p5ProfileFrame.materials[0].shading_model ==
                       VK_ENHANCED_LIGHTING_MODEL_UNLIT &&
                   p5ProfileFrame.materials[1].shading_model ==
                       VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS &&
                   p5ProfileFrame.materials[2].shading_model ==
                       VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS &&
                   p5ProfileFrame.materials[3].shading_model ==
                       VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS &&
                   p5ProfileFrame.materials[4].shading_model ==
                       VK_ENHANCED_LIGHTING_MODEL_UNLIT &&
                   p5ProfileFrame.lights[0].stable_id !=
                       profileFrameA.lights[0].stable_id &&
                   p5CameraLight.stable_id != cameraLightA.stable_id,
               "P5 camera light materials and identity",
               "P5 water/unused slots were lit or scene light identities aliased P2"))
        return false;

    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    const std::vector<uint8_t> texture(256u * 256u, 73);
    std::array<uint64_t, VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY> textureBases{};
    textureBases.fill(reinterpret_cast<uintptr_t>(texture.data()));
    Surface surface(5);
    surface.frame.camera_position[0] = -160;
    surface.frame.camera_position[1] = 32;
    surface.frame.camera_position[2] = 480;
    struct OutputModeReset {
        ~OutputModeReset() {
            vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
        }
    } outputModeReset;
    struct ProfileReset {
        ~ProfileReset() {
            vk_enhanced_set_scene_lighting_profile_v1(
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_DISABLED);
        }
    } profileReset;
    struct FrameReset {
        VoodkaRenderFrameContext* frame;
        VoodkaRenderWorkerContext* worker;
        bool active = false;
        ~FrameReset() {
            if (active) vk_enhanced_end_frame(frame, worker);
        }
        void end() {
            if (!active) return;
            vk_enhanced_end_frame(frame, worker);
            active = false;
        }
    } frameReset{&surface.frame, surface.worker.get()};
    const auto beginScene = [&](uint32_t sceneId, uint32_t modPos,
                                const VoodkaVrWorldProfileV1* profile) {
        const int result = vk_enhanced_begin_scene_frame_v1(
            &surface.frame, surface.worker.get(), sceneId, modPos, 1,
            textureBases.data(), static_cast<uint32_t>(textureBases.size()),
            profile);
        frameReset.active = result == 1;
        return result == 1;
    };
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0 &&
                   vk_enhanced_configure_aa_v1(&aaConfig) != 0 &&
                   vk_enhanced_configure(&config) != 0 &&
                   vk_enhanced_set_scene_input_mode_v1(
                       VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0 &&
                   vk_enhanced_set_scene_transform_mode_v1(
                       VK_ENHANCED_SCENE_TRANSFORM_MODE_FLOATING) != 0 &&
                   vk_enhanced_set_scene_lighting_profile_v1(
                       VK_ENHANCED_SCENE_LIGHTING_PROFILE_DISABLED) != 0,
               "P2 lighting profile setup",
               "renderer configuration or disabled profile setup failed"))
        return false;

    constexpr uint32_t toneMapModes[]{
        VK_ENHANCED_LIGHTING_TONE_MAP_LINEAR_CLAMP,
        VK_ENHANCED_LIGHTING_TONE_MAP_REINHARD,
        VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED};
    std::array<uint32_t, std::size(toneMapModes)> toneMapMaximumDeltas{};
    bool toneMapResolveTableAccurate = true;
    for (size_t mode = 0; mode < std::size(toneMapModes); ++mode) {
        toneMapResolveTableAccurate &=
            vk_enhanced_test_verify_tone_map_resolve_table_v1(
                toneMapModes[mode], &toneMapMaximumDeltas[mode]) != 0 &&
            toneMapMaximumDeltas[mode] <= 1u;
    }
    if (!check(toneMapResolveTableAccurate,
               "bounded tone-map resolve lookup",
               "a tone-map table exceeded one final sRGB byte versus the scalar reference"))
        return false;

    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0 &&
                   vk_enhanced_set_scene_lighting_profile_v1(
                       VK_ENHANCED_SCENE_LIGHTING_PROFILE_P2_DAYLIGHT_PREVIEW) ==
                       0 &&
                   vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0,
               "P2 lighting profile output contract",
               "the preview profile was accepted without RGBA output"))
        return false;

    VoodkaEnhancedRendererOptions displayConfig = config;
    displayConfig.color_space = VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB;
    if (!check(vk_enhanced_configure(&displayConfig) != 0 &&
                   vk_enhanced_set_scene_lighting_profile_v1(
                       VK_ENHANCED_SCENE_LIGHTING_PROFILE_P2_DAYLIGHT_PREVIEW) ==
                       0 &&
                   vk_enhanced_configure(&config) != 0,
               "P2 lighting profile color-space contract",
               "the preview profile was accepted outside linear-light mode"))
        return false;

    if (!check(beginScene(VK_RENDER_SCENE_P2, 0x0400,
                          &vk_vr_world_profile_p2),
               "P2 lighting profile default",
               "P2 lighting was active with the profile disabled"))
        return false;
    const uint32_t defaultProfileActive =
        vk_enhanced_lighting_frame_active_v1(surface.worker.get());
    frameReset.end();
    if (!check(defaultProfileActive == 0,
               "P2 lighting profile default",
               "P2 lighting was active with the profile disabled"))
        return false;

    if (!check(vk_enhanced_set_scene_lighting_profile_v1(
                   VK_ENHANCED_SCENE_LIGHTING_PROFILE_P2_DAYLIGHT_PREVIEW) != 0,
               "P2 lighting profile selection",
               "the opt-in profile was rejected for a linear enhanced frame"))
        return false;
    if (!check(beginScene(VK_RENDER_SCENE_P2, 0x0400,
                          &vk_vr_world_profile_p2),
               "P2 lighting profile activation",
               "P2 scene-frame startup failed with the preview selected"))
        return false;
    const uint32_t p2ProfileActive =
        vk_enhanced_lighting_frame_active_v1(surface.worker.get());
    const uint32_t p2ProfileActivationFailed =
        vk_enhanced_scene_lighting_profile_activation_failed_v1();
    const uint32_t inFrameProfileChange =
        vk_enhanced_set_scene_lighting_profile_v1(
            VK_ENHANCED_SCENE_LIGHTING_PROFILE_DISABLED);
    frameReset.end();
    if (!check(p2ProfileActive == 1 && p2ProfileActivationFailed == 0 &&
                   inFrameProfileChange == 0,
               "P2 lighting profile activation",
               "P2 failed to activate lighting, reported failure, or accepted an in-frame change"))
        return false;
    VoodkaEnhancedRayShadowStatsTestV1 cameraProfileShadowStats{};
    if (!check(vk_enhanced_test_get_ray_shadow_stats_v1(
                   &cameraProfileShadowStats) != 0 &&
                   cameraProfileShadowStats.enabled == 0 &&
                   cameraProfileShadowStats.rays == 0,
               "P2 camera light visibility",
               "the camera-coincident point source performed redundant BVH shadow queries"))
        return false;

    if (!check(beginScene(VK_RENDER_SCENE_P5, 0x1600,
                          &vk_vr_world_profile_p5),
               "P2 lighting profile scene scope",
               "P5 scene-frame startup failed with the P2 profile selected"))
        return false;
    const uint32_t p5ProfileActive =
        vk_enhanced_lighting_frame_active_v1(surface.worker.get());
    frameReset.end();
    if (!check(p5ProfileActive == 0,
               "P2 lighting profile scene scope",
               "the P2 profile activated lighting during P5"))
        return false;

    if (!check(vk_enhanced_set_scene_lighting_profile_v1(
                   VK_ENHANCED_SCENE_LIGHTING_PROFILE_P5_CAMERA_PREVIEW) != 0 &&
                   beginScene(VK_RENDER_SCENE_P5, 0x1600,
                              &vk_vr_world_profile_p5),
               "P5 lighting profile activation",
               "the opt-in profile was rejected or P5 frame startup failed"))
        return false;
    const uint32_t p5CameraProfileActive =
        vk_enhanced_lighting_frame_active_v1(surface.worker.get());
    const uint32_t p5CameraProfileActivationFailed =
        vk_enhanced_scene_lighting_profile_activation_failed_v1();
    frameReset.end();
    if (!check(p5CameraProfileActive == 1 &&
                   p5CameraProfileActivationFailed == 0,
               "P5 lighting profile activation",
               "P5 did not activate its camera-point profile cleanly"))
        return false;

    if (!check(beginScene(VK_RENDER_SCENE_P2, 0x0400,
                          &vk_vr_world_profile_p2),
               "P5 lighting profile scene scope",
               "P2 frame startup failed with the P5 profile selected"))
        return false;
    const uint32_t p2WithP5ProfileActive =
        vk_enhanced_lighting_frame_active_v1(surface.worker.get());
    frameReset.end();
    if (!check(p2WithP5ProfileActive == 0,
               "P5 lighting profile scene scope",
               "the P5 profile activated lighting during P2"))
        return false;

    if (!check(vk_enhanced_set_scene_lighting_profile_v1(
                   VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW) != 0 &&
                   beginScene(VK_RENDER_SCENE_P5, 0x1600,
                              &vk_vr_world_profile_p5),
               "P5 legacy-look profile activation",
               "the palette-preserving profile was rejected or P5 frame startup failed"))
        return false;
    const uint32_t legacyLookP5LightingActive =
        vk_enhanced_lighting_frame_active_v1(surface.worker.get());
    const uint32_t legacyLookP5ActivationFailed =
        vk_enhanced_scene_lighting_profile_activation_failed_v1();
    frameReset.end();
    if (!check(legacyLookP5LightingActive == 0 &&
                   legacyLookP5ActivationFailed == 0,
               "P5 legacy-look palette preservation",
               "the default legacy-look profile added a second HDR lighting pass to P5"))
        return false;
    const VoodkaEnhancedCameraProjectionV1 legacyLookP8Projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P8,
        0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    const int legacyLookP8SceneBegin = vk_enhanced_begin_scene_input_frame_v1(
        &surface.frame, surface.worker.get(), &legacyLookP8Projection);
    frameReset.active = legacyLookP8SceneBegin == 2;
    if (!check(legacyLookP8SceneBegin == 2,
               "P8 legacy-look profile activation",
               "P8 camera-space scene startup failed with the legacy-look profile selected"))
        return false;
    const uint32_t legacyLookP8LightingActive =
        vk_enhanced_lighting_frame_active_v1(surface.worker.get());
    const uint32_t legacyLookP8ActivationFailed =
        vk_enhanced_scene_lighting_profile_activation_failed_v1();
    frameReset.end();
    if (!check(legacyLookP8LightingActive == 0 &&
                   legacyLookP8ActivationFailed == 0,
               "P8 legacy-look palette preservation",
               "the default legacy-look profile added a second HDR lighting pass to P8"))
        return false;
    if (!check(beginScene(VK_RENDER_SCENE_P2, 0x0400,
                          &vk_vr_world_profile_p2),
               "legacy-look profile scene restoration",
               "P2 failed to begin after a legacy-palette scene"))
        return false;
    const uint32_t legacyLookP2Restored =
        vk_enhanced_lighting_frame_active_v1(surface.worker.get());
    const uint32_t legacyLookP2RestoreFailed =
        vk_enhanced_scene_lighting_profile_activation_failed_v1();
    frameReset.end();
    if (!check(legacyLookP2Restored == 1 && legacyLookP2RestoreFailed == 0,
               "legacy-look profile scene restoration",
               "P2 did not restore camera-source lighting after a legacy-palette scene"))
        return false;

    if (!check(vk_enhanced_set_scene_lighting_profile_v1(
                   VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW) !=
                       0 &&
                   beginScene(VK_RENDER_SCENE_P2, 0x0400,
                              &vk_vr_world_profile_p2),
               "unified camera-source P2 route",
               "the shared camera-source selection failed to start P2"))
        return false;
    const uint32_t unifiedP2LightingActive =
        vk_enhanced_lighting_frame_active_v1(surface.worker.get());
    const uint32_t unifiedP2ActivationFailed =
        vk_enhanced_scene_lighting_profile_activation_failed_v1();
    frameReset.end();
    if (!check(unifiedP2LightingActive == 1 &&
                   unifiedP2ActivationFailed == 0,
               "unified camera-source P2 route",
               "the shared profile did not install P2's camera-following light"))
        return false;
    if (!check(beginScene(VK_RENDER_SCENE_P5, 0x1600,
                          &vk_vr_world_profile_p5),
               "unified camera-source P5 route",
               "the shared camera-source selection failed to start P5"))
        return false;
    const uint32_t unifiedP5LightingActive =
        vk_enhanced_lighting_frame_active_v1(surface.worker.get());
    const uint32_t unifiedP5ActivationFailed =
        vk_enhanced_scene_lighting_profile_activation_failed_v1();
    frameReset.end();
    if (!check(unifiedP5LightingActive == 1 &&
                   unifiedP5ActivationFailed == 0,
               "unified camera-source P5 route",
               "the shared profile did not install P5's camera-following light"))
        return false;

    if (!check(vk_enhanced_set_scene_lighting_profile_v1(
                   VK_ENHANCED_SCENE_LIGHTING_PROFILE_DISABLED) != 0 &&
                   vk_enhanced_set_scene_lighting_profile_v1(
                       VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW +
                       3u) == 0,
               "P2 lighting profile reset",
               "profile reset failed or an unsupported profile was accepted"))
        return false;
    if (!check(beginScene(VK_RENDER_SCENE_P2, 0x0400,
                          &vk_vr_world_profile_p2),
               "P2 lighting profile opt-out",
               "P2 scene-frame startup failed after disabling lighting"))
        return false;
    const uint32_t p2AfterDisableActive =
        vk_enhanced_lighting_frame_active_v1(surface.worker.get());
    frameReset.end();
    if (!check(p2AfterDisableActive == 0,
               "P2 lighting profile opt-out",
               "P2 lighting remained active after the profile was disabled"))
        return false;

    if (!check(vk_enhanced_set_scene_lighting_profile_v1(
                   VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW) !=
                       0,
               "camera-source profile selection",
               "the opt-in profile was rejected for the camera-space adapter"))
        return false;
    const VoodkaEnhancedCameraProjectionV1 cameraProjection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1,
        0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    if (!check(vk_enhanced_set_scene_lighting_profile_v1(
                   VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_P1_PREVIEW) != 0,
               "legacy-look camera-source profile selection",
               "the default P1 palette-preserving profile was rejected"))
        return false;
    const int legacyP1SceneBegin = vk_enhanced_begin_scene_input_frame_v1(
        &surface.frame, surface.worker.get(), &cameraProjection);
    frameReset.active = legacyP1SceneBegin == 2;
    const uint32_t legacyP1LightingActive =
        vk_enhanced_lighting_frame_active_v1(surface.worker.get());
    frameReset.end();
    if (!check(legacyP1SceneBegin == 2 && legacyP1LightingActive == 0,
               "legacy P1 palette-preserving route",
               "P1 applied a second HDR lighting pass to its authored palette"))
        return false;
    if (!check(beginScene(VK_RENDER_SCENE_P2, 0x0400,
                          &vk_vr_world_profile_p2),
               "legacy-look profile camera-light restoration",
               "the P2 scene failed to begin after P1"))
        return false;
    const uint32_t legacyLookP2LightingActive =
        vk_enhanced_lighting_frame_active_v1(surface.worker.get());
    const uint32_t legacyLookP2ActivationFailed =
        vk_enhanced_scene_lighting_profile_activation_failed_v1();
    frameReset.end();
    if (!check(legacyLookP2LightingActive == 1 &&
                   legacyLookP2ActivationFailed == 0,
               "legacy-look profile camera-light restoration",
               "P2 did not restore camera-source lighting after P1"))
        return false;
    if (!check(vk_enhanced_set_scene_lighting_profile_v1(
                   VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW) != 0,
               "explicit camera-source profile selection",
               "the full lit preview could not be restored for the fixture"))
        return false;
    const bool cameraSampleCaptureEnabled =
        vk_enhanced_test_capture_lighting_samples(1) != 0;
    if (!check(cameraSampleCaptureEnabled,
               "camera-source sample capture",
               "the renderer rejected lighting sample capture"))
        return false;
    struct CameraSourceCaptureReset {
        ~CameraSourceCaptureReset() {
            vk_enhanced_test_capture_lighting_samples(0);
        }
    } cameraSourceCaptureReset;
    for (uint32_t y = 0; y < kHeight; ++y)
        std::fill_n(surface.pixels + static_cast<size_t>(y) * kPitch,
                    kWidth, 0x7f);
    /* P1 captures these source pixels before the indexed effect mutates the
     * screen. Make the source differ from the frame fallback so this checks
     * that the exact pre-effect image reaches the translucent compositor. */
    constexpr uint8_t capturedOverlaySourceIndex = 0x33;
    constexpr uint32_t bluePanePaletteOffset = 80u;
    constexpr uint32_t redPanePaletteOffset = 160u;
    constexpr uint8_t bluePaneEdgePaletteIndex = 132u;
    constexpr uint8_t redPaneEdgePaletteIndex = 212u;
    const uint8_t blueBackgroundPaletteIndex = static_cast<uint8_t>(
        capturedOverlaySourceIndex + bluePanePaletteOffset);
    const uint8_t redBackgroundPaletteIndex = static_cast<uint8_t>(
        capturedOverlaySourceIndex + redPanePaletteOffset);
    const std::array<uint8_t, 4> panePaletteIndices{
        blueBackgroundPaletteIndex, bluePaneEdgePaletteIndex,
        redBackgroundPaletteIndex, redPaneEdgePaletteIndex};
    const std::array<std::array<uint8_t, 3>, 4> panePaletteRgb6{{
        {{8, 20, 48}}, {{12, 26, 54}},
        {{52, 20, 16}}, {{56, 24, 16}}}};
    std::array<uint8_t, 12> savedPanePalette{};
    for (size_t entry = 0; entry < panePaletteIndices.size(); ++entry) {
        const size_t paletteOffset =
            static_cast<size_t>(panePaletteIndices[entry]) * 3u;
        for (size_t channel = 0; channel < 3; ++channel) {
            savedPanePalette[entry * 3u + channel] =
                g_palette[paletteOffset + channel];
            g_palette[paletteOffset + channel] =
                panePaletteRgb6[entry][channel];
        }
    }
    struct PanePaletteRestore {
        uint8_t* palette;
        const std::array<uint8_t, 4>& indices;
        const std::array<uint8_t, 12>& values;
        ~PanePaletteRestore() {
            for (size_t entry = 0; entry < indices.size(); ++entry) {
                const size_t paletteOffset =
                    static_cast<size_t>(indices[entry]) * 3u;
                for (size_t channel = 0; channel < 3; ++channel)
                    palette[paletteOffset + channel] =
                        values[entry * 3u + channel];
            }
        }
    } panePaletteRestore{
        g_palette.data(), panePaletteIndices, savedPanePalette};
    std::vector<uint8_t> capturedOverlaySource(
        static_cast<size_t>(kWidth) * kHeight,
        capturedOverlaySourceIndex);
    if (!check(vk_capture_legacy_indexed_overlay_source_v1(
                   capturedOverlaySource.data(),
                   static_cast<uint32_t>(capturedOverlaySource.size())) ==
                   VOODKA_SPRITE_STATUS_DRAWN,
               "camera-source pre-effect indexed snapshot",
               "the renderer rejected P1's original indexed source image")) {
        frameReset.end();
        return false;
    }
    /* P1 builds these screen-space layers before the camera triangles are
     * submitted. They must survive until presentation and composite over the
     * later lit geometry. */
    constexpr uint32_t overlayPixel = 100u * kWidth + 160u;
    constexpr uint32_t cameraBackgroundOverlayPixel = 100u * kWidth + 10u;
    constexpr uint32_t redPaneGeometryPixel = 100u * kWidth + 162u;
    constexpr uint32_t redPaneBackgroundPixel = 100u * kWidth + 12u;
    const std::array<VoodkaLegacyIndexedSpanV1, 6> cameraForegroundSpans{{
        {overlayPixel, 1, VOODKA_INDEXED_SPAN_ADD_OFFSET,
         static_cast<int32_t>(bluePanePaletteOffset)},
        {overlayPixel, 1, VOODKA_INDEXED_SPAN_SET,
         static_cast<int32_t>(bluePaneEdgePaletteIndex)},
        {cameraBackgroundOverlayPixel, 1, VOODKA_INDEXED_SPAN_ADD_OFFSET,
         static_cast<int32_t>(bluePanePaletteOffset)},
        {redPaneGeometryPixel, 1, VOODKA_INDEXED_SPAN_ADD_OFFSET,
         static_cast<int32_t>(redPanePaletteOffset)},
        {redPaneGeometryPixel, 1, VOODKA_INDEXED_SPAN_SET,
         static_cast<int32_t>(redPaneEdgePaletteIndex)},
        {redPaneBackgroundPixel, 1, VOODKA_INDEXED_SPAN_ADD_OFFSET,
         static_cast<int32_t>(redPanePaletteOffset)}}};
    const VoodkaLegacyIndexedSpanBatchV1 cameraForegroundBatch{
        sizeof(VoodkaLegacyIndexedSpanBatchV1),
        VOODKA_INDEXED_SPAN_BATCH_VERSION_1,
        cameraForegroundSpans.data(),
        static_cast<uint32_t>(cameraForegroundSpans.size()), 0};
    if (!check(vk_submit_legacy_indexed_span_batch_v1(
                   &cameraForegroundBatch) == VOODKA_SPRITE_STATUS_DRAWN,
               "camera-source early indexed overlay capture",
               "the renderer rejected P1's pre-geometry cut effect")) {
        frameReset.end();
        return false;
    }

    constexpr uint32_t earlySpriteOverlayPixel = 100u * kWidth + 161u;
    const std::array<uint8_t, 1> earlyCameraForegroundSpritePixels{{7}};
    VoodkaLegacyIndexedSpriteV1 earlyCameraForegroundSprite{};
    earlyCameraForegroundSprite.struct_size = sizeof(earlyCameraForegroundSprite);
    earlyCameraForegroundSprite.version = 1;
    earlyCameraForegroundSprite.source = earlyCameraForegroundSpritePixels.data();
    earlyCameraForegroundSprite.source_byte_length =
        earlyCameraForegroundSpritePixels.size();
    earlyCameraForegroundSprite.target = surface.pixels;
    earlyCameraForegroundSprite.target_byte_length =
        static_cast<uint64_t>(kPitch) * kHeight;
    earlyCameraForegroundSprite.source_width = 1;
    earlyCameraForegroundSprite.source_height = 1;
    earlyCameraForegroundSprite.source_row_stride_bytes = 1;
    earlyCameraForegroundSprite.target_width = kWidth;
    earlyCameraForegroundSprite.target_height = kHeight;
    earlyCameraForegroundSprite.target_row_stride_bytes = kPitch;
    earlyCameraForegroundSprite.destination_x = 163;
    earlyCameraForegroundSprite.destination_y = 100;
    earlyCameraForegroundSprite.key_mode = VOODKA_SPRITE_ALPHA_COLOR_KEY;
    earlyCameraForegroundSprite.index_operation = VOODKA_SPRITE_INDEX_ADD_OFFSET;
    earlyCameraForegroundSprite.index_offset = 31;
    if (!check(vk_submit_legacy_indexed_sprite_v1(
                   &earlyCameraForegroundSprite) == VOODKA_SPRITE_STATUS_DRAWN,
               "camera-source early sprite overlay capture",
               "the renderer rejected P1's pre-geometry keyed logo")) {
        frameReset.end();
        return false;
    }
    const std::array<uint8_t, 3> savedPaletteZero{
        g_palette[0], g_palette[1], g_palette[2]};
    g_palette[0] = 9;
    g_palette[1] = 23;
    g_palette[2] = 41;
    const int cameraSceneBegin = vk_enhanced_begin_scene_input_frame_v1(
        &surface.frame, surface.worker.get(), &cameraProjection);
    frameReset.active = cameraSceneBegin == 2;
    const uint32_t cameraProfileActive =
        vk_enhanced_lighting_frame_active_v1(surface.worker.get());
    const uint32_t cameraProfileActivationFailed =
        vk_enhanced_scene_lighting_profile_activation_failed_v1();
    if (!check(cameraSceneBegin == 2 && cameraProfileActive == 1 &&
                   cameraProfileActivationFailed == 0,
               "camera-source profile activation",
               "P1 camera-space frame did not activate its lighting snapshot")) {
        frameReset.end();
        vk_enhanced_test_capture_lighting_samples(0);
        return false;
    }

    constexpr uint32_t spriteOverlayPixel = 100u * kWidth + 161u;
    const std::array<uint8_t, 1> cameraForegroundSpritePixels{{7}};
    VoodkaLegacyIndexedSpriteV1 cameraForegroundSprite{};
    cameraForegroundSprite.struct_size = sizeof(cameraForegroundSprite);
    cameraForegroundSprite.version = 1;
    cameraForegroundSprite.source = cameraForegroundSpritePixels.data();
    cameraForegroundSprite.source_byte_length =
        cameraForegroundSpritePixels.size();
    cameraForegroundSprite.target = surface.pixels;
    cameraForegroundSprite.target_byte_length =
        static_cast<uint64_t>(kPitch) * kHeight;
    cameraForegroundSprite.source_width = 1;
    cameraForegroundSprite.source_height = 1;
    cameraForegroundSprite.source_row_stride_bytes = 1;
    cameraForegroundSprite.target_width = kWidth;
    cameraForegroundSprite.target_height = kHeight;
    cameraForegroundSprite.target_row_stride_bytes = kPitch;
    cameraForegroundSprite.destination_x = 161;
    cameraForegroundSprite.destination_y = 100;
    cameraForegroundSprite.key_mode = VOODKA_SPRITE_ALPHA_COLOR_KEY;
    cameraForegroundSprite.key_index = 0;
    cameraForegroundSprite.index_operation = VOODKA_SPRITE_INDEX_ADD_OFFSET;
    cameraForegroundSprite.index_offset = 31;
    if (!check(vk_submit_legacy_indexed_sprite_v1(
                   &cameraForegroundSprite) == VOODKA_SPRITE_STATUS_DRAWN,
               "camera-source foreground sprite capture",
               "the renderer did not retain the P1-style keyed logo")) {
        frameReset.end();
        return false;
    }

    VoodkaRenderMaterial cameraMaterial{};
    cameraMaterial.texture0 = texture.data();
    VoodkaRenderTriangle cameraTriangle{};
    cameraTriangle.material_index = 0;
    cameraTriangle.draw_sequence = 17;
    cameraTriangle.flags = 1;
    VoodkaEnhancedCameraTriangleInputV3 cameraTriangleInput{};
    cameraTriangleInput.struct_size = sizeof(cameraTriangleInput);
    cameraTriangleInput.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_3;
    cameraTriangleInput.vertex[0] = {-40.0, -20.0, 100.0,
                                     128.0, 100.0, 0.0, 0.0,
                                     0.0, 0.0, -1.0};
    cameraTriangleInput.vertex[1] = {40.0, -20.0, 100.0,
                                     128.0, 100.0, 0.0, 0.0,
                                     0.8, 0.0, -0.6};
    cameraTriangleInput.vertex[2] = {0.0, 40.0, 100.0,
                                     128.0, 100.0, 0.0, 0.0,
                                     0.0, 0.8, -0.6};
    vk_enhanced_submit_camera_triangle_v3(
        surface.worker.get(), &cameraTriangle, &cameraMaterial,
        &cameraTriangleInput);
    frameReset.end();
    VoodkaEnhancedLightingSampleTestV1 cameraLightingSample{};
    VoodkaEnhancedLightingRadianceTestV1 cameraLightingRadiance{};
    VoodkaEnhancedRendererStats cameraLightingStats{};
    const bool cameraSampleRead = vk_enhanced_test_get_lighting_sample(
        160, 100, &cameraLightingSample) != 0;
    const bool cameraRadianceRead = vk_enhanced_test_get_lighting_radiance(
        160, 100, &cameraLightingRadiance) != 0;
    VoodkaEnhancedLightingRadianceTestV1 centerGapLightingRadiance{};
    const bool centerGapRadianceRead = vk_enhanced_test_get_lighting_radiance(
        159, 100, &centerGapLightingRadiance) != 0;
    VoodkaEnhancedLightingRadianceTestV1 redPaneLightingRadiance{};
    const bool redPaneRadianceRead = vk_enhanced_test_get_lighting_radiance(
        162, 100, &redPaneLightingRadiance) != 0;
    const bool cameraStatsRead =
        vk_enhanced_get_last_stats(&cameraLightingStats) != 0;
    if (!(cameraSampleRead && cameraLightingSample.valid == 1 &&
          std::abs(cameraLightingSample.position_world_m[2] - 0.1f) <
              1.0e-5f && cameraLightingSample.normal_world[0] > 0.25f &&
          cameraLightingSample.normal_world[1] > 0.25f &&
          cameraLightingSample.normal_world[2] > -0.95f &&
          cameraLightingSample.normal_world[2] < -0.8f &&
          cameraRadianceRead && cameraLightingRadiance.valid == 1 &&
          cameraLightingRadiance.radiance_linear_rgb[0] > 0.0f &&
          cameraStatsRead && cameraLightingStats.primitive_count == 1 &&
          cameraLightingStats.fallback == 0 && surface.guardsIntact())) {
        std::fprintf(stderr,
            "[enhanced_renderer] camera source sample read=%u valid=%u position=(%.7f,%.7f,%.7f) normal=(%.7f,%.7f,%.7f) radianceRead=%u radianceValid=%u rgb=(%.7f,%.7f,%.7f) statsRead=%u primitives=%llu fallback=%llu guards=%u\n",
            cameraSampleRead ? 1u : 0u, cameraLightingSample.valid,
            cameraLightingSample.position_world_m[0],
            cameraLightingSample.position_world_m[1],
            cameraLightingSample.position_world_m[2],
            cameraLightingSample.normal_world[0],
            cameraLightingSample.normal_world[1],
            cameraLightingSample.normal_world[2],
            cameraRadianceRead ? 1u : 0u, cameraLightingRadiance.valid,
            cameraLightingRadiance.radiance_linear_rgb[0],
            cameraLightingRadiance.radiance_linear_rgb[1],
            cameraLightingRadiance.radiance_linear_rgb[2],
            cameraStatsRead ? 1u : 0u,
            static_cast<unsigned long long>(cameraLightingStats.primitive_count),
            static_cast<unsigned long long>(cameraLightingStats.fallback),
            surface.guardsIntact() ? 1u : 0u);
    }
    if (!check(cameraSampleRead && cameraLightingSample.valid == 1 &&
                   std::abs(cameraLightingSample.position_world_m[2] -
                            0.1f) < 1.0e-5f &&
                   cameraLightingSample.normal_world[0] > 0.25f &&
                   cameraLightingSample.normal_world[1] > 0.25f &&
                   cameraLightingSample.normal_world[2] > -0.95f &&
                   cameraLightingSample.normal_world[2] < -0.8f &&
                   cameraRadianceRead && cameraLightingRadiance.valid == 1 &&
                   cameraLightingRadiance.radiance_linear_rgb[0] > 0.0f &&
                   cameraStatsRead && cameraLightingStats.primitive_count == 1 &&
                   cameraLightingStats.fallback == 0 &&
                   surface.guardsIntact(),
               "camera-source perspective lighting",
               "camera-space geometry did not reach the PBR evaluator without fallback"))
        return false;

    std::vector<uint8_t> divergentIndexedFrame(
        static_cast<size_t>(kPitch) * kHeight, 0x7f);
    constexpr uint32_t cameraRevealMaskedPixel = 100u * kWidth + 150u;
    divergentIndexedFrame[100u * kPitch + 150u] = 0;
    if (!check(vk_capture_legacy_indexed_reveal_mask_v1(
                   divergentIndexedFrame.data(),
                   static_cast<uint32_t>(kWidth * kHeight)) ==
                   VOODKA_SPRITE_STATUS_DRAWN,
               "camera-source P1 reveal mask capture",
               "the renderer rejected the frame-local reveal mask"))
        return false;
    const uint32_t cameraSourcePresentationRoute =
        vk_enhanced_prepare_present_frame_v1(
            divergentIndexedFrame.data(), kPitch, g_palette.data(), nullptr);
    g_palette[0] = savedPaletteZero[0];
    g_palette[1] = savedPaletteZero[1];
    g_palette[2] = savedPaletteZero[2];
    VoodkaEnhancedRgbaFrameV1 cameraSourceRgba{};
    const bool cameraSourceRgbaRead =
        vk_enhanced_take_rgba_frame(&cameraSourceRgba) != 0;
    const auto expandPaletteChannel = [](uint8_t channel) {
        const uint32_t clamped = std::min<uint32_t>(channel, 63u);
        return static_cast<uint8_t>((clamped * 255u + 31u) / 63u);
    };
    const uint8_t expectedBackground[3]{
        expandPaletteChannel(g_palette[0x7f * 3u + 0]),
        expandPaletteChannel(g_palette[0x7f * 3u + 1]),
        expandPaletteChannel(g_palette[0x7f * 3u + 2])};
    const uint8_t expectedRevealPaletteZero[3]{
        expandPaletteChannel(9), expandPaletteChannel(23),
        expandPaletteChannel(41)};
    std::array<uint8_t, 3> blueGeometryTintSrgb{};
    std::array<uint8_t, 3> blueBackgroundTintSrgb{};
    std::array<uint8_t, 3> redGeometryTintSrgb{};
    std::array<uint8_t, 3> redBackgroundTintSrgb{};
    for (uint32_t channel = 0; channel < 3; ++channel) {
        blueGeometryTintSrgb[channel] = expandPaletteChannel(
            panePaletteRgb6[1][channel]);
        blueBackgroundTintSrgb[channel] = expandPaletteChannel(
            panePaletteRgb6[0][channel]);
        redGeometryTintSrgb[channel] = expandPaletteChannel(
            panePaletteRgb6[3][channel]);
        redBackgroundTintSrgb[channel] = expandPaletteChannel(
            panePaletteRgb6[2][channel]);
    }
    constexpr double glassPaneOpacity = 0.4;
    constexpr double glassPaneDestinationOpacity =
        1.0 - glassPaneOpacity;
    const auto decodeSrgb = [](uint8_t encoded) {
        const double value = encoded / 255.0;
        return value <= 0.04045
            ? value / 12.92
            : std::pow((value + 0.055) / 1.055, 2.4);
    };
    const uint8_t spriteForegroundIndex = static_cast<uint8_t>(7u + 31u);
    const uint8_t expectedSpriteForeground[3]{
        expandPaletteChannel(g_palette[spriteForegroundIndex * 3u + 0]),
        expandPaletteChannel(g_palette[spriteForegroundIndex * 3u + 1]),
        expandPaletteChannel(g_palette[spriteForegroundIndex * 3u + 2])};
    bool cameraBackgroundMatches = cameraSourceRgba.pixels != nullptr;
    bool cameraGeometryRemainsLit = false;
    bool cameraForegroundIsTranslucent =
        cameraSourceRgba.pixels != nullptr;
    bool cameraForegroundMatchesSceneLinearBlend =
        cameraSourceRgba.pixels != nullptr && cameraRadianceRead &&
        cameraLightingRadiance.valid == 1;
    bool cameraPanelBlendsSourceWithoutGeometry =
        cameraSourceRgba.pixels != nullptr;
    bool cameraCenterGapRemainsUntinted = cameraSourceRgba.pixels != nullptr &&
        centerGapRadianceRead && centerGapLightingRadiance.valid == 1;
    bool cameraRevealMasksGeometry = cameraSourceRgba.pixels != nullptr;
    std::array<uint8_t, 3> expectedSceneLinearForeground{};
    bool cameraSpriteOverlaysGeometry = cameraSourceRgba.pixels != nullptr;
    bool cameraEarlySpriteOverlaysGeometry =
        cameraSourceRgba.pixels != nullptr;
    if (cameraSourceRgba.pixels && cameraSourceRgba.byte_length >=
            static_cast<size_t>(kWidth) * kHeight * 4u) {
        const uint8_t* backgroundPixel = cameraSourceRgba.pixels;
        const uint8_t* foregroundPixel = cameraSourceRgba.pixels +
            static_cast<size_t>(overlayPixel) * 4u;
        const uint8_t* backgroundPanelPixel = cameraSourceRgba.pixels +
            static_cast<size_t>(cameraBackgroundOverlayPixel) * 4u;
        const uint8_t* redPaneGeometryPixelRgba = cameraSourceRgba.pixels +
            static_cast<size_t>(redPaneGeometryPixel) * 4u;
        const uint8_t* redPaneBackgroundPixelRgba = cameraSourceRgba.pixels +
            static_cast<size_t>(redPaneBackgroundPixel) * 4u;
        const uint8_t* revealMaskedPixel = cameraSourceRgba.pixels +
            static_cast<size_t>(cameraRevealMaskedPixel) * 4u;
        const uint8_t* spriteForegroundPixel = cameraSourceRgba.pixels +
            static_cast<size_t>(spriteOverlayPixel) * 4u;
        const uint8_t* earlySpritePixel = cameraSourceRgba.pixels +
            static_cast<size_t>(earlySpriteOverlayPixel) * 4u;
        const uint8_t* geometryPixel = cameraSourceRgba.pixels +
            (static_cast<size_t>(100) * kWidth + 162u) * 4u;
        const uint8_t* centerGapPixel = cameraSourceRgba.pixels +
            (static_cast<size_t>(100) * kWidth + 159u) * 4u;
        for (uint32_t channel = 0; channel < 3; ++channel) {
            cameraBackgroundMatches &=
                backgroundPixel[channel] == expectedBackground[channel];
            const double blueGeometryTint =
                decodeSrgb(blueGeometryTintSrgb[channel]);
            const double blueBackgroundTint =
                decodeSrgb(blueBackgroundTintSrgb[channel]);
            const double redGeometryTint =
                decodeSrgb(redGeometryTintSrgb[channel]);
            const double redBackgroundTint =
                decodeSrgb(redBackgroundTintSrgb[channel]);
            const double backgroundBlueComposite =
                decodeSrgb(expandPaletteChannel(
                    g_palette[0x7f * 3u + channel])) *
                    glassPaneDestinationOpacity +
                blueBackgroundTint * glassPaneOpacity;
            uint8_t expectedBlueBackgroundSrgb = 0;
            cameraPanelBlendsSourceWithoutGeometry &=
                lighting::encodeSrgb8Reference(
                    backgroundBlueComposite, expectedBlueBackgroundSrgb) ==
                    lighting::MathResult::Success &&
                std::abs(static_cast<int>(backgroundPanelPixel[channel]) -
                         static_cast<int>(expectedBlueBackgroundSrgb)) <= 1;
            cameraRevealMasksGeometry &= revealMaskedPixel[channel] ==
                expectedRevealPaletteZero[channel];
            cameraSpriteOverlaysGeometry &=
                spriteForegroundPixel[channel] ==
                    expectedSpriteForeground[channel];
            cameraEarlySpriteOverlaysGeometry &=
                earlySpritePixel[channel] == expectedSpriteForeground[channel];
            cameraGeometryRemainsLit |=
                geometryPixel[channel] != expectedBackground[channel];
            const double exposedCompositeRadiance =
                cameraLightingRadiance.radiance_linear_rgb[channel] *
                sceneLightingProfile::
                    kP1CameraGeometryExposureScaleV1;
            const double mapped = std::clamp(
                (exposedCompositeRadiance *
                 (2.51 * exposedCompositeRadiance + 0.03)) /
                    (exposedCompositeRadiance *
                         (2.43 * exposedCompositeRadiance + 0.59) + 0.14),
                0.0, 1.0);
            uint8_t toneMappedGeometrySrgb = 0;
            const bool geometryToneMapped =
                lighting::encodeSrgb8Reference(
                    mapped, toneMappedGeometrySrgb) ==
                lighting::MathResult::Success;
            const double displayLinearGeometry =
                decodeSrgb(toneMappedGeometrySrgb);
            const double compositedDisplayLinear =
                displayLinearGeometry * glassPaneDestinationOpacity +
                blueGeometryTint * glassPaneOpacity;
            uint8_t expectedCompositeSrgb = 0;
            cameraForegroundMatchesSceneLinearBlend &=
                geometryToneMapped &&
                lighting::encodeSrgb8Reference(compositedDisplayLinear,
                                               expectedCompositeSrgb) ==
                    lighting::MathResult::Success &&
                std::abs(static_cast<int>(foregroundPixel[channel]) -
                         static_cast<int>(expectedCompositeSrgb)) <= 1;
            expectedSceneLinearForeground[channel] = expectedCompositeSrgb;

            const double centerGapRadiance =
                centerGapLightingRadiance.radiance_linear_rgb[channel] *
                sceneLightingProfile::
                    kP1CameraGeometryExposureScaleV1;
            const double centerGapMapped = std::clamp(
                (centerGapRadiance * (2.51 * centerGapRadiance + 0.03)) /
                    (centerGapRadiance *
                         (2.43 * centerGapRadiance + 0.59) + 0.14),
                0.0, 1.0);
            uint8_t centerGapExpected = 0;
            cameraCenterGapRemainsUntinted &=
                lighting::encodeSrgb8Reference(
                    centerGapMapped, centerGapExpected) ==
                    lighting::MathResult::Success &&
                std::abs(static_cast<int>(centerGapPixel[channel]) -
                         static_cast<int>(centerGapExpected)) <= 1;

            const double redBackgroundComposite =
                decodeSrgb(expandPaletteChannel(
                    g_palette[0x7f * 3u + channel])) *
                    glassPaneDestinationOpacity +
                redBackgroundTint * glassPaneOpacity;
            uint8_t expectedRedBackgroundSrgb = 0;
            cameraPanelBlendsSourceWithoutGeometry &=
                lighting::encodeSrgb8Reference(
                    redBackgroundComposite, expectedRedBackgroundSrgb) ==
                    lighting::MathResult::Success &&
                std::abs(static_cast<int>(redPaneBackgroundPixelRgba[channel]) -
                         static_cast<int>(expectedRedBackgroundSrgb)) <= 1;

            const double redCompositeRadiance =
                redPaneLightingRadiance.radiance_linear_rgb[channel];
            const double redExposedRadiance = redCompositeRadiance *
                sceneLightingProfile::
                    kP1CameraGeometryExposureScaleV1;
            const double redMapped = std::clamp(
                (redExposedRadiance * (2.51 * redExposedRadiance + 0.03)) /
                    (redExposedRadiance *
                         (2.43 * redExposedRadiance + 0.59) + 0.14),
                0.0, 1.0);
            uint8_t redToneMappedGeometrySrgb = 0;
            const bool redGeometryToneMapped =
                lighting::encodeSrgb8Reference(
                    redMapped, redToneMappedGeometrySrgb) ==
                lighting::MathResult::Success;
            const double redDisplayLinearGeometry =
                decodeSrgb(redToneMappedGeometrySrgb);
            const double redCompositedDisplayLinear =
                redDisplayLinearGeometry * glassPaneDestinationOpacity +
                redGeometryTint * glassPaneOpacity;
            uint8_t expectedRedGeometrySrgb = 0;
            cameraForegroundMatchesSceneLinearBlend &= redPaneRadianceRead &&
                redPaneLightingRadiance.valid == 1 &&
                redGeometryToneMapped &&
                lighting::encodeSrgb8Reference(
                    redCompositedDisplayLinear, expectedRedGeometrySrgb) ==
                    lighting::MathResult::Success &&
                std::abs(static_cast<int>(
                             redPaneGeometryPixelRgba[channel]) -
                         static_cast<int>(expectedRedGeometrySrgb)) <= 1;
        }
        cameraForegroundIsTranslucent &=
            foregroundPixel[2] > foregroundPixel[0] &&
            redPaneGeometryPixelRgba[0] > redPaneGeometryPixelRgba[2];
    } else {
        cameraBackgroundMatches = false;
        cameraGeometryRemainsLit = false;
        cameraForegroundIsTranslucent = false;
        cameraPanelBlendsSourceWithoutGeometry = false;
        cameraCenterGapRemainsUntinted = false;
        cameraRevealMasksGeometry = false;
        cameraForegroundMatchesSceneLinearBlend = false;
        cameraSpriteOverlaysGeometry = false;
        cameraEarlySpriteOverlaysGeometry = false;
    }
    if (!cameraBackgroundMatches || !cameraGeometryRemainsLit ||
        !cameraForegroundIsTranslucent || !cameraSpriteOverlaysGeometry ||
        !cameraEarlySpriteOverlaysGeometry ||
        !cameraPanelBlendsSourceWithoutGeometry ||
        !cameraCenterGapRemainsUntinted ||
        !cameraRevealMasksGeometry ||
        !cameraForegroundMatchesSceneLinearBlend) {
        const uint8_t* foregroundPixel = cameraSourceRgba.pixels
            ? cameraSourceRgba.pixels + static_cast<size_t>(overlayPixel) * 4u
            : nullptr;
        const uint8_t* spritePixel = cameraSourceRgba.pixels
            ? cameraSourceRgba.pixels +
                  static_cast<size_t>(spriteOverlayPixel) * 4u
            : nullptr;
        std::fprintf(stderr,
            "[enhanced_renderer] camera presentation route=%u rgbaRead=%u pixels=%p bytes=%llu\n",
            cameraSourcePresentationRoute,
            cameraSourceRgbaRead ? 1u : 0u,
            static_cast<const void*>(cameraSourceRgba.pixels),
            static_cast<unsigned long long>(cameraSourceRgba.byte_length));
        std::fprintf(stderr,
            "[enhanced_renderer] camera composition background=%u lit=%u translucent-span=%u translucent-panel=%u reveal-mask=%u sprite=%u early-sprite=%u foreground=(%u,%u,%u) opaque-source=(%u,%u,%u) sprite-pixel=(%u,%u,%u) sprite-expected=(%u,%u,%u)\n",
            cameraBackgroundMatches ? 1u : 0u,
            cameraGeometryRemainsLit ? 1u : 0u,
            cameraForegroundIsTranslucent ? 1u : 0u,
            cameraPanelBlendsSourceWithoutGeometry ? 1u : 0u,
            cameraRevealMasksGeometry ? 1u : 0u,
            cameraSpriteOverlaysGeometry ? 1u : 0u,
            cameraEarlySpriteOverlaysGeometry ? 1u : 0u,
            foregroundPixel ? foregroundPixel[0] : 0u,
            foregroundPixel ? foregroundPixel[1] : 0u,
            foregroundPixel ? foregroundPixel[2] : 0u,
                static_cast<unsigned>(blueGeometryTintSrgb[0]),
                static_cast<unsigned>(blueGeometryTintSrgb[1]),
                static_cast<unsigned>(blueGeometryTintSrgb[2]),
            spritePixel ? spritePixel[0] : 0u,
            spritePixel ? spritePixel[1] : 0u,
            spritePixel ? spritePixel[2] : 0u,
            expectedSpriteForeground[0], expectedSpriteForeground[1],
            expectedSpriteForeground[2]);
        if (!cameraForegroundMatchesSceneLinearBlend)
            std::fprintf(stderr,
                "[enhanced_renderer] scene-linear span expected=(%u,%u,%u) radiance=(%.7f,%.7f,%.7f) palette_linear=(%u,%u,%u)\n",
                expectedSceneLinearForeground[0],
                expectedSceneLinearForeground[1],
                expectedSceneLinearForeground[2],
                cameraLightingRadiance.radiance_linear_rgb[0],
                cameraLightingRadiance.radiance_linear_rgb[1],
                cameraLightingRadiance.radiance_linear_rgb[2],
                static_cast<unsigned>(blueGeometryTintSrgb[0]),
                static_cast<unsigned>(blueGeometryTintSrgb[1]),
                static_cast<unsigned>(blueGeometryTintSrgb[2]));
    }
    if (!check(cameraSourcePresentationRoute ==
                       VK_ENHANCED_PRESENTATION_GEOMETRY &&
                   cameraSourceRgbaRead && cameraSourceRgba.pixels &&
                   cameraSourceRgba.width == kWidth &&
                   cameraSourceRgba.height == kHeight &&
                   cameraSourceRgba.format ==
                       VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB &&
                   cameraBackgroundMatches && cameraGeometryRemainsLit &&
                   cameraForegroundIsTranslucent &&
                   cameraPanelBlendsSourceWithoutGeometry &&
                   cameraCenterGapRemainsUntinted &&
                   cameraRevealMasksGeometry &&
                   cameraForegroundMatchesSceneLinearBlend &&
                   cameraSpriteOverlaysGeometry &&
                   cameraEarlySpriteOverlaysGeometry,
               "camera-source divergent-color presentation",
               "the PBR geometry, indexed background, or a screen-space overlay was not composed in the correct order"))
        return false;

    VoodkaEnhancedCameraTriangleInputV1 cameraTriangleInputV1{};
    cameraTriangleInputV1.struct_size = sizeof(cameraTriangleInputV1);
    cameraTriangleInputV1.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_1;
    cameraTriangleInputV1.vertex[0] = {-40, -20, 100,
                                       (100u << 16u) | 128u, 0};
    cameraTriangleInputV1.vertex[1] = {40, -20, 100,
                                       (100u << 16u) | 128u, 0};
    cameraTriangleInputV1.vertex[2] = {0, 40, 100,
                                       (100u << 16u) | 128u, 0};
    const int cameraSceneV1Begin = vk_enhanced_begin_scene_input_frame_v1(
        &surface.frame, surface.worker.get(), &cameraProjection);
    frameReset.active = cameraSceneV1Begin == 2;
    if (!check(cameraSceneV1Begin == 2 &&
                   vk_enhanced_lighting_frame_active_v1(
                       surface.worker.get()) == 1,
               "camera-source V1 activation",
               "the integer camera adapter failed to activate the profile")) {
        frameReset.end();
        return false;
    }
    vk_enhanced_submit_camera_triangle_v1(
        surface.worker.get(), &cameraTriangle, &cameraMaterial,
        &cameraTriangleInputV1);
    frameReset.end();
    VoodkaEnhancedLightingSampleTestV1 cameraLightingSampleV1{};
    VoodkaEnhancedRendererStats cameraLightingStatsV1{};
    const bool cameraSampleV1Read = vk_enhanced_test_get_lighting_sample(
        160, 100, &cameraLightingSampleV1) != 0;
    const bool cameraStatsV1Read =
        vk_enhanced_get_last_stats(&cameraLightingStatsV1) != 0;
    if (!check(cameraSampleV1Read && cameraLightingSampleV1.valid == 1 &&
                   std::abs(cameraLightingSampleV1.position_world_m[2] -
                            0.1f) < 1.0e-5f &&
                   cameraLightingSampleV1.normal_world[2] < -0.999f &&
                   cameraStatsV1Read &&
                   cameraLightingStatsV1.primitive_count == 1 &&
                   cameraLightingStatsV1.fallback == 0,
               "camera-source V1 perspective lighting",
               "integer camera input did not reach the lit raster path"))
        return false;

    VoodkaEnhancedRayShadowStatsTestV1 cameraSceneShadowStats{};
    if (!check(vk_enhanced_test_get_ray_shadow_stats_v1(
                   &cameraSceneShadowStats) != 0 &&
                   cameraSceneShadowStats.enabled == 0 &&
                   cameraSceneShadowStats.rays == 0,
               "camera-source visibility",
               "the coincident camera point source issued redundant shadow rays"))
        return false;

    for (uint32_t y = 0; y < kHeight; ++y)
        std::fill_n(surface.pixels + static_cast<size_t>(y) * kPitch,
                    kWidth, 0x7f);
    g_exactFallbackCalls = 0;
    const int changedPaletteSceneBegin =
        vk_enhanced_begin_scene_input_frame_v1(
            &surface.frame, surface.worker.get(), &cameraProjection);
    frameReset.active = changedPaletteSceneBegin == 2;
    if (!check(changedPaletteSceneBegin == 2,
               "camera-source late-palette setup",
               "the second camera-source frame failed to begin")) {
        frameReset.end();
        return false;
    }
    vk_enhanced_submit_camera_triangle_v3(
        surface.worker.get(), &cameraTriangle, &cameraMaterial,
        &cameraTriangleInput);
    frameReset.end();
    const std::vector<uint8_t> indexedBeforeUniformPalette =
        surface.logicalPixels();
    g_palette.fill(63);
    const uint32_t changedPalettePresentationRoute =
        vk_enhanced_prepare_present_frame_v1(
            surface.pixels, kPitch, g_palette.data(), nullptr);
    VoodkaEnhancedRgbaFrameV1 changedPaletteRgba{};
    const bool changedPaletteHasRgba =
        vk_enhanced_take_rgba_frame(&changedPaletteRgba) != 0;
    const std::vector<uint8_t> resolvedUniformPalette =
        surface.logicalPixels();
    if (!check(changedPalettePresentationRoute ==
                       VK_ENHANCED_PRESENTATION_COMPATIBILITY &&
                   !changedPaletteHasRgba && g_exactFallbackCalls == 0 &&
                   resolvedUniformPalette == indexedBeforeUniformPalette &&
                   surface.guardsIntact(),
               "camera-source late-palette indexed fallback",
               "a uniform palette transition did not preserve the indexed frame")) {
        setGrayPalette();
        return false;
    }
    setGrayPalette();
    const uint32_t restoredPalettePresentationRoute =
        vk_enhanced_prepare_present_frame_v1(
            surface.pixels, kPitch, g_palette.data(), nullptr);
    VoodkaEnhancedRgbaFrameV1 restoredPaletteRgba{};
    const bool restoredPaletteHasRgba =
        vk_enhanced_take_rgba_frame(&restoredPaletteRgba) != 0;
    const std::vector<uint8_t> restoredIndexedFrame =
        surface.logicalPixels();
    const uint8_t expectedRestoredChannel =
        expandPaletteChannel(
            g_palette[indexedBeforeUniformPalette.front() * 3u]);
    const bool restoredPaletteKeepsBase =
        restoredPaletteRgba.pixels &&
        restoredPaletteRgba.pixels[0] == expectedRestoredChannel &&
        restoredPaletteRgba.pixels[1] ==
            expandPaletteChannel(
                g_palette[indexedBeforeUniformPalette.front() * 3u + 1u]) &&
        restoredPaletteRgba.pixels[2] ==
            expandPaletteChannel(
                g_palette[indexedBeforeUniformPalette.front() * 3u + 2u]) &&
        restoredIndexedFrame == indexedBeforeUniformPalette;
    if (!check(restoredPalettePresentationRoute ==
                       VK_ENHANCED_PRESENTATION_COMPATIBILITY &&
                   restoredPaletteHasRgba && restoredPaletteKeepsBase &&
                   surface.guardsIntact(),
               "camera-source palette restoration",
               "the prior indexed frame was lost when the palette became nonuniform again"))
        return false;

    for (uint32_t y = 0; y < kHeight; ++y)
        std::fill_n(surface.pixels + static_cast<size_t>(y) * kPitch,
                    kWidth, 0x7f);
    g_exactFallbackCalls = 0;
    g_projectedFallbackCalls[0] = 0;
    g_projectedFallbackOrder.clear();
    g_exactFallbackWriteFrameTarget = true;
    const int changedNonuniformSceneBegin =
        vk_enhanced_begin_scene_input_frame_v1(
            &surface.frame, surface.worker.get(), &cameraProjection);
    frameReset.active = changedNonuniformSceneBegin == 2;
    if (!check(changedNonuniformSceneBegin == 2,
               "camera-source nonuniform-palette setup",
               "the nonuniform palette frame failed to begin")) {
        frameReset.end();
        g_exactFallbackWriteFrameTarget = false;
        setGrayPalette();
        return false;
    }
    vk_enhanced_submit_camera_triangle_v3(
        surface.worker.get(), &cameraTriangle, &cameraMaterial,
        &cameraTriangleInput);
    frameReset.end();
    const bool deferredFallbackBeforePresentation = g_exactFallbackCalls == 0;
    for (uint32_t entry = 0; entry < 256; ++entry) {
        g_palette[entry * 3u + 0] = static_cast<uint8_t>(entry % 64u);
        g_palette[entry * 3u + 1] = static_cast<uint8_t>((entry * 3u) % 64u);
        g_palette[entry * 3u + 2] = static_cast<uint8_t>((entry * 7u) % 64u);
    }
    const uint32_t changedNonuniformPresentationRoute =
        vk_enhanced_prepare_present_frame_v1(
            surface.pixels, kPitch, g_palette.data(), nullptr);
    g_exactFallbackWriteFrameTarget = false;
    const std::vector<uint8_t> resolvedNonuniformPalette =
        surface.logicalPixels();
    std::vector<uint8_t> expectedNonuniformPalette(
        static_cast<size_t>(kWidth) * kHeight, 0x7f);
    expectedNonuniformPalette[0] = 11;
    if (!check(deferredFallbackBeforePresentation &&
                   changedNonuniformPresentationRoute ==
                       VK_ENHANCED_PRESENTATION_COMPATIBILITY &&
                   g_projectedFallbackCalls[0] == 1 &&
                   g_projectedFallbackOrder.size() == 1 &&
                   g_projectedFallbackOrder[0] == cameraTriangle.attr0[0] &&
                   g_exactFallbackCalls == 1 &&
                   resolvedNonuniformPalette == expectedNonuniformPalette &&
                   surface.guardsIntact(),
               "camera-source deferred palette fallback",
               "nonuniform palette change did not replay the exact scene callback into the complete indexed surface")) {
        setGrayPalette();
        return false;
    }
    g_projectedFallbackCalls[0] = 0;
    g_projectedFallbackOrder.clear();
    setGrayPalette();

    if (!check(vk_enhanced_set_scene_lighting_profile_v1(
                   VK_ENHANCED_SCENE_LIGHTING_PROFILE_DISABLED) != 0,
               "camera-source profile reset",
               "the camera-source preview could not be disabled"))
        return false;

    std::puts("[enhanced_renderer] unified camera-source profile presents divergent PBR output, activates P1/P2/P3/P4/P5/P8, and disables redundant camera-coincident shadow rays");
    return true;
}

bool testP2TorusMeshAttributeAdapter() {
    RendererStatsScope statsScope;
    std::ifstream fixture(VOODKA_P2_TORUS_FIXTURE_PATH, std::ios::binary);
    if (!check(static_cast<bool>(fixture), "P2 torus fixture",
               "the authored TORUS.V3D source fixture could not be opened"))
        return false;
    fixture.seekg(0, std::ios::end);
    const std::streamoff fixtureBytes = fixture.tellg();
    constexpr uint32_t kV3dHeaderBytes = 9u * sizeof(uint32_t);
    if (!check(fixtureBytes >= static_cast<std::streamoff>(kV3dHeaderBytes),
               "P2 torus fixture", "the authored V3D header is truncated"))
        return false;
    std::vector<uint8_t> source(static_cast<size_t>(fixtureBytes));
    fixture.seekg(0, std::ios::beg);
    fixture.read(reinterpret_cast<char*>(source.data()),
                 static_cast<std::streamsize>(source.size()));
    uint32_t type = 0;
    uint32_t vertexCount = 0;
    uint32_t faceCount = 0;
    std::memcpy(&type, source.data(), sizeof(type));
    std::memcpy(&vertexCount, source.data() + sizeof(uint32_t),
                sizeof(vertexCount));
    std::memcpy(&faceCount, source.data() + 2u * sizeof(uint32_t),
                sizeof(faceCount));
    const uint64_t vertexBytes = static_cast<uint64_t>(vertexCount) *
                                 3u * sizeof(int32_t);
    const uint64_t faceBytes = static_cast<uint64_t>(faceCount) *
                               3u * sizeof(uint32_t);
    const uint64_t sourceFaceOffset = kV3dHeaderBytes + vertexBytes;
    if (!check(static_cast<bool>(fixture) && type == 2 && vertexCount > 0 &&
                   vertexCount <= VK_ENHANCED_P2_WORLD_VERTEX_CAPACITY &&
                   faceCount > 0 &&
                   sourceFaceOffset <= source.size() &&
                   faceBytes <= source.size() - sourceFaceOffset,
               "P2 torus fixture",
               "the authored PHONG mesh exceeds its declared V3D bounds"))
        return false;

    constexpr uint32_t kObjectOffset = 0x1000;
    constexpr uint32_t kFaceOffset = 0x2002;
    std::vector<uint8_t> arena(ENGINE_MEMORY_ARENA_SIZE_BYTES, 0);
    const uint32_t objectType = type;
    std::memcpy(arena.data() + kObjectOffset, &objectType,
                sizeof(objectType));
    std::memcpy(arena.data() + kObjectOffset + 4, &vertexCount,
                sizeof(vertexCount));
    std::memcpy(arena.data() + kObjectOffset + 8, &faceCount,
                sizeof(faceCount));
    std::memcpy(arena.data() + kObjectOffset + 40, &kFaceOffset,
                sizeof(kFaceOffset));
    const uint8_t* sourceVertices = source.data() + kV3dHeaderBytes;
    const uint8_t* sourceFaces = source.data() + sourceFaceOffset;
    std::memcpy(arena.data() + kFaceOffset, sourceFaces,
                static_cast<size_t>(faceBytes));
    Surface surface(5);
    if (!check(vk_enhanced_configure_aa_v1(&VoodkaEnhancedAAConfigV1{
                   sizeof(VoodkaEnhancedAAConfigV1),
                   VK_ENHANCED_AA_CONFIG_VERSION_1,
                   VK_ENHANCED_AA_NONE,
                   VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
                       VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
                   0, 0}) != 0,
               "P2 torus adapter setup", "AA configuration failed"))
        return false;
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0 &&
                   vk_enhanced_configure(&config) != 0,
               "P2 torus adapter setup", "renderer configuration failed"))
        return false;
    setGrayPalette();
    const std::vector<uint8_t> texture(256u * 256u, 73);
    std::array<uint64_t, VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY> textureBases{};
    textureBases.fill(reinterpret_cast<uintptr_t>(texture.data()));
    if (!check(vk_enhanced_begin_scene_frame_v1(
                   &surface.frame, surface.worker.get(), VK_RENDER_SCENE_P2,
                   0x0400, 1, textureBases.data(),
                   static_cast<uint32_t>(textureBases.size()),
                   &vk_vr_world_profile_p2) == 1,
               "P2 torus frame setup",
               "the P2 scene frame contract could not be established"))
        return false;
    auto* worldHeader = surface.worker->scratch + RWS_P2_WORLD_POSITIONS;
    std::memcpy(worldHeader + P2W_COUNT, &vertexCount, sizeof(vertexCount));
    const uint32_t worldStatus = 1;
    std::memcpy(worldHeader + P2W_STATUS, &worldStatus, sizeof(worldStatus));
    auto* worldPositions = reinterpret_cast<int32_t*>(
        worldHeader + P2W_POSITIONS);
    for (uint32_t vertex = 0; vertex < vertexCount; ++vertex) {
        for (uint32_t axis = 0; axis < 3; ++axis) {
            int32_t sourcePosition = 0;
            std::memcpy(&sourcePosition,
                sourceVertices +
                    (static_cast<size_t>(vertex) * 3u + axis) *
                        sizeof(sourcePosition),
                sizeof(sourcePosition));
            const int64_t scaled = static_cast<int64_t>(sourcePosition) *
                VK_ENHANCED_P2_SOURCE_UNITS_PER_METER;
            if (!check(scaled >= std::numeric_limits<int32_t>::min() &&
                           scaled <= std::numeric_limits<int32_t>::max(),
                       "P2 torus fixture",
                       "the authored source vertex exceeds the port's fixed-point range"))
                return false;
            worldPositions[static_cast<size_t>(vertex) * 3u + axis] =
                static_cast<int32_t>(scaled);
        }
    }
    const uint8_t* authoredFaces = arena.data() + kFaceOffset;
    const auto faceIndex = [authoredFaces](uint32_t face, uint32_t corner) {
        uint32_t index = 0;
        const size_t byteOffset =
            (static_cast<size_t>(face) * 3u + corner) * sizeof(index);
        std::memcpy(&index, authoredFaces + byteOffset, sizeof(index));
        return index;
    };
    std::vector<uint8_t> hasNondegenerateFace(vertexCount, 0);
    std::vector<uint8_t> referenced(vertexCount, 0);
    uint32_t invalidIndices = 0;
    uint32_t degenerateFaceCount = 0;
    for (uint32_t face = 0; face < faceCount; ++face) {
        const uint32_t i0 = faceIndex(face, 0);
        const uint32_t i1 = faceIndex(face, 1);
        const uint32_t i2 = faceIndex(face, 2);
        if (i0 >= vertexCount || i1 >= vertexCount || i2 >= vertexCount) {
            ++invalidIndices;
            continue;
        }
        referenced[i0] = referenced[i1] = referenced[i2] = 1;
        const int32_t* p0 = worldPositions + static_cast<size_t>(i0) * 3u;
        const int32_t* p1 = worldPositions + static_cast<size_t>(i1) * 3u;
        const int32_t* p2 = worldPositions + static_cast<size_t>(i2) * 3u;
        const double abx = static_cast<double>(p1[0]) - p0[0];
        const double aby = static_cast<double>(p1[1]) - p0[1];
        const double abz = static_cast<double>(p1[2]) - p0[2];
        const double acx = static_cast<double>(p2[0]) - p0[0];
        const double acy = static_cast<double>(p2[1]) - p0[1];
        const double acz = static_cast<double>(p2[2]) - p0[2];
        const double nx = aby * acz - abz * acy;
        const double ny = abz * acx - abx * acz;
        const double nz = abx * acy - aby * acx;
        if (nx == 0.0 && ny == 0.0 && nz == 0.0) {
            ++degenerateFaceCount;
        } else {
            hasNondegenerateFace[i0] = 1;
            hasNondegenerateFace[i1] = 1;
            hasNondegenerateFace[i2] = 1;
        }
    }
    if (!check(invalidIndices == 0, "P2 torus face indices",
               "the authored mesh contains an index outside its vertex table"))
        return false;
    const uint32_t normalResult = vk_enhanced_prepare_p2_world_normals_v1(
        surface.worker.get(), arena.data(), kObjectOffset);
    if (!check(normalResult == 1,
               "P2 torus indexed normals",
               "the authored TORUS.V3D faces did not build finite normals"))
        return false;

    const auto* normals = reinterpret_cast<const double*>(
        surface.worker->scratch + RWS_P2_WORLD_NORMALS);
    for (uint32_t vertex = 0; vertex < vertexCount; ++vertex) {
        if (!referenced[vertex]) continue;
        const size_t offset = static_cast<size_t>(vertex) * 3u;
        const double length = std::sqrt(
            normals[offset] * normals[offset] +
            normals[offset + 1u] * normals[offset + 1u] +
            normals[offset + 2u] * normals[offset + 2u]);
        const bool expectedNormal = hasNondegenerateFace[vertex]
            ? std::isfinite(length) && std::abs(length - 1.0) < 1.0e-12
            : length == 0.0;
        if (!check(expectedNormal,
                   "P2 torus normal table",
                   "an authored vertex normal disagrees with its nondegenerate incident faces"))
            return false;
    }

    VoodkaEnhancedTriangleInputV2 camera{};
    camera.struct_size = sizeof(camera);
    camera.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
    camera.vertex[0] = {-32, -24, 32, 0};
    camera.vertex[1] = {32, -24, 32, 0};
    camera.vertex[2] = {0, 24, 32, 0};
    VoodkaRenderMaterial material{};
    material.texture0 = texture.data();
    VoodkaRenderTriangle exactTriangle{};
    exactTriangle.material_index = 0;
    exactTriangle.flags = 1;
    constexpr uint64_t instanceId = 17;
    for (uint32_t face = 0; face < faceCount; ++face) {
        VoodkaEnhancedP2LightingTriangleV1 p2Lighting{};
        p2Lighting.struct_size = sizeof(p2Lighting);
        p2Lighting.version = VK_ENHANCED_P2_LIGHTING_TRIANGLE_VERSION_1;
        p2Lighting.vertex_index[0] = faceIndex(face, 0);
        p2Lighting.vertex_index[1] = faceIndex(face, 1);
        p2Lighting.vertex_index[2] = faceIndex(face, 2);
        p2Lighting.instance_id = instanceId;
        p2Lighting.primitive_id = (instanceId << 32) | (face + 1u);
        p2Lighting.geometry_revision = 1;
        const uint32_t i0 = faceIndex(face, 0);
        const uint32_t i1 = faceIndex(face, 1);
        const uint32_t i2 = faceIndex(face, 2);
        const int32_t* p0 = worldPositions + static_cast<size_t>(i0) * 3u;
        const int32_t* p1 = worldPositions + static_cast<size_t>(i1) * 3u;
        const int32_t* p2 = worldPositions + static_cast<size_t>(i2) * 3u;
        const double abx = static_cast<double>(p1[0]) - p0[0];
        const double aby = static_cast<double>(p1[1]) - p0[1];
        const double abz = static_cast<double>(p1[2]) - p0[2];
        const double acx = static_cast<double>(p2[0]) - p0[0];
        const double acy = static_cast<double>(p2[1]) - p0[1];
        const double acz = static_cast<double>(p2[2]) - p0[2];
        const double nx = aby * acz - abz * acy;
        const double ny = abz * acx - abx * acz;
        const double nz = abx * acy - aby * acx;
        VoodkaEnhancedTriangleInputV2 faceCamera = camera;
        if (nx == 0.0 && ny == 0.0 && nz == 0.0) {
            faceCamera.vertex[0] = {0, 0, 32, 0};
            faceCamera.vertex[1] = {0, 0, 64, 0};
            faceCamera.vertex[2] = {0, 0, 96, 0};
        }
        vk_enhanced_submit_p2_lighting_triangle_v1(
            surface.worker.get(), &exactTriangle, &material, &faceCamera,
            &p2Lighting);
    }
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());
    VoodkaEnhancedRendererStats stats{};
    VoodkaEnhancedGeometryProfileV1 geometryStats{};
    const bool statsRead = vk_enhanced_get_last_stats(&stats) != 0;
    const bool geometryRead =
        vk_enhanced_get_last_geometry_profile_v1(&geometryStats) != 0;
    const bool allFacesValid = statsRead && geometryRead &&
        stats.fallback == 0 &&
        stats.primitive_count >= faceCount - degenerateFaceCount &&
        geometryStats.prepared_triangles >= faceCount - degenerateFaceCount &&
        surface.at(160, 100) != 5 && surface.guardsIntact();
    if (!allFacesValid)
        std::fprintf(stderr,
            "[enhanced_renderer] TORUS submit audit stats=%u geometry=%u fallback=%llu primitives=%llu prepared=%llu rejected=%llu degenerateFaces=%u center=%u guards=%u\n",
            statsRead ? 1u : 0u, geometryRead ? 1u : 0u,
            static_cast<unsigned long long>(stats.fallback),
            static_cast<unsigned long long>(stats.primitive_count),
            static_cast<unsigned long long>(geometryStats.prepared_triangles),
            static_cast<unsigned long long>(geometryStats.rejected_triangles),
            degenerateFaceCount, surface.at(160, 100),
            surface.guardsIntact() ? 1u : 0u);
    if (!check(allFacesValid,
               "P2 torus all-face submission",
               "an authored TORUS.V3D face rejected lighting attributes or fell back"))
        return false;
    std::printf("[enhanced_renderer] authored TORUS.V3D mesh: %u vertices, %u faces (%u degenerate); valid area-weighted normals and zero-area routing preserve enhanced submission without fallback\n",
                vertexCount, faceCount, degenerateFaceCount);
    return true;
}

bool testPerspectiveLightingAttributes() {
    RendererStatsScope statsScope;
    setGrayPalette();
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    const VoodkaEnhancedCameraProjectionV1 projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1, 0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED) != 0 &&
                   vk_enhanced_configure_aa_v1(&aaConfig) != 0 &&
                   vk_enhanced_configure(&config) != 0 &&
                   vk_enhanced_set_scene_input_mode_v1(
                       VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0 &&
                   vk_enhanced_test_capture_lighting_samples(1) != 0,
               "perspective lighting attributes",
               "renderer or test capture configuration failed"))
        return false;
    struct CaptureReset {
        ~CaptureReset() { vk_enhanced_test_capture_lighting_samples(0); }
    } captureReset;

    using Positions = std::array<std::array<int32_t, 3>, 3>;
    using Normals = std::array<std::array<float, 3>, 3>;
    struct LightingJob {
        VoodkaEnhancedTriangleInputV2 camera{};
        VoodkaEnhancedLightingTriangleV1 lighting{};
    };
    const auto makeJob = [&](const Positions& positions,
                             const Normals& normals,
                             uint64_t instanceId, uint64_t primitiveId) {
        LightingJob job{};
        job.camera.struct_size = sizeof(job.camera);
        job.camera.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
        job.lighting.struct_size = sizeof(job.lighting);
        job.lighting.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
        job.lighting.material_index = 0;
        job.lighting.instance_id = instanceId;
        job.lighting.primitive_id = primitiveId;
        job.lighting.geometry_revision = 1;
        for (size_t vertex = 0; vertex < 3; ++vertex) {
            job.camera.vertex[vertex] = {
                positions[vertex][0], positions[vertex][1],
                positions[vertex][2], 0};
            for (size_t axis = 0; axis < 3; ++axis) {
                job.lighting.vertex[vertex].position_world_m[axis] =
                    static_cast<float>(positions[vertex][axis]);
                job.lighting.vertex[vertex].normal_world[axis] =
                    normals[vertex][axis];
            }
        }
        return job;
    };
    const auto renderJob = [&](const LightingJob& job,
                               const std::vector<uint8_t>& texture,
                               Surface& target) {
        if (vk_enhanced_begin_scene_input_frame_v1(
                &target.frame, target.worker.get(), &projection) != 2)
            return false;
        VoodkaRenderMaterial material{};
        material.texture0 = texture.data();
        VoodkaRenderTriangle exactTriangle{};
        exactTriangle.material_index = 0;
        exactTriangle.flags = 1;
        vk_enhanced_submit_lighting_triangle_v1(
            target.worker.get(), &exactTriangle, &material, &job.camera,
            &job.lighting);
        vk_enhanced_end_frame(&target.frame, target.worker.get());
        VoodkaEnhancedRendererStats stats{};
        const bool statsRead = vk_enhanced_get_last_stats(&stats) != 0;
        const bool valid = statsRead && stats.fallback == 0 &&
            stats.primitive_count != 0 && target.guardsIntact();
        if (!valid)
            std::fprintf(stderr,
                "[enhanced_renderer] lighting attribute frame stats read=%u primitives=%llu fallback=%llu guards=%u\n",
                statsRead ? 1u : 0u,
                static_cast<unsigned long long>(stats.primitive_count),
                static_cast<unsigned long long>(stats.fallback),
                target.guardsIntact() ? 1u : 0u);
        return valid;
    };
    const std::vector<uint8_t> planeTexture(256u * 256u, 73);
    const Normals planeNormals{{{{0.0f, 0.0f, -1.0f}},
                                {{0.0f, 0.0f, -1.0f}},
                                {{0.0f, 0.0f, -1.0f}}}};
    const Positions planePositions{{{{-32, -24, 128}},
                                    {{32, -24, 128}},
                                    {{0, 24, 128}}}};
    const LightingJob plane = makeJob(planePositions, planeNormals, 11, 101);
    Surface planeSurface(5);
    if (!check(renderJob(plane, planeTexture, planeSurface),
               "perspective plane attributes",
               "plane lighting triangle failed enhanced preparation"))
        return false;

    uint32_t planeSamples = 0;
    for (uint32_t y = 0; y < kHeight; ++y) {
        for (uint32_t x = 0; x < kWidth; ++x) {
            VoodkaEnhancedLightingSampleTestV1 sample{};
            if (!vk_enhanced_test_get_lighting_sample(x, y, &sample))
                continue;
            ++planeSamples;
            const double expectedX =
                (static_cast<double>(x) + 0.5 - 160.0) * 128.0 / 100.0;
            const double expectedY =
                (static_cast<double>(y) + 0.5 - 100.0) * 128.0 / 100.0;
            if (!check(sample.primitive_id == 101 &&
                           std::abs(sample.position_world_m[0] - expectedX) <
                               1.0e-4 &&
                           std::abs(sample.position_world_m[1] - expectedY) <
                               1.0e-4 &&
                           std::abs(sample.position_world_m[2] - 128.0) <
                               1.0e-4 &&
                           std::abs(sample.view_depth_m - 128.0f) < 1.0e-4f &&
                           std::abs(sample.normal_world[0]) < 1.0e-6f &&
                           std::abs(sample.normal_world[1]) < 1.0e-6f &&
                           std::abs(sample.normal_world[2] + 1.0f) < 1.0e-6f,
                       "perspective plane attributes",
                       "world position, view depth, or constant normal differs from the analytic plane"))
                return false;
        }
    }
    if (!check(planeSamples > 500,
               "perspective plane coverage",
               "the analytic plane produced too few depth-winning samples"))
        return false;

    const Positions clippedPlanePositions{{{{-240, -24, 128}},
                                           {{40, -24, 128}},
                                           {{0, 24, 128}}}};
    const LightingJob clippedPlane =
        makeJob(clippedPlanePositions, planeNormals, 12, 102);
    Surface clippedPlaneSurface(5);
    if (!check(renderJob(clippedPlane, planeTexture, clippedPlaneSurface),
               "clipped plane attributes",
               "the plane crossing the left clip plane failed"))
        return false;
    uint32_t clippedPlaneSamples = 0;
    for (uint32_t y = 0; y < kHeight; ++y) {
        for (uint32_t x = 0; x < kWidth; ++x) {
            VoodkaEnhancedLightingSampleTestV1 sample{};
            if (!vk_enhanced_test_get_lighting_sample(x, y, &sample))
                continue;
            ++clippedPlaneSamples;
            const double expectedX =
                (static_cast<double>(x) + 0.5 - 160.0) * 128.0 / 100.0;
            const double expectedY =
                (static_cast<double>(y) + 0.5 - 100.0) * 128.0 / 100.0;
            if (!check(sample.primitive_id == 102 &&
                           std::abs(sample.position_world_m[0] - expectedX) <
                               1.0e-4 &&
                           std::abs(sample.position_world_m[1] - expectedY) <
                               1.0e-4 &&
                           std::abs(sample.view_depth_m - 128.0f) < 1.0e-4f,
                       "clipped plane attributes",
                       "clipped world position or view depth differs from the analytic plane"))
                return false;
        }
    }
    if (!check(clippedPlaneSamples > 1500,
               "clipped plane coverage",
               "the clipped analytic plane produced too few samples"))
        return false;

    const Positions spherePositions{{{{30, 0, 120}},
                                     {{18, 24, 120}},
                                     {{-18, 24, 120}}}};
    const Normals sphereNormals{{{{0.6f, 0.0f, -0.8f}},
                                 {{0.36f, 0.48f, -0.8f}},
                                 {{-0.36f, 0.48f, -0.8f}}}};
    const LightingJob sphere =
        makeJob(spherePositions, sphereNormals, 13, 103);
    Surface sphereSurface(5);
    if (!check(renderJob(sphere, planeTexture, sphereSurface),
               "sphere patch attributes",
               "the sphere patch failed enhanced preparation"))
        return false;
    uint32_t sphereSamples = 0;
    for (uint32_t y = 0; y < kHeight; ++y) {
        for (uint32_t x = 0; x < kWidth; ++x) {
            VoodkaEnhancedLightingSampleTestV1 sample{};
            if (!vk_enhanced_test_get_lighting_sample(x, y, &sample))
                continue;
            ++sphereSamples;
            const double radialX = sample.position_world_m[0];
            const double radialY = sample.position_world_m[1];
            const double radialZ = sample.position_world_m[2] - 160.0;
            const double radialLength = std::sqrt(
                radialX * radialX + radialY * radialY + radialZ * radialZ);
            if (!check(sample.primitive_id == 103 && radialLength > 0.0 &&
                           std::abs(sample.view_depth_m - 120.0f) < 1.0e-4f &&
                           std::abs(sample.position_world_m[2] - 120.0f) <
                               1.0e-4f &&
                           std::abs(sample.normal_world[0] -
                               radialX / radialLength) < 2.0e-5 &&
                           std::abs(sample.normal_world[1] -
                               radialY / radialLength) < 2.0e-5 &&
                           std::abs(sample.normal_world[2] -
                               radialZ / radialLength) < 2.0e-5,
                       "sphere patch attributes",
                       "perspective-interpolated normal or depth differs from the analytic sphere"))
                return false;
        }
    }
    if (!check(sphereSamples > 150,
               "sphere patch coverage",
               "the analytic sphere patch produced too few depth-winning samples"))
        return false;

    const Positions nearPositions{{{{-25, -19, 100}},
                                   {{25, -19, 100}},
                                   {{0, 19, 100}}}};
    const Positions farPositions{{{{-50, -38, 200}},
                                  {{50, -38, 200}},
                                  {{0, 38, 200}}}};
    const Normals nearNormals{{{{0.0f, 0.0f, -1.0f}},
                               {{0.0f, 0.0f, -1.0f}},
                               {{0.0f, 0.0f, -1.0f}}}};
    const Normals farNormals{{{{0.0f, 0.0f, 1.0f}},
                              {{0.0f, 0.0f, 1.0f}},
                              {{0.0f, 0.0f, 1.0f}}}};
    const LightingJob nearJob = makeJob(nearPositions, nearNormals, 21, 201);
    const LightingJob farJob = makeJob(farPositions, farNormals, 22, 202);
    const std::vector<uint8_t> nearTexture(256u * 256u, 91);
    const std::vector<uint8_t> farTexture(256u * 256u, 37);
    Surface overlapNearReference(5);
    if (!check(renderJob(nearJob, nearTexture, overlapNearReference),
               "lighting depth reference",
               "the near-only reference frame failed"))
        return false;
    const auto renderOverlap = [&](bool nearFirst, Surface& target) {
        if (vk_enhanced_begin_scene_input_frame_v1(
                &target.frame, target.worker.get(), &projection) != 2)
            return false;
        VoodkaRenderMaterial nearMaterial{};
        nearMaterial.texture0 = nearTexture.data();
        VoodkaRenderMaterial farMaterial{};
        farMaterial.texture0 = farTexture.data();
        VoodkaRenderTriangle exactTriangle{};
        exactTriangle.material_index = 0;
        exactTriangle.flags = 1;
        const auto submit = [&](const LightingJob& job,
                                const VoodkaRenderMaterial& material) {
            vk_enhanced_submit_lighting_triangle_v1(
                target.worker.get(), &exactTriangle, &material, &job.camera,
                &job.lighting);
        };
        if (nearFirst) {
            submit(nearJob, nearMaterial);
            submit(farJob, farMaterial);
        } else {
            submit(farJob, farMaterial);
            submit(nearJob, nearMaterial);
        }
        vk_enhanced_end_frame(&target.frame, target.worker.get());
        VoodkaEnhancedLightingSampleTestV1 sample{};
        VoodkaEnhancedRendererStats stats{};
        const bool sampleRead =
            vk_enhanced_test_get_lighting_sample(160, 100, &sample) != 0;
        const bool statsRead = vk_enhanced_get_last_stats(&stats) != 0;
        const bool valid = sampleRead &&
               sample.primitive_id == 201 &&
               std::abs(sample.view_depth_m - 100.0f) < 1.0e-4f &&
               std::abs(sample.normal_world[2] + 1.0f) < 1.0e-6f &&
               target.at(160, 100) == overlapNearReference.at(160, 100) &&
               statsRead &&
               stats.fallback == 0 && stats.primitive_count == 2 &&
               target.guardsIntact();
        if (!valid)
            std::fprintf(stderr,
                "[enhanced_renderer] overlap nearFirst=%u sampleRead=%u id=%llu depth=%.6f normalZ=%.6f pixel=%u statsRead=%u primitives=%llu fallback=%llu\n",
                nearFirst ? 1u : 0u, sampleRead ? 1u : 0u,
                static_cast<unsigned long long>(sample.primitive_id),
                sample.view_depth_m, sample.normal_world[2],
                target.at(160, 100), statsRead ? 1u : 0u,
                static_cast<unsigned long long>(stats.primitive_count),
                static_cast<unsigned long long>(stats.fallback));
        return valid;
    };
    Surface overlapNearFirst(5), overlapFarFirst(5);
    if (!check(renderOverlap(true, overlapNearFirst) &&
                   renderOverlap(false, overlapFarFirst) &&
                   overlapNearFirst.logicalPixels() ==
                       overlapNearReference.logicalPixels() &&
                   overlapFarFirst.logicalPixels() ==
                       overlapNearReference.logicalPixels() &&
                   overlapNearFirst.logicalPixels() ==
                       overlapFarFirst.logicalPixels(),
               "lighting depth order independence",
               "the nearest world attributes or output depended on submission order"))
        return false;

    std::printf("[enhanced_renderer] perspective lighting maps: plane=%u clipped-plane=%u sphere=%u; overlap winner stable in both orders\n",
                planeSamples, clippedPlaneSamples, sphereSamples);
    return true;
}

bool writeLightingChartCapture(
    const VoodkaEnhancedRgbaFrameV1& rgba,
    const char* environmentVariable = "VOODKA_LIGHTING_CAPTURE_PATH") {
    const char* path = std::getenv(environmentVariable);
    if (!path || !*path) return true;
    constexpr uint32_t kBitmapHeaderBytes = 54;
    constexpr uint32_t kBitmapDibHeaderBytes = 40;
    constexpr uint16_t kBitmapPlanes = 1;
    constexpr uint16_t kBitmapBitsPerPixel = 24;
    const uint64_t sourceStride = static_cast<uint64_t>(rgba.width) * 4u;
    const uint64_t rowStride =
        (static_cast<uint64_t>(rgba.width) * 3u + 3u) & ~uint64_t{3};
    const uint64_t imageBytes = rowStride * rgba.height;
    const uint64_t fileBytes = kBitmapHeaderBytes + imageBytes;
    if (!rgba.pixels || rgba.row_stride < sourceStride ||
        fileBytes > std::numeric_limits<uint32_t>::max())
        return false;

    std::array<uint8_t, kBitmapHeaderBytes> header{};
    const auto write16 = [&header](size_t offset, uint16_t value) {
        header[offset] = static_cast<uint8_t>(value);
        header[offset + 1u] = static_cast<uint8_t>(value >> 8u);
    };
    const auto write32 = [&header](size_t offset, uint32_t value) {
        for (uint32_t byte = 0; byte < 4; ++byte)
            header[offset + byte] = static_cast<uint8_t>(value >> (byte * 8u));
    };
    header[0] = 'B';
    header[1] = 'M';
    write32(2, static_cast<uint32_t>(fileBytes));
    write32(10, kBitmapHeaderBytes);
    write32(14, kBitmapDibHeaderBytes);
    write32(18, rgba.width);
    write32(22, rgba.height);
    write16(26, kBitmapPlanes);
    write16(28, kBitmapBitsPerPixel);
    write32(34, static_cast<uint32_t>(imageBytes));

    std::ofstream output(path, std::ios::binary);
    if (!output) return false;
    output.write(reinterpret_cast<const char*>(header.data()), header.size());
    std::vector<uint8_t> row(static_cast<size_t>(rowStride));
    for (uint32_t outputRow = 0; outputRow < rgba.height; ++outputRow) {
        const uint32_t sourceY = rgba.height - outputRow - 1u;
        const uint8_t* source = rgba.pixels +
            static_cast<size_t>(sourceY) * rgba.row_stride;
        for (uint32_t x = 0; x < rgba.width; ++x) {
            const size_t sourceOffset = static_cast<size_t>(x) * 4u;
            const size_t targetOffset = static_cast<size_t>(x) * 3u;
            row[targetOffset] = source[sourceOffset + 2u];
            row[targetOffset + 1u] = source[sourceOffset + 1u];
            row[targetOffset + 2u] = source[sourceOffset];
        }
        output.write(reinterpret_cast<const char*>(row.data()), row.size());
    }
    return output.good();
}

bool testLinearHdrDirectionalLighting() {
    RendererStatsScope statsScope;
    setGrayPalette();
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    const VoodkaEnhancedCameraProjectionV1 projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1, 0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    struct OutputModeReset {
        ~OutputModeReset() {
            vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
        }
    } outputModeReset;
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0 &&
                   vk_enhanced_configure_aa_v1(&aaConfig) != 0 &&
                   vk_enhanced_configure(&config) != 0 &&
                   vk_enhanced_set_scene_input_mode_v1(
                       VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0 &&
                   vk_enhanced_test_capture_lighting_samples(1) != 0,
               "linear HDR directional lighting",
               "renderer or sample capture configuration failed"))
        return false;
    struct CaptureReset {
        ~CaptureReset() { vk_enhanced_test_capture_lighting_samples(0); }
    } captureReset;

    constexpr uint8_t kTextureIndex = 30;
    const std::vector<uint8_t> texture(256u * 256u, kTextureIndex);
    std::array<VoodkaEnhancedLightingMaterialV1, 3> materials{};
    constexpr float kBaseColors[3][3] = {
        {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f},
        {0.0f, 0.0f, 1.0f},
    };
    for (uint32_t index = 0; index < materials.size(); ++index) {
        VoodkaEnhancedLightingMaterialV1& material = materials[index];
        material.struct_size = sizeof(material);
        material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
        material.shading_model =
            VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS;
        material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
        material.cull_mode = VK_ENHANCED_LIGHTING_CULL_BACK;
        material.stable_id = index + 1u;
        material.revision = 1;
        material.base_color_linear_rgba[0] = kBaseColors[index][0];
        material.base_color_linear_rgba[1] = kBaseColors[index][1];
        material.base_color_linear_rgba[2] = kBaseColors[index][2];
        material.base_color_linear_rgba[3] = 1.0f;
        material.roughness_factor = 0.55f;
        material.index_of_refraction = 1.5f;
    }
    VoodkaEnhancedLightingLightV1 light{};
    light.struct_size = sizeof(light);
    light.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    light.type = VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL;
    light.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    light.stable_id = 1;
    light.revision = 1;
    light.direction_world[2] = 1.0f;
    light.color_linear_rgb[0] = 1.0f;
    light.color_linear_rgb[1] = 1.0f;
    light.color_linear_rgb[2] = 1.0f;
    light.radiometric_value = 3.0f;
    VoodkaEnhancedLightingFrameV1 frame{};
    frame.struct_size = sizeof(frame);
    frame.version = VK_ENHANCED_LIGHTING_FRAME_VERSION_1;
    frame.coordinate_system =
        VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD;
    frame.world_unit = VK_ENHANCED_LIGHTING_WORLD_UNIT_METER;
    frame.radiometry = VK_ENHANCED_LIGHTING_RADIOMETRY_SI;
    frame.material_count = static_cast<uint32_t>(materials.size());
    frame.light_count = 1;
    frame.frame_id = 1;
    frame.scene_revision = 1;
    frame.lighting_revision = 1;
    frame.materials = materials.data();
    frame.materials_byte_length = sizeof(materials);
    frame.lights = &light;
    frame.lights_byte_length = sizeof(light);
    frame.depth.struct_size = sizeof(frame.depth);
    frame.depth.version = VK_ENHANCED_LIGHTING_DEPTH_VERSION_1;
    frame.depth.space = VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS;
    frame.depth.compare = VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID;
    frame.depth.near_m = 0.1f;
    frame.depth.far_m = 1000.0f;

    VoodkaEnhancedLightingResolveV1 resolve{};
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    resolve.exposure_scale = 1.0f;
    Surface surface(0);
    if (vk_enhanced_begin_scene_input_frame_v1(
            &surface.frame, surface.worker.get(), &projection) != 2 ||
        !check(vk_enhanced_set_lighting_frame_v1(
                   surface.worker.get(), &frame, &resolve) != 0,
               "linear HDR directional lighting",
               "valid one-directional-light frame was rejected"))
        return false;

    using Position = std::array<std::array<int32_t, 3>, 3>;
    using Normal = std::array<std::array<float, 3>, 3>;
    const Normal normals{{{{0.0f, 0.0f, -1.0f}},
                          {{0.0f, 0.0f, -1.0f}},
                          {{0.0f, 0.0f, -1.0f}}}};
    const Position positions[3] = {
        {{{{-70, -20, 128}}, {{-30, -20, 128}}, {{-50, 20, 128}}}},
        {{{{-20, -20, 128}}, {{20, -20, 128}}, {{0, 20, 128}}}},
        {{{{30, -20, 128}}, {{70, -20, 128}}, {{50, 20, 128}}}},
    };
    const uint32_t sampleX[3] = {120, 160, 199};
    constexpr uint32_t sampleY = 95;
    for (uint32_t index = 0; index < materials.size(); ++index) {
        VoodkaEnhancedTriangleInputV2 camera{};
        camera.struct_size = sizeof(camera);
        camera.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
        VoodkaEnhancedLightingTriangleV1 lighting{};
        lighting.struct_size = sizeof(lighting);
        lighting.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
        lighting.material_index = index;
        lighting.instance_id = index + 1u;
        lighting.primitive_id = index + 100u;
        lighting.geometry_revision = 1;
        for (size_t vertex = 0; vertex < 3; ++vertex) {
            camera.vertex[vertex] = {
                positions[index][vertex][0],
                positions[index][vertex][1],
                positions[index][vertex][2], 0};
            for (size_t axis = 0; axis < 3; ++axis) {
                lighting.vertex[vertex].position_world_m[axis] =
                    static_cast<float>(positions[index][vertex][axis]);
                lighting.vertex[vertex].normal_world[axis] =
                    normals[vertex][axis];
            }
        }
        VoodkaRenderMaterial renderMaterial{};
        renderMaterial.texture0 = texture.data();
        VoodkaRenderTriangle exactTriangle{};
        exactTriangle.material_index = index;
        exactTriangle.flags = 1;
        vk_enhanced_submit_lighting_triangle_v1(
            surface.worker.get(), &exactTriangle, &renderMaterial, &camera,
            &lighting);
    }
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());

    VoodkaEnhancedRendererStats stats{};
    if (!check(vk_enhanced_get_last_stats(&stats) != 0 &&
                   stats.fallback == 0 && stats.primitive_count == 3 &&
                   surface.guardsIntact(),
               "linear HDR directional lighting",
               "renderer fallback, missing geometry, or surface guard damage"))
        return false;
    VoodkaEnhancedRgbaFrameV1 rgba{};
    if (!check(vk_enhanced_take_rgba_frame(&rgba) != 0 && rgba.pixels &&
                   rgba.width == kWidth && rgba.height == kHeight &&
                   rgba.format == VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB,
               "linear HDR output frame",
               "tone-mapped sRGB frame was unavailable"))
        return false;

    uint8_t displayRgb[3]{};
    uint16_t textureLinearQ16[3]{};
    vk_enhanced_test_get_palette_entry(kTextureIndex, displayRgb,
                                       textureLinearQ16);
    const double lightDirection[3] = {0.0, 0.0, -1.0};
    for (uint32_t index = 0; index < materials.size(); ++index) {
        VoodkaEnhancedLightingSampleTestV1 sample{};
        VoodkaEnhancedLightingRadianceTestV1 radiance{};
        if (!check(vk_enhanced_test_get_lighting_sample(
                       sampleX[index], sampleY, &sample) != 0 &&
                       vk_enhanced_test_get_lighting_radiance(
                           sampleX[index], sampleY, &radiance) != 0,
                   "linear HDR color chart",
                   "a chart sample had no world attributes or HDR radiance"))
            return false;

        const double normal[3] = {
            sample.normal_world[0], sample.normal_world[1],
            sample.normal_world[2]};
        double view[3] = {
            -sample.position_world_m[0],
            -sample.position_world_m[1],
            -sample.position_world_m[2]};
        const double viewLength = std::sqrt(
            view[0] * view[0] + view[1] * view[1] + view[2] * view[2]);
        for (double& component : view) component /= viewLength;
        const voodka::render::lighting::BrdfMaterial brdfMaterial{
            {textureLinearQ16[0] / 65535.0 * kBaseColors[index][0],
             textureLinearQ16[1] / 65535.0 * kBaseColors[index][1],
             textureLinearQ16[2] / 65535.0 * kBaseColors[index][2]},
            0.0, materials[index].roughness_factor,
            materials[index].index_of_refraction};
        voodka::render::lighting::Rgbd brdf{};
        if (!check(voodka::render::lighting::evaluateCookTorranceGgx(
                       brdfMaterial,
                       {normal[0], normal[1], normal[2]},
                       {lightDirection[0], lightDirection[1],
                        lightDirection[2]},
                       {view[0], view[1], view[2]}, brdf) ==
                       voodka::render::lighting::MathResult::Success,
                   "linear HDR scalar oracle",
                   "the analytic chart BRDF input was rejected"))
            return false;
        const double expected[3] = {
            brdf.r * light.radiometric_value,
            brdf.g * light.radiometric_value,
            brdf.b * light.radiometric_value};
        for (uint32_t channel = 0; channel < 3; ++channel) {
            if (!check(std::abs(radiance.radiance_linear_rgb[channel] -
                                    expected[channel]) <=
                             2.0e-5 * std::max(1.0, expected[channel]),
                         "linear HDR scalar oracle",
                         "one directional light differs from the GGX reference"))
                return false;
        }
        const double channelValues[3]{expected[0], expected[1], expected[2]};
        const size_t rgbaOffset =
            (static_cast<size_t>(sampleY) * rgba.width + sampleX[index]) * 4u;
        for (uint32_t channel = 0; channel < 3; ++channel) {
            const double exposed = channelValues[channel];
            const double mapped = std::clamp(
                (exposed * (2.51 * exposed + 0.03)) /
                    (exposed * (2.43 * exposed + 0.59) + 0.14),
                0.0, 1.0);
            uint8_t expectedSrgb = 0;
            if (voodka::render::lighting::encodeSrgb8Reference(
                    mapped, expectedSrgb) !=
                voodka::render::lighting::MathResult::Success)
                return false;
            if (!check(std::abs(static_cast<int>(rgba.pixels[
                                     rgbaOffset + channel]) -
                                 static_cast<int>(expectedSrgb)) <= 1,
                       "linear HDR final resolve",
                       "HDR exposure/tone map/sRGB output differs from reference"))
                return false;
        }
    }
    if (!check(writeLightingChartCapture(rgba),
               "linear HDR visual capture",
               "the optional lighting chart BMP could not be written"))
        return false;
    std::printf("[enhanced_renderer] L5 HDR color chart: %llu primitives, %u samples, directional GGX oracle and sRGB resolve passed\n",
                static_cast<unsigned long long>(stats.primitive_count), 3u);
    return true;
}

bool testShadowMapMathFixtures() {
    using voodka::enhanced::shadows::BuildStats;
    using voodka::enhanced::shadows::View;
    const VoodkaEnhancedShadowSettingsV1 settings{
        sizeof(VoodkaEnhancedShadowSettingsV1),
        VK_ENHANCED_SHADOW_SETTINGS_VERSION_1,
        256, 256, 1.0f, 1.0f, {0, 0}};
    const auto makeTriangle = [](const std::array<std::array<float, 3>, 3>& p,
                                 uint64_t id) {
        VoodkaEnhancedLightingTriangleV1 triangle{};
        triangle.struct_size = sizeof(triangle);
        triangle.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
        triangle.instance_id = 1;
        triangle.primitive_id = id;
        triangle.geometry_revision = 1;
        for (size_t vertex = 0; vertex < 3; ++vertex)
            for (size_t axis = 0; axis < 3; ++axis)
                triangle.vertex[vertex].position_world_m[axis] =
                    p[vertex][axis];
        return triangle;
    };
    const std::array<std::array<float, 3>, 4> receiver{{
        {{-10.0f, -10.0f, 0.0f}}, {{10.0f, -10.0f, 0.0f}},
        {{10.0f, 10.0f, 0.0f}}, {{-10.0f, 10.0f, 0.0f}},
    }};
    std::vector<VoodkaEnhancedLightingTriangleV1> triangles{
        makeTriangle({receiver[0], receiver[1], receiver[2]}, 1),
        makeTriangle({receiver[0], receiver[2], receiver[3]}, 2),
        makeTriangle({{{-0.5f, -2.0f, 10.0f},
                       {0.5f, -2.0f, 10.0f},
                       {0.0f, 2.0f, 10.0f}}}, 3)};
    VoodkaEnhancedLightingLightV1 directional{};
    directional.type = VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL;
    directional.direction_world[2] = -1.0f;
    std::vector<float> depth(
        static_cast<size_t>(settings.map_width) * settings.map_height);
    View view{};
    BuildStats stats{};
    if (!check(voodka::enhanced::shadows::buildMap(
                   triangles.data(), sizeof(triangles[0]), triangles.size(),
                   directional, settings, depth.data(), depth.size(), view,
                   stats) && view.valid && stats.depth_writes > 0,
               "directional shadow raster setup",
               "the clipped D32 map failed to fit or rasterize its thin caster"))
        return false;
    bool visible = true;
    const double receiverNormal[3]{0.0, 0.0, 1.0};
    const auto sampleAt = [&](const double position[3], double biasMeters) {
        return voodka::enhanced::shadows::sampleVisible(
            view, depth.data(), depth.size(), position, receiverNormal,
            biasMeters, 0.0, biasMeters, visible);
    };
    const double receiverCenter[3]{0.0, 0.0, 0.0};
    const double outsideThinCaster[3]{0.45, 0.0, 0.0};
    const double outsideReceiver[3]{13.0, 0.0, 0.0};
    if (!check(sampleAt(receiverCenter, 0.0) && !visible,
               "thin directional caster",
               "the sub-meter caster did not block the center receiver sample") ||
        !check(sampleAt(outsideThinCaster, 0.0) && visible,
               "grazing edge receiver",
               "a sample outside the thin caster footprint was incorrectly shadowed") ||
        !check(sampleAt(outsideReceiver, 0.0) && visible,
               "shadow map border receiver",
               "an out-of-map receiver was not treated as lit"))
        return false;

    std::vector<VoodkaEnhancedLightingTriangleV1> coplanar{
        makeTriangle({receiver[0], receiver[1], receiver[2]}, 4),
        makeTriangle({receiver[0], receiver[2], receiver[3]}, 5)};
    if (!check(voodka::enhanced::shadows::buildMap(
                   coplanar.data(), sizeof(coplanar[0]), coplanar.size(),
                   directional, settings, depth.data(), depth.size(), view,
                   stats) &&
                   sampleAt(receiverCenter, 0.0) && visible,
               "coplanar D32 comparison",
               "equal metric depths did not resolve as visible"))
        return false;

    const std::array<std::array<float, 3>, 4> largeReceiver{{
        {{-400.0f, -240.0f, 0.0f}}, {{400.0f, -240.0f, 0.0f}},
        {{400.0f, 240.0f, 0.0f}}, {{-400.0f, 240.0f, 0.0f}},
    }};
    std::vector<VoodkaEnhancedLightingTriangleV1> obliquePlane{
        makeTriangle({largeReceiver[0], largeReceiver[1], largeReceiver[2]}, 9),
        makeTriangle({largeReceiver[0], largeReceiver[2], largeReceiver[3]}, 10)};
    VoodkaEnhancedLightingLightV1 obliqueLight = directional;
    obliqueLight.direction_world[0] = 0.3f;
    obliqueLight.direction_world[2] = -0.9539392f;
    if (!check(voodka::enhanced::shadows::buildMap(
                   obliquePlane.data(), sizeof(obliquePlane[0]),
                   obliquePlane.size(), obliqueLight, settings, depth.data(),
                   depth.size(), view, stats),
               "oblique receiver shadow map",
               "the receiver plane failed to build its oblique depth map"))
        return false;
    uint64_t unbiasedAcneSamples = 0;
    uint64_t slopeCorrectedSamples = 0;
    const uint32_t receiverGridWidth = 401;
    const uint32_t receiverGridHeight = 241;
    for (uint32_t y = 0; y < receiverGridHeight; ++y) {
        for (uint32_t x = 0; x < receiverGridWidth; ++x) {
            const double point[3]{
                -398.0 + 1.99 * x, -238.0 + 1.98 * y, 0.0};
            bool noBiasVisible = true;
            if (!voodka::enhanced::shadows::sampleVisible(
                    view, depth.data(), depth.size(), point, receiverNormal,
                    0.0, 0.0, 0.75, noBiasVisible))
                return false;
            if (!noBiasVisible) ++unbiasedAcneSamples;
            if (!voodka::enhanced::shadows::sampleVisible(
                    view, depth.data(), depth.size(), point, receiverNormal,
                    0.02, 1.0, 0.75, visible) || !visible)
                return false;
            ++slopeCorrectedSamples;
        }
    }
    if (!check(unbiasedAcneSamples > 0 &&
                   slopeCorrectedSamples ==
                       static_cast<uint64_t>(receiverGridWidth) *
                           receiverGridHeight,
               "slope-scaled shadow bias",
               "the texel-footprint bias failed to remove the oblique receiver's self-shadowing"))
        return false;
    std::printf("[enhanced_renderer] L8 texel-footprint bias: self-shadowed without slope=%llu/%llu; visible with capped slope=%llu/%llu (max bias 0.75 m)\n",
                static_cast<unsigned long long>(unbiasedAcneSamples),
                static_cast<unsigned long long>(receiverGridWidth) *
                    receiverGridHeight,
                static_cast<unsigned long long>(slopeCorrectedSamples),
                static_cast<unsigned long long>(receiverGridWidth) *
                    receiverGridHeight);

    std::vector<VoodkaEnhancedLightingTriangleV1> spotTriangles{
        makeTriangle({{{-10.0f, -10.0f, 10.0f},
                       {10.0f, -10.0f, 10.0f},
                       {10.0f, 10.0f, 10.0f}}}, 6),
        makeTriangle({{{-10.0f, -10.0f, 10.0f},
                       {10.0f, 10.0f, 10.0f},
                       {-10.0f, 10.0f, 10.0f}}}, 7),
        makeTriangle({{{-0.5f, -0.5f, 15.0f},
                       {0.5f, -0.5f, 15.0f},
                       {0.0f, 0.5f, 15.0f}}}, 8)};
    VoodkaEnhancedLightingLightV1 spot{};
    spot.type = VK_ENHANCED_LIGHTING_LIGHT_SPOT;
    spot.position_world_m[2] = 20.0f;
    spot.direction_world[2] = -1.0f;
    spot.range_m = 12.0f;
    spot.source_radius_m = 0.1f;
    spot.inner_cone_cos = 0.95f;
    spot.outer_cone_cos = 0.8f;
    if (!check(voodka::enhanced::shadows::buildMap(
                   spotTriangles.data(), sizeof(spotTriangles[0]),
                   spotTriangles.size(), spot, settings, depth.data(),
                   depth.size(), view, stats) && view.valid,
               "spot frustum clipping",
               "the spot map failed near/far or side-plane clipping"))
        return false;
    const double spotReceiver[3]{0.0, 0.0, 10.0};
    const double beforeNear[3]{0.0, 0.0, 19.5};
    const double beyondFar[3]{0.0, 0.0, 5.0};
    const double spotBorder[3]{7.5, 0.0, 10.0};
    if (!check(sampleAt(spotReceiver, 0.0) && !visible,
               "spot perspective caster receiver",
               "the near/far-clipped spot caster did not shadow the receiver") ||
        !check(sampleAt(beforeNear, 0.0) && visible,
               "spot near plane",
               "a receiver before the configured spot near plane was sampled") ||
        !check(sampleAt(beyondFar, 0.0) && visible,
               "spot far plane",
               "a receiver beyond the light range was sampled") ||
        !check(sampleAt(spotBorder, 0.0) && visible,
               "spot map border",
               "a receiver at the spot-frustum border was not treated as lit"))
        return false;

    std::printf("[enhanced_renderer] L8 shadow-map oracle: thin/grazing/coplanar/border and spot near/far fixtures passed\n");
    return true;
}

bool testDirectionalCascadesAndPcf() {
    using voodka::enhanced::shadows::BuildStats;
    using voodka::enhanced::shadows::DirectionalCascadeFit;
    using voodka::enhanced::shadows::QueryStats;
    using voodka::enhanced::shadows::View;
    const double uniformSplit =
        voodka::enhanced::shadows::practicalCascadeSplit(
            1.0, 101.0, 0.25, 0.0);
    const double logarithmicSplit =
        voodka::enhanced::shadows::practicalCascadeSplit(
            1.0, 101.0, 0.25, 1.0);
    if (!check(std::abs(uniformSplit - 26.0) < 1.0e-12 &&
                   std::abs(logarithmicSplit - std::pow(101.0, 0.25)) <
                       1.0e-12 &&
                   voodka::enhanced::shadows::practicalCascadeSplit(
                       1.0, 101.0, 0.0, 0.5) == 1.0 &&
                   voodka::enhanced::shadows::practicalCascadeSplit(
                       1.0, 101.0, 1.0, 0.5) == 101.0,
               "practical cascade split",
               "uniform/logarithmic split endpoints or interpolation were incorrect"))
        return false;

    VoodkaEnhancedShadowSettingsV2 settings{};
    settings.struct_size = sizeof(settings);
    settings.version = VK_ENHANCED_SHADOW_SETTINGS_VERSION_2;
    settings.map_width = 128;
    settings.map_height = 128;
    settings.directional_cascade_count = 2;
    settings.cascade_split_lambda = 0.5f;
    settings.cascade_overlap_fraction = 0.1f;
    settings.directional_padding_m = 1.0f;
    settings.spot_near_m = 0.1f;
    VoodkaEnhancedLightingLightV1 light{};
    light.type = VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL;
    light.direction_world[2] = -1.0f;
    VoodkaEnhancedLightingTriangleV1 caster{};
    caster.struct_size = sizeof(caster);
    caster.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
    caster.instance_id = 1;
    caster.primitive_id = 1;
    caster.geometry_revision = 1;
    const float casterPositions[3][3]{{-50.0f, -50.0f, 10.0f},
                                      {50.0f, -50.0f, 10.0f},
                                      {0.0f, 50.0f, 10.0f}};
    for (size_t vertex = 0; vertex < 3; ++vertex)
        for (size_t axis = 0; axis < 3; ++axis)
            caster.vertex[vertex].position_world_m[axis] =
                casterPositions[vertex][axis];
    DirectionalCascadeFit fit{};
    fit.tangent_half_horizontal_fov = 0.5;
    fit.tangent_half_vertical_fov = 0.5;
    fit.receiver_near_depth_m = 1.0;
    fit.receiver_far_depth_m = 20.0;
    std::vector<float> cascadeDepth(
        static_cast<size_t>(settings.map_width) * settings.map_height);
    View firstView{};
    BuildStats buildStats{};
    if (!check(voodka::enhanced::shadows::buildDirectionalCascadeMap(
                   &caster, sizeof(caster), 1, light, settings, fit,
                   cascadeDepth.data(), cascadeDepth.size(), firstView,
                   buildStats) &&
                   firstView.valid && buildStats.depth_writes > 0,
               "directional cascade fit",
               "a directional camera slice did not build its depth map"))
        return false;
    const double texelWidth = firstView.texel_width_scale;
    DirectionalCascadeFit subTexelFit = fit;
    for (size_t axis = 0; axis < 3; ++axis)
        subTexelFit.camera_position_world_m[axis] +=
            firstView.right[axis] * texelWidth * 0.49;
    View subTexelView{};
    if (!check(voodka::enhanced::shadows::buildDirectionalCascadeMap(
                   &caster, sizeof(caster), 1, light, settings, subTexelFit,
                   cascadeDepth.data(), cascadeDepth.size(), subTexelView,
                   buildStats) &&
                   firstView.minimum_x == subTexelView.minimum_x &&
                   firstView.minimum_y == subTexelView.minimum_y &&
                   voodka::enhanced::shadows::directionalCascadeFitMatches(
                       firstView, light, settings, subTexelFit),
               "sub-texel cascade stability",
               "a camera pan below half a texel moved the snapped light projection"))
        return false;
    DirectionalCascadeFit oneTexelFit = fit;
    for (size_t axis = 0; axis < 3; ++axis)
        oneTexelFit.camera_position_world_m[axis] +=
            firstView.right[axis] * texelWidth * 0.75;
    View oneTexelView{};
    if (!check(voodka::enhanced::shadows::buildDirectionalCascadeMap(
                   &caster, sizeof(caster), 1, light, settings, oneTexelFit,
                   cascadeDepth.data(), cascadeDepth.size(), oneTexelView,
                   buildStats) &&
                   std::abs(std::abs(oneTexelView.minimum_x -
                                     firstView.minimum_x) - texelWidth) <
                       1.0e-10 &&
                   !voodka::enhanced::shadows::directionalCascadeFitMatches(
                       firstView, light, settings, oneTexelFit),
               "texel-quantized cascade movement",
               "camera motion below one texel did not quantize to one bounded texel step"))
        return false;

    View oracleView{};
    oracleView.projection_type = VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL;
    oracleView.width = 5;
    oracleView.height = 5;
    oracleView.valid = true;
    oracleView.right[0] = 1.0;
    oracleView.up[1] = 1.0;
    oracleView.forward[2] = -1.0;
    oracleView.minimum_x = -2.5;
    oracleView.maximum_x = 2.5;
    oracleView.minimum_y = -2.5;
    oracleView.maximum_y = 2.5;
    oracleView.near_depth = -1.0;
    oracleView.far_depth = 10.0;
    oracleView.texel_width_scale = 1.0;
    oracleView.texel_height_scale = 1.0;
    std::vector<float> oracleDepth(25,
        std::numeric_limits<float>::infinity());
    oracleDepth[1 * 5 + 1] = 0.0f;
    oracleDepth[2 * 5 + 2] = 0.0f;
    oracleDepth[3 * 5 + 3] = 0.0f;
    const double receiverPosition[3]{0.0, 0.0, 0.0};
    const double receiverNormal[3]{0.0, 0.0, 1.0};
    double visibility = 1.0;
    QueryStats queryStats{};
    if (!check(voodka::enhanced::shadows::sampleVisibility(
                   &oracleView, 1, oracleDepth.data(), oracleDepth.size(),
                   receiverPosition, receiverNormal, 5.0, 0.0, 0.0, 0.0,
                   1, 0.0, visibility, &queryStats) &&
                   visibility == 2.0 / 3.0 && queryStats.pcf_taps == 9 &&
                   queryStats.cascade_blends == 0,
               "3x3 PCF scalar comparison oracle",
               "the 3x3 kernel visibility or tap count differed from six-visible-of-nine"))
        return false;
    if (!check(voodka::enhanced::shadows::sampleVisibility(
                   &oracleView, 1, oracleDepth.data(), oracleDepth.size(),
                   receiverPosition, receiverNormal, 5.0, 0.0, 0.0, 0.0,
                   0, 0.0, visibility, &queryStats) && visibility == 0.0 &&
                   queryStats.pcf_taps == 1,
               "hard compare fallback",
               "radius zero did not preserve the single center depth comparison"))
        return false;

    View seamViews[2]{oracleView, oracleView};
    seamViews[0].receiver_near_depth = 1.0;
    seamViews[0].receiver_far_depth = 10.0;
    seamViews[1].receiver_near_depth = 10.0;
    seamViews[1].receiver_far_depth = 30.0;
    std::vector<float> seamDepth(50,
        std::numeric_limits<float>::infinity());
    std::fill(seamDepth.begin(), seamDepth.begin() + 25, 0.0f);
    const bool seamSampleValid = voodka::enhanced::shadows::sampleVisibility(
                   seamViews, 2, seamDepth.data(), seamDepth.size(),
                   receiverPosition, receiverNormal, 10.0, 0.0, 0.0, 0.0,
                   0, 0.1, visibility, &queryStats);
    if (!check(seamSampleValid && std::abs(visibility - 0.5) < 1.0e-14 &&
                   queryStats.pcf_taps == 2 && queryStats.cascade_blends == 1,
               "cascade overlap continuity",
               "the adjacent shadow maps did not blend visibility continuously at the split"))
        return false;
    double beforeSeam = 1.0;
    double afterSeam = 0.0;
    if (!check(voodka::enhanced::shadows::sampleVisibility(
                   seamViews, 2, seamDepth.data(), seamDepth.size(),
                   receiverPosition, receiverNormal, 9.55, 0.0, 0.0, 0.0,
                   0, 0.1, beforeSeam, nullptr) &&
                   voodka::enhanced::shadows::sampleVisibility(
                       seamViews, 2, seamDepth.data(), seamDepth.size(),
                       receiverPosition, receiverNormal, 10.45, 0.0, 0.0,
                       0.0, 0, 0.1, afterSeam, nullptr) &&
                   beforeSeam < 1.0e-12 &&
                   afterSeam > 1.0 - 1.0e-12,
               "cascade overlap endpoints",
               "cascade blend weights did not reach each adjacent map at the overlap edges"))
        return false;

    std::printf("[enhanced_renderer] L9 cascades/PCF: practical splits, half-texel stability, bounded texel steps, 3x3 scalar count (9 taps), hard fallback, and seam blending passed\n");
    return true;
}

bool testHardShadowMaps() {
    if (!testShadowMapMathFixtures() ||
        !testDirectionalCascadesAndPcf())
        return false;
    RendererStatsScope statsScope;
    setGrayPalette();
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    const VoodkaEnhancedCameraProjectionV1 projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1, 0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    const VoodkaEnhancedShadowSettingsV1 defaultShadowSettings{
        sizeof(VoodkaEnhancedShadowSettingsV1),
        VK_ENHANCED_SHADOW_SETTINGS_VERSION_1,
        512, 512, 5.0f, 0.1f, {0, 0}};
    const VoodkaEnhancedShadowSettingsV1 testShadowSettings{
        sizeof(VoodkaEnhancedShadowSettingsV1),
        VK_ENHANCED_SHADOW_SETTINGS_VERSION_1,
        256, 256, 5.0f, 0.1f, {0, 0}};
    struct StateReset {
        const VoodkaEnhancedShadowSettingsV1& settings;
        ~StateReset() {
            vk_enhanced_test_capture_lighting_samples(0);
            vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
            vk_enhanced_configure_lighting_shadows_v1(&settings);
        }
    } stateReset{defaultShadowSettings};
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0 &&
                   vk_enhanced_configure_aa_v1(&aaConfig) != 0 &&
                   vk_enhanced_configure(&config) != 0 &&
                   vk_enhanced_set_scene_input_mode_v1(
                       VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0 &&
                   vk_enhanced_configure_lighting_shadows_v1(
                       &testShadowSettings) != 0 &&
                   vk_enhanced_test_capture_lighting_samples(1) != 0,
               "hard shadow map setup",
               "renderer, shadow settings, or sample capture configuration failed"))
        return false;

    constexpr uint8_t kTextureIndex = 30;
    const std::vector<uint8_t> texture(256u * 256u, kTextureIndex);
    VoodkaEnhancedLightingMaterialV1 material{};
    material.struct_size = sizeof(material);
    material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
    material.shading_model = VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS;
    material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
    material.cull_mode = VK_ENHANCED_LIGHTING_CULL_BACK;
    material.stable_id = 1;
    material.revision = 1;
    material.base_color_linear_rgba[0] = 1.0f;
    material.base_color_linear_rgba[1] = 1.0f;
    material.base_color_linear_rgba[2] = 1.0f;
    material.base_color_linear_rgba[3] = 1.0f;
    material.roughness_factor = 0.55f;
    material.index_of_refraction = 1.5f;
    const std::array<std::array<int32_t, 3>, 8> vertices{{
        {{-400, -240, 400}}, {{400, -240, 400}},
        {{400, 240, 400}}, {{-400, 240, 400}},
        {{-30, -30, 600}}, {{30, -30, 600}},
        {{30, 30, 600}}, {{-30, 30, 600}},
    }};
    constexpr uint32_t triangleIndices[4][3]{
        {0, 1, 2}, {0, 2, 3}, {4, 5, 6}, {4, 6, 7}};
    std::array<VoodkaEnhancedLightingMaterialV1, 1> materials{material};
    VoodkaEnhancedLightingLightV1 light{};
    light.struct_size = sizeof(light);
    light.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    light.type = VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL;
    light.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    light.casts_shadow = 1;
    light.stable_id = 1;
    light.revision = 1;
    light.direction_world[2] = -1.0f;
    light.color_linear_rgb[0] = 1.0f;
    light.color_linear_rgb[1] = 1.0f;
    light.color_linear_rgb[2] = 1.0f;
    light.radiometric_value = 3.0f;
    VoodkaEnhancedLightingFrameV1 frame{};
    frame.struct_size = sizeof(frame);
    frame.version = VK_ENHANCED_LIGHTING_FRAME_VERSION_1;
    frame.coordinate_system =
        VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD;
    frame.world_unit = VK_ENHANCED_LIGHTING_WORLD_UNIT_METER;
    frame.radiometry = VK_ENHANCED_LIGHTING_RADIOMETRY_SI;
    frame.material_count = 1;
    frame.light_count = 1;
    frame.scene_revision = 1;
    frame.lighting_revision = 1;
    frame.materials = materials.data();
    frame.materials_byte_length = sizeof(materials);
    frame.lights = &light;
    frame.lights_byte_length = sizeof(light);
    frame.depth.struct_size = sizeof(frame.depth);
    frame.depth.version = VK_ENHANCED_LIGHTING_DEPTH_VERSION_1;
    frame.depth.space = VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS;
    frame.depth.compare = VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID;
    frame.depth.near_m = 0.1f;
    frame.depth.far_m = 1000.0f;
    frame.depth.constant_bias_m = 0.02f;
    frame.depth.slope_bias_scale = 1.0f;
    frame.depth.max_bias_m = 0.75f;
    VoodkaEnhancedLightingResolveV1 resolve{};
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    resolve.camera_position_world_m[2] = 1000.0f;
    resolve.exposure_scale = 1.0f;
    Surface surface(0);

    const auto renderFrame = [&](uint64_t frameId,
                                 const VoodkaEnhancedLightingLightV1& frameLight,
                                 uint64_t lightingRevision,
                                 int32_t casterOffsetX,
                                 std::vector<uint8_t>& output,
                                 VoodkaEnhancedShadowMapStatsTestV1& shadowStats,
                                 VoodkaEnhancedLightingRadianceTestV1& center,
                                 VoodkaEnhancedLightingRadianceTestV1& shifted,
                                 bool capture) {
        frame.frame_id = frameId;
        frame.lighting_revision = lightingRevision;
        frame.lights = &frameLight;
        if (vk_enhanced_begin_scene_input_frame_v1(
                &surface.frame, surface.worker.get(), &projection) != 2 ||
            !vk_enhanced_set_lighting_frame_v1(
                surface.worker.get(), &frame, &resolve))
            return false;
        for (uint32_t triangleIndex = 0; triangleIndex < 4;
             ++triangleIndex) {
            VoodkaEnhancedTriangleInputV2 camera{};
            camera.struct_size = sizeof(camera);
            camera.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
            VoodkaEnhancedLightingTriangleV1 lighting{};
            lighting.struct_size = sizeof(lighting);
            lighting.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
            lighting.material_index = 0;
            lighting.instance_id = triangleIndex < 2 ? 1u : 2u;
            lighting.primitive_id = triangleIndex + 1u;
            lighting.geometry_revision = 1;
            for (uint32_t corner = 0; corner < 3; ++corner) {
                const uint32_t vertexIndex =
                    triangleIndices[triangleIndex][corner];
                const int32_t x = vertices[vertexIndex][0] +
                    (vertexIndex >= 4 ? casterOffsetX : 0);
                const int32_t y = vertices[vertexIndex][1];
                const int32_t z = vertices[vertexIndex][2];
                camera.vertex[corner] = {x, y, z, 0};
                lighting.vertex[corner].position_world_m[0] =
                    static_cast<float>(x);
                lighting.vertex[corner].position_world_m[1] =
                    static_cast<float>(y);
                lighting.vertex[corner].position_world_m[2] =
                    static_cast<float>(z);
                lighting.vertex[corner].normal_world[2] = 1.0f;
            }
            VoodkaRenderMaterial renderMaterial{};
            renderMaterial.texture0 = texture.data();
            VoodkaRenderTriangle exactTriangle{};
            exactTriangle.material_index = 0;
            exactTriangle.flags = 1;
            vk_enhanced_submit_lighting_triangle_v1(
                surface.worker.get(), &exactTriangle, &renderMaterial,
                &camera, &lighting);
        }
        vk_enhanced_end_frame(&surface.frame, surface.worker.get());
        VoodkaEnhancedRgbaFrameV1 rgba{};
        if (!vk_enhanced_test_get_shadow_map_stats(&shadowStats) ||
            !vk_enhanced_test_get_lighting_radiance(160, 100, &center) ||
            !vk_enhanced_test_get_lighting_radiance(200, 100, &shifted) ||
            !vk_enhanced_take_rgba_frame(&rgba) || !rgba.pixels ||
            rgba.width != kWidth || rgba.height != kHeight ||
            !surface.guardsIntact())
            return false;
        output.assign(rgba.pixels, rgba.pixels +
            static_cast<size_t>(rgba.row_stride) * rgba.height);
        return !capture || writeLightingChartCapture(
            rgba, "VOODKA_SHADOW_CAPTURE_PATH");
    };

    std::vector<uint8_t> firstOutput;
    std::vector<uint8_t> cachedOutput;
    std::vector<uint8_t> angledOutput;
    std::vector<uint8_t> movedCasterOutput;
    std::vector<uint8_t> spotOutput;
    std::vector<uint8_t> movedSpotOutput;
    VoodkaEnhancedShadowMapStatsTestV1 firstStats{};
    VoodkaEnhancedShadowMapStatsTestV1 cachedStats{};
    VoodkaEnhancedShadowMapStatsTestV1 angledStats{};
    VoodkaEnhancedShadowMapStatsTestV1 casterStats{};
    VoodkaEnhancedShadowMapStatsTestV1 spotStats{};
    VoodkaEnhancedShadowMapStatsTestV1 movedSpotStats{};
    VoodkaEnhancedLightingRadianceTestV1 center{};
    VoodkaEnhancedLightingRadianceTestV1 shifted{};
    if (!renderFrame(1, light, 1, 0, firstOutput, firstStats,
                     center, shifted, false) ||
        !check(firstStats.shadow_enabled == 1 && firstStats.cache_hit == 0 &&
                   firstStats.source_triangles == 4 &&
                   firstStats.depth_writes > 0 &&
                   firstStats.map_bytes == 256u * 256u * sizeof(float) &&
                   center.valid != 0 && shifted.valid != 0 &&
                   center.radiance_linear_rgb[0] <
                       shifted.radiance_linear_rgb[0],
               "directional hard shadow",
               "the caster did not occlude the receiver or map preflight/statistics were invalid"))
        return false;
    if (!renderFrame(2, light, 1, 0, cachedOutput, cachedStats,
                     center, shifted, false) ||
        !check(cachedStats.cache_hit == 1 &&
                   cachedStats.build_wall_ns == 0 &&
                   firstOutput == cachedOutput,
               "static shadow cache reuse",
               "an unchanged static light and caster set did not reuse the identical map"))
        return false;

    VoodkaEnhancedLightingLightV1 angledLight = light;
    angledLight.revision = 2;
    angledLight.direction_world[0] = 0.3f;
    angledLight.direction_world[2] = -0.9539392f;
    if (!renderFrame(3, angledLight, 2, 0, angledOutput, angledStats,
                     center, shifted, true))
        return false;
    if (!vk_enhanced_test_get_lighting_radiance(155, 100, &center) ||
        !vk_enhanced_test_get_lighting_radiance(170, 100, &shifted))
        return false;
    if (
        !check(angledStats.cache_hit == 0 &&
                   angledStats.invalidation_reason ==
                       VK_ENHANCED_SHADOW_CACHE_LIGHT_TEST &&
                   center.radiance_linear_rgb[0] >
                       shifted.radiance_linear_rgb[0],
               "directional light movement invalidates shadow map",
               "a moved light reused stale depth or failed to move the penumbra-free shadow"))
        return false;

    VoodkaEnhancedLightingLightV1 verticalLight = light;
    verticalLight.revision = 3;
    std::vector<uint8_t> verticalOutput;
    VoodkaEnhancedShadowMapStatsTestV1 verticalStats{};
    if (!renderFrame(4, verticalLight, 3, 0, verticalOutput,
                     verticalStats, center, shifted, false))
        return false;
    if (!renderFrame(5, verticalLight, 3, 220, movedCasterOutput,
                     casterStats, center, shifted, false) ||
        !check(casterStats.cache_hit == 0 &&
                   casterStats.invalidation_reason ==
                       VK_ENHANCED_SHADOW_CACHE_CASTER_TEST &&
                   center.radiance_linear_rgb[0] > 0.0f,
               "caster movement invalidates shadow map",
               "the exact world-geometry cache key failed to replace stale caster depth"))
        return false;

    VoodkaEnhancedLightingLightV1 spotLight{};
    spotLight.struct_size = sizeof(spotLight);
    spotLight.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    spotLight.type = VK_ENHANCED_LIGHTING_LIGHT_SPOT;
    spotLight.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    spotLight.casts_shadow = 1;
    spotLight.stable_id = 2;
    spotLight.revision = 1;
    spotLight.position_world_m[2] = 700.0f;
    spotLight.direction_world[2] = -1.0f;
    spotLight.color_linear_rgb[0] = 1.0f;
    spotLight.color_linear_rgb[1] = 1.0f;
    spotLight.color_linear_rgb[2] = 1.0f;
    spotLight.radiometric_value = 1000000.0f;
    spotLight.range_m = 900.0f;
    spotLight.source_radius_m = 0.1f;
    spotLight.inner_cone_cos = 0.95f;
    spotLight.outer_cone_cos = 0.8f;
    std::vector<uint8_t> spotReferenceOutput;
    VoodkaEnhancedShadowMapStatsTestV1 spotReferenceStats{};
    if (!renderFrame(6, spotLight, 4, 0, spotReferenceOutput,
                     spotReferenceStats, center, shifted, false))
        return false;
    if (
        !check(spotReferenceStats.shadow_enabled == 1 &&
                   center.radiance_linear_rgb[0] <
                       shifted.radiance_linear_rgb[0],
               "spot perspective hard shadow",
               "the spot projection failed to occlude its receiver"))
        return false;
    VoodkaEnhancedLightingLightV1 movedSpot = spotLight;
    movedSpot.position_world_m[0] = 100.0f;
    movedSpot.revision = 2;
    if (!renderFrame(7, movedSpot, 5, 0, movedSpotOutput,
                     movedSpotStats, center, shifted, false) ||
        !check(movedSpotStats.cache_hit == 0 &&
                   movedSpotStats.invalidation_reason ==
                       VK_ENHANCED_SHADOW_CACHE_LIGHT_TEST &&
                   center.radiance_linear_rgb[0] > 0.0f,
               "spot light movement invalidates shadow map",
               "a moved spot light reused stale depth or the receiver remained occluded"))
        return false;

    const VoodkaEnhancedShadowSettingsV2 cascadeSettings{
        sizeof(VoodkaEnhancedShadowSettingsV2),
        VK_ENHANCED_SHADOW_SETTINGS_VERSION_2,
        2048, 2048, 3, 1, 0.5f, 0.1f, 5.0f, 0.1f, {0, 0}};
    if (!check(vk_enhanced_configure_lighting_shadows_v2(
                   &cascadeSettings) != 0,
               "cascade profile configuration",
               "the validated three-cascade PCF profile was rejected"))
        return false;
    frame.depth.max_bias_m = 1.5f;
    resolve.camera_position_world_m[0] = 0.0f;
    std::vector<uint8_t> cascadeOutput;
    VoodkaEnhancedShadowMapStatsTestV1 cascadeStatsV1{};
    if (!renderFrame(8, light, 6, 0, cascadeOutput, cascadeStatsV1,
                     center, shifted, true))
        return false;
    VoodkaEnhancedShadowMapStatsTestV2 cascadeStats{};
    if (!check(vk_enhanced_test_get_shadow_map_stats_v2(&cascadeStats) != 0 &&
                   cascadeStats.shadow_enabled == 1 &&
                   cascadeStats.cache_hit == 0 &&
                   cascadeStats.cascade_count == 3 &&
                   cascadeStats.pcf_radius_texels == 1 &&
                   cascadeStats.map_bytes ==
                       3u * 2048u * 2048u * sizeof(float) &&
                   cascadeStats.pcf_taps > 0 &&
                   center.valid != 0 && shifted.valid != 0 &&
                   center.radiance_linear_rgb[0] <
                       shifted.radiance_linear_rgb[0],
               "three-cascade PCF renderer integration",
               "the renderer did not build three maps, issue 3x3 comparisons, and retain the expected receiver shadow"))
        return false;

    const double firstCascadeFar =
        voodka::enhanced::shadows::practicalCascadeSplit(
            frame.depth.near_m, frame.depth.far_m, 1.0 / 3.0,
            cascadeSettings.cascade_split_lambda);
    const double cascadeTexelWidth = 2.0 *
        (firstCascadeFar * std::sqrt(1.0 + 1.6 * 1.6 + 1.0) +
         cascadeSettings.directional_padding_m) /
        cascadeSettings.map_width;
    resolve.camera_position_world_m[0] =
        static_cast<float>(0.49 * cascadeTexelWidth);
    std::vector<uint8_t> subTexelOutput;
    VoodkaEnhancedShadowMapStatsTestV1 subTexelStatsV1{};
    if (!renderFrame(9, light, 6, 0, subTexelOutput, subTexelStatsV1,
                     center, shifted, false) ||
        !vk_enhanced_test_get_shadow_map_stats_v2(&cascadeStats) ||
        !check(cascadeStats.cache_hit == 1 &&
                   cascadeStats.pcf_taps > 0,
               "sub-texel static cascade cache",
               "a camera pan below half of the near cascade texel invalidated the snapped maps"))
        return false;
    resolve.camera_position_world_m[0] =
        static_cast<float>(1.1 * cascadeTexelWidth);
    std::vector<uint8_t> movedCascadeOutput;
    VoodkaEnhancedShadowMapStatsTestV1 movedCascadeStatsV1{};
    if (!renderFrame(10, light, 6, 0, movedCascadeOutput,
                     movedCascadeStatsV1, center, shifted, false) ||
        !vk_enhanced_test_get_shadow_map_stats_v2(&cascadeStats) ||
        !check(cascadeStats.cache_hit == 0 &&
                   cascadeStats.invalidation_reason ==
                       VK_ENHANCED_SHADOW_CACHE_CAMERA_TEST,
               "cascade camera fit cache invalidation",
               "a camera pan across the snapped cascade texel boundary reused stale map bounds"))
        return false;

    VoodkaEnhancedRendererOptions parallelConfig = config;
    parallelConfig.workers = 4;
    if (!check(vk_enhanced_configure(&parallelConfig) != 0,
               "parallel cascade setup",
               "four-worker enhanced renderer configuration was rejected"))
        return false;
    resolve.camera_position_world_m[0] = 0.0f;
    std::vector<uint8_t> parallelCascadeOutput;
    VoodkaEnhancedShadowMapStatsTestV1 parallelCascadeStatsV1{};
    if (!renderFrame(11, light, 6, 0, parallelCascadeOutput,
                     parallelCascadeStatsV1, center, shifted, false) ||
        !check(parallelCascadeOutput == cascadeOutput,
               "parallel cascade determinism",
               "four-worker PCF shading changed bytes from the one-worker frame"))
        return false;
    if (!vk_enhanced_configure(&config)) return false;
    std::vector<uint8_t> angledCascadeOutput;
    VoodkaEnhancedShadowMapStatsTestV1 angledCascadeStatsV1{};
    if (!renderFrame(12, angledLight, 7, 0, angledCascadeOutput,
                     angledCascadeStatsV1, center, shifted, true) ||
        !vk_enhanced_test_get_shadow_map_stats_v2(&cascadeStats) ||
        !check(cascadeStats.cascade_count == 3 &&
                   cascadeStats.pcf_radius_texels == 1 &&
                   cascadeStats.pcf_taps > 0,
               "oblique cascaded PCF capture",
               "the angled directional shadow did not render through all cascades"))
        return false;
    const auto outputLuminance = [&](uint32_t x, uint32_t y) {
        const size_t offset =
            (static_cast<size_t>(y) * kWidth + x) * 4u;
        return 0.2126 * angledCascadeOutput[offset] +
               0.7152 * angledCascadeOutput[offset + 1u] +
               0.0722 * angledCascadeOutput[offset + 2u];
    };
    double litReference = 0.0;
    uint32_t litReferenceCount = 0;
    for (uint32_t y = 94; y <= 106; ++y)
        for (uint32_t x = 202; x <= 218; ++x) {
            litReference += outputLuminance(x, y);
            ++litReferenceCount;
        }
    litReference /= litReferenceCount;
    double shadowWeight = 0.0;
    double shadowWeightedX = 0.0;
    for (uint32_t y = 90; y <= 110; ++y)
        for (uint32_t x = 164; x <= 194; ++x) {
            const double weight = std::max(
                0.0, litReference - outputLuminance(x, y));
            shadowWeight += weight;
            shadowWeightedX += x * weight;
        }
    const double measuredShadowCenterX = shadowWeightedX / shadowWeight;
    const double geometricShadowOffsetPixels = 100.0 *
        (-(static_cast<double>(angledLight.direction_world[0]) /
           angledLight.direction_world[2]) * (600.0 - 400.0)) / 400.0;
    if (!check(shadowWeight > 0.0 &&
                   std::abs(measuredShadowCenterX -
                            (160.0 + geometricShadowOffsetPixels)) < 2.0,
               "cascaded shadow bias detachment limit",
               "the PCF shadow centroid moved more than two pixels from the geometric projection"))
        return false;

    std::printf("[enhanced_renderer] L8/L9 shadows: legacy hard maps and cache invalidation passed; three stable cascades with 3x3 PCF used %llu taps / %llu bytes; sub-texel cache hit, 1/4-worker parity, and shadow centroid %.2f px vs %.2f px predicted passed\n",
                static_cast<unsigned long long>(cascadeStats.pcf_taps),
                static_cast<unsigned long long>(cascadeStats.map_bytes),
                measuredShadowCenterX - 160.0,
                geometricShadowOffsetPixels);
    std::printf("[enhanced_renderer] L8 one-map baseline bytes=%llu\n",
                static_cast<unsigned long long>(firstStats.map_bytes));
    return true;
}

bool testForwardPlusPointAndSpotLighting() {
    RendererStatsScope statsScope;
    setGrayPalette();
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    const VoodkaEnhancedCameraProjectionV1 projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1, 0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    struct StateReset {
        ~StateReset() {
            vk_enhanced_test_set_lighting_tile_list_budgets(0, 0);
            vk_enhanced_test_capture_lighting_samples(0);
            vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
        }
    } stateReset;
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0 &&
                   vk_enhanced_configure_aa_v1(&aaConfig) != 0 &&
                   vk_enhanced_configure(&config) != 0 &&
                   vk_enhanced_set_scene_input_mode_v1(
                       VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0 &&
                   vk_enhanced_test_capture_lighting_samples(1) != 0 &&
                   vk_enhanced_test_set_lighting_tile_list_budgets(0, 0) != 0,
               "forward-plus lighting",
               "renderer, output, or sample capture configuration failed"))
        return false;

    constexpr uint8_t kTextureIndex = 30;
    const std::vector<uint8_t> texture(256u * 256u, kTextureIndex);
    VoodkaEnhancedLightingMaterialV1 material{};
    material.struct_size = sizeof(material);
    material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
    material.shading_model = VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS;
    material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
    material.cull_mode = VK_ENHANCED_LIGHTING_CULL_BACK;
    material.stable_id = 1;
    material.revision = 1;
    material.base_color_linear_rgba[0] = 0.8f;
    material.base_color_linear_rgba[1] = 0.7f;
    material.base_color_linear_rgba[2] = 0.6f;
    material.base_color_linear_rgba[3] = 1.0f;
    material.metallic_factor = 0.2f;
    material.roughness_factor = 0.45f;
    material.index_of_refraction = 1.5f;

    std::array<VoodkaEnhancedLightingLightV1, 5> lights{};
    const auto initializeLight = [](VoodkaEnhancedLightingLightV1& light,
                                   uint32_t type, uint64_t stableId,
                                   float radiometricValue) {
        light.struct_size = sizeof(light);
        light.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
        light.type = type;
        light.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
        light.stable_id = stableId;
        light.revision = 1;
        light.color_linear_rgb[0] = 1.0f;
        light.color_linear_rgb[1] = 1.0f;
        light.color_linear_rgb[2] = 1.0f;
        light.radiometric_value = radiometricValue;
    };
    initializeLight(lights[0], VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL, 1, 2.0f);
    lights[0].direction_world[2] = 1.0f;
    initializeLight(lights[1], VK_ENHANCED_LIGHTING_LIGHT_POINT, 2, 160.0f);
    lights[1].position_world_m[0] = -50.0f;
    lights[1].position_world_m[2] = 120.0f;
    lights[1].range_m = 15.0f;
    lights[1].source_radius_m = 0.2f;
    initializeLight(lights[2], VK_ENHANCED_LIGHTING_LIGHT_SPOT, 3, 160.0f);
    lights[2].position_world_m[0] = 50.0f;
    lights[2].position_world_m[2] = 120.0f;
    lights[2].direction_world[2] = 1.0f;
    lights[2].range_m = 15.0f;
    lights[2].source_radius_m = 0.2f;
    lights[2].inner_cone_cos = 0.95f;
    lights[2].outer_cone_cos = 0.7f;
    initializeLight(lights[3], VK_ENHANCED_LIGHTING_LIGHT_POINT, 4, 400.0f);
    lights[3].position_world_m[0] = -150.0f;
    lights[3].position_world_m[2] = 128.0f;
    lights[3].range_m = 10.0f;
    lights[3].source_radius_m = 0.2f;
    initializeLight(
        lights[4], VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE, 5, 0.2f);

    VoodkaEnhancedLightingFrameV1 frame{};
    frame.struct_size = sizeof(frame);
    frame.version = VK_ENHANCED_LIGHTING_FRAME_VERSION_1;
    frame.coordinate_system =
        VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD;
    frame.world_unit = VK_ENHANCED_LIGHTING_WORLD_UNIT_METER;
    frame.radiometry = VK_ENHANCED_LIGHTING_RADIOMETRY_SI;
    frame.material_count = 1;
    frame.light_count = static_cast<uint32_t>(lights.size());
    frame.scene_revision = 1;
    frame.lighting_revision = 1;
    frame.materials = &material;
    frame.materials_byte_length = sizeof(material);
    frame.lights = lights.data();
    frame.lights_byte_length = sizeof(lights);
    frame.depth.struct_size = sizeof(frame.depth);
    frame.depth.version = VK_ENHANCED_LIGHTING_DEPTH_VERSION_1;
    frame.depth.space = VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS;
    frame.depth.compare = VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID;
    frame.depth.near_m = 0.1f;
    frame.depth.far_m = 1000.0f;
    VoodkaEnhancedLightingResolveV1 resolve{};
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    resolve.exposure_scale = 1.0f;

    using Position = std::array<std::array<int32_t, 3>, 3>;
    const Position positions[3] = {
        {{{-70, -20, 128}, {-30, -20, 128}, {-50, 20, 128}}},
        {{{-20, -20, 128}, {20, -20, 128}, {0, 20, 128}}},
        {{{30, -20, 128}, {70, -20, 128}, {50, 20, 128}}},
    };
    constexpr uint32_t sampleX[3] = {120, 160, 199};
    constexpr uint32_t sampleY = 95;
    Surface surface(0);
    std::vector<uint8_t> binnedOutput;
    std::array<std::array<double, 3>, 3> binnedRadiance{};
    const auto render = [&](uint64_t frameId) {
        if (vk_enhanced_begin_scene_input_frame_v1(
                &surface.frame, surface.worker.get(), &projection) != 2)
            return false;
        frame.frame_id = frameId;
        if (!vk_enhanced_set_lighting_frame_v1(
                surface.worker.get(), &frame, &resolve))
            return false;
        VoodkaRenderMaterial renderMaterial{};
        renderMaterial.texture0 = texture.data();
        for (uint32_t index = 0; index < 3; ++index) {
            VoodkaEnhancedTriangleInputV2 camera{};
            camera.struct_size = sizeof(camera);
            camera.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
            VoodkaEnhancedLightingTriangleV1 lighting{};
            lighting.struct_size = sizeof(lighting);
            lighting.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
            lighting.material_index = 0;
            lighting.instance_id = index + 1u;
            lighting.primitive_id = index + 100u;
            lighting.geometry_revision = 1;
            for (uint32_t vertex = 0; vertex < 3; ++vertex) {
                for (uint32_t axis = 0; axis < 3; ++axis) {
                    const int32_t value = positions[index][vertex][axis];
                    if (axis == 0) camera.vertex[vertex].camera_x = value;
                    else if (axis == 1) camera.vertex[vertex].camera_y = value;
                    else camera.vertex[vertex].camera_z = value;
                    lighting.vertex[vertex].position_world_m[axis] =
                        static_cast<float>(value);
                }
                lighting.vertex[vertex].normal_world[2] = -1.0f;
            }
            VoodkaRenderTriangle exact{};
            exact.material_index = 0;
            exact.flags = 1;
            vk_enhanced_submit_lighting_triangle_v1(
                surface.worker.get(), &exact, &renderMaterial, &camera,
                &lighting);
        }
        vk_enhanced_end_frame(&surface.frame, surface.worker.get());
        VoodkaEnhancedRendererStats rendererStats{};
        VoodkaEnhancedRgbaFrameV1 rgba{};
        if (!vk_enhanced_get_last_stats(&rendererStats) ||
            rendererStats.fallback != 0 || rendererStats.primitive_count != 3 ||
            !surface.guardsIntact() ||
            !vk_enhanced_take_rgba_frame(&rgba) || !rgba.pixels)
            return false;
        if (frameId == 1) {
            binnedOutput.assign(
                rgba.pixels, rgba.pixels +
                    static_cast<size_t>(rgba.row_stride) * rgba.height);
            if (!writeLightingChartCapture(rgba)) return false;
            for (uint32_t index = 0; index < 3; ++index) {
                VoodkaEnhancedLightingRadianceTestV1 sample{};
                if (!vk_enhanced_test_get_lighting_radiance(
                        sampleX[index], sampleY, &sample))
                    return false;
                std::copy_n(sample.radiance_linear_rgb, 3,
                            binnedRadiance[index].begin());
            }
        } else if (rgba.row_stride * rgba.height != binnedOutput.size() ||
                   !std::equal(binnedOutput.begin(), binnedOutput.end(),
                               rgba.pixels)) {
            return false;
        }
        return true;
    };

    if (!check(render(1), "forward-plus lighting",
               "the binned point/spot lighting frame failed"))
        return false;
    VoodkaEnhancedLightingTileListStatsTestV1 listStats{};
    if (!check(vk_enhanced_test_get_lighting_tile_list_stats(&listStats) &&
                   listStats.mode == 1 && listStats.light_references > 0 &&
                   listStats.candidate_intersection_tests > 0 &&
                   listStats.maximum_lights_per_tile >= 3,
               "forward-plus tile lists",
               "the frame did not produce bounded deterministic tile lists"))
        return false;
    const VoodkaEnhancedLightingTileListStatsTestV1 binnedStats = listStats;
    const std::array<std::array<uint32_t, 4>, 3> expectedLists{{
        {{0, 1, 4, 0}}, {{0, 4, 0, 0}}, {{0, 2, 4, 0}},
    }};
    const std::array<uint32_t, 3> expectedCounts{3, 2, 3};
    for (uint32_t sample = 0; sample < 3; ++sample) {
        uint32_t indices[5]{};
        uint32_t count = 0;
        if (!check(vk_enhanced_test_get_lighting_tile_list_for_pixel(
                       sampleX[sample], sampleY, indices, 5, &count) &&
                       count == expectedCounts[sample] &&
                       std::equal(indices, indices + count,
                                  expectedLists[sample].begin()),
                   "forward-plus light culling",
                   "tile membership lost, duplicated, or reordered a light"))
            return false;
    }
    uint64_t checkedVisibleSamples = 0;
    for (uint32_t y = 0; y < kHeight; ++y) {
        for (uint32_t x = 0; x < kWidth; ++x) {
            VoodkaEnhancedLightingSampleTestV1 receiver{};
            if (!vk_enhanced_test_get_lighting_sample(x, y, &receiver))
                continue;
            ++checkedVisibleSamples;
            uint32_t indices[5]{};
            uint32_t count = 0;
            if (!vk_enhanced_test_get_lighting_tile_list_for_pixel(
                    x, y, indices, 5, &count))
                return false;
            for (uint32_t lightIndex = 1; lightIndex <= 3; ++lightIndex) {
                const auto& light = lights[lightIndex];
                const double dx = light.position_world_m[0] -
                                  receiver.position_world_m[0];
                const double dy = light.position_world_m[1] -
                                  receiver.position_world_m[1];
                const double dz = light.position_world_m[2] -
                                  receiver.position_world_m[2];
                const double distanceSquared = dx * dx + dy * dy + dz * dz;
                if (distanceSquared >=
                    static_cast<double>(light.range_m) * light.range_m)
                    continue;
                if (!check(std::find(indices, indices + count, lightIndex) !=
                               indices + count,
                           "forward-plus no-false-negative coverage",
                           "a finite-range light affecting a visible receiver was culled"))
                    return false;
            }
        }
    }
    if (!check(checkedVisibleSamples > 0,
               "forward-plus conservative coverage",
               "the receiver coverage oracle found no visible samples"))
        return false;

    uint8_t displayRgb[3]{};
    uint16_t textureLinearQ16[3]{};
    vk_enhanced_test_get_palette_entry(kTextureIndex, displayRgb,
                                       textureLinearQ16);
    for (uint32_t sampleIndex : {0u, 2u}) {
        VoodkaEnhancedLightingSampleTestV1 sample{};
        VoodkaEnhancedLightingRadianceTestV1 actual{};
        if (!check(vk_enhanced_test_get_lighting_sample(
                       sampleX[sampleIndex], sampleY, &sample) &&
                       vk_enhanced_test_get_lighting_radiance(
                           sampleX[sampleIndex], sampleY, &actual),
                   "forward-plus light oracle",
                   "a local-light chart sample was not captured"))
            return false;
        const voodka::render::lighting::Vec3d position{
            sample.position_world_m[0], sample.position_world_m[1],
            sample.position_world_m[2]};
        const voodka::render::lighting::Vec3d normal{
            sample.normal_world[0], sample.normal_world[1],
            sample.normal_world[2]};
        const voodka::render::lighting::Vec3d view{
            resolve.camera_position_world_m[0] - position.x,
            resolve.camera_position_world_m[1] - position.y,
            resolve.camera_position_world_m[2] - position.z};
        const voodka::render::lighting::Rgbd baseColor{
            textureLinearQ16[0] / 65535.0 * material.base_color_linear_rgba[0],
            textureLinearQ16[1] / 65535.0 * material.base_color_linear_rgba[1],
            textureLinearQ16[2] / 65535.0 * material.base_color_linear_rgba[2]};
        const voodka::render::lighting::BrdfMaterial brdfMaterial{
            baseColor, material.metallic_factor, material.roughness_factor,
            material.index_of_refraction};
        double expected[3]{
            baseColor.r * (1.0 - material.metallic_factor) *
                lights[4].radiometric_value /
                voodka::render::lighting::kPi * lights[4].color_linear_rgb[0],
            baseColor.g * (1.0 - material.metallic_factor) *
                lights[4].radiometric_value /
                voodka::render::lighting::kPi * lights[4].color_linear_rgb[1],
            baseColor.b * (1.0 - material.metallic_factor) *
                lights[4].radiometric_value /
                voodka::render::lighting::kPi * lights[4].color_linear_rgb[2]};
        const auto addOracleLight = [&](uint32_t lightIndex) {
            const auto& light = lights[lightIndex];
            voodka::render::lighting::Vec3d incoming{
                light.type == VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL
                    ? -light.direction_world[0]
                    : light.position_world_m[0] - position.x,
                light.type == VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL
                    ? -light.direction_world[1]
                    : light.position_world_m[1] - position.y,
                light.type == VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL
                    ? -light.direction_world[2]
                    : light.position_world_m[2] - position.z};
            double attenuation = 1.0;
            double spot = 1.0;
            if (light.type != VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL) {
                const double distance = std::sqrt(
                    incoming.x * incoming.x + incoming.y * incoming.y +
                    incoming.z * incoming.z);
                if (voodka::render::lighting::pointSpotAttenuation(
                        distance, light.source_radius_m, light.range_m,
                        attenuation) !=
                    voodka::render::lighting::MathResult::Success)
                    return false;
                incoming.x /= distance;
                incoming.y /= distance;
                incoming.z /= distance;
                if (light.type == VK_ENHANCED_LIGHTING_LIGHT_SPOT) {
                    const double cosineTheta =
                        -(light.direction_world[0] * incoming.x +
                          light.direction_world[1] * incoming.y +
                          light.direction_world[2] * incoming.z);
                    if (voodka::render::lighting::spotConeResponse(
                            cosineTheta, light.inner_cone_cos,
                            light.outer_cone_cos, spot) !=
                        voodka::render::lighting::MathResult::Success)
                        return false;
                }
            }
            voodka::render::lighting::Rgbd brdf{};
            if (voodka::render::lighting::evaluateCookTorranceGgx(
                    brdfMaterial, normal, incoming, view, brdf) !=
                voodka::render::lighting::MathResult::Success)
                return false;
            const double normalLight = std::max(
                normal.x * incoming.x + normal.y * incoming.y +
                    normal.z * incoming.z,
                0.0);
            const double scale = light.radiometric_value * attenuation *
                                 spot * normalLight;
            expected[0] += brdf.r * light.color_linear_rgb[0] * scale;
            expected[1] += brdf.g * light.color_linear_rgb[1] * scale;
            expected[2] += brdf.b * light.color_linear_rgb[2] * scale;
            return true;
        };
        if (!addOracleLight(0) || !addOracleLight(sampleIndex == 0 ? 1u : 2u))
            return false;
        for (uint32_t channel = 0; channel < 3; ++channel) {
            if (!check(std::abs(actual.radiance_linear_rgb[channel] -
                                expected[channel]) <=
                               2.0e-5 * std::max(1.0, expected[channel]) &&
                           std::abs(actual.radiance_linear_rgb[channel] -
                                    binnedRadiance[sampleIndex][channel]) <
                               1.0e-7,
                       "forward-plus physical lighting",
                       "point/spot attenuation, cone, or BRDF differs from oracle"))
                return false;
        }
    }

    if (!check(vk_enhanced_test_set_lighting_tile_list_budgets(
                   8u * 1024u * 1024u, 0) != 0 && render(2),
               "forward-plus brute-force fallback",
               "reference overflow did not render through the all-lights path"))
        return false;
    if (!check(vk_enhanced_test_get_lighting_tile_list_stats(&listStats) &&
                   listStats.mode == 2 && listStats.light_references == 0,
               "forward-plus brute-force fallback",
               "overflow was not recorded as the conservative brute-force mode"))
        return false;
    uint32_t fallbackIndices[5]{};
    uint32_t fallbackCount = 0;
    constexpr std::array<uint32_t, 5> expectedFallbackIndices{0, 1, 2, 3, 4};
    if (!check(vk_enhanced_test_get_lighting_tile_list_for_pixel(
                   sampleX[1], sampleY, fallbackIndices, 5, &fallbackCount) &&
                   fallbackCount == lights.size() &&
                   std::equal(fallbackIndices,
                              fallbackIndices + fallbackCount,
                              expectedFallbackIndices.begin()),
               "forward-plus brute-force list",
               "the fallback did not retain every submitted light"))
        return false;
    std::printf("[enhanced_renderer] L6 forward-plus: refs=%llu, tests=%llu, max-lights/tile=%u, binned/brute-force images match\n",
                static_cast<unsigned long long>(binnedStats.light_references),
                static_cast<unsigned long long>(binnedStats.candidate_intersection_tests),
                binnedStats.maximum_lights_per_tile);
    return true;
}

bool testRectangleAreaLightingAndSurfaceMaps() {
    RendererStatsScope statsScope;
    setGrayPalette();
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 4,
        VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedCameraProjectionV1 projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1, 0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    struct OutputModeReset {
        ~OutputModeReset() {
            vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
        }
    } outputModeReset;
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0,
               "L10 output setup", "RGBA8 output mode was rejected") ||
        !check(vk_enhanced_configure_aa_v1(&aaConfig) != 0,
               "L10 AA setup", "AA-none configuration was rejected") ||
        !check(vk_enhanced_configure(&config) != 0,
               "L10 renderer setup", "four-worker linear mode was rejected") ||
        !check(vk_enhanced_set_scene_input_mode_v1(
                   VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0,
               "L10 input setup", "camera scene input was rejected") ||
        !check(vk_enhanced_test_capture_lighting_samples(1) != 0,
               "L10 capture setup", "lighting sample capture was rejected"))
        return false;
    struct CaptureReset {
        ~CaptureReset() { vk_enhanced_test_capture_lighting_samples(0); }
    } captureReset;

    constexpr uint8_t kTextureIndex = 42;
    const std::vector<uint8_t> texture(256u * 256u, kTextureIndex);
    VoodkaEnhancedLightingMaterialV1 material{};
    material.struct_size = sizeof(material);
    material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
    material.shading_model = VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS;
    material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
    material.cull_mode = VK_ENHANCED_LIGHTING_CULL_BACK;
    material.stable_id = 1;
    material.revision = 1;
    material.base_color_linear_rgba[0] = 0.8f;
    material.base_color_linear_rgba[1] = 0.65f;
    material.base_color_linear_rgba[2] = 0.4f;
    material.base_color_linear_rgba[3] = 1.0f;
    material.metallic_factor = 0.1f;
    material.roughness_factor = 0.4f;
    material.index_of_refraction = 1.5f;

    VoodkaEnhancedLightingLightV1 area{};
    area.struct_size = sizeof(area);
    area.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    area.type = VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE;
    area.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    area.stable_id = 10;
    area.revision = 1;
    area.position_world_m[2] = 100.0f;
    area.color_linear_rgb[0] = 1.0f;
    area.color_linear_rgb[1] = 0.9f;
    area.color_linear_rgb[2] = 0.8f;
    area.radiometric_value = 600.0f;
    area.axis_u_world[0] = 1.0f;
    area.axis_v_world[1] = 1.0f;
    area.area_size_m[0] = 4.0f;
    area.area_size_m[1] = 4.0f;

    VoodkaEnhancedLightingFrameV1 lightingFrame{};
    lightingFrame.struct_size = sizeof(lightingFrame);
    lightingFrame.version = VK_ENHANCED_LIGHTING_FRAME_VERSION_1;
    lightingFrame.coordinate_system =
        VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD;
    lightingFrame.world_unit = VK_ENHANCED_LIGHTING_WORLD_UNIT_METER;
    lightingFrame.radiometry = VK_ENHANCED_LIGHTING_RADIOMETRY_SI;
    lightingFrame.material_count = 1;
    lightingFrame.light_count = 1;
    lightingFrame.scene_revision = 1;
    lightingFrame.lighting_revision = 1;
    lightingFrame.materials = &material;
    lightingFrame.materials_byte_length = sizeof(material);
    lightingFrame.lights = &area;
    lightingFrame.lights_byte_length = sizeof(area);
    lightingFrame.depth.struct_size = sizeof(lightingFrame.depth);
    lightingFrame.depth.version = VK_ENHANCED_LIGHTING_DEPTH_VERSION_1;
    lightingFrame.depth.space =
        VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS;
    lightingFrame.depth.compare =
        VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID;
    lightingFrame.depth.near_m = 0.1f;
    lightingFrame.depth.far_m = 1000.0f;
    VoodkaEnhancedLightingResolveV1 resolve{};
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    resolve.exposure_scale = 1.0f;

    const std::array<uint8_t, 12> normalPixels{
        218, 128, 236, 218, 128, 236,
        218, 128, 236, 218, 128, 236};
    VoodkaEnhancedLightingSurfaceMapsV1 maps{};
    maps.struct_size = sizeof(maps);
    maps.version = VK_ENHANCED_SURFACE_MAPS_VERSION_1;
    maps.material_stable_id = material.stable_id;
    maps.normal_strength = 1.0f;
    maps.normal_map.struct_size = sizeof(maps.normal_map);
    maps.normal_map.version = VK_ENHANCED_DATA_TEXTURE_VERSION_1;
    maps.normal_map.pixels = normalPixels.data();
    maps.normal_map.byte_length = normalPixels.size();
    maps.normal_map.width = 2;
    maps.normal_map.height = 2;
    maps.normal_map.row_stride_bytes = 6;
    maps.normal_map.format = VK_ENHANCED_DATA_TEXTURE_RGB8;
    maps.normal_map.wrap_u = VK_ENHANCED_DATA_TEXTURE_REPEAT;
    maps.normal_map.wrap_v = VK_ENHANCED_DATA_TEXTURE_REPEAT;
    maps.normal_map.filter = VK_ENHANCED_DATA_TEXTURE_BILINEAR;

    Surface surface(0);
    VoodkaRenderMaterial renderMaterial{};
    renderMaterial.texture0 = texture.data();
    VoodkaRenderTriangle exactTriangle{};
    exactTriangle.material_index = 0;
    exactTriangle.flags = 1;
    const auto render = [&](uint64_t frameId, bool bindMaps, bool writeCapture,
                            std::vector<uint8_t>& output,
                            VoodkaEnhancedLightingRadianceTestV1& radiance) {
        const uint32_t beginResult = vk_enhanced_begin_scene_input_frame_v1(
            &surface.frame, surface.worker.get(), &projection);
        if (!check(beginResult == 2,
                   "L10 renderer frame",
                   "camera-space frame setup did not select the enhanced path"))
            return false;
        lightingFrame.frame_id = frameId;
        if (!check(vk_enhanced_set_lighting_frame_v1(
                       surface.worker.get(), &lightingFrame, &resolve) != 0,
                   "L10 lighting frame contract",
                   "the rectangle-light frame was rejected"))
            return false;
        if (bindMaps) {
            VoodkaEnhancedLightingSurfaceMapsV1 unknownMaterial = maps;
            unknownMaterial.material_stable_id = 99;
            if (!check(vk_enhanced_set_lighting_surface_maps_v1(
                           surface.worker.get(), &unknownMaterial, 1) == 0,
                       "L10 material map identity",
                       "a map binding with an unknown stable ID was accepted"))
                return false;
            const VoodkaEnhancedLightingSurfaceMapsV1 duplicateMaps[2]{
                maps, maps};
            if (!check(vk_enhanced_set_lighting_surface_maps_v1(
                           surface.worker.get(), duplicateMaps, 2) == 0,
                       "L10 unique map binding",
                       "duplicate bindings for one material were accepted"))
                return false;
            if (!check(vk_enhanced_set_lighting_surface_maps_v1(
                           surface.worker.get(), &maps, 1) != 0,
                       "L10 material map binding",
                       "a valid immutable normal map was rejected"))
                return false;
        }

        VoodkaEnhancedTriangleInputV2 camera{};
        camera.struct_size = sizeof(camera);
        camera.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
        VoodkaEnhancedLightingTriangleV1 lighting{};
        lighting.struct_size = sizeof(lighting);
        lighting.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
        lighting.material_index = 0;
        lighting.instance_id = 1;
        lighting.primitive_id = 1;
        lighting.geometry_revision = 1;
        const int32_t cameraX[3]{-50, 50, 0};
        const int32_t cameraY[3]{-40, -40, 40};
        constexpr int32_t cameraZ = 128;
        for (size_t vertex = 0; vertex < 3; ++vertex) {
            camera.vertex[vertex] = {
                cameraX[vertex], cameraY[vertex], cameraZ, 0};
            lighting.vertex[vertex].position_world_m[0] =
                static_cast<float>(cameraX[vertex]);
            lighting.vertex[vertex].position_world_m[1] =
                static_cast<float>(cameraY[vertex]);
            lighting.vertex[vertex].position_world_m[2] =
                static_cast<float>(cameraZ);
            lighting.vertex[vertex].normal_world[2] = -1.0f;
            lighting.vertex[vertex].tangent_world_handedness[0] = 1.0f;
            lighting.vertex[vertex].tangent_world_handedness[3] = 1.0f;
            lighting.vertex[vertex].uv0[0] = 0.5f;
            lighting.vertex[vertex].uv0[1] = 0.5f;
        }
        vk_enhanced_submit_lighting_triangle_v1(
            surface.worker.get(), &exactTriangle, &renderMaterial, &camera,
            &lighting);
        const uint32_t lateMapResult =
            vk_enhanced_set_lighting_surface_maps_v1(
                surface.worker.get(), bindMaps ? &maps : nullptr,
                bindMaps ? 1u : 0u);
        if (!check(lateMapResult == 0,
                   "L10 map binding order",
                   "surface maps changed after geometry submission began"))
            return false;
        vk_enhanced_end_frame(&surface.frame, surface.worker.get());

        VoodkaEnhancedRendererStats stats{};
        VoodkaEnhancedRgbaFrameV1 rgba{};
        VoodkaEnhancedLightingSampleTestV1 sample{};
        if (!check(vk_enhanced_get_last_stats(&stats) && stats.fallback == 0 &&
                       stats.primitive_count == 1 && surface.guardsIntact() &&
                       vk_enhanced_test_get_lighting_sample(160, 100, &sample) &&
                       vk_enhanced_test_get_lighting_radiance(
                           160, 100, &radiance) &&
                       vk_enhanced_take_rgba_frame(&rgba) && rgba.pixels &&
                       rgba.format == VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB,
                   "L10 area and normal-map frame",
                   "the feature frame fell back or lost its center sample"))
            return false;
        output.assign(rgba.pixels,
                      rgba.pixels + static_cast<size_t>(rgba.row_stride) *
                                        rgba.height);
        if (writeCapture &&
            !writeLightingChartCapture(rgba, "VOODKA_LTC_CAPTURE_PATH"))
            return false;

        uint16_t textureLinearQ16[3]{};
        uint8_t textureDisplayRgb[3]{};
        vk_enhanced_test_get_palette_entry(kTextureIndex, textureDisplayRgb,
                                           textureLinearQ16);
        const lighting::Rgbd baseColor{
            textureLinearQ16[0] / 65535.0 * material.base_color_linear_rgba[0],
            textureLinearQ16[1] / 65535.0 * material.base_color_linear_rgba[1],
            textureLinearQ16[2] / 65535.0 * material.base_color_linear_rgba[2]};
        const lighting::BrdfMaterial brdfMaterial{
            baseColor, material.metallic_factor, material.roughness_factor,
            material.index_of_refraction};
        lighting::PreparedGgxMaterial prepared{};
        if (!check(lighting::prepareCookTorranceGgx(brdfMaterial, prepared) ==
                       lighting::MathResult::Success,
                   "L10 GGX material oracle",
                   "the test material failed the scalar preparation path"))
            return false;
        lighting::Vec3d shadingNormal{0.0, 0.0, -1.0};
        if (bindMaps) {
            lighting::SurfaceMapBinding mathMaps{};
            mathMaps.normal_map = {
                normalPixels.data(), normalPixels.size(), 2, 2, 6,
                lighting::DataTextureFormat::RGB8,
                lighting::DataTextureWrap::Repeat,
                lighting::DataTextureWrap::Repeat,
                lighting::DataTextureFilter::Bilinear};
            mathMaps.normal_strength = 1.0;
            if (!check(lighting::evaluateMappedSurfaceNormal(
                    &mathMaps, 0.5, 0.5, {0.0, 0.0, -1.0},
                    {1.0, 0.0, 0.0}, 1.0, shadingNormal) ==
                       lighting::MathResult::Success,
                       "L10 normal-map oracle",
                       "the test normal map failed the scalar tangent frame"))
                return false;
        }
        const lighting::RectangleAreaLight mathArea{
            {0.0, 0.0, 100.0}, {1.0, 0.0, 0.0}, {0.0, 1.0, 0.0},
            4.0, 4.0, {600.0, 540.0, 480.0}};
        lighting::Rgbd expected{};
        if (!check(lighting::evaluateRectangleGgxLtc(
                prepared, baseColor,
                {sample.position_world_m[0], sample.position_world_m[1],
                 sample.position_world_m[2]},
                shadingNormal,
                {-sample.position_world_m[0], -sample.position_world_m[1],
                 -sample.position_world_m[2]},
                mathArea, expected) == lighting::MathResult::Success,
                "L10 area-light oracle",
                "the scalar LTC reference rejected its rendered surface"))
            return false;
        const double expectedChannels[3]{expected.r, expected.g, expected.b};
        for (uint32_t channel = 0; channel < 3; ++channel)
            if (!check(std::abs(radiance.radiance_linear_rgb[channel] -
                                expectedChannels[channel]) <=
                               2.0e-5 * std::max(1.0, expectedChannels[channel]),
                           "L10 LTC renderer oracle",
                           "per-pixel rectangle shading differs from the scalar LTC kernel"))
                return false;
        return true;
    };

    std::vector<uint8_t> mappedFirstFrame;
    std::vector<uint8_t> mappedRepeatFrame;
    std::vector<uint8_t> unmapped;
    VoodkaEnhancedLightingRadianceTestV1 mappedRadiance{};
    VoodkaEnhancedLightingRadianceTestV1 mappedRepeatRadiance{};
    VoodkaEnhancedLightingRadianceTestV1 unmappedRadiance{};
    if (!render(1, true, true, mappedFirstFrame, mappedRadiance) ||
        !render(2, true, false, mappedRepeatFrame,
                mappedRepeatRadiance) ||
        !render(3, false, false, unmapped, unmappedRadiance))
        return false;
    if (!check(mappedFirstFrame == mappedRepeatFrame &&
                   mappedRadiance.radiance_linear_rgb[0] ==
                       mappedRepeatRadiance.radiance_linear_rgb[0] &&
                   mappedRadiance.radiance_linear_rgb[1] ==
                       mappedRepeatRadiance.radiance_linear_rgb[1] &&
                   mappedRadiance.radiance_linear_rgb[2] ==
                       mappedRepeatRadiance.radiance_linear_rgb[2],
               "L10 map threading determinism",
               "four-worker map frames or HDR output were nondeterministic") ||
        !check(std::abs(mappedRadiance.radiance_linear_rgb[0] -
                        unmappedRadiance.radiance_linear_rgb[0]) > 1.0e-3,
               "L10 mapped shading response",
               "the tangent-space normal map did not affect rectangle lighting"))
        return false;
    std::printf("[enhanced_renderer] L10 rectangle LTC + normal map: center mapped radiance=(%.6f, %.6f, %.6f); repeated four-worker RGBA and HDR samples match\n",
                mappedRadiance.radiance_linear_rgb[0],
                mappedRadiance.radiance_linear_rgb[1],
                mappedRadiance.radiance_linear_rgb[2]);
    return true;
}

bool testBvhAreaLightShadows() {
    RendererStatsScope statsScope;
    setGrayPalette();
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 4,
        VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedCameraProjectionV1 projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1, 0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    const VoodkaEnhancedRayShadowSettingsV1 raySettings{
        sizeof(VoodkaEnhancedRayShadowSettingsV1),
        VK_ENHANCED_RAY_SHADOW_SETTINGS_VERSION_1,
        1,
        VK_ENHANCED_RAY_SHADOW_MAX_AREA_SAMPLES,
        VK_ENHANCED_RAY_SHADOW_DEFAULT_RAYS_PER_TILE,
        {0, 0, 0}};
    const VoodkaEnhancedRayShadowSettingsV1 disabledRaySettings{
        sizeof(VoodkaEnhancedRayShadowSettingsV1),
        VK_ENHANCED_RAY_SHADOW_SETTINGS_VERSION_1,
        0, 4, 0, {0, 0, 0}};
    const VoodkaEnhancedTemporalLightingSettingsV1 disabledTemporalSettings{
        sizeof(VoodkaEnhancedTemporalLightingSettingsV1),
        VK_ENHANCED_TEMPORAL_LIGHTING_SETTINGS_VERSION_1,
        0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0};
    struct ResetSettings {
        VoodkaEnhancedRayShadowSettingsV1 disabled;
        VoodkaEnhancedTemporalLightingSettingsV1 temporalDisabled;
        ~ResetSettings() {
            vk_enhanced_configure_lighting_ray_shadows_v1(&disabled);
            vk_enhanced_configure_temporal_lighting_v1(
                &temporalDisabled);
            vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
        }
    } reset{disabledRaySettings, disabledTemporalSettings};
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0,
               "L11 output setup", "RGBA8 output mode was rejected") ||
        !check(vk_enhanced_configure_aa_v1(&aaConfig) != 0,
               "L11 AA setup", "AA-none configuration was rejected") ||
        !check(vk_enhanced_configure(&config) != 0,
               "L11 renderer setup", "four-worker linear mode was rejected") ||
        !check(vk_enhanced_set_scene_input_mode_v1(
                   VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0,
               "L11 input setup", "camera mode was rejected") ||
        !check(vk_enhanced_configure_lighting_ray_shadows_v1(
                   &raySettings) != 0,
               "L11 ray settings", "bounded ray settings were rejected"))
        return false;

    constexpr uint8_t kTextureIndex = 42;
    const std::vector<uint8_t> texture(256u * 256u, kTextureIndex);
    VoodkaRenderMaterial renderMaterial{};
    renderMaterial.texture0 = texture.data();
    VoodkaRenderTriangle exactTriangle{};
    exactTriangle.material_index = 0;
    exactTriangle.flags = 1;

    VoodkaEnhancedLightingMaterialV1 material{};
    material.struct_size = sizeof(material);
    material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
    material.shading_model = VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS;
    material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
    material.cull_mode = VK_ENHANCED_LIGHTING_CULL_NONE;
    material.stable_id = 1;
    material.revision = 1;
    material.base_color_linear_rgba[0] = 0.8f;
    material.base_color_linear_rgba[1] = 0.75f;
    material.base_color_linear_rgba[2] = 0.7f;
    material.base_color_linear_rgba[3] = 1.0f;
    material.roughness_factor = 0.55f;
    material.index_of_refraction = 1.5f;

    VoodkaEnhancedLightingLightV1 area{};
    area.struct_size = sizeof(area);
    area.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    area.type = VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE;
    area.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    area.stable_id = 10;
    area.revision = 1;
    area.position_world_m[2] = 100.0f;
    area.color_linear_rgb[0] = 1.0f;
    area.color_linear_rgb[1] = 0.9f;
    area.color_linear_rgb[2] = 0.8f;
    area.radiometric_value = 1.0f;
    area.axis_u_world[0] = 1.0f;
    area.axis_v_world[1] = 1.0f;
    area.area_size_m[0] = 60.0f;
    area.area_size_m[1] = 60.0f;

    VoodkaEnhancedLightingFrameV1 lightingFrame{};
    lightingFrame.struct_size = sizeof(lightingFrame);
    lightingFrame.version = VK_ENHANCED_LIGHTING_FRAME_VERSION_1;
    lightingFrame.coordinate_system =
        VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD;
    lightingFrame.world_unit = VK_ENHANCED_LIGHTING_WORLD_UNIT_METER;
    lightingFrame.radiometry = VK_ENHANCED_LIGHTING_RADIOMETRY_SI;
    lightingFrame.material_count = 1;
    lightingFrame.light_count = 1;
    lightingFrame.scene_revision = 1;
    lightingFrame.lighting_revision = 1;
    lightingFrame.materials = &material;
    lightingFrame.materials_byte_length = sizeof(material);
    lightingFrame.lights = &area;
    lightingFrame.lights_byte_length = sizeof(area);
    lightingFrame.depth.struct_size = sizeof(lightingFrame.depth);
    lightingFrame.depth.version = VK_ENHANCED_LIGHTING_DEPTH_VERSION_1;
    lightingFrame.depth.space =
        VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS;
    lightingFrame.depth.compare =
        VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID;
    lightingFrame.depth.near_m = 0.1f;
    lightingFrame.depth.far_m = 1000.0f;

    VoodkaEnhancedLightingResolveV1 resolve{};
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    resolve.exposure_scale = 1.0f;

    Surface surface(0);
    const auto render = [&](uint64_t frameId, bool shadowed,
                            int32_t blockerOffset,
                            std::vector<uint8_t>& output,
                            VoodkaEnhancedLightingRadianceTestV1& radiance,
                            VoodkaEnhancedRayShadowStatsTestV1& rayStats,
                            bool writeCapture,
                            const VoodkaEnhancedTemporalMotionMapV1*
                                temporalMotionMap = nullptr) {
        for (uint32_t y = 0; y < kHeight; ++y)
            std::fill_n(surface.pixels + static_cast<size_t>(y) * kPitch,
                        kWidth, 0);
        const uint32_t beginResult = vk_enhanced_begin_scene_input_frame_v1(
            &surface.frame, surface.worker.get(), &projection);
        if (!check(beginResult == 2,
                   "L11 camera frame",
                   "camera setup did not select the enhanced path"))
            return false;
        if (temporalMotionMap &&
            !check(vk_enhanced_set_lighting_opaque_mode_v1(
                       surface.worker.get(),
                       VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER) !=
                       0,
                   "L13 visibility-buffer mode",
                   "temporal history requires the visibility-buffer path"))
            return false;
        area.casts_shadow = shadowed ? 1u : 0u;
        lightingFrame.frame_id = frameId;
        if (!check(vk_enhanced_set_lighting_frame_v1(
                       surface.worker.get(), &lightingFrame, &resolve) != 0,
                   "L11 ray-shadow light contract",
                   "a configured rectangle light was rejected"))
            return false;
        if (temporalMotionMap &&
            !check(vk_enhanced_set_temporal_motion_map_v1(
                       surface.worker.get(), temporalMotionMap) != 0,
                   "L13 motion-map binding",
                   "valid motion map was rejected before geometry submission"))
            return false;

        const auto submit = [&](uint64_t primitiveId,
                                const int32_t cameraX[3],
                                const int32_t cameraY[3], int32_t cameraZ) {
            VoodkaEnhancedTriangleInputV2 camera{};
            camera.struct_size = sizeof(camera);
            camera.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
            VoodkaEnhancedLightingTriangleV1 triangle{};
            triangle.struct_size = sizeof(triangle);
            triangle.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
            triangle.material_index = 0;
            triangle.instance_id = 1;
            triangle.primitive_id = primitiveId;
            triangle.geometry_revision = primitiveId == 1
                ? 1u : (blockerOffset == 0 ? 1u : 2u);
            for (size_t vertex = 0; vertex < 3; ++vertex) {
                camera.vertex[vertex] = {
                    cameraX[vertex], cameraY[vertex], cameraZ, 0};
                triangle.vertex[vertex].position_world_m[0] =
                    static_cast<float>(cameraX[vertex]);
                triangle.vertex[vertex].position_world_m[1] =
                    static_cast<float>(cameraY[vertex]);
                triangle.vertex[vertex].position_world_m[2] =
                    static_cast<float>(cameraZ);
                triangle.vertex[vertex].normal_world[2] = -1.0f;
            }
            vk_enhanced_submit_lighting_triangle_v1(
                surface.worker.get(), &exactTriangle, &renderMaterial,
                &camera, &triangle);
        };

        const int32_t receiverX[3]{-50, 50, 0};
        const int32_t receiverY[3]{-40, -40, 40};
        const int32_t blockerX[3]{1 + blockerOffset, 50 + blockerOffset,
                                  1 + blockerOffset};
        const int32_t blockerY[3]{-50, 0, 50};
        submit(2, blockerX, blockerY, 112);
        submit(1, receiverX, receiverY, 128);
        vk_enhanced_end_frame(&surface.frame, surface.worker.get());

        VoodkaEnhancedRendererStats rendererStats{};
        VoodkaEnhancedRgbaFrameV1 rgba{};
        if (!check(vk_enhanced_get_last_stats(&rendererStats) != 0 &&
                       rendererStats.fallback == 0 &&
                       rendererStats.primitive_count == 2 &&
                       surface.guardsIntact() &&
                       vk_enhanced_take_rgba_frame(&rgba) != 0 &&
                       rgba.pixels && rgba.width == kWidth &&
                       rgba.height == kHeight &&
                       rgba.format == VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB &&
                       vk_enhanced_test_get_lighting_radiance(
                           160, 100, &radiance) != 0 &&
                       vk_enhanced_test_get_ray_shadow_stats_v1(
                           &rayStats) != 0,
                   "L11 ray-shadow render",
                   "the frame fell back or lost RGBA/HDR/ray counters"))
            return false;
        output.assign(rgba.pixels,
                      rgba.pixels + static_cast<size_t>(rgba.row_stride) *
                                        rgba.height);
        if (writeCapture && !writeLightingChartCapture(
                rgba, "VOODKA_BVH_SHADOW_CAPTURE_PATH"))
            return false;
        return true;
    };

    std::vector<uint8_t> firstFrame;
    std::vector<uint8_t> repeatedFrame;
    std::vector<uint8_t> unshadowedFrame;
    std::vector<uint8_t> refitFrame;
    std::vector<uint8_t> cappedFrame;
    VoodkaEnhancedLightingRadianceTestV1 firstRadiance{};
    VoodkaEnhancedLightingRadianceTestV1 repeatRadiance{};
    VoodkaEnhancedLightingRadianceTestV1 unshadowedRadiance{};
    VoodkaEnhancedLightingRadianceTestV1 refitRadiance{};
    VoodkaEnhancedRayShadowStatsTestV1 firstStats{};
    VoodkaEnhancedRayShadowStatsTestV1 repeatStats{};
    VoodkaEnhancedRayShadowStatsTestV1 unshadowedStats{};
    VoodkaEnhancedRayShadowStatsTestV1 refitStats{};
    VoodkaEnhancedRayShadowStatsTestV1 cappedStats{};
    if (!render(1, true, 0, firstFrame, firstRadiance, firstStats, true) ||
        !render(2, true, 0, repeatedFrame, repeatRadiance, repeatStats,
                false) ||
        !render(3, false, 0, unshadowedFrame, unshadowedRadiance,
                unshadowedStats, false) ||
        !render(4, true, 3, refitFrame, refitRadiance, refitStats, false))
        return false;
    VoodkaEnhancedRayShadowSettingsV1 cappedRaySettings = raySettings;
    cappedRaySettings.maximum_rays_per_tile = 64;
    if (!check(vk_enhanced_configure_lighting_ray_shadows_v1(
                   &cappedRaySettings) != 0,
               "L11 capped ray settings",
               "the lower per-tile budget was rejected") ||
        !render(5, true, 3, cappedFrame, refitRadiance, cappedStats, false))
        return false;
    const double shadowedCenter =
        firstRadiance.radiance_linear_rgb[0];
    const double unshadowedCenter =
        unshadowedRadiance.radiance_linear_rgb[0];
    if (!check(firstFrame == repeatedFrame &&
                   firstRadiance.radiance_linear_rgb[0] ==
                       repeatRadiance.radiance_linear_rgb[0] &&
                   firstStats.enabled == 1 && firstStats.rays > 0 &&
                   firstStats.samples >= firstStats.rays &&
                   firstStats.triangle_tests > 0 &&
                   firstStats.bvh_bytes > 0 &&
                   firstStats.maximum_rays_in_tile <=
                       raySettings.maximum_rays_per_tile &&
                   repeatStats.bvh_rebuilds == firstStats.bvh_rebuilds &&
                   repeatStats.bvh_reuses == firstStats.bvh_reuses + 1u,
               "L11 deterministic tile-bounded rays",
               "repeated output, per-tile budgets, or static BVH reuse failed") ||
        !check(shadowedCenter < unshadowedCenter * 0.9 &&
                   shadowedCenter > 0.0,
               "L11 area-light penumbra",
               "the blocker did not produce a partial, visible shadow") ||
        !check(refitStats.bvh_rebuilds == repeatStats.bvh_rebuilds &&
                   refitStats.bvh_refits == repeatStats.bvh_refits + 1u,
               "L11 dynamic BVH refit",
               "moving stable-identity caster rebuilt or failed to refit") ||
        !check(cappedStats.maximum_rays_in_tile <= 64 &&
                   cappedStats.budget_exhausted_tiles > 0 &&
                   cappedStats.rays > 0,
               "L11 per-tile ray budget",
               "low-tier cap was exceeded or tile saturation was not counted"))
        return false;

    const VoodkaEnhancedTemporalLightingSettingsV1 temporalSettings{
        sizeof(VoodkaEnhancedTemporalLightingSettingsV1),
        VK_ENHANCED_TEMPORAL_LIGHTING_SETTINGS_VERSION_1,
        1, 8, 0.875f, 0.01f, 0.01f, 0.85f, 64.0f, 0};
    std::vector<VoodkaEnhancedTemporalMotionV1> zeroMotion(
        static_cast<size_t>(VK_RENDER_WIDTH) * VK_RENDER_HEIGHT);
    const VoodkaEnhancedTemporalMotionMapV1 temporalMotionMap{
        sizeof(VoodkaEnhancedTemporalMotionMapV1),
        VK_ENHANCED_TEMPORAL_MOTION_MAP_VERSION_1,
        VK_RENDER_WIDTH, VK_RENDER_HEIGHT,
        VK_RENDER_WIDTH * sizeof(VoodkaEnhancedTemporalMotionV1), 0,
        zeroMotion.data(),
        static_cast<uint64_t>(zeroMotion.size()) *
            sizeof(VoodkaEnhancedTemporalMotionV1),
        1, 1};
    std::vector<VoodkaEnhancedTemporalMotionV1> disocclusionMotion =
        zeroMotion;
    for (VoodkaEnhancedTemporalMotionV1& motion : disocclusionMotion)
        motion.motion_to_previous_pixels[1] = 60.0f;
    VoodkaEnhancedTemporalMotionMapV1 disocclusionMotionMap =
        temporalMotionMap;
    disocclusionMotionMap.pixels = disocclusionMotion.data();
    std::vector<uint8_t> temporalPointFirstFrame;
    std::vector<uint8_t> temporalPointSecondFrame;
    std::vector<uint8_t> temporalPointSerialFrame;
    std::vector<uint8_t> temporalPointChangedSceneFrame;
    std::vector<uint8_t> temporalPointChangedLightFrame;
    VoodkaEnhancedLightingRadianceTestV1 temporalPointFirstRadiance{};
    VoodkaEnhancedLightingRadianceTestV1 temporalPointSecondRadiance{};
    VoodkaEnhancedLightingRadianceTestV1 temporalPointChangedRadiance{};
    VoodkaEnhancedRayShadowStatsTestV1 temporalPointFirstStats{};
    VoodkaEnhancedRayShadowStatsTestV1 temporalPointSecondStats{};
    VoodkaEnhancedRayShadowStatsTestV1 temporalPointChangedStats{};
    uint64_t temporalReuseSamples = 0;
    uint64_t temporalSerialReuseSamples = 0;
    uint64_t temporalDisocclusionRays = 0;
    uint64_t temporalSceneRevisionRays = 0;
    uint64_t temporalLightRevisionRays = 0;
    area.type = VK_ENHANCED_LIGHTING_LIGHT_POINT;
    area.position_world_m[2] = 100.0f;
    area.source_radius_m = 0.01f;
    area.radiometric_value = 10000.0f;
    std::fill(std::begin(area.axis_u_world), std::end(area.axis_u_world), 0.0f);
    std::fill(std::begin(area.axis_v_world), std::end(area.axis_v_world), 0.0f);
    std::fill(std::begin(area.area_size_m), std::end(area.area_size_m), 0.0f);
    area.revision = 2;
    lightingFrame.lighting_revision = 2;
    if (!check(vk_enhanced_configure_temporal_lighting_v1(
                   &temporalSettings) != 0,
               "L13 shadow-reuse settings",
               "temporal shadow reuse settings were rejected") ||
        !render(6, true, 0, temporalPointFirstFrame,
                temporalPointFirstRadiance, temporalPointFirstStats, false,
                &temporalMotionMap))
        return false;
    if (!render(7, true, 0, temporalPointSecondFrame,
                temporalPointSecondRadiance, temporalPointSecondStats, false,
                &temporalMotionMap))
        return false;
    VoodkaEnhancedTemporalLightingStatsV1 temporalPointStats{};
    if (!check(vk_enhanced_get_last_temporal_lighting_stats_v1(
                   &temporalPointStats) != 0,
               "L13 temporal shadow reuse statistics",
               "temporal reuse statistics were unavailable"))
        return false;
    temporalReuseSamples = temporalPointStats.reused;
    if (!check(temporalPointStats.history_valid == 1 &&
                   temporalPointStats.reused > 0 &&
                   temporalPointFirstStats.rays > 0 &&
                   temporalPointSecondStats.rays == 0 &&
                   temporalPointFirstFrame == temporalPointSecondFrame &&
                   temporalPointFirstRadiance.radiance_linear_rgb[0] ==
                       temporalPointSecondRadiance.radiance_linear_rgb[0],
               "L13 static point-shadow visibility reuse",
               "validated temporal history did not preserve the image while eliminating repeated BVH rays"))
        return false;
    VoodkaEnhancedRendererOptions serialConfig = config;
    serialConfig.workers = 1;
    if (!check(vk_enhanced_configure(&serialConfig) != 0,
               "L13 serial worker configuration",
               "the renderer rejected its one-worker parity configuration") ||
        !render(8, true, 0, temporalPointSerialFrame,
                temporalPointSecondRadiance, temporalPointSecondStats, false,
                &temporalMotionMap) ||
        !check(temporalPointSerialFrame == temporalPointSecondFrame &&
                   temporalPointSecondStats.rays == 0 &&
                   vk_enhanced_get_last_temporal_lighting_stats_v1(
                       &temporalPointStats) != 0 &&
                   temporalPointStats.history_valid == 1 &&
                   temporalPointStats.reused > 0,
               "L13 one/four-worker shadow reuse parity",
               "serial and four-worker cached-shadow frames differ or reran rays"))
        return false;
    temporalSerialReuseSamples = temporalPointStats.reused;
    if (!check(vk_enhanced_configure(&config) != 0,
               "L13 parallel worker restore",
               "the renderer rejected its four-worker configuration"))
        return false;
    if (!render(9, true, 0, temporalPointSerialFrame,
                temporalPointChangedRadiance, temporalPointChangedStats,
                false, &disocclusionMotionMap) ||
        !check(vk_enhanced_get_last_temporal_lighting_stats_v1(
                   &temporalPointStats) != 0 &&
                   temporalPointStats.history_valid == 1 &&
                   temporalPointStats.reused < temporalSerialReuseSamples &&
                   temporalPointStats.out_of_bounds +
                           temporalPointStats.identity_rejected +
                           temporalPointStats.depth_rejected +
                           temporalPointStats.normal_rejected >
                       0 &&
                   temporalPointChangedStats.rays > 0,
               "L13 disoccluded shadow history rejection",
               "reprojected surface mismatch reused visibility instead of querying the BVH"))
        return false;
    temporalDisocclusionRays = temporalPointChangedStats.rays;
    ++lightingFrame.scene_revision;
    if (!render(10, true, 3, temporalPointChangedSceneFrame,
                temporalPointChangedRadiance, temporalPointChangedStats,
                false, &temporalMotionMap) ||
        !check(vk_enhanced_get_last_temporal_lighting_stats_v1(
                   &temporalPointStats) != 0 &&
                   temporalPointStats.history_valid == 1 &&
                   temporalPointStats.reused == 0 &&
                   temporalPointChangedStats.rays > 0,
               "L13 caster scene revision invalidation",
               "changed shadow-caster scene revision reused prior visibility"))
        return false;
    temporalSceneRevisionRays = temporalPointChangedStats.rays;
    area.revision = 3;
    lightingFrame.lighting_revision = 3;
    if (!render(11, true, 3, temporalPointChangedLightFrame,
                temporalPointChangedRadiance, temporalPointChangedStats,
                false, &temporalMotionMap) ||
        !check(vk_enhanced_get_last_temporal_lighting_stats_v1(
                   &temporalPointStats) != 0 &&
                   temporalPointStats.history_valid == 1 &&
                   temporalPointStats.reused == 0 &&
                   temporalPointChangedStats.rays > 0,
               "L13 light revision invalidation",
               "changed shadow-light revision reused prior visibility"))
        return false;
    temporalLightRevisionRays = temporalPointChangedStats.rays;
    std::printf("[enhanced_renderer] L11 area shadow: rays=%llu samples=%llu tiles=%u max/tile=%u, center red shadowed=%.6f unshadowed=%.6f, BVH rebuild/refit/reuse=%llu/%llu/%llu\n",
                static_cast<unsigned long long>(firstStats.rays),
                static_cast<unsigned long long>(firstStats.samples),
                firstStats.tile_count, firstStats.maximum_rays_in_tile,
                shadowedCenter, unshadowedCenter,
                static_cast<unsigned long long>(refitStats.bvh_rebuilds),
                static_cast<unsigned long long>(refitStats.bvh_refits),
                static_cast<unsigned long long>(refitStats.bvh_reuses));
    std::printf("[enhanced_renderer] L13b temporal shadow reuse: rays %llu->%llu, reused samples four/one worker %llu/%llu, disocclusion rays=%llu, scene/light revision rays %llu/%llu, RGBA worker parity=identical\n",
                static_cast<unsigned long long>(temporalPointFirstStats.rays),
                static_cast<unsigned long long>(temporalPointSecondStats.rays),
                static_cast<unsigned long long>(temporalReuseSamples),
                static_cast<unsigned long long>(temporalSerialReuseSamples),
                static_cast<unsigned long long>(temporalDisocclusionRays),
                static_cast<unsigned long long>(temporalSceneRevisionRays),
                static_cast<unsigned long long>(temporalLightRevisionRays));
    return true;
}

bool testVisibilityBufferLighting() {
    RendererStatsScope statsScope;
    setGrayPalette();
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 1,
        VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    const VoodkaEnhancedCameraProjectionV1 projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1, 0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    struct StateReset {
        ~StateReset() {
            vk_enhanced_test_capture_lighting_samples(0);
            vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
        }
    } stateReset;
    if (!check(vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0 &&
                   vk_enhanced_configure_aa_v1(&aaConfig) != 0 &&
                   vk_enhanced_configure(&config) != 0 &&
                   vk_enhanced_set_scene_input_mode_v1(
                       VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0 &&
                   vk_enhanced_test_capture_lighting_samples(1) != 0,
               "visibility-buffer configuration",
               "renderer, output, or sample capture configuration failed"))
        return false;

    constexpr uint32_t kLayers = 8;
    constexpr uint8_t kTextureIndex = 30;
    constexpr size_t kExpectedVisibilityBytesPerSample = sizeof(float) +
        sizeof(uint32_t) + 2u * sizeof(uint16_t);
    constexpr double kBarycentricQuantizationMaximum =
        static_cast<double>(std::numeric_limits<uint16_t>::max());
    const std::vector<uint8_t> texture(256u * 256u, kTextureIndex);
    VoodkaEnhancedLightingMaterialV1 material{};
    material.struct_size = sizeof(material);
    material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
    material.shading_model = VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS;
    material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
    material.cull_mode = VK_ENHANCED_LIGHTING_CULL_BACK;
    material.stable_id = 1;
    material.revision = 1;
    material.base_color_linear_rgba[0] = 0.8f;
    material.base_color_linear_rgba[1] = 0.7f;
    material.base_color_linear_rgba[2] = 0.6f;
    material.base_color_linear_rgba[3] = 1.0f;
    material.metallic_factor = 0.2f;
    material.roughness_factor = 0.6f;
    material.index_of_refraction = 1.5f;
    VoodkaEnhancedLightingLightV1 ambient{};
    ambient.struct_size = sizeof(ambient);
    ambient.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    ambient.type = VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE;
    ambient.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    ambient.stable_id = 1;
    ambient.revision = 1;
    ambient.color_linear_rgb[0] = 1.0f;
    ambient.color_linear_rgb[1] = 1.0f;
    ambient.color_linear_rgb[2] = 1.0f;
    ambient.radiometric_value = 0.6f;

    VoodkaEnhancedLightingFrameV1 lightingFrame{};
    lightingFrame.struct_size = sizeof(lightingFrame);
    lightingFrame.version = VK_ENHANCED_LIGHTING_FRAME_VERSION_1;
    lightingFrame.coordinate_system =
        VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD;
    lightingFrame.world_unit = VK_ENHANCED_LIGHTING_WORLD_UNIT_METER;
    lightingFrame.radiometry = VK_ENHANCED_LIGHTING_RADIOMETRY_SI;
    lightingFrame.material_count = 1;
    lightingFrame.light_count = 1;
    lightingFrame.scene_revision = 1;
    lightingFrame.lighting_revision = 1;
    lightingFrame.materials = &material;
    lightingFrame.materials_byte_length = sizeof(material);
    lightingFrame.lights = &ambient;
    lightingFrame.lights_byte_length = sizeof(ambient);
    lightingFrame.depth.struct_size = sizeof(lightingFrame.depth);
    lightingFrame.depth.version = VK_ENHANCED_LIGHTING_DEPTH_VERSION_1;
    lightingFrame.depth.space =
        VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS;
    lightingFrame.depth.compare =
        VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID;
    lightingFrame.depth.near_m = 0.1f;
    lightingFrame.depth.far_m = 1000.0f;
    VoodkaEnhancedLightingResolveV1 resolve{};
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    resolve.exposure_scale = 1.0f;

    Surface surface(0);
    VoodkaRenderMaterial renderMaterial{};
    renderMaterial.texture0 = texture.data();
    VoodkaRenderTriangle exact{};
    exact.material_index = 0;
    exact.flags = 1;
    const auto render = [&](uint32_t mode, uint64_t frameId,
                            std::vector<uint8_t>& output,
                            VoodkaEnhancedRendererStats& rendererStats,
                            VoodkaEnhancedVisibilityBufferStatsTestV1& modeStats) {
        if (vk_enhanced_begin_scene_input_frame_v1(
                &surface.frame, surface.worker.get(), &projection) != 2 ||
            !vk_enhanced_set_lighting_opaque_mode_v1(
                surface.worker.get(), mode))
            return false;
        lightingFrame.frame_id = frameId;
        if (!vk_enhanced_set_lighting_frame_v1(
                surface.worker.get(), &lightingFrame, &resolve))
            return false;
        for (uint32_t layer = 0; layer < kLayers; ++layer) {
            const int32_t depth =
                static_cast<int32_t>((kLayers - layer) * 100u + 100u);
            const std::array<std::array<int32_t, 2>, 3> screen{{
                {{40, 30}}, {{280, 30}}, {{160, 170}},
            }};
            VoodkaEnhancedTriangleInputV2 camera{};
            camera.struct_size = sizeof(camera);
            camera.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
            VoodkaEnhancedLightingTriangleV1 lighting{};
            lighting.struct_size = sizeof(lighting);
            lighting.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
            lighting.material_index = 0;
            lighting.instance_id = layer + 1u;
            lighting.primitive_id = layer + 1u;
            lighting.geometry_revision = 1;
            for (uint32_t vertex = 0; vertex < 3; ++vertex) {
                const int32_t cameraX =
                    (screen[vertex][0] - 160) * depth / 100;
                const int32_t cameraY =
                    (screen[vertex][1] - 100) * depth / 100;
                camera.vertex[vertex].camera_x = cameraX;
                camera.vertex[vertex].camera_y = cameraY;
                camera.vertex[vertex].camera_z = depth;
                lighting.vertex[vertex].position_world_m[0] =
                    static_cast<float>(cameraX) * 0.5f;
                lighting.vertex[vertex].position_world_m[1] =
                    static_cast<float>(cameraY) * 0.5f;
                lighting.vertex[vertex].position_world_m[2] =
                    static_cast<float>(depth);
                lighting.vertex[vertex].normal_world[2] = -1.0f;
            }
            vk_enhanced_submit_lighting_triangle_v1(
                surface.worker.get(), &exact, &renderMaterial, &camera,
                &lighting);
        }
        vk_enhanced_end_frame(&surface.frame, surface.worker.get());
        VoodkaEnhancedRgbaFrameV1 rgba{};
        if (!vk_enhanced_get_last_stats(&rendererStats) ||
            rendererStats.fallback != 0 ||
            !vk_enhanced_test_get_visibility_buffer_stats(&modeStats) ||
            !vk_enhanced_take_rgba_frame(&rgba) || !rgba.pixels ||
            rgba.width != kWidth || rgba.height != kHeight ||
            rgba.format != VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB ||
            !surface.guardsIntact())
            return false;
        output.assign(rgba.pixels, rgba.pixels +
            static_cast<size_t>(rgba.row_stride) * rgba.height);
        if (mode == VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER &&
            !writeLightingChartCapture(rgba))
            return false;
        return true;
    };

    std::vector<uint8_t> forwardOutput;
    std::vector<uint8_t> visibilityOutput;
    VoodkaEnhancedRendererStats forwardStats{};
    VoodkaEnhancedRendererStats visibilityStats{};
    VoodkaEnhancedVisibilityBufferStatsTestV1 forwardModeStats{};
    VoodkaEnhancedVisibilityBufferStatsTestV1 visibilityModeStats{};
    if (!check(render(VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS, 1,
                      forwardOutput, forwardStats, forwardModeStats),
               "visibility-buffer forward reference",
               "the forward-plus overdraw reference frame failed") ||
        !check(render(VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER, 2,
                      visibilityOutput, visibilityStats,
                      visibilityModeStats),
               "visibility-buffer frame",
               "the depth-tested visibility frame failed"))
        return false;
    if (!check(forwardModeStats.requested_mode ==
                       VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS &&
                   forwardModeStats.active_mode ==
                       VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS &&
                   visibilityModeStats.requested_mode ==
                       VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER &&
                   visibilityModeStats.active_mode ==
                       VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER &&
                   visibilityModeStats.fallback_reason ==
                       VK_ENHANCED_VISIBILITY_FALLBACK_NONE_TEST &&
                   visibilityModeStats.visibility_bytes ==
                       static_cast<uint64_t>(kWidth) * kHeight *
                           kExpectedVisibilityBytesPerSample,
               "visibility-buffer selection and footprint",
               "the mode did not activate with its 12-byte/sample layout"))
        return false;
    if (!check(forwardOutput.size() == visibilityOutput.size() &&
                   std::equal(forwardOutput.begin(), forwardOutput.end(),
                              visibilityOutput.begin()),
               "visibility-buffer output parity",
               "constant opaque material resolve changed across raster modes"))
        return false;
    if (!check(visibilityStats.shaded_samples ==
                       visibilityModeStats.visible_fragments &&
                   visibilityModeStats.covered_fragments >
                       visibilityModeStats.visible_fragments &&
                   forwardStats.shaded_samples >
                       visibilityStats.shaded_samples &&
                   forwardStats.indexed_texel_reads >
                       visibilityStats.indexed_texel_reads,
               "visibility-buffer hidden-fragment work",
               "visible-only material work did not reduce hidden samples"))
        return false;

    VoodkaEnhancedLightingSampleTestV1 sample{};
    if (!check(vk_enhanced_test_get_lighting_sample(160, 100, &sample) != 0 &&
                   sample.primitive_id == kLayers,
               "visibility-buffer identity",
               "the nearest surface did not retain its primitive identity"))
        return false;
    const double screenX[3]{40.0, 280.0, 160.0};
    const double screenY[3]{30.0, 30.0, 170.0};
    const double worldX[3]{-120.0, 120.0, 0.0};
    const double worldY[3]{-70.0, -70.0, 70.0};
    const double worldZ[3]{200.0, 200.0, 200.0};
    const double pixelX = 160.5;
    const double pixelY = 100.5;
    const double area = (screenX[1] - screenX[0]) *
                            (screenY[2] - screenY[0]) -
                        (screenY[1] - screenY[0]) *
                            (screenX[2] - screenX[0]);
    const double lambda1 =
        ((pixelX - screenX[0]) * (screenY[2] - screenY[0]) -
         (pixelY - screenY[0]) * (screenX[2] - screenX[0])) / area;
    const double lambda2 =
        ((screenX[1] - screenX[0]) * (pixelY - screenY[0]) -
         (screenY[1] - screenY[0]) * (pixelX - screenX[0])) / area;
    const double lambda[3]{1.0 - lambda1 - lambda2, lambda1, lambda2};
    const double expected[3]{
        lambda[0] * worldX[0] + lambda[1] * worldX[1] +
            lambda[2] * worldX[2],
        lambda[0] * worldY[0] + lambda[1] * worldY[1] +
            lambda[2] * worldY[2],
        lambda[0] * worldZ[0] + lambda[1] * worldZ[1] +
            lambda[2] * worldZ[2]};
    const double quantizationBound[3]{
        (std::abs(worldX[1] - worldX[0]) +
         std::abs(worldX[2] - worldX[0])) /
            kBarycentricQuantizationMaximum,
        (std::abs(worldY[1] - worldY[0]) +
         std::abs(worldY[2] - worldY[0])) /
            kBarycentricQuantizationMaximum,
        (std::abs(worldZ[1] - worldZ[0]) +
         std::abs(worldZ[2] - worldZ[0])) /
            kBarycentricQuantizationMaximum};
    for (uint32_t axis = 0; axis < 3; ++axis) {
        const double floatBound = 2.0 *
            std::numeric_limits<float>::epsilon() *
            std::max(1.0, std::abs(expected[axis]));
        if (!check(std::abs(sample.position_world_m[axis] -
                            static_cast<float>(expected[axis])) <=
                       quantizationBound[axis] + floatBound,
                   "visibility-buffer perspective interpolation",
                   "R16 barycentrics exceeded the full-float error bound"))
            return false;
    }

    const auto renderEqualDepthPair = [&](uint32_t mode,
                                          bool reverseSubmission,
                                          bool addUnsupportedTriangle,
                                          uint64_t frameId,
                                          uint32_t expectedActiveMode,
                                          uint32_t expectedFallbackReason,
                                          VoodkaEnhancedLightingSampleTestV1& center) {
        if (vk_enhanced_begin_scene_input_frame_v1(
                &surface.frame, surface.worker.get(), &projection) != 2 ||
            !vk_enhanced_set_lighting_opaque_mode_v1(
                surface.worker.get(), mode))
            return false;
        lightingFrame.frame_id = frameId;
        if (!vk_enhanced_set_lighting_frame_v1(
                surface.worker.get(), &lightingFrame, &resolve))
            return false;
        const uint64_t primitiveIds[2]{
            reverseSubmission ? 20u : 10u,
            reverseSubmission ? 10u : 20u};
        const std::array<std::array<int32_t, 2>, 3> screen{{
            {{40, 30}}, {{280, 30}}, {{160, 170}},
        }};
        for (uint32_t primitive = 0; primitive < 2; ++primitive) {
            VoodkaEnhancedTriangleInputV2 camera{};
            camera.struct_size = sizeof(camera);
            camera.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
            VoodkaEnhancedLightingTriangleV1 lighting{};
            lighting.struct_size = sizeof(lighting);
            lighting.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
            lighting.material_index = 0;
            lighting.instance_id = primitiveIds[primitive];
            lighting.primitive_id = primitiveIds[primitive];
            lighting.geometry_revision = 1;
            for (uint32_t vertex = 0; vertex < 3; ++vertex) {
                const int32_t depth = 200;
                const int32_t cameraX =
                    (screen[vertex][0] - 160) * depth / 100;
                const int32_t cameraY =
                    (screen[vertex][1] - 100) * depth / 100;
                camera.vertex[vertex].camera_x = cameraX;
                camera.vertex[vertex].camera_y = cameraY;
                camera.vertex[vertex].camera_z = depth;
                lighting.vertex[vertex].position_world_m[0] =
                    static_cast<float>(cameraX) * 0.5f;
                lighting.vertex[vertex].position_world_m[1] =
                    static_cast<float>(cameraY) * 0.5f;
                lighting.vertex[vertex].position_world_m[2] =
                    static_cast<float>(depth);
                lighting.vertex[vertex].normal_world[2] = -1.0f;
            }
            vk_enhanced_submit_lighting_triangle_v1(
                surface.worker.get(), &exact, &renderMaterial, &camera,
                &lighting);
        }
        if (addUnsupportedTriangle) {
            VoodkaEnhancedTriangleInputV2 camera{};
            camera.struct_size = sizeof(camera);
            camera.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
            for (uint32_t vertex = 0; vertex < 3; ++vertex) {
                camera.vertex[vertex].camera_x =
                    (screen[vertex][0] - 160) * 2;
                camera.vertex[vertex].camera_y =
                    (screen[vertex][1] - 100) * 2;
                camera.vertex[vertex].camera_z = 200;
            }
            vk_enhanced_submit_triangle_v3(
                surface.worker.get(), &exact, &renderMaterial, &camera);
        }
        vk_enhanced_end_frame(&surface.frame, surface.worker.get());
        VoodkaEnhancedRendererStats stats{};
        VoodkaEnhancedVisibilityBufferStatsTestV1 visibilityStats{};
        const bool gotStats = vk_enhanced_get_last_stats(&stats) != 0;
        const bool gotVisibilityStats =
            vk_enhanced_test_get_visibility_buffer_stats(&visibilityStats) != 0;
        const bool gotCenter =
            vk_enhanced_test_get_lighting_sample(160, 100, &center) != 0;
        const bool valid = gotStats && stats.fallback == 0 &&
            gotVisibilityStats && visibilityStats.requested_mode == mode &&
            visibilityStats.active_mode == expectedActiveMode &&
            visibilityStats.fallback_reason == expectedFallbackReason &&
            gotCenter;
        if (!valid)
            std::fprintf(stderr,
                "visibility tie diagnostic requested=%u active=%u reason=%u stats=%u fallback=%llu center=%u expected_active=%u expected_reason=%u\n",
                mode, visibilityStats.active_mode,
                visibilityStats.fallback_reason, gotStats,
                static_cast<unsigned long long>(stats.fallback), gotCenter,
                expectedActiveMode, expectedFallbackReason);
        return valid;
    };
    bool stableTieWinner = true;
    uint64_t tieFrameId = 10;
    for (const uint32_t mode : {
             VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS,
             VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER}) {
        for (const bool reverseSubmission : {false, true}) {
            VoodkaEnhancedLightingSampleTestV1 tieSample{};
            stableTieWinner &= renderEqualDepthPair(
                mode, reverseSubmission, false, tieFrameId++, mode,
                VK_ENHANCED_VISIBILITY_FALLBACK_NONE_TEST, tieSample) &&
                tieSample.primitive_id == 10u;
        }
    }
    if (!check(stableTieWinner,
               "visibility-buffer stable depth tie",
               "equal-depth output changed with submit order or raster mode"))
        return false;
    VoodkaEnhancedLightingSampleTestV1 unsupportedSample{};
    if (!check(renderEqualDepthPair(
                       VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER,
                       false, true, tieFrameId++,
                       VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS,
                       VK_ENHANCED_VISIBILITY_FALLBACK_UNSUPPORTED_TEST,
                       unsupportedSample),
               "visibility-buffer unsupported-frame fallback",
               "mixed primitive frame did not stay on the forward-plus path"))
        return false;
    std::printf("[enhanced_renderer] L7 visibility buffer: candidates=%llu visible=%llu saved texture reads=%llu bytes=%llu; R16 interpolation bound passed\n",
        static_cast<unsigned long long>(
            visibilityModeStats.covered_fragments),
        static_cast<unsigned long long>(
            visibilityModeStats.visible_fragments),
        static_cast<unsigned long long>(
            forwardStats.indexed_texel_reads -
            visibilityStats.indexed_texel_reads),
        static_cast<unsigned long long>(visibilityModeStats.visibility_bytes));
    return true;
}

bool testEnvironmentAndAmbientOcclusionResolve() {
    RendererStatsScope statsScope;
    setGrayPalette();
    const VoodkaEnhancedRendererOptions config{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 4,
        VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1), VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    const VoodkaEnhancedCameraProjectionV1 projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1, 0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    const VoodkaEnhancedLightingGtaoSettingsV1 gtaoDisabled{
        sizeof(VoodkaEnhancedLightingGtaoSettingsV1),
        VK_ENHANCED_LIGHTING_GTAO_SETTINGS_VERSION_1,
        0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {0, 0, 0}};
    const VoodkaEnhancedLightingGtaoSettingsV1 gtaoEnabled{
        sizeof(VoodkaEnhancedLightingGtaoSettingsV1),
        VK_ENHANCED_LIGHTING_GTAO_SETTINGS_VERSION_1,
        1, VK_ENHANCED_LIGHTING_GTAO_SAMPLE_COUNT_16,
        3.0f, 2.0f, 0.02f, 0.1f, 8.0f, {0, 0, 0}};
    const VoodkaEnhancedLightingGtaoSettingsV1 gtaoEnabled32{
        sizeof(VoodkaEnhancedLightingGtaoSettingsV1),
        VK_ENHANCED_LIGHTING_GTAO_SETTINGS_VERSION_1,
        1, VK_ENHANCED_LIGHTING_GTAO_SAMPLE_COUNT_32,
        3.0f, 2.0f, 0.02f, 0.1f, 8.0f, {0, 0, 0}};
    const VoodkaEnhancedTemporalLightingSettingsV1 temporalDisabled{
        sizeof(VoodkaEnhancedTemporalLightingSettingsV1),
        VK_ENHANCED_TEMPORAL_LIGHTING_SETTINGS_VERSION_1,
        0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0};
    const VoodkaEnhancedTemporalLightingSettingsV1 temporalEnabled{
        sizeof(VoodkaEnhancedTemporalLightingSettingsV1),
        VK_ENHANCED_TEMPORAL_LIGHTING_SETTINGS_VERSION_1,
        1, 8, 0.875f, 0.01f, 0.01f, 0.85f, 64.0f, 0};
    struct StateReset {
        ~StateReset() {
            const VoodkaEnhancedLightingGtaoSettingsV1 disabled{
                sizeof(VoodkaEnhancedLightingGtaoSettingsV1),
                VK_ENHANCED_LIGHTING_GTAO_SETTINGS_VERSION_1,
                0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {0, 0, 0}};
            vk_enhanced_configure_lighting_gtao_v1(&disabled);
            const VoodkaEnhancedTemporalLightingSettingsV1 temporalOff{
                sizeof(VoodkaEnhancedTemporalLightingSettingsV1),
                VK_ENHANCED_TEMPORAL_LIGHTING_SETTINGS_VERSION_1,
                0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0};
            vk_enhanced_configure_temporal_lighting_v1(&temporalOff);
            vk_enhanced_test_capture_lighting_samples(0);
            vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
        }
    } stateReset;
    const int outputModeReady =
        vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8);
    const int aaReady = vk_enhanced_configure_aa_v1(&aaConfig);
    const int rendererReady = vk_enhanced_configure(&config);
    const int sceneModeReady = vk_enhanced_set_scene_input_mode_v1(
        VK_ENHANCED_SCENE_INPUT_MODE_CAMERA);
    const int captureReady = vk_enhanced_test_capture_lighting_samples(1);
    const uint32_t gtaoReady =
        vk_enhanced_configure_lighting_gtao_v1(&gtaoDisabled);
    const uint32_t temporalReady =
        vk_enhanced_configure_temporal_lighting_v1(&temporalDisabled);
    const uint32_t environmentTablesReady =
        vk_enhanced_preload_lighting_environment_tables_v1();
    if (!(outputModeReady && aaReady && rendererReady && sceneModeReady &&
          captureReady && gtaoReady && temporalReady &&
          environmentTablesReady) &&
        !check(false,
               "L12 environment/AO setup",
               "renderer, capture, or GTAO profile configuration failed")) {
        std::fprintf(stderr,
            "L12/L13 setup values output=%d aa=%d renderer=%d scene=%d capture=%d gtao=%u temporal=%u env=%u\n",
            outputModeReady, aaReady, rendererReady, sceneModeReady,
            captureReady, gtaoReady, temporalReady, environmentTablesReady);
        return false;
    }

    struct FixtureTriangle {
        VoodkaEnhancedTriangleInputV2 camera{};
        VoodkaEnhancedLightingTriangleV1 lighting{};
    };
    const auto makeTriangle = [](const std::array<std::array<int32_t, 2>, 3>&
                                     screen,
                                 int32_t depth, uint64_t primitiveId) {
        FixtureTriangle result{};
        result.camera.struct_size = sizeof(result.camera);
        result.camera.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
        result.lighting.struct_size = sizeof(result.lighting);
        result.lighting.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
        result.lighting.material_index = 0;
        result.lighting.instance_id = primitiveId;
        result.lighting.primitive_id = primitiveId;
        result.lighting.geometry_revision = 1;
        for (uint32_t vertex = 0; vertex < 3; ++vertex) {
            const int32_t cameraX =
                (screen[vertex][0] - 160) * depth / 100;
            const int32_t cameraY =
                (screen[vertex][1] - 100) * depth / 100;
            result.camera.vertex[vertex].camera_x = cameraX;
            result.camera.vertex[vertex].camera_y = cameraY;
            result.camera.vertex[vertex].camera_z = depth;
            result.lighting.vertex[vertex].position_world_m[0] =
                static_cast<float>(cameraX) * 0.5f;
            result.lighting.vertex[vertex].position_world_m[1] =
                static_cast<float>(cameraY) * 0.5f;
            result.lighting.vertex[vertex].position_world_m[2] =
                static_cast<float>(depth);
            result.lighting.vertex[vertex].normal_world[2] = -1.0f;
        }
        return result;
    };
    const std::array<FixtureTriangle, 4> scene{{
        makeTriangle({{{40, 30}, {160, 30}, {160, 170}}}, 9, 1),
        makeTriangle({{{40, 30}, {160, 170}, {40, 170}}}, 9, 2),
        makeTriangle({{{160, 30}, {280, 30}, {280, 170}}}, 10, 3),
        makeTriangle({{{160, 30}, {280, 170}, {160, 170}}}, 10, 4),
    }};

    constexpr uint8_t kTextureIndex = 220;
    const std::vector<uint8_t> indexedTexture(256u * 256u, kTextureIndex);
    VoodkaRenderMaterial renderMaterial{};
    renderMaterial.texture0 = indexedTexture.data();
    VoodkaRenderTriangle exact{};
    exact.material_index = 0;
    exact.flags = 1;

    VoodkaEnhancedLightingMaterialV1 material{};
    material.struct_size = sizeof(material);
    material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
    material.shading_model = VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS;
    material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
    material.cull_mode = VK_ENHANCED_LIGHTING_CULL_BACK;
    material.stable_id = 1;
    material.revision = 1;
    material.base_color_linear_rgba[0] = 0.9f;
    material.base_color_linear_rgba[1] = 0.85f;
    material.base_color_linear_rgba[2] = 0.8f;
    material.base_color_linear_rgba[3] = 1.0f;
    material.metallic_factor = 0.0f;
    material.roughness_factor = 0.55f;
    material.index_of_refraction = 1.5f;

    VoodkaEnhancedLightingLightV1 lights[2]{};
    VoodkaEnhancedLightingLightV1& direct = lights[0];
    direct.struct_size = sizeof(direct);
    direct.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    direct.type = VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL;
    direct.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    direct.stable_id = 1;
    direct.revision = 1;
    direct.direction_world[2] = 1.0f;
    direct.color_linear_rgb[0] = 1.0f;
    direct.color_linear_rgb[1] = 1.0f;
    direct.color_linear_rgb[2] = 1.0f;
    direct.radiometric_value = 1.0f;
    VoodkaEnhancedLightingLightV1& ambient = lights[1];
    ambient.struct_size = sizeof(ambient);
    ambient.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    ambient.type = VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE;
    ambient.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    ambient.stable_id = 2;
    ambient.revision = 1;
    ambient.color_linear_rgb[0] = 1.0f;
    ambient.color_linear_rgb[1] = 1.0f;
    ambient.color_linear_rgb[2] = 1.0f;
    ambient.radiometric_value = 4.0f;

    VoodkaEnhancedLightingFrameV1 lightingFrame{};
    lightingFrame.struct_size = sizeof(lightingFrame);
    lightingFrame.version = VK_ENHANCED_LIGHTING_FRAME_VERSION_1;
    lightingFrame.coordinate_system =
        VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD;
    lightingFrame.world_unit = VK_ENHANCED_LIGHTING_WORLD_UNIT_METER;
    lightingFrame.radiometry = VK_ENHANCED_LIGHTING_RADIOMETRY_SI;
    lightingFrame.material_count = 1;
    lightingFrame.scene_revision = 1;
    lightingFrame.lighting_revision = 1;
    lightingFrame.materials = &material;
    lightingFrame.materials_byte_length = sizeof(material);
    lightingFrame.lights = lights;
    lightingFrame.lights_byte_length = sizeof(lights);
    lightingFrame.depth.struct_size = sizeof(lightingFrame.depth);
    lightingFrame.depth.version = VK_ENHANCED_LIGHTING_DEPTH_VERSION_1;
    lightingFrame.depth.space =
        VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS;
    lightingFrame.depth.compare =
        VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID;
    lightingFrame.depth.near_m = 0.1f;
    lightingFrame.depth.far_m = 1000.0f;
    VoodkaEnhancedLightingResolveV1 resolve{};
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    resolve.exposure_scale = 0.4f;

    const std::array<float, 3> specularSharp{{0.12f, 0.1f, 0.08f}};
    const std::array<float, 3> specularRough{{0.12f, 0.1f, 0.08f}};
    VoodkaEnhancedLightingEnvironmentMipV1 mips[2]{};
    for (uint32_t mip = 0; mip < 2; ++mip) {
        mips[mip].struct_size = sizeof(mips[mip]);
        mips[mip].version =
            VK_ENHANCED_LIGHTING_ENVIRONMENT_MIP_VERSION_1;
        mips[mip].pixels = mip == 0
            ? specularSharp.data() : specularRough.data();
        mips[mip].byte_length = sizeof(specularSharp);
        mips[mip].width = 1;
        mips[mip].height = 1;
        mips[mip].row_stride_bytes = sizeof(specularSharp);
        mips[mip].perceptual_roughness = static_cast<float>(mip);
    }
    VoodkaEnhancedLightingEnvironmentV1 specularEnvironment{};
    specularEnvironment.struct_size = sizeof(specularEnvironment);
    specularEnvironment.version =
        VK_ENHANCED_LIGHTING_ENVIRONMENT_VERSION_1;
    specularEnvironment.flags =
        VK_ENHANCED_LIGHTING_ENVIRONMENT_SPECULAR_GGX;
    specularEnvironment.specular_mip_count = 2;
    specularEnvironment.specular_mips = mips;
    specularEnvironment.specular_mips_byte_length = sizeof(mips);
    VoodkaEnhancedLightingEnvironmentV1 fullEnvironment =
        specularEnvironment;
    fullEnvironment.flags |= VK_ENHANCED_LIGHTING_ENVIRONMENT_DIFFUSE_SH9;
    fullEnvironment.diffuse_radiance_sh9_rgb[0][0] = 3.5449077f;
    fullEnvironment.diffuse_radiance_sh9_rgb[0][1] = 3.5449077f;
    fullEnvironment.diffuse_radiance_sh9_rgb[0][2] = 3.5449077f;

    const uint8_t blackOcclusion = 0;
    VoodkaEnhancedLightingOcclusionMapV1 blackAoMap{};
    blackAoMap.struct_size = sizeof(blackAoMap);
    blackAoMap.version = VK_ENHANCED_LIGHTING_OCCLUSION_MAP_VERSION_1;
    blackAoMap.material_stable_id = material.stable_id;
    blackAoMap.strength = 1.0f;
    blackAoMap.texture.struct_size = sizeof(blackAoMap.texture);
    blackAoMap.texture.version = VK_ENHANCED_DATA_TEXTURE_VERSION_1;
    blackAoMap.texture.pixels = &blackOcclusion;
    blackAoMap.texture.byte_length = sizeof(blackOcclusion);
    blackAoMap.texture.width = 1;
    blackAoMap.texture.height = 1;
    blackAoMap.texture.row_stride_bytes = sizeof(blackOcclusion);
    blackAoMap.texture.format = VK_ENHANCED_DATA_TEXTURE_R8;
    blackAoMap.texture.wrap_u = VK_ENHANCED_DATA_TEXTURE_CLAMP;
    blackAoMap.texture.wrap_v = VK_ENHANCED_DATA_TEXTURE_CLAMP;
    blackAoMap.texture.filter = VK_ENHANCED_DATA_TEXTURE_NEAREST;

    Surface surface(0);
    const auto render = [&](uint64_t frameId, bool includeAmbient,
                            const VoodkaEnhancedLightingEnvironmentV1* environment,
                            bool applyBlackAo, uint32_t gtaoSampleCount,
                            bool capture,
                            lighting::Rgbd& outputRadiance,
                            uint64_t* rasterWallNanoseconds,
                            const VoodkaEnhancedTemporalMotionMapV1*
                                temporalMotionMap = nullptr,
                            double projectionShiftX = 0.0,
                            const char* temporalCaptureEnvironment = nullptr,
                            uint64_t* resolveWallNanoseconds = nullptr,
                            uint32_t expectedVisibilityMode =
                                VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER,
                            uint32_t expectedVisibilityFallback =
                                VK_ENHANCED_VISIBILITY_FALLBACK_NONE_TEST,
                            std::vector<uint8_t>* imageOutput = nullptr,
                            bool negativeFocal = false,
                            bool addUnsupportedTriangle = false) {
        outputRadiance = {};
        if (rasterWallNanoseconds) *rasterWallNanoseconds = 0;
        if (resolveWallNanoseconds) *resolveWallNanoseconds = 0;
        const VoodkaEnhancedLightingGtaoSettingsV1* profile =
            gtaoSampleCount == VK_ENHANCED_LIGHTING_GTAO_SAMPLE_COUNT_16
                ? &gtaoEnabled
                : gtaoSampleCount ==
                          VK_ENHANCED_LIGHTING_GTAO_SAMPLE_COUNT_32
                      ? &gtaoEnabled32 : &gtaoDisabled;
        VoodkaEnhancedCameraProjectionV1 frameProjection = projection;
        frameProjection.center_x += projectionShiftX;
        if (negativeFocal) {
            frameProjection.focal_x = -frameProjection.focal_x;
            frameProjection.focal_y = -frameProjection.focal_y;
        }
        if (!vk_enhanced_configure_lighting_gtao_v1(profile)) {
            std::fprintf(stderr, "[enhanced_renderer] render frame=%llu GTAO configure failed\n",
                         static_cast<unsigned long long>(frameId));
            return false;
        }
        const uint32_t beginResult = vk_enhanced_begin_scene_input_frame_v1(
            &surface.frame, surface.worker.get(), &frameProjection);
        if (beginResult != 2) {
            std::fprintf(stderr, "[enhanced_renderer] render frame=%llu begin result=%u\n",
                         static_cast<unsigned long long>(frameId), beginResult);
            return false;
        }
        if (!vk_enhanced_set_lighting_opaque_mode_v1(
                surface.worker.get(),
                VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER)) {
            std::fprintf(stderr, "[enhanced_renderer] render frame=%llu opaque mode configure failed\n",
                         static_cast<unsigned long long>(frameId));
            return false;
        }
        lightingFrame.frame_id = frameId;
        lightingFrame.light_count = includeAmbient ? 2u : 1u;
        if (!vk_enhanced_set_lighting_frame_v1(
                surface.worker.get(), &lightingFrame, &resolve)) {
            std::fprintf(stderr, "[enhanced_renderer] render frame=%llu lighting frame configure failed\n",
                         static_cast<unsigned long long>(frameId));
            return false;
        }
        if (environment && !vk_enhanced_set_lighting_environment_v1(
                                surface.worker.get(), environment)) {
            std::fprintf(stderr, "[enhanced_renderer] render frame=%llu environment configure failed\n",
                         static_cast<unsigned long long>(frameId));
            return false;
        }
        if (applyBlackAo && !vk_enhanced_set_lighting_occlusion_maps_v1(
                                surface.worker.get(), &blackAoMap, 1)) {
            std::fprintf(stderr, "[enhanced_renderer] render frame=%llu AO configure failed\n",
                         static_cast<unsigned long long>(frameId));
            return false;
        }
        if (temporalMotionMap && !vk_enhanced_set_temporal_motion_map_v1(
                                     surface.worker.get(), temporalMotionMap)) {
            std::fprintf(stderr, "[enhanced_renderer] render frame=%llu motion map configure failed\n",
                         static_cast<unsigned long long>(frameId));
            return false;
        }
        for (const FixtureTriangle& triangle : scene)
            vk_enhanced_submit_lighting_triangle_v1(
                surface.worker.get(), &exact, &renderMaterial,
                &triangle.camera, &triangle.lighting);
        if (addUnsupportedTriangle) {
            const std::array<std::array<int32_t, 2>, 3> screen{{
                {{40, 30}}, {{280, 30}}, {{160, 170}},
            }};
            VoodkaEnhancedTriangleInputV2 unsupported{};
            unsupported.struct_size = sizeof(unsupported);
            unsupported.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
            for (uint32_t vertex = 0; vertex < 3; ++vertex) {
                constexpr int32_t depth = 500;
                unsupported.vertex[vertex].camera_x =
                    (screen[vertex][0] - 160) * depth / 100;
                unsupported.vertex[vertex].camera_y =
                    (screen[vertex][1] - 100) * depth / 100;
                unsupported.vertex[vertex].camera_z = depth;
            }
            vk_enhanced_submit_triangle_v3(
                surface.worker.get(), &exact, &renderMaterial, &unsupported);
        }
        vk_enhanced_end_frame(&surface.frame, surface.worker.get());
        VoodkaEnhancedRendererStats rendererStats{};
        VoodkaEnhancedLightingRadianceTestV1 sample{};
        VoodkaEnhancedRgbaFrameV1 rgba{};
        VoodkaEnhancedVisibilityBufferStatsTestV1 visibilityStats{};
        const bool gotRendererStats =
            vk_enhanced_get_last_stats(&rendererStats) != 0;
        const bool gotVisibilityStats =
            vk_enhanced_test_get_visibility_buffer_stats(&visibilityStats) != 0;
        if (!gotRendererStats || rendererStats.fallback != 0 ||
            !gotVisibilityStats ||
            visibilityStats.active_mode != expectedVisibilityMode ||
            visibilityStats.fallback_reason != expectedVisibilityFallback ||
            !vk_enhanced_test_get_lighting_radiance(163, 100, &sample) ||
            sample.valid == 0 ||
            !vk_enhanced_take_rgba_frame(&rgba) || !rgba.pixels ||
            !surface.guardsIntact()) {
            std::fprintf(stderr,
                         "[enhanced_renderer] frame validation failed id=%llu renderer_stats=%u fallback=%llu visibility_stats=%u active=%u reason=%u expected_active=%u expected_reason=%u sample_valid=%u\n",
                         static_cast<unsigned long long>(frameId),
                         gotRendererStats,
                         static_cast<unsigned long long>(rendererStats.fallback),
                         gotVisibilityStats, visibilityStats.active_mode,
                         visibilityStats.fallback_reason,
                         expectedVisibilityMode,
                         expectedVisibilityFallback, sample.valid);
            return false;
        }
        if (rasterWallNanoseconds) {
            VoodkaEnhancedTimingStatsV1 timing{};
            if (!vk_enhanced_get_last_timing_stats_v1(&timing)) return false;
            *rasterWallNanoseconds = timing.raster_wall_ns;
        }
        if (resolveWallNanoseconds) {
            VoodkaEnhancedTimingStatsV1 timing{};
            if (!vk_enhanced_get_last_timing_stats_v1(&timing)) return false;
            *resolveWallNanoseconds = timing.resolve_wall_ns;
        }
        outputRadiance = {sample.radiance_linear_rgb[0],
                          sample.radiance_linear_rgb[1],
                          sample.radiance_linear_rgb[2]};
        if (imageOutput)
            imageOutput->assign(rgba.pixels,
                                rgba.pixels + rgba.byte_length);
        if (capture && !writeLightingChartCapture(
                           rgba, "VOODKA_LIGHTING_L12_CAPTURE_PATH"))
            return false;
        if (temporalCaptureEnvironment &&
            !writeLightingChartCapture(rgba, temporalCaptureEnvironment))
            return false;
        return true;
    };

    lighting::Rgbd directOnly{};
    lighting::Rgbd directWithBlackAo{};
    lighting::Rgbd specularOnly{};
    lighting::Rgbd diffuseAndSpecular{};
    lighting::Rgbd diffuseAndSpecularWithBlackAo{};
    lighting::Rgbd directAmbient{};
    lighting::Rgbd directAmbientGtao{};
    lighting::Rgbd directGtao{};
    const bool rendered =
        render(1, false, nullptr, false, 0, false, directOnly, nullptr) &&
        render(2, false, nullptr, true, 0, false, directWithBlackAo,
               nullptr) &&
        render(3, false, &specularEnvironment, false, 0, false,
               specularOnly, nullptr) &&
        render(4, false, &fullEnvironment, false, 0, false,
               diffuseAndSpecular, nullptr) &&
        render(5, false, &fullEnvironment, true, 0, false,
               diffuseAndSpecularWithBlackAo, nullptr) &&
        render(6, true, nullptr, false, 0, false, directAmbient, nullptr) &&
        render(7, true, nullptr, false, 16, true, directAmbientGtao, nullptr) &&
        render(8, false, nullptr, false, 16, false, directGtao, nullptr);
    if (!check(rendered, "L12 renderer integration",
               "an environment/AO frame failed validation or rasterization"))
        return false;
    const auto nearRgb = [](lighting::Rgbd a, lighting::Rgbd b,
                            double tolerance) {
        return std::abs(a.r - b.r) <= tolerance &&
               std::abs(a.g - b.g) <= tolerance &&
               std::abs(a.b - b.b) <= tolerance;
    };
    const auto brighterThan = [](lighting::Rgbd a, lighting::Rgbd b) {
        return a.r > b.r && a.g > b.g && a.b > b.b;
    };
    std::vector<uint8_t> fourWorkerGtaoImage;
    lighting::Rgbd fourWorkerGtaoRadiance{};
    const bool fourWorkerGtaoRendered = render(
        35, true, nullptr, false, 16, false, fourWorkerGtaoRadiance,
        nullptr, nullptr, 0.0, nullptr, nullptr,
        VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER,
        VK_ENHANCED_VISIBILITY_FALLBACK_NONE_TEST,
        &fourWorkerGtaoImage);
    VoodkaEnhancedRendererOptions serialConfig = config;
    serialConfig.workers = 1;
    const bool serialConfigReady =
        vk_enhanced_configure(&serialConfig) != 0;
    std::vector<uint8_t> oneWorkerGtaoImage;
    lighting::Rgbd oneWorkerGtaoRadiance{};
    const bool oneWorkerGtaoRendered = serialConfigReady && render(
        36, true, nullptr, false, 16, false, oneWorkerGtaoRadiance,
        nullptr, nullptr, 0.0, nullptr, nullptr,
        VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER,
        VK_ENHANCED_VISIBILITY_FALLBACK_NONE_TEST,
        &oneWorkerGtaoImage);
    const bool fourWorkerConfigRestored =
        vk_enhanced_configure(&config) != 0;
    if (!check(fourWorkerGtaoRendered && serialConfigReady &&
                   oneWorkerGtaoRendered && fourWorkerConfigRestored &&
                   oneWorkerGtaoImage == fourWorkerGtaoImage &&
                   nearRgb(oneWorkerGtaoRadiance,
                           fourWorkerGtaoRadiance, 1.0e-6),
               "L12 GTAO worker-count determinism",
               "serial and four-worker surface reconstruction changed output"))
        return false;
    lighting::Rgbd negativeFocalGtao{};
    if (!check(render(26, true, nullptr, false, 16, false,
                      negativeFocalGtao, nullptr, nullptr, 0.0, nullptr,
                      nullptr, VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER,
                      VK_ENHANCED_VISIBILITY_FALLBACK_NONE_TEST, nullptr,
                      true) &&
                   negativeFocalGtao.r < directAmbient.r &&
                   negativeFocalGtao.g < directAmbient.g &&
                   negativeFocalGtao.b < directAmbient.b &&
                   brighterThan(negativeFocalGtao, directOnly),
               "L12 GTAO negative camera focal",
               "GTAO did not run with signed camera focal values"))
        return false;
    lighting::Rgbd unsupportedGtaoFallback{};
    if (!check(render(27, true, nullptr, false, 16, false,
                      unsupportedGtaoFallback, nullptr, nullptr, 0.0, nullptr,
                      nullptr,
                      VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS,
                      VK_ENHANCED_VISIBILITY_FALLBACK_UNSUPPORTED_TEST,
                      nullptr, false, true) &&
                   nearRgb(unsupportedGtaoFallback, directAmbient, 1.0e-6),
               "L12 GTAO unsupported-frame fallback",
               "an unsupported visibility frame failed to retain forward lighting"))
        return false;
    if (!check(nearRgb(directOnly, directWithBlackAo, 1.0e-6),
               "L12 baked AO direct-light isolation",
               "a zero baked AO factor changed direct illumination") ||
        !check(brighterThan(diffuseAndSpecular, specularOnly) &&
                   nearRgb(diffuseAndSpecularWithBlackAo, specularOnly,
                           1.0e-6),
               "L12 IBL and diffuse-only AO",
               "SH diffuse IBL did not add energy or AO attenuated specular IBL") ||
        !check(brighterThan(directAmbient, directOnly) &&
                   directAmbientGtao.r < directAmbient.r &&
                   directAmbientGtao.g < directAmbient.g &&
                   directAmbientGtao.b < directAmbient.b &&
                   brighterThan(directAmbientGtao, directOnly) &&
                   nearRgb(directGtao, directOnly, 1.0e-6),
               "L12 GTAO indirect-only integration",
               "GTAO failed to reduce indirect ambient or changed direct light"))
        return false;
    std::array<uint64_t, 5> gtaoRasterNanoseconds{};
    for (uint32_t trial = 0; trial < gtaoRasterNanoseconds.size(); ++trial) {
        lighting::Rgbd repeatedRadiance{};
        if (!render(9u + trial, true, nullptr, false, 16, false,
                    repeatedRadiance, &gtaoRasterNanoseconds[trial]) ||
            !nearRgb(repeatedRadiance, directAmbientGtao, 1.0e-6))
            return false;
    }
    std::sort(gtaoRasterNanoseconds.begin(), gtaoRasterNanoseconds.end());
    std::array<uint64_t, 5> gtao32RasterNanoseconds{};
    lighting::Rgbd gtao32Radiance{};
    for (uint32_t trial = 0; trial < gtao32RasterNanoseconds.size(); ++trial) {
        lighting::Rgbd repeatedRadiance{};
        if (!render(20u + trial, true, nullptr, false, 32, false,
                    repeatedRadiance, &gtao32RasterNanoseconds[trial]))
            return false;
        gtao32Radiance = repeatedRadiance;
    }
    std::sort(gtao32RasterNanoseconds.begin(),
              gtao32RasterNanoseconds.end());
    if (!check(gtao32Radiance.r < directAmbient.r &&
                   gtao32Radiance.g < directAmbient.g &&
                   gtao32Radiance.b < directAmbient.b &&
                   brighterThan(gtao32Radiance, directOnly),
               "L12 higher-sample GTAO quality tier",
               "the 32-sample tier did not attenuate only indirect ambient"))
        return false;
    std::printf(
        "[enhanced_renderer] L12 IBL/AO: direct=(%.5f,%.5f,%.5f), "
        "direct+ambient=(%.5f,%.5f,%.5f), GTAO=(%.5f,%.5f,%.5f), "
        "four-worker raster p50/p95 GTAO16=%.3f/%.3f ms "
        "GTAO32=%.3f/%.3f ms\n",
        directOnly.r, directOnly.g, directOnly.b,
        directAmbient.r, directAmbient.g, directAmbient.b,
        directAmbientGtao.r, directAmbientGtao.g, directAmbientGtao.b,
        gtaoRasterNanoseconds[gtaoRasterNanoseconds.size() / 2u] / 1.0e6,
        gtaoRasterNanoseconds.back() / 1.0e6,
        gtao32RasterNanoseconds[gtao32RasterNanoseconds.size() / 2u] / 1.0e6,
        gtao32RasterNanoseconds.back() / 1.0e6);

    std::array<uint64_t, 5> nonTemporalResolveNanoseconds{};
    for (uint32_t trial = 0; trial < nonTemporalResolveNanoseconds.size();
         ++trial) {
        lighting::Rgbd repeated{};
        if (!render(30u + trial, true, nullptr, false, 0, false, repeated,
                    nullptr, nullptr, 0.0, nullptr,
                    &nonTemporalResolveNanoseconds[trial]) ||
            !nearRgb(repeated, directAmbient, 1.0e-6))
            return false;
    }
    std::sort(nonTemporalResolveNanoseconds.begin(),
              nonTemporalResolveNanoseconds.end());

    if (!check(vk_enhanced_configure_temporal_lighting_v1(&temporalEnabled),
               "L13 renderer configuration",
               "valid temporal lighting settings were rejected"))
        return false;
    std::vector<VoodkaEnhancedTemporalMotionV1> zeroMotion(
        static_cast<size_t>(VK_RENDER_WIDTH) * VK_RENDER_HEIGHT);
    std::vector<VoodkaEnhancedTemporalMotionV1> cameraPanMotion(
        zeroMotion.size());
    for (VoodkaEnhancedTemporalMotionV1& motion : cameraPanMotion)
        motion.motion_to_previous_pixels[0] = -10.0f;
    VoodkaEnhancedTemporalMotionMapV1 motionMap{};
    motionMap.struct_size = sizeof(motionMap);
    motionMap.version = VK_ENHANCED_TEMPORAL_MOTION_MAP_VERSION_1;
    motionMap.width = VK_RENDER_WIDTH;
    motionMap.height = VK_RENDER_HEIGHT;
    motionMap.row_stride_bytes = static_cast<uint32_t>(
        VK_RENDER_WIDTH * sizeof(VoodkaEnhancedTemporalMotionV1));
    motionMap.pixels = zeroMotion.data();
    motionMap.byte_length = zeroMotion.size() *
        sizeof(VoodkaEnhancedTemporalMotionV1);
    motionMap.environment_revision = 7;
    motionMap.caller_epoch = 11;
    const auto getTemporalStats = [](VoodkaEnhancedTemporalLightingStatsV1& out) {
        return vk_enhanced_get_last_temporal_lighting_stats_v1(&out) != 0 &&
               out.struct_size == sizeof(out) &&
               out.version == VK_ENHANCED_TEMPORAL_LIGHTING_STATS_VERSION_1;
    };
    lighting::Rgbd temporalFirst{};
    lighting::Rgbd temporalSecond{};
    if (!render(40, true, nullptr, false, 0, false, temporalFirst, nullptr,
                &motionMap))
        return false;
    VoodkaEnhancedTemporalLightingStatsV1 temporalStats{};
    if (!check(getTemporalStats(temporalStats) &&
                   temporalStats.enabled == 1 &&
                   temporalStats.history_valid == 1 &&
                   temporalStats.samples ==
                       static_cast<uint64_t>(VK_RENDER_WIDTH) *
                           VK_RENDER_HEIGHT &&
                   temporalStats.history_bytes ==
                       static_cast<uint64_t>(VK_RENDER_WIDTH) *
                           VK_RENDER_HEIGHT *
                           VK_ENHANCED_TEMPORAL_HISTORY_PAIR_BYTES_PER_PIXEL &&
                   temporalStats.reused == 0,
               "L13 first renderer history frame",
               "history initialization did not produce one current sample per output pixel"))
        return false;
    if (!vk_enhanced_configure_temporal_lighting_v1(&temporalEnabled) ||
        !render(41, true, nullptr, false, 0, false, temporalSecond, nullptr,
                &motionMap, 0.0,
                "VOODKA_LIGHTING_L13_RENDERER_CAPTURE_PATH"))
        return false;
    if (!check(getTemporalStats(temporalStats) &&
                   temporalStats.history_valid == 1 &&
                   temporalStats.reused > 30000 &&
                   nearRgb(temporalFirst, temporalSecond, 1.0e-6),
               "L13 stable renderer reprojection",
               "a static visibility frame failed to reuse stable HDR history"))
        return false;

    std::array<uint64_t, 5> temporalResolveNanoseconds{};
    for (uint32_t trial = 0; trial < temporalResolveNanoseconds.size();
         ++trial) {
        lighting::Rgbd repeated{};
        if (!render(42u + trial, true, nullptr, false, 0, false, repeated,
                    nullptr, &motionMap, 0.0, nullptr,
                    &temporalResolveNanoseconds[trial]) ||
            !nearRgb(repeated, temporalSecond, 1.0e-6) ||
            !getTemporalStats(temporalStats) || temporalStats.reused < 30000)
            return false;
    }
    std::sort(temporalResolveNanoseconds.begin(),
              temporalResolveNanoseconds.end());
    const uint64_t staticReused = temporalStats.reused;
    const uint64_t temporalHistoryBytes = temporalStats.history_bytes;

    VoodkaEnhancedRendererOptions singleWorkerConfig = config;
    singleWorkerConfig.workers = 1;
    lighting::Rgbd singleWorkerRadiance{};
    if (!vk_enhanced_configure(&singleWorkerConfig) ||
        !render(49, true, nullptr, false, 0, false,
                singleWorkerRadiance, nullptr, &motionMap) ||
        !check(nearRgb(singleWorkerRadiance, temporalSecond, 1.0e-6) &&
                   getTemporalStats(temporalStats) &&
                   temporalStats.reused > 30000,
               "L13 single/four-worker history parity",
               "temporal resolve changed with worker count") ||
        !vk_enhanced_configure(&config))
        return false;

    motionMap.pixels = cameraPanMotion.data();
    lighting::Rgbd cameraPanned{};
    if (!render(50, true, nullptr, false, 0, false, cameraPanned, nullptr,
                &motionMap, 10.0) ||
        !check(getTemporalStats(temporalStats) &&
                   temporalStats.reused > 10000 &&
                   temporalStats.samples ==
                       static_cast<uint64_t>(VK_RENDER_WIDTH) *
                           VK_RENDER_HEIGHT,
               "L13 camera motion reprojection",
               "motion vectors did not reproject stable surfaces"))
        return false;
    const uint64_t cameraReused = temporalStats.reused;

    const auto resetKeyPasses = [&](uint64_t frameId) {
        lighting::Rgbd output{};
        VoodkaEnhancedTemporalLightingStatsV1 stats{};
        return render(frameId, true, nullptr, false, 0, false, output,
                      nullptr, &motionMap) &&
               getTemporalStats(stats) && stats.history_valid == 1 &&
               stats.reused == 0 && stats.frame_key_reset > 0;
    };
    motionMap.pixels = zeroMotion.data();
    ++lightingFrame.scene_revision;
    if (!check(resetKeyPasses(51),
               "L13 scene revision reset",
               "scene revision did not reject prior history"))
        return false;
    ++material.revision;
    if (!check(resetKeyPasses(52),
               "L13 material revision reset",
               "material revision did not reject prior history"))
        return false;
    ++direct.revision;
    ++lightingFrame.lighting_revision;
    if (!check(resetKeyPasses(53),
               "L13 light revision reset",
               "light revision did not reject prior history"))
        return false;
    ++motionMap.environment_revision;
    if (!check(resetKeyPasses(54),
               "L13 environment revision reset",
               "environment revision did not reject prior history"))
        return false;
    ++motionMap.caller_epoch;
    if (!check(resetKeyPasses(55),
               "L13 caller epoch reset",
               "caller epoch did not reject prior history"))
        return false;

    setVgaPalette();
    if (!check(resetKeyPasses(56),
               "L13 palette epoch reset",
               "palette epoch did not reject prior history"))
        return false;
    setGrayPalette();
    if (!check(resetKeyPasses(57),
               "L13 restored palette epoch reset",
               "restored palette epoch did not reject prior history"))
        return false;

    VoodkaEnhancedTemporalLightingSettingsV1 changedTemporalSettings =
        temporalEnabled;
    changedTemporalSettings.maximum_history_weight = 0.75f;
    if (!vk_enhanced_configure_temporal_lighting_v1(
            &changedTemporalSettings))
        return false;
    lighting::Rgbd changedSettingsRadiance{};
    if (!render(58, true, nullptr, false, 0, false,
                changedSettingsRadiance, nullptr, &motionMap) ||
        !check(getTemporalStats(temporalStats) &&
                   temporalStats.reused == 0 &&
                   temporalStats.history_valid == 1,
               "L13 settings change invalidates history",
               "changing the temporal profile reused incompatible history"))
        return false;

    if (!vk_enhanced_reset_temporal_lighting_v1()) return false;
    lighting::Rgbd resetRadiance{};
    if (!render(59, true, nullptr, false, 0, false, resetRadiance, nullptr,
                &motionMap) ||
        !check(getTemporalStats(temporalStats) &&
                   temporalStats.history_valid == 1 &&
                   temporalStats.reused == 0,
               "L13 explicit history reset",
               "explicit reset allowed prior history to contribute"))
        return false;

    lighting::Rgbd noMotionMapRadiance{};
    if (!render(60, true, nullptr, false, 0, false,
                noMotionMapRadiance, nullptr) ||
        !check(getTemporalStats(temporalStats) &&
                   temporalStats.history_valid == 0 &&
                   temporalStats.samples == 0,
               "L13 missing motion map reset",
               "a frame without motion data retained temporal history"))
        return false;
    lighting::Rgbd afterMissingMap{};
    if (!render(61, true, nullptr, false, 0, false,
                afterMissingMap, nullptr, &motionMap) ||
        !check(getTemporalStats(temporalStats) &&
                   temporalStats.reused == 0 &&
                   nearRgb(noMotionMapRadiance, afterMissingMap, 1.0e-6),
               "L13 no-history recovery",
               "history contributed after a missing motion-map frame"))
        return false;
    std::printf(
        "[enhanced_renderer] L13 temporal: static reused=%llu/%llu "
        "resolve disabled/enabled p50=%.3f/%.3f ms enabled max=%.3f ms "
        "history=%llu bytes camera-reuse=%llu\n",
        static_cast<unsigned long long>(staticReused),
        static_cast<unsigned long long>(VK_RENDER_WIDTH) * VK_RENDER_HEIGHT,
        nonTemporalResolveNanoseconds[
            nonTemporalResolveNanoseconds.size() / 2u] / 1.0e6,
        temporalResolveNanoseconds[temporalResolveNanoseconds.size() / 2u] /
            1.0e6,
        temporalResolveNanoseconds.back() / 1.0e6,
        static_cast<unsigned long long>(temporalHistoryBytes),
        static_cast<unsigned long long>(cameraReused));

    VoodkaEnhancedRendererOptions qualityConfig = config;
    qualityConfig.scale = 1;
    constexpr float kCoarseLightingFixtureRoughness = 0.76f;
    material.roughness_factor = kCoarseLightingFixtureRoughness;
    VoodkaEnhancedAAConfigV1 qualityAaConfig = aaConfig;
    qualityAaConfig.mode = VK_ENHANCED_AA_COVERAGE4;
    if (!vk_enhanced_configure(&qualityConfig)) {
        std::fprintf(stderr, "[enhanced_renderer] L14 renderer profile configure failed\n");
        return false;
    }
    if (!vk_enhanced_configure_aa_v1(&qualityAaConfig)) {
        std::fprintf(stderr, "[enhanced_renderer] L14 AA profile configure failed\n");
        return false;
    }

    VoodkaEnhancedQualityControllerSettingsV1 qualitySettings{};
    qualitySettings.struct_size = sizeof(qualitySettings);
    qualitySettings.version =
        VK_ENHANCED_QUALITY_CONTROLLER_SETTINGS_VERSION_1;
    qualitySettings.target_frame_time_ns = 10'000'000;
    qualitySettings.window_frames = 2;
    qualitySettings.overload_windows_to_degrade = 1;
    qualitySettings.recovery_windows_to_restore = 1;
    qualitySettings.over_budget_threshold_ppm = 1'100'000;
    qualitySettings.recovery_threshold_ppm = 800'000;
    qualitySettings.enabled_actions =
        VK_ENHANCED_QUALITY_ACTION_HARD_SHADOWS |
        VK_ENHANCED_QUALITY_ACTION_REDUCED_GTAO |
        VK_ENHANCED_QUALITY_ACTION_FORWARD_PLUS |
        VK_ENHANCED_QUALITY_ACTION_LOWER_LIGHTING_RATE |
        VK_ENHANCED_QUALITY_ACTION_LOWER_RASTER_SCALE;
    if (!vk_enhanced_configure_quality_controller_v1(&qualitySettings)) {
        std::fprintf(stderr, "[enhanced_renderer] L14 controller configure failed\n");
        return false;
    }

    const auto renderQualityFrame = [&](uint64_t frameId,
                                        uint64_t frameTimeNs,
                                        uint32_t expectedMode,
                                        uint32_t expectedVisibilityFallback,
                                        VoodkaEnhancedQualityControllerStatsV1& stats,
                                        std::vector<uint8_t>* imageOutput = nullptr) {
        vk_enhanced_test_set_quality_frame_time_ns(frameTimeNs);
        lighting::Rgbd output{};
        if (!render(frameId, true, nullptr, false,
                    0, false,
                    output, nullptr, nullptr, 0.0, nullptr, nullptr,
                    expectedMode, expectedVisibilityFallback, imageOutput)) {
            std::fprintf(stderr,
                         "[enhanced_renderer] L14 render failed frame=%llu expected_mode=%u fallback=%u\n",
                         static_cast<unsigned long long>(frameId),
                         expectedMode, expectedVisibilityFallback);
            return false;
        }
        if (!vk_enhanced_get_quality_controller_stats_v1(&stats)) {
            std::fprintf(stderr,
                         "[enhanced_renderer] L14 quality stats unavailable frame=%llu\n",
                         static_cast<unsigned long long>(frameId));
            return false;
        }
        return true;
    };
    constexpr uint64_t kOverBudgetFrameNs = 12'000'000;
    constexpr uint64_t kRecoveryFrameNs = 7'000'000;
    constexpr uint32_t kExpectedForwardPlus =
        VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS;
    constexpr uint32_t kUnsupportedVisibilityFallback =
        VK_ENHANCED_VISIBILITY_FALLBACK_UNSUPPORTED;
    constexpr uint32_t kQualityFallback =
        VK_ENHANCED_VISIBILITY_FALLBACK_QUALITY;
    VoodkaEnhancedQualityControllerStatsV1 qualityStats{};
    const uint32_t adaptiveActions = qualitySettings.enabled_actions;
    qualitySettings.enabled_actions = 0;
    qualityAaConfig.mode = VK_ENHANCED_AA_NONE;
    if (!vk_enhanced_configure_quality_controller_v1(&qualitySettings) ||
        !vk_enhanced_configure_aa_v1(&qualityAaConfig))
        return false;
    std::vector<uint8_t> fullRateImage;
    if (!renderQualityFrame(
            69, 1'000'000,
            VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER,
            VK_ENHANCED_VISIBILITY_FALLBACK_NONE_TEST,
            qualityStats, &fullRateImage))
        return false;
    VoodkaEnhancedLightingRateStatsV1 fullRateStats{};
    if (!vk_enhanced_get_lighting_rate_stats_v1(&fullRateStats) ||
        !check(fullRateStats.active == 0 &&
                   fullRateStats.lighting_evaluations > 0 &&
                   fullRateStats.reused_samples == 0 &&
                   fullRateImage.size() ==
                       static_cast<size_t>(VK_RENDER_WIDTH) *
                           VK_RENDER_HEIGHT * 4u,
               "L14 full-rate lighting baseline",
               "the scale-1 reference frame did not record full-rate work"))
        return false;
    qualitySettings.enabled_actions = adaptiveActions;
    qualityAaConfig.mode = VK_ENHANCED_AA_COVERAGE4;
    if (!vk_enhanced_configure_quality_controller_v1(&qualitySettings) ||
        !vk_enhanced_configure_aa_v1(&qualityAaConfig))
        return false;
    if (!renderQualityFrame(70, kOverBudgetFrameNs, kExpectedForwardPlus,
                            kUnsupportedVisibilityFallback,
                            qualityStats) ||
        !check(qualityStats.applied_quality_level == 0 &&
                   qualityStats.next_quality_level == 0 &&
                   qualityStats.applied_actions == 0 &&
                   qualityStats.active_raster_scale == 2,
               "L14 frame window boundary",
               "the quality tier changed before the configured two-frame window completed"))
        return false;
    if (!renderQualityFrame(71, kOverBudgetFrameNs, kExpectedForwardPlus,
                            kUnsupportedVisibilityFallback,
                            qualityStats) ||
        !check(qualityStats.applied_quality_level == 0 &&
                   qualityStats.next_quality_level == 1 &&
                   qualityStats.transition_count == 1,
               "L14 deferred quality transition",
               "an overload transition was not deferred to the next frame"))
        return false;

    uint64_t qualityFrameId = 72;
    std::vector<uint8_t> coarseLightingImage;
    for (uint32_t expectedLevel = 1; expectedLevel <= 5; ++expectedLevel) {
        const uint32_t expectedMode = kExpectedForwardPlus;
        const uint32_t expectedFallback = expectedLevel >= 3
            ? kQualityFallback
            : kUnsupportedVisibilityFallback;
        if (!renderQualityFrame(qualityFrameId++, kOverBudgetFrameNs,
                                expectedMode, expectedFallback,
                                qualityStats) ||
            !renderQualityFrame(qualityFrameId++, kOverBudgetFrameNs,
                                expectedMode, expectedFallback,
                                qualityStats,
                                expectedLevel == 5
                                    ? &coarseLightingImage : nullptr) ||
            !check(qualityStats.applied_quality_level == expectedLevel &&
                       qualityStats.next_quality_level ==
                           std::min(expectedLevel + 1u, 5u),
                   "L14 ordered overload actions",
                   "the configured action ladder skipped a tier or failed to defer it"))
            return false;
    }
    VoodkaEnhancedAAStatsV1 qualityAaStats{};
    VoodkaEnhancedLightingRateStatsV1 coarseLightingStats{};
    uint32_t maximumRgbaDelta = 0;
    if (fullRateImage.size() == coarseLightingImage.size())
        for (size_t byte = 0; byte < fullRateImage.size(); ++byte) {
            const uint32_t full = fullRateImage[byte];
            const uint32_t coarse = coarseLightingImage[byte];
            maximumRgbaDelta = std::max(
                maximumRgbaDelta,
                full > coarse ? full - coarse : coarse - full);
        }
    if (!check(vk_enhanced_get_last_aa_stats_v1(&qualityAaStats) != 0 &&
                   vk_enhanced_get_lighting_rate_stats_v1(
                       &coarseLightingStats) != 0 &&
                   qualityStats.applied_quality_level == 5 &&
                   (qualityStats.applied_actions &
                    VK_ENHANCED_QUALITY_ACTION_LOWER_RASTER_SCALE) != 0 &&
                   (qualityStats.applied_actions &
                    VK_ENHANCED_QUALITY_ACTION_LOWER_LIGHTING_RATE) != 0 &&
                   qualityStats.active_raster_scale == 1 &&
                   qualityAaStats.requested_mode ==
                       VK_ENHANCED_AA_COVERAGE4 &&
                   qualityAaStats.active_mode == VK_ENHANCED_AA_NONE &&
                   coarseLightingStats.active == 1 &&
                   coarseLightingStats.reused_samples > 0 &&
                   coarseLightingStats.lighting_evaluations <
                       fullRateStats.lighting_evaluations &&
                   maximumRgbaDelta <= 2u,
               "L14 lowest raster tier",
               "the lowest tier did not reuse coherent rough-dielectric lighting within the image and work gates"))
        return false;

    if (!renderQualityFrame(qualityFrameId++, kRecoveryFrameNs,
                            kExpectedForwardPlus, kQualityFallback,
                            qualityStats) ||
        !check(qualityStats.applied_quality_level == 5 &&
                   qualityStats.next_quality_level == 5,
               "L14 recovery window hysteresis",
               "the controller restored quality before the recovery window completed"))
        return false;
    for (uint32_t expectedLevel = 4; expectedLevel > 0; --expectedLevel) {
        const uint32_t previousMode = expectedLevel + 1u >= 3
            ? kExpectedForwardPlus : kExpectedForwardPlus;
        const uint32_t previousFallback = expectedLevel + 1u >= 3
            ? kQualityFallback : kUnsupportedVisibilityFallback;
        const uint32_t expectedMode = kExpectedForwardPlus;
        const uint32_t expectedFallback = expectedLevel >= 3
            ? kQualityFallback
            : kUnsupportedVisibilityFallback;
        if (!renderQualityFrame(qualityFrameId++, kRecoveryFrameNs,
                                previousMode, previousFallback,
                                qualityStats) ||
            !renderQualityFrame(qualityFrameId++, kRecoveryFrameNs,
                                expectedMode, expectedFallback,
                                qualityStats) ||
            !check(qualityStats.next_quality_level == expectedLevel,
                   "L14 gradual recovery",
                   "the recovery window did not restore one quality tier at a time"))
            return false;
    }
    if (!renderQualityFrame(qualityFrameId++, kRecoveryFrameNs,
                            kExpectedForwardPlus,
                            kUnsupportedVisibilityFallback,
                            qualityStats) ||
        !check(qualityStats.applied_quality_level == 1 &&
                   qualityStats.next_quality_level == 0,
               "L14 high tier recovery",
               "quality did not schedule its highest tier after the recovery window"))
        return false;
    if (!renderQualityFrame(qualityFrameId++, kRecoveryFrameNs,
                            kExpectedForwardPlus,
                            kUnsupportedVisibilityFallback,
                            qualityStats) ||
        !check(qualityStats.applied_quality_level == 0 &&
                   qualityStats.next_quality_level == 0,
               "L14 restored high tier application",
               "the restored high tier was not applied to the next frame"))
        return false;

    const uint64_t overloadTransitionCount = qualityStats.transition_count;
    if (!vk_enhanced_configure(&config) ||
        !vk_enhanced_configure_aa_v1(&aaConfig) ||
        !vk_enhanced_configure_temporal_lighting_v1(&temporalEnabled) ||
        !vk_enhanced_test_set_frame_memory_budget(0)) {
        std::fprintf(stderr, "[enhanced_renderer] L14 memory fixture profile reset failed\n");
        return false;
    }
    qualitySettings.enabled_actions = 0;
    if (!vk_enhanced_configure_quality_controller_v1(&qualitySettings)) {
        std::fprintf(stderr, "[enhanced_renderer] L14 memory fixture controller configure failed\n");
        return false;
    }
    motionMap.pixels = zeroMotion.data();
    vk_enhanced_test_set_quality_frame_time_ns(1'000'000);
    lighting::Rgbd memoryBaselineRadiance{};
    if (!render(100, true, nullptr, false, 0, false,
                memoryBaselineRadiance, nullptr, &motionMap))
        return false;
    VoodkaEnhancedQualityControllerStatsV1 memoryStats{};
    if (!vk_enhanced_get_quality_controller_stats_v1(&memoryStats) ||
        !check(memoryStats.required_storage_bytes >
                   memoryStats.mandatory_storage_bytes &&
                   memoryStats.required_storage_bytes > 1024u * 1024u,
               "L14 optional memory baseline",
               "the temporal-history fixture did not report optional storage above mandatory storage")) {
        std::fprintf(stderr, "[enhanced_renderer] L14 memory baseline stats unavailable or invalid\n");
        return false;
    }
    const uint64_t fullStorageBytes = memoryStats.required_storage_bytes;
    const uint64_t mandatoryStorageBytes =
        memoryStats.mandatory_storage_bytes;
    const uint64_t constrainedBudget =
        memoryStats.required_storage_bytes - 1u;
    if (!vk_enhanced_test_set_frame_memory_budget(constrainedBudget)) {
        std::fprintf(stderr, "[enhanced_renderer] L14 constrained budget rejected\n");
        return false;
    }
    vk_enhanced_test_set_quality_frame_time_ns(1'000'000);
    lighting::Rgbd memoryFallbackRadiance{};
    if (!render(101, true, nullptr, false, 0, false,
                memoryFallbackRadiance, nullptr, &motionMap) ||
        !vk_enhanced_get_quality_controller_stats_v1(&memoryStats) ||
        !check((memoryStats.memory_actions &
                VK_ENHANCED_QUALITY_MEMORY_DISABLE_TEMPORAL) != 0 &&
                   memoryStats.fallback_reason ==
                       VK_ENHANCED_QUALITY_FALLBACK_TEMPORAL_HISTORY &&
                   memoryStats.required_storage_bytes <= constrainedBudget &&
                   memoryStats.mandatory_storage_bytes <= constrainedBudget &&
                   nearRgb(memoryBaselineRadiance, memoryFallbackRadiance,
                           1.0e-6),
               "L14 temporal memory fallback",
               "the frame did not retain its lit geometry while disabling optional temporal storage"))
        return false;
    if (!vk_enhanced_test_set_frame_memory_budget(0) ||
        !vk_enhanced_reset_quality_controller_v1()) {
        std::fprintf(stderr, "[enhanced_renderer] L14 optional fallback cleanup failed\n");
        return false;
    }

    if (!vk_enhanced_configure_quality_controller_v1(&qualitySettings) ||
        !vk_enhanced_test_set_frame_memory_budget(1024u * 1024u)) {
        std::fprintf(stderr, "[enhanced_renderer] L14 mandatory fallback setup failed\n");
        return false;
    }
    Surface rejectedSurface(0);
    if (!check(vk_enhanced_begin_frame(&rejectedSurface.frame,
                                      rejectedSurface.worker.get()) == 0,
               "L14 mandatory memory rejection",
               "the renderer accepted a frame whose mandatory buffers exceed budget"))
        return false;
    VoodkaEnhancedQualityControllerStatsV1 rejectedStats{};
    if (!check(vk_enhanced_get_quality_controller_stats_v1(&rejectedStats) != 0 &&
                   rejectedStats.fallback_reason ==
                       VK_ENHANCED_QUALITY_FALLBACK_MANDATORY_STORAGE &&
                   rejectedStats.memory_budget_bytes == 1024u * 1024u &&
                   rejectedStats.required_storage_bytes >
                       rejectedStats.memory_budget_bytes &&
                   rejectedStats.observed_frame_time_ns == 0,
               "L14 mandatory memory diagnostics",
               "preflight rejection did not publish its storage reason and required bytes"))
        return false;
    if (!vk_enhanced_test_set_frame_memory_budget(0) ||
        !vk_enhanced_reset_quality_controller_v1())
        return false;

    std::printf(
        "[enhanced_renderer] L14 quality: overload/recovery tiers=%llu "
        "memory full=%llu selected=%llu mandatory=%llu bytes fallback=%u\n",
        static_cast<unsigned long long>(overloadTransitionCount),
        static_cast<unsigned long long>(fullStorageBytes),
        static_cast<unsigned long long>(memoryStats.required_storage_bytes),
        static_cast<unsigned long long>(mandatoryStorageBytes),
        memoryStats.fallback_reason);
    return true;
}

bool testLinearHdrDirectionalAaMode(uint32_t mode) {
    RendererStatsScope statsScope;
    setGrayPalette();
    constexpr uint32_t kAdaptiveRefinementBudget = 262144;
    const VoodkaEnhancedRendererOptions options{
        VK_ENHANCED_RENDERER_TILED, 1, 1, VK_ENHANCED_FILTER_NEAREST, 2,
        VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT};
    const VoodkaEnhancedAAConfigV1 aaConfig{
        sizeof(VoodkaEnhancedAAConfigV1),
        VK_ENHANCED_AA_CONFIG_VERSION_1,
        mode,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        mode == VK_ENHANCED_AA_ADAPTIVE
            ? kAdaptiveRefinementBudget : 0u,
        0};
    const VoodkaEnhancedCameraProjectionV1 projection{
        sizeof(VoodkaEnhancedCameraProjectionV1),
        VK_ENHANCED_CAMERA_PROJECTION_VERSION_1,
        VK_RENDER_SCENE_P1, 0,
        100.0, 100.0, 160.0, 100.0,
        1.0, 0.0, 1.0, 1000.0};
    struct OutputReset {
        VoodkaEnhancedAAConfigV1 none{
            sizeof(VoodkaEnhancedAAConfigV1),
            VK_ENHANCED_AA_CONFIG_VERSION_1,
            VK_ENHANCED_AA_NONE,
            VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
                VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
            0, 0};
        ~OutputReset() {
            vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_INDEXED);
            vk_enhanced_configure_aa_v1(&none);
        }
    } outputReset;
    const bool outputConfigured =
        vk_enhanced_set_output_mode(VK_ENHANCED_OUTPUT_RGBA8) != 0;
    const bool rendererConfigured =
        outputConfigured && vk_enhanced_configure(&options) != 0;
    const bool aaConfigured =
        rendererConfigured && vk_enhanced_configure_aa_v1(&aaConfig) != 0;
    const bool cameraConfigured = rendererConfigured &&
        vk_enhanced_set_scene_input_mode_v1(
            VK_ENHANCED_SCENE_INPUT_MODE_CAMERA) != 0;
    if (!check(cameraConfigured,
               "linear HDR AA setup",
               "the lighting AA quality mode was rejected")) {
        std::fprintf(stderr,
                     "[enhanced_renderer] lighting AA setup states: output=%u aa=%u renderer=%u camera=%u\n",
                     outputConfigured, aaConfigured, rendererConfigured,
                     cameraConfigured);
        return false;
    }

    std::vector<uint8_t> texture(256u * 256u, 30);
    VoodkaRenderMaterial renderMaterial{};
    renderMaterial.texture0 = texture.data();
    VoodkaRenderTriangle exactTriangle{};
    exactTriangle.material_index = 0;
    exactTriangle.flags = 1;
    VoodkaEnhancedTriangleInputV2 camera{};
    camera.struct_size = sizeof(camera);
    camera.version = VK_ENHANCED_TRIANGLE_INPUT_VERSION_2;
    VoodkaEnhancedLightingTriangleV1 lighting{};
    lighting.struct_size = sizeof(lighting);
    lighting.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
    lighting.material_index = 0;
    lighting.instance_id = 1;
    lighting.primitive_id = 1;
    lighting.geometry_revision = 1;
    constexpr int32_t kCameraVertices[3][3] = {
        {-100, -100, 128}, {100, -100, 128}, {0, 100, 128}};
    for (size_t vertex = 0; vertex < 3; ++vertex) {
        camera.vertex[vertex] = {
            kCameraVertices[vertex][0], kCameraVertices[vertex][1],
            kCameraVertices[vertex][2], 0};
        for (size_t axis = 0; axis < 3; ++axis)
            lighting.vertex[vertex].position_world_m[axis] =
                static_cast<float>(kCameraVertices[vertex][axis]);
        lighting.vertex[vertex].normal_world[2] = -1.0f;
    }

    VoodkaEnhancedLightingMaterialV1 material{};
    material.struct_size = sizeof(material);
    material.version = VK_ENHANCED_LIGHTING_MATERIAL_VERSION_1;
    material.shading_model =
        VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS;
    material.alpha_mode = VK_ENHANCED_LIGHTING_ALPHA_OPAQUE;
    material.cull_mode = VK_ENHANCED_LIGHTING_CULL_BACK;
    material.stable_id = 1;
    material.revision = 1;
    material.base_color_linear_rgba[0] = 0.8f;
    material.base_color_linear_rgba[1] = 0.7f;
    material.base_color_linear_rgba[2] = 0.6f;
    material.base_color_linear_rgba[3] = 1.0f;
    material.roughness_factor = 0.55f;
    material.index_of_refraction = 1.5f;
    VoodkaEnhancedLightingLightV1 light{};
    light.struct_size = sizeof(light);
    light.version = VK_ENHANCED_LIGHTING_LIGHT_VERSION_1;
    light.type = VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL;
    light.mobility = VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
    light.stable_id = 1;
    light.revision = 1;
    light.direction_world[2] = 1.0f;
    light.color_linear_rgb[0] = 1.0f;
    light.color_linear_rgb[1] = 1.0f;
    light.color_linear_rgb[2] = 1.0f;
    light.radiometric_value = 3.0f;
    VoodkaEnhancedLightingFrameV1 frame{};
    frame.struct_size = sizeof(frame);
    frame.version = VK_ENHANCED_LIGHTING_FRAME_VERSION_1;
    frame.coordinate_system =
        VK_ENHANCED_LIGHTING_COORD_RH_Y_UP_POSITIVE_Z_FORWARD;
    frame.world_unit = VK_ENHANCED_LIGHTING_WORLD_UNIT_METER;
    frame.radiometry = VK_ENHANCED_LIGHTING_RADIOMETRY_SI;
    frame.material_count = 1;
    frame.light_count = 1;
    frame.frame_id = mode + 1u;
    frame.scene_revision = 1;
    frame.lighting_revision = 1;
    frame.materials = &material;
    frame.materials_byte_length = sizeof(material);
    frame.lights = &light;
    frame.lights_byte_length = sizeof(light);
    frame.depth.struct_size = sizeof(frame.depth);
    frame.depth.version = VK_ENHANCED_LIGHTING_DEPTH_VERSION_1;
    frame.depth.space = VK_ENHANCED_LIGHTING_DEPTH_CAMERA_VIEW_METERS;
    frame.depth.compare = VK_ENHANCED_LIGHTING_DEPTH_COMPARE_LESS_STABLE_ID;
    frame.depth.near_m = 0.1f;
    frame.depth.far_m = 1000.0f;
    VoodkaEnhancedLightingResolveV1 resolve{};
    resolve.struct_size = sizeof(resolve);
    resolve.version = VK_ENHANCED_LIGHTING_RESOLVE_VERSION_1;
    resolve.tone_map = VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED;
    resolve.exposure_scale = 1.0f;

    Surface surface(4);
    if (vk_enhanced_begin_scene_input_frame_v1(
            &surface.frame, surface.worker.get(), &projection) != 2 ||
        !check(vk_enhanced_set_lighting_frame_v1(
                   surface.worker.get(), &frame, &resolve) != 0,
               "linear HDR AA lighting frame",
               "the directional lighting frame was rejected"))
        return false;
    vk_enhanced_submit_lighting_triangle_v1(
        surface.worker.get(), &exactTriangle, &renderMaterial, &camera,
        &lighting);
    vk_enhanced_end_frame(&surface.frame, surface.worker.get());

    VoodkaEnhancedRendererStats rendererStats{};
    VoodkaEnhancedAAStatsV1 aaStats{};
    if (!check(vk_enhanced_get_last_stats(&rendererStats) != 0 &&
                   rendererStats.fallback == 0 &&
                   rendererStats.primitive_count == 1 &&
                   surface.guardsIntact() &&
                   vk_enhanced_get_last_aa_stats_v1(&aaStats) != 0 &&
                   aaStats.requested_mode == mode &&
                   aaStats.active_mode == mode && aaStats.fallback == 0,
               "linear HDR AA output",
               "lit geometry fell back or selected a different AA mode"))
        return false;
    if (mode == VK_ENHANCED_AA_COVERAGE4 &&
        !check(aaStats.covered_samples > 0 && aaStats.shaded_samples > 0,
               "coverage4 HDR samples",
               "coverage4 did not shade any directional-light samples"))
        return false;
    if (mode == VK_ENHANCED_AA_ADAPTIVE) {
        VoodkaEnhancedRefinementStatsV1 refinementStats{};
        if (!check(vk_enhanced_get_last_refinement_stats_v1(
                       &refinementStats) != 0 &&
                       refinementStats.selected_pixels > 0 &&
                       refinementStats.granted_work <=
                           refinementStats.work_budget,
                   "adaptive HDR samples",
                   "adaptive refinement skipped the lit triangle or exceeded its budget"))
            return false;
    }
    VoodkaEnhancedRgbaFrameV1 rgba{};
    const size_t centerOffset =
        (static_cast<size_t>(100) * kWidth + 160u) * 4u;
    if (!check(vk_enhanced_take_rgba_frame(&rgba) != 0 && rgba.pixels &&
                   rgba.format == VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB &&
                   rgba.pixels[centerOffset + 3u] == 255 &&
                   (rgba.pixels[centerOffset] != 0 ||
                    rgba.pixels[centerOffset + 1u] != 0 ||
                    rgba.pixels[centerOffset + 2u] != 0),
               "linear HDR AA color resolve",
               "lit AA samples did not resolve to visible sRGB RGBA"))
        return false;
    std::printf("[enhanced_renderer] L5 directional lighting AA mode %u: shaded=%llu fallback=0\n",
                mode,
                static_cast<unsigned long long>(aaStats.shaded_samples));
    return true;
}

bool testLinearHdrDirectionalAa() {
    return testLinearHdrDirectionalAaMode(VK_ENHANCED_AA_COVERAGE4) &&
           testLinearHdrDirectionalAaMode(VK_ENHANCED_AA_ADAPTIVE);
}

// END unchanged scene-depth test bodies
} // namespace

bool runSceneDepthSelfTests() {
    return testFloatingSceneTransformAndCameraInput() &&
           testDepthProjectionNumericLimits() &&
           testDepthReorderedSceneMaterials() &&
           testP2LightingAttributeAdapter() &&
           testP2ProductionLightingProfileRouting() &&
           testP2TorusMeshAttributeAdapter() &&
           testPerspectiveLightingAttributes() &&
           testLinearHdrDirectionalLighting() &&
           testForwardPlusPointAndSpotLighting() &&
           testRectangleAreaLightingAndSurfaceMaps() &&
           testBvhAreaLightShadows() &&
           testVisibilityBufferLighting() &&
           testEnvironmentAndAmbientOcclusionResolve() &&
           testHardShadowMaps();
}

bool runLightingAaSelfTests() {
    return testLinearHdrDirectionalAa();
}

} // namespace voodka::test::enhanced_renderer
