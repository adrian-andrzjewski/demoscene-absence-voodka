#include "enhanced_renderer_test_support.h"
#include "geometry_pipeline.h"
#include "scene_geometry_policy.h"
#include "demo_render_contract.h"
#include "demo_compatibility_abi.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace voodka::test::enhanced_renderer {
namespace {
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
        const double u0 = weight0 * input.vertex[0].uv0_u +
                          weight1 * input.vertex[1].uv0_u +
                          weight2 * input.vertex[2].uv0_u;
        const double v0 = weight0 * input.vertex[0].uv0_v +
                          weight1 * input.vertex[1].uv0_v +
                          weight2 * input.vertex[2].uv0_v;
        const double u1 = weight0 * input.vertex[0].uv1_u +
                          weight1 * input.vertex[1].uv1_u +
                          weight2 * input.vertex[2].uv1_u;
        const double v1 = weight0 * input.vertex[0].uv1_v +
                          weight1 * input.vertex[1].uv1_v +
                          weight2 * input.vertex[2].uv1_v;
        const uint32_t x0 = static_cast<uint32_t>(std::floor(u0)) & 255u;
        const uint32_t y0 = static_cast<uint32_t>(std::floor(v0)) % 152u;
        const uint32_t x1 = static_cast<uint32_t>(std::floor(u1)) & 255u;
        const uint32_t y1 = static_cast<uint32_t>(std::floor(v1)) % 200u;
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

// END unchanged scene-depth test bodies
} // namespace

bool runSceneDepthSelfTests() {
    return testFloatingSceneTransformAndCameraInput() &&
           testDepthProjectionNumericLimits() &&
           testDepthReorderedSceneMaterials();
}

} // namespace voodka::test::enhanced_renderer
