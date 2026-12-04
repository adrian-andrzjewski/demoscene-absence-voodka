// Optional C++ tiled renderer used by VOODKA_REFERENCE when explicitly
// selected. The shipped VOODKA target keeps the exact assembly renderer.
#include "enhanced_renderer.h"
#if defined(VOODKA_REFERENCE_BUILD)
#include "log.h"
#endif
#include "enhanced_palette_quantizer.h"
#include "demo_compatibility_abi.h"
#include "aa_post_filter.h"
#include "geometry_pipeline.h"
#include "enhanced_renderer_simd.h"
#include "software_sprite_compositor.h"
#include "enhanced_tile_binner.h"
#include "enhanced_light_tile_binner.h"
#include "enhanced_shadow_map.h"
#include "enhanced_tile_executor.h"
#include "enhanced_perspective_math.h"
#include "enhanced_contract_validation.h"
#include "enhanced_frame_budget.h"
#include "enhanced_filter_dispatch.h"
#include "enhanced_generated_mip_cache.h"
#include "enhanced_generated_mip_builder.h"
#include "enhanced_scene_frame_contract.h"
#include "../demo/voodka/reference/scene_lighting_profiles.h"
#include "../engine/core/memory/engine_memory_abi.h"
#include "../engine/core/render/area_light_math.h"
#include "../engine/core/render/ambient_occlusion.h"
#include "../engine/core/render/environment_lighting.h"
#include "../engine/core/render/lighting_math.h"
#include "../engine/core/render/screen_roll_lighting_history.h"
#include "../engine/core/render/quality_controller.h"
#include "../engine/core/render/surface_mapping_math.h"
#include "../engine/core/render/temporal_lighting.h"
#include "../engine/core/render/triangle_bvh.h"
#include "render_resource_adapter.h"
#include "scene_geometry_policy.h"
#include "water_renderer.h"
#include "water_scene_profiles.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <mutex>
#include <new>
#include <thread>
#include <utility>
#include <vector>

#if defined(_MSC_VER)
#include <intrin.h>
#pragma comment(linker, "/include:vk_submit_sprite_v1")
#pragma comment(linker, "/include:vk_submit_projected_sprite_polygon_v1")
#pragma comment(linker, "/include:vk_submit_camera_sprite_quad_v1")
#elif defined(__GNUC__) || defined(__clang__)
#include <cpuid.h>
#endif

#include <emmintrin.h>

extern "C" {
uint32_t vk_enhanced_profile_enabled = 0;
}

namespace {

namespace geometry = voodka::engine::render;
namespace sceneGeometry = voodka::demo::reference;
namespace tiles = voodka::enhanced::tiles;
namespace lightTiles = voodka::enhanced::lights;
namespace shadowMaps = voodka::enhanced::shadows;
namespace perspective = voodka::enhanced::perspective;
namespace contract = voodka::enhanced::contract;
namespace budget = voodka::enhanced::budget;
namespace dispatch = voodka::enhanced::dispatch;
namespace mipBuilder = voodka::enhanced::mip_builder;
namespace sceneFrame = voodka::enhanced::scene_frame;
namespace sceneLighting = voodka::demo::reference::lighting_profile;
namespace lightingMath = voodka::render::lighting;
namespace environmentLighting = voodka::render::lighting;
namespace ambientOcclusion = voodka::render::lighting;
namespace rayShadows = voodka::render::shadows;
namespace temporalLighting =
    voodka::engine::render::temporal_lighting;
namespace qualityController =
    voodka::engine::render::quality_controller;
static_assert(sizeof(lightingMath::SurfaceMapBinding) == 112);

using voodka::enhanced::GeneratedMipCache;
using voodka::enhanced::GeneratedMipCacheKey;
using voodka::enhanced::GeneratedMipChain;
using voodka::enhanced::GeneratedMipLevel;

using tiles::TileExecutor;
using dispatch::filterBackendAvailable;
using dispatch::selectFilterKernels;
using dispatch::filterBilinear;
using dispatch::filterTrilinear;
using dispatch::filterScale;
using budget::addStorageBytes;
using budget::sumStorageBytes;
using contract::hasValidImageStorage;
using contract::isValidTextureViewV1;
using contract::isValidSamplerStateV1;
using contract::isValidSamplerStateV2;
using contract::isValidFrameQualityV1;
using contract::defaultSamplerState;
using contract::isValidProjectedSceneProfileV1;
using contract::isValidCameraProjectionV1;

using perspective::PerspectiveUv;
using perspective::MipLodSelection;
using perspective::TextureFootprint;
using perspective::perspectiveUvLane;
using perspective::recoverPerspectiveUv;
using perspective::selectTrilinearMipLevels;
using perspective::analyzeTextureFootprint;
using perspective::selectTrilinearMipLevelsPair;
using perspective::analyzeTextureFootprintPair;
using perspective::selectMipLevelsFromLod;
using perspective::smoothUnitInterval;
using perspective::approximateNextPerspectiveUv;
using perspective::resolvePerspectiveUvExact;
using perspective::kBayer8;
using perspective::kWeightTable;
constexpr uint32_t kEwaWeightTableSize = perspective::kWeightTableSize;
constexpr auto& kEwaWeightTable = perspective::kWeightTable;
constexpr uint32_t kTrilinearLodWeightScale = perspective::kLodWeightScale;
constexpr double kPerspectiveUvErrorTolerance = perspective::kErrorTolerance;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
using perspective::verifyPerspectiveRecoveryMath;
#endif

using geometry::ClipVertex;
using geometry::ScreenVertex;
using geometry::TriangleAttributePlaneGradients;
using geometry::TriangleRasterSetup;
using geometry::areTriangleCoordinatesSafeForEdgeMath;
using geometry::clipOutcode;
using geometry::clipPlaneDistance;
using geometry::clipPolygonAgainstPlane;
using geometry::edgeFunction;
using geometry::initializeTriangleRasterSetup;
using geometry::isTopLeftEdge;
using geometry::preparedEdgeAtFixedPoint;
using geometry::projectClipVertex;
using geometry::ProjectionParameters;

constexpr int kLogicalWidth = VK_RENDER_WIDTH;
constexpr int kLogicalHeight = VK_RENDER_HEIGHT;
constexpr int kTileSize = 16;
constexpr uint32_t kCoarseLightingGroupWidth = 2;
constexpr double kCoarseLightingMaximumRelativeDepthDelta = 1.0 / 256.0;
constexpr double kCoarseLightingMinimumNormalCosine = 0.9961946980917455;
constexpr float kCoarseLightingMinimumRoughness = 0.6f;
static_assert(kTileSize % kCoarseLightingGroupWidth == 0);
constexpr size_t kMinimumParallelGtaoSurfaceSamples = 4096;
constexpr double kProjectionFocal = sceneGeometry::kVoodkaProjectionFocal;
constexpr double kProjectionXCenter = sceneGeometry::kVoodkaProjectionXCenter;
constexpr double kProjectionYCenter = sceneGeometry::kVoodkaProjectionYCenter;
constexpr double kProjectionDepthOffset =
    sceneGeometry::kVoodkaProjectionDepthOffset;
constexpr double kNearDepth = sceneGeometry::kVoodkaNearDepth;
constexpr double kFarDepth = sceneGeometry::kVoodkaFarDepth;
constexpr size_t kInitialCommandCapacity = 16384;
constexpr size_t kMaximumCommandCapacity = 131072;
constexpr size_t kMaximumPreparedPrimitiveCapacity = 262144;
constexpr uint32_t kMaximumClipOutcodeVertices =
    VK_ENHANCED_P2_OUTCODE_CAPACITY;
constexpr uint32_t kMinimumTilesForParallelRaster = 32;
/* P2's 38-primitive camera-light span covers 63,982 pixels. Keep it on the
 * tile executor; primitive count alone should not force this work serial. */
constexpr size_t kMinimumPreparedPrimitivesForParallelRaster = 32;
constexpr int32_t kMaximumSafeTriangleCoordinate =
    geometry::kMaximumSafeTriangleCoordinate;
constexpr size_t kMaximumTileReferences = 8u * 1024u * 1024u;
constexpr uint64_t kMaximumLightTileIntersectionTests = 8u * 1024u * 1024u;
constexpr uint32_t kVisibilityFallbackNone = 0;
constexpr uint32_t kVisibilityFallbackUnsupported = 1;
constexpr uint32_t kVisibilityFallbackStorage = 2;
constexpr uint32_t kVisibilityFallbackQuality = 3;
constexpr int64_t kVisibilityRasterSubpixelScale = 256;
constexpr uint32_t kDefaultShadowMapWidth = 512;
constexpr uint32_t kDefaultShadowMapHeight = 512;
constexpr float kDefaultDirectionalShadowPaddingMeters = 5.0f;
constexpr float kDefaultSpotShadowNearMeters = 0.1f;
constexpr uint32_t kSmallestSupportedTileSize = 8;
constexpr size_t kMaximumTileCount =
    ((static_cast<size_t>(kLogicalWidth) * VK_ENHANCED_MAX_SCALE +
      kSmallestSupportedTileSize - 1) / kSmallestSupportedTileSize) *
    ((static_cast<size_t>(kLogicalHeight) * VK_ENHANCED_MAX_SCALE +
      kSmallestSupportedTileSize - 1) / kSmallestSupportedTileSize);
constexpr size_t kMaximumPendingLegacySprites = 64;
constexpr size_t kMaximumPendingLegacyIndexedSpans =
    VOODKA_INDEXED_SPAN_BATCH_MAX_COUNT_V1;
constexpr uint32_t kP1GlassPaneOpacityQ16 = 26214u;
/* P1's glass transmission is authored as INDEX8 operations. */
constexpr uint32_t kP1BluePanePaletteOffset = 80u;
constexpr uint32_t kP1RedPanePaletteOffset = 160u;
constexpr uint32_t kP1BluePaneEdgePaletteIndex = 132u;
constexpr uint32_t kP1RedPaneEdgePaletteIndex = 212u;
constexpr uint32_t kSpriteCompositeTileSize = 32;
constexpr uint32_t kSpriteCompositeTilesX =
    (kLogicalWidth + kSpriteCompositeTileSize - 1) /
    kSpriteCompositeTileSize;
constexpr uint32_t kSpriteCompositeTilesY =
    (kLogicalHeight + kSpriteCompositeTileSize - 1) /
    kSpriteCompositeTileSize;
constexpr uint32_t kSpriteCompositeTileCount =
    kSpriteCompositeTilesX * kSpriteCompositeTilesY;
constexpr double kRayOriginFloatErrorUlps = 4.0;
constexpr uint32_t kAreaShadowBaseSamples = 4;
constexpr VoodkaEnhancedRayShadowSettingsV1 kDisabledRayShadowSettings{
    sizeof(VoodkaEnhancedRayShadowSettingsV1),
    VK_ENHANCED_RAY_SHADOW_SETTINGS_VERSION_1,
    0,
    kAreaShadowBaseSamples,
    0,
    {0, 0, 0}};
constexpr double kAreaRaySampleCoordinates[16][2] = {
    {0.25, 0.25}, {0.75, 0.75}, {0.25, 0.75}, {0.75, 0.25},
    {0.125, 0.125}, {0.375, 0.125}, {0.625, 0.125}, {0.875, 0.125},
    {0.375, 0.375}, {0.625, 0.375}, {0.125, 0.375}, {0.875, 0.375},
    {0.125, 0.625}, {0.375, 0.625}, {0.625, 0.625}, {0.875, 0.625},
};
constexpr uint64_t kSpriteBatchParallelPixelThreshold = 32768;
constexpr size_t kSpriteBatchParallelCommandThreshold = 8;
constexpr size_t kMaximumRendererFrameMemoryBytes = 96u * 1024u * 1024u;
constexpr uint32_t kP3ScreenRollHistorySlotCount = 32;
constexpr double kToneMapResolveTableMaximumExposedRadiance = 64.0;
constexpr size_t kToneMapResolveTableEntryCount = 1u << 16;
constexpr size_t kToneMapResolveTableMaximumIndex =
    kToneMapResolveTableEntryCount - 1u;
constexpr double kToneMapResolveTableLowRangeMaximumRadiance = 1.0;
constexpr size_t kToneMapResolveTableHighRangeStartIndex =
    kToneMapResolveTableEntryCount / 2u;
constexpr size_t kToneMapResolveTableLowRangeMaximumIndex =
    kToneMapResolveTableHighRangeStartIndex - 1u;
constexpr size_t kToneMapResolveTableHighRangeMaximumIndex =
    kToneMapResolveTableMaximumIndex -
    kToneMapResolveTableHighRangeStartIndex;
constexpr uint64_t kFnv1a64OffsetBasis = 14695981039346656037ull;
constexpr uint64_t kFnv1a64Prime = 1099511628211ull;
constexpr int kPerspectiveBlockSize = 2;
constexpr uint32_t kMaterialTimingSampleMask = 127;
constexpr uint32_t kAdaptiveRefinementGrid = 16;
constexpr uint32_t kAdaptiveRefinementSamples =
    kAdaptiveRefinementGrid * kAdaptiveRefinementGrid;
constexpr double kTrilinearBlockRelativeQThreshold = 1.0 / 256.0;
constexpr double kAnisotropicTwoTapStart = 1.5;
constexpr double kAnisotropicTwoTapEnd = 2.5;
constexpr double kAnisotropicFourTapEnd = 4.5;
constexpr uint32_t kEwaMaximumTaps = VK_ENHANCED_EWA_MAX_TAPS;
constexpr uint32_t kEwaMaximumCandidates = 256;
constexpr uint32_t kProjectedUvAttributeMask = 0x1u;
constexpr uint32_t kProjectedUvTransposeBit = 0x2u;

constexpr uint32_t projectedUvAttribute(uint32_t source) noexcept {
    return source & kProjectedUvAttributeMask;
}

constexpr bool projectedUvTransposed(uint32_t source) noexcept {
    return (source & kProjectedUvTransposeBit) != 0;
}

uint64_t mixRaySampleSeed(uint64_t value) noexcept {
    value ^= value >> 30;
    value *= 0xbf58476d1ce4e5b9ull;
    value ^= value >> 27;
    value *= 0x94d049bb133111ebull;
    return value ^ (value >> 31);
}

uint64_t hashRevisionWord(uint64_t hash, uint64_t value) noexcept {
    for (uint32_t byte = 0; byte < sizeof(value); ++byte) {
        hash ^= static_cast<uint8_t>(value >> (byte * 8u));
        hash *= kFnv1a64Prime;
    }
    return hash;
}

uint64_t hashRevisionFloat(uint64_t hash, float value) noexcept {
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return hashRevisionWord(hash, bits);
}

double raySampleOffset(uint64_t seed) noexcept {
    return std::ldexp(static_cast<double>(mixRaySampleSeed(seed) >> 11), -53);
}

double wrapUnitCoordinate(double value) noexcept {
    if (value >= 1.0) value -= 1.0;
    if (value < 0.0) value += 1.0;
    return value;
}

void sampleRectangleAreaLight(
    const lightingMath::RectangleAreaLight& light, uint32_t sampleIndex,
    uint64_t seed, lightingMath::Vec3d& position) noexcept {
    const double offsetU = raySampleOffset(seed);
    const double offsetV = raySampleOffset(seed ^ 0x9e3779b97f4a7c15ull);
    const double u = wrapUnitCoordinate(
        kAreaRaySampleCoordinates[sampleIndex][0] + offsetU);
    const double v = wrapUnitCoordinate(
        kAreaRaySampleCoordinates[sampleIndex][1] + offsetV);
    const double localU = (u - 0.5) * light.width_m;
    const double localV = (v - 0.5) * light.height_m;
    position = {
        light.center_world_m.x + light.axis_u_world.x * localU +
            light.axis_v_world.x * localV,
        light.center_world_m.y + light.axis_u_world.y * localU +
            light.axis_v_world.y * localV,
        light.center_world_m.z + light.axis_u_world.z * localU +
            light.axis_v_world.z * localV};
}

uint8_t normalizeVga6ToRgb8(uint8_t value) {
    const uint32_t clamped = std::min<uint32_t>(value, 63);
    return static_cast<uint8_t>((clamped * 255u + 31u) / 63u);
}

const std::array<uint16_t, 256>& srgbToLinearQ16() {
    return voodka::render::srgbToLinearQ16V1();
}

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
std::atomic<bool> g_scalarUvOracle{false};
std::atomic<uint64_t> g_perspectivePairBatchCount{0};
std::atomic<uint64_t> g_lightingPairBatchCount{0};
#endif
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
std::atomic<bool> g_scalarLightingPairOracle{false};
#endif

enum class PrimitiveKind : uint32_t {
    Triangle,
    Point,
};

constexpr uint32_t kNoLightingInput = std::numeric_limits<uint32_t>::max();

struct LightingCommandInput {
    VoodkaEnhancedLightingTriangleV1 triangle{};
    double cameraDepthScaleToMeters = 1.0;
};

struct ShadowCasterKey {
    uint64_t instanceId = 0;
    uint64_t primitiveId = 0;
    uint64_t geometryRevision = 0;
    uint64_t materialId = 0;
    uint64_t materialRevision = 0;
    float position[9]{};
    uint32_t materialCullMode = 0;
};
static_assert(sizeof(ShadowCasterKey) == 80);

struct ShadowMapFrameStats {
    uint32_t mapWidth = 0;
    uint32_t mapHeight = 0;
    uint32_t shadowEnabled = 0;
    uint32_t cacheHit = 0;
    uint32_t invalidationReason = 0;
    uint32_t cascadeCount = 0;
    uint32_t pcfRadiusTexels = 0;
    shadowMaps::BuildStats build{};
    uint64_t mapBytes = 0;
    uint64_t buildWallNanoseconds = 0;
    uint64_t pcfTaps = 0;
    uint64_t cascadeBlends = 0;
};

struct alignas(64) RayTileStats {
    uint64_t rays = 0;
    uint64_t samples = 0;
    uint64_t nodeTests = 0;
    uint64_t triangleTests = 0;
    uint64_t budgetDrops = 0;
};
static_assert(sizeof(RayTileStats) == 64);

struct Command {
    PrimitiveKind kind = PrimitiveKind::Triangle;
    VoodkaEnhancedTriangleInput input{};
    uint32_t clipOutcodes[3]{};
    uint32_t instanceOutcode = 0;
    bool hasClipOutcodes = false;
    VoodkaRenderTriangle exactTriangle{};
    VoodkaRenderMaterial material{};
    VoodkaEnhancedTextureViewV1 textureView{};
    VoodkaEnhancedTextureViewV1 secondaryTextureView{};
    VoodkaEnhancedSamplerStateV1 samplerState{};
    VoodkaEnhancedSamplerStateV1 secondarySamplerState{};
    VoodkaEnhancedExactTriangleFallbackV1 exactFallback = nullptr;
    uint32_t materialOperation = VK_ENHANCED_PROJECTED_MATERIAL_INDEXED;
    bool projected = false;
    bool cameraProjected = false;
    VoodkaEnhancedCameraTriangleInputV1 cameraInput{};
    bool cameraDoubleInput = false;
    VoodkaEnhancedCameraTriangleInputV2 cameraInputV2{};
    uint32_t lightingInputIndex = kNoLightingInput;
    uint32_t materialHint = VK_ENHANCED_MATERIAL_HINT_ORDINARY_COLOR;
    int32_t pointCamera[3]{};
    int32_t pointScreen[2]{};
    uint32_t pointColor = 0;
};

struct LightingAttributeVertex {
    double positionOverDepth[3]{};
    double normalOverDepth[3]{};
    double tangentOverDepth[3]{};
    double tangentHandednessOverDepth = 0.0;
    double mappingUOverDepth = 0.0;
    double mappingVOverDepth = 0.0;
};

struct LightingPrimitiveAttributes {
    LightingAttributeVertex vertex[3]{};
    double cameraDepthScaleToMeters = 1.0;
    uint32_t materialIndex = 0;
    uint64_t instanceId = 0;
    uint64_t primitiveId = 0;
    uint64_t geometryRevision = 0;
};

struct PreparedLightingLight {
    lightingMath::UnitVec3d incomingDirection{};
    lightingMath::RectangleAreaLight rectangle{};
    bool cameraCoincidentPoint = false;
};

struct CameraSourceLightingPairPlan {
    uint32_t lightBegin = 0;
    uint32_t lightEnd = 0;
    uint32_t firstCameraPoint = std::numeric_limits<uint32_t>::max();
    bool bruteForce = true;
};

struct LightingTileListStats {
    uint32_t tileSize = 0;
    uint32_t tilesX = 0;
    uint32_t tilesY = 0;
    uint32_t mode = 0;
    uint32_t maximumLightsPerTile = 0;
    uint32_t reserved = 0;
    uint64_t lightReferences = 0;
    uint64_t candidateIntersectionTests = 0;
};

constexpr uint32_t kLightingTileListModeNone = 0;
constexpr uint32_t kLightingTileListModeBinned = 1;
constexpr uint32_t kLightingTileListModeBruteForce = 2;

struct LightingHdrSample {
    float radiance[3]{};
    uint32_t generation = 0;
};
static_assert(sizeof(LightingHdrSample) == 16);

/* One representative sample stores the albedo-independent response and the
 * dielectric diffuse response. Nearby samples keep their own texture color. */
struct CoarseLightingSample {
    uint32_t lightingAttributeIndex = kNoLightingInput;
    uint32_t generation = 0;
    float reciprocalDepth = 0.0f;
    float normal[3]{};
    float baseIndependentRadiance[3]{};
    float diffuseResponse[3]{};
};
static_assert(sizeof(CoarseLightingSample) == 48);

struct CoarseLightingSurface {
    lightingMath::Vec3d position{};
    lightingMath::Vec3d normal{};
    lightingMath::UnitVec3d unitNormal{};
};

struct VisibilitySample {
    uint32_t preparedPrimitiveIndex = std::numeric_limits<uint32_t>::max();
    uint16_t barycentric1 = 0;
    uint16_t barycentric2 = 0;
};
static_assert(sizeof(VisibilitySample) == 8);
constexpr uint32_t kVisibilityBarycentricMaxInteger =
    std::numeric_limits<uint16_t>::max();
constexpr double kVisibilityBarycentricMax =
    static_cast<double>(kVisibilityBarycentricMaxInteger);

struct VisibilityBufferStats {
    uint32_t requestedMode = VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS;
    uint32_t activeMode = VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS;
    uint32_t fallbackReason = 0;
    uint64_t coveredFragments = 0;
    uint64_t visibleFragments = 0;
    uint64_t visibilityBytes = 0;
};

struct TextureSamplingState {
    const uint8_t* pixels = nullptr;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t rowStride = 0;
    int32_t indexOffset = 0;
    uint8_t filter = VK_ENHANCED_FILTER_NEAREST;
    uint8_t wrapU = VK_ENHANCED_WRAP_REPEAT;
    uint8_t wrapV = VK_ENHANCED_WRAP_REPEAT;
    uint8_t flags = 0;
    uint8_t anisotropicTapCap = 4;
};
static_assert(sizeof(TextureSamplingState) == 32);

constexpr uint8_t kTextureSamplingIndexOffset = 0x01;
constexpr uint8_t kTextureSamplingFast256Repeat = 0x02;
constexpr uint8_t kTextureFilterTrilinear = 2;
constexpr uint8_t kTextureFilterAnisotropic = 3;
constexpr uint8_t kTextureFilterEwa = 4;

struct PreparedPrimitive {
    PrimitiveKind kind = PrimitiveKind::Triangle;
    ScreenVertex vertex[3]{};
    TextureSamplingState texture{};
    TextureSamplingState secondaryTexture{};
    const GeneratedMipChain* generatedMips = nullptr;
    const VoodkaEnhancedMipLevelV1* authoredMips = nullptr;
    uint32_t authoredMipCount = 0;
    int minX = 0;
    int minY = 0;
    int maxX = -1;
    int maxY = -1;
    uint32_t exactCommand = 0;
    uint32_t materialHint = VK_ENHANCED_MATERIAL_HINT_ORDINARY_COLOR;
    uint8_t shade = 15;
    uint8_t pointColor = 0;
    double pointInvDepth = 0.0;
    uint32_t materialOperation = VK_ENHANCED_PROJECTED_MATERIAL_INDEXED;
    bool depthTest = true;
    uint32_t triangleSetupIndex = std::numeric_limits<uint32_t>::max();
    uint32_t lightingAttributeIndex = kNoLightingInput;
};

struct TileRenderStats {
    uint64_t coveredSamples = 0;
    uint64_t shadedSamples = 0;
    uint64_t coverageTests = 0;
    uint64_t coveredPixels = 0;
    uint64_t shadedPixels = 0;
    uint64_t refinementRequested = 0;
    uint64_t refinementGranted = 0;
    uint64_t materialShadingSampledNanoseconds = 0;
    uint64_t materialShadingCalls = 0;
    uint64_t materialShadingTimedCalls = 0;
    uint64_t rasterWorkerNanoseconds = 0;
    uint64_t nearestSamples = 0;
    uint64_t bilinearSamples = 0;
    uint64_t indexedTexelReads = 0;
    uint64_t edgeOutsideReferences = 0;
    uint64_t edgeIntersectingReferences = 0;
    uint64_t edgeInsideReferences = 0;
    uint64_t coarseRejectedReferences = 0;
    uint64_t coarseRejectedCoverageSamples = 0;
    uint64_t lightingEvaluations = 0;
    uint64_t lightingRateReusedSamples = 0;
    uint64_t visibilityCandidates = 0;
    uint64_t visibilityVisibleSamples = 0;
    uint64_t ewaSamples = 0;
    uint64_t ewaTexelTaps = 0;
    uint64_t ewaFallbackSamples = 0;
    uint32_t maximumEwaTaps = 0;
};


using RendererClock = std::chrono::steady_clock;

uint64_t elapsedNanoseconds(RendererClock::time_point start,
                            RendererClock::time_point finish) {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(finish - start)
            .count());
}

class OptionalStageTimer {
public:
    OptionalStageTimer(bool enabled, uint64_t& destination)
        : destination_(enabled ? &destination : nullptr),
          start_(enabled ? RendererClock::now() : RendererClock::time_point{}) {}

    OptionalStageTimer(const OptionalStageTimer&) = delete;
    OptionalStageTimer& operator=(const OptionalStageTimer&) = delete;

    ~OptionalStageTimer() { stop(); }

    void stop() {
        if (!destination_) return;
        *destination_ += elapsedNanoseconds(start_, RendererClock::now());
        destination_ = nullptr;
    }

private:
    uint64_t* destination_;
    RendererClock::time_point start_;
};

class EnhancedRenderer {
public:
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    int setTileSizeForBenchmark(uint32_t tileSize) {
        if (activeFrame_ ||
            (tileSize != 0 && tileSize != 8 && tileSize != 16 && tileSize != 32))
            return 0;
        benchmarkTileSize_ = tileSize;
        return 1;
    }

    int setCoarseTileRejectionForBenchmark(int enabled) {
        if (activeFrame_ || (enabled != 0 && enabled != 1)) return 0;
        coarseTileRejectionForBenchmark_ = enabled != 0;
        coarseTileRejectionOverrideSet_ = true;
        return 1;
    }

    int setTileWorkProfileForBenchmark(int enabled) {
        if (activeFrame_ || (enabled != 0 && enabled != 1)) return 0;
        tileWorkProfileForBenchmark_ = enabled != 0;
        return 1;
    }

    int setTileRasterProfileForBenchmark(int enabled) {
        if (activeFrame_ || (enabled != 0 && enabled != 1)) return 0;
        tileRasterProfileEnabled_ = enabled != 0;
        hasLastTileRasterProfile_ = false;
        return 1;
    }
#endif

#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    int setLightingBruteForceForBenchmark(int enabled) {
        if (activeFrame_ || (enabled != 0 && enabled != 1)) return 0;
        benchmarkForceLightingBruteForce_ = enabled != 0;
        return 1;
    }

    uint32_t getLightingTileListStatsForBenchmark(
        VoodkaEnhancedLightingTileListStatsTestV1* stats) const {
        if (!stats || !hasLastLightingTileListStats_) return 0;
        *stats = {};
        stats->struct_size = sizeof(*stats);
        stats->version = VK_ENHANCED_LIGHTING_TILE_LIST_STATS_TEST_VERSION_1;
        stats->tile_size = lastLightingTileListStats_.tileSize;
        stats->tiles_x = lastLightingTileListStats_.tilesX;
        stats->tiles_y = lastLightingTileListStats_.tilesY;
        stats->mode = lastLightingTileListStats_.mode;
        stats->light_references =
            lastLightingTileListStats_.lightReferences;
        stats->candidate_intersection_tests =
            lastLightingTileListStats_.candidateIntersectionTests;
        stats->maximum_lights_per_tile =
            lastLightingTileListStats_.maximumLightsPerTile;
        return 1;
    }

    uint32_t getVisibilityBufferStatsForBenchmark(
        VoodkaEnhancedVisibilityBufferStatsTestV1* stats) const {
        return copyVisibilityBufferStats(stats);
    }

    int setTileBatchForBenchmark(uint32_t batchSize) {
        if (activeFrame_) return 0;
        return executor_.setBatchSizeForBenchmark(batchSize) ? 1 : 0;
    }

    int setWorkerDiagnosticsForBenchmark(int enabled) {
        if (activeFrame_ || (enabled != 0 && enabled != 1)) return 0;
        return executor_.setDiagnosticsEnabledForBenchmark(enabled != 0)
            ? 1 : 0;
    }

    void resetWorkerDiagnosticsForBenchmark() {
        executor_.resetDiagnosticsForBenchmark();
    }

    uint32_t getWorkerDiagnosticsForBenchmark(uint64_t* taskCounts,
                                               uint64_t* cpuTime100ns,
                                               uint64_t* wallTime100ns,
                                               uint64_t* cpuCycles,
                                               uint32_t capacity) const {
        return executor_.getDiagnosticsForBenchmark(taskCounts,
            cpuTime100ns, wallTime100ns, cpuCycles, capacity);
    }
#endif

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    void testFailNextWorkerStartForTesting() {
        executor_.setFailNextStartForTesting();
    }

    void testFailNextAAAllocationForTesting() {
        testFailNextAAAllocation_ = true;
    }

    void testFailNextWaterForTesting() {
        testFailNextWater_ = true;
    }

    int setFrameMemoryBudgetForTesting(uint64_t bytes) {
        if (activeFrame_ || bytes > kMaximumRendererFrameMemoryBytes ||
            (bytes != 0 && bytes < 1024u * 1024u))
            return 0;
        testFrameMemoryBudgetBytes_ = bytes == 0
            ? kMaximumRendererFrameMemoryBytes
            : static_cast<size_t>(bytes);
        return 1;
    }

    int setQualityFrameTimeForTesting(uint64_t frameTimeNs) {
        if (activeFrame_) return 0;
        testQualityFrameTimeNs_ = frameTimeNs;
        return 1;
    }

    int setLightingTileListBudgetsForTesting(uint64_t maximumWork,
                                              uint64_t maximumReferences) {
        if (activeFrame_) return 0;
        testMaximumLightTileIntersectionTests_ =
            maximumWork == 0 && maximumReferences == 0
                ? kMaximumLightTileIntersectionTests : maximumWork;
        testMaximumLightTileReferences_ =
            maximumWork == 0 && maximumReferences == 0
                ? kMaximumTileReferences : maximumReferences;
        return 1;
    }

    uint32_t verifyToneMapResolveTableForTesting(
        uint32_t toneMap, uint32_t* maximumSrgbByteDelta) {
        if (!maximumSrgbByteDelta ||
            (toneMap != VK_ENHANCED_LIGHTING_TONE_MAP_LINEAR_CLAMP &&
             toneMap != VK_ENHANCED_LIGHTING_TONE_MAP_REINHARD &&
             toneMap != VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED))
            return 0;
        ensureToneMapResolveTable(toneMap);
        uint32_t maximumDelta = 0;
        const auto compare = [this, toneMap, &maximumDelta](double exposed) {
            const uint8_t actual = workingComponentToSrgb(
                toneMapResolveTable_[toneMapResolveTableIndex(exposed)]);
            const uint8_t expected = workingComponentToSrgb(
                quantizeToneMappedValue(
                    toneMapExposedValue(exposed, toneMap)));
            const uint32_t delta = actual > expected
                ? actual - expected : expected - actual;
            maximumDelta = std::max(maximumDelta, delta);
        };
        for (size_t index = 0; index < kToneMapResolveTableEntryCount;
             ++index) {
            const double lower = toneMapResolveTableRadianceAtIndex(index);
            compare(lower);
            if (index < kToneMapResolveTableMaximumIndex) {
                const double upper =
                    toneMapResolveTableRadianceAtIndex(index + 1u);
                compare((lower + upper) * 0.5);
            }
        }
        *maximumSrgbByteDelta = maximumDelta;
        return 1;
    }

    int captureLightingSamplesForTesting(int enabled) {
        if (activeFrame_ || (enabled != 0 && enabled != 1)) return 0;
        testCaptureLightingSamples_ = enabled != 0;
        if (!testCaptureLightingSamples_)
            std::vector<VoodkaEnhancedLightingSampleTestV1>().swap(
                testLightingSamples_);
        return 1;
    }

    uint32_t getLightingSampleForTesting(
        uint32_t x, uint32_t y,
        VoodkaEnhancedLightingSampleTestV1* sample) const {
        if (!sample || x >= width_ || y >= height_ ||
            !testCaptureLightingSamples_)
            return 0;
        const size_t pixel = static_cast<size_t>(y) * pitch_ + x;
        if (pixel >= testLightingSamples_.size()) return 0;
        *sample = testLightingSamples_[pixel];
        return sample->valid;
    }

    uint32_t getLightingRadianceForTesting(
        uint32_t x, uint32_t y,
        VoodkaEnhancedLightingRadianceTestV1* radiance) const {
        if (!radiance || x >= width_ || y >= height_ ||
            lightingHdrSamples_.empty())
            return 0;
        const size_t pixel = static_cast<size_t>(y) * pitch_ + x;
        if (pixel >= lightingHdrSamples_.size()) return 0;
        const LightingHdrSample& sample = lightingHdrSamples_[pixel];
        if (sample.generation != lightingSampleGeneration_) return 0;
        radiance->valid = 1;
        radiance->reserved = 0;
        std::copy_n(sample.radiance, 3, radiance->radiance_linear_rgb);
        return 1;
    }

    uint32_t getLightingTileListStatsForTesting(
        VoodkaEnhancedLightingTileListStatsTestV1* stats) const {
        if (!stats || !hasLastLightingTileListStats_) return 0;
        *stats = {};
        stats->struct_size = sizeof(*stats);
        stats->version =
            VK_ENHANCED_LIGHTING_TILE_LIST_STATS_TEST_VERSION_1;
        stats->tile_size = lastLightingTileListStats_.tileSize;
        stats->tiles_x = lastLightingTileListStats_.tilesX;
        stats->tiles_y = lastLightingTileListStats_.tilesY;
        stats->mode = lastLightingTileListStats_.mode;
        stats->light_references =
            lastLightingTileListStats_.lightReferences;
        stats->candidate_intersection_tests =
            lastLightingTileListStats_.candidateIntersectionTests;
        stats->maximum_lights_per_tile =
            lastLightingTileListStats_.maximumLightsPerTile;
        return 1;
    }

    uint32_t getVisibilityBufferStatsForTesting(
        VoodkaEnhancedVisibilityBufferStatsTestV1* stats) const {
        return copyVisibilityBufferStats(stats);
    }

    uint32_t getLightingTileListForPixelForTesting(
        uint32_t x, uint32_t y, uint32_t* lightIndices,
        uint32_t lightIndexCapacity, uint32_t* lightCount) const {
        if (!lightCount || !hasLastLightingTileListStats_ ||
            x >= kLogicalWidth || y >= kLogicalHeight ||
            lastLightingTileListStats_.tileSize == 0)
            return 0;
        const uint32_t internalX = x * rasterScale_;
        const uint32_t internalY = y * rasterScale_;
        const uint32_t tileX =
            internalX / lastLightingTileListStats_.tileSize;
        const uint32_t tileY =
            internalY / lastLightingTileListStats_.tileSize;
        if (tileX >= lastLightingTileListStats_.tilesX ||
            tileY >= lastLightingTileListStats_.tilesY)
            return 0;
        const uint32_t tile = tileY * lastLightingTileListStats_.tilesX + tileX;
        uint32_t begin = 0;
        uint32_t end = 0;
        if (lastLightingTileListStats_.mode ==
            kLightingTileListModeBruteForce) {
            end = static_cast<uint32_t>(lightingLights_.size());
        } else if (lastLightingTileListStats_.mode ==
                   kLightingTileListModeBinned) {
            if (tile + 1u >= lightingTileOffsets_.size()) return 0;
            begin = lightingTileOffsets_[tile];
            end = lightingTileOffsets_[tile + 1u];
        } else {
            return 0;
        }
        const uint32_t required = end - begin;
        *lightCount = required;
        if (required > lightIndexCapacity ||
            (required != 0 && !lightIndices))
            return 0;
        if (lastLightingTileListStats_.mode ==
            kLightingTileListModeBruteForce) {
            for (uint32_t light = 0; light < required; ++light)
                lightIndices[light] = light;
        } else {
            std::copy_n(lightingTileReferences_.data() + begin, required,
                        lightIndices);
        }
        return 1;
    }
#endif

    int configure(const VoodkaEnhancedRendererOptions& options) {
        if (activeFrame_ || pendingSpriteCount_ != 0 ||
            pendingIndexedSpanCount_ != 0 ||
            options.renderer > VK_ENHANCED_RENDERER_TILED ||
            options.scale == 0 || options.scale > VK_ENHANCED_MAX_SCALE ||
            (aaConfig_.mode == VK_ENHANCED_AA_COVERAGE4 &&
             options.scale != 1) ||
            options.zbuffer > 1 || options.filter > VK_ENHANCED_FILTER_BILINEAR ||
            options.workers > VK_ENHANCED_MAX_WORKERS ||
            options.color_space > VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT)
            return 0;

        uint32_t requestedFilterBackend = VK_ENHANCED_SIMD_BACKEND_AUTO;
        uint32_t requestedPerspectiveBackend = VK_ENHANCED_SIMD_BACKEND_AUTO;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
        requestedFilterBackend = dispatch::requestedFilterBackend();
        requestedPerspectiveBackend = dispatch::requestedPerspectiveBackend();
#endif
        const voodka::EnhancedFilterKernels* filterKernels =
            selectFilterKernels(requestedFilterBackend);
        if (!filterKernels) return 0;
        if (requestedPerspectiveBackend == VK_ENHANCED_SIMD_BACKEND_AUTO)
            requestedPerspectiveBackend = requestedFilterBackend;
        const voodka::EnhancedFilterKernels* perspectiveKernels =
            selectFilterKernels(requestedPerspectiveBackend);
        if (!perspectiveKernels) return 0;

        const uint32_t backgroundThreads =
            options.renderer == VK_ENHANCED_RENDERER_TILED
                ? backgroundThreadCount(options.workers)
                : 0;
        // If worker creation fails under resource pressure, start() joins any
        // partial pool and leaves run() to execute tiles on the caller.
        executor_.start(backgroundThreads);
        commands_.clear();
        lightingInputs_.clear();
        prepared_.clear();
        lightingAttributes_.clear();
        triangleSetups_.clear();
        try {
            FrameStoragePlan storage = currentFrameStoragePlan();
            storage.commands = std::max(storage.commands,
                                        kInitialCommandCapacity);
            if (options.renderer == VK_ENHANCED_RENDERER_TILED &&
                !frameStorageWithinBudget(storage)) {
                executor_.start(0);
                options_ = {VK_ENHANCED_RENDERER_EXACT, 1, 1,
                            VK_ENHANCED_FILTER_BILINEAR, 0,
                            VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
                return 0;
            }
            if (options.renderer == VK_ENHANCED_RENDERER_TILED &&
                commands_.capacity() < kInitialCommandCapacity)
                commands_.reserve(kInitialCommandCapacity);
            if (options.renderer == VK_ENHANCED_RENDERER_TILED &&
                (commands_.capacity() > kMaximumCommandCapacity ||
                 !frameStorageWithinBudget(currentFrameStoragePlan()))) {
                executor_.start(0);
                options_ = {VK_ENHANCED_RENDERER_EXACT, 1, 1,
                            VK_ENHANCED_FILTER_BILINEAR, 0,
                            VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
                return 0;
            }
        } catch (...) {
            executor_.start(0);
            options_ = {VK_ENHANCED_RENDERER_EXACT, 1, 1,
                        VK_ENHANCED_FILTER_BILINEAR, 0,
                        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
            return 0;
        }
        options_ = options;
        enhancedFrameReady_ = false;
        rgbaFrameReady_ = false;
        sceneFrameContractActive_ = false;
        projectedSceneProfile_ = nullptr;
        cameraProjectionActive_ = false;
        filterKernels_ = filterKernels;
        perspectivePairKernel_ = perspectiveKernels->perspectivePair;
        if (options.renderer == VK_ENHANCED_RENDERER_EXACT)
            hasLastStats_ = false;
        return 1;
    }

    int configureAA(const VoodkaEnhancedAAConfigV1& config) {
        if (activeFrame_ || pendingSpriteCount_ != 0 ||
            pendingIndexedSpanCount_ != 0 ||
            config.struct_size < sizeof(VoodkaEnhancedAAConfigV1) ||
            config.version != VK_ENHANCED_AA_CONFIG_VERSION_1 ||
            config.mode > VK_ENHANCED_AA_ADAPTIVE ||
            (config.mode == VK_ENHANCED_AA_COVERAGE4 &&
             options_.scale != 1) ||
            (config.mode == VK_ENHANCED_AA_ADAPTIVE &&
             (options_.scale != 1 ||
              config.refinement_budget < kAdaptiveRefinementSamples)) ||
            (config.sample_shading &
             ~(VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
               VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS)) != 0 ||
            config.reserved != 0)
            return 0;
        aaConfig_ = config;
        return 1;
    }

    int configurePostFilter(const VoodkaEnhancedPostFilterConfigV1& config) {
        if (activeFrame_ || pendingSpriteCount_ != 0 ||
            pendingIndexedSpanCount_ != 0 ||
            config.struct_size < sizeof(VoodkaEnhancedPostFilterConfigV1) ||
            config.version != VK_ENHANCED_POST_FILTER_CONFIG_VERSION_1 ||
            config.mode > VK_ENHANCED_POST_FILTER_FXAA ||
            config.reserved != 0 ||
            (config.mode == VK_ENHANCED_POST_FILTER_FXAA &&
             (options_.renderer != VK_ENHANCED_RENDERER_TILED ||
              outputMode_ != VK_ENHANCED_OUTPUT_RGBA8)))
            return 0;
        if (config.mode == VK_ENHANCED_POST_FILTER_NONE) {
            std::vector<uint8_t>().swap(rgbaPostFilterScratch_);
            postFilterMode_ = config.mode;
            return 1;
        }

        std::vector<uint8_t> scratch;
        try {
            scratch.resize(static_cast<size_t>(kLogicalWidth) * kLogicalHeight * 4u);
        } catch (...) {
            return 0;
        }
        FrameStoragePlan storage = currentFrameStoragePlan();
        storage.rgbaPostFilterScratch = scratch.capacity();
        if (!frameStorageWithinBudget(storage)) return 0;
        rgbaPostFilterScratch_.swap(scratch);
        postFilterMode_ = config.mode;
        return 1;
    }

    void setStatsEnabled(bool enabled) {
        statsEnabled_ = enabled;
        vk_enhanced_profile_enabled = enabled ? 1u : 0u;
        if (!enabled) {
            sceneProfileStageActive_.fill(false);
            p3StartupProfileStageActive_.fill(false);
            pendingSceneGeometryProfile_ = {};
            p4SceneSubmitStageActive_ = false;
            p4SceneSubmitWallNs_ = 0;
        }
    }

    void profileStage(uint32_t stage, uint32_t begin) {
        if (!statsEnabled_ || stage == 0) return;
        if (stage >= VK_ENHANCED_PROFILE_STAGE_P3_INITIALIZATION &&
            stage <= VK_ENHANCED_PROFILE_STAGE_P3_GEOMETRY_PREP) {
            const size_t index = static_cast<size_t>(
                stage - VK_ENHANCED_PROFILE_STAGE_P3_INITIALIZATION);
            if (begin) {
                p3StartupProfileStageStarts_[index] = RendererClock::now();
                p3StartupProfileStageActive_[index] = true;
            } else if (p3StartupProfileStageActive_[index]) {
                const uint64_t elapsed = elapsedNanoseconds(
                    p3StartupProfileStageStarts_[index], RendererClock::now());
                p3StartupProfileStageActive_[index] = false;
#if defined(VOODKA_REFERENCE_BUILD)
                static constexpr const char* stageNames[] = {
                    "initialization", "first-present-setup", "asset-load",
                    "texture-adjust", "geometry-prep"};
                vk::logPrint(
                    "[profile] p3-startup %s wall_ns=%llu\n",
                    stageNames[index],
                    static_cast<unsigned long long>(elapsed));
#else
                (void)elapsed;
#endif
            }
            return;
        }
        if (stage == VK_ENHANCED_PROFILE_STAGE_P4_SCENE_SUBMIT) {
            if (begin) {
                p4SceneSubmitStageStart_ = RendererClock::now();
                p4SceneSubmitStageActive_ = true;
            } else if (p4SceneSubmitStageActive_) {
                p4SceneSubmitWallNs_ += elapsedNanoseconds(
                    p4SceneSubmitStageStart_, RendererClock::now());
                p4SceneSubmitStageActive_ = false;
            }
            return;
        }
        if (stage >= sceneProfileStageStarts_.size())
            return;
        const size_t index = stage;
        if (begin) {
            sceneProfileStageStarts_[index] = RendererClock::now();
            sceneProfileStageActive_[index] = true;
            sceneProfileStageInFrame_[index] = activeFrame_;
            return;
        }
        if (!sceneProfileStageActive_[index]) return;
        const uint64_t elapsed = elapsedNanoseconds(
            sceneProfileStageStarts_[index], RendererClock::now());
        sceneProfileStageActive_[index] = false;
        if (sceneProfileStageInFrame_[index] && activeFrame_)
            addSceneStageTime(frameGeometryProfile_, stage, elapsed);
        else
            addSceneStageTime(pendingSceneGeometryProfile_, stage, elapsed);
    }

    uint64_t takeP4SceneSubmitWallNs() {
        const uint64_t elapsed = p4SceneSubmitWallNs_;
        p4SceneSubmitWallNs_ = 0;
        return elapsed;
    }

    void profilePresentation(uint64_t uploadNs, uint64_t drawNs,
                             uint64_t presentNs) {
        if (!statsEnabled_ || !hasLastGeometryProfile_) return;
        lastGeometryProfile_.upload_wall_ns = uploadNs;
        lastGeometryProfile_.draw_wall_ns = drawNs;
        lastGeometryProfile_.present_call_wall_ns = presentNs;
    }

    uint32_t submitLegacyIndexedSprite(
        const VoodkaLegacyIndexedSpriteV1* command) {
        const uint32_t status = voodka_indexed_sprite_blit_v1(command);
        if (status != VOODKA_SPRITE_STATUS_DRAWN) {
            if (status == VOODKA_SPRITE_STATUS_INVALID &&
                options_.renderer == VK_ENHANCED_RENDERER_TILED &&
                outputMode_ == VK_ENHANCED_OUTPUT_RGBA8 &&
                (activeFrame_ || enhancedFrameReady_))
                pendingSpriteFailure_ = true;
            return status;
        }
        const bool cameraSourcePreFrameCapture =
            sceneLightingProfile_ ==
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW &&
            options_.renderer == VK_ENHANCED_RENDERER_TILED &&
            outputMode_ == VK_ENHANCED_OUTPUT_RGBA8 &&
            !activeFrame_ && !enhancedFrameReady_;
        if (options_.renderer != VK_ENHANCED_RENDERER_TILED ||
            outputMode_ != VK_ENHANCED_OUTPUT_RGBA8 ||
            (!activeFrame_ && !enhancedFrameReady_ &&
             !cameraSourcePreFrameCapture))
            return status;
        if (!command || pendingSpriteCount_ >= pendingSprites_.size()) {
            pendingSpriteFailure_ = true;
            return status;
        }

        PendingLegacySprite& pending = pendingSprites_[pendingSpriteCount_];
        pending = {};
        pending.operation = *command;
        vk_get_palette(pending.palette.data());
        uint64_t identity = UINT64_C(1469598103934665603);
        for (uint8_t component : pending.palette) {
            identity ^= component;
            identity *= UINT64_C(1099511628211);
        }
        pending.paletteIdentity = identity;
        pending.paletteEpoch = paletteQuantizer_.paletteEpoch();
        ++pendingSpriteCount_;
        if (cameraSourcePreFrameCapture)
            pendingCameraSourceOverlaysForNextFrame_ = true;
        if (!activeFrame_ && expectedIndexedReady_ &&
            !pending.generic &&
            !applyLegacySpriteToExpectedIndexed(pending))
            pendingSpriteFailure_ = true;
        return status;
    }

    uint32_t submitLegacyIndexedSpanBatch(
        const VoodkaLegacyIndexedSpanBatchV1* batch) {
        const bool captureActive =
            options_.renderer == VK_ENHANCED_RENDERER_TILED &&
            outputMode_ == VK_ENHANCED_OUTPUT_RGBA8 &&
            sceneLightingProfile_ ==
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW;
        if (!batch || voodka::render::validateIndexedSpanBatchV1(
                          static_cast<uint64_t>(kLogicalWidth) *
                              kLogicalHeight,
                          *batch) != VOODKA_SPRITE_STATUS_DRAWN) {
            if (captureActive) {
                pendingSpriteFailure_ = true;
                if (!activeFrame_ && !enhancedFrameReady_)
                    pendingCameraSourceOverlaysForNextFrame_ = true;
            }
            return VOODKA_SPRITE_STATUS_INVALID;
        }
        if (!captureActive)
            return VOODKA_SPRITE_STATUS_DRAWN;
        if (batch->span_count > pendingIndexedSpans_.size() -
                                    pendingIndexedSpanCount_) {
            pendingSpriteFailure_ = true;
            if (!activeFrame_ && !enhancedFrameReady_)
                pendingCameraSourceOverlaysForNextFrame_ = true;
            return VOODKA_SPRITE_STATUS_INVALID;
        }
        std::copy(batch->spans, batch->spans + batch->span_count,
                  pendingIndexedSpans_.begin() +
                      static_cast<std::ptrdiff_t>(pendingIndexedSpanCount_));
        pendingIndexedSpanCount_ += batch->span_count;
        if (!activeFrame_ && !enhancedFrameReady_)
            pendingCameraSourceOverlaysForNextFrame_ = true;
        return VOODKA_SPRITE_STATUS_DRAWN;
    }

    uint32_t captureLegacyIndexedOverlaySource(const uint8_t* pixels,
                                               uint32_t byteLength) {
        const bool captureActive =
            options_.renderer == VK_ENHANCED_RENDERER_TILED &&
            outputMode_ == VK_ENHANCED_OUTPUT_RGBA8 &&
            sceneLightingProfile_ ==
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW;
        constexpr size_t logicalPixels =
            static_cast<size_t>(kLogicalWidth) * kLogicalHeight;
        if (!captureActive) return VOODKA_SPRITE_STATUS_DRAWN;
        if (!pixels || byteLength != logicalPixels ||
            !ensureIndexedOverlayScratch()) {
            pendingSpriteFailure_ = true;
            pendingCameraSourceOverlaysForNextFrame_ = true;
            return VOODKA_SPRITE_STATUS_INVALID;
        }
        std::copy(pixels, pixels + logicalPixels,
                  indexedOverlayScratch_.begin());
        pendingIndexedOverlaySnapshotReady_ = true;
        pendingCameraSourceOverlaysForNextFrame_ = true;
        return VOODKA_SPRITE_STATUS_DRAWN;
    }

    uint32_t captureLegacyIndexedRevealMask(const uint8_t* revealedFrame,
                                            uint32_t byteLength) {
        const bool captureActive =
            options_.renderer == VK_ENHANCED_RENDERER_TILED &&
            outputMode_ == VK_ENHANCED_OUTPUT_RGBA8 &&
            sceneLightingProfile_ ==
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW;
        constexpr size_t logicalPixels =
            static_cast<size_t>(kLogicalWidth) * kLogicalHeight;
        if (!captureActive) return VOODKA_SPRITE_STATUS_DRAWN;
        if (!revealedFrame || byteLength != logicalPixels) {
            pendingSpriteFailure_ = true;
            pendingCameraSourceOverlaysForNextFrame_ = true;
            return VOODKA_SPRITE_STATUS_INVALID;
        }
        pendingCameraRevealMask_ = true;
        pendingCameraSourceOverlaysForNextFrame_ = true;
        return VOODKA_SPRITE_STATUS_DRAWN;
    }

    uint32_t submitSpriteV1(const VoodkaSpriteAssetViewV1* asset,
                            const VoodkaSpriteCommandV1* command) {
        if (!asset || !command ||
            options_.renderer != VK_ENHANCED_RENDERER_TILED ||
            outputMode_ != VK_ENHANCED_OUTPUT_RGBA8 ||
            (!activeFrame_ && !enhancedFrameReady_))
            return VOODKA_SPRITE_STATUS_INVALID;
        const bool commandUsesDepth =
            command->depth_policy != VOODKA_SPRITE_DEPTH_DISABLED;
        if (commandUsesDepth && (!options_.zbuffer || rasterScale_ != 1))
            return VOODKA_SPRITE_STATUS_INVALID;
        const uint32_t status = voodka::render::validateSpriteCommandScalarV1(
            *asset, *command, kLogicalWidth, kLogicalHeight,
            commandUsesDepth ? VOODKA_SPRITE_TARGET_DEPTH_FLOAT32
                             : VOODKA_SPRITE_TARGET_DEPTH_NONE);
        if (status != VOODKA_SPRITE_STATUS_DRAWN) return status;
        if (pendingSpriteCount_ >= pendingSprites_.size() ||
            !ensureSpriteLinearScratch() ||
            (commandUsesDepth && !ensureSpriteDepthScratch()))
            return VOODKA_SPRITE_STATUS_INVALID;

        PendingLegacySprite& pending = pendingSprites_[pendingSpriteCount_];
        pending = {};
        pending.generic = true;
        pending.genericAsset = *asset;
        pending.genericCommand = *command;
        if (asset->pixel_format == VOODKA_SPRITE_PIXEL_INDEX8) {
            std::memcpy(pending.palette.data(), asset->palette,
                        pending.palette.size());
            pending.genericAsset.palette = pending.palette.data();
            pending.genericAsset.palette_byte_length = pending.palette.size();
        }
        ++pendingSpriteCount_;
        return VOODKA_SPRITE_STATUS_DRAWN;
    }

    uint32_t submitProjectedSpritePolygonV1(
        const VoodkaSpriteAssetViewV1* asset,
        const VoodkaSpriteCommandV1* command,
        const VoodkaSpriteProjectedPolygonV1* polygon) {
        if (!asset || !command || !polygon ||
            options_.renderer != VK_ENHANCED_RENDERER_TILED ||
            outputMode_ != VK_ENHANCED_OUTPUT_RGBA8 ||
            (!activeFrame_ && !enhancedFrameReady_))
            return VOODKA_SPRITE_STATUS_INVALID;
        const bool commandUsesDepth =
            command->depth_policy != VOODKA_SPRITE_DEPTH_DISABLED;
        if (commandUsesDepth && (!options_.zbuffer || rasterScale_ != 1))
            return VOODKA_SPRITE_STATUS_INVALID;
        VoodkaSpriteProjectedBoundsV1 bounds{};
        const uint32_t status =
            voodka::render::validateSpriteProjectedPolygonV1(
                *asset, *command, *polygon, kLogicalWidth, kLogicalHeight,
                commandUsesDepth ? VOODKA_SPRITE_TARGET_DEPTH_FLOAT32
                                 : VOODKA_SPRITE_TARGET_DEPTH_NONE,
                bounds);
        if (status != VOODKA_SPRITE_STATUS_DRAWN) return status;
        if (pendingSpriteCount_ >= pendingSprites_.size() ||
            !ensureSpriteLinearScratch() ||
            (commandUsesDepth && !ensureSpriteDepthScratch()))
            return VOODKA_SPRITE_STATUS_INVALID;

        PendingLegacySprite& pending = pendingSprites_[pendingSpriteCount_];
        pending = {};
        pending.generic = true;
        pending.projective = true;
        pending.genericAsset = *asset;
        pending.genericCommand = *command;
        pending.genericPolygon = *polygon;
        if (asset->pixel_format == VOODKA_SPRITE_PIXEL_INDEX8) {
            std::memcpy(pending.palette.data(), asset->palette,
                        pending.palette.size());
            pending.genericAsset.palette = pending.palette.data();
            pending.genericAsset.palette_byte_length = pending.palette.size();
        }
        ++pendingSpriteCount_;
        return VOODKA_SPRITE_STATUS_DRAWN;
    }

    uint32_t submitCameraSpriteQuadV1(
        const VoodkaSpriteAssetViewV1* asset,
        const VoodkaSpriteCommandV1* command,
        const VoodkaEnhancedCameraSpriteQuadV1* quad) {
        if (!asset || !command || !quad || !cameraProjectionActive_ ||
            quad->struct_size != sizeof(*quad) ||
            quad->version != VK_ENHANCED_CAMERA_SPRITE_QUAD_VERSION_1 ||
            quad->flags != 0 || quad->reserved != 0)
            return VOODKA_SPRITE_STATUS_INVALID;

        ClipVertex first[geometry::kClipVertexCapacity]{};
        ClipVertex second[geometry::kClipVertexCapacity]{};
        uint32_t unionOutcode = 0;
        uint32_t commonOutcode = 0x3fu;
        for (size_t i = 0; i < 4; ++i) {
            const VoodkaEnhancedCameraSpriteVertexV1& source =
                quad->vertex[i];
            if (!std::isfinite(source.camera_x) ||
                !std::isfinite(source.camera_y) ||
                !std::isfinite(source.camera_z) ||
                !std::isfinite(source.u) || !std::isfinite(source.v))
                return VOODKA_SPRITE_STATUS_INVALID;
            double viewDepth = 0.0;
            if (!cameraDepthToViewDepth(source.camera_z, viewDepth))
                return VOODKA_SPRITE_STATUS_INVALID;
            first[i] = {source.camera_x, source.camera_y, viewDepth,
                        source.u, source.v, 0.0, 0.0};
            const uint32_t outcode = clipOutcode(first[i], cameraProjection_);
            unionOutcode |= outcode;
            commonOutcode &= outcode;
        }
        if (commonOutcode != 0) return VOODKA_SPRITE_STATUS_CLIPPED;

        ClipVertex* input = first;
        ClipVertex* output = second;
        size_t count = 4;
        for (unsigned plane = 0; plane < geometry::kClipPlaneCount; ++plane) {
            if ((unionOutcode & (1u << plane)) == 0) continue;
            size_t outputCount = 0;
            if (!clipPolygonAgainstPlane(input, count, output, outputCount,
                                         plane, cameraProjection_))
                return VOODKA_SPRITE_STATUS_INVALID;
            count = outputCount;
            std::swap(input, output);
            if (count < 3) return VOODKA_SPRITE_STATUS_CLIPPED;
        }
        if (count > VOODKA_SPRITE_PROJECTED_POLYGON_MAX_VERTICES)
            return VOODKA_SPRITE_STATUS_INVALID;

        VoodkaSpriteProjectedPolygonV1 polygon{};
        polygon.struct_size = sizeof(polygon);
        polygon.version = VOODKA_SPRITE_PROJECTED_POLYGON_VERSION_1;
        polygon.vertex_count = static_cast<uint32_t>(count);
        for (size_t i = 0; i < count; ++i) {
            ScreenVertex projected{};
            if (!projectClipVertex(input[i], cameraProjection_, 1, projected))
                return VOODKA_SPRITE_STATUS_INVALID;
            polygon.vertex[i] = {
                projected.x, projected.y, projected.invDepth,
                projected.uOverDepth, projected.vOverDepth};
        }
        return submitProjectedSpritePolygonV1(asset, command, &polygon);
    }

    int setOutputMode(uint32_t mode) {
        if (activeFrame_ || pendingSpriteCount_ != 0 ||
            mode > VK_ENHANCED_OUTPUT_RGBA8 ||
            (postFilterMode_ == VK_ENHANCED_POST_FILTER_FXAA &&
             mode != VK_ENHANCED_OUTPUT_RGBA8)) return 0;
        outputMode_ = mode;
        paletteQuantizer_.setOrderedDitherEnabled(
            mode == VK_ENHANCED_OUTPUT_ORDERED_DITHER);
        rgbaFrameReady_ = false;
        enhancedFrameReady_ = false;
        if (mode == VK_ENHANCED_OUTPUT_INDEXED) {
            std::vector<uint16_t>().swap(workingColor_);
            std::vector<uint8_t>().swap(rgbaOutput_);
            std::vector<uint8_t>().swap(expectedIndexedOutput_);
        } else if (mode == VK_ENHANCED_OUTPUT_ORDERED_DITHER) {
            std::vector<uint8_t>().swap(rgbaOutput_);
            std::vector<uint8_t>().swap(expectedIndexedOutput_);
        }
        return 1;
    }

    uint32_t takeRgbaFrame(VoodkaEnhancedRgbaFrameV1* frame) {
        if (!frame || !rgbaFrameReady_ ||
            outputMode_ != VK_ENHANCED_OUTPUT_RGBA8 || rgbaOutput_.empty())
            return 0;
        if (!applyPostFilter()) {
            rgbaFrameReady_ = false;
            return 0;
        }
        frame->struct_size = sizeof(VoodkaEnhancedRgbaFrameV1);
        frame->version = 1;
        frame->pixels = rgbaOutput_.data();
        frame->byte_length = rgbaOutput_.size();
        frame->width = kLogicalWidth;
        frame->height = kLogicalHeight;
        frame->row_stride = kLogicalWidth * 4u;
        frame->format = VK_ENHANCED_OUTPUT_FORMAT_RGBA8_SRGB;
        rgbaFrameReady_ = false;
        return 1;
    }

    uint32_t preparePresentFrame(const uint8_t* indexedFrame,
                                 uint32_t rowStride,
                                 const uint8_t* paletteRgb6,
                                 const VoodkaRenderIndexedCompatibilityProfileV1*
                                     compatibilityProfile = nullptr) {
        if (options_.renderer != VK_ENHANCED_RENDERER_TILED)
            return VK_ENHANCED_PRESENTATION_UNAVAILABLE;

        const auto isValidCompatibilityProfile = [](const auto* profile) {
            if (!profile) return true;
            constexpr uint32_t allowedBackends =
                VK_RENDER_BACKEND_CAP_EXACT |
                VK_RENDER_BACKEND_CAP_COMPATIBILITY_PRESENTATION;
            constexpr uint32_t allowedOutputs =
                VK_RENDER_OUTPUT_CAP_INDEXED |
                VK_RENDER_OUTPUT_CAP_RGBA8_SRGB;
            return profile->struct_size ==
                       VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE &&
                   profile->version ==
                       VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_VERSION_1 &&
                   profile->scene_id >= VK_RENDER_SCENE_P1 &&
                   profile->scene_id <= VK_RENDER_SCENE_P8 &&
                   (profile->backend_capabilities &
                    (VK_RENDER_BACKEND_CAP_EXACT |
                     VK_RENDER_BACKEND_CAP_COMPATIBILITY_PRESENTATION)) ==
                       allowedBackends &&
                   (profile->backend_capabilities & ~allowedBackends) == 0 &&
                   (profile->output_capabilities &
                    VK_RENDER_OUTPUT_CAP_INDEXED) != 0 &&
                   (profile->output_capabilities & ~allowedOutputs) == 0 &&
                   profile->target_format == VK_RENDER_PIXEL_FORMAT_INDEX8 &&
                   profile->palette_format ==
                       VK_RENDER_PALETTE_FORMAT_DAC_RGB6 &&
                   profile->indexed_effect_mask != 0 &&
                   (profile->indexed_effect_mask &
                    ~VK_RENDER_INDEXED_EFFECT_KNOWN_MASK) == 0 &&
                   profile->reserved == 0;
        };
        if (!isValidCompatibilityProfile(compatibilityProfile)) {
            discardPendingLegacySprites();
            enhancedFrameReady_ = false;
            rgbaFrameReady_ = false;
            return VK_ENHANCED_PRESENTATION_FALLBACK;
        }
        if (activeFrame_) {
            discardPendingLegacySprites();
            rgbaFrameReady_ = false;
            return VK_ENHANCED_PRESENTATION_FALLBACK;
        }
        if (indexedFrame && paletteRgb6 && rowStride >= kLogicalWidth)
            cachePresentPalette(paletteRgb6);

        if (enhancedFrameReady_ && cameraGeometryLightingFrameId_ != 0 &&
            sceneLightingProfile_ ==
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW &&
            indexedFrame && paletteRgb6 && rowStride >= kLogicalWidth &&
            std::memcmp(framePaletteRgb6_.data(), paletteRgb6,
                        framePaletteRgb6_.size()) != 0) {
            enhancedFrameReady_ = false;
            rgbaFrameReady_ = false;
            bool useIndexedFallbackSnapshot = false;
            const bool currentFrameIsExactFallbackBase =
                compatibilityProfile &&
                (compatibilityProfile->indexed_effect_mask &
                 VK_RENDER_INDEXED_EFFECT_SCREEN_ROLL) != 0;
            const auto preserveCurrentIndexedFrame = [this, indexedFrame,
                                                       rowStride]() {
                if (!indexedFrame || rowStride < kLogicalWidth ||
                    indexedFallbackSnapshot_.size() !=
                        static_cast<size_t>(kLogicalWidth) *
                            kLogicalHeight)
                    return false;
                for (uint32_t y = 0; y < kLogicalHeight; ++y)
                    std::memcpy(
                        indexedFallbackSnapshot_.data() +
                            static_cast<size_t>(y) * kLogicalWidth,
                        indexedFrame + static_cast<size_t>(y) * rowStride,
                        kLogicalWidth);
                return true;
            };
            if (isUniformPalette(paletteRgb6)) {
                if (!preserveCurrentIndexedFrame()) {
                    retainPendingGenericSprites();
                    return VK_ENHANCED_PRESENTATION_FALLBACK;
                }
                useIndexedFallbackSnapshot = true;
            } else if (!fallback_) {
                bool replayExactCommands = true;
                if (currentFrameIsExactFallbackBase &&
                    preserveCurrentIndexedFrame()) {
#if defined(VOODKA_REFERENCE_BUILD)
                    vk::logPrint(
                        "[render] nonuniform palette uses authoritative current indexed frame\n");
#endif
                    replayExactCommands = false;
                }
                if (replayExactCommands &&
                    !replaySceneExactFallbackCommands()) {
                    retainPendingGenericSprites();
                    return VK_ENHANCED_PRESENTATION_FALLBACK;
                }
                useIndexedFallbackSnapshot = true;
            }
            if (!useIndexedFallbackSnapshot && !fallback_) {
                retainPendingGenericSprites();
                return VK_ENHANCED_PRESENTATION_FALLBACK;
            }
            const bool exactFallbackReady = restoreExactFallbackSnapshot(
                indexedFrame, rowStride, paletteRgb6,
                useIndexedFallbackSnapshot);
            cameraGeometryLightingFrameId_ = 0;
            if (!exactFallbackReady) {
                retainPendingGenericSprites();
                return VK_ENHANCED_PRESENTATION_FALLBACK;
            }
            if (rgbaFrameReady_)
                return VK_ENHANCED_PRESENTATION_GEOMETRY;
            return VK_ENHANCED_PRESENTATION_COMPATIBILITY;
        }

        if (enhancedFrameReady_ && waterSubmitted_) {
            enhancedFrameReady_ = false;
            if (!indexedFrame || !paletteRgb6 || rowStride < kLogicalWidth ||
                std::memcmp(framePaletteRgb6_.data(), paletteRgb6,
                            framePaletteRgb6_.size()) != 0) {
                discardPendingLegacySprites();
                return VK_ENHANCED_PRESENTATION_FALLBACK;
            }
            if (applyPendingLegacySprites()) {
                rgbaFrameReady_ = outputMode_ == VK_ENHANCED_OUTPUT_RGBA8 &&
                                  !rgbaOutput_.empty();
                return VK_ENHANCED_PRESENTATION_ENHANCED_WATER;
            }
            retainPendingGenericSprites();
        }

        /* Camera-source lighting intentionally changes the resolved color
         * from the legacy indexed framebuffer. Preserve the exact indexed
         * comparison for every other enhanced route, while allowing this
         * explicitly selected P1/P3/P4/P8 profile to present its PBR result
         * before composing the submitted indexed effects and legacy sprites. */
        if (enhancedFrameReady_ && cameraGeometryLightingFrameId_ != 0) {
            enhancedFrameReady_ = false;
            bool overlaySourceReady = true;
            if (pendingIndexedOverlaySnapshotReady_) {
                constexpr size_t logicalPixels =
                    static_cast<size_t>(kLogicalWidth) * kLogicalHeight;
                overlaySourceReady =
                    indexedOverlayScratch_.size() == logicalPixels &&
                    indexedFallbackSnapshot_.size() == logicalPixels;
                if (overlaySourceReady)
                    std::copy(indexedOverlayScratch_.begin(),
                              indexedOverlayScratch_.end(),
                              indexedFallbackSnapshot_.begin());
            }
            const bool validPresentationInputs =
                indexedFrame && paletteRgb6 && rowStride >= kLogicalWidth;
            const bool cameraRevealMaskPending =
                pendingCameraRevealMask_;
            if (validPresentationInputs && overlaySourceReady &&
                outputMode_ == VK_ENHANCED_OUTPUT_RGBA8 &&
                rgbaOutput_.size() ==
                    static_cast<size_t>(kLogicalWidth) * kLogicalHeight * 4u &&
                cacheCameraLightingBackground(indexedFrame, rowStride) &&
                applyPendingIndexedSpanOverlays() &&
                applyPendingLegacySprites()) {
                /* Sprite cleanup also clears generic indexed-effect state;
                 * retain the independent P1 reveal signal through its pass. */
                pendingCameraRevealMask_ = cameraRevealMaskPending;
                if (applyPendingCameraRevealMask(indexedFrame, rowStride)) {
                    cameraGeometryLightingFrameId_ = 0;
                    rgbaFrameReady_ = true;
                    return VK_ENHANCED_PRESENTATION_GEOMETRY;
                }
            }
            cameraGeometryLightingFrameId_ = 0;
            retainPendingGenericSprites();
        }

        if (enhancedFrameReady_) {
            enhancedFrameReady_ = false;
            if (canPresentEnhancedFrame(indexedFrame, rowStride,
                                        paletteRgb6)) {
                if (applyPendingLegacySprites()) {
                    rgbaFrameReady_ = outputMode_ == VK_ENHANCED_OUTPUT_RGBA8 &&
                                      !rgbaOutput_.empty();
                    return waterSubmitted_
                               ? VK_ENHANCED_PRESENTATION_ENHANCED_WATER
                               : VK_ENHANCED_PRESENTATION_GEOMETRY;
                }
            }
            retainPendingGenericSprites();
        }

        retainPendingGenericSprites();
        rgbaFrameReady_ = false;
        if (!indexedFrame || !paletteRgb6 || rowStride < kLogicalWidth) {
            discardPendingLegacySprites();
            return VK_ENHANCED_PRESENTATION_FALLBACK;
        }

        if (outputMode_ == VK_ENHANCED_OUTPUT_RGBA8) {
            constexpr size_t outputBytes =
                static_cast<size_t>(kLogicalWidth) * kLogicalHeight * 4u;
            FrameStoragePlan storage = currentFrameStoragePlan();
            storage.rgbaOutput = std::max(storage.rgbaOutput, outputBytes);
            if (!frameStorageWithinBudget(storage))
                return VK_ENHANCED_PRESENTATION_FALLBACK;
            try {
                if (rgbaOutput_.size() != outputBytes)
                    rgbaOutput_.resize(outputBytes);
            } catch (...) {
                return VK_ENHANCED_PRESENTATION_FALLBACK;
            }
            if (!frameStorageWithinBudget(currentFrameStoragePlan())) {
                std::vector<uint8_t>().swap(rgbaOutput_);
                return VK_ENHANCED_PRESENTATION_FALLBACK;
            }

            cachePresentPalette(paletteRgb6);

            for (uint32_t y = 0; y < kLogicalHeight; ++y) {
                const uint8_t* source =
                    indexedFrame + static_cast<size_t>(y) * rowStride;
                uint8_t* destination = rgbaOutput_.data() +
                    static_cast<size_t>(y) * kLogicalWidth * 4u;
                for (uint32_t x = 0; x < kLogicalWidth; ++x) {
                    const size_t paletteOffset =
                        static_cast<size_t>(source[x]) * 3u;
                    destination[x * 4u + 0] =
                        presentPaletteRgb8_[paletteOffset + 0];
                    destination[x * 4u + 1] =
                        presentPaletteRgb8_[paletteOffset + 1];
                    destination[x * 4u + 2] =
                        presentPaletteRgb8_[paletteOffset + 2];
                    destination[x * 4u + 3] = 255;
                }
            }
            if (hasPendingGenericSprites() &&
                !applyPendingSpritesLinear(true)) {
                discardPendingLegacySprites();
                return VK_ENHANCED_PRESENTATION_FALLBACK;
            }
            rgbaFrameReady_ = true;
        } else {
            discardPendingLegacySprites();
        }

        return VK_ENHANCED_PRESENTATION_COMPATIBILITY;
    }

    uint32_t getLastStats(VoodkaEnhancedRendererStats* stats) const {
        if (!stats) return 0;
        *stats = lastStats_;
        return hasLastStats_ ? 1u : 0u;
    }

    uint32_t getLastTemporalLightingStats(
        VoodkaEnhancedTemporalLightingStatsV1* stats) const {
        if (!stats || !hasLastTemporalLightingStats_) return 0;
        *stats = lastTemporalLightingStats_;
        return 1;
    }

    uint32_t getLastDepthStats(VoodkaEnhancedDepthStatsV1* stats) const {
        if (!stats || !hasLastDepthStats_) return 0;
        *stats = lastDepthStats_;
        return 1;
    }

    uint32_t getLastDepthStatsV2(VoodkaEnhancedDepthStatsV2* stats) const {
        if (!stats || !hasLastDepthStatsV2_) return 0;
        *stats = lastDepthStatsV2_;
        return 1;
    }

    uint32_t getLastGeometryProfile(
        VoodkaEnhancedGeometryProfileV1* profile) const {
        if (!profile || !hasLastGeometryProfile_) return 0;
        *profile = lastGeometryProfile_;
        return 1;
    }

    uint32_t getLastVisibilityStats(
        VoodkaEnhancedVisibilityStatsV1* stats) const {
        if (!stats || !hasLastVisibilityStats_) return 0;
        *stats = lastVisibilityStats_;
        return 1;
    }

#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    uint32_t getShadowMapStats(
        VoodkaEnhancedShadowMapStatsTestV1* stats) const {
        if (!stats || !hasLastShadowMapStats_) return 0;
        *stats = {};
        stats->struct_size = sizeof(*stats);
        stats->version = VK_ENHANCED_SHADOW_MAP_STATS_TEST_VERSION_1;
        stats->map_width = lastShadowMapStats_.mapWidth;
        stats->map_height = lastShadowMapStats_.mapHeight;
        stats->shadow_enabled = lastShadowMapStats_.shadowEnabled;
        stats->cache_hit = lastShadowMapStats_.cacheHit;
        stats->invalidation_reason =
            lastShadowMapStats_.invalidationReason;
        stats->source_triangles = lastShadowMapStats_.build.source_triangles;
        stats->clipped_triangles = lastShadowMapStats_.build.clipped_triangles;
        stats->rasterized_triangles =
            lastShadowMapStats_.build.rasterized_triangles;
        stats->depth_writes = lastShadowMapStats_.build.depth_writes;
        stats->map_bytes = lastShadowMapStats_.mapBytes;
        stats->build_wall_ns = lastShadowMapStats_.buildWallNanoseconds;
        return 1;
    }

    uint32_t getShadowMapStatsV2(
        VoodkaEnhancedShadowMapStatsTestV2* stats) const {
        if (!stats || !hasLastShadowMapStats_) return 0;
        *stats = {};
        stats->struct_size = sizeof(*stats);
        stats->version = VK_ENHANCED_SHADOW_MAP_STATS_TEST_VERSION_2;
        stats->map_width = lastShadowMapStats_.mapWidth;
        stats->map_height = lastShadowMapStats_.mapHeight;
        stats->shadow_enabled = lastShadowMapStats_.shadowEnabled;
        stats->cache_hit = lastShadowMapStats_.cacheHit;
        stats->invalidation_reason =
            lastShadowMapStats_.invalidationReason;
        stats->cascade_count = lastShadowMapStats_.cascadeCount;
        stats->pcf_radius_texels = lastShadowMapStats_.pcfRadiusTexels;
        stats->source_triangles = lastShadowMapStats_.build.source_triangles;
        stats->clipped_triangles = lastShadowMapStats_.build.clipped_triangles;
        stats->rasterized_triangles =
            lastShadowMapStats_.build.rasterized_triangles;
        stats->depth_writes = lastShadowMapStats_.build.depth_writes;
        stats->map_bytes = lastShadowMapStats_.mapBytes;
        stats->build_wall_ns = lastShadowMapStats_.buildWallNanoseconds;
        stats->pcf_taps = lastShadowMapStats_.pcfTaps;
        stats->cascade_blends = lastShadowMapStats_.cascadeBlends;
        return 1;
    }

    uint32_t getRayShadowStatsV1(
        VoodkaEnhancedRayShadowStatsTestV1* stats) const {
        if (!stats || !hasLastRayShadowStats_) return 0;
        *stats = lastRayShadowStats_;
        return 1;
    }
#endif

#if defined(VOODKA_REFERENCE_BUILD) || \
    defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    uint32_t getLastTileWorkProfile(
        VoodkaEnhancedTileWorkProfileV1* profile) const {
        if (!profile || !hasLastTileWorkProfile_) return 0;
        *profile = lastTileWorkProfile_;
        return 1;
    }

    uint32_t getLastTileRasterProfile(
        VoodkaEnhancedTileRasterProfileV1* profile) const {
        if (!profile || !hasLastTileRasterProfile_) return 0;
        *profile = lastTileRasterProfile_;
        return 1;
    }
#endif

    uint32_t prepareMeshClipOutcodesV1(
        VoodkaRenderWorkerContext* worker, const int32_t* cameraXYZ,
        uint32_t vertexCount, uint8_t* outcodes, uint32_t outcodeCapacity,
        uint32_t* instanceOutcode) {
        if (!activeFrame_ || worker != worker_ || !cameraXYZ || !outcodes ||
            !instanceOutcode || vertexCount == 0 ||
            vertexCount > outcodeCapacity ||
            vertexCount > kMaximumClipOutcodeVertices ||
            outcodeCapacity > kMaximumClipOutcodeVertices)
            return 0;

        const auto start = statsEnabled_
            ? RendererClock::now() : RendererClock::time_point{};
        uint32_t commonOutcode = 0x3fu;
        for (uint32_t vertexIndex = 0; vertexIndex < vertexCount;
             ++vertexIndex) {
            const int32_t* source = cameraXYZ +
                static_cast<size_t>(vertexIndex) * 3u;
            double viewDepth = 0.0;
            if (!cameraDepthToViewDepth(source[2], viewDepth)) return 0;
            const ClipVertex vertex{static_cast<double>(source[0]),
                                    static_cast<double>(source[1]),
                                    viewDepth};
            const uint32_t outcode = clipOutcode(vertex, cameraProjection_);
            outcodes[vertexIndex] = static_cast<uint8_t>(outcode);
            commonOutcode &= outcode;
        }
        *instanceOutcode = commonOutcode;
        if (statsEnabled_) {
            visibilityStats_.transformed_vertices += vertexCount;
            visibilityStats_.outcode_vertices += vertexCount;
            ++visibilityStats_.instances_tested;
            if (commonOutcode != 0)
                ++visibilityStats_.instances_common_outside;
            visibilityStats_.outcode_wall_ns +=
                elapsedNanoseconds(start, RendererClock::now());
        }
        return 1;
    }

    uint32_t getLastAAStats(VoodkaEnhancedAAStatsV1* stats) const {
        if (!stats || !hasLastAAStats_) return 0;
        *stats = lastAAStats_;
        return 1;
    }

    uint32_t getLastTimingStats(VoodkaEnhancedTimingStatsV1* stats) const {
        if (!stats || !hasLastTimingStats_) return 0;
        *stats = lastTimingStats_;
        return 1;
    }

    uint32_t getLastRefinementStats(
        VoodkaEnhancedRefinementStatsV1* stats) const {
        if (!stats || !hasLastRefinementStats_) return 0;
        *stats = lastRefinementStats_;
        return 1;
    }

#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    void getLastEwaStats(VoodkaEnhancedEwaStatsV1* stats) const {
        if (stats) *stats = lastEwaStats_;
    }
#endif

    uint64_t paletteEpoch() const { return paletteQuantizer_.paletteEpoch(); }

    uint32_t activeWorkerCount() const { return executor_.workerCount(); }
    uint32_t activeFilterBackend() const {
        return filterKernels_ ? filterKernels_->backend
                              : VK_ENHANCED_SIMD_BACKEND_SCALAR;
    }
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    void getMipCacheStats(VoodkaEnhancedMipCacheStats* stats) const {
        getGeneratedMipCacheStats(stats);
    }
#endif
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    const VoodkaRenderFrameDescV1* testSceneFrameDescV1() const {
        return sceneFrameContractActive_ ? &sceneFrameContract_.frame : nullptr;
    }

    const VoodkaEnhancedTextureViewV1* testSceneTextureViewV1(
        uint32_t slot) const {
        if (!sceneFrameContractActive_ ||
            slot >= sceneFrameContract_.frame.material_count)
            return nullptr;
        return &sceneFrameContract_.enhancedTextures[slot];
    }

    uint32_t activeTaskCount() const { return executor_.activeTaskCount(); }
    uint32_t testGetMipLevel(uint64_t textureIdentity, uint32_t levelIndex,
                             uint32_t* width, uint32_t* height,
                             uint32_t* componentBytes, const void** data,
                             uint64_t* byteLength) const {
        return testGetGeneratedMipLevel(textureIdentity, levelIndex, width,
                                        height, componentBytes, data,
                                        byteLength);
    }
    void testGetPaletteEntry(uint32_t index, uint8_t displayRgb[3],
                             uint16_t linearRgb[3]) const {
        paletteQuantizer_.testGetPaletteEntry(index, displayRgb, linearRgb);
    }
    uint32_t testVerifyPaletteQuantizer() const {
        return paletteQuantizer_.testVerifyQuantizer();
    }
#endif

    int beginFrame(VoodkaRenderFrameContext* frame,
                   VoodkaRenderWorkerContext* worker) {
        return beginFrameWithQualityBudget(
            frame, worker, std::numeric_limits<uint64_t>::max());
    }

    int beginProjectedSceneFrameV1(VoodkaRenderFrameContext* frame,
                                   VoodkaRenderWorkerContext* worker,
                                   uint32_t sceneId) {
        const VoodkaEnhancedProjectedSceneProfileV1* profile =
            vk_render_get_enhanced_projected_scene_profile_v1(sceneId);
        if (!isValidProjectedSceneProfileV1(profile, sceneId) ||
            !beginFrameWithQualityBudget(
                frame, worker, std::numeric_limits<uint64_t>::max()))
            return 0;
        projectedSceneProfile_ = profile;
        return 1;
    }

    int setSceneInputModeV1(uint32_t mode) {
        if (activeFrame_ ||
            (mode != VK_ENHANCED_SCENE_INPUT_MODE_PROJECTED &&
             mode != VK_ENHANCED_SCENE_INPUT_MODE_CAMERA))
            return 0;
        sceneInputMode_ = mode;
        return 1;
    }

    int setSceneTransformModeV1(uint32_t mode) {
        if (activeFrame_ ||
            (mode != VK_ENHANCED_SCENE_TRANSFORM_MODE_LEGACY &&
             mode != VK_ENHANCED_SCENE_TRANSFORM_MODE_FLOATING &&
             mode != VK_ENHANCED_SCENE_TRANSFORM_MODE_SCENE_AWARE))
            return 0;
        sceneTransformMode_ = mode;
        return 1;
    }

    bool useFloatingSceneTransform(uint32_t sceneId) const {
        if (sceneTransformMode_ ==
            VK_ENHANCED_SCENE_TRANSFORM_MODE_FLOATING)
            return true;
        return sceneTransformMode_ ==
                   VK_ENHANCED_SCENE_TRANSFORM_MODE_SCENE_AWARE &&
               sceneId != VK_RENDER_SCENE_P1 &&
               sceneId != VK_RENDER_SCENE_P8;
    }

    int transformSceneVerticesV1(
        const VoodkaEnhancedSceneTransformInputV1* input) {
        if (sceneInputMode_ != VK_ENHANCED_SCENE_INPUT_MODE_CAMERA ||
            !input || !useFloatingSceneTransform(input->scene_id) ||
            options_.renderer != VK_ENHANCED_RENDERER_TILED || activeFrame_)
            return 0;
        const uint32_t allowedFlags =
            VK_ENHANCED_SCENE_TRANSFORM_FLAG_NORMAL_UV0;
        if (input->struct_size !=
                          sizeof(VoodkaEnhancedSceneTransformInputV1) ||
            input->version != VK_ENHANCED_SCENE_TRANSFORM_VERSION_1 ||
            (input->scene_id != VK_RENDER_SCENE_P1 &&
             input->scene_id != VK_RENDER_SCENE_P3 &&
             input->scene_id != VK_RENDER_SCENE_P4 &&
             input->scene_id != VK_RENDER_SCENE_P8) ||
            input->vertex_count == 0 || input->vertex_count > 65536 ||
            input->source_stride_bytes < 3 * sizeof(int16_t) ||
            input->source_stride_bytes > 4096 ||
            (input->source_stride_bytes & 1u) != 0 ||
            (input->flags & ~allowedFlags) != 0 ||
            !input->source_positions || !input->camera_positions ||
            ((input->source_normals == nullptr) !=
             (input->normal_uv0 == nullptr)) ||
            (((input->flags &
               VK_ENHANCED_SCENE_TRANSFORM_FLAG_NORMAL_UV0) != 0) !=
             (input->source_normals != nullptr)))
            return 0;
        return sceneGeometry::transformVoodkaSceneVerticesDouble(
                   input->source_positions, input->source_stride_bytes,
                   input->vertex_count, input->source_normals,
                   input->camera_positions, input->normal_uv0, nullptr,
                   input->object_angle, input->camera_angle,
                   input->translation_x, input->translation_y,
                   input->translation_z, input->normal_uv_bias_u,
                   input->normal_uv_bias_v);
    }

    int transformSceneVerticesV2(
        const VoodkaEnhancedSceneTransformInputV2* input) {
        if (sceneInputMode_ != VK_ENHANCED_SCENE_INPUT_MODE_CAMERA ||
            !input || !useFloatingSceneTransform(input->scene_id) ||
            options_.renderer != VK_ENHANCED_RENDERER_TILED || activeFrame_)
            return 0;
        const uint32_t allowedFlags =
            VK_ENHANCED_SCENE_TRANSFORM_FLAG_NORMAL_UV0 |
            VK_ENHANCED_SCENE_TRANSFORM_FLAG_CAMERA_NORMALS;
        if (input->struct_size !=
                          sizeof(VoodkaEnhancedSceneTransformInputV2) ||
            input->version != VK_ENHANCED_SCENE_TRANSFORM_VERSION_2 ||
            (input->scene_id != VK_RENDER_SCENE_P1 &&
             input->scene_id != VK_RENDER_SCENE_P3 &&
             input->scene_id != VK_RENDER_SCENE_P4 &&
             input->scene_id != VK_RENDER_SCENE_P8) ||
            input->vertex_count == 0 || input->vertex_count > 65536 ||
            input->source_stride_bytes < 3 * sizeof(int16_t) ||
            input->source_stride_bytes > 4096 ||
            (input->source_stride_bytes & 1u) != 0 ||
            (input->flags & ~allowedFlags) != 0 ||
            !input->source_positions || !input->camera_positions ||
            ((input->flags & VK_ENHANCED_SCENE_TRANSFORM_FLAG_NORMAL_UV0) !=
             0) != (input->normal_uv0 != nullptr) ||
            ((input->flags &
              VK_ENHANCED_SCENE_TRANSFORM_FLAG_CAMERA_NORMALS) != 0) !=
                (input->camera_normals != nullptr) ||
            ((input->flags != 0) != (input->source_normals != nullptr)))
            return 0;
        return sceneGeometry::transformVoodkaSceneVerticesDouble(
                   input->source_positions, input->source_stride_bytes,
                   input->vertex_count, input->source_normals,
                   input->camera_positions, input->normal_uv0,
                   input->camera_normals, input->object_angle,
                   input->camera_angle, input->translation_x,
                   input->translation_y, input->translation_z,
                   input->normal_uv_bias_u, input->normal_uv_bias_v);
    }

    int beginSceneInputFrameV1(
        VoodkaRenderFrameContext* frame, VoodkaRenderWorkerContext* worker,
        const VoodkaEnhancedCameraProjectionV1* projection) {
        cameraProjectionActive_ = false;
        if (sceneInputMode_ == VK_ENHANCED_SCENE_INPUT_MODE_PROJECTED) {
            if (!projection ||
                projection->struct_size <
                    sizeof(VoodkaEnhancedCameraProjectionV1) ||
                projection->version !=
                    VK_ENHANCED_CAMERA_PROJECTION_VERSION_1)
                return 0;
            if (!selectSceneLightingProfileForSceneV1(
                    projection->scene_id))
                return 0;
            return beginProjectedSceneFrameV1(
                       frame, worker, projection->scene_id)
                ? 1 : 0;
        }

        if (!isValidCameraProjectionV1(projection) ||
            !selectSceneLightingProfileForSceneV1(projection->scene_id) ||
            !beginProjectedSceneFrameV1(
                frame, worker, projection->scene_id))
            return 0;
        cameraProjectionProfile_ = *projection;
        cameraDepthScale_ = projection->camera_depth_scale;
        cameraDepthOffset_ = projection->camera_depth_offset;
        cameraProjection_ = sceneGeometry::makeVoodkaCameraProfileProjection(
            frame->width, frame->height, projection->focal_x,
            projection->focal_y, projection->center_x,
            projection->center_y, projection->near_depth,
            projection->far_depth);
        cameraProjectionActive_ = true;
        if (sceneLightingProfile_ ==
            VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW) {
            sceneLightingProfileActivationFailed_ =
                !activateCameraGeometrySourcePreviewV1(
                    worker, *projection, nextSceneFrameId());
            if (sceneLightingProfileActivationFailed_) {
                clearP3ScreenRollLightingHistoryV1();
                fallbackAll();
            }
        }
        return 2;
    }

    int beginFrameV1(VoodkaRenderFrameContext* frame,
                     VoodkaRenderWorkerContext* worker,
                     const VoodkaEnhancedFrameQualityV1* quality) {
        if (quality && !isValidFrameQualityV1(*quality)) return 0;
        return beginFrameWithQualityBudget(
            frame, worker,
            quality ? quality->additional_probe_pixel_budget
                    : std::numeric_limits<uint64_t>::max());
    }

    uint32_t configureQualityControllerV1(
        const VoodkaEnhancedQualityControllerSettingsV1* settings) {
        if (activeFrame_ || !settings ||
            settings->struct_size != sizeof(*settings) ||
            settings->version !=
                VK_ENHANCED_QUALITY_CONTROLLER_SETTINGS_VERSION_1 ||
            settings->reserved[0] != 0 || settings->reserved[1] != 0)
            return 0;
        const qualityController::Settings coreSettings{
            settings->target_frame_time_ns,
            settings->window_frames,
            settings->overload_windows_to_degrade,
            settings->recovery_windows_to_restore,
            settings->over_budget_threshold_ppm,
            settings->recovery_threshold_ppm,
            settings->enabled_actions};
        if (!qualityController_.configure(coreSettings)) return 0;
        return 1;
    }

    uint32_t resetQualityController() {
        if (activeFrame_ || !qualityController_.configured()) return 0;
        qualityController_.reset();
        hasLastQualityControllerStats_ = false;
        lastQualityControllerStats_ = {};
        lastQualityControllerStats_.struct_size =
            sizeof(lastQualityControllerStats_);
        lastQualityControllerStats_.version =
            VK_ENHANCED_QUALITY_CONTROLLER_STATS_VERSION_1;
        return 1;
    }

    uint32_t getQualityControllerStatsV1(
        VoodkaEnhancedQualityControllerStatsV1* stats) const {
        if (!stats || !hasLastQualityControllerStats_) return 0;
        *stats = lastQualityControllerStats_;
        return 1;
    }

    uint32_t getLightingRateStatsV1(
        VoodkaEnhancedLightingRateStatsV1* stats) const {
        if (!stats || !hasLastLightingRateStats_) return 0;
        *stats = lastLightingRateStats_;
        return 1;
    }

    void publishQualityControllerStats(uint64_t observedFrameTimeNs) {
        if (!qualityController_.configured()) return;
        const qualityController::Stats& policyStats =
            qualityController_.stats();
        lastQualityControllerStats_ = {};
        lastQualityControllerStats_.struct_size =
            sizeof(lastQualityControllerStats_);
        lastQualityControllerStats_.version =
            VK_ENHANCED_QUALITY_CONTROLLER_STATS_VERSION_1;
        lastQualityControllerStats_.enabled = 1;
        lastQualityControllerStats_.applied_quality_level =
            qualityAppliedLevel_;
        lastQualityControllerStats_.next_quality_level =
            policyStats.quality_level;
        lastQualityControllerStats_.quality_level_count =
            policyStats.quality_level_count;
        lastQualityControllerStats_.applied_actions = qualityAppliedActions_;
        lastQualityControllerStats_.memory_actions = qualityMemoryActions_;
        lastQualityControllerStats_.fallback_reason =
            qualityFallbackReason_;
        lastQualityControllerStats_.active_raster_scale = rasterScale_;
        lastQualityControllerStats_.frame_id = ++qualityFrameSerial_;
        lastQualityControllerStats_.target_frame_time_ns =
            qualityController_.settings().target_frame_time_ns;
        lastQualityControllerStats_.observed_frame_time_ns =
            observedFrameTimeNs;
        lastQualityControllerStats_.window_p95_ns = policyStats.window_p95_ns;
        lastQualityControllerStats_.memory_budget_bytes =
            qualityMemoryBudgetBytes_;
        lastQualityControllerStats_.required_storage_bytes =
            qualityRequiredStorageBytes_;
        lastQualityControllerStats_.mandatory_storage_bytes =
            qualityMandatoryStorageBytes_;
        lastQualityControllerStats_.transition_count =
            policyStats.transition_count;
        hasLastQualityControllerStats_ = true;
    }

    uint32_t setSceneLightingProfileV1(uint32_t profile) {
        if (!applySceneLightingProfileV1(profile)) return 0;
        requestedSceneLightingProfile_ = profile;
        if (profile ==
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW ||
            profile == VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_P1_PREVIEW ||
            profile == VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW)
            requestedCameraSourceColorSpace_ = options_.color_space;
        return 1;
    }

    uint32_t applySceneLightingProfileV1(uint32_t profile) {
        if (activeFrame_ ||
            (profile != VK_ENHANCED_SCENE_LIGHTING_PROFILE_DISABLED &&
             profile !=
                 VK_ENHANCED_SCENE_LIGHTING_PROFILE_P2_DAYLIGHT_PREVIEW &&
             profile !=
                 VK_ENHANCED_SCENE_LIGHTING_PROFILE_P5_CAMERA_PREVIEW &&
             profile !=
                 VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW &&
             profile !=
                 VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_P1_PREVIEW &&
             profile !=
                 VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW))
            return 0;
        if (profile == VK_ENHANCED_SCENE_LIGHTING_PROFILE_DISABLED) {
            clearP3ScreenRollLightingHistoryV1();
            VoodkaEnhancedShadowSettingsV1 defaults{};
            defaults.struct_size = sizeof(defaults);
            defaults.version = VK_ENHANCED_SHADOW_SETTINGS_VERSION_1;
            defaults.map_width = kDefaultShadowMapWidth;
            defaults.map_height = kDefaultShadowMapHeight;
            defaults.directional_padding_m =
                kDefaultDirectionalShadowPaddingMeters;
            defaults.spot_near_m = kDefaultSpotShadowNearMeters;
            if (!configureLightingShadowsV1(&defaults) ||
                !configureLightingRayShadowsV1(
                    &kDisabledRayShadowSettings))
                return 0;
            sceneLightingProfile_ = profile;
            sceneLightingProfileActivationFailed_ = false;
            cameraGeometryLightingFrameId_ = 0;
            cameraDepthScaleToMeters_ = 1.0;
            return 1;
        }
        if (options_.renderer != VK_ENHANCED_RENDERER_TILED ||
            options_.color_space != VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT ||
            outputMode_ != VK_ENHANCED_OUTPUT_RGBA8 ||
            ((profile == VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW ||
              profile == VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_P1_PREVIEW ||
              profile == VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW) &&
             sceneInputMode_ != VK_ENHANCED_SCENE_INPUT_MODE_CAMERA))
            return 0;
        /* A camera-coincident point source has no useful opaque shadow query:
         * every visible receiver is unobstructed along its camera ray. */
        if (!configureLightingRayShadowsV1(
                &kDisabledRayShadowSettings))
            return 0;
        ensureToneMapResolveTable(
            VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED);
        if (profile !=
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW &&
            profile !=
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_P1_PREVIEW &&
            profile !=
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW)
            clearP3ScreenRollLightingHistoryV1();
        sceneLightingProfile_ = profile;
        sceneLightingProfileActivationFailed_ = false;
        return 1;
    }

    bool selectSceneLightingProfileForSceneV1(uint32_t sceneId) {
        const bool requestedCameraSource =
            requestedSceneLightingProfile_ ==
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW ||
            requestedSceneLightingProfile_ ==
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_P1_PREVIEW ||
            requestedSceneLightingProfile_ ==
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW;
        const bool preserveLegacyPaletteForScene =
            (requestedSceneLightingProfile_ ==
                 VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_P1_PREVIEW &&
             sceneId == VK_RENDER_SCENE_P1) ||
            (requestedSceneLightingProfile_ ==
                 VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW &&
             (sceneId == VK_RENDER_SCENE_P1 || sceneId == VK_RENDER_SCENE_P5 ||
              sceneId == VK_RENDER_SCENE_P8));
        uint32_t effectiveProfile = requestedSceneLightingProfile_;
        if (preserveLegacyPaletteForScene) {
            /* Keep authored palette shading for scenes where same-trace
             * comparisons show that a second HDR lighting pass moves the
             * enhanced image away from the legacy render. */
            effectiveProfile =
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_DISABLED;
            options_.color_space = VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB;
        } else if (requestedCameraSource) {
            effectiveProfile =
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW;
            options_.color_space = requestedCameraSourceColorSpace_;
        }
        return sceneLightingProfile_ == effectiveProfile ||
               applySceneLightingProfileV1(effectiveProfile) != 0;
    }

    uint32_t prepareSceneV1(uint32_t sceneId) {
        if (activeFrame_ || sceneId != VK_RENDER_SCENE_P3 ||
            (sceneLightingProfile_ !=
                 VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW &&
             sceneLightingProfile_ !=
                 VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_P1_PREVIEW &&
             sceneLightingProfile_ !=
                 VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_LEGACY_LOOK_PREVIEW))
            return 0;
        if (!configureP3ScreenRollLightingHistoryV1() ||
            !p3ScreenRollHistoryEnabled_ ||
            !screenRollLightingHistory_.configured())
            return 0;
        ensureToneMapResolveTable(
            VK_ENHANCED_LIGHTING_TONE_MAP_LINEAR_CLAMP);
        p3ScreenRollHistoryPrewarmed_ = true;
        return 1;
    }

    uint32_t sceneLightingProfileActivationFailedV1() const {
        return sceneLightingProfileActivationFailed_ ? 1u : 0u;
    }

    int beginSceneFrameV1(
        VoodkaRenderFrameContext* frame, VoodkaRenderWorkerContext* worker,
        uint32_t sceneId, uint32_t modPos, uint32_t retraceDelta,
        const uint64_t* textureBases, uint32_t textureCount,
        const VoodkaVrWorldProfileV1* worldProfile) {
        if (!frame || !worker || !textureBases || !worldProfile ||
            (sceneId != VK_RENDER_SCENE_P2 && sceneId != VK_RENDER_SCENE_P5) ||
            worldProfile->size < VK_VR_WORLD_PROFILE_V1_SIZE ||
            worldProfile->version != VK_VR_WORLD_PROFILE_VERSION_1 ||
            textureCount == 0 ||
            worldProfile->texture_slot_count != textureCount ||
            textureCount > VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY ||
            worldProfile->texture_table_stride_bytes != sizeof(uint16_t) ||
            worldProfile->sort_depth_shift !=
                (sceneId == VK_RENDER_SCENE_P5 ? 4u : 0u) ||
            worldProfile->sort_depth_shift > 31 ||
            (worldProfile->sort_direction != VK_VR_WORLD_SORT_NEAR_TO_FAR &&
             worldProfile->sort_direction != VK_VR_WORLD_SORT_FAR_TO_NEAR) ||
            !frame->backbuffer || frame->width != kLogicalWidth ||
            frame->height != kLogicalHeight || frame->pitch < frame->width)
            return 0;
        if (!selectSceneLightingProfileForSceneV1(sceneId)) return 0;

        clearP3ScreenRollLightingHistoryV1();

        const uint64_t targetAddress = frame->current_target
            ? frame->current_target : frame->backbuffer;
        const uint64_t targetBytes =
            static_cast<uint64_t>(frame->height - 1u) * frame->pitch +
            frame->width;
        if (targetAddress == 0 || targetBytes < frame->width) return 0;

        if (!beginFrameWithQualityBudget(
                frame, worker, std::numeric_limits<uint64_t>::max(),
                reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(targetAddress))))
            return 0;

        sceneFrameContractActive_ = false;
        const auto& paletteRgb6 = paletteQuantizer_.paletteRgb6();
        sceneFrame::build(
            sceneFrameContract_, *frame, sceneId, modPos, retraceDelta,
            textureBases, textureCount, *worldProfile, targetAddress,
            targetBytes, nextSceneFrameId(), paletteRgb6.data(),
            paletteRgb6.size(), paletteQuantizer_.paletteEpoch(), outputMode_);
        sceneFrameContractActive_ = true;
        sceneLightingProfileActivationFailed_ = false;
        const bool sharedCameraSourceProfile =
            sceneLightingProfile_ ==
            VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW;
        if ((sceneId == VK_RENDER_SCENE_P2 &&
             (sharedCameraSourceProfile ||
              sceneLightingProfile_ ==
                  VK_ENHANCED_SCENE_LIGHTING_PROFILE_P2_DAYLIGHT_PREVIEW)) ||
            (sceneId == VK_RENDER_SCENE_P5 &&
             (sharedCameraSourceProfile ||
              sceneLightingProfile_ ==
                  VK_ENHANCED_SCENE_LIGHTING_PROFILE_P5_CAMERA_PREVIEW))) {
            sceneLightingProfileActivationFailed_ =
                !activateVrWorldCameraLightPreviewV1(
                    worker, textureCount, sceneId,
                    sceneFrameContract_.frame.frame_id);
        }
        return 1;
    }

    bool activateVrWorldCameraLightPreviewV1(
        VoodkaRenderWorkerContext* worker, uint32_t textureCount,
        uint32_t sceneId, uint64_t frameId) {
        std::array<float, 3> cameraPositionMeters{};
        if (!getVrWorldCameraPositionWorldMetersV1(
                worker, cameraPositionMeters.data()))
            return false;
        sceneLighting::VrWorldCameraLightPreviewFrameV1 profileFrame{};
        const bool built = sceneId == VK_RENDER_SCENE_P2
            ? sceneLighting::buildP2DaylightPreviewFrameV1(
                  textureCount, frameId, cameraPositionMeters.data(),
                  profileFrame)
            : sceneLighting::buildP5CameraLightPreviewFrameV1(
                  textureCount, frameId, cameraPositionMeters.data(),
                  profileFrame);
        if (!built || !selectGtaoVisibilityModeForSceneV1(worker))
            return false;
        return setLightingFrameV1(worker, &profileFrame.frame,
                                  &profileFrame.resolve) != 0;
    }

    bool selectGtaoVisibilityModeForSceneV1(
        VoodkaRenderWorkerContext* worker) {
        if (lightingGtaoSettings_.enabled == 0) return true;
        const uint32_t selected = setLightingOpaqueModeV1(
            worker, VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER);
        return selected != 0 && requestedLightingOpaqueMode_ ==
            VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER;
    }

    bool activateCameraGeometrySourcePreviewV1(
        VoodkaRenderWorkerContext* worker,
        const VoodkaEnhancedCameraProjectionV1& projection,
        uint64_t frameId) {
        if (!worker || !projectedSceneProfile_ ||
            projection.scene_id != projectedSceneProfile_->scene_id ||
            (projection.scene_id != VK_RENDER_SCENE_P1 &&
             projection.scene_id != VK_RENDER_SCENE_P3 &&
             projection.scene_id != VK_RENDER_SCENE_P4 &&
             projection.scene_id != VK_RENDER_SCENE_P8))
            return false;
        if (projection.scene_id == VK_RENDER_SCENE_P3) {
            p3ScreenRollHistoryPrewarmed_ = false;
            if (!configureP3ScreenRollLightingHistoryV1()) return false;
        } else {
            if (!(p3ScreenRollHistoryPrewarmed_ &&
                  projection.scene_id < VK_RENDER_SCENE_P3))
                clearP3ScreenRollLightingHistoryV1();
        }
        constexpr double sourceUnitsToMeters =
            1.0 / sceneLighting::kCameraGeometrySourceUnitsPerMeterV1;
        const double nearMeters = projection.near_depth * sourceUnitsToMeters;
        const double farMeters = projection.far_depth * sourceUnitsToMeters;
        if (!std::isfinite(nearMeters) || !std::isfinite(farMeters) ||
            !(nearMeters > 0.0) || !(farMeters > nearMeters) ||
            farMeters > std::numeric_limits<float>::max())
            return false;
        sceneLighting::CameraGeometrySourcePreviewFrameV1 profileFrame{};
        if (!sceneLighting::buildCameraGeometrySourcePreviewFrameV1(
                projection.scene_id,
                projectedSceneProfile_->material_count, frameId,
                static_cast<float>(nearMeters), static_cast<float>(farMeters),
                profileFrame))
            return false;
        if (!selectGtaoVisibilityModeForSceneV1(worker)) return false;
        if (!setLightingFrameV1(worker, &profileFrame.frame,
                                &profileFrame.resolve))
            return false;
        cameraDepthScaleToMeters_ = sourceUnitsToMeters;
        cameraGeometryLightingFrameId_ = frameId;
        return true;
    }

    bool configureP3ScreenRollLightingHistoryV1() {
        const bool dimensionsUninitialized =
            width_ == 0 && height_ == 0 && pitch_ == 0;
        const bool dimensionsMatch = dimensionsUninitialized ||
            (width_ == kLogicalWidth && height_ == kLogicalHeight &&
             pitch_ == kLogicalWidth);
        const uint32_t configuredRasterScale =
            aaConfig_.mode == VK_ENHANCED_AA_COVERAGE4 ||
                    aaConfig_.mode == VK_ENHANCED_AA_ADAPTIVE
                ? 2u : options_.scale;
        if (options_.renderer != VK_ENHANCED_RENDERER_TILED ||
            outputMode_ != VK_ENHANCED_OUTPUT_RGBA8 ||
            aaConfig_.mode != VK_ENHANCED_AA_NONE ||
            configuredRasterScale != 1 || !dimensionsMatch ||
            (!dimensionsUninitialized && rasterScale_ != 1)) {
            clearP3ScreenRollLightingHistoryV1();
            return true;
        }
        if (p3ScreenRollHistorySceneId_ != VK_RENDER_SCENE_P3) {
            screenRollLightingHistory_.release();
            p3ScreenRollHistorySceneId_ = VK_RENDER_SCENE_P3;
            p3ScreenRollHistoryAttempted_ = false;
        }
        bool configured = screenRollLightingHistory_.configured();
        if (!configured && !p3ScreenRollHistoryAttempted_) {
            p3ScreenRollHistoryAttempted_ = true;
            size_t requiredBytes = 0;
            if (!lightingMath::ScreenRollLightingHistory::
                    requiredStorageBytes(kLogicalWidth, kLogicalHeight,
                        kP3ScreenRollHistorySlotCount, requiredBytes))
                return true;
            const uint64_t usedBytes = frameStorageBytes();
            const uint64_t budgetBytes = frameMemoryBudgetBytes();
            configured = usedBytes <= budgetBytes &&
                requiredBytes <= budgetBytes - usedBytes &&
                screenRollLightingHistory_.configure(
                    kLogicalWidth, kLogicalHeight,
                    kP3ScreenRollHistorySlotCount,
                    static_cast<size_t>(budgetBytes - usedBytes));
            if (!configured) {
                screenRollLightingHistory_.release();
                return true;
            }
        }
        p3ScreenRollHistoryEnabled_ = configured;
        return true;
    }

    void clearP3ScreenRollLightingHistoryV1() noexcept {
        p3ScreenRollHistoryEnabled_ = false;
        p3ScreenRollHistoryPrewarmed_ = false;
        p3ScreenRollHistoryAttempted_ = false;
        p3ScreenRollHistorySceneId_ = 0;
        screenRollLightingHistory_.release();
    }

    bool p3IndexedBaseLightingActive() const noexcept {
        return lightingFrameActive_ && cameraProjectionActive_ &&
            cameraProjectionProfile_.scene_id == VK_RENDER_SCENE_P3 &&
            sceneLightingProfile_ ==
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW;
    }

    int beginFrameWithQualityBudget(VoodkaRenderFrameContext* frame,
                                    VoodkaRenderWorkerContext* worker,
                                    uint64_t additionalProbePixelBudget,
                                    uint8_t* targetBuffer = nullptr) {
        // A P3 frame re-enables history during its camera-projection setup.
        // Other callers can reuse the renderer without that setup; disable the
        // previous scene's history before any such frame starts.
        p3ScreenRollHistoryEnabled_ = false;
        if (options_.renderer != VK_ENHANCED_RENDERER_TILED || activeFrame_ ||
            !frame || !worker || !frame->backbuffer ||
            frame->width != kLogicalWidth || frame->height != kLogicalHeight ||
            frame->pitch < frame->width)
            return 0;

        qualityAppliedLevel_ = qualityController_.qualityLevel();
        qualityAppliedActions_ = qualityController_.activeActions();
        qualityMemoryActions_ = 0;
        qualityFallbackReason_ = VK_ENHANCED_QUALITY_FALLBACK_NONE;
        qualityRequiredStorageBytes_ = 0;
        qualityMandatoryStorageBytes_ = 0;
        qualityMemoryBudgetBytes_ = frameMemoryBudgetBytes();
        qualityFrameStart_ = qualityController_.configured()
            ? RendererClock::now() : RendererClock::time_point{};
        shadowSettings_ = configuredShadowSettings_;
        rayShadowSettings_ = configuredRayShadowSettings_;
        lightingGtaoSettings_ = configuredGtaoSettings_;
        qualityForceForwardPlus_ =
            (qualityAppliedActions_ &
             qualityController::kActionForwardPlus) != 0;
        if ((qualityAppliedActions_ &
             qualityController::kActionHardShadows) != 0) {
            shadowSettings_.pcf_radius_texels = 0;
            if (rayShadowSettings_.maximum_area_samples >
                kAreaShadowBaseSamples)
                rayShadowSettings_.maximum_area_samples =
                    kAreaShadowBaseSamples;
        }
        if ((qualityAppliedActions_ &
             qualityController::kActionReducedGtao) != 0 &&
            lightingGtaoSettings_.enabled != 0)
            lightingGtaoSettings_.sample_count = std::min(
                lightingGtaoSettings_.sample_count,
                static_cast<uint32_t>(
                    VK_ENHANCED_LIGHTING_GTAO_SAMPLE_COUNT_16));

        enhancedFrameReady_ = false;
        rgbaFrameReady_ = false;
        if (sceneLightingProfile_ ==
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW &&
            pendingCameraSourceOverlaysForNextFrame_) {
            pendingCameraSourceOverlaysForNextFrame_ = false;
            expectedIndexedReady_ = false;
        } else {
            discardPendingLegacySprites();
        }
        sceneFrameContractActive_ = false;
        lightingFrameActive_ = false;
        lightingRateLightsEligible_ = false;
        temporalMotionMapBound_ = false;
        temporalFrameProcessed_ = false;
        temporalShadingActive_ = false;
        temporalFrameContext_ = {};
        temporalFrameWriteIndex_ = 0;
        temporalFrameStats_ = {};
        temporalRowStats_.fill(temporalLighting::Stats{});
        shadowLightIndex_ = kNoLightingInput;
        shadowMapActive_ = false;
        rayShadowLightActive_ = false;
        rayShadowReady_ = false;
        rayTileCount_ = 0;
        frameShadowMapStats_ = {};
        hasLastShadowMapStats_ = false;
        frameRayShadowStats_ = {};
        hasLastRayShadowStats_ = false;
        requestedLightingOpaqueMode_ =
            VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS;
        visibilityBufferActive_ = false;
        frameVisibilityBufferStats_ = {};
        frameVisibilityBufferStats_.requestedMode =
            requestedLightingOpaqueMode_;
        hasLastVisibilityBufferStats_ = false;
        lightingMaterials_.clear();
        lightingSurfaceMaps_.clear();
        lightingOcclusionMaps_.clear();
        lightingOcclusionMapsBound_ = false;
        lightingEnvironmentBound_ = false;
        lightingEnvironmentFlags_ = 0;
        lightingEnvironmentMipCount_ = 0;
        lightingPreparedMaterials_.clear();
        lightingLights_.clear();
        lightingPreparedLights_.clear();
        lightingTileWorldBounds_.clear();
        lightingTileOffsets_.clear();
        lightingTileReferences_.clear();
        lightingTileListsBruteForce_ = true;
        lightingTileListStats_ = {};
        hasLastLightingTileListStats_ = false;
        lightingHdrSamples_.clear();
        refinementHdrSamples_.clear();
        gtaoSurfacePoints_.clear();
        gtaoFactors_.clear();
        waterCommands_.clear();
        waterSubmitted_ = false;
        projectedSceneProfile_ = nullptr;
        cameraProjectionActive_ = false;
        cameraDepthScale_ = 1.0;
        cameraDepthOffset_ = kProjectionDepthOffset;
        cameraGeometryLightingFrameId_ = 0;
        cameraDepthScaleToMeters_ = 1.0;
        cameraProjection_ = sceneGeometry::makeVoodkaReferenceProjection(
            frame->width, frame->height);
        hasLastTimingStats_ = false;
        hasLastLightingRateStats_ = false;
        hasLastGeometryProfile_ = false;
        hasLastTileWorkProfile_ = false;
#if defined(VOODKA_REFERENCE_BUILD) || \
    defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
        hasLastTileRasterProfile_ = false;
#endif

        rasterScale_ =
            aaConfig_.mode == VK_ENHANCED_AA_COVERAGE4 ||
                    aaConfig_.mode == VK_ENHANCED_AA_ADAPTIVE
                ? 2u : options_.scale;
        activeAAMode_ = aaConfig_.mode;
        if ((qualityAppliedActions_ &
             qualityController::kActionLowerRasterScale) != 0) {
            activeAAMode_ = VK_ENHANCED_AA_NONE;
            rasterScale_ = 1;
        }
        qualityLowerLightingRateActive_ =
            (qualityAppliedActions_ &
             qualityController::kActionLowerLightingRate) != 0 &&
            activeAAMode_ == VK_ENHANCED_AA_NONE;
        if (!qualityLowerLightingRateActive_ &&
            !coarseLightingSamples_.empty())
            std::vector<CoarseLightingSample>().swap(
                coarseLightingSamples_);
        aaFallbackReason_ = VK_ENHANCED_AA_FALLBACK_NONE;
        frameAAStats_ = {};
        frameAAStats_.struct_size = sizeof(VoodkaEnhancedAAStatsV1);
        frameAAStats_.version = VK_ENHANCED_AA_STATS_VERSION_1;
        frameAAStats_.requested_mode = aaConfig_.mode;
        frameAAStats_.active_mode = activeAAMode_;
        frameTimingStats_ = {};
        frameTimingStats_.struct_size = sizeof(VoodkaEnhancedTimingStatsV1);
        frameTimingStats_.version = 1;
        frameGeometryProfile_ = {};
        frameGeometryProfile_.struct_size =
            sizeof(VoodkaEnhancedGeometryProfileV1);
        frameGeometryProfile_.version =
            VK_ENHANCED_GEOMETRY_PROFILE_VERSION_1;
        frameTileWorkProfile_ = {};
        frameTileWorkProfile_.struct_size =
            sizeof(VoodkaEnhancedTileWorkProfileV1);
        frameTileWorkProfile_.version = 1;
#if defined(VOODKA_REFERENCE_BUILD) || \
    defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
        frameTileRasterProfile_ = {};
        frameTileRasterProfile_.struct_size =
            sizeof(VoodkaEnhancedTileRasterProfileV1);
        frameTileRasterProfile_.version = 1;
#endif
        visibilityStats_ = {};
        visibilityStats_.struct_size = sizeof(VoodkaEnhancedVisibilityStatsV1);
        visibilityStats_.version = VK_ENHANCED_VISIBILITY_STATS_VERSION_1;
        frameGeometryProfile_.scene_transform_wall_ns =
            pendingSceneGeometryProfile_.scene_transform_wall_ns;
        frameGeometryProfile_.scene_sort_wall_ns =
            pendingSceneGeometryProfile_.scene_sort_wall_ns;
        frameGeometryProfile_.scene_projection_wall_ns =
            pendingSceneGeometryProfile_.scene_projection_wall_ns;
        frameGeometryProfile_.scene_transform_project_wall_ns =
            pendingSceneGeometryProfile_.scene_transform_project_wall_ns;
        pendingSceneGeometryProfile_ = {};
        hasLastRefinementStats_ = false;
        frameRefinementStats_ = {};
        frameRefinementStats_.struct_size =
            sizeof(VoodkaEnhancedRefinementStatsV1);
        frameRefinementStats_.version = 1;
        frameRefinementStats_.work_budget =
            activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE
                ? aaConfig_.refinement_budget : 0;

        const auto prepareStorage = [&](uint32_t scale) -> uint32_t {
            const size_t logicalPixels =
                static_cast<size_t>(frame->width) * frame->height;
            if (activeAAMode_ != VK_ENHANCED_AA_ADAPTIVE) {
                std::vector<uint8_t>().swap(adaptiveCandidateFlags_);
                std::vector<uint32_t>().swap(adaptiveCandidateCost_);
                std::vector<uint32_t>().swap(adaptiveCandidateMap_);
                std::vector<uint8_t>().swap(refinementColor_);
                std::vector<uint16_t>().swap(refinementWorkingColor_);
                std::vector<float>().swap(refinementDepth_);
            }
            const uint32_t width = frame->width * scale;
            const uint32_t height = frame->height * scale;
            const size_t pixels = static_cast<size_t>(width) * height;
            FrameStoragePlan storage = currentFrameStoragePlan();
            storage.color = std::max(storage.color, pixels);
            if (outputMode_ != VK_ENHANCED_OUTPUT_INDEXED)
                storage.workingColor = std::max(
                    storage.workingColor, pixels * 3u);
            if (outputMode_ == VK_ENHANCED_OUTPUT_RGBA8)
                storage.rgbaOutput = std::max(
                    storage.rgbaOutput,
                    static_cast<size_t>(frame->width) * frame->height * 4u);
            if (outputMode_ == VK_ENHANCED_OUTPUT_RGBA8)
                storage.expectedIndexedOutput = std::max(
                    storage.expectedIndexedOutput, logicalPixels);
            if (sceneLightingProfile_ ==
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW)
                storage.indexedFallbackSnapshot = std::max(
                    storage.indexedFallbackSnapshot, logicalPixels);
            if (postFilterMode_ == VK_ENHANCED_POST_FILTER_FXAA)
                storage.rgbaPostFilterScratch = std::max(
                    storage.rgbaPostFilterScratch,
                    static_cast<size_t>(frame->width) * frame->height * 4u);
            if ((statsEnabled_ &&
                 activeAAMode_ != VK_ENHANCED_AA_NONE) ||
                activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE)
                storage.coveragePixelFlags = std::max(
                    storage.coveragePixelFlags, logicalPixels);
            if (activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE) {
                const size_t maxRefinementPixels = std::min(
                    logicalPixels,
                    static_cast<size_t>(aaConfig_.refinement_budget) /
                        kAdaptiveRefinementSamples);
                storage.adaptiveCandidateFlags = std::max(
                    storage.adaptiveCandidateFlags, logicalPixels);
                storage.adaptiveCandidateCost = std::max(
                    storage.adaptiveCandidateCost, logicalPixels);
                storage.adaptiveCandidateMap = std::max(
                    storage.adaptiveCandidateMap, logicalPixels);
                storage.refinementColor = std::max(
                    storage.refinementColor,
                    maxRefinementPixels * kAdaptiveRefinementSamples);
                if (outputMode_ != VK_ENHANCED_OUTPUT_INDEXED)
                    storage.refinementWorkingColor = std::max(
                        storage.refinementWorkingColor,
                        maxRefinementPixels * kAdaptiveRefinementSamples * 3u);
            }
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
            if (testCaptureLightingSamples_)
                storage.lightingSampleCapture = std::max(
                    storage.lightingSampleCapture, pixels);
#endif
            if (!frameStorageWithinBudget(
                    storage, 0, &qualityRequiredStorageBytes_))
                return VK_ENHANCED_AA_FALLBACK_STORAGE_BUDGET;

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
            if (scale > 1 && activeAAMode_ != VK_ENHANCED_AA_NONE &&
                testFailNextAAAllocation_) {
                testFailNextAAAllocation_ = false;
                return VK_ENHANCED_AA_FALLBACK_ALLOCATION;
            }
#endif

            try {
                color_.resize(pixels);
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
                if (testCaptureLightingSamples_) {
                    testLightingSamples_.resize(pixels);
                    std::fill(testLightingSamples_.begin(),
                              testLightingSamples_.end(),
                              VoodkaEnhancedLightingSampleTestV1{});
                }
#endif
                if (outputMode_ == VK_ENHANCED_OUTPUT_INDEXED) {
                    workingColor_.clear();
                    rgbaOutput_.clear();
                } else {
                    workingColor_.resize(pixels * 3u);
                    if (outputMode_ == VK_ENHANCED_OUTPUT_RGBA8)
                        rgbaOutput_.resize(
                            static_cast<size_t>(frame->width) * frame->height * 4u);
                    else
                        rgbaOutput_.clear();
                    if (outputMode_ == VK_ENHANCED_OUTPUT_RGBA8)
                        expectedIndexedOutput_.resize(logicalPixels);
                    else
                        expectedIndexedOutput_.clear();
                }
                if (sceneLightingProfile_ ==
                    VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW)
                    indexedFallbackSnapshot_.resize(logicalPixels);
                else
                    indexedFallbackSnapshot_.clear();
                if (!options_.zbuffer)
                    depth_.clear();
                if (activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE) {
                    const size_t maxRefinementPixels = std::min(
                        logicalPixels,
                        static_cast<size_t>(aaConfig_.refinement_budget) /
                            kAdaptiveRefinementSamples);
                    adaptiveCandidateFlags_.assign(logicalPixels, 0);
                    adaptiveCandidateCost_.assign(logicalPixels, 0);
                    adaptiveCandidateMap_.assign(logicalPixels, 0);
                    refinementColor_.resize(
                        maxRefinementPixels * kAdaptiveRefinementSamples);
                    if (outputMode_ != VK_ENHANCED_OUTPUT_INDEXED)
                        refinementWorkingColor_.resize(
                            maxRefinementPixels * kAdaptiveRefinementSamples * 3u);
                    else
                        refinementWorkingColor_.clear();
                    if (!options_.zbuffer)
                        refinementDepth_.clear();
                }
                if ((statsEnabled_ &&
                     activeAAMode_ != VK_ENHANCED_AA_NONE) ||
                    activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE)
                    coveragePixelFlags_.assign(
                        logicalPixels, 0);
                else
                    coveragePixelFlags_.clear();
                prepared_.clear();
                lightingAttributes_.clear();
                triangleSetups_.clear();
                commands_.clear();
                lightingInputs_.clear();
            } catch (...) {
                return VK_ENHANCED_AA_FALLBACK_ALLOCATION;
            }
            if (!frameStorageWithinBudget(
                    currentFrameStoragePlan(), 0,
                    &qualityRequiredStorageBytes_))
                return VK_ENHANCED_AA_FALLBACK_STORAGE_BUDGET;
            width_ = width;
            height_ = height;
            pitch_ = width;
            return VK_ENHANCED_AA_FALLBACK_NONE;
        };

        const auto releaseRasterStorage = [&] {
            std::vector<uint8_t>().swap(color_);
            std::vector<uint16_t>().swap(workingColor_);
            std::vector<uint8_t>().swap(rgbaOutput_);
            std::vector<uint8_t>().swap(expectedIndexedOutput_);
            std::vector<float>().swap(depth_);
            std::vector<uint8_t>().swap(coveragePixelFlags_);
            std::vector<uint8_t>().swap(adaptiveCandidateFlags_);
            std::vector<uint32_t>().swap(adaptiveCandidateCost_);
            std::vector<uint32_t>().swap(adaptiveCandidateMap_);
            std::vector<uint8_t>().swap(refinementColor_);
            std::vector<uint16_t>().swap(refinementWorkingColor_);
            std::vector<float>().swap(refinementDepth_);
        };
        uint32_t storageFailure = prepareStorage(rasterScale_);
        if (storageFailure == VK_ENHANCED_AA_FALLBACK_STORAGE_BUDGET &&
            temporalHistoryCapacitySamples() != 0) {
            for (auto& history : temporalHistory_)
                std::vector<temporalLighting::HistoryPixel>().swap(history);
            std::vector<float>().swap(temporalShadowVisibility_);
            invalidateTemporalHistory();
            temporalMotionMapBound_ = false;
            qualityMemoryActions_ |=
                qualityController::kMemoryDisableTemporalHistory;
            qualityFallbackReason_ =
                VK_ENHANCED_QUALITY_FALLBACK_TEMPORAL_HISTORY;
            storageFailure = prepareStorage(rasterScale_);
        }
        if (storageFailure == VK_ENHANCED_AA_FALLBACK_STORAGE_BUDGET &&
            (gtaoSurfacePoints_.capacity() != 0 ||
             gtaoFactors_.capacity() != 0)) {
            std::vector<ambientOcclusion::GtaoSurfacePoint>().swap(
                gtaoSurfacePoints_);
            std::vector<uint8_t>().swap(gtaoFactors_);
            qualityMemoryActions_ |= qualityController::kMemoryDisableGtao;
            qualityFallbackReason_ = VK_ENHANCED_QUALITY_FALLBACK_GTAO;
            storageFailure = prepareStorage(rasterScale_);
        }
        if (storageFailure == VK_ENHANCED_AA_FALLBACK_STORAGE_BUDGET &&
            visibilitySamples_.capacity() != 0) {
            std::vector<VisibilitySample>().swap(visibilitySamples_);
            qualityMemoryActions_ |= qualityController::kMemoryForwardPlus;
            qualityFallbackReason_ =
                VK_ENHANCED_QUALITY_FALLBACK_VISIBILITY_BUFFER;
            storageFailure = prepareStorage(rasterScale_);
        }
        if (storageFailure != VK_ENHANCED_AA_FALLBACK_NONE &&
            activeAAMode_ != VK_ENHANCED_AA_NONE) {
            aaFallbackReason_ = storageFailure;
            qualityMemoryActions_ |= qualityController::kMemoryDisableAa;
            qualityFallbackReason_ =
                VK_ENHANCED_QUALITY_FALLBACK_OPTIONAL_STORAGE;
            activeAAMode_ = VK_ENHANCED_AA_NONE;
            rasterScale_ = options_.scale;
            releaseRasterStorage();
            storageFailure = prepareStorage(rasterScale_);
        }
        if (storageFailure != VK_ENHANCED_AA_FALLBACK_NONE &&
            rasterScale_ > 1) {
            qualityMemoryActions_ |=
                qualityController::kMemoryLowerRasterScale;
            qualityFallbackReason_ =
                VK_ENHANCED_QUALITY_FALLBACK_OPTIONAL_STORAGE;
            rasterScale_ = 1;
            releaseRasterStorage();
            storageFailure = prepareStorage(rasterScale_);
        }
        if (storageFailure != VK_ENHANCED_AA_FALLBACK_NONE) {
            qualityFallbackReason_ =
                storageFailure == VK_ENHANCED_AA_FALLBACK_STORAGE_BUDGET
                    ? VK_ENHANCED_QUALITY_FALLBACK_MANDATORY_STORAGE
                    : VK_ENHANCED_QUALITY_FALLBACK_ALLOCATION;
            if (storageFailure == VK_ENHANCED_AA_FALLBACK_STORAGE_BUDGET)
                qualityMandatoryStorageBytes_ =
                    qualityRequiredStorageBytes_;
            frameAAStats_.active_mode = activeAAMode_;
            frameAAStats_.fallback_reason = aaFallbackReason_ !=
                    VK_ENHANCED_AA_FALLBACK_NONE
                ? aaFallbackReason_ : storageFailure;
            frameAAStats_.fallback = 1;
            if (statsEnabled_) {
                lastAAStats_ = frameAAStats_;
                hasLastAAStats_ = true;
            }
            publishQualityControllerStats(0);
            return 0;
        }
        frameAAStats_.active_mode = activeAAMode_;

        frame_ = frame;
        worker_ = worker;
        paletteFallbackFrameContextValid_ = false;
        paletteFallbackWorkerContext_.frame = nullptr;
        additionalProbePixelBudget_ = additionalProbePixelBudget;
        const uint64_t targetAddress = frame->current_target
            ? frame->current_target : frame->backbuffer;
        backbuffer_ = targetBuffer ? targetBuffer
                                   : reinterpret_cast<uint8_t*>(
                                         static_cast<uintptr_t>(targetAddress));
        if (sceneLightingProfile_ ==
            VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW) {
            if (indexedFallbackSnapshot_.size() !=
                static_cast<size_t>(frame->width) * frame->height)
                return 0;
            for (uint32_t y = 0; y < frame->height; ++y)
                std::memcpy(indexedFallbackSnapshot_.data() +
                                static_cast<size_t>(y) * frame->width,
                            backbuffer_ + static_cast<size_t>(y) * frame->pitch,
                            frame->width);
        }
        std::array<uint8_t, 768> paletteSnapshot{};
        if (frame->palette) {
            std::memcpy(paletteSnapshot.data(),
                        reinterpret_cast<const void*>(frame->palette),
                        paletteSnapshot.size());
        } else {
            vk_get_palette(paletteSnapshot.data());
        }
        updatePaletteSnapshot(paletteSnapshot);
        framePaletteRgb6_ = paletteSnapshot;

        mipCache_.beginFrame();

        for (uint32_t y = 0; y < height_; ++y) {
            const uint32_t logicalY = y / rasterScale_;
            for (uint32_t x = 0; x < width_; ++x) {
                const uint32_t logicalX = x / rasterScale_;
                const size_t pixel = static_cast<size_t>(y) * pitch_ + x;
                const uint8_t index =
                    backbuffer_[static_cast<size_t>(logicalY) * frame->pitch + logicalX];
                color_[pixel] = index;
                if (!workingColor_.empty()) {
                    const size_t colorOffset = pixel * 3u;
                    for (uint32_t channel = 0; channel < 3; ++channel)
                        workingColor_[colorOffset + channel] =
                            static_cast<uint16_t>(paletteWorkingComponent(index, channel));
                }
            }
        }
        fallback_ = false;
        frameStats_ = {};
        frameDepthStats_ = {};
        frameDepthStatsV2_ = {};
        frameDepthStatsV2_.struct_size = sizeof(frameDepthStatsV2_);
        frameDepthStatsV2_.version = VK_ENHANCED_DEPTH_STATS_VERSION_2;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
        frameEwaStats_ = {};
#endif
        activeFrame_ = true;
        return 1;
    }

    // Command validation/collection boundary. Public ABI records and scene
    // profiles are checked here, then copied into immutable frame commands.
    bool rendererTiled() const {
        return options_.renderer == VK_ENHANCED_RENDERER_TILED;
    }

    int configureWater(const VoodkaWaterRuntimeConfigV1* config) {
        if (activeFrame_ || !config ||
            config->struct_size != VK_WATER_RUNTIME_CONFIG_V1_SIZE ||
            config->version != VK_WATER_RUNTIME_CONFIG_VERSION_1 ||
            (config->flags & ~(VK_WATER_RUNTIME_REFLECTION |
                               VK_WATER_RUNTIME_CAUSTICS |
                               VK_WATER_RUNTIME_UNDERWATER)) != 0 ||
            (config->fft_resolution != 0 && config->fft_resolution != 64 &&
             config->fft_resolution != 128))
            return 0;
        waterConfig_ = *config;
        return 1;
    }

    uint32_t waterConfig(VoodkaWaterRuntimeConfigV1* config) const {
        if (!config) return 0;
        *config = waterConfig_;
        return 1;
    }

    uint32_t submitWater(VoodkaRenderWorkerContext* worker,
                         const VoodkaWaterSurfaceCommandV1* command) {
        if (!activeFrame_ || worker != worker_ || !command ||
            options_.renderer != VK_ENHANCED_RENDERER_TILED)
            return 0;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
        if (testFailNextWater_) {
            testFailNextWater_ = false;
            fallbackAll();
            return 0;
        }
#endif
        const bool worldPatch = command->scene_id == VK_WATER_SCENE_P5 &&
                                command->domain_kind == VK_WATER_DOMAIN_WORLD_PATCH;
        const bool screenRect =
            (command->scene_id == VK_WATER_SCENE_P2 ||
             command->scene_id == VK_WATER_SCENE_P7) &&
            command->domain_kind == VK_WATER_DOMAIN_SCREEN_RECT;
        if (command->version != VK_WATER_TYPES_VERSION_1 ||
            command->struct_size != VK_WATER_COMMAND_V1_SIZE ||
            (!worldPatch && !screenRect) ||
            command->palette_epoch != paletteQuantizer_.paletteEpoch() ||
            !command->field || !command->source || !command->target ||
            command->clip_left >= command->clip_right ||
            command->clip_top >= command->clip_bottom ||
            command->clip_right > width_ / rasterScale_ ||
            command->clip_bottom > height_ / rasterScale_)
            return 0;
        waterCommands_.push_back(*command);
        waterSubmitted_ = true;
        return 1;
    }

    void submitTriangle(VoodkaRenderWorkerContext* worker,
                        const VoodkaRenderTriangle* exactTriangle,
                        const VoodkaRenderMaterial* material,
                        const VoodkaEnhancedTriangleInput* input) {
        if (!activeFrame_ || worker != worker_ || !exactTriangle ||
            !material || !input)
            return;

        Command command{};
        command.kind = PrimitiveKind::Triangle;
        command.input = *input;
        command.exactTriangle = *exactTriangle;
        command.material = *material;

        if (sceneFrameContractActive_) {
            const uint32_t materialIndex = exactTriangle->material_index;
            if (materialIndex >= sceneFrameContract_.frame.material_count ||
                (sceneFrameContract_.enhancedTextureMask &
                 (1u << materialIndex)) == 0) {
                fallbackAll();
                drawExact(command);
                return;
            }
            command.textureView =
                sceneFrameContract_.enhancedTextures[materialIndex];
            command.samplerState =
                sceneFrameContract_.enhancedSamplers[materialIndex];
        } else {
            VoodkaRenderTextureViewV1 resourceView{};
            if (!voodka::render::makeLegacyIndexedTextureViewV1(
                    material->texture0, 256u * 256u, 256u, 256u, 256u, 0,
                    paletteQuantizer_.paletteEpoch(), &resourceView) ||
                !voodka::render::toEnhancedTextureViewV1(
                    &resourceView, &command.textureView)) {
                fallbackAll();
                drawExact(command);
                return;
            }
            command.samplerState = defaultSamplerState();
        }
        submit(command);
    }

    void submitTriangleV3(
        VoodkaRenderWorkerContext* worker,
        const VoodkaRenderTriangle* exactTriangle,
        const VoodkaRenderMaterial* material,
        const VoodkaEnhancedTriangleInputV2* input) {
        submitTriangleV3WithLighting(worker, exactTriangle, material, input,
                                     nullptr, 1.0);
    }

    void submitLightingTriangleV1(
        VoodkaRenderWorkerContext* worker,
        const VoodkaRenderTriangle* exactTriangle,
        const VoodkaRenderMaterial* material,
        const VoodkaEnhancedTriangleInputV2* input,
        const VoodkaEnhancedLightingTriangleV1* lightingInput) {
        submitTriangleV3WithLighting(worker, exactTriangle, material, input,
                                     lightingInput, 1.0);
    }

    uint32_t setLightingOpaqueModeV1(
        VoodkaRenderWorkerContext* worker, uint32_t mode) {
        if (!activeFrame_ || worker != worker_ || lightingFrameActive_ ||
            !commands_.empty() || !lightingInputs_.empty() ||
            (mode != VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS &&
             mode != VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER))
            return 0;
        frameVisibilityBufferStats_.requestedMode = mode;
        requestedLightingOpaqueMode_ = qualityForceForwardPlus_
            ? VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS : mode;
        if (qualityForceForwardPlus_ &&
            mode == VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER) {
            frameVisibilityBufferStats_.fallbackReason =
                kVisibilityFallbackQuality;
        }
        return 1;
    }

    void discardShadowMapsForConfigurationChange() {
        shadowCacheValid_ = false;
        shadowMapActive_ = false;
        shadowViewCount_ = 0;
        shadowViews_ = {};
        shadowCasterKeys_.clear();
        std::vector<ShadowCasterKey>().swap(shadowCasterKeys_);
        std::vector<float>().swap(shadowDepth_);
    }

    uint32_t configureLightingShadowsV1(
        const VoodkaEnhancedShadowSettingsV1* settings) {
        if (activeFrame_ || !settings ||
            vk_enhanced_lighting_validate_shadow_settings_v1(settings) !=
                VK_ENHANCED_LIGHTING_VALID)
            return 0;
        VoodkaEnhancedShadowSettingsV2 settingsV2{};
        settingsV2.struct_size = sizeof(settingsV2);
        settingsV2.version = VK_ENHANCED_SHADOW_SETTINGS_VERSION_2;
        settingsV2.map_width = settings->map_width;
        settingsV2.map_height = settings->map_height;
        settingsV2.directional_cascade_count = 1;
        settingsV2.pcf_radius_texels = 0;
        settingsV2.cascade_split_lambda = 0.5f;
        settingsV2.cascade_overlap_fraction = 0.1f;
        settingsV2.directional_padding_m =
            settings->directional_padding_m;
        settingsV2.spot_near_m = settings->spot_near_m;
        const bool unchanged = !shadowUseDirectionalCascades_ &&
            configuredShadowSettings_.map_width == settingsV2.map_width &&
            configuredShadowSettings_.map_height == settingsV2.map_height &&
            configuredShadowSettings_.directional_cascade_count == 1 &&
            configuredShadowSettings_.pcf_radius_texels == 0 &&
            configuredShadowSettings_.cascade_split_lambda ==
                settingsV2.cascade_split_lambda &&
            configuredShadowSettings_.cascade_overlap_fraction ==
                settingsV2.cascade_overlap_fraction &&
            configuredShadowSettings_.directional_padding_m ==
                settingsV2.directional_padding_m &&
            configuredShadowSettings_.spot_near_m == settingsV2.spot_near_m;
        if (!unchanged) discardShadowMapsForConfigurationChange();
        shadowSettings_ = settingsV2;
        configuredShadowSettings_ = settingsV2;
        shadowUseDirectionalCascades_ = false;
        return 1;
    }

    uint32_t configureLightingShadowsV2(
        const VoodkaEnhancedShadowSettingsV2* settings) {
        if (activeFrame_ || !settings ||
            vk_enhanced_lighting_validate_shadow_settings_v2(settings) !=
                VK_ENHANCED_LIGHTING_VALID)
            return 0;
        if (!shadowUseDirectionalCascades_ ||
            configuredShadowSettings_.map_width != settings->map_width ||
            configuredShadowSettings_.map_height != settings->map_height ||
            configuredShadowSettings_.directional_cascade_count !=
                settings->directional_cascade_count ||
            configuredShadowSettings_.pcf_radius_texels !=
                settings->pcf_radius_texels ||
            configuredShadowSettings_.cascade_split_lambda !=
                settings->cascade_split_lambda ||
            configuredShadowSettings_.cascade_overlap_fraction !=
                settings->cascade_overlap_fraction ||
            configuredShadowSettings_.directional_padding_m !=
                settings->directional_padding_m ||
            configuredShadowSettings_.spot_near_m != settings->spot_near_m)
            discardShadowMapsForConfigurationChange();
        shadowSettings_ = *settings;
        configuredShadowSettings_ = *settings;
        shadowUseDirectionalCascades_ = true;
        return 1;
    }

    uint32_t configureLightingRayShadowsV1(
        const VoodkaEnhancedRayShadowSettingsV1* settings) {
        if (activeFrame_ || !settings ||
            vk_enhanced_lighting_validate_ray_shadow_settings_v1(settings) !=
                VK_ENHANCED_LIGHTING_VALID)
            return 0;
        rayShadowSettings_ = *settings;
        configuredRayShadowSettings_ = *settings;
        return 1;
    }

    uint32_t lightingFrameActiveV1(
        VoodkaRenderWorkerContext* worker) const {
        return activeFrame_ && worker == worker_ && lightingFrameActive_
            ? 1u : 0u;
    }

    uint32_t getP2CameraPositionWorldMetersV1(
        VoodkaRenderWorkerContext* worker, float worldPositionMeters[3]) const {
        if (!sceneFrameContractActive_ ||
            sceneFrameContract_.profile.scene_id != VK_RENDER_SCENE_P2)
            return 0;
        return getVrWorldCameraPositionWorldMetersV1(
            worker, worldPositionMeters);
    }

    uint32_t getVrWorldCameraPositionWorldMetersV1(
        VoodkaRenderWorkerContext* worker, float worldPositionMeters[3]) const {
        if (!worldPositionMeters || !activeFrame_ || worker != worker_ ||
            !worker->frame || worker->frame != frame_ ||
            !sceneFrameContractActive_ ||
            (sceneFrameContract_.profile.scene_id != VK_RENDER_SCENE_P2 &&
             sceneFrameContract_.profile.scene_id != VK_RENDER_SCENE_P5))
            return 0;
        std::array<float, 3> converted{};
        const double unitsPerMeter =
            static_cast<double>(
                VK_ENHANCED_VR_WORLD_SOURCE_UNITS_PER_METER);
        for (size_t axis = 0; axis < converted.size(); ++axis) {
            const double meters =
                static_cast<double>(worker->frame->camera_position[axis]) /
                unitsPerMeter;
            if (!std::isfinite(meters) ||
                std::abs(meters) > std::numeric_limits<float>::max())
                return 0;
            converted[axis] = static_cast<float>(meters);
        }
        std::copy(converted.begin(), converted.end(), worldPositionMeters);
        return 1;
    }

    uint32_t setLightingFrameV1(
        VoodkaRenderWorkerContext* worker,
        const VoodkaEnhancedLightingFrameV1* frame,
        const VoodkaEnhancedLightingResolveV1* resolve) {
        if (!activeFrame_ || worker != worker_ || !frame || !resolve ||
            !commands_.empty() || !lightingInputs_.empty() ||
            vk_enhanced_lighting_validate_frame_v1(frame) !=
                VK_ENHANCED_LIGHTING_VALID ||
            vk_enhanced_lighting_validate_resolve_v1(resolve) !=
                VK_ENHANCED_LIGHTING_VALID ||
            options_.color_space != VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT ||
            frame->material_count == 0 || frame->light_count == 0)
            return 0;
        if (lightingGtaoSettings_.enabled != 0 &&
            (requestedLightingOpaqueMode_ !=
                 VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER ||
             !visibilityBufferRasterConfigurationSupported() ||
             width_ != frame_->width || height_ != frame_->height ||
             cameraProjection_.focalX == 0.0 ||
             cameraProjection_.focalY == 0.0 ||
             !std::isfinite(cameraProjection_.focalX) ||
             !std::isfinite(cameraProjection_.focalY)))
            return 0;
        for (uint32_t material = 0; material < frame->material_count;
             ++material) {
            if (frame->materials[material].alpha_mode !=
                VK_ENHANCED_LIGHTING_ALPHA_OPAQUE)
                return 0;
        }
        uint32_t selectedShadowLight = kNoLightingInput;
        bool selectedShadowUsesBvh = false;
        bool hasRectangleLight = false;
        for (uint32_t light = 0; light < frame->light_count; ++light) {
            const uint32_t type = frame->lights[light].type;
            hasRectangleLight |=
                type == VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE;
            if (frame->lights[light].casts_shadow != 0) {
                const bool mapShadow =
                    type == VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL ||
                    type == VK_ENHANCED_LIGHTING_LIGHT_SPOT;
                const bool bvhShadow =
                    rayShadowSettings_.enabled != 0 &&
                    (type == VK_ENHANCED_LIGHTING_LIGHT_POINT ||
                     type == VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE);
                if (selectedShadowLight != kNoLightingInput ||
                    (!mapShadow && !bvhShadow)) {
                    return 0;
                }
                if (type == VK_ENHANCED_LIGHTING_LIGHT_SPOT &&
                    (!(frame->lights[light].outer_cone_cos > 0.0f) ||
                     !(frame->lights[light].outer_cone_cos < 1.0f) ||
                     (frame->lights[light].range_m > 0.0f &&
                      !(frame->lights[light].range_m >
                        shadowSettings_.spot_near_m))))
                    return 0;
                selectedShadowLight = light;
                selectedShadowUsesBvh = bvhShadow;
            }
            if ((type != VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE &&
                 type != VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL &&
                 type != VK_ENHANCED_LIGHTING_LIGHT_POINT &&
                 type != VK_ENHANCED_LIGHTING_LIGHT_SPOT &&
                 type != VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE))
                return 0;
        }

        const size_t sampleCount = static_cast<size_t>(width_) * height_;
        if (width_ == 0 || height_ == 0 ||
            sampleCount / width_ != height_)
            return 0;
        size_t coarseLightingSampleCount = 0;
        if (qualityLowerLightingRateActive_) {
            const size_t coarseWidth =
                width_ / kCoarseLightingGroupWidth +
                (width_ % kCoarseLightingGroupWidth != 0);
            const size_t coarseHeight =
                height_ / kCoarseLightingGroupWidth +
                (height_ % kCoarseLightingGroupWidth != 0);
            if (coarseHeight == 0 ||
                coarseWidth > std::numeric_limits<size_t>::max() /
                                  coarseHeight)
                return 0;
            coarseLightingSampleCount = coarseWidth * coarseHeight;
        }
        const bool visibilityRasterSupported =
            visibilityBufferRasterConfigurationSupported();
        bool temporalHistoryRequired =
            temporalLightingSettings_.enabled != 0 &&
            requestedLightingOpaqueMode_ ==
                VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER &&
            visibilityRasterSupported &&
            activeAAMode_ == VK_ENHANCED_AA_NONE && rasterScale_ == 1 &&
            width_ == frame_->width && height_ == frame_->height;
        const bool temporalShadowVisibilityRequired =
            temporalHistoryRequired &&
            selectedShadowLight != kNoLightingInput &&
            frame->lights[selectedShadowLight].type !=
                VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE;
        if (!temporalShadowVisibilityRequired &&
            !temporalShadowVisibility_.empty())
            std::vector<float>().swap(temporalShadowVisibility_);
        size_t temporalHistorySampleCount = 0;
        if (temporalHistoryRequired) {
            if (sampleCount > std::numeric_limits<size_t>::max() / 2u)
                return 0;
            temporalHistorySampleCount = sampleCount * 2u;
        }
        size_t refinementCount = 0;
        if (activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE) {
            const size_t logicalPixels =
                static_cast<size_t>(frame_->width) * frame_->height;
            const size_t refinementPixels = std::min(
                logicalPixels,
                static_cast<size_t>(aaConfig_.refinement_budget) /
                    kAdaptiveRefinementSamples);
            refinementCount = refinementPixels * kAdaptiveRefinementSamples;
        }

        FrameStoragePlan storage = currentFrameStoragePlan();
        storage.lightingMaterials = std::max<size_t>(
            storage.lightingMaterials, frame->material_count);
        storage.lightingSurfaceMaps = std::max<size_t>(
            storage.lightingSurfaceMaps, frame->material_count);
        storage.lightingOcclusionMaps = std::max<size_t>(
            storage.lightingOcclusionMaps, frame->material_count);
        storage.lightingPreparedMaterials = std::max<size_t>(
            storage.lightingPreparedMaterials, frame->material_count);
        storage.lightingLights = std::max<size_t>(
            storage.lightingLights, frame->light_count);
        storage.lightingPreparedLights = std::max<size_t>(
            storage.lightingPreparedLights, frame->light_count);
        storage.lightingHdrSamples = std::max(
            storage.lightingHdrSamples, sampleCount);
        storage.coarseLightingSamples = std::max(
            storage.coarseLightingSamples, coarseLightingSampleCount);
        storage.temporalHistorySamples = std::max(
            storage.temporalHistorySamples, temporalHistorySampleCount);
        storage.temporalShadowVisibilitySamples = std::max(
            storage.temporalShadowVisibilitySamples,
            temporalShadowVisibilityRequired ? sampleCount : 0u);
        size_t shadowSampleCount = 0;
        uint32_t shadowMapCount = 0;
        if (selectedShadowLight != kNoLightingInput &&
            !selectedShadowUsesBvh) {
            const size_t mapWidth = shadowSettings_.map_width;
            const size_t mapHeight = shadowSettings_.map_height;
            if (mapWidth == 0 || mapHeight == 0 ||
                mapWidth > std::numeric_limits<size_t>::max() / mapHeight)
                return 0;
            shadowMapCount =
                shadowUseDirectionalCascades_ &&
                        frame->lights[selectedShadowLight].type ==
                            VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL
                    ? shadowSettings_.directional_cascade_count
                    : 1u;
            const size_t samplesPerMap = mapWidth * mapHeight;
            if (shadowMapCount == 0 ||
                samplesPerMap > std::numeric_limits<size_t>::max() /
                                    shadowMapCount)
                return 0;
            shadowSampleCount = samplesPerMap * shadowMapCount;
            storage.shadowDepthSamples = std::max(
                storage.shadowDepthSamples, shadowSampleCount);
        }
        storage.refinementHdrSamples = std::max(
            storage.refinementHdrSamples, refinementCount);
        if (requestedLightingOpaqueMode_ ==
                VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER &&
            visibilityRasterSupported)
            storage.visibilitySamples = std::max(
                storage.visibilitySamples, sampleCount);
        size_t gtaoHalfSampleCount = 0;
        if (lightingGtaoSettings_.enabled != 0) {
            const size_t halfWidth = width_ / 2u + width_ % 2u;
            const size_t halfHeight = height_ / 2u + height_ % 2u;
            if (halfHeight == 0 ||
                halfWidth > std::numeric_limits<size_t>::max() / halfHeight)
                return 0;
            gtaoHalfSampleCount = halfWidth * halfHeight;
            storage.gtaoSurfacePoints = std::max(
                storage.gtaoSurfacePoints, gtaoHalfSampleCount);
            storage.gtaoFactors = std::max(
                storage.gtaoFactors, gtaoHalfSampleCount);
        }
        std::array<qualityController::MemoryCandidate,
                   qualityController::kMaximumMemoryCandidates>
            memoryCandidates{};
        size_t memoryCandidateCount = 1;
        uint32_t memoryActionMask = 0;
        if (!frameStorageBytesForPlan(storage,
                                      memoryCandidates[0].total_bytes))
            return 0;

        FrameStoragePlan memoryPlan = storage;
        const bool temporalStoragePresent =
            temporalHistoryRequired || storage.temporalHistorySamples != 0;
        if (temporalStoragePresent) {
            memoryActionMask |=
                qualityController::kMemoryDisableTemporalHistory;
            memoryPlan.temporalHistorySamples = 0;
            memoryPlan.temporalShadowVisibilitySamples = 0;
            memoryCandidates[memoryCandidateCount++] = {
                0, memoryActionMask, 0};
            if (!frameStorageBytesForPlan(
                    memoryPlan,
                    memoryCandidates[memoryCandidateCount - 1u].total_bytes))
                return 0;
        }

        const bool gtaoStoragePresent =
            lightingGtaoSettings_.enabled != 0 ||
            memoryPlan.gtaoSurfacePoints != 0 ||
            memoryPlan.gtaoFactors != 0;
        if (gtaoStoragePresent) {
            memoryActionMask |= qualityController::kMemoryDisableGtao;
            memoryPlan.gtaoSurfacePoints = 0;
            memoryPlan.gtaoFactors = 0;
            memoryCandidates[memoryCandidateCount++] = {
                0, memoryActionMask, 0};
            if (!frameStorageBytesForPlan(
                    memoryPlan,
                    memoryCandidates[memoryCandidateCount - 1u].total_bytes))
                return 0;
        }

        const bool visibilityStoragePresent =
            requestedLightingOpaqueMode_ ==
                VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER ||
            memoryPlan.visibilitySamples != 0;
        if (visibilityStoragePresent) {
            memoryActionMask |= qualityController::kMemoryForwardPlus;
            memoryPlan.visibilitySamples = 0;
            memoryCandidates[memoryCandidateCount++] = {
                0, memoryActionMask, 0};
            if (!frameStorageBytesForPlan(
                    memoryPlan,
                    memoryCandidates[memoryCandidateCount - 1u].total_bytes))
                return 0;
        }

        if (qualityLowerLightingRateActive_ &&
            memoryPlan.coarseLightingSamples != 0) {
            memoryActionMask |=
                qualityController::kMemoryDisableLightingRate;
            memoryPlan.coarseLightingSamples = 0;
            memoryCandidates[memoryCandidateCount++] = {
                0, memoryActionMask, 0};
            if (!frameStorageBytesForPlan(
                    memoryPlan,
                    memoryCandidates[memoryCandidateCount - 1u].total_bytes))
                return 0;
        }

        const uint64_t mandatoryBytes =
            memoryCandidates[memoryCandidateCount - 1u].total_bytes;
        qualityMandatoryStorageBytes_ = mandatoryBytes;
        qualityMemoryBudgetBytes_ = frameMemoryBudgetBytes();
        qualityController::MemorySelection memorySelection{};
        const qualityController::MemoryResult memoryResult =
            qualityController::selectMemoryCandidate(
                memoryCandidates.data(), memoryCandidateCount,
                mandatoryBytes, qualityMemoryBudgetBytes_, memorySelection);
        if (memoryResult != qualityController::MemoryResult::Selected) {
            qualityRequiredStorageBytes_ =
                memoryCandidates[0].total_bytes;
            qualityFallbackReason_ =
                memoryResult ==
                        qualityController::MemoryResult::MandatoryExceedsBudget
                    ? VK_ENHANCED_QUALITY_FALLBACK_MANDATORY_STORAGE
                    : VK_ENHANCED_QUALITY_FALLBACK_OPTIONAL_STORAGE;
            return 0;
        }

        qualityMemoryActions_ |= memorySelection.action_mask;
        qualityRequiredStorageBytes_ = memorySelection.required_bytes;
        if ((memorySelection.action_mask &
             qualityController::kMemoryDisableTemporalHistory) != 0) {
            temporalHistoryRequired = false;
            temporalHistorySampleCount = 0;
            storage.temporalHistorySamples = 0;
            storage.temporalShadowVisibilitySamples = 0;
            for (auto& history : temporalHistory_)
                std::vector<temporalLighting::HistoryPixel>().swap(history);
            std::vector<float>().swap(temporalShadowVisibility_);
            invalidateTemporalHistory();
            temporalMotionMapBound_ = false;
            qualityFallbackReason_ =
                VK_ENHANCED_QUALITY_FALLBACK_TEMPORAL_HISTORY;
        }
        if ((memorySelection.action_mask &
             qualityController::kMemoryDisableGtao) != 0) {
            lightingGtaoSettings_.enabled = 0;
            gtaoHalfSampleCount = 0;
            storage.gtaoSurfacePoints = 0;
            storage.gtaoFactors = 0;
            std::vector<ambientOcclusion::GtaoSurfacePoint>().swap(
                gtaoSurfacePoints_);
            std::vector<uint8_t>().swap(gtaoFactors_);
            qualityFallbackReason_ = VK_ENHANCED_QUALITY_FALLBACK_GTAO;
        }
        if ((memorySelection.action_mask &
             qualityController::kMemoryForwardPlus) != 0) {
            requestedLightingOpaqueMode_ =
                VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS;
            storage.visibilitySamples = 0;
            std::vector<VisibilitySample>().swap(visibilitySamples_);
            frameVisibilityBufferStats_.fallbackReason =
                kVisibilityFallbackStorage;
            qualityFallbackReason_ =
                VK_ENHANCED_QUALITY_FALLBACK_VISIBILITY_BUFFER;
        }
        if ((memorySelection.action_mask &
             qualityController::kMemoryDisableLightingRate) != 0) {
            qualityLowerLightingRateActive_ = false;
            storage.coarseLightingSamples = 0;
            std::vector<CoarseLightingSample>().swap(
                coarseLightingSamples_);
            qualityFallbackReason_ =
                VK_ENHANCED_QUALITY_FALLBACK_LIGHTING_RATE_STORAGE;
        }
        storage.temporalHistorySamples = temporalHistoryRequired
            ? std::max(storage.temporalHistorySamples,
                       temporalHistorySampleCount)
            : 0;
        storage.gtaoSurfacePoints = gtaoHalfSampleCount;
        storage.gtaoFactors = gtaoHalfSampleCount;
        if (requestedLightingOpaqueMode_ !=
                VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER ||
            !visibilityRasterSupported)
            storage.visibilitySamples = 0;
        if (!frameStorageWithinBudget(
                storage, 0, &qualityRequiredStorageBytes_))
            return 0;

        try {
            lightingMaterials_.assign(
                frame->materials, frame->materials + frame->material_count);
            lightingSurfaceMaps_.assign(frame->material_count, {});
            lightingOcclusionMaps_.assign(frame->material_count, {});
            lightingPreparedMaterials_.resize(frame->material_count);
            for (uint32_t materialIndex = 0;
                 materialIndex < frame->material_count; ++materialIndex) {
                const VoodkaEnhancedLightingMaterialV1& source =
                    lightingMaterials_[materialIndex];
                const lightingMath::BrdfMaterial brdfMaterial{
                    {source.base_color_linear_rgba[0],
                     source.base_color_linear_rgba[1],
                     source.base_color_linear_rgba[2]},
                    source.metallic_factor,
                    source.roughness_factor,
                    source.index_of_refraction};
                if (lightingMath::prepareCookTorranceGgx(
                        brdfMaterial,
                        lightingPreparedMaterials_[materialIndex]) !=
                    lightingMath::MathResult::Success) {
                    lightingPreparedMaterials_.clear();
                    lightingMaterials_.clear();
                    lightingSurfaceMaps_.clear();
                    return 0;
                }
            }
            lightingLights_.assign(frame->lights,
                                   frame->lights + frame->light_count);
            lightingRateLightsEligible_ = true;
            for (const VoodkaEnhancedLightingLightV1& light :
                 lightingLights_)
                if (light.casts_shadow != 0 ||
                    light.type == VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE) {
                    lightingRateLightsEligible_ = false;
                    break;
                }
            lightingPreparedLights_.resize(frame->light_count);
            for (uint32_t lightIndex = 0;
                 lightIndex < frame->light_count; ++lightIndex) {
                const VoodkaEnhancedLightingLightV1& source =
                    lightingLights_[lightIndex];
                PreparedLightingLight& prepared =
                    lightingPreparedLights_[lightIndex];
                prepared.cameraCoincidentPoint =
                    source.type == VK_ENHANCED_LIGHTING_LIGHT_POINT &&
                    source.position_world_m[0] ==
                        resolve->camera_position_world_m[0] &&
                    source.position_world_m[1] ==
                        resolve->camera_position_world_m[1] &&
                    source.position_world_m[2] ==
                        resolve->camera_position_world_m[2];
                if (source.type == VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE) {
                    prepared.rectangle = {
                        {source.position_world_m[0],
                         source.position_world_m[1],
                         source.position_world_m[2]},
                        {source.axis_u_world[0], source.axis_u_world[1],
                         source.axis_u_world[2]},
                        {source.axis_v_world[0], source.axis_v_world[1],
                         source.axis_v_world[2]},
                        source.area_size_m[0], source.area_size_m[1],
                        {static_cast<double>(source.radiometric_value) *
                             source.color_linear_rgb[0],
                         static_cast<double>(source.radiometric_value) *
                             source.color_linear_rgb[1],
                         static_cast<double>(source.radiometric_value) *
                             source.color_linear_rgb[2]}};
                    continue;
                }
                if (source.type != VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL)
                    continue;
                if (lightingMath::makeUnitDirection(
                        {-source.direction_world[0],
                         -source.direction_world[1],
                         -source.direction_world[2]},
                        lightingPreparedLights_[lightIndex].incomingDirection) !=
                    lightingMath::MathResult::Success) {
                    lightingPreparedLights_.clear();
                    lightingMaterials_.clear();
                    lightingSurfaceMaps_.clear();
                    lightingPreparedMaterials_.clear();
                    lightingLights_.clear();
                    return 0;
                }
            }
            if (hasRectangleLight)
                lightingMath::prewarmGgxLtcTable();
            lightingHdrSamples_.resize(sampleCount);
            if (qualityLowerLightingRateActive_)
                coarseLightingSamples_.resize(coarseLightingSampleCount);
            else
                coarseLightingSamples_.clear();
            refinementHdrSamples_.resize(refinementCount);
            if (temporalHistoryRequired) {
                temporalHistory_[0].resize(sampleCount);
                temporalHistory_[1].resize(sampleCount);
                if (temporalShadowVisibilityRequired)
                    temporalShadowVisibility_.resize(sampleCount, 1.0f);
            }
            if (requestedLightingOpaqueMode_ ==
                    VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER &&
                visibilityRasterSupported)
                visibilitySamples_.resize(sampleCount);
            if (gtaoHalfSampleCount != 0) {
                gtaoSurfacePoints_.resize(gtaoHalfSampleCount);
                gtaoFactors_.resize(gtaoHalfSampleCount);
            } else {
                gtaoSurfacePoints_.clear();
                gtaoFactors_.clear();
            }
            if (shadowSampleCount != 0)
                shadowDepth_.resize(shadowSampleCount);
        } catch (...) {
            lightingMaterials_.clear();
            lightingSurfaceMaps_.clear();
            lightingPreparedMaterials_.clear();
            lightingLights_.clear();
            lightingPreparedLights_.clear();
            lightingHdrSamples_.clear();
            coarseLightingSamples_.clear();
            refinementHdrSamples_.clear();
            if (temporalHistoryRequired) {
                for (auto& buffer : temporalHistory_)
                    std::vector<temporalLighting::HistoryPixel>().swap(buffer);
                invalidateTemporalHistory();
            }
            return 0;
        }
        if (!frameStorageWithinBudget(currentFrameStoragePlan())) {
            lightingMaterials_.clear();
            lightingSurfaceMaps_.clear();
            lightingPreparedMaterials_.clear();
            lightingLights_.clear();
            lightingPreparedLights_.clear();
            lightingHdrSamples_.clear();
            coarseLightingSamples_.clear();
            refinementHdrSamples_.clear();
            if (temporalHistoryRequired) {
                for (auto& buffer : temporalHistory_)
                    std::vector<temporalLighting::HistoryPixel>().swap(buffer);
                invalidateTemporalHistory();
            }
            return 0;
        }

        if (++lightingSampleGeneration_ == 0) {
            for (LightingHdrSample& sample : lightingHdrSamples_)
                sample.generation = 0;
            for (CoarseLightingSample& sample : coarseLightingSamples_)
                sample.generation = 0;
            for (LightingHdrSample& sample : refinementHdrSamples_)
                sample.generation = 0;
            if (screenRollLightingHistory_.configured())
                screenRollLightingHistory_.reset();
            lightingSampleGeneration_ = 1;
        }
        lightingFrame_ = *frame;
        lightingFrame_.materials = lightingMaterials_.data();
        lightingFrame_.materials_byte_length =
            lightingMaterials_.size() * sizeof(lightingMaterials_[0]);
        lightingFrame_.lights = lightingLights_.data();
        lightingFrame_.lights_byte_length =
            lightingLights_.size() * sizeof(lightingLights_[0]);
        lightingResolve_ = *resolve;
        ensureToneMapResolveTable(lightingResolve_.tone_map);
        lightingEnvironmentFlags_ = 0;
        lightingEnvironmentMipCount_ = 0;
        lightingEnvironmentBound_ = false;
        lightingDiffuseSh9_ = {};
        lightingOcclusionMapsBound_ = false;
        gtaoSettings_ = {
            lightingGtaoSettings_.radius_m,
            lightingGtaoSettings_.intensity,
            lightingGtaoSettings_.bias_m,
            lightingGtaoSettings_.depth_sigma_m,
            lightingGtaoSettings_.normal_power,
            std::abs(cameraProjection_.focalX),
            std::abs(cameraProjection_.focalY),
            lightingGtaoSettings_.sample_count};
        shadowLightIndex_ = selectedShadowLight;
        rayShadowLightActive_ = selectedShadowUsesBvh;
        rayShadowReady_ = false;
        shadowMapActive_ = false;
        frameShadowMapStats_ = {};
        frameRayShadowStats_ = {};
        frameRayShadowStats_.struct_size =
            sizeof(frameRayShadowStats_);
        frameRayShadowStats_.version =
            VK_ENHANCED_RAY_SHADOW_STATS_TEST_VERSION_1;
        frameRayShadowStats_.enabled = selectedShadowUsesBvh ? 1u : 0u;
        frameRayShadowStats_.maximum_rays_per_tile =
            selectedShadowUsesBvh
                ? rayShadowSettings_.maximum_rays_per_tile : 0u;
        if (selectedShadowLight != kNoLightingInput &&
            !selectedShadowUsesBvh) {
            frameShadowMapStats_.mapWidth = shadowSettings_.map_width;
            frameShadowMapStats_.mapHeight = shadowSettings_.map_height;
            frameShadowMapStats_.shadowEnabled = 1;
            frameShadowMapStats_.cascadeCount = shadowMapCount;
            frameShadowMapStats_.pcfRadiusTexels =
                shadowSettings_.pcf_radius_texels;
            frameShadowMapStats_.mapBytes =
                static_cast<uint64_t>(shadowSampleCount) * sizeof(float);
        }
        shadowPcfTapCount_.store(0, std::memory_order_relaxed);
        shadowCascadeBlendCount_.store(0, std::memory_order_relaxed);
        lightingFailure_.store(false, std::memory_order_relaxed);
        lightingFrameActive_ = true;
        return 1;
    }

    uint32_t setLightingEnvironmentV1(
        VoodkaRenderWorkerContext* worker,
        const VoodkaEnhancedLightingEnvironmentV1* environment) {
        if (!activeFrame_ || worker != worker_ || !lightingFrameActive_ ||
            !commands_.empty() || !lightingInputs_.empty() ||
            !environment ||
            vk_enhanced_lighting_validate_environment_v1(environment) !=
                VK_ENHANCED_LIGHTING_VALID)
            return 0;

        std::array<lightingMath::Rgbd, 9> coefficients{};
        std::array<environmentLighting::Rgb32fEnvironmentView,
                   VK_ENHANCED_LIGHTING_ENVIRONMENT_MAX_MIPS> mipViews{};
        std::array<double, VK_ENHANCED_LIGHTING_ENVIRONMENT_MAX_MIPS>
            roughnessValues{};
        for (size_t coefficient = 0; coefficient < coefficients.size();
             ++coefficient) {
            coefficients[coefficient] = {
                environment->diffuse_radiance_sh9_rgb[coefficient][0],
                environment->diffuse_radiance_sh9_rgb[coefficient][1],
                environment->diffuse_radiance_sh9_rgb[coefficient][2]};
        }
        for (uint32_t mip = 0; mip < environment->specular_mip_count; ++mip) {
            const VoodkaEnhancedLightingEnvironmentMipV1& source =
                environment->specular_mips[mip];
            mipViews[mip] = {
                source.pixels, source.byte_length, source.width,
                source.height, source.row_stride_bytes};
            roughnessValues[mip] = source.perceptual_roughness;
        }

        if ((environment->flags &
             VK_ENHANCED_LIGHTING_ENVIRONMENT_SPECULAR_GGX) != 0)
            environmentLighting::prewarmGgxSplitSumTable();

        lightingDiffuseSh9_ = coefficients;
        lightingEnvironmentMips_ = mipViews;
        lightingEnvironmentRoughness_ = roughnessValues;
        lightingEnvironmentMipCount_ = environment->specular_mip_count;
        lightingEnvironmentFlags_ = environment->flags;
        lightingEnvironmentBound_ = true;
        return 1;
    }

    uint32_t setLightingOcclusionMapsV1(
        VoodkaRenderWorkerContext* worker,
        const VoodkaEnhancedLightingOcclusionMapV1* maps,
        uint32_t mapCount) {
        if (!activeFrame_ || worker != worker_ || !lightingFrameActive_ ||
            !commands_.empty() || !lightingInputs_.empty() ||
            (mapCount != 0 && !maps) ||
            mapCount > lightingMaterials_.size() ||
            lightingOcclusionMaps_.size() != lightingMaterials_.size())
            return 0;

        for (uint32_t index = 0; index < mapCount; ++index) {
            if (vk_enhanced_lighting_validate_occlusion_map_v1(&maps[index]) !=
                VK_ENHANCED_LIGHTING_VALID)
                return 0;
            const uint64_t stableId = maps[index].material_stable_id;
            const bool materialFound = std::any_of(
                lightingMaterials_.begin(), lightingMaterials_.end(),
                [stableId](const VoodkaEnhancedLightingMaterialV1& material) {
                    return material.stable_id == stableId;
                });
            if (!materialFound) return 0;
            for (uint32_t previous = 0; previous < index; ++previous) {
                if (maps[previous].material_stable_id == stableId) return 0;
            }
        }

        const auto convertTexture = [](
            const VoodkaEnhancedDataTextureViewV1& texture) {
            lightingMath::LinearDataTextureView result{};
            result.pixels = texture.pixels;
            result.byte_length = texture.byte_length;
            result.width = texture.width;
            result.height = texture.height;
            result.row_stride_bytes = texture.row_stride_bytes;
            result.format = static_cast<lightingMath::DataTextureFormat>(
                texture.format);
            result.wrap_u = static_cast<lightingMath::DataTextureWrap>(
                texture.wrap_u);
            result.wrap_v = static_cast<lightingMath::DataTextureWrap>(
                texture.wrap_v);
            result.filter = static_cast<lightingMath::DataTextureFilter>(
                texture.filter);
            return result;
        };
        std::fill(lightingOcclusionMaps_.begin(), lightingOcclusionMaps_.end(),
                  lightingMath::OcclusionMapBinding{});
        for (uint32_t mapIndex = 0; mapIndex < mapCount; ++mapIndex) {
            const VoodkaEnhancedLightingOcclusionMapV1& source = maps[mapIndex];
            size_t materialIndex = 0;
            while (materialIndex < lightingMaterials_.size() &&
                   lightingMaterials_[materialIndex].stable_id !=
                       source.material_stable_id)
                ++materialIndex;
            if (materialIndex >= lightingOcclusionMaps_.size()) return 0;
            lightingOcclusionMaps_[materialIndex] = {
                convertTexture(source.texture), source.strength};
        }
        lightingOcclusionMapsBound_ = true;
        return 1;
    }

    uint32_t configureLightingGtaoV1(
        const VoodkaEnhancedLightingGtaoSettingsV1* settings) {
        if (activeFrame_ || !settings ||
            vk_enhanced_lighting_validate_gtao_settings_v1(settings) !=
                VK_ENHANCED_LIGHTING_VALID)
            return 0;
        lightingGtaoSettings_ = *settings;
        configuredGtaoSettings_ = *settings;
        return 1;
    }

    uint32_t configureTemporalLightingV1(
        const VoodkaEnhancedTemporalLightingSettingsV1* settings) {
        if (activeFrame_ || !settings ||
            vk_enhanced_lighting_validate_temporal_settings_v1(settings) !=
                VK_ENHANCED_LIGHTING_VALID)
            return 0;
        const bool unchanged =
            temporalLightingSettings_.enabled == settings->enabled &&
            temporalLightingSettings_.maximum_history_length ==
                settings->maximum_history_length &&
            temporalLightingSettings_.maximum_history_weight ==
                settings->maximum_history_weight &&
            temporalLightingSettings_.absolute_depth_tolerance_m ==
                settings->absolute_depth_tolerance_m &&
            temporalLightingSettings_.relative_depth_tolerance ==
                settings->relative_depth_tolerance &&
            temporalLightingSettings_.minimum_normal_dot ==
                settings->minimum_normal_dot &&
            temporalLightingSettings_.maximum_motion_pixels ==
                settings->maximum_motion_pixels;
        if (unchanged) return 1;
        temporalLightingSettings_ = *settings;
        temporalMotionMapBound_ = false;
        temporalMotionMap_ = {};
        invalidateTemporalHistory();
        if (settings->enabled == 0) {
            for (auto& buffer : temporalHistory_)
                std::vector<temporalLighting::HistoryPixel>().swap(buffer);
            std::vector<float>().swap(temporalShadowVisibility_);
            temporalHistoryMetadata_ = {};
            temporalHistoryReadIndex_ = 0;
            lastTemporalLightingStats_ = {};
            lastTemporalLightingStats_.struct_size =
                sizeof(lastTemporalLightingStats_);
            lastTemporalLightingStats_.version =
                VK_ENHANCED_TEMPORAL_LIGHTING_STATS_VERSION_1;
            hasLastTemporalLightingStats_ = false;
        }
        return 1;
    }

    uint32_t setTemporalMotionMapV1(
        VoodkaRenderWorkerContext* worker,
        const VoodkaEnhancedTemporalMotionMapV1* motionMap) {
        if (!activeFrame_ || worker != worker_ || !lightingFrameActive_ ||
            temporalLightingSettings_.enabled == 0 || !motionMap ||
            !commands_.empty() || !lightingInputs_.empty() ||
            requestedLightingOpaqueMode_ !=
                VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER ||
            !visibilityBufferRasterConfigurationSupported() ||
            activeAAMode_ != VK_ENHANCED_AA_NONE || rasterScale_ != 1 ||
            !frame_ || width_ != frame_->width || height_ != frame_->height ||
            motionMap->width != frame_->width ||
            motionMap->height != frame_->height ||
            vk_enhanced_lighting_validate_temporal_motion_map_v1(motionMap) !=
                VK_ENHANCED_LIGHTING_VALID)
            return 0;
        temporalMotionMap_ = *motionMap;
        temporalMotionMapBound_ = true;
        return 1;
    }

    uint32_t resetTemporalLighting() {
        if (activeFrame_) return 0;
        invalidateTemporalHistory();
        temporalFrameStats_ = {};
        publishTemporalLightingStats(false);
        return 1;
    }

    void invalidateTemporalHistory() noexcept {
        for (temporalLighting::HistoryMetadata& metadata :
             temporalHistoryMetadata_)
            metadata.valid = 0;
    }

    uint64_t temporalHistoryAllocatedBytes() const noexcept {
        const size_t first = temporalHistory_[0].capacity();
        const size_t second = temporalHistory_[1].capacity();
        if (first > std::numeric_limits<size_t>::max() - second)
            return std::numeric_limits<uint64_t>::max();
        const size_t samples = first + second;
        if (samples > std::numeric_limits<uint64_t>::max() /
                          sizeof(temporalLighting::HistoryPixel))
            return std::numeric_limits<uint64_t>::max();
        return static_cast<uint64_t>(samples) *
               sizeof(temporalLighting::HistoryPixel);
    }

    void publishTemporalLightingStats(bool historyValid) noexcept {
        lastTemporalLightingStats_ = {};
        lastTemporalLightingStats_.struct_size =
            sizeof(lastTemporalLightingStats_);
        lastTemporalLightingStats_.version =
            VK_ENHANCED_TEMPORAL_LIGHTING_STATS_VERSION_1;
        lastTemporalLightingStats_.enabled =
            temporalLightingSettings_.enabled;
        lastTemporalLightingStats_.history_valid = historyValid ? 1u : 0u;
        lastTemporalLightingStats_.samples = temporalFrameStats_.samples;
        lastTemporalLightingStats_.reused = temporalFrameStats_.reused;
        lastTemporalLightingStats_.invalid_current =
            temporalFrameStats_.invalid_current;
        lastTemporalLightingStats_.frame_key_reset =
            temporalFrameStats_.frame_key_reset;
        lastTemporalLightingStats_.motion_rejected =
            temporalFrameStats_.motion_rejected;
        lastTemporalLightingStats_.out_of_bounds =
            temporalFrameStats_.out_of_bounds;
        lastTemporalLightingStats_.identity_rejected =
            temporalFrameStats_.identity_rejected;
        lastTemporalLightingStats_.depth_rejected =
            temporalFrameStats_.depth_rejected;
        lastTemporalLightingStats_.normal_rejected =
            temporalFrameStats_.normal_rejected;
        lastTemporalLightingStats_.history_bytes =
            temporalHistoryAllocatedBytes();
        hasLastTemporalLightingStats_ =
            temporalLightingSettings_.enabled != 0;
    }

    uint32_t preloadLightingEnvironmentTablesV1() {
        if (activeFrame_) return 0;
        environmentLighting::prewarmGgxSplitSumTable();
        return 1;
    }

    uint32_t setLightingSurfaceMapsV1(
        VoodkaRenderWorkerContext* worker,
        const VoodkaEnhancedLightingSurfaceMapsV1* maps,
        uint32_t mapCount) {
        if (!activeFrame_ || worker != worker_ || !lightingFrameActive_ ||
            !commands_.empty() || !lightingInputs_.empty() ||
            (mapCount != 0 && !maps) ||
            mapCount > lightingMaterials_.size() ||
            lightingSurfaceMaps_.size() != lightingMaterials_.size())
            return 0;

        for (uint32_t index = 0; index < mapCount; ++index) {
            if (vk_enhanced_lighting_validate_surface_maps_v1(&maps[index]) !=
                VK_ENHANCED_LIGHTING_VALID)
                return 0;
            const uint64_t stableId = maps[index].material_stable_id;
            const bool materialFound = std::any_of(
                lightingMaterials_.begin(), lightingMaterials_.end(),
                [stableId](const VoodkaEnhancedLightingMaterialV1& material) {
                    return material.stable_id == stableId;
                });
            if (!materialFound) return 0;
        }

        std::fill(lightingSurfaceMaps_.begin(), lightingSurfaceMaps_.end(),
                  lightingMath::SurfaceMapBinding{});
        for (uint32_t mapIndex = 0; mapIndex < mapCount; ++mapIndex) {
            const VoodkaEnhancedLightingSurfaceMapsV1& source = maps[mapIndex];
            size_t materialIndex = 0;
            while (materialIndex < lightingMaterials_.size() &&
                   lightingMaterials_[materialIndex].stable_id !=
                       source.material_stable_id)
                ++materialIndex;
            if (materialIndex >= lightingSurfaceMaps_.size()) return 0;
            lightingMath::SurfaceMapBinding& binding =
                lightingSurfaceMaps_[materialIndex];
            if (binding.normal_map.pixels || binding.height_map.pixels) {
                std::fill(lightingSurfaceMaps_.begin(),
                          lightingSurfaceMaps_.end(),
                          lightingMath::SurfaceMapBinding{});
                return 0;
            }
            const auto convertTexture = [](
                const VoodkaEnhancedDataTextureViewV1& texture) {
                lightingMath::LinearDataTextureView result{};
                if (!texture.pixels) return result;
                result.pixels = texture.pixels;
                result.byte_length = texture.byte_length;
                result.width = texture.width;
                result.height = texture.height;
                result.row_stride_bytes = texture.row_stride_bytes;
                result.format = static_cast<lightingMath::DataTextureFormat>(
                    texture.format);
                result.wrap_u = static_cast<lightingMath::DataTextureWrap>(
                    texture.wrap_u);
                result.wrap_v = static_cast<lightingMath::DataTextureWrap>(
                    texture.wrap_v);
                result.filter = static_cast<lightingMath::DataTextureFilter>(
                    texture.filter);
                return result;
            };
            binding.normal_map = convertTexture(source.normal_map);
            binding.height_map = convertTexture(source.height_map);
            binding.normal_strength = source.normal_strength;
            binding.height_strength = source.height_strength;
        }
        return 1;
    }

    void submitVrWorldLightingTriangleV1(
        VoodkaRenderWorkerContext* worker,
        const VoodkaRenderTriangle* exactTriangle,
        const VoodkaRenderMaterial* material,
        const VoodkaEnhancedTriangleInputV2* cameraInput,
        const VoodkaEnhancedVrWorldLightingTriangleV1* vrWorldInput) {
        if (!activeFrame_ || worker != worker_ || !exactTriangle ||
            !material || !cameraInput || !vrWorldInput)
            return;
        const auto drawExactInput = [&]() {
            Command exactCommand{};
            exactCommand.kind = PrimitiveKind::Triangle;
            exactCommand.exactTriangle = *exactTriangle;
            exactCommand.material = *material;
            drawExact(exactCommand);
        };
        if (!sceneFrameContractActive_ ||
            (sceneFrameContract_.profile.scene_id != VK_RENDER_SCENE_P2 &&
             sceneFrameContract_.profile.scene_id != VK_RENDER_SCENE_P5) ||
            vrWorldInput->struct_size !=
                sizeof(VoodkaEnhancedVrWorldLightingTriangleV1) ||
            vrWorldInput->version !=
                VK_ENHANCED_VR_WORLD_LIGHTING_TRIANGLE_VERSION_1 ||
            vrWorldInput->reserved != 0 || vrWorldInput->instance_id == 0 ||
            vrWorldInput->primitive_id == 0 ||
            vrWorldInput->geometry_revision == 0 ||
            worker->scratch_bytes < VK_RENDER_WORKER_SCRATCH_BYTES) {
            fallbackAll();
            drawExactInput();
            return;
        }

        const auto* worldHeader = worker->scratch + RWS_VR_WORLD_POSITIONS;
        const uint32_t vertexCount =
            *reinterpret_cast<const uint32_t*>(worldHeader + VRW_COUNT);
        const uint32_t worldStatus =
            *reinterpret_cast<const uint32_t*>(worldHeader + VRW_STATUS);
        if (worldStatus != 1 || vertexCount == 0 ||
            vertexCount > VK_ENHANCED_VR_WORLD_VERTEX_CAPACITY ||
            cameraInput->struct_size !=
                sizeof(VoodkaEnhancedTriangleInputV2) ||
            cameraInput->version != VK_ENHANCED_TRIANGLE_INPUT_VERSION_2) {
            fallbackAll();
            drawExactInput();
            return;
        }

        const auto* positions = reinterpret_cast<const int32_t*>(
            worldHeader + VRW_POSITIONS);
        const auto* normals = reinterpret_cast<const double*>(
            worker->scratch + RWS_VR_WORLD_NORMALS);
        VoodkaEnhancedLightingTriangleV1 lighting{};
        lighting.struct_size = sizeof(lighting);
        lighting.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
        lighting.material_index = exactTriangle->material_index;
        lighting.instance_id = vrWorldInput->instance_id;
        lighting.primitive_id = vrWorldInput->primitive_id;
        lighting.geometry_revision =
            sceneFrameContract_.profile.scene_id == VK_RENDER_SCENE_P5
                ? sceneFrameContract_.frame.frame_id
                : vrWorldInput->geometry_revision;
        bool hasDegenerateOnlyVertex = false;
        constexpr double kVrWorldSourceUnitsToMeters =
            1.0 / static_cast<double>(
                     VK_ENHANCED_VR_WORLD_SOURCE_UNITS_PER_METER);
        for (size_t corner = 0; corner < 3; ++corner) {
            const uint32_t vertexIndex = vrWorldInput->vertex_index[corner];
            if (vertexIndex >= vertexCount) {
                fallbackAll();
                drawExactInput();
                return;
            }
            VoodkaEnhancedLightingVertexV1& vertex = lighting.vertex[corner];
            const size_t vectorOffset = static_cast<size_t>(vertexIndex) * 3u;
            for (size_t axis = 0; axis < 3; ++axis) {
                const double position =
                    static_cast<double>(positions[vectorOffset + axis]) *
                    kVrWorldSourceUnitsToMeters;
                const double normal = normals[vectorOffset + axis];
                if (!std::isfinite(position) || !std::isfinite(normal) ||
                    std::abs(position) >
                        VK_ENHANCED_LIGHTING_MAX_WORLD_METERS) {
                    fallbackAll();
                    drawExactInput();
                    return;
                }
                vertex.position_world_m[axis] = static_cast<float>(position);
                vertex.normal_world[axis] = static_cast<float>(normal);
            }
            const double normalLength = std::sqrt(
                static_cast<double>(vertex.normal_world[0]) *
                    vertex.normal_world[0] +
                static_cast<double>(vertex.normal_world[1]) *
                    vertex.normal_world[1] +
                static_cast<double>(vertex.normal_world[2]) *
                    vertex.normal_world[2]);
            if (!std::isfinite(normalLength) ||
                (normalLength != 0.0 &&
                 std::abs(normalLength - 1.0) >
                     VK_ENHANCED_LIGHTING_UNIT_VECTOR_TOLERANCE)) {
                fallbackAll();
                drawExactInput();
                return;
            }
            hasDegenerateOnlyVertex |= normalLength == 0.0;
            const uint32_t packed = cameraInput->vertex[corner].uv_8_8;
            vertex.uv0[0] = static_cast<float>(packed & 0xffffu) / 65536.0f;
            vertex.uv0[1] = static_cast<float>(packed >> 16) / 65536.0f;
        }
        if (hasDegenerateOnlyVertex) {
            const auto& p0 = cameraInput->vertex[0];
            const auto& p1 = cameraInput->vertex[1];
            const auto& p2 = cameraInput->vertex[2];
            const double abx = static_cast<double>(p1.camera_x) - p0.camera_x;
            const double aby = static_cast<double>(p1.camera_y) - p0.camera_y;
            const double abz = static_cast<double>(p1.camera_z) - p0.camera_z;
            const double acx = static_cast<double>(p2.camera_x) - p0.camera_x;
            const double acy = static_cast<double>(p2.camera_y) - p0.camera_y;
            const double acz = static_cast<double>(p2.camera_z) - p0.camera_z;
            const double nx = aby * acz - abz * acy;
            const double ny = abz * acx - abx * acz;
            const double nz = abx * acy - aby * acx;
            if (nx == 0.0 && ny == 0.0 && nz == 0.0) {
                submitTriangleV3(worker, exactTriangle, material, cameraInput);
                return;
            }
            fallbackAll();
            drawExactInput();
            return;
        }
        submitTriangleV3WithLighting(
            worker, exactTriangle, material, cameraInput, &lighting,
            kVrWorldSourceUnitsToMeters);
    }

    uint32_t prepareVrWorldNormalsV1(
        VoodkaRenderWorkerContext* worker, const uint8_t* arenaBase,
        uint32_t objectOffset) {
        constexpr uint64_t kArenaBytes = ENGINE_MEMORY_ARENA_SIZE_BYTES;
        constexpr uint32_t kObjectVertexCountOffset = 4;
        constexpr uint32_t kObjectFaceCountOffset = 8;
        constexpr uint32_t kObjectFaceOffset = 40;
        if (!activeFrame_ || worker != worker_ || !sceneFrameContractActive_ ||
            (sceneFrameContract_.profile.scene_id != VK_RENDER_SCENE_P2 &&
             sceneFrameContract_.profile.scene_id != VK_RENDER_SCENE_P5) ||
            !arenaBase ||
            worker->scratch_bytes < VK_RENDER_WORKER_SCRATCH_BYTES ||
            objectOffset > kArenaBytes - 44u)
            return 0;

        const auto* worldHeader = worker->scratch + RWS_VR_WORLD_POSITIONS;
        const uint32_t vertexCount =
            *reinterpret_cast<const uint32_t*>(worldHeader + VRW_COUNT);
        const uint32_t worldStatus =
            *reinterpret_cast<const uint32_t*>(worldHeader + VRW_STATUS);
        const auto* object = arenaBase + objectOffset;
        uint32_t sourceVertexCount = 0;
        uint32_t faceCount = 0;
        uint32_t faceOffset = 0;
        std::memcpy(&sourceVertexCount,
                    object + kObjectVertexCountOffset,
                    sizeof(sourceVertexCount));
        std::memcpy(&faceCount, object + kObjectFaceCountOffset,
                    sizeof(faceCount));
        std::memcpy(&faceOffset, object + kObjectFaceOffset,
                    sizeof(faceOffset));
        if (worldStatus != 1 || vertexCount == 0 ||
            vertexCount > VK_ENHANCED_VR_WORLD_VERTEX_CAPACITY ||
            sourceVertexCount != vertexCount || faceCount == 0 ||
            faceOffset > kArenaBytes ||
            static_cast<uint64_t>(faceCount) >
                (kArenaBytes - faceOffset) / (3u * sizeof(uint32_t)))
            return 0;

        const auto* positions = reinterpret_cast<const int32_t*>(
            worldHeader + VRW_POSITIONS);
        const auto* faces = arenaBase + faceOffset;
        auto* normalSums = reinterpret_cast<double*>(
            worker->scratch + RWS_VR_WORLD_NORMALS);
        const size_t vectorCount = static_cast<size_t>(vertexCount) * 3u;
        std::fill_n(normalSums, vectorCount, 0.0);
        std::array<uint8_t, VK_ENHANCED_VR_WORLD_VERTEX_CAPACITY>
            referenced{};
        std::array<uint8_t, VK_ENHANCED_VR_WORLD_VERTEX_CAPACITY>
            hasFallbackNormal{};
        std::array<std::array<double, 3>,
                   VK_ENHANCED_VR_WORLD_VERTEX_CAPACITY> fallbackNormals{};
        for (uint32_t face = 0; face < faceCount; ++face) {
            uint32_t indices[3]{};
            std::memcpy(indices,
                        faces + static_cast<size_t>(face) *
                                    3u * sizeof(uint32_t),
                        sizeof(indices));
            const uint32_t i0 = indices[0];
            const uint32_t i1 = indices[1];
            const uint32_t i2 = indices[2];
            if (i0 >= vertexCount || i1 >= vertexCount || i2 >= vertexCount)
                return 0;
            referenced[i0] = referenced[i1] = referenced[i2] = 1;
            const size_t p0 = static_cast<size_t>(i0) * 3u;
            const size_t p1 = static_cast<size_t>(i1) * 3u;
            const size_t p2 = static_cast<size_t>(i2) * 3u;
            const double abx = static_cast<double>(positions[p1 + 0]) -
                               positions[p0 + 0];
            const double aby = static_cast<double>(positions[p1 + 1]) -
                               positions[p0 + 1];
            const double abz = static_cast<double>(positions[p1 + 2]) -
                               positions[p0 + 2];
            const double acx = static_cast<double>(positions[p2 + 0]) -
                               positions[p0 + 0];
            const double acy = static_cast<double>(positions[p2 + 1]) -
                               positions[p0 + 1];
            const double acz = static_cast<double>(positions[p2 + 2]) -
                               positions[p0 + 2];
            const double nx = aby * acz - abz * acy;
            const double ny = abz * acx - abx * acz;
            const double nz = abx * acy - aby * acx;
            if (!std::isfinite(nx) || !std::isfinite(ny) ||
                !std::isfinite(nz))
                return 0;
            const double faceNormalLength = std::sqrt(
                nx * nx + ny * ny + nz * nz);
            for (uint32_t index : {i0, i1, i2}) {
                const size_t normalOffset = static_cast<size_t>(index) * 3u;
                normalSums[normalOffset + 0u] += nx;
                normalSums[normalOffset + 1u] += ny;
                normalSums[normalOffset + 2u] += nz;
                if (!hasFallbackNormal[index] &&
                    faceNormalLength > 0.0 &&
                    std::isfinite(faceNormalLength)) {
                    fallbackNormals[index][0] = nx / faceNormalLength;
                    fallbackNormals[index][1] = ny / faceNormalLength;
                    fallbackNormals[index][2] = nz / faceNormalLength;
                    hasFallbackNormal[index] = 1;
                }
            }
        }
        for (uint32_t vertex = 0; vertex < vertexCount; ++vertex) {
            if (!referenced[vertex]) continue;
            const size_t offset = static_cast<size_t>(vertex) * 3u;
            const double x = normalSums[offset + 0u];
            const double y = normalSums[offset + 1u];
            const double z = normalSums[offset + 2u];
            const double length = std::sqrt(x * x + y * y + z * z);
            if (length > 0.0 && std::isfinite(length)) {
                normalSums[offset + 0u] = x / length;
                normalSums[offset + 1u] = y / length;
                normalSums[offset + 2u] = z / length;
            } else if (hasFallbackNormal[vertex]) {
                std::copy(fallbackNormals[vertex].begin(),
                          fallbackNormals[vertex].end(),
                          normalSums + offset);
            } else {
                // A referenced vertex with no nondegenerate incident face is
                // used only by zero-area primitives. Keep a zero sentinel;
                // submitVrWorldLightingTriangleV1 accepts it only when the camera
                // triangle is also degenerate, then routes through geometry
                // without inventing a surface normal.
                normalSums[offset + 0u] = 0.0;
                normalSums[offset + 1u] = 0.0;
                normalSums[offset + 2u] = 0.0;
            }
        }
        return 1;
    }

    void failVrWorldAttributeFrame(VoodkaRenderWorkerContext* worker) {
        if (!activeFrame_ || worker != worker_) return;
        fallbackAll();
    }

    void submitTriangleV3WithLighting(
        VoodkaRenderWorkerContext* worker,
        const VoodkaRenderTriangle* exactTriangle,
        const VoodkaRenderMaterial* material,
        const VoodkaEnhancedTriangleInputV2* input,
        const VoodkaEnhancedLightingTriangleV1* lightingInput,
        double cameraDepthScaleToMeters) {
        if (!activeFrame_ || worker != worker_ || !exactTriangle ||
            !material || !input)
            return;

        Command command{};
        command.kind = PrimitiveKind::Triangle;
        std::copy(std::begin(input->vertex), std::end(input->vertex),
                  std::begin(command.input.vertex));
        command.exactTriangle = *exactTriangle;
        command.material = *material;
        const uint32_t allowedFlags =
            VK_ENHANCED_TRIANGLE_INPUT_FLAG_CLIP_OUTCODES;
        if (input->struct_size != sizeof(VoodkaEnhancedTriangleInputV2) ||
            input->version != VK_ENHANCED_TRIANGLE_INPUT_VERSION_2 ||
            input->reserved != 0 || (input->flags & ~allowedFlags) != 0) {
            fallbackAll();
            drawExact(command);
            return;
        }
        LightingCommandInput lightingCommand{};
        if (lightingInput) {
            const uint32_t materialCount = lightingFrameActive_
                ? static_cast<uint32_t>(lightingMaterials_.size())
                : sceneFrameContractActive_
                    ? sceneFrameContract_.frame.material_count
                    : std::numeric_limits<uint32_t>::max();
            if (lightingInput->material_index !=
                    exactTriangle->material_index ||
                !std::isfinite(cameraDepthScaleToMeters) ||
                !(cameraDepthScaleToMeters > 0.0) ||
                vk_enhanced_lighting_validate_triangle_v1(
                    lightingInput, materialCount) !=
                    VK_ENHANCED_LIGHTING_VALID) {
                fallbackAll();
                drawExact(command);
                return;
            }
            lightingCommand.triangle = *lightingInput;
            lightingCommand.cameraDepthScaleToMeters =
                cameraDepthScaleToMeters;
        }
        if (input->flags & VK_ENHANCED_TRIANGLE_INPUT_FLAG_CLIP_OUTCODES) {
            bool validOutcodes = input->instance_outcode <= 0x3fu;
            uint32_t triangleCommonOutcode = 0x3fu;
            for (size_t i = 0; i < 3; ++i) {
                validOutcodes &= input->vertex_outcodes[i] <= 0x3fu;
                triangleCommonOutcode &= input->vertex_outcodes[i];
                command.clipOutcodes[i] = input->vertex_outcodes[i];
            }
            validOutcodes &=
                (input->instance_outcode & ~triangleCommonOutcode) == 0;
            if (validOutcodes) {
                command.hasClipOutcodes = true;
                command.instanceOutcode = input->instance_outcode;
            }
        }

        if (sceneFrameContractActive_) {
            const uint32_t materialIndex = exactTriangle->material_index;
            if (materialIndex >= sceneFrameContract_.frame.material_count ||
                (sceneFrameContract_.enhancedTextureMask &
                 (1u << materialIndex)) == 0) {
                fallbackAll();
                drawExact(command);
                return;
            }
            command.textureView =
                sceneFrameContract_.enhancedTextures[materialIndex];
            command.samplerState =
                sceneFrameContract_.enhancedSamplers[materialIndex];
        } else {
            VoodkaRenderTextureViewV1 resourceView{};
            if (!voodka::render::makeLegacyIndexedTextureViewV1(
                    material->texture0, 256u * 256u, 256u, 256u, 256u, 0,
                    paletteQuantizer_.paletteEpoch(), &resourceView) ||
                !voodka::render::toEnhancedTextureViewV1(
                    &resourceView, &command.textureView)) {
                fallbackAll();
                drawExact(command);
                return;
            }
            command.samplerState = defaultSamplerState();
        }
        if (lightingInput) {
            uint32_t lightingIndex = kNoLightingInput;
            if (!appendLightingCommandInput(lightingCommand, lightingIndex)) {
                fallbackAll();
                drawExact(command);
                return;
            }
            command.lightingInputIndex = lightingIndex;
        }
        submit(command);
    }

    void submitProjectedTriangleV1(
        VoodkaRenderWorkerContext* worker,
        const VoodkaRenderTriangle* exactTriangle,
        const VoodkaRenderMaterial* material) {
        if (!activeFrame_ || worker != worker_ || !exactTriangle ||
            !material || !projectedSceneProfile_)
            return;

        Command command{};
        command.kind = PrimitiveKind::Triangle;
        command.projected = true;
        command.exactTriangle = *exactTriangle;
        command.material = *material;
        command.exactFallback = projectedSceneProfile_->exact_fallback;

        const uint32_t materialIndex = exactTriangle->material_index;
        if (materialIndex >= projectedSceneProfile_->material_count) {
            fallbackAll();
            drawExact(command);
            return;
        }
        const VoodkaEnhancedProjectedMaterialProfileV1& profile =
            projectedSceneProfile_->materials[materialIndex];
        command.materialOperation = profile.material_operation;
        const int32_t indexOffset = profile.material_operation ==
                VK_ENHANCED_PROJECTED_MATERIAL_INDEX_OFFSET
            ? static_cast<int32_t>(material->color_offset) : 0;
        if (!makeProjectedTextureView(
                material->texture0, profile.texture0_width,
                profile.texture0_height, profile.texture0_row_stride,
                indexOffset, command.textureView) ||
            !makeProjectedSamplerState(profile, command.samplerState)) {
            fallbackAll();
            drawExact(command);
            return;
        }
        if (profile.material_operation ==
            VK_ENHANCED_PROJECTED_MATERIAL_INDEX_ADD) {
            if (!makeProjectedTextureView(
                    material->texture1, profile.texture1_width,
                    profile.texture1_height, profile.texture1_row_stride, 0,
                    command.secondaryTextureView) ||
                !makeProjectedSamplerState(profile,
                                           command.secondarySamplerState)) {
                fallbackAll();
                drawExact(command);
                return;
            }
            // This operation is defined over 8-bit palette indices. Filtering
            // either map in RGB would change the modulo-256 sum, so preserve
            // the source's nearest texel lookup for this material only.
            command.samplerState.filter = VK_ENHANCED_FILTER_NEAREST;
            command.secondarySamplerState.filter = VK_ENHANCED_FILTER_NEAREST;
        }
        submit(command);
    }

    void submitCameraTriangleV1(
        VoodkaRenderWorkerContext* worker,
        const VoodkaRenderTriangle* exactTriangle,
        const VoodkaRenderMaterial* material,
        const VoodkaEnhancedCameraTriangleInputV1* input) {
        if (!cameraProjectionActive_) {
            submitProjectedTriangleV1(worker, exactTriangle, material);
            return;
        }
        if (!activeFrame_ || worker != worker_ || !exactTriangle ||
            !material || !input || !projectedSceneProfile_)
            return;

        Command command{};
        command.kind = PrimitiveKind::Triangle;
        command.projected = true;
        command.cameraProjected = true;
        command.cameraInput = *input;
        command.exactTriangle = *exactTriangle;
        command.material = *material;
        command.exactFallback = projectedSceneProfile_->exact_fallback;
        const bool validInput =
            input->struct_size ==
                sizeof(VoodkaEnhancedCameraTriangleInputV1) &&
            input->version == VK_ENHANCED_CAMERA_TRIANGLE_VERSION_1 &&
            input->flags == 0 && input->reserved == 0 &&
            cameraProjectionProfile_.scene_id ==
                projectedSceneProfile_->scene_id;
        if (!validInput) {
            fallbackAll();
            drawExact(command);
            return;
        }

        const uint32_t materialIndex = exactTriangle->material_index;
        if (materialIndex >= projectedSceneProfile_->material_count) {
            fallbackAll();
            drawExact(command);
            return;
        }
        const VoodkaEnhancedProjectedMaterialProfileV1& profile =
            projectedSceneProfile_->materials[materialIndex];
        command.materialOperation = profile.material_operation;
        const int32_t indexOffset = profile.material_operation ==
                VK_ENHANCED_PROJECTED_MATERIAL_INDEX_OFFSET
            ? static_cast<int32_t>(material->color_offset) : 0;
        if (!makeProjectedTextureView(
                material->texture0, profile.texture0_width,
                profile.texture0_height, profile.texture0_row_stride,
                indexOffset, command.textureView) ||
            !makeProjectedSamplerState(profile, command.samplerState)) {
            fallbackAll();
            drawExact(command);
            return;
        }
        if (profile.material_operation ==
            VK_ENHANCED_PROJECTED_MATERIAL_INDEX_ADD) {
            if (!makeProjectedTextureView(
                    material->texture1, profile.texture1_width,
                    profile.texture1_height, profile.texture1_row_stride, 0,
                    command.secondaryTextureView) ||
                !makeProjectedSamplerState(profile,
                                           command.secondarySamplerState)) {
                fallbackAll();
                drawExact(command);
                return;
            }
            command.samplerState.filter = VK_ENHANCED_FILTER_NEAREST;
            command.secondarySamplerState.filter = VK_ENHANCED_FILTER_NEAREST;
        }
        if (sceneLightingProfile_ ==
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW &&
            !fallback_) {
            VoodkaEnhancedCameraTriangleInputV2 cameraInput{};
            cameraInput.struct_size = sizeof(cameraInput);
            cameraInput.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
            for (size_t vertex = 0; vertex < 3; ++vertex) {
                const VoodkaEnhancedCameraVertexInputV1& source =
                    input->vertex[vertex];
                VoodkaEnhancedCameraVertexInputV2& target =
                    cameraInput.vertex[vertex];
                target.camera_x = source.camera_x;
                target.camera_y = source.camera_y;
                target.camera_z = source.camera_z;
                target.uv0_u =
                    static_cast<double>(source.uv0_8_8 & 0xffffu) / 256.0;
                target.uv0_v =
                    static_cast<double>(source.uv0_8_8 >> 16) / 256.0;
                target.uv1_u =
                    static_cast<double>(source.uv1_8_8 & 0xffffu) / 256.0;
                target.uv1_v =
                    static_cast<double>(source.uv1_8_8 >> 16) / 256.0;
            }
            LightingCommandInput lightingCommand{};
            uint32_t lightingInputIndex = kNoLightingInput;
            if (!buildCameraSourceLightingCommandV1(
                    *exactTriangle, cameraInput, lightingCommand) ||
                !appendLightingCommandInput(lightingCommand,
                                            lightingInputIndex)) {
                fallbackAll();
                drawExact(command);
                return;
            }
            command.lightingInputIndex = lightingInputIndex;
        }
        submit(command);
    }

    void submitCameraTriangleV2(
        VoodkaRenderWorkerContext* worker,
        const VoodkaRenderTriangle* exactTriangle,
        const VoodkaRenderMaterial* material,
        const VoodkaEnhancedCameraTriangleInputV2* input) {
        submitCameraTriangleCameraInput(
            worker, exactTriangle, material, input, nullptr);
    }

    void submitCameraTriangleV3(
        VoodkaRenderWorkerContext* worker,
        const VoodkaRenderTriangle* exactTriangle,
        const VoodkaRenderMaterial* material,
        const VoodkaEnhancedCameraTriangleInputV3* input) {
        VoodkaEnhancedCameraTriangleInputV2 rasterInput{};
        if (input) {
            rasterInput.struct_size = sizeof(rasterInput);
            rasterInput.version = VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2;
            rasterInput.flags = input->flags;
            rasterInput.reserved = input->reserved;
            for (size_t corner = 0; corner < 3; ++corner) {
                const VoodkaEnhancedCameraVertexInputV3& source =
                    input->vertex[corner];
                VoodkaEnhancedCameraVertexInputV2& target =
                    rasterInput.vertex[corner];
                target.camera_x = source.camera_x;
                target.camera_y = source.camera_y;
                target.camera_z = source.camera_z;
                target.uv0_u = source.uv0_u;
                target.uv0_v = source.uv0_v;
                target.uv1_u = source.uv1_u;
                target.uv1_v = source.uv1_v;
            }
        }
        submitCameraTriangleCameraInput(
            worker, exactTriangle, material, input ? &rasterInput : nullptr,
            input);
    }

    void submitCameraTriangleCameraInput(
        VoodkaRenderWorkerContext* worker,
        const VoodkaRenderTriangle* exactTriangle,
        const VoodkaRenderMaterial* material,
        const VoodkaEnhancedCameraTriangleInputV2* input,
        const VoodkaEnhancedCameraTriangleInputV3* smoothInput) {
        if (!cameraProjectionActive_) {
            submitProjectedTriangleV1(worker, exactTriangle, material);
            return;
        }
        if (!activeFrame_ || worker != worker_ || !exactTriangle ||
            !material || !input || !projectedSceneProfile_)
            return;

        Command command{};
        command.kind = PrimitiveKind::Triangle;
        command.projected = true;
        command.cameraProjected = true;
        command.cameraDoubleInput = true;
        command.cameraInputV2 = *input;
        command.exactTriangle = *exactTriangle;
        command.material = *material;
        command.exactFallback = projectedSceneProfile_->exact_fallback;
        const bool validInput =
            input->struct_size ==
                sizeof(VoodkaEnhancedCameraTriangleInputV2) &&
            input->version == VK_ENHANCED_CAMERA_TRIANGLE_VERSION_2 &&
            input->flags == 0 && input->reserved == 0 &&
            cameraProjectionProfile_.scene_id ==
                projectedSceneProfile_->scene_id &&
            (!smoothInput ||
             (smoothInput->struct_size ==
                  sizeof(VoodkaEnhancedCameraTriangleInputV3) &&
              smoothInput->version == VK_ENHANCED_CAMERA_TRIANGLE_VERSION_3 &&
              smoothInput->flags == 0 && smoothInput->reserved == 0));
        if (!validInput) {
            fallbackAll();
            drawExact(command);
            return;
        }
        if (smoothInput) {
            for (const VoodkaEnhancedCameraVertexInputV3& vertex :
                 smoothInput->vertex) {
                if (!std::isfinite(vertex.normal_camera_x) ||
                    !std::isfinite(vertex.normal_camera_y) ||
                    !std::isfinite(vertex.normal_camera_z)) {
                    fallbackAll();
                    drawExact(command);
                    return;
                }
            }
        }

        const uint32_t materialIndex = exactTriangle->material_index;
        if (materialIndex >= projectedSceneProfile_->material_count) {
            fallbackAll();
            drawExact(command);
            return;
        }
        const VoodkaEnhancedProjectedMaterialProfileV1& profile =
            projectedSceneProfile_->materials[materialIndex];
        command.materialOperation = profile.material_operation;
        const int32_t indexOffset = profile.material_operation ==
                VK_ENHANCED_PROJECTED_MATERIAL_INDEX_OFFSET
            ? static_cast<int32_t>(material->color_offset) : 0;
        if (!makeProjectedTextureView(
                material->texture0, profile.texture0_width,
                profile.texture0_height, profile.texture0_row_stride,
                indexOffset, command.textureView) ||
            !makeProjectedSamplerState(profile, command.samplerState)) {
            fallbackAll();
            drawExact(command);
            return;
        }
        if (profile.material_operation ==
            VK_ENHANCED_PROJECTED_MATERIAL_INDEX_ADD) {
            if (!makeProjectedTextureView(
                    material->texture1, profile.texture1_width,
                    profile.texture1_height, profile.texture1_row_stride, 0,
                    command.secondaryTextureView) ||
                !makeProjectedSamplerState(profile,
                                           command.secondarySamplerState)) {
                fallbackAll();
                drawExact(command);
                return;
            }
            command.samplerState.filter = VK_ENHANCED_FILTER_NEAREST;
            command.secondarySamplerState.filter = VK_ENHANCED_FILTER_NEAREST;
        }
        if (sceneLightingProfile_ ==
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW &&
            !fallback_) {
            LightingCommandInput lightingCommand{};
            uint32_t lightingInputIndex = kNoLightingInput;
            if (!buildCameraSourceLightingCommandV1(
                    *exactTriangle, *input, lightingCommand,
                    smoothInput ? smoothInput->vertex : nullptr) ||
                !appendLightingCommandInput(lightingCommand,
                                            lightingInputIndex)) {
                fallbackAll();
                drawExact(command);
                return;
            }
            command.lightingInputIndex = lightingInputIndex;
        }
        submit(command);
    }

    bool buildCameraSourceLightingCommandV1(
        const VoodkaRenderTriangle& exactTriangle,
        const VoodkaEnhancedCameraTriangleInputV2& input,
        LightingCommandInput& output,
        const VoodkaEnhancedCameraVertexInputV3* smoothInput = nullptr) const {
        if (!lightingFrameActive_ || cameraGeometryLightingFrameId_ == 0 ||
            exactTriangle.material_index >= lightingMaterials_.size() ||
            !(cameraDepthScaleToMeters_ > 0.0) ||
            !std::isfinite(cameraDepthScaleToMeters_))
            return false;

        output = {};
        output.cameraDepthScaleToMeters = cameraDepthScaleToMeters_;
        VoodkaEnhancedLightingTriangleV1& triangle = output.triangle;
        triangle.struct_size = sizeof(triangle);
        triangle.version = VK_ENHANCED_LIGHTING_TRIANGLE_VERSION_1;
        triangle.material_index = exactTriangle.material_index;
        const uint32_t sceneId = cameraProjectionProfile_.scene_id;
        triangle.instance_id = (static_cast<uint64_t>(sceneId) << 32u) | 1u;
        triangle.primitive_id = (static_cast<uint64_t>(sceneId) << 48u) |
            (static_cast<uint64_t>(exactTriangle.draw_sequence) + 1u);
        triangle.geometry_revision = cameraGeometryLightingFrameId_;

        double position[3][3]{};
        for (size_t corner = 0; corner < 3; ++corner) {
            const VoodkaEnhancedCameraVertexInputV2& source =
                input.vertex[corner];
            double viewDepth = 0.0;
            if (!std::isfinite(source.camera_x) ||
                !std::isfinite(source.camera_y) ||
                !std::isfinite(source.camera_z) ||
                !cameraDepthToViewDepth(source.camera_z, viewDepth) ||
                !std::isfinite(source.uv0_u) ||
                !std::isfinite(source.uv0_v) ||
                !std::isfinite(source.uv1_u) ||
                !std::isfinite(source.uv1_v))
                return false;
            position[corner][0] =
                source.camera_x * cameraDepthScaleToMeters_;
            position[corner][1] =
                source.camera_y * cameraDepthScaleToMeters_;
            position[corner][2] = viewDepth * cameraDepthScaleToMeters_;
            VoodkaEnhancedLightingVertexV1& target = triangle.vertex[corner];
            for (size_t axis = 0; axis < 3; ++axis) {
                if (!std::isfinite(position[corner][axis]) ||
                    std::abs(position[corner][axis]) >
                        VK_ENHANCED_LIGHTING_MAX_WORLD_METERS)
                    return false;
                target.position_world_m[axis] =
                    static_cast<float>(position[corner][axis]);
            }
            target.uv0[0] = static_cast<float>(source.uv0_u);
            target.uv0[1] = static_cast<float>(source.uv0_v);
            target.uv1[0] = static_cast<float>(source.uv1_u);
            target.uv1[1] = static_cast<float>(source.uv1_v);
        }

        const double edgeA[3]{
            position[1][0] - position[0][0],
            position[1][1] - position[0][1],
            position[1][2] - position[0][2]};
        const double edgeB[3]{
            position[2][0] - position[0][0],
            position[2][1] - position[0][1],
            position[2][2] - position[0][2]};
        double normal[3]{
            edgeA[1] * edgeB[2] - edgeA[2] * edgeB[1],
            edgeA[2] * edgeB[0] - edgeA[0] * edgeB[2],
            edgeA[0] * edgeB[1] - edgeA[1] * edgeB[0]};
        const double normalLength = std::sqrt(
            normal[0] * normal[0] + normal[1] * normal[1] +
            normal[2] * normal[2]);
        if (!(normalLength > 0.0) || !std::isfinite(normalLength))
            return false;
        const double center[3]{
            (position[0][0] + position[1][0] + position[2][0]) / 3.0,
            (position[0][1] + position[1][1] + position[2][1]) / 3.0,
            (position[0][2] + position[1][2] + position[2][2]) / 3.0};
        if (normal[0] * -center[0] + normal[1] * -center[1] +
                normal[2] * -center[2] < 0.0) {
            for (double& component : normal) component = -component;
        }
        for (double& component : normal) component /= normalLength;
        for (size_t corner = 0; corner < 3; ++corner) {
            VoodkaEnhancedLightingVertexV1& vertex = triangle.vertex[corner];
            double shadingNormal[3]{normal[0], normal[1], normal[2]};
            if (smoothInput) {
                const VoodkaEnhancedCameraVertexInputV3& source =
                    smoothInput[corner];
                shadingNormal[0] = source.normal_camera_x;
                shadingNormal[1] = source.normal_camera_y;
                shadingNormal[2] = source.normal_camera_z;
                const double shadingLength = std::hypot(
                    shadingNormal[0], shadingNormal[1], shadingNormal[2]);
                if (std::isfinite(shadingLength) && shadingLength > 0.0) {
                    for (double& component : shadingNormal)
                        component /= shadingLength;
                    const double hemisphere =
                        shadingNormal[0] * normal[0] +
                        shadingNormal[1] * normal[1] +
                        shadingNormal[2] * normal[2];
                    if (hemisphere < 0.0) {
                        for (double& component : shadingNormal)
                            component = -component;
                    }
                } else {
                    for (size_t axis = 0; axis < 3; ++axis)
                        shadingNormal[axis] = normal[axis];
                }
            }
            for (size_t axis = 0; axis < 3; ++axis)
                vertex.normal_world[axis] =
                    static_cast<float>(shadingNormal[axis]);
        }
        return vk_enhanced_lighting_validate_triangle_v1(
                   &triangle,
                   static_cast<uint32_t>(lightingMaterials_.size())) ==
               VK_ENHANCED_LIGHTING_VALID;
    }

    void submitTriangleV1(VoodkaRenderWorkerContext* worker,
                          const VoodkaRenderTriangle* exactTriangle,
                          const VoodkaRenderMaterial* material,
                          const VoodkaEnhancedTriangleInput* input,
                          const VoodkaEnhancedTextureViewV1* textureView,
                          const VoodkaEnhancedSamplerStateV1* samplerState) {
        if (!activeFrame_ || worker != worker_ || !exactTriangle ||
            !material || !input)
            return;
        Command command{};
        command.kind = PrimitiveKind::Triangle;
        command.input = *input;
        command.exactTriangle = *exactTriangle;
        command.material = *material;
        if (!textureView || !isValidTextureViewV1(*textureView) ||
            (samplerState && !isValidSamplerStateV1(*samplerState))) {
            fallbackAll();
            drawExact(command);
            return;
        }
        command.textureView = *textureView;
        command.samplerState = samplerState ? *samplerState : defaultSamplerState();
        submit(command);
    }

    void submitTriangleV2(VoodkaRenderWorkerContext* worker,
                          const VoodkaRenderTriangle* exactTriangle,
                          const VoodkaRenderMaterial* material,
                          const VoodkaEnhancedTriangleInput* input,
                          const VoodkaEnhancedTextureViewV1* textureView,
                          const VoodkaEnhancedSamplerStateV2* samplerState) {
        if (!activeFrame_ || worker != worker_ || !exactTriangle ||
            !material || !input)
            return;
        Command command{};
        command.kind = PrimitiveKind::Triangle;
        command.input = *input;
        command.exactTriangle = *exactTriangle;
        command.material = *material;
        if (!textureView || !isValidTextureViewV1(*textureView) ||
            (samplerState && !isValidSamplerStateV2(*samplerState))) {
            fallbackAll();
            drawExact(command);
            return;
        }
        command.textureView = *textureView;
        command.materialHint = samplerState
            ? samplerState->material_hint
            : VK_ENHANCED_MATERIAL_HINT_ORDINARY_COLOR;
        if (samplerState) {
            command.samplerState = {
                sizeof(VoodkaEnhancedSamplerStateV1),
                VK_ENHANCED_SAMPLER_STATE_VERSION_1,
                samplerState->filter,
                samplerState->wrap_u,
                samplerState->wrap_v};
        } else {
            command.samplerState = defaultSamplerState();
        }
        submit(command);
    }

    void submitPoint(VoodkaRenderWorkerContext* worker,
                     const int32_t cameraXYZ[3], const int32_t screenXY[2],
                     uint32_t color) {
        if (!activeFrame_ || worker != worker_ || !cameraXYZ || !screenXY)
            return;
        Command command{};
        command.kind = PrimitiveKind::Point;
        std::copy(cameraXYZ, cameraXYZ + 3, command.pointCamera);
        std::copy(screenXY, screenXY + 2, command.pointScreen);
        command.pointColor = color & 0xffu;
        submit(command);
    }

    uint32_t beginP3ScreenRollHistoryCopyV1(uint32_t slotCount) noexcept {
        if (!p3ScreenRollHistoryEnabled_ ||
            !screenRollLightingHistory_.configured() ||
            slotCount != screenRollLightingHistory_.slotCount())
            return 0;
        screenRollLightingHistory_.beginCopy();
        return 1;
    }

    uint32_t recordP3ScreenRollHistoryRowV1(
        uint32_t destinationY, uint32_t logicalSlot,
        const uint8_t* sourceSegment, uint64_t packedSpan) noexcept {
        if (!p3ScreenRollHistoryEnabled_ ||
            !screenRollLightingHistory_.configured() ||
            (packedSpan >> 35) != 0)
            return 0;
        const uint32_t destinationX =
            static_cast<uint32_t>(packedSpan & 0x1ffu);
        const uint32_t length =
            static_cast<uint32_t>((packedSpan >> 9) & 0x1ffu);
        const uint32_t sourceY =
            static_cast<uint32_t>((packedSpan >> 18) & 0xffu);
        const uint32_t sourceX =
            static_cast<uint32_t>((packedSpan >> 26) & 0x1ffu);
        if (sourceY >= kLogicalHeight || sourceX >= kLogicalWidth)
            return 0;
        const uint32_t sourcePixel = sourceY * kLogicalWidth + sourceX;
        return screenRollLightingHistory_.recordRow(
                   destinationY, logicalSlot, sourceSegment, sourcePixel,
                   destinationX, length)
            ? 1u : 0u;
    }

    void rotateP3ScreenRollLightingHistoryV1() noexcept {
        if (!p3ScreenRollHistoryEnabled_ ||
            !screenRollLightingHistory_.configured())
            return;
        screenRollLightingHistory_.rotate();
        screenRollLightingHistory_.commitCurrent(lightingSampleGeneration_);
    }

    void endFrame(VoodkaRenderFrameContext* frame,
                  VoodkaRenderWorkerContext* worker) {
        if (!activeFrame_ || frame != frame_ || worker != worker_) return;
        // Enhanced pixels stay in private staging until resource and tile-bin
        // preflight and rasterization succeed. On failure, exact replay writes
        // into the still-unmodified indexed target.
        if (!fallback_) {
            try {
                const auto setupStart = statsEnabled_
                    ? RendererClock::now() : RendererClock::time_point{};
                if (!preparePrimitives() || !prepareDepthSurface() ||
                    !prepareLightingVisibilityData()) {
                    fallbackAll();
                } else {
                    activateVisibilityBufferMode();
                    applyAnisotropicQualityBudget();
                    frameTileSize_ = tileSizeForCurrentBuild();
                    const auto binStart = statsEnabled_
                        ? RendererClock::now() : RendererClock::time_point{};
                    const bool binsReady = buildTileBins();
                    if (binsReady)
                        sortLightingTileReferencesForStableDepthTies();
                    const bool lightingListsReady =
                        binsReady && buildLightingTileLists();
                    if (lightingListsReady)
                        prepareTemporalLightingFrameForShading();
                    if (statsEnabled_)
                        frameGeometryProfile_.binning_wall_ns +=
                            elapsedNanoseconds(binStart, RendererClock::now());
                    if (statsEnabled_)
                        frameTimingStats_.setup_wall_ns = elapsedNanoseconds(
                            setupStart, RendererClock::now());
                    const auto rasterStart = statsEnabled_
                        ? RendererClock::now() : RendererClock::time_point{};
                    bool rasterReady = lightingListsReady && rasterizeTiles();
                    if (rasterReady &&
                        activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE)
                        rasterReady = selectAdaptiveRefinements() &&
                                      rasterizeAdaptiveRefinements();
                    if (rasterReady &&
                        lightingFailure_.load(std::memory_order_relaxed))
                        rasterReady = false;
                    if (!rasterReady) {
                        fallbackAll();
                    } else {
                        if (statsEnabled_)
                            frameTimingStats_.raster_wall_ns = elapsedNanoseconds(
                                rasterStart, RendererClock::now());
                        std::vector<uint16_t> waterWorking;
                        uint16_t* waterWorkingData = workingColor_.data();
                        if (workingColor_.empty()) {
                            waterWorking.assign(color_.size() * 3u, 0u);
                            waterWorkingData = waterWorking.data();
                        }
                        bool waterReady = true;
                        if (!waterCommands_.empty() &&
                            !vk_water_render_commands(
                                waterCommands_.data(),
                                static_cast<uint32_t>(waterCommands_.size()),
                                color_.data(), waterWorkingData, width_,
                                height_, pitch_, rasterScale_, paletteQuantizer_.paletteRgb6().data(),
                                paletteQuantizer_.paletteEpoch())) {
                            waterReady = false;
                            fallbackAll();
                        }
                        if (waterReady) {
                            const auto resolveStart = statsEnabled_
                                ? RendererClock::now()
                                : RendererClock::time_point{};
                            resolveToLogicalFramebuffer();
                            if (lightingFailure_.load(
                                    std::memory_order_relaxed))
                                fallbackAll();
                            if (statsEnabled_)
                                frameTimingStats_.resolve_wall_ns =
                                    elapsedNanoseconds(resolveStart,
                                                       RendererClock::now());
                        }
                    }
                }
            } catch (...) {
                fallbackAll();
            }
        }
        if (temporalLightingSettings_.enabled != 0) {
            if (!temporalFrameProcessed_) {
                invalidateTemporalHistory();
                temporalFrameStats_ = {};
                temporalFrameProcessed_ = true;
            }
            publishTemporalLightingStats(
                temporalHistoryMetadata_[temporalHistoryReadIndex_].valid ==
                1);
        }
        finalizeRayShadowStats();
        expectedIndexedReady_ = false;
        if (!fallback_ && outputMode_ == VK_ENHANCED_OUTPUT_RGBA8 &&
            !initializeExpectedIndexedOutput())
            pendingSpriteFailure_ = true;
        rgbaFrameReady_ = !fallback_ &&
            outputMode_ == VK_ENHANCED_OUTPUT_RGBA8 && !rgbaOutput_.empty();
        enhancedFrameReady_ = !fallback_;
        if (qualityController_.configured()) {
            uint64_t measuredFrameTimeNs = elapsedNanoseconds(
                qualityFrameStart_, RendererClock::now());
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
            if (testQualityFrameTimeNs_ != 0) {
                measuredFrameTimeNs = testQualityFrameTimeNs_;
                testQualityFrameTimeNs_ = 0;
            }
#endif
            const bool qualityTransitioned =
                qualityController_.observe(measuredFrameTimeNs);
            publishQualityControllerStats(measuredFrameTimeNs);
            if (qualityTransitioned) {
                const qualityController::Stats& policyStats =
                    qualityController_.stats();
                const bool lowerRasterScaleActive =
                    (policyStats.active_actions &
                     qualityController::kActionLowerRasterScale) != 0;
                const uint32_t restoredRasterScale =
                    aaConfig_.mode == VK_ENHANCED_AA_COVERAGE4 ||
                            aaConfig_.mode == VK_ENHANCED_AA_ADAPTIVE
                        ? 2u : options_.scale;
                const uint32_t nextRasterScale = lowerRasterScaleActive
                    ? 1u : restoredRasterScale;
#if defined(VOODKA_REFERENCE_BUILD)
                vk::logPrint(
                    "[quality] transition=%s frame=%llu p95-us=%llu "
                    "level=%u/%u actions=0x%08x applied-scale=%u "
                    "next-scale=%u\n",
                    policyStats.last_transition ==
                            qualityController::TransitionReason::OverBudget
                        ? "degrade" : "recover",
                    static_cast<unsigned long long>(
                        lastQualityControllerStats_.frame_id),
                    static_cast<unsigned long long>(
                        policyStats.window_p95_ns / 1000u),
                    policyStats.quality_level,
                    policyStats.quality_level_count,
                    policyStats.active_actions, rasterScale_, nextRasterScale);
#endif
            }
        }
        if (statsEnabled_) {
            frameStats_.frame_id = ++renderFrameSerial_;
            frameStats_.worker_count = executor_.workerCount();
            frameStats_.primitive_count = prepared_.size();
            frameStats_.tile_count = static_cast<uint64_t>(tilesX_) * tilesY_;
            frameStats_.fallback = fallback_ ? 1u : 0u;
            frameTimingStats_.frame_id = frameStats_.frame_id;
            frameRefinementStats_.frame_id = frameStats_.frame_id;
            frameAAStats_.frame_id = frameStats_.frame_id;
            frameAAStats_.active_mode = activeAAMode_;
            frameAAStats_.fallback_reason = aaFallbackReason_;
            frameAAStats_.fallback =
                fallback_ || aaFallbackReason_ != VK_ENHANCED_AA_FALLBACK_NONE;
            frameAAStats_.allocation_high_water = frameStorageBytes();
            if (fallback_) {
                frameTileWorkProfile_ = {};
                frameTileWorkProfile_.struct_size =
                    sizeof(VoodkaEnhancedTileWorkProfileV1);
                frameTileWorkProfile_.version = 1;
                frameTimingStats_.setup_wall_ns = 0;
                frameTimingStats_.raster_wall_ns = 0;
                frameTimingStats_.material_shading_worker_ns = 0;
                frameTimingStats_.resolve_wall_ns = 0;
                frameTimingStats_.post_filter_wall_ns = 0;
                frameStats_.covered_samples = 0;
                frameStats_.shaded_samples = 0;
                frameStats_.nearest_samples = 0;
                frameStats_.bilinear_samples = 0;
                frameStats_.indexed_texel_reads = 0;
                frameAAStats_.coverage_tests = 0;
                frameAAStats_.covered_samples = 0;
                frameAAStats_.covered_pixels = 0;
                frameAAStats_.shaded_samples = 0;
                frameAAStats_.shaded_pixels = 0;
                frameAAStats_.resolved_edge_pixels = 0;
                frameAAStats_.refinement_requested = 0;
                frameAAStats_.refinement_granted = 0;
                frameRefinementStats_.requested_work = 0;
                frameRefinementStats_.granted_work = 0;
                frameRefinementStats_.selected_pixels = 0;
                frameRefinementStats_.budget_saturated = 0;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
                frameEwaStats_ = {};
#endif
            }
            lastStats_ = frameStats_;
            frameDepthStats_.struct_size = sizeof(frameDepthStats_);
            frameDepthStats_.version = VK_ENHANCED_DEPTH_STATS_VERSION_1;
            frameDepthStats_.frame_id = frameStats_.frame_id;
            frameDepthStats_.zbuffer_configured = options_.zbuffer ? 1u : 0u;
            frameDepthStats_.effective_depth_test_primitives =
                options_.zbuffer && !fallback_
                    ? frameDepthStats_.prepared_depth_test_primitives : 0u;
            frameDepthStats_.depth_buffer_bytes =
                static_cast<uint64_t>(depth_.size()) * sizeof(float);
            frameDepthStatsV2_.frame_id = frameStats_.frame_id;
            frameDepthStatsV2_.zbuffer_configured = options_.zbuffer ? 1u : 0u;
            frameDepthStatsV2_.prepared_depth_test_primitives =
                frameDepthStats_.prepared_depth_test_primitives;
            frameDepthStatsV2_.effective_depth_test_primitives =
                frameDepthStats_.effective_depth_test_primitives;
            frameDepthStatsV2_.depth_buffer_bytes =
                frameDepthStats_.depth_buffer_bytes;
            if (fallback_) {
                frameDepthStats_.status = VK_ENHANCED_DEPTH_STATUS_FALLBACK;
            } else if (!options_.zbuffer) {
                frameDepthStats_.status = VK_ENHANCED_DEPTH_STATUS_DISABLED;
            } else if (frameDepthStats_.effective_depth_test_primitives == 0) {
                frameDepthStats_.status =
                    VK_ENHANCED_DEPTH_STATUS_CONFIGURED_UNUSED;
            } else {
                frameDepthStats_.status = VK_ENHANCED_DEPTH_STATUS_ACTIVE;
            }
            frameDepthStatsV2_.status = frameDepthStats_.status;
            lastDepthStats_ = frameDepthStats_;
            lastDepthStatsV2_ = frameDepthStatsV2_;
            hasLastDepthStats_ = true;
            hasLastDepthStatsV2_ = true;
            lastAAStats_ = frameAAStats_;
            lastTimingStats_ = frameTimingStats_;
            lastRefinementStats_ = frameRefinementStats_;
            lastLightingRateStats_ = {};
            lastLightingRateStats_.struct_size =
                sizeof(lastLightingRateStats_);
            lastLightingRateStats_.version =
                VK_ENHANCED_LIGHTING_RATE_STATS_VERSION_1;
            lastLightingRateStats_.active =
                qualityLowerLightingRateActive_ ? 1u : 0u;
            lastLightingRateStats_.frame_id = frameStats_.frame_id;
            for (const TileRenderStats& tileStats : tileStats_) {
                lastLightingRateStats_.lighting_evaluations +=
                    tileStats.lightingEvaluations;
                lastLightingRateStats_.reused_samples +=
                    tileStats.lightingRateReusedSamples;
            }
            hasLastLightingRateStats_ = true;
            frameGeometryProfile_.frame_id = frameStats_.frame_id;
            lastGeometryProfile_ = frameGeometryProfile_;
            frameTileWorkProfile_.frame_id = frameStats_.frame_id;
            lastTileWorkProfile_ = frameTileWorkProfile_;
            hasLastTileWorkProfile_ = true;
#if defined(VOODKA_REFERENCE_BUILD) || \
    defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
            if (tileRasterProfileEnabled_ &&
                frameTileRasterProfile_.tile_count != 0) {
                frameTileRasterProfile_.frame_id = frameStats_.frame_id;
                lastTileRasterProfile_ = frameTileRasterProfile_;
                hasLastTileRasterProfile_ = true;
            }
#endif
            visibilityStats_.frame_id = frameStats_.frame_id;
            lastVisibilityStats_ = visibilityStats_;
            hasLastGeometryProfile_ = true;
            hasLastVisibilityStats_ = true;
            hasLastAAStats_ = true;
            hasLastTimingStats_ = true;
            hasLastRefinementStats_ = true;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
            lastEwaStats_ = frameEwaStats_;
#endif
            hasLastStats_ = true;
        } else {
            hasLastStats_ = false;
            hasLastDepthStats_ = false;
            hasLastDepthStatsV2_ = false;
            hasLastAAStats_ = false;
            hasLastTimingStats_ = false;
            hasLastRefinementStats_ = false;
            hasLastLightingRateStats_ = false;
            lastLightingRateStats_ = {};
            hasLastGeometryProfile_ = false;
            hasLastTileWorkProfile_ = false;
#if defined(VOODKA_REFERENCE_BUILD) || \
    defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
            hasLastTileRasterProfile_ = false;
#endif
            hasLastVisibilityStats_ = false;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
            lastEwaStats_ = {};
#endif
        }
        lastLightingTileListStats_ = lightingTileListStats_;
        hasLastLightingTileListStats_ =
            lightingFrameActive_ &&
            lightingTileListStats_.mode != kLightingTileListModeNone;
        lastVisibilityBufferStats_ = frameVisibilityBufferStats_;
        hasLastVisibilityBufferStats_ = lightingFrameActive_;
        frameShadowMapStats_.pcfTaps = shadowPcfTapCount_.load(
            std::memory_order_relaxed);
        frameShadowMapStats_.cascadeBlends = shadowCascadeBlendCount_.load(
            std::memory_order_relaxed);
        lastShadowMapStats_ = frameShadowMapStats_;
        hasLastShadowMapStats_ = lightingFrameActive_;
        if (sceneLightingProfile_ ==
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW &&
            frame && worker) {
            paletteFallbackFrameContext_ = *frame;
            paletteFallbackWorkerContext_ = *worker;
            paletteFallbackWorkerContext_.frame = nullptr;
            paletteFallbackFrameContextValid_ = true;
        }
        activeFrame_ = false;
        sceneFrameContractActive_ = false;
        lightingFrameActive_ = false;
        visibilityBufferActive_ = false;
        temporalMotionMapBound_ = false;
        temporalMotionMap_ = {};
        frame_ = nullptr;
        worker_ = nullptr;
        backbuffer_ = nullptr;
        projectedSceneProfile_ = nullptr;
        if (sceneLightingProfile_ !=
            VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW)
            commands_.clear();
        lightingInputs_.clear();
        lightingSurfaceMaps_.clear();
        prepared_.clear();
        lightingAttributes_.clear();
        triangleSetups_.clear();
        refs_.clear();
    }

private:
    void cachePresentPalette(const uint8_t* paletteRgb6) noexcept {
        if (!paletteRgb6 ||
            (hasPresentPalette_ &&
             std::memcmp(paletteRgb6, presentPaletteRgb6_.data(),
                         presentPaletteRgb6_.size()) == 0))
            return;
        std::memcpy(presentPaletteRgb6_.data(), paletteRgb6,
                    presentPaletteRgb6_.size());
        for (uint32_t index = 0; index < 256; ++index)
            for (uint32_t channel = 0; channel < 3; ++channel)
                presentPaletteRgb8_[index * 3u + channel] =
                    normalizeVga6ToRgb8(
                        presentPaletteRgb6_[index * 3u + channel]);
        const auto& decode = srgbToLinearQ16();
        for (size_t component = 0;
             component < presentPaletteRgb8_.size(); ++component)
            presentPaletteLinearQ16_[component] =
                decode[presentPaletteRgb8_[component]];
        hasPresentPalette_ = true;
    }

    bool hasCameraLightingGeometryAt(uint32_t x, uint32_t y) const noexcept {
        if (lightingSampleGeneration_ == 0 || rasterScale_ == 0)
            return false;
        const size_t logicalPixel =
            static_cast<size_t>(y) * kLogicalWidth + x;
        const auto hasCurrentSample = [this](const auto& samples,
                                             size_t index) {
            return index < samples.size() &&
                   samples[index].generation == lightingSampleGeneration_;
        };
        if (activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE &&
            logicalPixel < adaptiveCandidateMap_.size()) {
            const uint32_t encodedSlot = adaptiveCandidateMap_[logicalPixel];
            if (encodedSlot != 0) {
                const size_t first = static_cast<size_t>(encodedSlot - 1u) *
                    kAdaptiveRefinementSamples;
                for (uint32_t sample = 0;
                     sample < kAdaptiveRefinementSamples; ++sample)
                    if (hasCurrentSample(refinementHdrSamples_, first + sample))
                        return true;
                return false;
            }
        }
        for (uint32_t sy = 0; sy < rasterScale_; ++sy) {
            for (uint32_t sx = 0; sx < rasterScale_; ++sx) {
                const size_t sample =
                    static_cast<size_t>(y * rasterScale_ + sy) * pitch_ +
                    x * rasterScale_ + sx;
                if (hasCurrentSample(lightingHdrSamples_, sample))
                    return true;
            }
        }
        return false;
    }

    bool cacheCameraLightingBackground(const uint8_t* indexedFrame,
                                       uint32_t rowStride) {
        constexpr size_t requiredRgbaBytes =
            static_cast<size_t>(kLogicalWidth) * kLogicalHeight * 4u;
        if (!indexedFrame || rowStride < kLogicalWidth ||
            !hasPresentPalette_ || rgbaOutput_.size() != requiredRgbaBytes)
            return false;
        const bool recolorP3History = p3ScreenRollHistoryEnabled_ &&
            cameraProjectionProfile_.scene_id == VK_RENDER_SCENE_P3 &&
            screenRollLightingHistory_.configured();
        const bool uniformPalette =
            isUniformPalette(presentPaletteRgb6_.data());
        for (uint32_t y = 0; y < kLogicalHeight; ++y) {
            const uint8_t* source =
                indexedFrame + static_cast<size_t>(y) * rowStride;
            uint8_t* destination = rgbaOutput_.data() +
                static_cast<size_t>(y) * kLogicalWidth * 4u;
            for (uint32_t x = 0; x < kLogicalWidth; ++x) {
                /* P3's camera geometry is the source of a lighting response,
                 * not a display-space silhouette. Its output pixels are
                 * screen-rolled indexed samples, so use the recorded source
                 * response below instead of stamping the current mesh mask
                 * over the historical tunnel image. */
                if (!recolorP3History && hasCameraLightingGeometryAt(x, y)) {
                    if (cameraProjectionProfile_.scene_id !=
                            VK_RENDER_SCENE_P3 || rasterScale_ == 0 ||
                        pitch_ < width_ || width_ < kLogicalWidth ||
                        height_ < kLogicalHeight)
                        continue;
                    const size_t logicalPixel =
                        static_cast<size_t>(y) * kLogicalWidth + x;
                    const uint32_t encodedSlot =
                        activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE &&
                                logicalPixel < adaptiveCandidateMap_.size()
                            ? adaptiveCandidateMap_[logicalPixel] : 0;
                    const bool refined = encodedSlot != 0;
                    const uint32_t sampleCount = refined
                        ? kAdaptiveRefinementSamples
                        : rasterScale_ * rasterScale_;
                    const size_t refinementBase = refined
                        ? static_cast<size_t>(encodedSlot - 1u) *
                              kAdaptiveRefinementSamples
                        : 0;
                    double lightingRadiance[3]{};
                    for (uint32_t sampleIndex = 0;
                         sampleIndex < sampleCount; ++sampleIndex) {
                        const LightingHdrSample* lighting = nullptr;
                        if (refined) {
                            const size_t sample = refinementBase + sampleIndex;
                            if (sample < refinementHdrSamples_.size())
                                lighting = &refinementHdrSamples_[sample];
                        } else {
                            const uint32_t sx = sampleIndex % rasterScale_;
                            const uint32_t sy = sampleIndex / rasterScale_;
                            const size_t sample =
                                static_cast<size_t>(y * rasterScale_ + sy) *
                                    pitch_ + x * rasterScale_ + sx;
                            if (sample < lightingHdrSamples_.size())
                                lighting = &lightingHdrSamples_[sample];
                        }
                        if (!lighting || lighting->generation !=
                                             lightingSampleGeneration_)
                            continue;
                        for (uint32_t channel = 0; channel < 3; ++channel)
                            lightingRadiance[channel] +=
                                lighting->radiance[channel];
                    }
                    const size_t sourcePaletteOffset =
                        static_cast<size_t>(source[x]) * 3u;
                    for (uint32_t channel = 0; channel < 3; ++channel) {
                        const double linearRadiance =
                            presentPaletteLinearQ16_[sourcePaletteOffset +
                                                     channel] / 65535.0 +
                            lightingRadiance[channel] / sampleCount;
                        const uint16_t mappedQ16 =
                            toneMapResolveComponent(linearRadiance);
                        destination[x * 4u + channel] =
                            workingComponentToSrgb(mappedQ16);
                    }
                    destination[x * 4u + 3u] = 255;
                    continue;
                }
                const size_t paletteOffset =
                    static_cast<size_t>(source[x]) * 3u;
                uint32_t logicalSlot = 0;
                uint8_t copiedPaletteIndex = 0;
                size_t sourcePixel = 0;
                if (recolorP3History && !uniformPalette &&
                    screenRollLightingHistory_.copiedPixel(
                        y, x, logicalSlot, copiedPaletteIndex, sourcePixel) &&
                    copiedPaletteIndex == source[x]) {
                    lightingMath::PaletteLightingResponse response{};
                    std::array<float, 3> linearRadiance{};
                    if (screenRollLightingHistory_.response(
                            logicalSlot, sourcePixel, response) &&
                        lightingMath::recomposePaletteLighting(
                            response,
                            presentPaletteLinearQ16_.data() + paletteOffset,
                            linearRadiance.data())) {
                        if (recolorP3History) {
                            for (uint32_t channel = 0; channel < 3; ++channel)
                                linearRadiance[channel] +=
                                    presentPaletteLinearQ16_[paletteOffset +
                                                             channel] /
                                    65535.0f;
                        }
                        for (uint32_t channel = 0; channel < 3; ++channel) {
                            const uint16_t mappedQ16 =
                                toneMapResolveComponent(
                                    linearRadiance[channel]);
                            destination[x * 4u + channel] =
                                workingComponentToSrgb(mappedQ16);
                        }
                        destination[x * 4u + 3u] = 255;
                        continue;
                    }
                }
                destination[x * 4u + 0] =
                    presentPaletteRgb8_[paletteOffset + 0];
                destination[x * 4u + 1] =
                    presentPaletteRgb8_[paletteOffset + 1];
                destination[x * 4u + 2] =
                    presentPaletteRgb8_[paletteOffset + 2];
                destination[x * 4u + 3] = 255;
            }
        }
        return true;
    }

    bool ensureIndexedOverlayScratch() {
        constexpr size_t logicalPixels =
            static_cast<size_t>(kLogicalWidth) * kLogicalHeight;
        if (indexedOverlayScratch_.size() == logicalPixels) return true;
        FrameStoragePlan storage = currentFrameStoragePlan();
        storage.indexedOverlayScratch = logicalPixels;
        if (!frameStorageWithinBudget(storage)) return false;
        std::vector<uint8_t> candidate;
        try {
            candidate.resize(logicalPixels);
        } catch (...) {
            return false;
        }
        storage.indexedOverlayScratch = candidate.capacity();
        if (!frameStorageWithinBudget(storage)) return false;
        indexedOverlayScratch_.swap(candidate);
        return true;
    }

    bool applyPendingIndexedSpanOverlays() {
        if (pendingIndexedSpanCount_ == 0) return true;
        constexpr size_t logicalPixels =
            static_cast<size_t>(kLogicalWidth) * kLogicalHeight;
        if (indexedFallbackSnapshot_.size() != logicalPixels ||
            indexedOverlayScratch_.size() != logicalPixels ||
            !hasPresentPalette_ || rgbaOutput_.size() != logicalPixels * 4u)
            return false;
        constexpr size_t coverageWordCount =
            (logicalPixels + 63u) / 64u;
        std::array<uint64_t, coverageWordCount> paneCoverage{};
        uint8_t* const targetPaletteIndices = indexedOverlayScratch_.data();
        for (size_t spanIndex = 0;
             spanIndex < pendingIndexedSpanCount_; ++spanIndex) {
            const VoodkaLegacyIndexedSpanV1& span =
                pendingIndexedSpans_[spanIndex];
            uint32_t paletteOffset = 0;
            if (span.operation == VOODKA_INDEXED_SPAN_ADD_OFFSET) {
                if (span.operand ==
                    static_cast<int32_t>(kP1BluePanePaletteOffset))
                    paletteOffset = kP1BluePanePaletteOffset;
                else if (span.operand ==
                         static_cast<int32_t>(kP1RedPanePaletteOffset))
                    paletteOffset = kP1RedPanePaletteOffset;
            }
            const bool blueSpan =
                (span.operation == VOODKA_INDEXED_SPAN_ADD_OFFSET &&
                 span.operand ==
                     static_cast<int32_t>(kP1BluePanePaletteOffset)) ||
                (span.operation == VOODKA_INDEXED_SPAN_SET &&
                 span.operand ==
                     static_cast<int32_t>(kP1BluePaneEdgePaletteIndex));
            const bool redSpan =
                (span.operation == VOODKA_INDEXED_SPAN_ADD_OFFSET &&
                 span.operand ==
                     static_cast<int32_t>(kP1RedPanePaletteOffset)) ||
                (span.operation == VOODKA_INDEXED_SPAN_SET &&
                 span.operand ==
                     static_cast<int32_t>(kP1RedPaneEdgePaletteIndex));
            if (!blueSpan && !redSpan) continue;
            const size_t spanEnd =
                static_cast<size_t>(span.pixel_offset) + span.pixel_count;
            const uint8_t edgeIndex = static_cast<uint8_t>(span.operand);
            for (size_t pixel = span.pixel_offset; pixel < spanEnd; ++pixel) {
                const uint64_t pixelMask =
                    UINT64_C(1) << (pixel & 63u);
                uint64_t& coverage = paneCoverage[pixel >> 6];
                uint8_t& targetIndex = targetPaletteIndices[pixel];
                if (span.operation == VOODKA_INDEXED_SPAN_SET) {
                    targetIndex = edgeIndex;
                } else {
                    const uint8_t sourceIndex =
                        (coverage & pixelMask) != 0
                            ? targetIndex : indexedFallbackSnapshot_[pixel];
                    targetIndex = static_cast<uint8_t>(
                        sourceIndex + paletteOffset);
                }
                coverage |= pixelMask;
            }
        }
        /* The indexed spans encode the authored pane silhouettes, including
         * their central gap. Their INDEX8 color transform selects a palette
         * color per pixel; blend that transmission over the lit image. */
        const uint32_t destinationOpacityQ16 =
            65535u - kP1GlassPaneOpacityQ16;
        const auto& linearToSrgb =
            voodka::render::linearQ16ToSrgb8V1();
        const auto& srgbToLinear = srgbToLinearQ16();
        const uint64_t inverseWeight = destinationOpacityQ16;
        const uint64_t tintWeight = kP1GlassPaneOpacityQ16;
        for (size_t pixel = 0; pixel < logicalPixels; ++pixel) {
            const uint64_t pixelMask = UINT64_C(1) << (pixel & 63u);
            const size_t word = pixel >> 6;
            if ((paneCoverage[word] & pixelMask) == 0) continue;

            const size_t outputOffset = pixel * 4u;
            const size_t paletteOffset =
                static_cast<size_t>(targetPaletteIndices[pixel]) * 3u;
            for (uint32_t channel = 0; channel < 3; ++channel) {
                const uint32_t tintLinear =
                    presentPaletteLinearQ16_[paletteOffset + channel];
                const uint32_t destinationLinear =
                    srgbToLinear[rgbaOutput_[outputOffset + channel]];
                const uint32_t compositeLinear =
                    static_cast<uint32_t>(
                        (static_cast<uint64_t>(destinationLinear) *
                             inverseWeight +
                         static_cast<uint64_t>(tintLinear) * tintWeight +
                         32767u) / 65535u);
                rgbaOutput_[outputOffset + channel] =
                    linearToSrgb[compositeLinear];
            }
            rgbaOutput_[outputOffset + 3] = 255;
        }
        pendingIndexedSpanCount_ = 0;
        pendingIndexedOverlaySnapshotReady_ = false;
        return true;
    }

    bool applyPendingCameraRevealMask(const uint8_t* indexedFrame,
                                      uint32_t rowStride) noexcept {
        if (!pendingCameraRevealMask_) return true;
        if (!indexedFrame || rowStride < kLogicalWidth ||
            rgbaOutput_.size() !=
                static_cast<size_t>(kLogicalWidth) * kLogicalHeight * 4u ||
            !hasPresentPalette_)
            return false;
        const auto& linearToSrgb =
            voodka::render::linearQ16ToSrgb8V1();
        const std::array<uint8_t, 3> paletteZeroSrgb{
            linearToSrgb[presentPaletteLinearQ16_[0]],
            linearToSrgb[presentPaletteLinearQ16_[1]],
            linearToSrgb[presentPaletteLinearQ16_[2]]};
        for (uint32_t y = 0; y < kLogicalHeight; ++y) {
            const uint8_t* const maskRow =
                indexedFrame + static_cast<size_t>(y) * rowStride;
            uint8_t* const outputRow = rgbaOutput_.data() +
                static_cast<size_t>(y) * kLogicalWidth * 4u;
            for (uint32_t x = 0; x < kLogicalWidth; ++x) {
                if (maskRow[x] != 0) continue;
                outputRow[x * 4u + 0] = paletteZeroSrgb[0];
                outputRow[x * 4u + 1] = paletteZeroSrgb[1];
                outputRow[x * 4u + 2] = paletteZeroSrgb[2];
            }
        }
        pendingCameraRevealMask_ = false;
        return true;
    }

    bool restoreExactFallbackSnapshot(const uint8_t* indexedFrame,
                                      uint32_t rowStride,
                                      const uint8_t* paletteRgb6,
                                      bool copyIndexedSnapshot) {
        constexpr size_t requiredBytes =
            static_cast<size_t>(kLogicalWidth) * kLogicalHeight;
        if (!indexedFrame || rowStride < kLogicalWidth ||
            !paletteRgb6 ||
            (copyIndexedSnapshot &&
             indexedFallbackSnapshot_.size() != requiredBytes) ||
            pendingSpriteFailure_)
            return false;
        uint8_t* const target = const_cast<uint8_t*>(indexedFrame);
        if (copyIndexedSnapshot) {
            for (uint32_t y = 0; y < kLogicalHeight; ++y)
                std::memcpy(target + static_cast<size_t>(y) * rowStride,
                            indexedFallbackSnapshot_.data() +
                                static_cast<size_t>(y) * kLogicalWidth,
                            kLogicalWidth);
        }

        if (pendingIndexedSpanCount_ != 0) {
            VoodkaLegacyIndexedSpanBatchV1 batch{
                sizeof(VoodkaLegacyIndexedSpanBatchV1),
                VOODKA_INDEXED_SPAN_BATCH_VERSION_1,
                pendingIndexedSpans_.data(),
                static_cast<uint32_t>(pendingIndexedSpanCount_), 0};
            const uint64_t targetByteLength =
                static_cast<uint64_t>(kLogicalHeight - 1u) * rowStride +
                kLogicalWidth;
            if (voodka::render::indexedSpanBatchScalarV1(
                    target, targetByteLength, batch) !=
                VOODKA_SPRITE_STATUS_DRAWN)
                return false;
            pendingIndexedSpanCount_ = 0;
            pendingIndexedOverlaySnapshotReady_ = false;
        }

        if (hasPendingGenericSprites()) {
            constexpr size_t requiredRgbaBytes = requiredBytes * 4u;
            if (outputMode_ != VK_ENHANCED_OUTPUT_RGBA8 ||
                rgbaOutput_.size() != requiredRgbaBytes)
                return false;
            cachePresentPalette(paletteRgb6);
            for (uint32_t y = 0; y < kLogicalHeight; ++y) {
                for (uint32_t x = 0; x < kLogicalWidth; ++x) {
                    const size_t index =
                        static_cast<size_t>(y) * rowStride + x;
                    const size_t destination = index * 4u;
                    const size_t paletteOffset =
                        static_cast<size_t>(target[index]) * 3u;
                    rgbaOutput_[destination + 0] =
                        presentPaletteRgb8_[paletteOffset + 0];
                    rgbaOutput_[destination + 1] =
                        presentPaletteRgb8_[paletteOffset + 1];
                    rgbaOutput_[destination + 2] =
                        presentPaletteRgb8_[paletteOffset + 2];
                    rgbaOutput_[destination + 3] = 255;
                }
            }
            uint64_t paletteIdentity = UINT64_C(1469598103934665603);
            for (size_t ordinal = 0; ordinal < pendingSpriteCount_; ++ordinal) {
                PendingLegacySprite& pending = pendingSprites_[ordinal];
                if (pending.generic) continue;
                std::memcpy(pending.palette.data(), paletteRgb6,
                            pending.palette.size());
                pending.paletteIdentity = paletteIdentity;
                for (uint8_t component : pending.palette) {
                    pending.paletteIdentity ^= component;
                    pending.paletteIdentity *= UINT64_C(1099511628211);
                }
                pending.paletteEpoch = 0;
            }
            if (!applyPendingSpritesLinear(false)) {
                discardPendingLegacySprites();
                return false;
            }
            rgbaFrameReady_ = true;
            return true;
        }

        for (size_t ordinal = 0; ordinal < pendingSpriteCount_; ++ordinal) {
            VoodkaLegacyIndexedSpriteV1 operation =
                pendingSprites_[ordinal].operation;
            operation.target = target;
            operation.target_byte_length =
                static_cast<uint64_t>(kLogicalHeight - 1u) * rowStride +
                kLogicalWidth;
            operation.target_width = kLogicalWidth;
            operation.target_height = kLogicalHeight;
            operation.target_row_stride_bytes = rowStride;
            if (voodka::render::indexedSpriteBlitScalarV1(operation) !=
                VOODKA_SPRITE_STATUS_DRAWN) {
                discardPendingLegacySprites();
                return false;
            }
        }
        discardPendingLegacySprites();
        return true;
    }

    static bool isUniformPalette(const uint8_t* paletteRgb6) {
        if (!paletteRgb6) return false;
        for (size_t entry = 1; entry < 256; ++entry) {
            if (std::memcmp(paletteRgb6, paletteRgb6 + entry * 3u, 3u) != 0)
                return false;
        }
        return true;
    }

#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    uint32_t copyVisibilityBufferStats(
        VoodkaEnhancedVisibilityBufferStatsTestV1* stats) const {
        if (!stats || !hasLastVisibilityBufferStats_) return 0;
        *stats = {};
        stats->struct_size = sizeof(*stats);
        stats->version = VK_ENHANCED_VISIBILITY_STATS_TEST_VERSION_1;
        stats->requested_mode = lastVisibilityBufferStats_.requestedMode;
        stats->active_mode = lastVisibilityBufferStats_.activeMode;
        stats->fallback_reason = lastVisibilityBufferStats_.fallbackReason;
        stats->covered_fragments =
            lastVisibilityBufferStats_.coveredFragments;
        stats->visible_fragments =
            lastVisibilityBufferStats_.visibleFragments;
        stats->visibility_bytes =
            lastVisibilityBufferStats_.visibilityBytes;
        return 1;
    }
#endif

    static bool sameShadowSettings(
        const VoodkaEnhancedShadowSettingsV2& a,
        const VoodkaEnhancedShadowSettingsV2& b) {
        return a.map_width == b.map_width &&
               a.map_height == b.map_height &&
               a.directional_cascade_count ==
                   b.directional_cascade_count &&
               a.pcf_radius_texels == b.pcf_radius_texels &&
               a.cascade_split_lambda == b.cascade_split_lambda &&
               a.cascade_overlap_fraction == b.cascade_overlap_fraction &&
               a.directional_padding_m == b.directional_padding_m &&
               a.spot_near_m == b.spot_near_m;
    }

    bool sameDirectionalCascadeCamera() const {
        if (!shadowUseDirectionalCascades_)
            return !shadowCachedDirectionalCascades_;
        if (!shadowCachedDirectionalCascades_ ||
            shadowLightIndex_ >= lightingLights_.size() ||
            shadowViewCount_ != shadowSettings_.directional_cascade_count ||
            cameraProjection_.focalX <= 0.0 ||
            cameraProjection_.focalY <= 0.0)
            return false;
        const double tangentHalfHorizontalFov = std::max(
            cameraProjection_.centerX,
            cameraProjection_.viewportWidth - cameraProjection_.centerX) /
            cameraProjection_.focalX;
        const double tangentHalfVerticalFov = std::max(
            cameraProjection_.centerY,
            cameraProjection_.viewportHeight - cameraProjection_.centerY) /
            cameraProjection_.focalY;
        if (!std::isfinite(tangentHalfHorizontalFov) ||
            !std::isfinite(tangentHalfVerticalFov))
            return false;
        const double nearDepth = lightingFrame_.depth.near_m;
        const double farDepth = lightingFrame_.depth.far_m;
        const auto& light = lightingLights_[shadowLightIndex_];
        for (uint32_t cascade = 0;
             cascade < shadowSettings_.directional_cascade_count; ++cascade) {
            const double normalizedNear =
                static_cast<double>(cascade) /
                shadowSettings_.directional_cascade_count;
            const double normalizedFar =
                static_cast<double>(cascade + 1u) /
                shadowSettings_.directional_cascade_count;
            shadowMaps::DirectionalCascadeFit fit{};
            for (size_t axis = 0; axis < 3; ++axis)
                fit.camera_position_world_m[axis] =
                    lightingResolve_.camera_position_world_m[axis];
            fit.tangent_half_horizontal_fov =
                tangentHalfHorizontalFov;
            fit.tangent_half_vertical_fov = tangentHalfVerticalFov;
            fit.receiver_near_depth_m = cascade == 0
                ? nearDepth
                : shadowMaps::practicalCascadeSplit(
                      nearDepth, farDepth, normalizedNear,
                      shadowSettings_.cascade_split_lambda);
            fit.receiver_far_depth_m = shadowMaps::practicalCascadeSplit(
                nearDepth, farDepth, normalizedFar,
                shadowSettings_.cascade_split_lambda);
            if (!shadowMaps::directionalCascadeFitMatches(
                    shadowViews_[cascade], light, shadowSettings_, fit))
                return false;
        }
        return true;
    }

    static bool sameShadowLight(
        const VoodkaEnhancedLightingLightV1& a,
        const VoodkaEnhancedLightingLightV1& b) {
        if (a.type != b.type || a.mobility != b.mobility ||
            a.casts_shadow != b.casts_shadow || a.stable_id != b.stable_id ||
            a.revision != b.revision ||
            a.radiometric_value != b.radiometric_value ||
            a.range_m != b.range_m || a.source_radius_m != b.source_radius_m ||
            a.inner_cone_cos != b.inner_cone_cos ||
            a.outer_cone_cos != b.outer_cone_cos)
            return false;
        for (size_t axis = 0; axis < 3; ++axis) {
            if (a.position_world_m[axis] != b.position_world_m[axis] ||
                a.direction_world[axis] != b.direction_world[axis] ||
                a.color_linear_rgb[axis] != b.color_linear_rgb[axis] ||
                a.axis_u_world[axis] != b.axis_u_world[axis] ||
                a.axis_v_world[axis] != b.axis_v_world[axis])
                return false;
        }
        return a.area_size_m[0] == b.area_size_m[0] &&
               a.area_size_m[1] == b.area_size_m[1];
    }

    ShadowCasterKey makeShadowCasterKey(
        const LightingCommandInput& input) const {
        ShadowCasterKey key{};
        key.instanceId = input.triangle.instance_id;
        key.primitiveId = input.triangle.primitive_id;
        key.geometryRevision = input.triangle.geometry_revision;
        const uint32_t materialIndex = input.triangle.material_index;
        if (materialIndex < lightingMaterials_.size()) {
            const VoodkaEnhancedLightingMaterialV1& material =
                lightingMaterials_[materialIndex];
            key.materialId = material.stable_id;
            key.materialRevision = material.revision;
            key.materialCullMode = material.cull_mode;
        }
        for (size_t vertex = 0; vertex < 3; ++vertex)
            for (size_t axis = 0; axis < 3; ++axis)
                key.position[vertex * 3u + axis] =
                    input.triangle.vertex[vertex].position_world_m[axis];
        return key;
    }

    bool shadowCasterCacheMatches() const {
        if (shadowCasterKeys_.size() != lightingInputs_.size()) return false;
        for (size_t index = 0; index < lightingInputs_.size(); ++index) {
            const ShadowCasterKey current =
                makeShadowCasterKey(lightingInputs_[index]);
            const ShadowCasterKey& cached = shadowCasterKeys_[index];
            if (current.instanceId != cached.instanceId ||
                current.primitiveId != cached.primitiveId ||
                current.geometryRevision != cached.geometryRevision ||
                current.materialId != cached.materialId ||
                current.materialRevision != cached.materialRevision ||
                current.materialCullMode != cached.materialCullMode)
                return false;
            for (size_t component = 0; component < 9; ++component)
                if (current.position[component] !=
                    cached.position[component])
                    return false;
        }
        return true;
    }

    uint32_t shadowCacheInvalidationReason() const {
        if (!shadowCacheValid_) return VK_ENHANCED_SHADOW_CACHE_INVALID_TEST;
        if (!sameShadowSettings(shadowSettings_, shadowCachedSettings_) ||
            shadowUseDirectionalCascades_ !=
                shadowCachedDirectionalCascades_)
            return VK_ENHANCED_SHADOW_CACHE_SETTINGS_TEST;
        if (lightingFrame_.depth.constant_bias_m !=
                shadowCachedConstantBiasMeters_ ||
            lightingFrame_.depth.max_bias_m !=
                shadowCachedMaximumBiasMeters_ ||
            lightingFrame_.depth.slope_bias_scale !=
                shadowCachedSlopeBiasScale_)
            return VK_ENHANCED_SHADOW_CACHE_SETTINGS_TEST;
        if (shadowLightIndex_ >= lightingLights_.size() ||
            !sameShadowLight(lightingLights_[shadowLightIndex_],
                             shadowCachedLight_))
            return VK_ENHANCED_SHADOW_CACHE_LIGHT_TEST;
        if (lightingFrame_.scene_revision != shadowCachedSceneRevision_ ||
            lightingFrame_.lighting_revision !=
                shadowCachedLightingRevision_)
            return VK_ENHANCED_SHADOW_CACHE_SCENE_TEST;
        if (shadowLightIndex_ < lightingLights_.size() &&
            lightingLights_[shadowLightIndex_].type ==
                VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL &&
            shadowUseDirectionalCascades_ &&
            !sameDirectionalCascadeCamera())
            return VK_ENHANCED_SHADOW_CACHE_CAMERA_TEST;
        return shadowCasterCacheMatches()
            ? 0u : VK_ENHANCED_SHADOW_CACHE_CASTER_TEST;
    }

    bool buildLightingShadowMap() {
        shadowMapActive_ = false;
        if (!lightingFrameActive_ || shadowLightIndex_ == kNoLightingInput)
            return true;
        if (shadowLightIndex_ >= lightingLights_.size()) return false;
        const VoodkaEnhancedLightingLightV1& light =
            lightingLights_[shadowLightIndex_];
        if (rayShadowLightActive_) {
            return light.casts_shadow != 0 &&
                (light.type == VK_ENHANCED_LIGHTING_LIGHT_POINT ||
                 light.type == VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE);
        }
        frameShadowMapStats_.shadowEnabled = 1;
        uint32_t invalidationReason =
            shadowCacheInvalidationReason();
        if (light.mobility == VK_ENHANCED_LIGHTING_MOBILITY_DYNAMIC)
            invalidationReason = VK_ENHANCED_SHADOW_CACHE_DYNAMIC_TEST;
        if (light.mobility == VK_ENHANCED_LIGHTING_MOBILITY_STATIC &&
            invalidationReason == 0) {
            frameShadowMapStats_.cacheHit = 1;
            frameShadowMapStats_.build = shadowCachedBuildStats_;
            frameShadowMapStats_.mapWidth = shadowViews_[0].width;
            frameShadowMapStats_.mapHeight = shadowViews_[0].height;
            frameShadowMapStats_.cascadeCount = shadowViewCount_;
            shadowMapActive_ = true;
            return true;
        }

        frameShadowMapStats_.invalidationReason = invalidationReason;
        shadowCacheValid_ = false;
        const size_t mapSamples =
            static_cast<size_t>(shadowSettings_.map_width) *
            shadowSettings_.map_height;
        const bool directionalCascades =
            shadowUseDirectionalCascades_ &&
            light.type == VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL;
        const uint32_t mapCount = directionalCascades
            ? shadowSettings_.directional_cascade_count : 1u;
        if (mapSamples == 0 || mapCount == 0 ||
            mapSamples > std::numeric_limits<size_t>::max() / mapCount ||
            shadowDepth_.size() < mapSamples * mapCount)
            return false;
        shadowMaps::BuildStats buildStats{};
        const auto buildStart = RendererClock::now();
        const void* triangleData = lightingInputs_.empty()
            ? nullptr : static_cast<const void*>(&lightingInputs_[0].triangle);
        shadowViewCount_ = 0;
        if (directionalCascades) {
            const double tangentHalfHorizontalFov = std::max(
                cameraProjection_.centerX,
                cameraProjection_.viewportWidth - cameraProjection_.centerX) /
                cameraProjection_.focalX;
            const double tangentHalfVerticalFov = std::max(
                cameraProjection_.centerY,
                cameraProjection_.viewportHeight - cameraProjection_.centerY) /
                cameraProjection_.focalY;
            if (!std::isfinite(tangentHalfHorizontalFov) ||
                !std::isfinite(tangentHalfVerticalFov) ||
                !(cameraProjection_.focalX > 0.0) ||
                !(cameraProjection_.focalY > 0.0) ||
                !(tangentHalfHorizontalFov > 0.0) ||
                !(tangentHalfVerticalFov > 0.0))
                return false;
            for (size_t axis = 0; axis < 3; ++axis)
                if (!std::isfinite(
                        lightingResolve_.camera_position_world_m[axis]))
                    return false;
            const double nearDepth = lightingFrame_.depth.near_m;
            const double farDepth = lightingFrame_.depth.far_m;
            shadowMaps::BuildStats aggregateStats{};
            for (uint32_t cascade = 0; cascade < mapCount; ++cascade) {
                const double normalizedNear =
                    static_cast<double>(cascade) / mapCount;
                const double normalizedFar =
                    static_cast<double>(cascade + 1u) / mapCount;
                const double splitNear = cascade == 0
                    ? nearDepth
                    : shadowMaps::practicalCascadeSplit(
                          nearDepth, farDepth, normalizedNear,
                          shadowSettings_.cascade_split_lambda);
                const double splitFar = shadowMaps::practicalCascadeSplit(
                    nearDepth, farDepth, normalizedFar,
                    shadowSettings_.cascade_split_lambda);
                shadowMaps::DirectionalCascadeFit fit{};
                for (size_t axis = 0; axis < 3; ++axis)
                    fit.camera_position_world_m[axis] =
                        lightingResolve_.camera_position_world_m[axis];
                fit.tangent_half_horizontal_fov =
                    tangentHalfHorizontalFov;
                fit.tangent_half_vertical_fov = tangentHalfVerticalFov;
                fit.receiver_near_depth_m = splitNear;
                fit.receiver_far_depth_m = splitFar;
                shadowMaps::BuildStats cascadeStats{};
                if (!std::isfinite(splitNear) || !std::isfinite(splitFar) ||
                    !shadowMaps::buildDirectionalCascadeMap(
                        triangleData, sizeof(LightingCommandInput),
                        lightingInputs_.size(), light, shadowSettings_, fit,
                        shadowDepth_.data() +
                            static_cast<size_t>(cascade) * mapSamples,
                        mapSamples, shadowViews_[cascade], cascadeStats))
                    return false;
                aggregateStats.source_triangles +=
                    cascadeStats.source_triangles;
                aggregateStats.clipped_triangles +=
                    cascadeStats.clipped_triangles;
                aggregateStats.rasterized_triangles +=
                    cascadeStats.rasterized_triangles;
                aggregateStats.depth_writes += cascadeStats.depth_writes;
            }
            buildStats = aggregateStats;
            shadowViewCount_ = mapCount;
        } else {
            VoodkaEnhancedShadowSettingsV1 settingsV1{};
            settingsV1.struct_size = sizeof(settingsV1);
            settingsV1.version = VK_ENHANCED_SHADOW_SETTINGS_VERSION_1;
            settingsV1.map_width = shadowSettings_.map_width;
            settingsV1.map_height = shadowSettings_.map_height;
            settingsV1.directional_padding_m =
                shadowSettings_.directional_padding_m;
            settingsV1.spot_near_m = shadowSettings_.spot_near_m;
            if (!shadowMaps::buildMap(
                    triangleData, sizeof(LightingCommandInput),
                    lightingInputs_.size(), light, settingsV1,
                    shadowDepth_.data(), mapSamples, shadowViews_[0],
                    buildStats))
                return false;
            shadowViewCount_ = 1;
        }
        frameShadowMapStats_.buildWallNanoseconds =
            elapsedNanoseconds(buildStart, RendererClock::now());
        frameShadowMapStats_.mapWidth = shadowViews_[0].width;
        frameShadowMapStats_.mapHeight = shadowViews_[0].height;
        frameShadowMapStats_.cascadeCount = shadowViewCount_;
        frameShadowMapStats_.build = buildStats;
        shadowMapActive_ = true;
        if (light.mobility == VK_ENHANCED_LIGHTING_MOBILITY_STATIC) {
            shadowCasterKeys_.clear();
            for (const LightingCommandInput& input : lightingInputs_)
                shadowCasterKeys_.push_back(makeShadowCasterKey(input));
            shadowCachedSceneRevision_ = lightingFrame_.scene_revision;
            shadowCachedLightingRevision_ =
                lightingFrame_.lighting_revision;
            shadowCachedLight_ = light;
            shadowCachedSettings_ = shadowSettings_;
            shadowCachedDirectionalCascades_ =
                shadowUseDirectionalCascades_;
            shadowCachedConstantBiasMeters_ =
                lightingFrame_.depth.constant_bias_m;
            shadowCachedMaximumBiasMeters_ =
                lightingFrame_.depth.max_bias_m;
            shadowCachedSlopeBiasScale_ =
                lightingFrame_.depth.slope_bias_scale;
            shadowCachedBuildStats_ = buildStats;
            shadowCacheValid_ = true;
        }
        return true;
    }

    bool buildLightingRayBvh() {
        rayShadowReady_ = false;
        if (!rayShadowLightActive_) return true;
        if (!lightingFrameActive_ || shadowLightIndex_ >= lightingLights_.size() ||
            rayShadowSettings_.enabled == 0)
            return false;

        const size_t triangleCount = lightingInputs_.size();
        if (rayShadowTriangles_.capacity() < triangleCount) {
            FrameStoragePlan storage = currentFrameStoragePlan();
            storage.rayShadowTriangles = triangleCount;
            if (!frameStorageWithinBudget(storage)) return false;
            try {
                rayShadowTriangles_.reserve(triangleCount);
            } catch (...) {
                return false;
            }
            if (!frameStorageWithinBudget(currentFrameStoragePlan()))
                return false;
        }
        const size_t requiredBvhBytes =
            rayShadows::TriangleBvh::requiredStorageBytesFor(triangleCount);
        if (requiredBvhBytes == std::numeric_limits<size_t>::max())
            return false;
        const size_t currentBvhBytes = rayShadowBvh_.storageBytes();
        const size_t additionalBvhBytes = requiredBvhBytes > currentBvhBytes
            ? requiredBvhBytes - currentBvhBytes : 0;
        if (!frameStorageWithinBudget(currentFrameStoragePlan(),
                                      additionalBvhBytes) ||
            !rayShadowBvh_.reserveForTriangles(triangleCount) ||
            !frameStorageWithinBudget(currentFrameStoragePlan()))
            return false;

        rayShadowTriangles_.resize(triangleCount);
        for (size_t index = 0; index < triangleCount; ++index) {
            const VoodkaEnhancedLightingTriangleV1& source =
                lightingInputs_[index].triangle;
            rayShadows::Triangle& target = rayShadowTriangles_[index];
            target.instance_id = source.instance_id;
            target.primitive_id = source.primitive_id;
            if (source.material_index >= lightingMaterials_.size()) return false;
            target.cull_mode = static_cast<rayShadows::TriangleCullMode>(
                lightingMaterials_[source.material_index].cull_mode);
            for (size_t vertex = 0; vertex < 3; ++vertex) {
                target.vertex[vertex] = {
                    source.vertex[vertex].position_world_m[0],
                    source.vertex[vertex].position_world_m[1],
                    source.vertex[vertex].position_world_m[2]};
            }
        }

        const auto updateStart = RendererClock::now();
        const rayShadows::UpdateResult update = rayShadowBvh_.update(
            rayShadowTriangles_.data(), rayShadowTriangles_.size());
        frameRayShadowStats_.bvh_update_wall_ns =
            elapsedNanoseconds(updateStart, RendererClock::now());
        if (update == rayShadows::UpdateResult::Failed) return false;
        rayShadowReady_ = true;
        return true;
    }

    bool prepareLightingVisibilityData() {
        return buildLightingShadowMap() && buildLightingRayBvh();
    }

    void finalizeRayShadowStats() noexcept {
        VoodkaEnhancedRayShadowStatsTestV1 stats = frameRayShadowStats_;
        stats.struct_size = sizeof(stats);
        stats.version = VK_ENHANCED_RAY_SHADOW_STATS_TEST_VERSION_1;
        stats.tile_count = rayTileCount_;
        for (uint32_t tile = 0; tile < rayTileCount_; ++tile) {
            const RayTileStats& tileStats = rayTileStats_[tile];
            stats.rays += tileStats.rays;
            stats.samples += tileStats.samples;
            stats.node_tests += tileStats.nodeTests;
            stats.triangle_tests += tileStats.triangleTests;
            stats.maximum_rays_in_tile = std::max(
                stats.maximum_rays_in_tile,
                static_cast<uint32_t>(std::min<uint64_t>(
                    tileStats.rays, std::numeric_limits<uint32_t>::max())));
            if (tileStats.budgetDrops != 0)
                ++stats.budget_exhausted_tiles;
        }
        stats.bvh_rebuilds = rayShadowBvh_.rebuildCount();
        stats.bvh_refits = rayShadowBvh_.refitCount();
        stats.bvh_reuses = rayShadowBvh_.reuseCount();
        stats.bvh_bytes = rayShadowBvh_.storageBytes();
        lastRayShadowStats_ = stats;
        hasLastRayShadowStats_ = true;
    }

    struct PendingLegacySprite {
        bool generic = false;
        bool projective = false;
        VoodkaLegacyIndexedSpriteV1 operation{};
        VoodkaSpriteAssetViewV1 genericAsset{};
        VoodkaSpriteCommandV1 genericCommand{};
        VoodkaSpriteProjectedPolygonV1 genericPolygon{};
        std::array<uint8_t, 768> palette{};
        uint64_t paletteIdentity = 0;
        uint64_t paletteEpoch = 0;
    };

    void discardPendingLegacySprites() noexcept {
        pendingSpriteCount_ = 0;
        pendingIndexedSpanCount_ = 0;
        pendingSpriteFailure_ = false;
        expectedIndexedReady_ = false;
        pendingCameraSourceOverlaysForNextFrame_ = false;
        pendingIndexedOverlaySnapshotReady_ = false;
        pendingCameraRevealMask_ = false;
    }

    bool hasPendingGenericSprites() const noexcept {
        for (size_t i = 0; i < pendingSpriteCount_; ++i)
            if (pendingSprites_[i].generic) return true;
        return false;
    }

    void retainPendingGenericSprites() noexcept {
        size_t retained = 0;
        for (size_t i = 0; i < pendingSpriteCount_; ++i) {
            if (!pendingSprites_[i].generic) continue;
            if (retained != i)
                pendingSprites_[retained] = pendingSprites_[i];
            pendingSprites_[retained].genericAsset.palette =
                pendingSprites_[retained].genericAsset.pixel_format ==
                        VOODKA_SPRITE_PIXEL_INDEX8
                    ? pendingSprites_[retained].palette.data()
                    : nullptr;
            ++retained;
        }
        pendingSpriteCount_ = retained;
        pendingIndexedSpanCount_ = 0;
        pendingSpriteFailure_ = false;
        expectedIndexedReady_ = false;
        pendingCameraSourceOverlaysForNextFrame_ = false;
        pendingIndexedOverlaySnapshotReady_ = false;
        pendingCameraRevealMask_ = false;
    }

    bool ensureSpriteLinearScratch() {
        constexpr size_t pixelCount =
            static_cast<size_t>(kLogicalWidth) * kLogicalHeight;
        if (spriteLinearScratch_.size() == pixelCount) return true;
        FrameStoragePlan storage = currentFrameStoragePlan();
        storage.spriteLinearScratch = pixelCount;
        if (!frameStorageWithinBudget(storage)) return false;
        std::vector<VoodkaRgba16LinearPremultiplied> candidate;
        try {
            candidate.resize(pixelCount);
        } catch (...) {
            return false;
        }
        storage.spriteLinearScratch = candidate.capacity();
        if (!frameStorageWithinBudget(storage)) return false;
        spriteLinearScratch_.swap(candidate);
        return true;
    }

    bool ensureSpriteDepthScratch() {
        constexpr size_t pixelCount =
            static_cast<size_t>(kLogicalWidth) * kLogicalHeight;
        if (spriteDepthScratch_.size() == pixelCount) return true;
        FrameStoragePlan storage = currentFrameStoragePlan();
        storage.spriteDepthScratch = pixelCount;
        if (!frameStorageWithinBudget(storage)) return false;
        std::vector<float> candidate;
        try {
            candidate.resize(pixelCount);
        } catch (...) {
            return false;
        }
        storage.spriteDepthScratch = candidate.capacity();
        if (!frameStorageWithinBudget(storage)) return false;
        spriteDepthScratch_.swap(candidate);
        return true;
    }

    bool applyLegacySpriteToExpectedIndexed(
        const PendingLegacySprite& pending) noexcept {
        if (expectedIndexedOutput_.size() !=
            static_cast<size_t>(kLogicalWidth) * kLogicalHeight)
            return false;
        VoodkaLegacyIndexedSpriteV1 expected = pending.operation;
        expected.target = expectedIndexedOutput_.data();
        expected.target_byte_length = expectedIndexedOutput_.size();
        expected.target_width = kLogicalWidth;
        expected.target_height = kLogicalHeight;
        expected.target_row_stride_bytes = kLogicalWidth;
        return voodka::render::indexedSpriteBlitScalarV1(expected) ==
               VOODKA_SPRITE_STATUS_DRAWN;
    }

    bool initializeExpectedIndexedOutput() {
        if (outputMode_ != VK_ENHANCED_OUTPUT_RGBA8 || !frame_ ||
            !backbuffer_ ||
            expectedIndexedOutput_.size() !=
                static_cast<size_t>(kLogicalWidth) * kLogicalHeight ||
            frame_->pitch < kLogicalWidth)
            return false;
        for (uint32_t y = 0; y < kLogicalHeight; ++y)
            std::memcpy(expectedIndexedOutput_.data() +
                            static_cast<size_t>(y) * kLogicalWidth,
                        backbuffer_ + static_cast<size_t>(y) * frame_->pitch,
                        kLogicalWidth);
        expectedIndexedReady_ = true;
        for (size_t i = 0; i < pendingSpriteCount_; ++i) {
            if (pendingSprites_[i].generic) continue;
            if (!applyLegacySpriteToExpectedIndexed(pendingSprites_[i])) {
                expectedIndexedReady_ = false;
                return false;
            }
        }
        return true;
    }

    bool canPresentEnhancedFrame(const uint8_t* indexedFrame,
                                 uint32_t rowStride,
                                 const uint8_t* paletteRgb6) const {
        if (!expectedIndexedReady_ || pendingSpriteFailure_ || !indexedFrame ||
            !paletteRgb6 || rowStride < kLogicalWidth ||
            expectedIndexedOutput_.size() !=
                static_cast<size_t>(kLogicalWidth) * kLogicalHeight) {
            return false;
        }
        if (std::memcmp(framePaletteRgb6_.data(), paletteRgb6,
                        framePaletteRgb6_.size()) != 0)
            return false;
        // VGA palette writes are global and resolve the entire indexed image
        // at presentation time. A queued sprite that observed an intermediate
        // palette epoch cannot be replayed as a late truecolor layer safely.
        // Fall back to the final indexed resolve for that frame.
        for (size_t ordinal = 0; ordinal < pendingSpriteCount_; ++ordinal)
            if (!pendingSprites_[ordinal].generic &&
                std::memcmp(pendingSprites_[ordinal].palette.data(),
                            paletteRgb6, framePaletteRgb6_.size()) != 0)
                return false;
        for (uint32_t y = 0; y < kLogicalHeight; ++y)
            if (std::memcmp(expectedIndexedOutput_.data() +
                                static_cast<size_t>(y) * kLogicalWidth,
                            indexedFrame + static_cast<size_t>(y) * rowStride,
                            kLogicalWidth) != 0)
                return false;
        return true;
    }

    void makeLegacySpriteCommand(
        const PendingLegacySprite& pending, uint32_t ordinal,
        VoodkaSpriteAssetViewV1& asset,
        VoodkaSpriteCommandV1& command) const noexcept {
        const VoodkaLegacyIndexedSpriteV1& operation = pending.operation;
        asset = {};
        asset.struct_size = sizeof(asset);
        asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
        asset.pixels = operation.source;
        asset.byte_length = operation.source_byte_length;
        asset.content_identity = static_cast<uint64_t>(
            reinterpret_cast<uintptr_t>(operation.source));
        asset.width = operation.source_width;
        asset.height = operation.source_height;
        asset.row_stride_bytes = operation.source_row_stride_bytes;
        asset.pixel_format = VOODKA_SPRITE_PIXEL_INDEX8;
        asset.alpha_mode = operation.key_mode;
        asset.color_encoding = VOODKA_SPRITE_ENCODING_VGA_DAC6;
        asset.key_index = operation.key_index;
        asset.palette = pending.palette.data();
        asset.palette_byte_length = pending.palette.size();
        asset.palette_identity = pending.paletteIdentity;
        asset.palette_epoch = pending.paletteEpoch;
        asset.palette_format = VOODKA_SPRITE_PALETTE_DAC6_RGB;

        command = {};
        command.struct_size = sizeof(command);
        command.version = VOODKA_SPRITE_COMMAND_VERSION_1;
        command.transform[0] = 1.0;
        command.transform[2] = operation.destination_x;
        command.transform[4] = 1.0;
        command.transform[5] = operation.destination_y;
        command.clip_right = kLogicalWidth;
        command.clip_bottom = kLogicalHeight;
        command.source_width = operation.source_width;
        command.source_height = operation.source_height;
        command.sampler = VOODKA_SPRITE_FILTER_NEAREST;
        command.blend_mode = VOODKA_SPRITE_BLEND_SOURCE_OVER;
        command.coverage_mode = VOODKA_SPRITE_COVERAGE_BINARY;
        command.depth_policy = VOODKA_SPRITE_DEPTH_DISABLED;
        command.tint_linear_rgba[0] = 65535;
        command.tint_linear_rgba[1] = 65535;
        command.tint_linear_rgba[2] = 65535;
        command.tint_linear_rgba[3] = 65535;
        command.submission_ordinal = ordinal;
        command.index_operation = operation.index_operation;
        command.index_offset = operation.index_offset;
    }

    struct SpriteCompositeBounds {
        int32_t left = 0;
        int32_t top = 0;
        int32_t right = 0;
        int32_t bottom = 0;
    };

    bool spriteCommandBounds(const VoodkaSpriteCommandV1& command,
                             SpriteCompositeBounds& output) const noexcept {
        const double a = command.transform[0];
        const double c = command.transform[1];
        const double tx = command.transform[2];
        const double b = command.transform[3];
        const double d = command.transform[4];
        const double ty = command.transform[5];
        const double xs[4] = {0.0, static_cast<double>(command.source_width),
                              0.0, static_cast<double>(command.source_width)};
        const double ys[4] = {0.0, 0.0,
                              static_cast<double>(command.source_height),
                              static_cast<double>(command.source_height)};
        double minX = std::numeric_limits<double>::infinity();
        double minY = std::numeric_limits<double>::infinity();
        double maxX = -std::numeric_limits<double>::infinity();
        double maxY = -std::numeric_limits<double>::infinity();
        for (size_t corner = 0; corner < 4; ++corner) {
            const double x = a * xs[corner] + c * ys[corner] + tx;
            const double y = b * xs[corner] + d * ys[corner] + ty;
            if (!std::isfinite(x) || !std::isfinite(y) ||
                x < static_cast<double>(std::numeric_limits<int32_t>::min()) ||
                y < static_cast<double>(std::numeric_limits<int32_t>::min()) ||
                x > static_cast<double>(std::numeric_limits<int32_t>::max()) ||
                y > static_cast<double>(std::numeric_limits<int32_t>::max()))
                return false;
            minX = std::min(minX, x);
            minY = std::min(minY, y);
            maxX = std::max(maxX, x);
            maxY = std::max(maxY, y);
        }
        const int64_t left = std::max<int64_t>(
            {0, command.clip_left,
             static_cast<int64_t>(std::floor(minX))});
        const int64_t top = std::max<int64_t>(
            {0, command.clip_top,
             static_cast<int64_t>(std::floor(minY))});
        const int64_t right = std::min<int64_t>(
            {kLogicalWidth, command.clip_right,
             static_cast<int64_t>(std::ceil(maxX))});
        const int64_t bottom = std::min<int64_t>(
            {kLogicalHeight, command.clip_bottom,
             static_cast<int64_t>(std::ceil(maxY))});
        if (left >= right || top >= bottom) return false;
        output = {static_cast<int32_t>(left), static_cast<int32_t>(top),
                  static_cast<int32_t>(right), static_cast<int32_t>(bottom)};
        return true;
    }

    bool applyPendingSpritesLinear(bool genericOnly) {
        if (pendingSpriteCount_ == 0) return !pendingSpriteFailure_;
        bool hasDepthCommands = false;
        for (size_t ordinal = 0; ordinal < pendingSpriteCount_; ++ordinal) {
            const PendingLegacySprite& pending = pendingSprites_[ordinal];
            if (pending.generic &&
                pending.genericCommand.depth_policy !=
                    VOODKA_SPRITE_DEPTH_DISABLED)
                hasDepthCommands = true;
        }
        if ((!genericOnly && pendingSpriteFailure_) ||
            (genericOnly && hasDepthCommands) ||
            outputMode_ != VK_ENHANCED_OUTPUT_RGBA8 ||
            rgbaOutput_.size() !=
                static_cast<size_t>(kLogicalWidth) * kLogicalHeight * 4u ||
            !ensureSpriteLinearScratch() ||
            (hasDepthCommands && !ensureSpriteDepthScratch()))
            return false;

        std::array<VoodkaSpriteAssetViewV1,
                   kMaximumPendingLegacySprites> assets{};
        std::array<VoodkaSpriteCommandV1,
                   kMaximumPendingLegacySprites> commands{};
        std::array<VoodkaSpriteProjectedPolygonV1,
                   kMaximumPendingLegacySprites> polygons{};
        std::array<uint8_t, kMaximumPendingLegacySprites> projective{};
        std::array<SpriteCompositeBounds,
                   kMaximumPendingLegacySprites> bounds{};
        std::array<uint8_t, kMaximumPendingLegacySprites> active{};
        size_t activeCommandCount = 0;
        uint64_t visiblePixelWork = 0;
        for (size_t ordinal = 0; ordinal < pendingSpriteCount_; ++ordinal) {
            const PendingLegacySprite& pending = pendingSprites_[ordinal];
            if (genericOnly && !pending.generic) continue;
            if (pending.generic) {
                assets[ordinal] = pending.genericAsset;
                commands[ordinal] = pending.genericCommand;
                projective[ordinal] = pending.projective ? 1u : 0u;
                if (pending.projective)
                    polygons[ordinal] = pending.genericPolygon;
            } else {
                makeLegacySpriteCommand(pending,
                    static_cast<uint32_t>(ordinal), assets[ordinal],
                    commands[ordinal]);
            }
            uint32_t validation = VOODKA_SPRITE_STATUS_INVALID;
            if (projective[ordinal]) {
                VoodkaSpriteProjectedBoundsV1 projectedBounds{};
                validation = voodka::render::validateSpriteProjectedPolygonV1(
                    assets[ordinal], commands[ordinal], polygons[ordinal],
                    kLogicalWidth, kLogicalHeight,
                    hasDepthCommands ? VOODKA_SPRITE_TARGET_DEPTH_FLOAT32
                                     : VOODKA_SPRITE_TARGET_DEPTH_NONE,
                    projectedBounds);
                if (validation == VOODKA_SPRITE_STATUS_DRAWN) {
                    bounds[ordinal] = {
                        projectedBounds.left, projectedBounds.top,
                        projectedBounds.right, projectedBounds.bottom};
                }
            } else {
                validation = voodka::render::validateSpriteCommandScalarV1(
                    assets[ordinal], commands[ordinal], kLogicalWidth,
                    kLogicalHeight, hasDepthCommands
                        ? VOODKA_SPRITE_TARGET_DEPTH_FLOAT32
                        : VOODKA_SPRITE_TARGET_DEPTH_NONE);
                if (validation == VOODKA_SPRITE_STATUS_DRAWN &&
                    !spriteCommandBounds(commands[ordinal], bounds[ordinal]))
                    validation = VOODKA_SPRITE_STATUS_CLIPPED;
            }
            if (validation == VOODKA_SPRITE_STATUS_INVALID)
                return false;
            if (validation == VOODKA_SPRITE_STATUS_CLIPPED)
                continue;
            active[ordinal] = 1;
            ++activeCommandCount;
            visiblePixelWork +=
                static_cast<uint64_t>(bounds[ordinal].right -
                                      bounds[ordinal].left) *
                static_cast<uint64_t>(bounds[ordinal].bottom -
                                      bounds[ordinal].top);
        }
        if (activeCommandCount == 0) {
            discardPendingLegacySprites();
            return true;
        }

        const auto& decode = voodka::render::srgbToLinearQ16V1();
        for (size_t pixel = 0; pixel < spriteLinearScratch_.size(); ++pixel) {
            const uint8_t* input = rgbaOutput_.data() + pixel * 4u;
            const uint16_t alpha = static_cast<uint16_t>(
                static_cast<uint32_t>(input[3]) * 257u);
            VoodkaRgba16LinearPremultiplied& output =
                spriteLinearScratch_[pixel];
            output.a = alpha;
            output.r = voodka::render::multiplyUnorm16(
                decode[input[0]], alpha);
            output.g = voodka::render::multiplyUnorm16(
                decode[input[1]], alpha);
            output.b = voodka::render::multiplyUnorm16(
                decode[input[2]], alpha);
        }

        if (hasDepthCommands) {
            std::fill(spriteDepthScratch_.begin(), spriteDepthScratch_.end(),
                      std::numeric_limits<float>::infinity());
            const size_t requiredDepthBytes =
                pitch_ >= kLogicalWidth
                    ? static_cast<size_t>(kLogicalHeight - 1u) * pitch_ +
                          kLogicalWidth
                    : std::numeric_limits<size_t>::max();
            if (!genericOnly && options_.zbuffer && rasterScale_ == 1 &&
                depth_.size() >= requiredDepthBytes) {
                for (uint32_t y = 0; y < kLogicalHeight; ++y) {
                    for (uint32_t x = 0; x < kLogicalWidth; ++x) {
                        const float inverseDepth = depth_[
                            static_cast<size_t>(y) * pitch_ + x];
                        if (inverseDepth > 0.0f &&
                            std::isfinite(inverseDepth))
                            spriteDepthScratch_[
                                static_cast<size_t>(y) * kLogicalWidth + x] =
                                1.0f / inverseDepth;
                    }
                }
            }
        }

        VoodkaSpriteTargetV1 target{};
        target.struct_size = sizeof(target);
        target.version = VOODKA_SPRITE_TARGET_VERSION_1;
        target.pixels = reinterpret_cast<uint8_t*>(spriteLinearScratch_.data());
        target.byte_length = spriteLinearScratch_.size() *
                             sizeof(VoodkaRgba16LinearPremultiplied);
        target.width = kLogicalWidth;
        target.height = kLogicalHeight;
        target.row_stride_bytes = kLogicalWidth *
                                  sizeof(VoodkaRgba16LinearPremultiplied);
        target.pixel_format =
            VOODKA_SPRITE_TARGET_RGBA16_LINEAR_PREMULTIPLIED;
        if (hasDepthCommands) {
            target.depth = spriteDepthScratch_.data();
            target.depth_byte_length = spriteDepthScratch_.size() *
                                      sizeof(float);
            target.depth_row_stride_bytes = kLogicalWidth * sizeof(float);
            target.depth_format = VOODKA_SPRITE_TARGET_DEPTH_FLOAT32;
        }

        const bool useTileExecutor =
            activeCommandCount >= kSpriteBatchParallelCommandThreshold &&
            visiblePixelWork >= kSpriteBatchParallelPixelThreshold &&
            executor_.workerCount() > 1;
        if (!useTileExecutor) {
            for (size_t ordinal = 0; ordinal < pendingSpriteCount_; ++ordinal) {
                if (!active[ordinal]) continue;
                const uint32_t status = projective[ordinal]
                    ? voodka::render::compositeSpriteProjectedPolygonV1(
                          assets[ordinal], commands[ordinal],
                          polygons[ordinal], target)
                    : voodka::render::compositeSpriteV1(
                          assets[ordinal], commands[ordinal], target);
                if (status != VOODKA_SPRITE_STATUS_DRAWN &&
                    status != VOODKA_SPRITE_STATUS_CLIPPED)
                    return false;
            }
        } else {
            std::array<uint32_t, kSpriteCompositeTileCount> tileCounts{};
            std::array<uint32_t, kSpriteCompositeTileCount + 1> tileOffsets{};
            std::array<uint32_t, kSpriteCompositeTileCount> tileCursor{};
            std::array<uint32_t, kMaximumPendingLegacySprites *
                                     kSpriteCompositeTileCount> spriteRefs{};
            std::array<uint32_t, kSpriteCompositeTileCount> activeTiles{};
            uint32_t activeTileCount = 0;
            const auto visitBounds = [&](size_t ordinal, auto&& visit) {
                const SpriteCompositeBounds& rect = bounds[ordinal];
                const uint32_t firstTileX =
                    static_cast<uint32_t>(rect.left) /
                    kSpriteCompositeTileSize;
                const uint32_t lastTileX =
                    static_cast<uint32_t>(rect.right - 1) /
                    kSpriteCompositeTileSize;
                const uint32_t firstTileY =
                    static_cast<uint32_t>(rect.top) /
                    kSpriteCompositeTileSize;
                const uint32_t lastTileY =
                    static_cast<uint32_t>(rect.bottom - 1) /
                    kSpriteCompositeTileSize;
                for (uint32_t tileY = firstTileY; tileY <= lastTileY; ++tileY)
                    for (uint32_t tileX = firstTileX; tileX <= lastTileX;
                         ++tileX)
                        visit(tileY * kSpriteCompositeTilesX + tileX);
            };
            for (size_t ordinal = 0; ordinal < pendingSpriteCount_; ++ordinal)
                if (active[ordinal])
                    visitBounds(ordinal, [&](uint32_t tile) {
                        ++tileCounts[tile];
                    });
            for (uint32_t tile = 0; tile < kSpriteCompositeTileCount; ++tile) {
                tileOffsets[tile + 1] = tileOffsets[tile] + tileCounts[tile];
                tileCursor[tile] = tileOffsets[tile];
                if (tileCounts[tile] != 0)
                    activeTiles[activeTileCount++] = tile;
            }
            if (tileOffsets.back() > spriteRefs.size()) return false;
            for (size_t ordinal = 0; ordinal < pendingSpriteCount_; ++ordinal)
                if (active[ordinal])
                    visitBounds(ordinal, [&](uint32_t tile) {
                        spriteRefs[tileCursor[tile]++] =
                            static_cast<uint32_t>(ordinal);
                    });

            struct SpriteTileBatchContext {
                const VoodkaSpriteAssetViewV1* assets;
                const VoodkaSpriteCommandV1* commands;
                const VoodkaSpriteProjectedPolygonV1* polygons;
                const uint8_t* projective;
                const uint32_t* offsets;
                const uint32_t* references;
                const uint32_t* activeTiles;
                uint32_t activeTileCount;
                VoodkaSpriteTargetV1* target;
                std::atomic<bool> failed{false};
            } context{assets.data(), commands.data(), polygons.data(),
                      projective.data(), tileOffsets.data(), spriteRefs.data(),
                      activeTiles.data(), activeTileCount, &target};
            SpriteTileBatchContext* contextPointer = &context;
            executor_.run(activeTileCount,
                          [contextPointer](uint32_t activeTile) {
                              const uint32_t tile =
                                  contextPointer->activeTiles[activeTile];
                              const uint32_t tileX =
                                  tile % kSpriteCompositeTilesX;
                              const uint32_t tileY =
                                  tile / kSpriteCompositeTilesX;
                              const int32_t tileLeft = static_cast<int32_t>(
                                  tileX * kSpriteCompositeTileSize);
                              const int32_t tileTop = static_cast<int32_t>(
                                  tileY * kSpriteCompositeTileSize);
                              const int32_t tileRight = static_cast<int32_t>(
                                  std::min<uint32_t>(
                                      kLogicalWidth,
                                      (tileX + 1) *
                                          kSpriteCompositeTileSize));
                              const int32_t tileBottom = static_cast<int32_t>(
                                  std::min<uint32_t>(
                                      kLogicalHeight,
                                      (tileY + 1) *
                                          kSpriteCompositeTileSize));
                              for (uint32_t ref =
                                       contextPointer->offsets[tile];
                                   ref < contextPointer->offsets[tile + 1];
                                   ++ref) {
                                  const uint32_t ordinal =
                                      contextPointer->references[ref];
                                  VoodkaSpriteCommandV1 command =
                                      contextPointer->commands[ordinal];
                                  command.clip_left = std::max(
                                      command.clip_left, tileLeft);
                                  command.clip_top = std::max(
                                      command.clip_top, tileTop);
                                  command.clip_right = std::min(
                                      command.clip_right, tileRight);
                                  command.clip_bottom = std::min(
                                      command.clip_bottom, tileBottom);
                                  const uint32_t status =
                                      contextPointer->projective[ordinal]
                                          ? voodka::render::
                                                compositeSpriteProjectedPolygonV1(
                                                    contextPointer->assets[ordinal],
                                                    command,
                                                    contextPointer->polygons[ordinal],
                                                    *contextPointer->target)
                                          : voodka::render::
                                                compositeSpriteV1(
                                                    contextPointer->assets[ordinal],
                                                    command,
                                                    *contextPointer->target);
                                  if (status != VOODKA_SPRITE_STATUS_DRAWN &&
                                      status != VOODKA_SPRITE_STATUS_CLIPPED)
                                      contextPointer->failed.store(
                                          true, std::memory_order_relaxed);
                              }
                          }, true);
            if (context.failed.load(std::memory_order_relaxed)) return false;
        }

        const auto& encode = voodka::render::linearQ16ToSrgb8V1();
        for (size_t pixel = 0; pixel < spriteLinearScratch_.size(); ++pixel) {
            const VoodkaRgba16LinearPremultiplied& input =
                spriteLinearScratch_[pixel];
            uint8_t* output = rgbaOutput_.data() + pixel * 4u;
            if (input.a == 0) {
                output[0] = output[1] = output[2] = 0;
            } else {
                const auto unpremultiply = [&input](uint16_t channel) {
                    return static_cast<uint16_t>(std::min<uint32_t>(
                        65535u,
                        (static_cast<uint64_t>(channel) * 65535u +
                         input.a / 2u) / input.a));
                };
                output[0] = encode[unpremultiply(input.r)];
                output[1] = encode[unpremultiply(input.g)];
                output[2] = encode[unpremultiply(input.b)];
            }
            output[3] = static_cast<uint8_t>(
                (static_cast<uint32_t>(input.a) * 255u + 32767u) / 65535u);
        }
        discardPendingLegacySprites();
        return true;
    }

    bool applyPendingLegacySprites() {
        if (hasPendingGenericSprites())
            return applyPendingSpritesLinear(false);
        if (pendingSpriteCount_ == 0)
            return !pendingSpriteFailure_;
        if (pendingSpriteFailure_ ||
            outputMode_ != VK_ENHANCED_OUTPUT_RGBA8 ||
            rgbaOutput_.size() !=
                static_cast<size_t>(kLogicalWidth) * kLogicalHeight * 4u)
            return false;

        VoodkaSpriteRgba8SrgbTargetV1 target{};
        target.struct_size = sizeof(target);
        target.version = VOODKA_SPRITE_RGBA8_SRGB_TARGET_VERSION_1;
        target.pixels = rgbaOutput_.data();
        target.byte_length = rgbaOutput_.size();
        target.width = kLogicalWidth;
        target.height = kLogicalHeight;
        target.row_stride_bytes = kLogicalWidth * 4u;

        std::array<VoodkaSpriteAssetViewV1,
                   kMaximumPendingLegacySprites> assets;
        std::array<VoodkaSpriteCommandV1,
                   kMaximumPendingLegacySprites> commands;
        uint64_t visiblePixelWork = 0;
        for (size_t ordinal = 0; ordinal < pendingSpriteCount_; ++ordinal) {
            const PendingLegacySprite& pending = pendingSprites_[ordinal];
            const VoodkaLegacyIndexedSpriteV1& operation = pending.operation;
            VoodkaSpriteAssetViewV1 asset{};
            asset.struct_size = sizeof(asset);
            asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
            asset.pixels = operation.source;
            asset.byte_length = operation.source_byte_length;
            asset.content_identity = static_cast<uint64_t>(
                reinterpret_cast<uintptr_t>(operation.source));
            asset.width = operation.source_width;
            asset.height = operation.source_height;
            asset.row_stride_bytes = operation.source_row_stride_bytes;
            asset.pixel_format = VOODKA_SPRITE_PIXEL_INDEX8;
            asset.alpha_mode = operation.key_mode;
            asset.color_encoding = VOODKA_SPRITE_ENCODING_VGA_DAC6;
            asset.key_index = operation.key_index;
            asset.palette = pending.palette.data();
            asset.palette_byte_length = pending.palette.size();
            asset.palette_identity = pending.paletteIdentity;
            asset.palette_epoch = pending.paletteEpoch;
            asset.palette_format = VOODKA_SPRITE_PALETTE_DAC6_RGB;

            VoodkaSpriteCommandV1 command{};
            command.struct_size = sizeof(command);
            command.version = VOODKA_SPRITE_COMMAND_VERSION_1;
            command.transform[0] = 1.0;
            command.transform[2] = operation.destination_x;
            command.transform[4] = 1.0;
            command.transform[5] = operation.destination_y;
            command.clip_right = kLogicalWidth;
            command.clip_bottom = kLogicalHeight;
            command.source_width = operation.source_width;
            command.source_height = operation.source_height;
            command.sampler = VOODKA_SPRITE_FILTER_NEAREST;
            command.blend_mode = VOODKA_SPRITE_BLEND_SOURCE_OVER;
            command.coverage_mode = VOODKA_SPRITE_COVERAGE_BINARY;
            command.depth_policy = VOODKA_SPRITE_DEPTH_DISABLED;
            command.tint_linear_rgba[0] = 65535;
            command.tint_linear_rgba[1] = 65535;
            command.tint_linear_rgba[2] = 65535;
            command.tint_linear_rgba[3] = 65535;
            command.layer_id = 0;
            command.submission_ordinal = static_cast<uint32_t>(ordinal);
            command.index_operation = operation.index_operation;
            command.index_offset = operation.index_offset;
            assets[ordinal] = asset;
            commands[ordinal] = command;

            const int64_t left = std::max<int64_t>(0, operation.destination_x);
            const int64_t top = std::max<int64_t>(0, operation.destination_y);
            const int64_t right = std::min<int64_t>(
                kLogicalWidth,
                static_cast<int64_t>(operation.destination_x) +
                    operation.source_width);
            const int64_t bottom = std::min<int64_t>(
                kLogicalHeight,
                static_cast<int64_t>(operation.destination_y) +
                    operation.source_height);
            if (left < right && top < bottom)
                visiblePixelWork += static_cast<uint64_t>(right - left) *
                                    static_cast<uint64_t>(bottom - top);
        }

        const bool batchLargeEnough =
            pendingSpriteCount_ >= kSpriteBatchParallelCommandThreshold &&
            visiblePixelWork >= kSpriteBatchParallelPixelThreshold &&
            executor_.workerCount() > 1;
        if (!batchLargeEnough) {
            for (size_t ordinal = 0; ordinal < pendingSpriteCount_; ++ordinal)
                if (voodka::render::compositeIndexedSpriteSrgb8OpaqueV1(
                        assets[ordinal], commands[ordinal], target) !=
                    VOODKA_SPRITE_STATUS_DRAWN)
                    return false;
            discardPendingLegacySprites();
            return true;
        }

        std::array<uint32_t, kSpriteCompositeTileCount> tileCounts{};
        std::array<uint32_t, kSpriteCompositeTileCount + 1> tileOffsets{};
        std::array<uint32_t, kSpriteCompositeTileCount> tileCursor{};
        std::array<uint32_t, kMaximumPendingLegacySprites *
                                 kSpriteCompositeTileCount> spriteRefs;
        std::array<uint32_t, kSpriteCompositeTileCount> activeTiles{};
        uint32_t activeTileCount = 0;
        for (size_t ordinal = 0; ordinal < pendingSpriteCount_; ++ordinal) {
            const VoodkaLegacyIndexedSpriteV1& operation =
                pendingSprites_[ordinal].operation;
            const int64_t left = std::max<int64_t>(0, operation.destination_x);
            const int64_t top = std::max<int64_t>(0, operation.destination_y);
            const int64_t right = std::min<int64_t>(
                kLogicalWidth,
                static_cast<int64_t>(operation.destination_x) +
                    operation.source_width);
            const int64_t bottom = std::min<int64_t>(
                kLogicalHeight,
                static_cast<int64_t>(operation.destination_y) +
                    operation.source_height);
            if (left >= right || top >= bottom) continue;
            const uint32_t firstTileX =
                static_cast<uint32_t>(left) / kSpriteCompositeTileSize;
            const uint32_t lastTileX =
                static_cast<uint32_t>(right - 1) / kSpriteCompositeTileSize;
            const uint32_t firstTileY =
                static_cast<uint32_t>(top) / kSpriteCompositeTileSize;
            const uint32_t lastTileY =
                static_cast<uint32_t>(bottom - 1) / kSpriteCompositeTileSize;
            for (uint32_t tileY = firstTileY; tileY <= lastTileY; ++tileY)
                for (uint32_t tileX = firstTileX; tileX <= lastTileX; ++tileX)
                    ++tileCounts[tileY * kSpriteCompositeTilesX + tileX];
        }
        for (uint32_t tile = 0; tile < kSpriteCompositeTileCount; ++tile) {
            tileOffsets[tile + 1] = tileOffsets[tile] + tileCounts[tile];
            tileCursor[tile] = tileOffsets[tile];
            if (tileCounts[tile] != 0)
                activeTiles[activeTileCount++] = tile;
        }
        if (tileOffsets.back() > spriteRefs.size()) return false;

        // Bins are filled in submission order, preserving the painter order
        // independently inside every disjoint destination tile.
        for (size_t ordinal = 0; ordinal < pendingSpriteCount_; ++ordinal) {
            const VoodkaLegacyIndexedSpriteV1& operation =
                pendingSprites_[ordinal].operation;
            const int64_t left = std::max<int64_t>(0, operation.destination_x);
            const int64_t top = std::max<int64_t>(0, operation.destination_y);
            const int64_t right = std::min<int64_t>(
                kLogicalWidth,
                static_cast<int64_t>(operation.destination_x) +
                    operation.source_width);
            const int64_t bottom = std::min<int64_t>(
                kLogicalHeight,
                static_cast<int64_t>(operation.destination_y) +
                    operation.source_height);
            if (left >= right || top >= bottom) continue;
            const uint32_t firstTileX =
                static_cast<uint32_t>(left) / kSpriteCompositeTileSize;
            const uint32_t lastTileX =
                static_cast<uint32_t>(right - 1) / kSpriteCompositeTileSize;
            const uint32_t firstTileY =
                static_cast<uint32_t>(top) / kSpriteCompositeTileSize;
            const uint32_t lastTileY =
                static_cast<uint32_t>(bottom - 1) / kSpriteCompositeTileSize;
            for (uint32_t tileY = firstTileY; tileY <= lastTileY; ++tileY)
                for (uint32_t tileX = firstTileX; tileX <= lastTileX; ++tileX) {
                    const uint32_t tile = tileY * kSpriteCompositeTilesX +
                                          tileX;
                    spriteRefs[tileCursor[tile]++] =
                        static_cast<uint32_t>(ordinal);
                }
        }

        struct SpriteTileBatchContext {
            const VoodkaSpriteAssetViewV1* assets;
            const VoodkaSpriteCommandV1* commands;
            const uint32_t* offsets;
            const uint32_t* references;
            const uint32_t* activeTiles;
            uint32_t activeTileCount;
            VoodkaSpriteRgba8SrgbTargetV1* target;
            std::atomic<bool> failed{false};
        } context{assets.data(), commands.data(), tileOffsets.data(),
                  spriteRefs.data(), activeTiles.data(), activeTileCount,
                  &target};
        SpriteTileBatchContext* contextPointer = &context;
        executor_.run(activeTileCount,
                      [contextPointer](uint32_t activeTile) {
                          const uint32_t tile =
                              contextPointer->activeTiles[activeTile];
                          const uint32_t tileX =
                              tile % kSpriteCompositeTilesX;
                          const uint32_t tileY =
                              tile / kSpriteCompositeTilesX;
                          const int32_t clipLeft = static_cast<int32_t>(
                              tileX * kSpriteCompositeTileSize);
                          const int32_t clipTop = static_cast<int32_t>(
                              tileY * kSpriteCompositeTileSize);
                          const int32_t clipRight = static_cast<int32_t>(
                              std::min<uint32_t>(
                                  kLogicalWidth,
                                  (tileX + 1) * kSpriteCompositeTileSize));
                          const int32_t clipBottom = static_cast<int32_t>(
                              std::min<uint32_t>(
                                  kLogicalHeight,
                                  (tileY + 1) * kSpriteCompositeTileSize));
                          for (uint32_t ref = contextPointer->offsets[tile];
                               ref < contextPointer->offsets[tile + 1]; ++ref) {
                              const uint32_t ordinal =
                                  contextPointer->references[ref];
                              VoodkaSpriteCommandV1 command =
                                  contextPointer->commands[ordinal];
                              command.clip_left = clipLeft;
                              command.clip_top = clipTop;
                              command.clip_right = clipRight;
                              command.clip_bottom = clipBottom;
                              if (voodka::render::
                                      compositeIndexedSpriteSrgb8OpaqueV1(
                                          contextPointer->assets[ordinal],
                                          command,
                                          *contextPointer->target) !=
                                  VOODKA_SPRITE_STATUS_DRAWN)
                                  contextPointer->failed.store(
                                      true, std::memory_order_relaxed);
                          }
                      }, true);
        if (context.failed.load(std::memory_order_relaxed)) return false;
        discardPendingLegacySprites();
        return true;
    }

    static void addSceneStageTime(VoodkaEnhancedGeometryProfileV1& profile,
                                  uint32_t stage, uint64_t elapsedNs) {
        switch (stage) {
        case VK_ENHANCED_PROFILE_STAGE_TRANSFORM:
            profile.scene_transform_wall_ns += elapsedNs;
            break;
        case VK_ENHANCED_PROFILE_STAGE_SORT:
            profile.scene_sort_wall_ns += elapsedNs;
            break;
        case VK_ENHANCED_PROFILE_STAGE_PROJECTION:
            profile.scene_projection_wall_ns += elapsedNs;
            break;
        case VK_ENHANCED_PROFILE_STAGE_TRANSFORM_PROJECT:
            profile.scene_transform_project_wall_ns += elapsedNs;
            break;
        default:
            break;
        }
    }

    bool applyPostFilter() {
        if (postFilterMode_ == VK_ENHANCED_POST_FILTER_NONE) return true;
        constexpr uint32_t rowStride = kLogicalWidth * 4u;
        constexpr size_t outputBytes =
            static_cast<size_t>(rowStride) * kLogicalHeight;
        const auto filterStart = statsEnabled_
            ? RendererClock::now() : RendererClock::time_point{};
        if (postFilterMode_ != VK_ENHANCED_POST_FILTER_FXAA ||
            outputMode_ != VK_ENHANCED_OUTPUT_RGBA8 ||
            rgbaOutput_.size() < outputBytes ||
            rgbaPostFilterScratch_.size() < outputBytes ||
            !voodka::render::applyFxaaRgba8(
                rgbaOutput_.data(), rowStride,
                rgbaPostFilterScratch_.data(), rowStride,
                kLogicalWidth, kLogicalHeight))
            return false;
        rgbaOutput_.swap(rgbaPostFilterScratch_);
        if (statsEnabled_) {
            const uint64_t elapsed = elapsedNanoseconds(
                filterStart, RendererClock::now());
            if (activeFrame_)
                frameTimingStats_.post_filter_wall_ns += elapsed;
            else if (hasLastTimingStats_)
                lastTimingStats_.post_filter_wall_ns += elapsed;
        }
        return true;
    }

    bool makeProjectedTextureView(
        const uint8_t* pixels, uint32_t width, uint32_t height,
        uint32_t rowStride, int32_t indexOffset,
        VoodkaEnhancedTextureViewV1& output) const {
        if (!pixels || width == 0 || height == 0 || rowStride < width)
            return false;
        const uint64_t byteLength = static_cast<uint64_t>(rowStride) * height;
        VoodkaRenderTextureViewV1 source{};
        VoodkaEnhancedTextureViewV1 candidate{};
        if (!voodka::render::makeLegacyIndexedTextureViewV1(
                pixels, byteLength, width, height, rowStride, 0,
                paletteQuantizer_.paletteEpoch(), &source) ||
            !voodka::render::toEnhancedTextureViewV1(&source, &candidate))
            return false;
        if (indexOffset != 0) {
            candidate.index_offset = indexOffset;
            candidate.transform_flags =
                VK_ENHANCED_TEXTURE_TRANSFORM_INDEX_OFFSET;
        }
        if (!isValidTextureViewV1(candidate)) return false;
        output = candidate;
        return true;
    }

    bool makeProjectedSamplerState(
        const VoodkaEnhancedProjectedMaterialProfileV1& profile,
        VoodkaEnhancedSamplerStateV1& output) const {
        uint32_t filter = VK_ENHANCED_SAMPLER_FILTER_INHERIT;
        if (profile.filter == VK_ENHANCED_PROJECTED_FILTER_NEAREST)
            filter = VK_ENHANCED_SAMPLER_FILTER_NEAREST;
        else if (profile.filter == VK_ENHANCED_PROJECTED_FILTER_BILINEAR)
            filter = VK_ENHANCED_SAMPLER_FILTER_BILINEAR;
        output = {sizeof(VoodkaEnhancedSamplerStateV1),
                  VK_ENHANCED_SAMPLER_STATE_VERSION_1,
                  filter, profile.wrap_u, profile.wrap_v};
        return isValidSamplerStateV1(output);
    }

    struct FrameStoragePlan {
        size_t commands = 0;
        size_t lightingInputs = 0;
        size_t lightingMaterials = 0;
        size_t lightingSurfaceMaps = 0;
        size_t lightingOcclusionMaps = 0;
        size_t lightingPreparedMaterials = 0;
        size_t lightingLights = 0;
        size_t lightingPreparedLights = 0;
        size_t lightingTileWorldBounds = 0;
        size_t lightingTileOffsets = 0;
        size_t lightingTileReferences = 0;
        size_t prepared = 0;
        size_t lightingAttributes = 0;
        size_t triangleSetups = 0;
        size_t color = 0;
        size_t workingColor = 0;
        size_t rgbaOutput = 0;
        size_t rgbaPostFilterScratch = 0;
        size_t depth = 0;
        size_t shadowDepthSamples = 0;
        size_t shadowCasterKeys = 0;
        size_t rayShadowTriangles = 0;
        size_t visibilitySamples = 0;
        size_t gtaoSurfacePoints = 0;
        size_t gtaoFactors = 0;
        size_t coveragePixelFlags = 0;
        size_t adaptiveCandidateFlags = 0;
        size_t adaptiveCandidateCost = 0;
        size_t adaptiveCandidateMap = 0;
        size_t refinementColor = 0;
        size_t refinementWorkingColor = 0;
        size_t lightingHdrSamples = 0;
        size_t coarseLightingSamples = 0;
        size_t refinementHdrSamples = 0;
        size_t refinementDepth = 0;
        size_t temporalShadowVisibilitySamples = 0;
        size_t tileCounts = 0;
        size_t tileOffsets = 0;
        size_t tileCursor = 0;
        size_t refs = 0;
        size_t tileStats = 0;
        size_t expectedIndexedOutput = 0;
        size_t indexedFallbackSnapshot = 0;
        size_t indexedOverlayScratch = 0;
        size_t paletteFallbackWorkerContext = 0;
        size_t spriteLinearScratch = 0;
        size_t spriteDepthScratch = 0;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
        size_t lightingSampleCapture = 0;
#endif
        size_t temporalHistorySamples = 0;
    };

    enum class TriangleBoundsResult {
        Culled,
        Ready,
        AllocationFailure,
        ArithmeticFailure,
    };

    FrameStoragePlan currentFrameStoragePlan() const {
        return {
            commands_.capacity(),
            lightingInputs_.capacity(),
            lightingMaterials_.capacity(),
            lightingSurfaceMaps_.capacity(),
            lightingOcclusionMaps_.capacity(),
            lightingPreparedMaterials_.capacity(),
            lightingLights_.capacity(),
            lightingPreparedLights_.capacity(),
            lightingTileWorldBounds_.capacity(),
            lightingTileOffsets_.capacity(),
            lightingTileReferences_.capacity(),
            prepared_.capacity(),
            lightingAttributes_.capacity(),
            triangleSetups_.capacity(),
            color_.capacity(),
            workingColor_.capacity(),
            rgbaOutput_.capacity(),
            rgbaPostFilterScratch_.capacity(),
            depth_.capacity(),
            shadowDepth_.capacity(),
            shadowCasterKeys_.capacity(),
            rayShadowTriangles_.capacity(),
            visibilitySamples_.capacity(),
            gtaoSurfacePoints_.capacity(),
            gtaoFactors_.capacity(),
            coveragePixelFlags_.capacity(),
            adaptiveCandidateFlags_.capacity(),
            adaptiveCandidateCost_.capacity(),
            adaptiveCandidateMap_.capacity(),
            refinementColor_.capacity(),
            refinementWorkingColor_.capacity(),
            lightingHdrSamples_.capacity(),
            coarseLightingSamples_.capacity(),
            refinementHdrSamples_.capacity(),
            refinementDepth_.capacity(),
            temporalShadowVisibility_.capacity(),
            tileCounts_.capacity(),
            tileOffsets_.capacity(),
            tileCursor_.capacity(),
            refs_.capacity(),
            tileStats_.capacity(),
            expectedIndexedOutput_.capacity(),
            indexedFallbackSnapshot_.capacity(),
            indexedOverlayScratch_.capacity(),
            sceneLightingProfile_ ==
                    VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW
                ? sizeof(VoodkaRenderWorkerContext) : 0u,
            spriteLinearScratch_.capacity(),
            spriteDepthScratch_.capacity(),
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
            testLightingSamples_.capacity(),
#endif
            temporalHistoryCapacitySamples(),
        };
    }

    size_t temporalHistoryCapacitySamples() const noexcept {
        const size_t first = temporalHistory_[0].capacity();
        const size_t second = temporalHistory_[1].capacity();
        return first > std::numeric_limits<size_t>::max() - second
            ? std::numeric_limits<size_t>::max() : first + second;
    }

    size_t frameMemoryBudgetBytes() const {
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
        return testFrameMemoryBudgetBytes_;
#else
        return kMaximumRendererFrameMemoryBytes;
#endif
    }

    bool appendFrameStorageBytes(size_t& total, const FrameStoragePlan& plan,
                                 size_t generatedMipCacheBytes,
                                 bool includeTileReserve,
                                 size_t additionalBytes) const {
        return sumStorageBytes(total, {
            {plan.commands, sizeof(Command)},
            {plan.lightingInputs, sizeof(LightingCommandInput)},
            {plan.lightingMaterials, sizeof(VoodkaEnhancedLightingMaterialV1)},
            {plan.lightingSurfaceMaps,
             sizeof(lightingMath::SurfaceMapBinding)},
            {plan.lightingOcclusionMaps,
             sizeof(lightingMath::OcclusionMapBinding)},
            {plan.lightingPreparedMaterials,
             sizeof(lightingMath::PreparedGgxMaterial)},
            {plan.lightingLights, sizeof(VoodkaEnhancedLightingLightV1)},
            {plan.lightingPreparedLights, sizeof(PreparedLightingLight)},
            {plan.lightingTileWorldBounds,
             sizeof(lightTiles::TileReceiverBounds)},
            {plan.lightingTileOffsets, sizeof(uint32_t)},
            {plan.lightingTileReferences, sizeof(uint32_t)},
            {plan.prepared, sizeof(PreparedPrimitive)},
            {plan.lightingAttributes, sizeof(LightingPrimitiveAttributes)},
            {plan.triangleSetups, sizeof(TriangleRasterSetup)},
            {plan.color, sizeof(uint8_t)},
            {plan.workingColor, sizeof(uint16_t)},
            {plan.rgbaOutput, sizeof(uint8_t)},
            {plan.rgbaPostFilterScratch, sizeof(uint8_t)},
            {plan.depth, sizeof(float)},
            {plan.shadowDepthSamples, sizeof(float)},
            {plan.shadowCasterKeys, sizeof(ShadowCasterKey)},
            {plan.rayShadowTriangles, sizeof(rayShadows::Triangle)},
            {plan.visibilitySamples, sizeof(VisibilitySample)},
            {plan.gtaoSurfacePoints,
             sizeof(ambientOcclusion::GtaoSurfacePoint)},
            {plan.gtaoFactors, sizeof(uint8_t)},
            {plan.coveragePixelFlags, sizeof(uint8_t)},
            {plan.adaptiveCandidateFlags, sizeof(uint8_t)},
            {plan.adaptiveCandidateCost, sizeof(uint32_t)},
            {plan.adaptiveCandidateMap, sizeof(uint32_t)},
            {plan.refinementColor, sizeof(uint8_t)},
            {plan.refinementWorkingColor, sizeof(uint16_t)},
            {plan.lightingHdrSamples, sizeof(LightingHdrSample)},
            {plan.coarseLightingSamples, sizeof(CoarseLightingSample)},
            {plan.refinementHdrSamples, sizeof(LightingHdrSample)},
            {plan.refinementDepth, sizeof(float)},
            {plan.temporalShadowVisibilitySamples, sizeof(float)},
            {plan.tileCounts, sizeof(uint32_t)},
            {plan.tileOffsets, sizeof(uint32_t)},
            {plan.tileCursor, sizeof(uint32_t)},
            {plan.refs, sizeof(uint32_t)},
            {plan.tileStats, sizeof(TileRenderStats)},
            {plan.expectedIndexedOutput, sizeof(uint8_t)},
            {plan.indexedFallbackSnapshot, sizeof(uint8_t)},
            {plan.indexedOverlayScratch, sizeof(uint8_t)},
            {plan.paletteFallbackWorkerContext, sizeof(uint8_t)},
            {plan.spriteLinearScratch, sizeof(VoodkaRgba16LinearPremultiplied)},
            {plan.spriteDepthScratch, sizeof(float)},
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
            {plan.lightingSampleCapture,
             sizeof(VoodkaEnhancedLightingSampleTestV1)},
#endif
            {plan.temporalHistorySamples,
             sizeof(temporalLighting::HistoryPixel)},
            {screenRollLightingHistory_.storageBytes(), sizeof(uint8_t)},
            {generatedMipCacheBytes, sizeof(uint8_t)},
            {rayShadowBvh_.storageBytes(), sizeof(uint8_t)},
            {includeTileReserve ? static_cast<size_t>(kMaximumTileCount) : 0u,
             sizeof(uint32_t)},
            {additionalBytes, sizeof(uint8_t)},
        });
    }

    bool frameStorageBytesForPlan(const FrameStoragePlan& plan,
                                  uint64_t& outputBytes) const {
        size_t total = 0;
        const bool valid = appendFrameStorageBytes(
            total, plan, mipCache_.storageBytes(), true, 0);
        outputBytes = valid
            ? static_cast<uint64_t>(total)
            : std::numeric_limits<uint64_t>::max();
        return valid;
    }

    bool frameStorageWithinBudget(const FrameStoragePlan& plan,
                                  size_t additionalBytes = 0,
                                  uint64_t* requiredBytes = nullptr) const {
        size_t total = 0;
        const bool valid = appendFrameStorageBytes(
            total, plan, mipCache_.storageBytes(), true, additionalBytes);
        if (requiredBytes)
            *requiredBytes = valid
                ? static_cast<uint64_t>(total)
                : std::numeric_limits<uint64_t>::max();
        return valid && total <= frameMemoryBudgetBytes();
    }

    uint64_t frameStorageBytes() const {
        const FrameStoragePlan plan = currentFrameStoragePlan();
        size_t total = 0;
        return appendFrameStorageBytes(total, plan,
                                       mipCache_.storageBytes(), false, 0)
                   ? static_cast<uint64_t>(total)
                   : 0u;
    }


    uint64_t nextSceneFrameId() {
        if (sceneFrameId_ == std::numeric_limits<uint64_t>::max())
            sceneFrameId_ = 0;
        return ++sceneFrameId_;
    }

    const GeneratedMipChain* getOrBuildGeneratedMipChain(
        const VoodkaEnhancedTextureViewV1& view,
        const VoodkaEnhancedSamplerStateV1& sampler) {
        // A nonzero producer identity is the explicit cache invalidation
        // contract. Pointer-only identities can be reused after a resource is
        // replaced, so unversioned views retain base-level-only behavior.
        if (view.palette_identity == 0) return nullptr;
        const GeneratedMipCacheKey key{
            view.byte_length, view.width, view.height,
            view.row_stride, view.format, view.palette_identity,
            view.palette_epoch, paletteQuantizer_.paletteEpoch(), view.index_offset,
            view.transform_flags, sampler.wrap_u, sampler.wrap_v,
            options_.color_space};
        const GeneratedMipChain* cached = mipCache_.find(key);
        if (cached) return cached;

        std::array<voodka::enhanced::GeneratedMipExtent, 32> extents{};
        uint32_t levelCount = 0;
        size_t payloadBytes = 0;
        if (!mipBuilder::calculateLayout(
                view.width, view.height, options_.color_space, extents,
                levelCount, payloadBytes))
            return nullptr;
        size_t projectedAllocationBytes = sizeof(GeneratedMipChain);
        if (!addStorageBytes(projectedAllocationBytes, levelCount,
                             sizeof(GeneratedMipLevel)) ||
            !addStorageBytes(projectedAllocationBytes, payloadBytes,
                             sizeof(uint8_t)) ||
            !mipCache_.reserveSpace(
                payloadBytes, projectedAllocationBytes,
                [this](size_t additionalBytes) {
                    return frameStorageWithinBudget(
                        currentFrameStoragePlan(), additionalBytes);
                }))
            return nullptr;

        try {
            GeneratedMipChain candidate{};
            candidate.key = key;
            candidate.payloadBytes = payloadBytes;
            if (!mipBuilder::buildLevels(
                    view, sampler, paletteQuantizer_, options_.color_space,
                    extents, levelCount, candidate))
                return nullptr;
            return mipCache_.insert(
                std::move(candidate), [this](size_t additionalBytes) {
                    return frameStorageWithinBudget(
                        currentFrameStoragePlan(), additionalBytes);
                });
        } catch (...) {
            // Mips are an optional quality resource. Allocation pressure must
            // not force the frame through the exact renderer or lose the base.
            return nullptr;
        }
    }

#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    void getGeneratedMipCacheStats(VoodkaEnhancedMipCacheStats* stats) const {
        mipCache_.getStats(stats);
    }
#endif

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    uint32_t testGetGeneratedMipLevel(uint64_t textureIdentity,
                                      uint32_t levelIndex,
                                      uint32_t* width, uint32_t* height,
                                      uint32_t* componentBytes,
                                      const void** data,
                                      uint64_t* byteLength) const {
        return mipCache_.testGetLevel(textureIdentity, levelIndex, width,
                                      height, componentBytes, data, byteLength);
    }
#endif

    static uint32_t backgroundThreadCount(uint32_t requestedTotal) {
        uint32_t total = requestedTotal;
        if (total == 0) {
            const unsigned hc = std::thread::hardware_concurrency();
            total = hc > 1 ? std::min<uint32_t>(hc, VK_ENHANCED_MAX_WORKERS) : 1;
        }
        return total > 1 ? total - 1 : 0;
    }

    void submit(const Command& command) {
        if (statsEnabled_) {
            if (command.kind == PrimitiveKind::Triangle) {
                ++frameGeometryProfile_.input_triangles;
                frameGeometryProfile_.input_vertex_references += 3;
            } else {
                ++frameGeometryProfile_.input_points;
            }
        }
        if (fallback_) {
            drawExact(command);
            return;
        }
        if (commands_.size() >= kMaximumCommandCapacity) {
            fallbackAll();
            drawExact(command);
            return;
        }
        if (commands_.size() == commands_.capacity()) {
            const size_t nextCapacity = std::min(
                kMaximumCommandCapacity,
                std::max(commands_.capacity() * 2, kInitialCommandCapacity));
            FrameStoragePlan storage = currentFrameStoragePlan();
            storage.commands = nextCapacity;
            if (!frameStorageWithinBudget(storage)) {
                fallbackAll();
                drawExact(command);
                return;
            }
            try {
                commands_.reserve(nextCapacity);
            } catch (...) {
                fallbackAll();
                drawExact(command);
                return;
            }
            if (commands_.capacity() > kMaximumCommandCapacity ||
                !frameStorageWithinBudget(currentFrameStoragePlan())) {
                fallbackAll();
                drawExact(command);
                return;
            }
        }
        commands_.push_back(command);
    }

    void drawExact(const Command& command) {
        if (command.kind == PrimitiveKind::Triangle) {
            // The enhanced path deliberately accepts triangles that the
            // legacy near-plane or 16-bit backface checks reject. Do not let a
            // resource-limit fallback replay those through the exact raster.
            if ((command.exactTriangle.flags & 1u) == 0) return;
            if (command.exactFallback)
                command.exactFallback(worker_, &command.exactTriangle,
                                      &command.material);
            else
                vk_tm_face(worker_, &command.exactTriangle,
                           &command.material);
            return;
        }
        const int32_t x = command.pointScreen[0];
        const int32_t y = command.pointScreen[1];
        if (x >= 0 && x < static_cast<int32_t>(frame_->width) &&
            y >= 0 && y < static_cast<int32_t>(frame_->height))
            backbuffer_[static_cast<size_t>(y) * frame_->pitch + x] =
                static_cast<uint8_t>(command.pointColor);
    }

    bool replaySceneExactFallbackCommands() {
        if (sceneLightingProfile_ !=
                VK_ENHANCED_SCENE_LIGHTING_PROFILE_CAMERA_SOURCE_PREVIEW ||
            cameraGeometryLightingFrameId_ == 0 || activeFrame_ ||
            !paletteFallbackFrameContextValid_ ||
            fallback_ ||
            indexedFallbackSnapshot_.size() !=
                static_cast<size_t>(kLogicalWidth) * kLogicalHeight)
            return false;

        VoodkaRenderFrameContext* const savedFrame = frame_;
        VoodkaRenderWorkerContext* const savedWorker = worker_;
        frame_ = &paletteFallbackFrameContext_;
        worker_ = &paletteFallbackWorkerContext_;
        const uint64_t savedBackbuffer = frame_->backbuffer;
        const uint64_t savedCurrentTarget = frame_->current_target;
        const uint32_t savedPitch = frame_->pitch;
        const uint32_t savedFlags = frame_->flags;
        VoodkaRenderFrameContext* const savedWorkerFrame = worker_->frame;
        uint8_t* const savedTarget = backbuffer_;
        const uint64_t targetAddress = static_cast<uint64_t>(
            reinterpret_cast<uintptr_t>(indexedFallbackSnapshot_.data()));
        frame_->backbuffer = targetAddress;
        frame_->current_target = targetAddress;
        frame_->pitch = kLogicalWidth;
        frame_->flags &= ~VK_RENDER_FLAG_ENHANCED_ACTIVE;
        worker_->frame = frame_;
        backbuffer_ = indexedFallbackSnapshot_.data();
        uint64_t eligibleCommands = 0;
        for (const Command& command : commands_) {
            if (command.kind == PrimitiveKind::Triangle) {
                if ((command.exactTriangle.flags & 1u) != 0)
                    ++eligibleCommands;
            } else {
                const int32_t x = command.pointScreen[0];
                const int32_t y = command.pointScreen[1];
                if (x >= 0 && x < static_cast<int32_t>(frame_->width) &&
                    y >= 0 && y < static_cast<int32_t>(frame_->height))
                    ++eligibleCommands;
            }
            drawExact(command);
        }
#if defined(VOODKA_REFERENCE_BUILD)
        vk::logPrint("[render] nonuniform palette exact replay commands=%llu "
                     "eligible=%llu\n",
                     static_cast<unsigned long long>(commands_.size()),
                     static_cast<unsigned long long>(eligibleCommands));
#endif
        frame_->backbuffer = savedBackbuffer;
        frame_->current_target = savedCurrentTarget;
        frame_->pitch = savedPitch;
        frame_->flags = savedFlags;
        worker_->frame = savedWorkerFrame;
        backbuffer_ = savedTarget;
        frame_ = savedFrame;
        worker_ = savedWorker;
        return true;
    }

    void fallbackAll() {
        if (fallback_) return;
        fallback_ = true;
        if (aaFallbackReason_ == VK_ENHANCED_AA_FALLBACK_NONE)
            aaFallbackReason_ = VK_ENHANCED_AA_FALLBACK_RENDER;
        for (const Command& command : commands_) drawExact(command);
    }

    void updatePaletteSnapshot(const std::array<uint8_t, 768>& incoming) {
        paletteQuantizer_.updateSnapshot(incoming, options_.color_space);
    }

    uint8_t colorCubeLookupCompatibility(uint8_t r, uint8_t g, uint8_t b) const {
        return paletteQuantizer_.colorCubeLookupCompatibility(r, g, b);
    }
    uint8_t colorCubeLookupDisplay(uint32_t r, uint32_t g, uint32_t b) const {
        return paletteQuantizer_.colorCubeLookupDisplay(r, g, b);
    }
    uint8_t colorCubeLookupLinear(uint32_t r, uint32_t g, uint32_t b) const {
        return paletteQuantizer_.colorCubeLookupLinear(r, g, b);
    }
    uint8_t quantizeWorkingColor(uint32_t r, uint32_t g, uint32_t b) const {
        return paletteQuantizer_.quantizeWorkingColor(r, g, b);
    }

    template<uint32_t ColorSpace>
    void storeWorkingSample(const double rgb[3], uint16_t* output) const {
        if (!output) return;
        constexpr uint32_t maximum =
            ColorSpace == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY ? 63u :
            ColorSpace == VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB ? 255u : 65535u;
        for (uint32_t channel = 0; channel < 3; ++channel) {
            const long rounded = std::lround(rgb[channel]);
            output[channel] = static_cast<uint16_t>(std::clamp(
                rounded, 0l, static_cast<long>(maximum)));
        }
    }

    uint32_t lightingTileForInternalPixel(size_t pixel) const {
        if (pitch_ == 0 || frameTileSize_ == 0) return 0;
        const uint32_t x = static_cast<uint32_t>(pixel % pitch_);
        const uint32_t y = static_cast<uint32_t>(pixel / pitch_);
        if (x >= width_ || y >= height_) return 0;
        const uint32_t tileX = x / frameTileSize_;
        const uint32_t tileY = y / frameTileSize_;
        if (tileX >= tilesX_ || tileY >= tilesY_) return 0;
        return tileY * tilesX_ + tileX;
    }

    bool queryRayVisibility(uint32_t tileIndex,
                            const lightingMath::Vec3d& position,
                            const lightingMath::Vec3d& geometricNormal,
                            const lightingMath::Vec3d& target,
                            bool& visible,
                            bool& budgetExhausted) const {
        visible = true;
        budgetExhausted = false;
        if (!rayShadowReady_ || tileIndex >= rayTileCount_ ||
            tileIndex >= rayTileStats_.size())
            return false;
        RayTileStats& tileStats = rayTileStats_[tileIndex];
        const uint32_t rayLimit = rayShadowSettings_.maximum_rays_per_tile;
        if (tileStats.rays >= rayLimit) {
            ++tileStats.budgetDrops;
            budgetExhausted = true;
            return true;
        }

        lightingMath::UnitVec3d normal{};
        lightingMath::UnitVec3d initialDirection{};
        const lightingMath::Vec3d toTarget{
            target.x - position.x, target.y - position.y,
            target.z - position.z};
        if (lightingMath::makeUnitDirection(geometricNormal, normal) !=
                lightingMath::MathResult::Success ||
            lightingMath::makeUnitDirection(toTarget, initialDirection) !=
                lightingMath::MathResult::Success)
            return true;

        const double normalSide =
            normal.value.x * initialDirection.value.x +
            normal.value.y * initialDirection.value.y +
            normal.value.z * initialDirection.value.z;
        const double offsetDirection = normalSide >= 0.0 ? 1.0 : -1.0;
        const double coordinateScale = std::max({
            1.0, std::abs(position.x), std::abs(position.y),
            std::abs(position.z)});
        const double originBias = std::max(
            static_cast<double>(lightingFrame_.depth.constant_bias_m),
            kRayOriginFloatErrorUlps *
                std::numeric_limits<float>::epsilon() * coordinateScale);
        const lightingMath::Vec3d origin{
            position.x + normal.value.x * offsetDirection * originBias,
            position.y + normal.value.y * offsetDirection * originBias,
            position.z + normal.value.z * offsetDirection * originBias};
        const lightingMath::Vec3d shiftedDelta{
            target.x - origin.x, target.y - origin.y,
            target.z - origin.z};
        const double maximumDistance = std::sqrt(
            shiftedDelta.x * shiftedDelta.x +
            shiftedDelta.y * shiftedDelta.y +
            shiftedDelta.z * shiftedDelta.z) - originBias;
        if (!std::isfinite(maximumDistance)) return false;
        if (!(maximumDistance > 0.0)) return true;
        lightingMath::UnitVec3d rayDirection{};
        if (lightingMath::makeUnitDirection(shiftedDelta, rayDirection) !=
            lightingMath::MathResult::Success)
            return true;
        const rayShadows::Ray ray{
            {origin.x, origin.y, origin.z},
            {rayDirection.value.x, rayDirection.value.y,
             rayDirection.value.z},
            0.0,
            maximumDistance};
        bool hit = false;
        rayShadows::QueryStats queryStats{};
        if (!rayShadowBvh_.occluded(ray, hit, &queryStats)) return false;
        ++tileStats.rays;
        tileStats.nodeTests += queryStats.node_tests;
        tileStats.triangleTests += queryStats.triangle_tests;
        visible = !hit;
        return true;
    }

    bool evaluateRectangleRayShadow(
        uint32_t tileIndex, const LightingPrimitiveAttributes& attributes,
        const double weights[3], const lightingMath::Rgbd& baseColor,
        const lightingMath::PreparedGgxMaterial& material,
        const lightingMath::Vec3d& position,
        const lightingMath::Vec3d& geometricNormal,
        const lightingMath::Vec3d& shadingNormal,
        const lightingMath::Vec3d& viewDirection,
        const lightingMath::RectangleAreaLight& light,
        lightingMath::Rgbd& output) const {
        output = {};
        if (!rayShadowReady_ || tileIndex >= rayTileCount_) return false;
        RayTileStats& tileStats = rayTileStats_[tileIndex];
        const uint32_t remainingRays = tileStats.rays >=
                rayShadowSettings_.maximum_rays_per_tile
            ? 0u
            : rayShadowSettings_.maximum_rays_per_tile -
                  static_cast<uint32_t>(tileStats.rays);
        if (remainingRays == 0) {
            ++tileStats.budgetDrops;
            return lightingMath::evaluateRectangleGgxLtc(
                       material, baseColor, position, shadingNormal,
                       viewDirection, light, output) ==
                   lightingMath::MathResult::Success;
        }

        const uint32_t sampleLimit =
            rayShadowSettings_.maximum_area_samples;
        const uint32_t initialSamples = std::min(
            {kAreaShadowBaseSamples, sampleLimit, remainingRays});
        const uint64_t quantizedWeight1 = static_cast<uint64_t>(std::clamp(
            std::floor(weights[1] * 65535.0), 0.0, 65535.0));
        const uint64_t quantizedWeight2 = static_cast<uint64_t>(std::clamp(
            std::floor(weights[2] * 65535.0), 0.0, 65535.0));
        const uint64_t sampleSeed = mixRaySampleSeed(
            attributes.primitiveId ^ (quantizedWeight1 << 32) ^
            (quantizedWeight2 << 16));
        const lightingMath::Vec3d emitterNormal{
            light.axis_u_world.y * light.axis_v_world.z -
                light.axis_u_world.z * light.axis_v_world.y,
            light.axis_u_world.z * light.axis_v_world.x -
                light.axis_u_world.x * light.axis_v_world.z,
            light.axis_u_world.x * light.axis_v_world.y -
                light.axis_u_world.y * light.axis_v_world.x};
        uint32_t processedSamples = 0;
        uint32_t queriedSamples = 0;
        uint32_t visibleSamples = 0;
        double accumulated[3]{};
        const auto accumulateSample = [&](uint32_t sampleIndex) -> bool {
            lightingMath::Vec3d emitterPoint{};
            sampleRectangleAreaLight(light, sampleIndex, sampleSeed,
                                     emitterPoint);
            const lightingMath::Vec3d delta{
                emitterPoint.x - position.x,
                emitterPoint.y - position.y,
                emitterPoint.z - position.z};
            lightingMath::UnitVec3d incoming{};
            const lightingMath::MathResult directionResult =
                lightingMath::makeUnitDirection(delta, incoming);
            ++tileStats.samples;
            ++processedSamples;
            if (directionResult ==
                lightingMath::MathResult::DegenerateDirection)
                return true;
            if (directionResult != lightingMath::MathResult::Success)
                return false;
            const double surfaceCosine =
                shadingNormal.x * incoming.value.x +
                shadingNormal.y * incoming.value.y +
                shadingNormal.z * incoming.value.z;
            const double emitterCosine =
                -(emitterNormal.x * incoming.value.x +
                  emitterNormal.y * incoming.value.y +
                  emitterNormal.z * incoming.value.z);
            if (!(surfaceCosine > 0.0) || !(emitterCosine > 0.0))
                return true;

            bool sampleVisible = true;
            bool budgetExhausted = false;
            if (!queryRayVisibility(tileIndex, position, geometricNormal,
                                    emitterPoint, sampleVisible,
                                    budgetExhausted))
                return false;
            if (budgetExhausted) return true;
            ++queriedSamples;
            if (!sampleVisible) return true;
            ++visibleSamples;

            lightingMath::Rgbd brdf{};
            double normalLightCosine = 0.0;
            const lightingMath::MathResult brdfResult =
                lightingMath::evaluateCookTorranceGgxPrepared(
                    material, baseColor, shadingNormal, incoming,
                    viewDirection, brdf, &normalLightCosine);
            if (brdfResult ==
                lightingMath::MathResult::DegenerateDirection)
                return true;
            if (brdfResult != lightingMath::MathResult::Success)
                return false;
            const double distanceSquared =
                delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
            const double scale = light.width_m * light.height_m *
                emitterCosine * normalLightCosine / distanceSquared;
            if (!(scale > 0.0) || !std::isfinite(scale)) return true;
            accumulated[0] += brdf.r * light.radiance.r * scale;
            accumulated[1] += brdf.g * light.radiance.g * scale;
            accumulated[2] += brdf.b * light.radiance.b * scale;
            return std::isfinite(accumulated[0]) &&
                   std::isfinite(accumulated[1]) &&
                   std::isfinite(accumulated[2]);
        };

        for (uint32_t sample = 0; sample < initialSamples; ++sample)
            if (!accumulateSample(sample)) return false;
        const bool partialVisibility = queriedSamples != 0 &&
            visibleSamples != 0 && visibleSamples != queriedSamples;
        if (initialSamples == kAreaShadowBaseSamples && partialVisibility &&
            initialSamples < sampleLimit) {
            const uint32_t raysAfterInitial = tileStats.rays >=
                    rayShadowSettings_.maximum_rays_per_tile
                ? 0u
                : rayShadowSettings_.maximum_rays_per_tile -
                      static_cast<uint32_t>(tileStats.rays);
            const uint32_t refinementSamples = std::min(
                sampleLimit - initialSamples, raysAfterInitial);
            for (uint32_t sample = 0; sample < refinementSamples; ++sample)
                if (!accumulateSample(initialSamples + sample)) return false;
        }
        if (processedSamples == 0) return true;
        output = {accumulated[0] / processedSamples,
                  accumulated[1] / processedSamples,
                  accumulated[2] / processedSamples};
        return std::isfinite(output.r) && std::isfinite(output.g) &&
               std::isfinite(output.b);
    }

    bool evaluateLightingRadiance(
        const PreparedPrimitive& primitive, uint32_t tileIndex,
        size_t pixelIndex, double q, const double weights[3],
        const uint16_t textureLinearQ16[3],
        LightingHdrSample& output,
        lightingMath::PaletteLightingResponse* responseOutput = nullptr,
        const CoarseLightingSurface* precomputedCoarseSurface = nullptr) const {
        output = {};
        if (responseOutput) *responseOutput = {};
        if (!lightingFrameActive_ || !(q > 0.0) ||
            !std::isfinite(q) ||
            primitive.lightingAttributeIndex == kNoLightingInput ||
            primitive.lightingAttributeIndex >= lightingAttributes_.size())
            return false;
        const LightingPrimitiveAttributes& attributes =
            lightingAttributes_[primitive.lightingAttributeIndex];
        if (attributes.materialIndex >= lightingMaterials_.size() ||
            attributes.materialIndex >= lightingPreparedMaterials_.size() ||
            attributes.materialIndex >= lightingSurfaceMaps_.size() ||
            lightingLights_.empty())
            return false;
        const VoodkaEnhancedLightingMaterialV1& material =
            lightingMaterials_[attributes.materialIndex];
        const lightingMath::SurfaceMapBinding& surfaceMaps =
            lightingSurfaceMaps_[attributes.materialIndex];
        if (responseOutput &&
            (material.shading_model !=
                 VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS ||
             material.metallic_factor != 0.0f ||
             lightingEnvironmentBound_ || lightingOcclusionMapsBound_ ||
             lightingGtaoSettings_.enabled != 0 || shadowMapActive_ ||
             rayShadowLightActive_))
            return false;
        const bool needsSurfaceMapping =
            surfaceMaps.normal_map.pixels || surfaceMaps.height_map.pixels;
        const bool needsMappingCoordinates = needsSurfaceMapping ||
            (lightingOcclusionMapsBound_ &&
             attributes.materialIndex < lightingOcclusionMaps_.size());
        if (precomputedCoarseSurface &&
            (needsSurfaceMapping || needsMappingCoordinates))
            return false;
        const double reciprocalQ =
            precomputedCoarseSurface && !needsMappingCoordinates
                ? 0.0 : 1.0 / q;
        lightingMath::Vec3d position{};
        lightingMath::Vec3d normal{};
        lightingMath::Vec3d tangent{};
        double mappingUOverDepth = 0.0;
        double mappingVOverDepth = 0.0;
        double tangentHandednessOverDepth = 0.0;
        double* positionComponents[3]{&position.x, &position.y, &position.z};
        double* normalComponents[3]{&normal.x, &normal.y, &normal.z};
        double* tangentComponents[3]{&tangent.x, &tangent.y, &tangent.z};
        if (precomputedCoarseSurface) {
            position = precomputedCoarseSurface->position;
            normal = precomputedCoarseSurface->normal;
        } else {
            for (size_t axis = 0; axis < 3; ++axis) {
                double positionOverDepth = 0.0;
                double normalOverDepth = 0.0;
                double tangentOverDepth = 0.0;
                for (size_t vertex = 0; vertex < 3; ++vertex) {
                    positionOverDepth += weights[vertex] *
                        attributes.vertex[vertex].positionOverDepth[axis];
                    normalOverDepth += weights[vertex] *
                        attributes.vertex[vertex].normalOverDepth[axis];
                    if (needsSurfaceMapping)
                        tangentOverDepth += weights[vertex] *
                            attributes.vertex[vertex].tangentOverDepth[axis];
                }
                *positionComponents[axis] =
                    positionOverDepth * reciprocalQ;
                *normalComponents[axis] = normalOverDepth * reciprocalQ;
                if (needsSurfaceMapping)
                    *tangentComponents[axis] =
                        tangentOverDepth * reciprocalQ;
            }
        }
        if (needsMappingCoordinates) {
            for (size_t vertex = 0; vertex < 3; ++vertex) {
                mappingUOverDepth += weights[vertex] *
                    attributes.vertex[vertex].mappingUOverDepth;
                mappingVOverDepth += weights[vertex] *
                    attributes.vertex[vertex].mappingVOverDepth;
                if (needsSurfaceMapping)
                    tangentHandednessOverDepth += weights[vertex] *
                        attributes.vertex[vertex].tangentHandednessOverDepth;
            }
        }
        const double mappingU = needsMappingCoordinates
            ? mappingUOverDepth * reciprocalQ : 0.0;
        const double mappingV = needsMappingCoordinates
            ? mappingVOverDepth * reciprocalQ : 0.0;
        const double tangentHandedness = needsSurfaceMapping
            ? tangentHandednessOverDepth * reciprocalQ : 0.0;
        if (!std::isfinite(position.x) || !std::isfinite(position.y) ||
            !std::isfinite(position.z) || !std::isfinite(normal.x) ||
            !std::isfinite(normal.y) || !std::isfinite(normal.z) ||
            (needsSurfaceMapping &&
             (!std::isfinite(tangent.x) || !std::isfinite(tangent.y) ||
              !std::isfinite(tangent.z) ||
              !std::isfinite(tangentHandedness))) ||
            (needsMappingCoordinates &&
             (!std::isfinite(mappingU) || !std::isfinite(mappingV))))
            return false;

        lightingMath::Vec3d geometricNormal = normal;
        if (!precomputedCoarseSurface &&
            material.cull_mode == VK_ENHANCED_LIGHTING_CULL_NONE) {
            /* Two-sided surfaces use the visible hemisphere for BRDF, AO,
             * normal-map, and shadow-bias work. */
            const double normalViewSide =
                geometricNormal.x *
                    (lightingResolve_.camera_position_world_m[0] -
                     position.x) +
                geometricNormal.y *
                    (lightingResolve_.camera_position_world_m[1] -
                     position.y) +
                geometricNormal.z *
                    (lightingResolve_.camera_position_world_m[2] -
                     position.z);
            if (normalViewSide < 0.0) {
                geometricNormal = {-geometricNormal.x,
                                   -geometricNormal.y,
                                   -geometricNormal.z};
                normal = geometricNormal;
            }
        }
        if (surfaceMaps.normal_map.pixels || surfaceMaps.height_map.pixels) {
            lightingMath::Vec3d mappedNormal{};
            if (lightingMath::evaluateMappedSurfaceNormal(
                    &surfaceMaps, mappingU, mappingV, geometricNormal,
                    tangent, tangentHandedness, mappedNormal) !=
                lightingMath::MathResult::Success)
                return false;
            normal = mappedNormal;
        }

        double diffuseIndirectOcclusion = 1.0;
        if (attributes.materialIndex < lightingOcclusionMaps_.size() &&
            lightingOcclusionMapsBound_ &&
            lightingMath::evaluateOcclusionMap(
                &lightingOcclusionMaps_[attributes.materialIndex],
                mappingU, mappingV, diffuseIndirectOcclusion) !=
                lightingMath::MathResult::Success)
            return false;
        if (lightingGtaoSettings_.enabled != 0) {
            if (pixelIndex >= visibilitySamples_.size() ||
                gtaoSurfacePoints_.empty() || gtaoFactors_.empty())
                return false;
            lightingMath::UnitVec3d unitGeometricNormal{};
            if (lightingMath::makeUnitDirection(
                    geometricNormal, unitGeometricNormal) !=
                lightingMath::MathResult::Success)
                return false;
            const double viewDepth =
                attributes.cameraDepthScaleToMeters / q;
            const double relativePosition[3]{
                position.x - lightingResolve_.camera_position_world_m[0],
                position.y - lightingResolve_.camera_position_world_m[1],
                position.z - lightingResolve_.camera_position_world_m[2]};
            ambientOcclusion::GtaoSurfacePoint fullSurface{};
            for (size_t axis = 0; axis < 3; ++axis) {
                if (!std::isfinite(relativePosition[axis]) ||
                    std::abs(relativePosition[axis]) >
                        std::numeric_limits<float>::max())
                    return false;
                fullSurface.position_relative_to_camera[axis] =
                    static_cast<float>(relativePosition[axis]);
            }
            fullSurface.normal_world[0] =
                static_cast<float>(unitGeometricNormal.value.x);
            fullSurface.normal_world[1] =
                static_cast<float>(unitGeometricNormal.value.y);
            fullSurface.normal_world[2] =
                static_cast<float>(unitGeometricNormal.value.z);
            if (!(viewDepth > 0.0) || !std::isfinite(viewDepth) ||
                viewDepth > std::numeric_limits<float>::max())
                return false;
            fullSurface.view_depth_m = static_cast<float>(viewDepth);
            fullSurface.valid = 1;
            double screenOcclusion = 1.0;
            const uint32_t pixelX = static_cast<uint32_t>(pixelIndex % pitch_);
            const uint32_t pixelY = static_cast<uint32_t>(pixelIndex / pitch_);
            if (pixelY >= height_ ||
                !ambientOcclusion::upsampleGtaoAtPixel(
                    fullSurface, gtaoSurfacePoints_.data(),
                    gtaoFactors_.data(), width_ / 2u + width_ % 2u,
                    height_ / 2u + height_ % 2u, pixelX, pixelY,
                    gtaoSettings_, screenOcclusion))
                return false;
            diffuseIndirectOcclusion *= screenOcclusion;
        }

        lightingMath::Rgbd baseColor{
            (textureLinearQ16[0] / 65535.0) *
                material.base_color_linear_rgba[0],
            (textureLinearQ16[1] / 65535.0) *
                material.base_color_linear_rgba[1],
            (textureLinearQ16[2] / 65535.0) *
                material.base_color_linear_rgba[2]};
        lightingMath::Rgbd radiance{
            material.emissive_linear_rgb[0],
            material.emissive_linear_rgb[1],
            material.emissive_linear_rgb[2]};
        double paletteBaseIndependent[3]{
            radiance.r, radiance.g, radiance.b};
        double paletteDiffuseResponse[3]{};
        if (material.shading_model ==
            VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS) {
            const lightingMath::Vec3d viewDirection{
                lightingResolve_.camera_position_world_m[0] - position.x,
                lightingResolve_.camera_position_world_m[1] - position.y,
                lightingResolve_.camera_position_world_m[2] - position.z};
            const lightingMath::PreparedGgxMaterial& preparedMaterial =
                lightingPreparedMaterials_[attributes.materialIndex];
            const lightingMath::Rgbd f0{
                preparedMaterial.dielectric_f0 * (1.0 -
                    preparedMaterial.metallic) +
                    baseColor.r * preparedMaterial.metallic,
                preparedMaterial.dielectric_f0 * (1.0 -
                    preparedMaterial.metallic) +
                    baseColor.g * preparedMaterial.metallic,
                preparedMaterial.dielectric_f0 * (1.0 -
                    preparedMaterial.metallic) +
                    baseColor.b * preparedMaterial.metallic};
            if (lightingEnvironmentBound_ &&
                (lightingEnvironmentFlags_ &
                 (VK_ENHANCED_LIGHTING_ENVIRONMENT_DIFFUSE_SH9 |
                  VK_ENHANCED_LIGHTING_ENVIRONMENT_SPECULAR_GGX)) != 0) {
                lightingMath::UnitVec3d unitNormal{};
                lightingMath::UnitVec3d unitView{};
                const lightingMath::MathResult normalResult =
                    lightingMath::makeUnitDirection(normal, unitNormal);
                const lightingMath::MathResult viewResult =
                    lightingMath::makeUnitDirection(viewDirection, unitView);
                if (normalResult != lightingMath::MathResult::Success ||
                    viewResult != lightingMath::MathResult::Success)
                    return false;
                const double normalView = std::clamp(
                    unitNormal.value.x * unitView.value.x +
                    unitNormal.value.y * unitView.value.y +
                    unitNormal.value.z * unitView.value.z,
                    0.0, 1.0);
                const double roughness = material.roughness_factor;
                if ((lightingEnvironmentFlags_ &
                     VK_ENHANCED_LIGHTING_ENVIRONMENT_DIFFUSE_SH9) != 0) {
                    lightingMath::Rgbd irradiance{};
                    if (lightingMath::evaluateDiffuseIrradianceSh9(
                            lightingDiffuseSh9_, normal, irradiance) !=
                        lightingMath::MathResult::Success)
                        return false;
                    const double oneMinusNoV = 1.0 - normalView;
                    const double fresnelFactor =
                        oneMinusNoV * oneMinusNoV * oneMinusNoV *
                        oneMinusNoV * oneMinusNoV;
                    const double f0Channels[3]{f0.r, f0.g, f0.b};
                    const double colorChannels[3]{
                        baseColor.r, baseColor.g, baseColor.b};
                    double diffuseChannels[3]{};
                    for (size_t channel = 0; channel < 3; ++channel) {
                        const double viewFresnel = f0Channels[channel] +
                            (1.0 - f0Channels[channel]) * fresnelFactor;
                        const double averageFresnel = f0Channels[channel] +
                            (1.0 - f0Channels[channel]) / 21.0;
                        diffuseChannels[channel] =
                            (1.0 - preparedMaterial.metallic) *
                            (1.0 - viewFresnel) * (1.0 - averageFresnel) *
                            colorChannels[channel] * diffuseIndirectOcclusion /
                            lightingMath::kPi;
                    }
                    radiance.r += irradiance.r * diffuseChannels[0];
                    radiance.g += irradiance.g * diffuseChannels[1];
                    radiance.b += irradiance.b * diffuseChannels[2];
                }
                if ((lightingEnvironmentFlags_ &
                     VK_ENHANCED_LIGHTING_ENVIRONMENT_SPECULAR_GGX) != 0 &&
                    normalView > 0.0) {
                    environmentLighting::EnvironmentMipSelection mipSelection{};
                    if (environmentLighting::selectEnvironmentMip(
                            lightingEnvironmentRoughness_.data(),
                            lightingEnvironmentMipCount_, roughness,
                            mipSelection) != lightingMath::MathResult::Success)
                        return false;
                    const lightingMath::Vec3d reflectionDirection{
                        2.0 * normalView * unitNormal.value.x -
                            unitView.value.x,
                        2.0 * normalView * unitNormal.value.y -
                            unitView.value.y,
                        2.0 * normalView * unitNormal.value.z -
                            unitView.value.z};
                    lightingMath::Rgbd lowerRadiance{};
                    lightingMath::Rgbd upperRadiance{};
                    if (environmentLighting::sampleEnvironmentLatLong(
                            lightingEnvironmentMips_[mipSelection.lower],
                            reflectionDirection, lowerRadiance) !=
                        lightingMath::MathResult::Success)
                        return false;
                    upperRadiance = lowerRadiance;
                    if (mipSelection.upper != mipSelection.lower &&
                        environmentLighting::sampleEnvironmentLatLong(
                            lightingEnvironmentMips_[mipSelection.upper],
                            reflectionDirection, upperRadiance) !=
                            lightingMath::MathResult::Success)
                        return false;
                    const lightingMath::Rgbd prefiltered{
                        lowerRadiance.r +
                            (upperRadiance.r - lowerRadiance.r) *
                                mipSelection.blend,
                        lowerRadiance.g +
                            (upperRadiance.g - lowerRadiance.g) *
                                mipSelection.blend,
                        lowerRadiance.b +
                            (upperRadiance.b - lowerRadiance.b) *
                                mipSelection.blend};
                    lightingMath::Rgbd specular{};
                    if (environmentLighting::evaluateSpecularIblSplitSum(
                            prefiltered, f0, normalView, roughness,
                            specular) != lightingMath::MathResult::Success)
                        return false;
                    radiance.r += specular.r;
                    radiance.g += specular.g;
                    radiance.b += specular.b;
                }
            }
            uint32_t lightBegin = 0;
            uint32_t lightEnd = static_cast<uint32_t>(lightingLights_.size());
            if (!lightingTileListsBruteForce_) {
                if (tileIndex + 1u >= lightingTileOffsets_.size())
                    return false;
                lightBegin = lightingTileOffsets_[tileIndex];
                lightEnd = lightingTileOffsets_[tileIndex + 1u];
                if (lightBegin > lightEnd ||
                    lightEnd > lightingTileReferences_.size())
                    return false;
            }
            for (uint32_t reference = lightBegin; reference < lightEnd;
                 ++reference) {
                const uint32_t lightIndex = lightingTileListsBruteForce_
                    ? reference : lightingTileReferences_[reference];
                if (lightIndex >= lightingLights_.size() ||
                    lightIndex >= lightingPreparedLights_.size())
                    return false;
                const VoodkaEnhancedLightingLightV1& light =
                    lightingLights_[lightIndex];
                if (responseOutput && light.type ==
                    VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE)
                    return false;
                if (light.type ==
                    VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE) {
                    const double diffuseScale =
                        (1.0 - lightingPreparedMaterials_[
                            attributes.materialIndex].metallic) *
                        static_cast<double>(light.radiometric_value) *
                        diffuseIndirectOcclusion /
                        lightingMath::kPi;
                    radiance.r += baseColor.r * light.color_linear_rgb[0] *
                                  diffuseScale;
                    radiance.g += baseColor.g * light.color_linear_rgb[1] *
                                  diffuseScale;
                    radiance.b += baseColor.b * light.color_linear_rgb[2] *
                                  diffuseScale;
                    if (responseOutput) {
                        paletteDiffuseResponse[0] +=
                            material.base_color_linear_rgba[0] *
                            light.color_linear_rgb[0] * diffuseScale;
                        paletteDiffuseResponse[1] +=
                            material.base_color_linear_rgba[1] *
                            light.color_linear_rgb[1] * diffuseScale;
                        paletteDiffuseResponse[2] +=
                            material.base_color_linear_rgba[2] *
                            light.color_linear_rgb[2] * diffuseScale;
                    }
                    continue;
                }

                if (light.type == VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE) {
                    lightingMath::Rgbd areaContribution{};
                    const lightingMath::Vec3d areaViewDirection{
                        lightingResolve_.camera_position_world_m[0] -
                            position.x,
                        lightingResolve_.camera_position_world_m[1] -
                            position.y,
                        lightingResolve_.camera_position_world_m[2] -
                            position.z};
                    if (light.casts_shadow != 0) {
                        if (!rayShadowLightActive_ || !rayShadowReady_ ||
                            lightIndex != shadowLightIndex_ ||
                            !evaluateRectangleRayShadow(
                                tileIndex, attributes, weights, baseColor,
                                lightingPreparedMaterials_[
                                    attributes.materialIndex],
                                position, geometricNormal, normal,
                                areaViewDirection,
                                lightingPreparedLights_[lightIndex].rectangle,
                                areaContribution))
                            return false;
                        radiance.r += areaContribution.r;
                        radiance.g += areaContribution.g;
                        radiance.b += areaContribution.b;
                        continue;
                    }
                    const lightingMath::MathResult areaResult =
                        lightingMath::evaluateRectangleGgxLtc(
                            lightingPreparedMaterials_[
                                attributes.materialIndex],
                            baseColor, position, normal,
                            areaViewDirection,
                            lightingPreparedLights_[lightIndex].rectangle,
                            areaContribution);
                    if (areaResult ==
                        lightingMath::MathResult::DegenerateDirection)
                        continue;
                    if (areaResult != lightingMath::MathResult::Success)
                        return false;
                    radiance.r += areaContribution.r;
                    radiance.g += areaContribution.g;
                    radiance.b += areaContribution.b;
                    continue;
                }

                lightingMath::UnitVec3d incomingDirection{};
                double attenuation = 1.0;
                double spotResponse = 1.0;
                bool coAlignedCameraPoint = false;
                if (light.type == VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL) {
                    incomingDirection =
                        lightingPreparedLights_[lightIndex].incomingDirection;
                } else if (light.type == VK_ENHANCED_LIGHTING_LIGHT_POINT ||
                           light.type == VK_ENHANCED_LIGHTING_LIGHT_SPOT) {
                    coAlignedCameraPoint =
                        lightingPreparedLights_[lightIndex]
                            .cameraCoincidentPoint;
                    const lightingMath::Vec3d lightDelta =
                        coAlignedCameraPoint
                            ? viewDirection
                            : lightingMath::Vec3d{
                                  static_cast<double>(
                                      light.position_world_m[0]) - position.x,
                                  static_cast<double>(
                                      light.position_world_m[1]) - position.y,
                                  static_cast<double>(
                                      light.position_world_m[2]) - position.z};
                    double distance = 0.0;
                    const lightingMath::MathResult lightSampleResult =
                        lightingMath::evaluatePointSpotLightSample(
                            lightDelta, light.source_radius_m, light.range_m,
                            incomingDirection, distance, attenuation);
                    if (lightSampleResult ==
                        lightingMath::MathResult::DegenerateDirection)
                        continue;
                    if (lightSampleResult !=
                        lightingMath::MathResult::Success)
                        return false;
                    if (attenuation == 0.0) continue;
                    if (light.type == VK_ENHANCED_LIGHTING_LIGHT_SPOT) {
                        const double cosineTheta =
                            -static_cast<double>(light.direction_world[0]) *
                                incomingDirection.value.x -
                            static_cast<double>(light.direction_world[1]) *
                                incomingDirection.value.y -
                            static_cast<double>(light.direction_world[2]) *
                                incomingDirection.value.z;
                        const lightingMath::MathResult coneResult =
                            lightingMath::spotConeResponse(
                                cosineTheta, light.inner_cone_cos,
                                light.outer_cone_cos, spotResponse);
                        if (coneResult != lightingMath::MathResult::Success)
                            return false;
                        if (spotResponse == 0.0) continue;
                    }
                } else {
                    return false;
                }

                lightingMath::Rgbd brdf{};
                lightingMath::DielectricGgxResponse dielectricResponse{};
                double normalLightCosine = 0.0;
                const lightingMath::MathResult result = responseOutput
                    ? (coAlignedCameraPoint
                        ? lightingMath::
                            evaluateCookTorranceGgxPreparedDielectricResponseWithAlbedoCoAligned(
                                preparedMaterial, baseColor, normal,
                                incomingDirection, brdf, dielectricResponse,
                                &normalLightCosine)
                        : lightingMath::
                            evaluateCookTorranceGgxPreparedDielectricResponseWithAlbedo(
                                preparedMaterial, baseColor, normal,
                                incomingDirection, viewDirection, brdf,
                                dielectricResponse, &normalLightCosine))
                    : (coAlignedCameraPoint
                        ? lightingMath::evaluateCookTorranceGgxPreparedCoAligned(
                              preparedMaterial, baseColor, normal,
                              incomingDirection, brdf, &normalLightCosine)
                        : lightingMath::evaluateCookTorranceGgxPrepared(
                              preparedMaterial, baseColor, normal,
                              incomingDirection, viewDirection, brdf,
                              &normalLightCosine));
                if (result ==
                    lightingMath::MathResult::DegenerateDirection)
                    continue;
                if (result != lightingMath::MathResult::Success) return false;
                const double radiometricScale =
                    static_cast<double>(light.radiometric_value) *
                    attenuation * spotResponse * normalLightCosine;
                if (!(radiometricScale > 0.0)) continue;
                double shadowVisibility = 1.0;
                if (light.casts_shadow != 0) {
                    float priorVisibility = 1.0f;
                    const bool reusedVisibility =
                        lightIndex == shadowLightIndex_ &&
                        findTemporalShadowVisibility(
                            pixelIndex, attributes, q, geometricNormal,
                            priorVisibility);
                    if (reusedVisibility)
                        shadowVisibility = priorVisibility;
                    if (rayShadowLightActive_) {
                        if (!rayShadowReady_ ||
                            lightIndex != shadowLightIndex_)
                            return false;
                        if (!reusedVisibility) {
                            const lightingMath::Vec3d lightPosition{
                                light.position_world_m[0],
                                light.position_world_m[1],
                                light.position_world_m[2]};
                            if (tileIndex >= rayTileCount_) return false;
                            ++rayTileStats_[tileIndex].samples;
                            bool visible = true;
                            bool budgetExhausted = false;
                            if (!queryRayVisibility(
                                    tileIndex, position, geometricNormal,
                                    lightPosition, visible, budgetExhausted))
                                return false;
                            shadowVisibility =
                                !budgetExhausted && !visible ? 0.0 : 1.0;
                        }
                    } else {
                    if (!shadowMapActive_ || shadowViewCount_ == 0 ||
                        lightIndex != shadowLightIndex_)
                        return false;
                    if (!reusedVisibility) {
                    const double worldPosition[3]{
                        position.x, position.y, position.z};
                    const double receiverNormal[3]{
                        geometricNormal.x, geometricNormal.y,
                        geometricNormal.z};
                    shadowMaps::QueryStats queryStats{};
                    const double receiverViewDepth =
                        attributes.cameraDepthScaleToMeters / q;
                    if (!shadowMaps::sampleVisibility(
                            shadowViews_.data(), shadowViewCount_,
                            shadowDepth_.data(), shadowDepth_.size(),
                            worldPosition, receiverNormal, receiverViewDepth,
                            lightingFrame_.depth.constant_bias_m,
                            lightingFrame_.depth.slope_bias_scale,
                            lightingFrame_.depth.max_bias_m,
                            shadowSettings_.pcf_radius_texels,
                            shadowSettings_.cascade_overlap_fraction,
                            shadowVisibility, &queryStats))
                        return false;
                    if (statsEnabled_) {
                        shadowPcfTapCount_.fetch_add(
                            queryStats.pcf_taps,
                            std::memory_order_relaxed);
                        shadowCascadeBlendCount_.fetch_add(
                            queryStats.cascade_blends,
                            std::memory_order_relaxed);
                    }
                    }
                    }
                    if (temporalShadingActive_ &&
                        pixelIndex < temporalShadowVisibility_.size())
                        temporalShadowVisibility_[pixelIndex] =
                            static_cast<float>(std::clamp(
                                shadowVisibility, 0.0, 1.0));
                    if (!(shadowVisibility > 0.0)) continue;
                }
                const double visibilityScale =
                    radiometricScale * shadowVisibility;
                radiance.r += brdf.r * light.color_linear_rgb[0] *
                              visibilityScale;
                radiance.g += brdf.g * light.color_linear_rgb[1] *
                              visibilityScale;
                radiance.b += brdf.b * light.color_linear_rgb[2] *
                              visibilityScale;
                if (responseOutput) {
                    const double lightColor[3]{
                        light.color_linear_rgb[0],
                        light.color_linear_rgb[1],
                        light.color_linear_rgb[2]};
                    const double baseIndependent[3]{
                        dielectricResponse.base_independent.r,
                        dielectricResponse.base_independent.g,
                        dielectricResponse.base_independent.b};
                    const double diffuseResponse[3]{
                        dielectricResponse.diffuse_per_unit_albedo.r,
                        dielectricResponse.diffuse_per_unit_albedo.g,
                        dielectricResponse.diffuse_per_unit_albedo.b};
                    for (size_t channel = 0; channel < 3; ++channel) {
                        paletteBaseIndependent[channel] +=
                            baseIndependent[channel] * lightColor[channel] *
                            visibilityScale;
                        paletteDiffuseResponse[channel] +=
                            diffuseResponse[channel] *
                            material.base_color_linear_rgba[channel] *
                            lightColor[channel] * visibilityScale;
                    }
                }
            }
        } else {
            if (responseOutput) return false;
            radiance.r += baseColor.r;
            radiance.g += baseColor.g;
            radiance.b += baseColor.b;
        }

        if (!std::isfinite(radiance.r) || !std::isfinite(radiance.g) ||
            !std::isfinite(radiance.b) || radiance.r < 0.0 ||
            radiance.g < 0.0 || radiance.b < 0.0 ||
            radiance.r > std::numeric_limits<float>::max() ||
            radiance.g > std::numeric_limits<float>::max() ||
            radiance.b > std::numeric_limits<float>::max())
            return false;
        output.radiance[0] = static_cast<float>(radiance.r);
        output.radiance[1] = static_cast<float>(radiance.g);
        output.radiance[2] = static_cast<float>(radiance.b);
        output.generation = lightingSampleGeneration_;
        if (responseOutput) {
            const double independent[3]{
                paletteBaseIndependent[0], paletteBaseIndependent[1],
                paletteBaseIndependent[2]};
            for (size_t channel = 0; channel < 3; ++channel) {
                if (!std::isfinite(independent[channel]) ||
                    !std::isfinite(paletteDiffuseResponse[channel]) ||
                    independent[channel] < 0.0 ||
                    paletteDiffuseResponse[channel] < 0.0 ||
                    independent[channel] > std::numeric_limits<float>::max() ||
                    paletteDiffuseResponse[channel] >
                        std::numeric_limits<float>::max())
                    return false;
                responseOutput->base_independent[channel] =
                    static_cast<float>(independent[channel]);
                responseOutput->diffuse_per_palette_albedo[channel] =
                    static_cast<float>(paletteDiffuseResponse[channel]);
            }
            responseOutput->generation = lightingSampleGeneration_;
        }
        return true;
    }

    bool prepareCameraSourceLightingPairPlan(
        const PreparedPrimitive& primitive, uint32_t tileIndex,
        CameraSourceLightingPairPlan& output) const {
        output = {};
        if (!lightingFrameActive_ || qualityLowerLightingRateActive_ ||
            activeAAMode_ != VK_ENHANCED_AA_NONE ||
            p3ScreenRollHistoryEnabled_ || temporalShadingActive_ ||
            lightingEnvironmentBound_ || lightingOcclusionMapsBound_ ||
            lightingGtaoSettings_.enabled != 0 || shadowMapActive_ ||
            rayShadowLightActive_ ||
            primitive.lightingAttributeIndex == kNoLightingInput ||
            primitive.lightingAttributeIndex >= lightingAttributes_.size())
            return false;
        const LightingPrimitiveAttributes& attributes =
            lightingAttributes_[primitive.lightingAttributeIndex];
        if (attributes.materialIndex >= lightingMaterials_.size() ||
            attributes.materialIndex >= lightingPreparedMaterials_.size() ||
            attributes.materialIndex >= lightingSurfaceMaps_.size() ||
            attributes.materialIndex >= lightingOcclusionMaps_.size())
            return false;
        const VoodkaEnhancedLightingMaterialV1& material =
            lightingMaterials_[attributes.materialIndex];
        const lightingMath::SurfaceMapBinding& surfaceMaps =
            lightingSurfaceMaps_[attributes.materialIndex];
        if (material.shading_model !=
                VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS ||
            material.alpha_mode != VK_ENHANCED_LIGHTING_ALPHA_OPAQUE ||
            surfaceMaps.normal_map.pixels || surfaceMaps.height_map.pixels ||
            lightingOcclusionMaps_[attributes.materialIndex].texture.pixels ||
            lightingLights_.empty() ||
            lightingPreparedLights_.size() != lightingLights_.size())
            return false;

        if (!lightingTileListsBruteForce_) {
            if (tileIndex + 1u >= lightingTileOffsets_.size()) return false;
            output.lightBegin = lightingTileOffsets_[tileIndex];
            output.lightEnd = lightingTileOffsets_[tileIndex + 1u];
            if (output.lightBegin > output.lightEnd ||
                output.lightEnd > lightingTileReferences_.size())
                return false;
            output.bruteForce = false;
        } else {
            output.lightBegin = 0;
            output.lightEnd = static_cast<uint32_t>(lightingLights_.size());
            output.bruteForce = true;
        }

        bool hasCameraPoint = false;
        for (uint32_t reference = output.lightBegin;
             reference < output.lightEnd; ++reference) {
            const uint32_t lightIndex = output.bruteForce
                ? reference : lightingTileReferences_[reference];
            if (lightIndex >= lightingLights_.size()) return false;
            const VoodkaEnhancedLightingLightV1& light =
                lightingLights_[lightIndex];
            if (light.casts_shadow != 0) return false;
            if (light.type == VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE)
                continue;
            if (light.type != VK_ENHANCED_LIGHTING_LIGHT_POINT ||
                !lightingPreparedLights_[lightIndex].cameraCoincidentPoint)
                return false;
            if (!hasCameraPoint) {
                hasCameraPoint = true;
                output.firstCameraPoint = lightIndex;
            }
        }
        return hasCameraPoint;
    }

    bool evaluateCameraSourceLightingPair(
        const PreparedPrimitive& primitive,
        const CameraSourceLightingPairPlan& plan,
        const double q[2], const double weights[2][3],
        const uint16_t textureLinearQ16[2][3],
        LightingHdrSample output[2]) const {
        if (!(q[0] > 0.0) || !(q[1] > 0.0) ||
            !std::isfinite(q[0]) || !std::isfinite(q[1]))
            return false;
        const LightingPrimitiveAttributes& attributes =
            lightingAttributes_[primitive.lightingAttributeIndex];
        const uint32_t materialIndex = attributes.materialIndex;
        const VoodkaEnhancedLightingMaterialV1& material =
            lightingMaterials_[materialIndex];
        const lightingMath::PreparedGgxMaterial& preparedMaterial =
            lightingPreparedMaterials_[materialIndex];
        lightingMath::CoAlignedGgxSample brdfSamples[2]{};
        lightingMath::Vec3d positions[2]{};
        lightingMath::Vec3d viewDirections[2]{};
        double cameraPointAttenuation[2]{};
        const double camera[3]{
            lightingResolve_.camera_position_world_m[0],
            lightingResolve_.camera_position_world_m[1],
            lightingResolve_.camera_position_world_m[2]};
        for (size_t lane = 0; lane < 2; ++lane) {
            const double reciprocalQ = 1.0 / q[lane];
            double* position[3]{&positions[lane].x, &positions[lane].y,
                                &positions[lane].z};
            double* normal[3]{&brdfSamples[lane].normal.x,
                              &brdfSamples[lane].normal.y,
                              &brdfSamples[lane].normal.z};
            for (size_t axis = 0; axis < 3; ++axis) {
                double positionOverDepth = 0.0;
                double normalOverDepth = 0.0;
                for (size_t vertex = 0; vertex < 3; ++vertex) {
                    positionOverDepth += weights[lane][vertex] *
                        attributes.vertex[vertex].positionOverDepth[axis];
                    normalOverDepth += weights[lane][vertex] *
                        attributes.vertex[vertex].normalOverDepth[axis];
                }
                *position[axis] = positionOverDepth * reciprocalQ;
                *normal[axis] = normalOverDepth * reciprocalQ;
            }
            if (!std::isfinite(positions[lane].x) ||
                !std::isfinite(positions[lane].y) ||
                !std::isfinite(positions[lane].z) ||
                !std::isfinite(brdfSamples[lane].normal.x) ||
                !std::isfinite(brdfSamples[lane].normal.y) ||
                !std::isfinite(brdfSamples[lane].normal.z))
                return false;
            if (material.cull_mode == VK_ENHANCED_LIGHTING_CULL_NONE) {
                const double normalViewSide =
                    brdfSamples[lane].normal.x *
                        (camera[0] - positions[lane].x) +
                    brdfSamples[lane].normal.y *
                        (camera[1] - positions[lane].y) +
                    brdfSamples[lane].normal.z *
                        (camera[2] - positions[lane].z);
                if (!std::isfinite(normalViewSide)) return false;
                if (normalViewSide < 0.0) {
                    brdfSamples[lane].normal.x =
                        -brdfSamples[lane].normal.x;
                    brdfSamples[lane].normal.y =
                        -brdfSamples[lane].normal.y;
                    brdfSamples[lane].normal.z =
                        -brdfSamples[lane].normal.z;
                }
            }
            viewDirections[lane] = {
                camera[0] - positions[lane].x,
                camera[1] - positions[lane].y,
                camera[2] - positions[lane].z};
            brdfSamples[lane].base_color_linear = {
                (textureLinearQ16[lane][0] / 65535.0) *
                    material.base_color_linear_rgba[0],
                (textureLinearQ16[lane][1] / 65535.0) *
                    material.base_color_linear_rgba[1],
                (textureLinearQ16[lane][2] / 65535.0) *
                    material.base_color_linear_rgba[2]};
        }

        const VoodkaEnhancedLightingLightV1& cameraPointSource =
            lightingLights_[plan.firstCameraPoint];
        lightingMath::UnitVec3d cameraPointDirections[2]{};
        double cameraPointDistances[2]{};
        lightingMath::MathResult cameraPointResults[2]{};
        lightingMath::evaluatePointSpotLightSamplePair(
            viewDirections, cameraPointSource.source_radius_m,
            cameraPointSource.range_m, cameraPointDirections,
            cameraPointDistances, cameraPointAttenuation,
            cameraPointResults);
        (void)cameraPointDistances;
        for (size_t lane = 0; lane < 2; ++lane) {
            if (cameraPointResults[lane] !=
                lightingMath::MathResult::Success)
                return false;
            brdfSamples[lane].unit_light_and_view_direction =
                cameraPointDirections[lane];
        }

        lightingMath::Rgbd brdf[2]{};
        double normalLightCosine[2]{};
        lightingMath::MathResult brdfResults[2]{};
        lightingMath::evaluateCookTorranceGgxPreparedCoAlignedPair(
            preparedMaterial, brdfSamples, brdf, normalLightCosine,
            brdfResults);
        for (size_t lane = 0; lane < 2; ++lane)
            if (brdfResults[lane] != lightingMath::MathResult::Success)
                return false;

        double radiance[2][3]{};
        for (size_t lane = 0; lane < 2; ++lane) {
            radiance[lane][0] = material.emissive_linear_rgb[0];
            radiance[lane][1] = material.emissive_linear_rgb[1];
            radiance[lane][2] = material.emissive_linear_rgb[2];
        }
        for (uint32_t reference = plan.lightBegin;
             reference < plan.lightEnd; ++reference) {
            const uint32_t lightIndex = plan.bruteForce
                ? reference : lightingTileReferences_[reference];
            const VoodkaEnhancedLightingLightV1& light =
                lightingLights_[lightIndex];
            if (light.type == VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE) {
                const double diffuseScale =
                    (1.0 - preparedMaterial.metallic) *
                    static_cast<double>(light.radiometric_value) /
                    lightingMath::kPi;
                for (size_t lane = 0; lane < 2; ++lane) {
                    radiance[lane][0] +=
                        brdfSamples[lane].base_color_linear.r *
                        light.color_linear_rgb[0] * diffuseScale;
                    radiance[lane][1] +=
                        brdfSamples[lane].base_color_linear.g *
                        light.color_linear_rgb[1] * diffuseScale;
                    radiance[lane][2] +=
                        brdfSamples[lane].base_color_linear.b *
                        light.color_linear_rgb[2] * diffuseScale;
                }
                continue;
            }
            double attenuation[2]{};
            if (lightIndex == plan.firstCameraPoint) {
                attenuation[0] = cameraPointAttenuation[0];
                attenuation[1] = cameraPointAttenuation[1];
            } else {
                lightingMath::UnitVec3d unusedDirections[2]{};
                double unusedDistances[2]{};
                lightingMath::MathResult localLightResults[2]{};
                lightingMath::evaluatePointSpotLightSamplePair(
                    viewDirections, light.source_radius_m, light.range_m,
                    unusedDirections, unusedDistances, attenuation,
                    localLightResults);
                (void)unusedDirections;
                (void)unusedDistances;
                if (localLightResults[0] !=
                        lightingMath::MathResult::Success ||
                    localLightResults[1] !=
                        lightingMath::MathResult::Success)
                    return false;
            }
            for (size_t lane = 0; lane < 2; ++lane) {
                const double radiometricScale =
                    static_cast<double>(light.radiometric_value) *
                    attenuation[lane] * normalLightCosine[lane];
                if (!(radiometricScale > 0.0)) continue;
                radiance[lane][0] += brdf[lane].r *
                    light.color_linear_rgb[0] * radiometricScale;
                radiance[lane][1] += brdf[lane].g *
                    light.color_linear_rgb[1] * radiometricScale;
                radiance[lane][2] += brdf[lane].b *
                    light.color_linear_rgb[2] * radiometricScale;
            }
        }

        for (size_t lane = 0; lane < 2; ++lane) {
            for (size_t channel = 0; channel < 3; ++channel)
                if (!std::isfinite(radiance[lane][channel]) ||
                    radiance[lane][channel] < 0.0 ||
                    radiance[lane][channel] >
                        std::numeric_limits<float>::max())
                    return false;
            output[lane].radiance[0] = static_cast<float>(radiance[lane][0]);
            output[lane].radiance[1] = static_cast<float>(radiance[lane][1]);
            output[lane].radiance[2] = static_cast<float>(radiance[lane][2]);
            output[lane].generation = lightingSampleGeneration_;
        }
        return true;
    }

    static double toneMapExposedValue(double exposed,
                                     uint32_t toneMap) noexcept {
        switch (toneMap) {
        case VK_ENHANCED_LIGHTING_TONE_MAP_LINEAR_CLAMP:
            return std::min(exposed, 1.0);
        case VK_ENHANCED_LIGHTING_TONE_MAP_REINHARD:
            return exposed / (1.0 + exposed);
        case VK_ENHANCED_LIGHTING_TONE_MAP_ACES_FITTED: {
            constexpr double kAcesNumeratorQuadratic = 2.51;
            constexpr double kAcesNumeratorLinear = 0.03;
            constexpr double kAcesDenominatorQuadratic = 2.43;
            constexpr double kAcesDenominatorLinear = 0.59;
            constexpr double kAcesDenominatorConstant = 0.14;
            const double numerator = exposed *
                (kAcesNumeratorQuadratic * exposed +
                 kAcesNumeratorLinear);
            const double denominator = exposed *
                (kAcesDenominatorQuadratic * exposed +
                 kAcesDenominatorLinear) + kAcesDenominatorConstant;
            return std::clamp(numerator / denominator, 0.0, 1.0);
        }
        default:
            return 0.0;
        }
    }

    static uint16_t quantizeToneMappedValue(double mapped) noexcept {
        return static_cast<uint16_t>(std::lround(
            std::clamp(mapped, 0.0, 1.0) * 65535.0));
    }

    void ensureToneMapResolveTable(uint32_t toneMap) noexcept {
        if (toneMapResolveTableReady_ &&
            toneMapResolveTableToneMap_ == toneMap)
            return;
        for (size_t index = 0; index < kToneMapResolveTableEntryCount;
             ++index) {
            const double exposed = toneMapResolveTableRadianceAtIndex(index);
            toneMapResolveTable_[index] = quantizeToneMappedValue(
                toneMapExposedValue(exposed, toneMap));
        }
        toneMapResolveTableToneMap_ = toneMap;
        toneMapResolveTableReady_ = true;
    }

    uint16_t toneMapResolveComponent(double linearRadiance) const noexcept {
        const double exposed = std::max(
            0.0, linearRadiance * lightingResolve_.exposure_scale);
        if (toneMapResolveTableReady_ &&
            toneMapResolveTableToneMap_ == lightingResolve_.tone_map &&
            std::isfinite(exposed) &&
            exposed <= kToneMapResolveTableMaximumExposedRadiance) {
            const size_t index = toneMapResolveTableIndex(exposed);
            return toneMapResolveTable_[index];
        }
        return quantizeToneMappedValue(
            toneMapExposedValue(exposed, lightingResolve_.tone_map));
    }

    static size_t toneMapResolveTableIndex(double exposed) noexcept {
        if (exposed <= kToneMapResolveTableLowRangeMaximumRadiance) {
            const double lowPosition = exposed *
                (static_cast<double>(
                     kToneMapResolveTableLowRangeMaximumIndex) /
                 kToneMapResolveTableLowRangeMaximumRadiance);
            return static_cast<size_t>(std::clamp(
                std::floor(lowPosition + 0.5), 0.0,
                static_cast<double>(
                    kToneMapResolveTableLowRangeMaximumIndex)));
        }
        const double highPosition =
            (exposed - kToneMapResolveTableLowRangeMaximumRadiance) *
            (static_cast<double>(
                 kToneMapResolveTableHighRangeMaximumIndex) /
             (kToneMapResolveTableMaximumExposedRadiance -
              kToneMapResolveTableLowRangeMaximumRadiance));
        return kToneMapResolveTableHighRangeStartIndex +
            static_cast<size_t>(std::clamp(
                std::floor(highPosition + 0.5), 0.0,
                static_cast<double>(
                    kToneMapResolveTableHighRangeMaximumIndex)));
    }

    static double toneMapResolveTableRadianceAtIndex(
        size_t index) noexcept {
        return index <= kToneMapResolveTableLowRangeMaximumIndex
            ? static_cast<double>(index) *
                (kToneMapResolveTableLowRangeMaximumRadiance /
                 static_cast<double>(
                     kToneMapResolveTableLowRangeMaximumIndex))
            : kToneMapResolveTableLowRangeMaximumRadiance +
                static_cast<double>(
                    index - kToneMapResolveTableHighRangeStartIndex) *
                ((kToneMapResolveTableMaximumExposedRadiance -
                  kToneMapResolveTableLowRangeMaximumRadiance) /
                 static_cast<double>(
                     kToneMapResolveTableHighRangeMaximumIndex));
    }

    double toneMapLightingValue(double linearRadiance) const {
        const double exposed = std::max(
            0.0, linearRadiance * lightingResolve_.exposure_scale);
        return toneMapExposedValue(exposed, lightingResolve_.tone_map);
    }

    uint8_t storeLightingSample(
        const PreparedPrimitive& primitive, uint32_t tileIndex,
        size_t pixelIndex, double q, int64_t edge0, int64_t edge1,
        int64_t edge2,
        double inverseArea, const uint16_t textureLinearQ16[3],
        LightingHdrSample& hdrOutput, uint16_t* workingOutput,
        TileRenderStats* stats) {
        const double weights[3]{edge0 * inverseArea,
                                edge1 * inverseArea,
                                edge2 * inverseArea};
        return storeLightingSampleWithWeights(
            primitive, tileIndex, pixelIndex, q, weights, textureLinearQ16,
            hdrOutput, workingOutput, stats);
    }

    bool coarseLightingSampleIndex(size_t pixelIndex,
                                   size_t& outputIndex) const {
        if (pitch_ == 0 ||
            frameTileSize_ % kCoarseLightingGroupWidth != 0)
            return false;
        const uint32_t x = static_cast<uint32_t>(pixelIndex % pitch_);
        const uint32_t y = static_cast<uint32_t>(pixelIndex / pitch_);
        if (x >= width_ || y >= height_) return false;
        const size_t coarseWidth =
            width_ / kCoarseLightingGroupWidth +
            (width_ % kCoarseLightingGroupWidth != 0);
        outputIndex = static_cast<size_t>(y / kCoarseLightingGroupWidth) *
                          coarseWidth +
                      x / kCoarseLightingGroupWidth;
        return outputIndex < coarseLightingSamples_.size();
    }

    bool coarseLightingSurfaceNormal(
        const LightingPrimitiveAttributes& attributes,
        const VoodkaEnhancedLightingMaterialV1& material,
        double q, const double weights[3],
        CoarseLightingSurface& output) const {
        if (!(q > 0.0) || !std::isfinite(q)) return false;
        const double reciprocalQ = 1.0 / q;
        lightingMath::Vec3d position{};
        lightingMath::Vec3d normal{};
        double* positionComponents[3]{&position.x, &position.y, &position.z};
        double* normalComponents[3]{&normal.x, &normal.y, &normal.z};
        for (size_t axis = 0; axis < 3; ++axis) {
            double positionOverDepth = 0.0;
            double normalOverDepth = 0.0;
            for (size_t vertex = 0; vertex < 3; ++vertex) {
                positionOverDepth += weights[vertex] *
                    attributes.vertex[vertex].positionOverDepth[axis];
                normalOverDepth += weights[vertex] *
                    attributes.vertex[vertex].normalOverDepth[axis];
            }
            *positionComponents[axis] = positionOverDepth * reciprocalQ;
            *normalComponents[axis] = normalOverDepth * reciprocalQ;
        }
        if (!std::isfinite(position.x) || !std::isfinite(position.y) ||
            !std::isfinite(position.z) || !std::isfinite(normal.x) ||
            !std::isfinite(normal.y) || !std::isfinite(normal.z))
            return false;
        if (material.cull_mode == VK_ENHANCED_LIGHTING_CULL_NONE) {
            const double normalViewSide =
                normal.x *
                    (lightingResolve_.camera_position_world_m[0] -
                     position.x) +
                normal.y *
                    (lightingResolve_.camera_position_world_m[1] -
                     position.y) +
                normal.z *
                    (lightingResolve_.camera_position_world_m[2] -
                     position.z);
            if (!std::isfinite(normalViewSide)) return false;
            if (normalViewSide < 0.0) {
                normal.x = -normal.x;
                normal.y = -normal.y;
                normal.z = -normal.z;
            }
        }
        if (lightingMath::makeUnitDirection(normal, output.unitNormal) !=
            lightingMath::MathResult::Success)
            return false;
        output.position = position;
        output.normal = normal;
        return true;
    }

    bool tryEvaluateCoarseLighting(
        const PreparedPrimitive& primitive, uint32_t tileIndex,
        size_t pixelIndex, double q, const double weights[3],
        const uint16_t textureLinearQ16[3], LightingHdrSample& output,
        bool& reused, uint64_t& evaluations,
        lightingMath::PaletteLightingResponse* responseOutput = nullptr) {
        reused = false;
        evaluations = 0;
        if (!qualityLowerLightingRateActive_ ||
            activeAAMode_ != VK_ENHANCED_AA_NONE ||
            !lightingRateLightsEligible_ || shadowMapActive_ ||
            rayShadowLightActive_ || lightingGtaoSettings_.enabled != 0 ||
            lightingEnvironmentBound_ || lightingOcclusionMapsBound_ ||
            primitive.lightingAttributeIndex == kNoLightingInput ||
            primitive.lightingAttributeIndex >= lightingAttributes_.size())
            return false;

        const LightingPrimitiveAttributes& attributes =
            lightingAttributes_[primitive.lightingAttributeIndex];
        const uint32_t materialIndex = attributes.materialIndex;
        if (materialIndex >= lightingMaterials_.size() ||
            materialIndex >= lightingPreparedMaterials_.size() ||
            materialIndex >= lightingSurfaceMaps_.size() ||
            materialIndex >= lightingOcclusionMaps_.size())
            return false;
        const VoodkaEnhancedLightingMaterialV1& material =
            lightingMaterials_[materialIndex];
        const lightingMath::SurfaceMapBinding& surfaceMaps =
            lightingSurfaceMaps_[materialIndex];
        if (material.shading_model !=
                VK_ENHANCED_LIGHTING_MODEL_METALLIC_ROUGHNESS ||
            material.alpha_mode != VK_ENHANCED_LIGHTING_ALPHA_OPAQUE ||
            material.metallic_factor != 0.0f ||
            material.roughness_factor < kCoarseLightingMinimumRoughness ||
            surfaceMaps.normal_map.pixels || surfaceMaps.height_map.pixels ||
            lightingOcclusionMaps_[materialIndex].texture.pixels)
            return false;

        size_t cacheIndex = 0;
        CoarseLightingSurface coarseSurface{};
        if (!coarseLightingSampleIndex(pixelIndex, cacheIndex) ||
            !coarseLightingSurfaceNormal(attributes, material, q, weights,
                                         coarseSurface) ||
            !(q >= std::numeric_limits<float>::min()) ||
            q > std::numeric_limits<float>::max())
            return false;
        const float reciprocalDepth = static_cast<float>(q);
        if (!(reciprocalDepth > 0.0f) ||
            !std::isfinite(reciprocalDepth))
            return false;

        CoarseLightingSample& cache = coarseLightingSamples_[cacheIndex];
        if (cache.generation == lightingSampleGeneration_ &&
            cache.lightingAttributeIndex ==
                primitive.lightingAttributeIndex) {
            const double cachedDepth = cache.reciprocalDepth;
            const double relativeDepthDelta = std::abs(q - cachedDepth) /
                std::max(q, cachedDepth);
            const double normalAgreement =
                coarseSurface.unitNormal.value.x * cache.normal[0] +
                coarseSurface.unitNormal.value.y * cache.normal[1] +
                coarseSurface.unitNormal.value.z * cache.normal[2];
            if (relativeDepthDelta >
                    kCoarseLightingMaximumRelativeDepthDelta ||
                normalAgreement < kCoarseLightingMinimumNormalCosine)
                return false;
            for (size_t channel = 0; channel < 3; ++channel) {
                const double albedo = textureLinearQ16[channel] /
                    static_cast<double>(
                        std::numeric_limits<uint16_t>::max());
                const double radiance = cache.baseIndependentRadiance[channel] +
                    cache.diffuseResponse[channel] * albedo;
                if (!std::isfinite(radiance) || radiance < 0.0 ||
                    radiance > std::numeric_limits<float>::max())
                    return false;
                output.radiance[channel] = static_cast<float>(radiance);
                if (responseOutput) {
                    responseOutput->base_independent[channel] =
                        cache.baseIndependentRadiance[channel];
                    responseOutput->diffuse_per_palette_albedo[channel] =
                        cache.diffuseResponse[channel];
                }
            }
            output.generation = lightingSampleGeneration_;
            if (responseOutput)
                responseOutput->generation = lightingSampleGeneration_;
            reused = true;
            return true;
        }

        if (responseOutput) {
            /* The P3 history path already asks the BRDF to return its
             * palette-independent and diffuse-per-albedo terms. Use those
             * terms from the actual albedo evaluation instead of evaluating
             * the same surface twice with black and white textures. */
            lightingMath::PaletteLightingResponse paletteResponse{};
            ++evaluations;
            if (!evaluateLightingRadiance(
                    primitive, tileIndex, pixelIndex, q, weights,
                    textureLinearQ16, output, &paletteResponse,
                    &coarseSurface))
                return false;
            for (size_t channel = 0; channel < 3; ++channel) {
                const double baseIndependent =
                    paletteResponse.base_independent[channel];
                const double diffuseResponse =
                    paletteResponse.diffuse_per_palette_albedo[channel];
                if (!std::isfinite(baseIndependent) ||
                    !std::isfinite(diffuseResponse) ||
                    baseIndependent < 0.0 || diffuseResponse < 0.0)
                    return false;
                cache.baseIndependentRadiance[channel] =
                    static_cast<float>(baseIndependent);
                cache.diffuseResponse[channel] =
                    static_cast<float>(diffuseResponse);
                responseOutput->base_independent[channel] =
                    static_cast<float>(baseIndependent);
                responseOutput->diffuse_per_palette_albedo[channel] =
                    static_cast<float>(diffuseResponse);
            }
            responseOutput->generation = lightingSampleGeneration_;
        } else {
            constexpr uint16_t kBlackLinear = 0;
            constexpr uint16_t kWhiteLinear =
                std::numeric_limits<uint16_t>::max();
            constexpr uint16_t kBlackTexture[3]{
                kBlackLinear, kBlackLinear, kBlackLinear};
            constexpr uint16_t kWhiteTexture[3]{
                kWhiteLinear, kWhiteLinear, kWhiteLinear};
            LightingHdrSample blackResponse{};
            LightingHdrSample whiteResponse{};
            ++evaluations;
            if (!evaluateLightingRadiance(
                    primitive, tileIndex, pixelIndex, q, weights,
                    kBlackTexture, blackResponse, nullptr,
                    &coarseSurface))
                return false;
            ++evaluations;
            if (!evaluateLightingRadiance(
                    primitive, tileIndex, pixelIndex, q, weights,
                    kWhiteTexture, whiteResponse, nullptr,
                    &coarseSurface))
                return false;
            for (size_t channel = 0; channel < 3; ++channel) {
                const double diffuseResponse =
                    static_cast<double>(whiteResponse.radiance[channel]) -
                    blackResponse.radiance[channel];
                if (!std::isfinite(diffuseResponse) || diffuseResponse < 0.0)
                    return false;
                cache.baseIndependentRadiance[channel] =
                    blackResponse.radiance[channel];
                cache.diffuseResponse[channel] =
                    static_cast<float>(diffuseResponse);
                const double albedo = textureLinearQ16[channel] /
                    static_cast<double>(kWhiteLinear);
                const double radiance = blackResponse.radiance[channel] +
                    diffuseResponse * albedo;
                if (!std::isfinite(radiance) || radiance < 0.0 ||
                    radiance > std::numeric_limits<float>::max())
                    return false;
                output.radiance[channel] = static_cast<float>(radiance);
            }
        }
        cache.lightingAttributeIndex = primitive.lightingAttributeIndex;
        cache.generation = lightingSampleGeneration_;
        cache.reciprocalDepth = reciprocalDepth;
        cache.normal[0] = static_cast<float>(coarseSurface.unitNormal.value.x);
        cache.normal[1] = static_cast<float>(coarseSurface.unitNormal.value.y);
        cache.normal[2] = static_cast<float>(coarseSurface.unitNormal.value.z);
        output.generation = lightingSampleGeneration_;
        if (responseOutput)
            responseOutput->generation = lightingSampleGeneration_;
        return true;
    }

    void storeLightingSamplePairWithWeights(
        const PreparedPrimitive& primitive, uint32_t tileIndex,
        size_t firstPixel, const double q[2],
        const double weights[2][3],
        const uint16_t textureLinearQ16[2][3],
        uint16_t* workingOutput[2], TileRenderStats* stats,
        const CameraSourceLightingPairPlan& pairPlan) {
        LightingHdrSample* const output =
            lightingHdrSamples_.data() + firstPixel;
        if (!evaluateCameraSourceLightingPair(
                primitive, pairPlan, q, weights, textureLinearQ16, output)) {
            for (size_t lane = 0; lane < 2; ++lane) {
                const double* laneWeights = weights[lane];
                color_[firstPixel + lane] = storeLightingSampleWithWeights(
                    primitive, tileIndex, firstPixel + lane, q[lane],
                    laneWeights, textureLinearQ16[lane], output[lane],
                    workingOutput[lane], stats);
            }
            return;
        }
        color_[firstPixel] = 0;
        color_[firstPixel + 1u] = 0;
        if (stats) stats->lightingEvaluations += 2;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
        g_lightingPairBatchCount.fetch_add(1, std::memory_order_relaxed);
#endif
    }

    uint8_t storeLightingSampleWithWeights(
        const PreparedPrimitive& primitive, uint32_t tileIndex,
        size_t pixelIndex, double q, const double weights[3],
        const uint16_t textureLinearQ16[3],
        LightingHdrSample& hdrOutput, uint16_t* workingOutput,
        TileRenderStats* stats) {
        bool reusedCoarseSample = false;
        uint64_t coarseLightingEvaluations = 0;
        lightingMath::PaletteLightingResponse p3PaletteResponse{};
        lightingMath::PaletteLightingResponse* responseOutput =
            p3ScreenRollHistoryEnabled_ ? &p3PaletteResponse : nullptr;
        const bool usedCoarseSample = tryEvaluateCoarseLighting(
            primitive, tileIndex, pixelIndex, q, weights, textureLinearQ16,
            hdrOutput, reusedCoarseSample, coarseLightingEvaluations,
            responseOutput);
        if (stats) {
            stats->lightingEvaluations += coarseLightingEvaluations;
            stats->lightingRateReusedSamples +=
                reusedCoarseSample ? 1u : 0u;
        }
        if (!usedCoarseSample) {
            if (stats) ++stats->lightingEvaluations;
            if (!evaluateLightingRadiance(
                    primitive, tileIndex, pixelIndex, q, weights,
                    textureLinearQ16, hdrOutput, responseOutput)) {
                lightingFailure_.store(true, std::memory_order_relaxed);
                hdrOutput = {};
                p3PaletteResponse = {};
            }
        }
        if (responseOutput && p3PaletteResponse.generation != 0 &&
            pixelIndex < screenRollLightingHistory_.pixelCount()) {
            if (lightingMath::PaletteLightingResponse* destination =
                    screenRollLightingHistory_.current(pixelIndex))
                *destination = p3PaletteResponse;
        }
        // Lighting output is tone-mapped and palette-resolved once per logical
        // pixel after all raster/AA samples have accumulated. Keep the legacy
        // per-sample working color only for the existing diagnostic edge
        // counter; computing it in ordinary frames duplicates the resolve.
        const bool preserveAaDiagnosticColor =
            workingOutput && statsEnabled_ &&
            (activeAAMode_ == VK_ENHANCED_AA_COVERAGE4 ||
             activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE);
        if (preserveAaDiagnosticColor) {
            for (uint32_t channel = 0; channel < 3; ++channel) {
                const double mapped = toneMapLightingValue(
                    hdrOutput.radiance[channel]);
                workingOutput[channel] = static_cast<uint16_t>(std::lround(
                    mapped * 65535.0));
            }
        }
        return 0;
    }

    uint8_t orderedDitherPaletteIndex(uint32_t r, uint32_t g, uint32_t b,
                                     uint32_t x, uint32_t y) const {
        return paletteQuantizer_.orderedDitherPaletteIndex(r, g, b, x, y);
    }
    uint8_t workingComponentToSrgb(uint16_t component) const {
        return paletteQuantizer_.workingComponentToSrgb(component);
    }
    uint32_t paletteWorkingComponent(uint8_t index, uint32_t channel) const {
        return paletteQuantizer_.paletteWorkingComponent(index, channel);
    }

    template<uint32_t ColorSpace>
    uint32_t paletteWorkingComponentFor(uint8_t index, uint32_t channel) const {
        return paletteQuantizer_.paletteWorkingComponent<ColorSpace>(index, channel);
    }
    uint8_t flatShade(const VoodkaEnhancedTriangleInput& input) const {
        const auto& a = input.vertex[0];
        const auto& b = input.vertex[1];
        const auto& c = input.vertex[2];
        const double abx = static_cast<double>(b.camera_x) - a.camera_x;
        const double aby = static_cast<double>(b.camera_y) - a.camera_y;
        const double abz = static_cast<double>(b.camera_z) - a.camera_z;
        const double acx = static_cast<double>(c.camera_x) - a.camera_x;
        const double acy = static_cast<double>(c.camera_y) - a.camera_y;
        const double acz = static_cast<double>(c.camera_z) - a.camera_z;
        const double nx = aby * acz - abz * acy;
        const double ny = abz * acx - abx * acz;
        const double nz = abx * acy - aby * acx;
        const double length = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (length < 1.0) return 15;
        // Camera-space light points toward the viewer. abs(dot) keeps the
        // optional path two-sided like the legacy scan converter.
        const double diffuse = std::abs((-0.20 * nx + 0.30 * ny - 0.93 * nz) / length);
        return static_cast<uint8_t>(std::lround((0.25 + 0.75 * diffuse) * 15.0));
    }

    // Geometry preparation boundary: camera-space clipping/projection and
    // projected-scene conversion both end in bounded prepared primitives.
    bool preparePrimitives() {
        prepared_.clear();
        lightingAttributes_.clear();
        triangleSetups_.clear();
        if (!ensurePreparedCapacity(commands_.size())) return false;
        for (uint32_t commandIndex = 0; commandIndex < commands_.size(); ++commandIndex) {
            const Command& command = commands_[commandIndex];
            if (command.kind == PrimitiveKind::Point) {
                if (!preparePoint(command, commandIndex)) return false;
                continue;
            }
            const size_t preparedBefore = prepared_.size();
            if (!prepareTriangle(command, commandIndex)) return false;
            const size_t preparedCount = prepared_.size() - preparedBefore;
            if (statsEnabled_) {
                frameGeometryProfile_.prepared_triangles += preparedCount;
                if (preparedCount == 0)
                    ++frameGeometryProfile_.rejected_triangles;
            }
        }
        return true;
    }

    bool prepareDepthSurface() {
        if (!options_.zbuffer) {
            depth_.clear();
            refinementDepth_.clear();
            return true;
        }
        const bool hasDepthTestedPrimitive = std::any_of(
            prepared_.begin(), prepared_.end(),
            [](const PreparedPrimitive& primitive) {
                return primitive.depthTest;
            });
        if (!hasDepthTestedPrimitive) return true;

        const size_t pixels = static_cast<size_t>(width_) * height_;
        FrameStoragePlan storage = currentFrameStoragePlan();
        storage.depth = std::max(storage.depth, pixels);
        if (activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE) {
            const size_t logicalPixels =
                static_cast<size_t>(frame_->width) * frame_->height;
            const size_t maxRefinementPixels = std::min(
                logicalPixels,
                static_cast<size_t>(aaConfig_.refinement_budget) /
                    kAdaptiveRefinementSamples);
            storage.refinementDepth = std::max(
                storage.refinementDepth,
                maxRefinementPixels * kAdaptiveRefinementSamples);
        }
        if (!frameStorageWithinBudget(storage)) return false;

        const auto storageStart = statsEnabled_
            ? RendererClock::now() : RendererClock::time_point{};
        try {
            depth_.resize(pixels);
            if (activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE) {
                const size_t logicalPixels =
                    static_cast<size_t>(frame_->width) * frame_->height;
                const size_t maxRefinementPixels = std::min(
                    logicalPixels,
                    static_cast<size_t>(aaConfig_.refinement_budget) /
                        kAdaptiveRefinementSamples);
                refinementDepth_.resize(
                    maxRefinementPixels * kAdaptiveRefinementSamples);
            }
        } catch (...) {
            return false;
        }
        if (!frameStorageWithinBudget(currentFrameStoragePlan())) return false;
        if (statsEnabled_)
            frameDepthStatsV2_.depth_storage_wall_ns = elapsedNanoseconds(
                storageStart, RendererClock::now());

        const auto clearStart = statsEnabled_
            ? RendererClock::now() : RendererClock::time_point{};
        std::fill(depth_.begin(), depth_.end(), 0.0f);
        if (statsEnabled_)
            frameDepthStatsV2_.depth_clear_wall_ns = elapsedNanoseconds(
                clearStart, RendererClock::now());
        return true;
    }

    bool ensurePreparedCapacity(size_t required) {
        if (required > kMaximumPreparedPrimitiveCapacity) return false;
        if (required <= prepared_.capacity()) return true;

        const size_t doubled = prepared_.capacity() >
                kMaximumPreparedPrimitiveCapacity / 2
            ? kMaximumPreparedPrimitiveCapacity
            : prepared_.capacity() * 2;
        const size_t nextCapacity = std::min(
            kMaximumPreparedPrimitiveCapacity,
            std::max({required, doubled, size_t{1024}}));
        FrameStoragePlan storage = currentFrameStoragePlan();
        storage.prepared = nextCapacity;
        if (!frameStorageWithinBudget(storage)) return false;
        try {
            prepared_.reserve(nextCapacity);
        } catch (...) {
            return false;
        }
        return prepared_.capacity() <= kMaximumPreparedPrimitiveCapacity &&
               required <= prepared_.capacity() &&
               frameStorageWithinBudget(currentFrameStoragePlan());
    }

    bool appendLightingCommandInput(const LightingCommandInput& input,
                                    uint32_t& index) {
        if (lightingInputs_.size() >= kMaximumCommandCapacity) return false;
        size_t targetInputCapacity = lightingInputs_.capacity();
        if (lightingInputs_.size() == lightingInputs_.capacity()) {
            const size_t required = lightingInputs_.size() + 1;
            const size_t doubled = lightingInputs_.capacity() >
                    kMaximumCommandCapacity / 2
                ? kMaximumCommandCapacity
                : lightingInputs_.capacity() * 2;
            targetInputCapacity = std::min(
                kMaximumCommandCapacity,
                std::max({required, doubled, size_t{256}}));
        }
        const bool cacheStaticShadow =
            shadowLightIndex_ != kNoLightingInput &&
            shadowLightIndex_ < lightingLights_.size() &&
            lightingLights_[shadowLightIndex_].mobility ==
                VK_ENHANCED_LIGHTING_MOBILITY_STATIC;
        const size_t targetKeyCapacity = cacheStaticShadow
            ? std::max(shadowCasterKeys_.capacity(), targetInputCapacity)
            : shadowCasterKeys_.capacity();
        const size_t targetRayTriangleCapacity = rayShadowLightActive_
            ? std::max(rayShadowTriangles_.capacity(), targetInputCapacity)
            : rayShadowTriangles_.capacity();
        const bool growInput =
            targetInputCapacity > lightingInputs_.capacity();
        const bool growKeys =
            targetKeyCapacity > shadowCasterKeys_.capacity();
        const bool growRayTriangles =
            targetRayTriangleCapacity > rayShadowTriangles_.capacity();
        if (growInput || growKeys || growRayTriangles) {
            FrameStoragePlan storage = currentFrameStoragePlan();
            storage.lightingInputs = std::max(
                storage.lightingInputs, targetInputCapacity);
            storage.shadowCasterKeys = std::max(
                storage.shadowCasterKeys, targetKeyCapacity);
            storage.rayShadowTriangles = std::max(
                storage.rayShadowTriangles, targetRayTriangleCapacity);
            if (!frameStorageWithinBudget(storage)) return false;
            try {
                if (growInput)
                    lightingInputs_.reserve(targetInputCapacity);
                if (growKeys)
                    shadowCasterKeys_.reserve(targetKeyCapacity);
                if (growRayTriangles)
                    rayShadowTriangles_.reserve(targetRayTriangleCapacity);
            } catch (...) {
                return false;
            }
            if (lightingInputs_.capacity() > kMaximumCommandCapacity ||
                !frameStorageWithinBudget(currentFrameStoragePlan()))
                return false;
        }
        index = static_cast<uint32_t>(lightingInputs_.size());
        try {
            lightingInputs_.push_back(input);
        } catch (...) {
            return false;
        }
        return true;
    }

    bool ensureLightingAttributeCapacity(size_t required) {
        if (required > kMaximumPreparedPrimitiveCapacity) return false;
        if (required <= lightingAttributes_.capacity()) return true;
        const size_t doubled = lightingAttributes_.capacity() >
                kMaximumPreparedPrimitiveCapacity / 2
            ? kMaximumPreparedPrimitiveCapacity
            : lightingAttributes_.capacity() * 2;
        const size_t nextCapacity = std::min(
            kMaximumPreparedPrimitiveCapacity,
            std::max({required, doubled, size_t{256}}));
        FrameStoragePlan storage = currentFrameStoragePlan();
        storage.lightingAttributes = nextCapacity;
        if (!frameStorageWithinBudget(storage)) return false;
        try {
            lightingAttributes_.reserve(nextCapacity);
        } catch (...) {
            return false;
        }
        return lightingAttributes_.capacity() <=
                   kMaximumPreparedPrimitiveCapacity &&
               required <= lightingAttributes_.capacity() &&
               frameStorageWithinBudget(currentFrameStoragePlan());
    }

    bool ensureTriangleSetupCapacity(size_t required) {
        if (required > kMaximumPreparedPrimitiveCapacity) return false;
        if (required <= triangleSetups_.capacity()) return true;

        const size_t doubled = triangleSetups_.capacity() >
                kMaximumPreparedPrimitiveCapacity / 2
            ? kMaximumPreparedPrimitiveCapacity
            : triangleSetups_.capacity() * 2;
        const size_t nextCapacity = std::min(
            kMaximumPreparedPrimitiveCapacity,
            std::max({required, doubled, size_t{1024}}));
        FrameStoragePlan storage = currentFrameStoragePlan();
        storage.triangleSetups = nextCapacity;
        if (!frameStorageWithinBudget(storage)) return false;
        try {
            triangleSetups_.reserve(nextCapacity);
        } catch (...) {
            return false;
        }
        return triangleSetups_.capacity() <= kMaximumPreparedPrimitiveCapacity &&
               required <= triangleSetups_.capacity() &&
               frameStorageWithinBudget(currentFrameStoragePlan());
    }

    bool appendPrepared(const PreparedPrimitive& primitive) {
        if (prepared_.size() >= kMaximumPreparedPrimitiveCapacity ||
            (prepared_.size() == prepared_.capacity() &&
             !ensurePreparedCapacity(prepared_.size() + 1)))
            return false;
        prepared_.push_back(primitive);
        if (statsEnabled_ && primitive.depthTest)
            ++frameDepthStats_.prepared_depth_test_primitives;
        return true;
    }

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    void captureLightingSampleForTesting(
        const PreparedPrimitive& primitive, size_t pixel,
        int64_t edge0, int64_t edge1, int64_t edge2,
        double inverseArea, double reciprocalDepth) {
        if (!testCaptureLightingSamples_ ||
            primitive.lightingAttributeIndex == kNoLightingInput ||
            primitive.lightingAttributeIndex >= lightingAttributes_.size() ||
            pixel >= testLightingSamples_.size() ||
            !(reciprocalDepth > 0.0) || !std::isfinite(reciprocalDepth))
            return;

        const double weight[3]{edge0 * inverseArea, edge1 * inverseArea,
                               edge2 * inverseArea};
        captureLightingSampleForTestingWithWeights(
            primitive, pixel, weight, reciprocalDepth);
    }

    void captureLightingSampleForTestingWithWeights(
        const PreparedPrimitive& primitive, size_t pixel,
        const double weight[3], double reciprocalDepth) {
        if (!testCaptureLightingSamples_ ||
            primitive.lightingAttributeIndex == kNoLightingInput ||
            primitive.lightingAttributeIndex >= lightingAttributes_.size() ||
            pixel >= testLightingSamples_.size() ||
            !(reciprocalDepth > 0.0) || !std::isfinite(reciprocalDepth))
            return;
        const LightingPrimitiveAttributes& attributes =
            lightingAttributes_[primitive.lightingAttributeIndex];
        VoodkaEnhancedLightingSampleTestV1 sample{};
        for (size_t axis = 0; axis < 3; ++axis) {
            double positionOverDepth = 0.0;
            double normalOverDepth = 0.0;
            for (size_t vertex = 0; vertex < 3; ++vertex) {
                positionOverDepth += weight[vertex] *
                    attributes.vertex[vertex].positionOverDepth[axis];
                normalOverDepth += weight[vertex] *
                    attributes.vertex[vertex].normalOverDepth[axis];
            }
            const double position = positionOverDepth / reciprocalDepth;
            const double normal = normalOverDepth / reciprocalDepth;
            if (!std::isfinite(position) || !std::isfinite(normal))
                return;
            sample.position_world_m[axis] = static_cast<float>(position);
            sample.normal_world[axis] = static_cast<float>(normal);
        }
        const double normalLength = std::sqrt(
            static_cast<double>(sample.normal_world[0]) *
                sample.normal_world[0] +
            static_cast<double>(sample.normal_world[1]) *
                sample.normal_world[1] +
            static_cast<double>(sample.normal_world[2]) *
                sample.normal_world[2]);
        const double viewDepth =
            attributes.cameraDepthScaleToMeters / reciprocalDepth;
        if (!(normalLength > 0.0) || !std::isfinite(normalLength) ||
            !(viewDepth > 0.0) || !std::isfinite(viewDepth))
            return;
        for (float& component : sample.normal_world)
            component = static_cast<float>(component / normalLength);
        sample.view_depth_m = static_cast<float>(viewDepth);
        sample.primitive_id = attributes.primitiveId;
        sample.valid = 1;
        testLightingSamples_[pixel] = sample;
    }
#endif

    bool appendPreparedWithLighting(
        PreparedPrimitive primitive,
        const LightingPrimitiveAttributes& attributes) {
        if (prepared_.size() >= kMaximumPreparedPrimitiveCapacity ||
            (prepared_.size() == prepared_.capacity() &&
             !ensurePreparedCapacity(prepared_.size() + 1)) ||
            !ensureLightingAttributeCapacity(lightingAttributes_.size() + 1))
            return false;
        primitive.lightingAttributeIndex =
            static_cast<uint32_t>(lightingAttributes_.size());
        lightingAttributes_.push_back(attributes);
        prepared_.push_back(primitive);
        if (statsEnabled_ && primitive.depthTest)
            ++frameDepthStats_.prepared_depth_test_primitives;
        return true;
    }

    void applyAnisotropicQualityBudget() {
        if (additionalProbePixelBudget_ ==
            std::numeric_limits<uint64_t>::max())
            return;

        std::array<uint64_t, 3> classArea{};
        const auto saturatingAdd = [](uint64_t a, uint64_t b) {
            const uint64_t maximum = std::numeric_limits<uint64_t>::max();
            return b > maximum - a ? maximum : a + b;
        };
        for (PreparedPrimitive& primitive : prepared_) {
            if (primitive.kind != PrimitiveKind::Triangle ||
                primitive.texture.filter != kTextureFilterAnisotropic)
                continue;
            primitive.texture.anisotropicTapCap = 1;
            const uint64_t width = static_cast<uint64_t>(
                primitive.maxX - primitive.minX + 1);
            const uint64_t height = static_cast<uint64_t>(
                primitive.maxY - primitive.minY + 1);
            const uint64_t maximum = std::numeric_limits<uint64_t>::max();
            const uint64_t boundsArea =
                width != 0 && height > maximum / width
                    ? maximum : width * height;
            const uint32_t hint = std::min<uint32_t>(
                primitive.materialHint,
                VK_ENHANCED_MATERIAL_HINT_LOOKUP_LIGHTMAP);
            classArea[hint] = saturatingAdd(classArea[hint], boundsArea);
        }

        uint64_t remaining = additionalProbePixelBudget_;
        for (uint32_t hint = VK_ENHANCED_MATERIAL_HINT_ORDINARY_COLOR;
             hint <= VK_ENHANCED_MATERIAL_HINT_LOOKUP_LIGHTMAP; ++hint) {
            const uint64_t area = classArea[hint];
            if (area == 0 || remaining < area) continue;
            for (PreparedPrimitive& primitive : prepared_)
                if (primitive.kind == PrimitiveKind::Triangle &&
                    primitive.texture.filter == kTextureFilterAnisotropic &&
                    primitive.materialHint == hint)
                    primitive.texture.anisotropicTapCap = 2;
            remaining -= area;

            const uint64_t fourTapUpgradeCost =
                area > std::numeric_limits<uint64_t>::max() / 2
                    ? std::numeric_limits<uint64_t>::max()
                    : area * 2;
            if (remaining < fourTapUpgradeCost) continue;
            for (PreparedPrimitive& primitive : prepared_)
                if (primitive.kind == PrimitiveKind::Triangle &&
                    primitive.texture.filter == kTextureFilterAnisotropic &&
                    primitive.materialHint == hint)
                    primitive.texture.anisotropicTapCap = 4;
            remaining -= fourTapUpgradeCost;
        }

        for (PreparedPrimitive& primitive : prepared_)
            if (primitive.kind == PrimitiveKind::Triangle &&
                primitive.texture.filter == kTextureFilterAnisotropic &&
                primitive.texture.anisotropicTapCap == 1)
                primitive.texture.filter = kTextureFilterTrilinear;
    }

    bool cameraDepthToViewDepth(double cameraZ, double& viewDepth) const {
        if (!std::isfinite(cameraZ)) return false;
        if (cameraDepthScale_ == 1.0)
            viewDepth = cameraZ + cameraDepthOffset_;
        else if (cameraDepthScale_ == -1.0)
            viewDepth = cameraDepthOffset_ - cameraZ;
        else
            viewDepth = cameraZ * cameraDepthScale_ + cameraDepthOffset_;
        return std::isfinite(viewDepth);
    }

    bool preparePoint(const Command& command, uint32_t commandIndex) {
        double depth = 0.0;
        if (!cameraDepthToViewDepth(command.pointCamera[2], depth))
            return false;
        if (depth < kNearDepth || depth > kFarDepth) return true;
        const double x = command.pointCamera[0];
        const double y = command.pointCamera[1];
        if (x + (kProjectionXCenter / kProjectionFocal) * depth < 0.0 ||
            ((kLogicalWidth - kProjectionXCenter) / kProjectionFocal) * depth - x < 0.0 ||
            y + (kProjectionYCenter / kProjectionFocal) * depth < 0.0 ||
            ((kLogicalHeight - kProjectionYCenter) / kProjectionFocal) * depth - y < 0.0)
            return true;
        const double sx = (kProjectionXCenter + kProjectionFocal * x / depth) * rasterScale_;
        const double sy = (kProjectionYCenter + kProjectionFocal * y / depth) * rasterScale_;
        const int px = static_cast<int>(std::floor(sx));
        const int py = static_cast<int>(std::floor(sy));
        if (px < 0 || px >= static_cast<int>(width_) ||
            py < 0 || py >= static_cast<int>(height_)) return true;
        PreparedPrimitive p{};
        p.kind = PrimitiveKind::Point;
        p.minX = p.maxX = px;
        p.minY = p.maxY = py;
        p.exactCommand = commandIndex;
        p.pointColor = static_cast<uint8_t>(command.pointColor);
        p.pointInvDepth = 1.0 / depth;
        return appendPrepared(p);
    }

    bool prepareTriangle(const Command& command, uint32_t commandIndex) {
        if (command.projected)
            return prepareProjectedTriangle(command, commandIndex);

        OptionalStageTimer clipProjectionTimer(
            statsEnabled_, frameGeometryProfile_.clip_projection_wall_ns);
        ClipVertex first[geometry::kClipVertexCapacity]{};
        ClipVertex second[geometry::kClipVertexCapacity]{};
        const LightingCommandInput* lightingCommand = nullptr;
        if (command.lightingInputIndex != kNoLightingInput) {
            if (command.lightingInputIndex >= lightingInputs_.size())
                return false;
            lightingCommand = &lightingInputs_[command.lightingInputIndex];
        }
        size_t count = 3;
        for (size_t i = 0; i < 3; ++i) {
            const auto& source = command.input.vertex[i];
            const uint32_t packed = source.uv_8_8;
            double viewDepth = 0.0;
            if (!cameraDepthToViewDepth(source.camera_z, viewDepth))
                return false;
            first[i] = {
                static_cast<double>(source.camera_x),
                static_cast<double>(source.camera_y),
                viewDepth,
                static_cast<double>(packed & 0xffffu) / 256.0,
                static_cast<double>(packed >> 16) / 256.0,
            };
            if (lightingCommand) {
                const VoodkaEnhancedLightingVertexV1& lightingVertex =
                    lightingCommand->triangle.vertex[i];
                for (size_t axis = 0; axis < 3; ++axis) {
                    first[i].positionWorld[axis] =
                        lightingVertex.position_world_m[axis];
                    first[i].normalWorld[axis] =
                        lightingVertex.normal_world[axis];
                    first[i].tangentWorld[axis] =
                        lightingVertex.tangent_world_handedness[axis];
                }
                first[i].tangentHandedness =
                    lightingVertex.tangent_world_handedness[3];
                first[i].mappingU = lightingVertex.uv0[0];
                first[i].mappingV = lightingVertex.uv0[1];
            }
        }
        ClipVertex* input = first;
        ClipVertex* output = second;
        bool wasClipped = false;
        if (command.hasClipOutcodes) {
            if (command.instanceOutcode != 0) {
                if (statsEnabled_) {
                    ++visibilityStats_.triangles_instance_rejected;
                    ++frameGeometryProfile_.clipped_triangles;
                }
                return true;
            }
            uint32_t commonOutcode = 0x3fu;
            uint32_t unionOutcode = 0;
            for (uint32_t outcode : command.clipOutcodes) {
                commonOutcode &= outcode;
                unionOutcode |= outcode;
            }
            if (commonOutcode != 0) {
                if (statsEnabled_) {
                    ++visibilityStats_.triangles_trivially_rejected;
                    ++frameGeometryProfile_.clipped_triangles;
                }
                return true;
            }
            if (unionOutcode == 0) {
                if (statsEnabled_)
                    ++visibilityStats_.triangles_inside_fast_path;
            } else {
                wasClipped = true;
                if (statsEnabled_) {
                    for (unsigned plane = 0; plane < 6; ++plane)
                        visibilityStats_.clip_planes_evaluated +=
                            (unionOutcode >> plane) & 1u;
                }
                for (unsigned plane = 0; plane < 6; ++plane) {
                    if ((unionOutcode & (1u << plane)) == 0) continue;
                    size_t outputCount = 0;
                    if (!clipPolygonAgainstPlane(input, count, output,
                                                 outputCount, plane,
                                                 cameraProjection_))
                        return false;
                    count = outputCount;
                    std::swap(input, output);
                    if (count < 3) break;
                }
            }
        } else {
            for (unsigned plane = 0; plane < 6; ++plane) {
                for (size_t i = 0; i < count; ++i)
                    wasClipped = wasClipped ||
                        clipPlaneDistance(input[i], plane,
                                          cameraProjection_) < 0.0;
                size_t outputCount = 0;
                if (!clipPolygonAgainstPlane(input, count, output,
                                             outputCount, plane,
                                             cameraProjection_))
                    return false;
                count = outputCount;
                std::swap(input, output);
                if (count < 3) break;
            }
        }
        if (statsEnabled_ && wasClipped)
            ++frameGeometryProfile_.clipped_triangles;
        if (count < 3) return true;

        ScreenVertex polygon[geometry::kClipVertexCapacity]{};
        LightingAttributeVertex lightingPolygon[
            geometry::kClipVertexCapacity]{};
        for (size_t i = 0; i < count; ++i) {
            if (!projectClipVertex(input[i], cameraProjection_, rasterScale_,
                                   polygon[i]))
                return false;
            if (lightingCommand) {
                for (size_t axis = 0; axis < 3; ++axis) {
                    lightingPolygon[i].positionOverDepth[axis] =
                        input[i].positionWorld[axis] * polygon[i].invDepth;
                    lightingPolygon[i].normalOverDepth[axis] =
                        input[i].normalWorld[axis] * polygon[i].invDepth;
                    lightingPolygon[i].tangentOverDepth[axis] =
                        input[i].tangentWorld[axis] * polygon[i].invDepth;
                }
                lightingPolygon[i].tangentHandednessOverDepth =
                    input[i].tangentHandedness * polygon[i].invDepth;
                lightingPolygon[i].mappingUOverDepth =
                    input[i].mappingU * polygon[i].invDepth;
                lightingPolygon[i].mappingVOverDepth =
                    input[i].mappingV * polygon[i].invDepth;
            }
        }
        clipProjectionTimer.stop();
        OptionalStageTimer setupTimer(
            statsEnabled_, frameGeometryProfile_.triangle_setup_wall_ns);
        const uint8_t shade = flatShade(command.input);
        const VoodkaEnhancedTextureViewV1& view = command.textureView;
        const VoodkaEnhancedSamplerStateV1& sampler = command.samplerState;
        const GeneratedMipChain* generatedMips =
            view.mip_level_count == 0
                ? getOrBuildGeneratedMipChain(view, sampler)
                : nullptr;
        for (size_t i = 1; i + 1 < count; ++i) {
            PreparedPrimitive p{};
            p.kind = PrimitiveKind::Triangle;
            p.vertex[0] = polygon[0];
            p.vertex[1] = polygon[i];
            p.vertex[2] = polygon[i + 1];
            uint32_t filter = sampler.filter == VK_ENHANCED_SAMPLER_FILTER_INHERIT
                ? options_.filter
                : (sampler.filter == VK_ENHANCED_SAMPLER_FILTER_NEAREST
                       ? VK_ENHANCED_FILTER_NEAREST
                       : sampler.filter == VK_ENHANCED_SAMPLER_FILTER_TRILINEAR
                           ? kTextureFilterTrilinear
                           : sampler.filter == VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC
                               ? kTextureFilterAnisotropic
                               : sampler.filter == VK_ENHANCED_SAMPLER_FILTER_EWA
                                   ? kTextureFilterEwa
                                   : VK_ENHANCED_FILTER_BILINEAR);
            if ((filter == kTextureFilterTrilinear ||
                 filter == kTextureFilterAnisotropic ||
                 filter == kTextureFilterEwa) &&
                (!generatedMips || generatedMips->levels.empty()) &&
                view.mip_level_count == 0)
                filter = VK_ENHANCED_FILTER_BILINEAR;
            p.texture.pixels = view.pixels;
            p.texture.width = view.width;
            p.texture.height = view.height;
            p.texture.rowStride = view.row_stride;
            p.texture.indexOffset = view.index_offset;
            p.texture.filter = static_cast<uint8_t>(filter);
            p.texture.wrapU = static_cast<uint8_t>(sampler.wrap_u);
            p.texture.wrapV = static_cast<uint8_t>(sampler.wrap_v);
            p.generatedMips = generatedMips;
            p.authoredMips = view.mip_levels;
            p.authoredMipCount = view.mip_level_count;
            if (view.transform_flags & VK_ENHANCED_TEXTURE_TRANSFORM_INDEX_OFFSET)
                p.texture.flags |= kTextureSamplingIndexOffset;
            if (view.width == 256 && view.height == 256 &&
                view.row_stride == 256 && sampler.wrap_u == VK_ENHANCED_WRAP_REPEAT &&
                sampler.wrap_v == VK_ENHANCED_WRAP_REPEAT &&
                !(view.transform_flags & VK_ENHANCED_TEXTURE_TRANSFORM_INDEX_OFFSET) &&
                p.texture.filter <= VK_ENHANCED_FILTER_BILINEAR)
                p.texture.flags |= kTextureSamplingFast256Repeat;
            p.exactCommand = commandIndex;
            p.materialHint = command.materialHint;
            p.shade = shade;
            LightingPrimitiveAttributes lightingAttributes{};
            int64_t orientationArea = 0;
            if (lightingCommand) {
                const size_t fanIndex[3]{0, i, i + 1};
                for (size_t vertex = 0; vertex < 3; ++vertex)
                    lightingAttributes.vertex[vertex] =
                        lightingPolygon[fanIndex[vertex]];
                lightingAttributes.cameraDepthScaleToMeters =
                    lightingCommand->cameraDepthScaleToMeters;
                lightingAttributes.materialIndex =
                    lightingCommand->triangle.material_index;
                lightingAttributes.instanceId =
                    lightingCommand->triangle.instance_id;
                lightingAttributes.primitiveId =
                    lightingCommand->triangle.primitive_id;
                lightingAttributes.geometryRevision =
                    lightingCommand->triangle.geometry_revision;
                orientationArea = edgeFunction(
                    p.vertex[0], p.vertex[1], p.vertex[2].x, p.vertex[2].y);
            }
            const TriangleBoundsResult bounds = setTriangleBounds(p);
            if (bounds == TriangleBoundsResult::AllocationFailure) return false;
            if (bounds == TriangleBoundsResult::ArithmeticFailure) return false;
            if (bounds == TriangleBoundsResult::Culled) continue;
            if (lightingCommand) {
                if (orientationArea < 0)
                    std::swap(lightingAttributes.vertex[1],
                              lightingAttributes.vertex[2]);
                if (!appendPreparedWithLighting(p, lightingAttributes))
                    return false;
            } else if (!appendPrepared(p)) {
                return false;
            }
        }
        return true;
    }

    bool prepareProjectedTriangle(const Command& command,
                                  uint32_t commandIndex) {
        if (command.cameraProjected)
            return prepareCameraProjectedTriangle(command, commandIndex);
        OptionalStageTimer setupTimer(
            statsEnabled_, frameGeometryProfile_.triangle_setup_wall_ns);
        if (!projectedSceneProfile_) return false;
        const uint32_t materialIndex = command.exactTriangle.material_index;
        if (materialIndex >= projectedSceneProfile_->material_count) return false;
        const VoodkaEnhancedProjectedMaterialProfileV1& profile =
            projectedSceneProfile_->materials[materialIndex];
        const bool hasSecondary = command.materialOperation ==
            VK_ENHANCED_PROJECTED_MATERIAL_INDEX_ADD;
        ScreenVertex polygon[3]{};
        for (size_t i = 0; i < 3; ++i) {
            const int64_t x = static_cast<int64_t>(
                command.exactTriangle.xy[i * 2]) * rasterScale_ * 256;
            const int64_t y = static_cast<int64_t>(
                command.exactTriangle.xy[i * 2 + 1]) * rasterScale_ * 256;
            if (x < std::numeric_limits<int32_t>::min() ||
                x > std::numeric_limits<int32_t>::max() ||
                y < std::numeric_limits<int32_t>::min() ||
                y > std::numeric_limits<int32_t>::max())
                return false;
            const uint32_t packed0 = projectedUvAttribute(
                    profile.uv0_source) == VK_ENHANCED_PROJECTED_UV_ATTR1
                ? command.exactTriangle.attr1[i]
                : command.exactTriangle.attr0[i];
            const uint32_t packed1 = projectedUvAttribute(
                    profile.uv1_source) == VK_ENHANCED_PROJECTED_UV_ATTR1
                ? command.exactTriangle.attr1[i]
                : command.exactTriangle.attr0[i];
            polygon[i].x = static_cast<int32_t>(x);
            polygon[i].y = static_cast<int32_t>(y);
            // Scene code has already projected geometry. A constant reciprocal
            // depth preserves its affine legacy UV mapping and painter order.
            polygon[i].invDepth = 1.0;
            double u0 = static_cast<double>(packed0 & 0xffffu) / 256.0;
            double v0 = static_cast<double>(packed0 >> 16) / 256.0;
            if (projectedUvTransposed(profile.uv0_source))
                std::swap(u0, v0);
            polygon[i].uOverDepth = u0;
            polygon[i].vOverDepth = v0;
            if (hasSecondary) {
                double u1 = static_cast<double>(packed1 & 0xffffu) / 256.0;
                double v1 = static_cast<double>(packed1 >> 16) / 256.0;
                if (projectedUvTransposed(profile.uv1_source))
                    std::swap(u1, v1);
                polygon[i].u1OverDepth = u1;
                polygon[i].v1OverDepth = v1;
            }
        }

        return prepareProjectedPolygon(command, commandIndex, polygon, 3,
                                       hasSecondary, false);
    }

    bool prepareCameraProjectedTriangle(const Command& command,
                                        uint32_t commandIndex) {
        if (!cameraProjectionActive_ || !projectedSceneProfile_)
            return false;
        const LightingCommandInput* lightingCommand = nullptr;
        if (command.lightingInputIndex != kNoLightingInput) {
            if (command.lightingInputIndex >= lightingInputs_.size())
                return false;
            lightingCommand = &lightingInputs_[command.lightingInputIndex];
        }
        const uint32_t materialIndex = command.exactTriangle.material_index;
        if (materialIndex >= projectedSceneProfile_->material_count)
            return false;
        const VoodkaEnhancedProjectedMaterialProfileV1& profile =
            projectedSceneProfile_->materials[materialIndex];
        const bool hasSecondary = command.materialOperation ==
            VK_ENHANCED_PROJECTED_MATERIAL_INDEX_ADD;

        OptionalStageTimer clipProjectionTimer(
            statsEnabled_, frameGeometryProfile_.clip_projection_wall_ns);
        ClipVertex first[geometry::kClipVertexCapacity]{};
        ClipVertex second[geometry::kClipVertexCapacity]{};
        uint32_t unionOutcode = 0;
        uint32_t commonOutcode = 0x3fu;
        for (size_t i = 0; i < 3; ++i) {
            double cameraX = 0.0;
            double cameraY = 0.0;
            double cameraZ = 0.0;
            double u0 = 0.0;
            double v0 = 0.0;
            double u1 = 0.0;
            double v1 = 0.0;
            if (command.cameraDoubleInput) {
                const VoodkaEnhancedCameraVertexInputV2& source =
                    command.cameraInputV2.vertex[i];
                cameraX = source.camera_x;
                cameraY = source.camera_y;
                cameraZ = source.camera_z;
                const double sourceU[2]{source.uv0_u, source.uv1_u};
                const double sourceV[2]{source.uv0_v, source.uv1_v};
                const uint32_t source0 =
                    projectedUvAttribute(profile.uv0_source);
                const uint32_t source1 =
                    projectedUvAttribute(profile.uv1_source);
                u0 = sourceU[source0];
                v0 = sourceV[source0];
                u1 = sourceU[source1];
                v1 = sourceV[source1];
            } else {
                const VoodkaEnhancedCameraVertexInputV1& source =
                    command.cameraInput.vertex[i];
                cameraX = static_cast<double>(source.camera_x);
                cameraY = static_cast<double>(source.camera_y);
                cameraZ = static_cast<double>(source.camera_z);
                const double sourceU[2]{
                    static_cast<double>(source.uv0_8_8 & 0xffffu) / 256.0,
                    static_cast<double>(source.uv1_8_8 & 0xffffu) / 256.0};
                const double sourceV[2]{
                    static_cast<double>(source.uv0_8_8 >> 16) / 256.0,
                    static_cast<double>(source.uv1_8_8 >> 16) / 256.0};
                const uint32_t source0 =
                    projectedUvAttribute(profile.uv0_source);
                const uint32_t source1 =
                    projectedUvAttribute(profile.uv1_source);
                u0 = sourceU[source0];
                v0 = sourceV[source0];
                u1 = sourceU[source1];
                v1 = sourceV[source1];
            }
            if (projectedUvTransposed(profile.uv0_source))
                std::swap(u0, v0);
            if (projectedUvTransposed(profile.uv1_source))
                std::swap(u1, v1);
            if (!std::isfinite(cameraX) || !std::isfinite(cameraY) ||
                !std::isfinite(cameraZ) || !std::isfinite(u0) ||
                !std::isfinite(v0) || !std::isfinite(u1) ||
                !std::isfinite(v1))
                return false;
            double viewDepth = 0.0;
            if (!cameraDepthToViewDepth(cameraZ, viewDepth)) return false;
            first[i] = {cameraX, cameraY, viewDepth, u0, v0, u1, v1};
            if (lightingCommand) {
                const VoodkaEnhancedLightingVertexV1& lightingVertex =
                    lightingCommand->triangle.vertex[i];
                for (size_t axis = 0; axis < 3; ++axis) {
                    first[i].positionWorld[axis] =
                        lightingVertex.position_world_m[axis];
                    first[i].normalWorld[axis] =
                        lightingVertex.normal_world[axis];
                    first[i].tangentWorld[axis] =
                        lightingVertex.tangent_world_handedness[axis];
                }
                first[i].tangentHandedness =
                    lightingVertex.tangent_world_handedness[3];
                first[i].mappingU = lightingVertex.uv0[0];
                first[i].mappingV = lightingVertex.uv0[1];
            }
            const uint32_t outcode = clipOutcode(first[i], cameraProjection_);
            unionOutcode |= outcode;
            commonOutcode &= outcode;
        }
        if (commonOutcode != 0) {
            if (statsEnabled_)
                ++frameGeometryProfile_.clipped_triangles;
            return true;
        }

        ClipVertex* input = first;
        ClipVertex* output = second;
        size_t count = 3;
        bool wasClipped = unionOutcode != 0;
        if (unionOutcode != 0) {
            for (unsigned plane = 0; plane < geometry::kClipPlaneCount;
                 ++plane) {
                if ((unionOutcode & (1u << plane)) == 0) continue;
                size_t outputCount = 0;
                if (!clipPolygonAgainstPlane(
                        input, count, output, outputCount, plane,
                        cameraProjection_))
                    return false;
                std::swap(input, output);
                count = outputCount;
                if (outputCount < 3) {
                    if (statsEnabled_ && wasClipped)
                        ++frameGeometryProfile_.clipped_triangles;
                    return true;
                }
            }
        }
        if (statsEnabled_ && wasClipped)
            ++frameGeometryProfile_.clipped_triangles;
        if (count < 3 || count > geometry::kMaximumClipOutputVertices)
            return count < 3;

        ScreenVertex polygon[geometry::kClipVertexCapacity]{};
        LightingAttributeVertex lightingPolygon[
            geometry::kClipVertexCapacity]{};
        for (size_t i = 0; i < count; ++i) {
            if (!projectClipVertex(input[i], cameraProjection_, rasterScale_,
                                   polygon[i]))
                return false;
            if (lightingCommand) {
                for (size_t axis = 0; axis < 3; ++axis) {
                    lightingPolygon[i].positionOverDepth[axis] =
                        input[i].positionWorld[axis] * polygon[i].invDepth;
                    lightingPolygon[i].normalOverDepth[axis] =
                        input[i].normalWorld[axis] * polygon[i].invDepth;
                    lightingPolygon[i].tangentOverDepth[axis] =
                        input[i].tangentWorld[axis] * polygon[i].invDepth;
                }
                lightingPolygon[i].tangentHandednessOverDepth =
                    input[i].tangentHandedness * polygon[i].invDepth;
                lightingPolygon[i].mappingUOverDepth =
                    input[i].mappingU * polygon[i].invDepth;
                lightingPolygon[i].mappingVOverDepth =
                    input[i].mappingV * polygon[i].invDepth;
            }
        }
        clipProjectionTimer.stop();
        OptionalStageTimer setupTimer(
            statsEnabled_, frameGeometryProfile_.triangle_setup_wall_ns);
        return prepareProjectedPolygon(
            command, commandIndex, polygon, count, hasSecondary, true,
            lightingCommand ? lightingPolygon : nullptr, lightingCommand);
    }

    bool prepareProjectedPolygon(const Command& command,
                                 uint32_t commandIndex,
                                 const ScreenVertex* polygon, size_t count,
                                 bool hasSecondary, bool depthTest,
                                 const LightingAttributeVertex* lightingPolygon =
                                     nullptr,
                                 const LightingCommandInput* lightingCommand =
                                     nullptr) {
        if (!polygon || count < 3 ||
            count > geometry::kMaximumClipOutputVertices ||
            ((lightingPolygon == nullptr) != (lightingCommand == nullptr)))
            return false;

        PreparedPrimitive primitive{};
        primitive.kind = PrimitiveKind::Triangle;

        const auto fillTextureState = [this](
            const VoodkaEnhancedTextureViewV1& view,
            const VoodkaEnhancedSamplerStateV1& sampler,
            TextureSamplingState& texture) {
            texture.pixels = view.pixels;
            texture.width = view.width;
            texture.height = view.height;
            texture.rowStride = view.row_stride;
            texture.indexOffset = view.index_offset;
            texture.wrapU = static_cast<uint8_t>(sampler.wrap_u);
            texture.wrapV = static_cast<uint8_t>(sampler.wrap_v);
            texture.filter = static_cast<uint8_t>(
                sampler.filter == VK_ENHANCED_SAMPLER_FILTER_INHERIT
                    ? options_.filter
                    : sampler.filter == VK_ENHANCED_SAMPLER_FILTER_NEAREST
                        ? VK_ENHANCED_FILTER_NEAREST
                        : VK_ENHANCED_FILTER_BILINEAR);
            if (view.transform_flags &
                VK_ENHANCED_TEXTURE_TRANSFORM_INDEX_OFFSET)
                texture.flags |= kTextureSamplingIndexOffset;
        };
        fillTextureState(command.textureView, command.samplerState,
                         primitive.texture);
        if (hasSecondary)
            fillTextureState(command.secondaryTextureView,
                             command.secondarySamplerState,
                             primitive.secondaryTexture);
        for (size_t i = 1; i + 1 < count; ++i) {
            primitive.vertex[0] = polygon[0];
            primitive.vertex[1] = polygon[i];
            primitive.vertex[2] = polygon[i + 1];
            primitive.exactCommand = commandIndex;
            primitive.materialHint = command.materialHint;
            primitive.shade = 15;
            primitive.materialOperation = command.materialOperation;
            primitive.depthTest = depthTest;
            LightingPrimitiveAttributes lightingAttributes{};
            int64_t orientationArea = 0;
            if (lightingCommand) {
                const size_t fanIndex[3]{0, i, i + 1};
                for (size_t vertex = 0; vertex < 3; ++vertex)
                    lightingAttributes.vertex[vertex] =
                        lightingPolygon[fanIndex[vertex]];
                lightingAttributes.cameraDepthScaleToMeters =
                    lightingCommand->cameraDepthScaleToMeters;
                lightingAttributes.materialIndex =
                    lightingCommand->triangle.material_index;
                lightingAttributes.instanceId =
                    lightingCommand->triangle.instance_id;
                lightingAttributes.primitiveId =
                    lightingCommand->triangle.primitive_id;
                lightingAttributes.geometryRevision =
                    lightingCommand->triangle.geometry_revision;
                orientationArea = edgeFunction(
                    primitive.vertex[0], primitive.vertex[1],
                    primitive.vertex[2].x, primitive.vertex[2].y);
            }
            const TriangleBoundsResult bounds = setTriangleBounds(primitive);
            if (bounds == TriangleBoundsResult::AllocationFailure ||
                bounds == TriangleBoundsResult::ArithmeticFailure)
                return false;
            if (bounds == TriangleBoundsResult::Culled) continue;
            if (lightingCommand) {
                if (orientationArea < 0)
                    std::swap(lightingAttributes.vertex[1],
                              lightingAttributes.vertex[2]);
                if (!appendPreparedWithLighting(primitive,
                                                lightingAttributes))
                    return false;
            } else if (!appendPrepared(primitive)) {
                return false;
            }
        }
        return true;
    }

    TriangleBoundsResult setTriangleBounds(PreparedPrimitive& p) {
        if (!areTriangleCoordinatesSafeForEdgeMath(p.vertex))
            return TriangleBoundsResult::ArithmeticFailure;
        int64_t area = edgeFunction(p.vertex[0], p.vertex[1],
                                    p.vertex[2].x, p.vertex[2].y);
        if (area == 0 || area == std::numeric_limits<int64_t>::min())
            return TriangleBoundsResult::Culled;
        if (area < 0) {
            std::swap(p.vertex[1], p.vertex[2]);
            area = -area;
        }
        const int32_t minSubX = std::min({p.vertex[0].x, p.vertex[1].x, p.vertex[2].x});
        const int32_t maxSubX = std::max({p.vertex[0].x, p.vertex[1].x, p.vertex[2].x});
        const int32_t minSubY = std::min({p.vertex[0].y, p.vertex[1].y, p.vertex[2].y});
        const int32_t maxSubY = std::max({p.vertex[0].y, p.vertex[1].y, p.vertex[2].y});
        p.minX = std::max(0, static_cast<int>(std::ceil(minSubX / 256.0 - 0.5)));
        p.maxX = std::min(static_cast<int>(width_) - 1,
                          static_cast<int>(std::floor(maxSubX / 256.0 - 0.5)));
        p.minY = std::max(0, static_cast<int>(std::ceil(minSubY / 256.0 - 0.5)));
        p.maxY = std::min(static_cast<int>(height_) - 1,
                          static_cast<int>(std::floor(maxSubY / 256.0 - 0.5)));
        if (p.minX > p.maxX || p.minY > p.maxY)
            return TriangleBoundsResult::Culled;
        if (rasterScale_ > 1) {
            if (!ensureTriangleSetupCapacity(triangleSetups_.size() + 1))
                return TriangleBoundsResult::AllocationFailure;
            const bool coverageGrid =
                activeAAMode_ == VK_ENHANCED_AA_COVERAGE4 ||
                activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE;
            TriangleRasterSetup setup;
            initializeTriangleRasterSetup(
                setup, p.vertex, area, coverageGrid,
                p.texture.width, p.texture.height);
            p.triangleSetupIndex =
                static_cast<uint32_t>(triangleSetups_.size());
            triangleSetups_.push_back(setup);
        }
        return TriangleBoundsResult::Ready;
    }

    bool getTriangleRasterSetup(const PreparedPrimitive& p,
                                TriangleRasterSetup& localSetup,
                                const TriangleRasterSetup*& setup) const {
        if (p.triangleSetupIndex != std::numeric_limits<uint32_t>::max()) {
            if (p.triangleSetupIndex >= triangleSetups_.size()) return false;
            setup = &triangleSetups_[p.triangleSetupIndex];
            return true;
        }

        const int64_t area = edgeFunction(p.vertex[0], p.vertex[1],
                                          p.vertex[2].x, p.vertex[2].y);
        if (area <= 0) return false;
        const bool coverageGrid =
            activeAAMode_ == VK_ENHANCED_AA_COVERAGE4 ||
            activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE;
        initializeTriangleRasterSetup(
            localSetup, p.vertex, area, coverageGrid,
            p.texture.width, p.texture.height);
        setup = &localSetup;
        return true;
    }

    static bool sampleCoveredByTriangle(
        const TriangleRasterSetup& setup, int64_t edge0,
        int64_t edge1, int64_t edge2) {
        return (edge0 > 0 || (edge0 == 0 && (setup.topLeftMask & 1u))) &&
               (edge1 > 0 || (edge1 == 0 && (setup.topLeftMask & 2u))) &&
               (edge2 > 0 || (edge2 == 0 && (setup.topLeftMask & 4u)));
    }

    bool shouldParallelizeTiles(uint32_t tileCount) const {
        return tileCount >= kMinimumTilesForParallelRaster &&
               prepared_.size() >= kMinimumPreparedPrimitivesForParallelRaster &&
               executor_.workerCount() > 1;
    }

    bool coarseTileRejectionEnabled() const {
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
        if (coarseTileRejectionOverrideSet_)
            return coarseTileRejectionForBenchmark_;
#endif
        // Camera-space P2/P5 frames carry the explicit world-scene contract
        // established at beginSceneFrameV1. The exact projected adapters
        // remain on the unclassified path until their own workload qualifies.
        return sceneFrameContractActive_;
    }

    bool tileWorkProfileEnabled() const {
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
        return tileWorkProfileForBenchmark_;
#else
        return false;
#endif
    }

    bool classifyAndMaybeRejectTileRect(
        const ScreenVertex vertices[3], const TriangleRasterSetup& setup,
        int64_t minSampleX, int64_t minSampleY,
        int64_t maxSampleX, int64_t maxSampleY,
        uint64_t candidateSamples, TileRenderStats* stats) const {
        const bool rejectEnabled = coarseTileRejectionEnabled();
        const bool profileEnabled = stats && tileWorkProfileEnabled();
        if (!profileEnabled && !rejectEnabled) return false;
        const auto classification = geometry::classifyTriangleSampleRect(
            vertices, setup, minSampleX, minSampleY, maxSampleX, maxSampleY);
        if (profileEnabled) {
            switch (classification) {
            case geometry::TriangleSampleRectClass::Outside:
                ++stats->edgeOutsideReferences;
                break;
            case geometry::TriangleSampleRectClass::Intersecting:
                ++stats->edgeIntersectingReferences;
                break;
            case geometry::TriangleSampleRectClass::Inside:
                ++stats->edgeInsideReferences;
                break;
            case geometry::TriangleSampleRectClass::Invalid:
                break;
            }
        }
        if (classification != geometry::TriangleSampleRectClass::Outside ||
            !rejectEnabled)
            return false;
        if (profileEnabled) {
            ++stats->coarseRejectedReferences;
            stats->coarseRejectedCoverageSamples += candidateSamples;
        }
        return true;
    }

    uint32_t tileSizeForCurrentBuild() const {
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
        if (benchmarkTileSize_ != 0) return benchmarkTileSize_;
#endif
        // Repeated profiling favored 32x32 jobs for the expensive 4x
        // parallel path. Keep 16x16 when a frame does not meet the same
        // workload threshold used by rasterizeTiles.
        const uint32_t tile32Count = ((width_ + 31u) / 32u) *
                                     ((height_ + 31u) / 32u);
        return rasterScale_ == VK_ENHANCED_MAX_SCALE &&
                       shouldParallelizeTiles(tile32Count)
            ? 32u : kTileSize;
    }

    // Stable tile-binning boundary. The helper owns count/prefix/scatter math;
    // this orchestrator retains budget preflight and caller-owned storage.
    bool buildTileBins() {
        const uint32_t tileSize = frameTileSize_;
        tilesX_ = (width_ + tileSize - 1) / tileSize;
        tilesY_ = (height_ + tileSize - 1) / tileSize;
        const uint32_t tileCount = tilesX_ * tilesY_;
        if (tileCount > kMaximumTileCount) return false;
        // A fixed-size count table lets the renderer know the exact reference
        // footprint before it reserves any tile-bin vector.
        std::array<uint32_t, kMaximumTileCount> preflightTileCounts;
        std::fill_n(preflightTileCounts.begin(), tileCount, 0u);
        uint64_t referenceCount = 0;
        const auto boundsAt = [this](size_t index) {
            const PreparedPrimitive& primitive = prepared_[index];
            return tiles::PrimitiveBounds{
                primitive.minX, primitive.minY,
                primitive.maxX, primitive.maxY};
        };
        if (!tiles::countReferences(
                prepared_.size(), boundsAt, width_, height_, tileSize,
                tilesX_, tilesY_, kMaximumTileReferences,
                preflightTileCounts.data(), preflightTileCounts.size(),
                referenceCount))
            return false;

        const size_t offsetCount = static_cast<size_t>(tileCount) + 1;
        FrameStoragePlan storage = currentFrameStoragePlan();
        storage.tileCounts = std::max(storage.tileCounts,
                                      static_cast<size_t>(tileCount));
        storage.tileOffsets = std::max(storage.tileOffsets, offsetCount);
        storage.tileCursor = std::max(storage.tileCursor, offsetCount);
        storage.refs = std::max(storage.refs,
                                static_cast<size_t>(referenceCount));
        if (statsEnabled_)
            storage.tileStats = std::max(storage.tileStats,
                                         static_cast<size_t>(tileCount));
        if (!frameStorageWithinBudget(storage)) return false;

        try {
            tileCounts_.reserve(tileCount);
            tileOffsets_.reserve(offsetCount);
            tileCursor_.reserve(offsetCount);
            refs_.reserve(static_cast<size_t>(referenceCount));
            if (statsEnabled_) tileStats_.reserve(tileCount);
            if (!frameStorageWithinBudget(currentFrameStoragePlan()))
                return false;
            tileCounts_.resize(tileCount);
            tileOffsets_.resize(offsetCount);
            tileCursor_.resize(offsetCount);
            refs_.resize(static_cast<size_t>(referenceCount));
            if (statsEnabled_) {
                tileStats_.resize(tileCount);
                std::fill(tileStats_.begin(), tileStats_.end(),
                          TileRenderStats{});
            }
        } catch (...) {
            return false;
        }

        rayTileCount_ = tileCount;
        std::fill_n(rayTileStats_.begin(), rayTileCount_, RayTileStats{});

        std::copy_n(preflightTileCounts.begin(), tileCount,
                    tileCounts_.begin());
        if (!tiles::buildOffsets(tileCounts_.data(), tileCount,
                                 tileOffsets_.data(), tileOffsets_.size(),
                                 referenceCount))
            return false;
        std::copy(tileOffsets_.begin(), tileOffsets_.end(),
                  tileCursor_.begin());
        if (!tiles::scatterReferences(
                prepared_.size(), boundsAt, width_, height_, tileSize,
                tilesX_, tilesY_, tileOffsets_.data(), tileOffsets_.size(),
                tileCursor_.data(), tileCursor_.size(), refs_.data(),
                refs_.size()))
            return false;
        if (statsEnabled_)
            frameGeometryProfile_.tile_references = referenceCount;
        if (statsEnabled_ && tileWorkProfileEnabled()) {
            frameTileWorkProfile_.tile_size = tileSize;
            frameTileWorkProfile_.tiles_x = tilesX_;
            frameTileWorkProfile_.tiles_y = tilesY_;
            frameTileWorkProfile_.tile_count = tileCount;
            frameTileWorkProfile_.tile_references = referenceCount;
            for (uint32_t tile = 0; tile < tileCount; ++tile) {
                const uint32_t referenceBegin = tileOffsets_[tile];
                const uint32_t referenceEnd = tileOffsets_[tile + 1];
                const uint32_t tileReferences = referenceEnd - referenceBegin;
                if (tileReferences == 0) {
                    ++frameTileWorkProfile_.empty_tile_count;
                    continue;
                }
                ++frameTileWorkProfile_.occupied_tile_count;
                frameTileWorkProfile_.maximum_references_per_tile =
                    std::max<uint64_t>(
                        frameTileWorkProfile_.maximum_references_per_tile,
                        tileReferences);
                uint32_t triangleReferences = 0;
                for (uint32_t ref = referenceBegin; ref < referenceEnd; ++ref) {
                    const uint32_t preparedIndex = refs_[ref];
                    if (preparedIndex < prepared_.size() &&
                        prepared_[preparedIndex].kind ==
                            PrimitiveKind::Triangle)
                        ++triangleReferences;
                }
                frameTileWorkProfile_.triangle_references +=
                    triangleReferences;
                frameTileWorkProfile_.maximum_triangles_per_tile =
                    std::max<uint64_t>(
                        frameTileWorkProfile_.maximum_triangles_per_tile,
                        triangleReferences);
            }
        }
        return true;
    }

    void sortLightingTileReferencesForStableDepthTies() {
        if (!lightingFrameActive_ ||
            !visibilityBufferRasterConfigurationSupported() ||
            visibilityBufferActive_)
            return;
        for (const PreparedPrimitive& primitive : prepared_) {
            if (primitive.kind != PrimitiveKind::Triangle ||
                !primitive.depthTest ||
                primitive.lightingAttributeIndex == kNoLightingInput ||
                primitive.lightingAttributeIndex >=
                    lightingAttributes_.size() ||
                primitive.materialOperation !=
                    VK_ENHANCED_PROJECTED_MATERIAL_INDEXED)
                return;
        }
        const auto stablePrimitiveId = [this](uint32_t preparedIndex) {
            return lightingAttributes_[
                prepared_[preparedIndex].lightingAttributeIndex].primitiveId;
        };
        for (uint32_t tile = 0; tile < tilesX_ * tilesY_; ++tile) {
            const auto begin = refs_.begin() + tileOffsets_[tile];
            const auto end = refs_.begin() + tileOffsets_[tile + 1u];
            std::sort(begin, end, [&](uint32_t left, uint32_t right) {
                const uint64_t leftId = stablePrimitiveId(left);
                const uint64_t rightId = stablePrimitiveId(right);
                return leftId < rightId ||
                    (leftId == rightId && left < right);
            });
        }
    }

    bool buildLightingTileLists() {
        lightingTileListsBruteForce_ = true;
        lightingTileListStats_ = {};
        if (!lightingFrameActive_) return true;
        const uint32_t tileCount = tilesX_ * tilesY_;
        if (tileCount > kMaximumTileCount ||
            lightingLights_.empty() ||
            lightingLights_.size() > VK_ENHANCED_LIGHTING_MAX_FRAME_LIGHTS)
            return false;

        lightingTileListStats_.tileSize = frameTileSize_;
        lightingTileListStats_.tilesX = tilesX_;
        lightingTileListStats_.tilesY = tilesY_;
#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
        if (benchmarkForceLightingBruteForce_) {
            lightingTileListStats_.mode = kLightingTileListModeBruteForce;
            return true;
        }
#endif
        const size_t tileBoundsCapacity = tileCount;
        FrameStoragePlan tileBoundsPlan = currentFrameStoragePlan();
        tileBoundsPlan.lightingTileWorldBounds = std::max(
            tileBoundsPlan.lightingTileWorldBounds, tileBoundsCapacity);
        if (!frameStorageWithinBudget(tileBoundsPlan)) {
            lightingTileListStats_.mode = kLightingTileListModeBruteForce;
            return true;
        }
        try {
            lightingTileWorldBounds_.reserve(tileBoundsCapacity);
            lightingTileWorldBounds_.resize(tileBoundsCapacity);
        } catch (...) {
            std::vector<lightTiles::TileReceiverBounds>().swap(
                lightingTileWorldBounds_);
            lightingTileListStats_.mode = kLightingTileListModeBruteForce;
            return true;
        }
        if (!frameStorageWithinBudget(currentFrameStoragePlan())) {
            std::vector<lightTiles::TileReceiverBounds>().swap(
                lightingTileWorldBounds_);
            lightingTileListStats_.mode = kLightingTileListModeBruteForce;
            return true;
        }

        struct ScreenPoint {
            double x = 0.0;
            double y = 0.0;
            double reciprocalDepth = 0.0;
            double positionOverDepth[3]{};
        };
        const auto boundsAtTile = [this](uint32_t primitiveIndex,
                                         uint32_t tileIndex,
                                         lightTiles::WorldAabb& bounds) {
            if (primitiveIndex >= prepared_.size())
                return lightTiles::PrimitiveBoundsResult::Invalid;
            const PreparedPrimitive& primitive = prepared_[primitiveIndex];
            if (primitive.kind != PrimitiveKind::Triangle ||
                primitive.lightingAttributeIndex == kNoLightingInput)
                return lightTiles::PrimitiveBoundsResult::NoLightingAttributes;
            if (primitive.lightingAttributeIndex >= lightingAttributes_.size())
                return lightTiles::PrimitiveBoundsResult::Invalid;
            const LightingPrimitiveAttributes& attributes =
                lightingAttributes_[primitive.lightingAttributeIndex];
            if (tileIndex >= static_cast<uint64_t>(tilesX_) * tilesY_ ||
                tilesX_ == 0 || frameTileSize_ == 0)
                return lightTiles::PrimitiveBoundsResult::Invalid;

            const uint32_t tileX = tileIndex % tilesX_;
            const uint32_t tileY = tileIndex / tilesX_;
            const double minimumX =
                static_cast<double>(tileX * frameTileSize_) * 256.0;
            const double minimumY =
                static_cast<double>(tileY * frameTileSize_) * 256.0;
            const double maximumX = static_cast<double>(std::min(
                (tileX + 1u) * frameTileSize_, width_)) * 256.0;
            const double maximumY = static_cast<double>(std::min(
                (tileY + 1u) * frameTileSize_, height_)) * 256.0;
            std::array<ScreenPoint, 12> polygon{};
            std::array<ScreenPoint, 12> clipped{};
            size_t polygonCount = 3;
            for (size_t vertex = 0; vertex < 3; ++vertex) {
                polygon[vertex].x = primitive.vertex[vertex].x;
                polygon[vertex].y = primitive.vertex[vertex].y;
                polygon[vertex].reciprocalDepth =
                    primitive.vertex[vertex].invDepth;
                std::copy_n(
                    attributes.vertex[vertex].positionOverDepth, 3,
                    polygon[vertex].positionOverDepth);
            }
            const auto clip = [&polygon, &clipped, &polygonCount](
                                  uint32_t axis, double boundary,
                                  bool keepGreater) {
                if (polygonCount == 0) return true;
                size_t clippedCount = 0;
                const auto coordinate = [axis](const ScreenPoint& point) {
                    return axis == 0 ? point.x : point.y;
                };
                const auto inside = [boundary, keepGreater](double value) {
                    return keepGreater ? value >= boundary : value <= boundary;
                };
                ScreenPoint previous = polygon[polygonCount - 1u];
                double previousCoordinate = coordinate(previous);
                bool previousInside = inside(previousCoordinate);
                for (size_t index = 0; index < polygonCount; ++index) {
                    const ScreenPoint current = polygon[index];
                    const double currentCoordinate = coordinate(current);
                    const bool currentInside = inside(currentCoordinate);
                    if (currentInside != previousInside) {
                        const double denominator =
                            currentCoordinate - previousCoordinate;
                        if (denominator == 0.0 || clippedCount >= clipped.size())
                            return false;
                        const double t =
                            (boundary - previousCoordinate) / denominator;
                        ScreenPoint intersection{};
                        intersection.x =
                            previous.x + (current.x - previous.x) * t;
                        intersection.y =
                            previous.y + (current.y - previous.y) * t;
                        intersection.reciprocalDepth =
                            previous.reciprocalDepth +
                            (current.reciprocalDepth -
                             previous.reciprocalDepth) * t;
                        for (size_t axisIndex = 0; axisIndex < 3;
                             ++axisIndex)
                            intersection.positionOverDepth[axisIndex] =
                                previous.positionOverDepth[axisIndex] +
                                (current.positionOverDepth[axisIndex] -
                                 previous.positionOverDepth[axisIndex]) * t;
                        if (axis == 0) intersection.x = boundary;
                        else intersection.y = boundary;
                        clipped[clippedCount++] = intersection;
                    }
                    if (currentInside) {
                        if (clippedCount >= clipped.size()) return false;
                        clipped[clippedCount++] = current;
                    }
                    previous = current;
                    previousCoordinate = currentCoordinate;
                    previousInside = currentInside;
                }
                polygonCount = clippedCount;
                std::copy_n(clipped.begin(), clippedCount, polygon.begin());
                return true;
            };
            if (!clip(0, minimumX, true) || !clip(0, maximumX, false) ||
                !clip(1, minimumY, true) || !clip(1, maximumY, false))
                return lightTiles::PrimitiveBoundsResult::Invalid;
            if (polygonCount == 0)
                return lightTiles::PrimitiveBoundsResult::NoLightingAttributes;

            for (size_t axis = 0; axis < 3; ++axis) {
                bounds.minimum[axis] =
                    std::numeric_limits<double>::infinity();
                bounds.maximum[axis] =
                    -std::numeric_limits<double>::infinity();
            }
            for (size_t pointIndex = 0; pointIndex < polygonCount;
                 ++pointIndex) {
                const ScreenPoint point = polygon[pointIndex];
                const double reciprocalDepth = point.reciprocalDepth;
                if (!(reciprocalDepth > 0.0) ||
                    !std::isfinite(reciprocalDepth))
                    return lightTiles::PrimitiveBoundsResult::Invalid;
                for (size_t axis = 0; axis < 3; ++axis) {
                    const double position =
                        point.positionOverDepth[axis] / reciprocalDepth;
                    if (!std::isfinite(position))
                        return lightTiles::PrimitiveBoundsResult::Invalid;
                    bounds.minimum[axis] =
                        std::min(bounds.minimum[axis], position);
                    bounds.maximum[axis] =
                        std::max(bounds.maximum[axis], position);
                }
            }
            for (size_t axis = 0; axis < 3; ++axis) {
                const double magnitude = std::max(
                    1.0, std::max(std::abs(bounds.minimum[axis]),
                                  std::abs(bounds.maximum[axis])));
                const double roundingMargin =
                    64.0 * std::numeric_limits<double>::epsilon() * magnitude;
                bounds.minimum[axis] = std::nextafter(
                    bounds.minimum[axis] - roundingMargin,
                    -std::numeric_limits<double>::infinity());
                bounds.maximum[axis] = std::nextafter(
                    bounds.maximum[axis] + roundingMargin,
                    std::numeric_limits<double>::infinity());
            }
            return lightTiles::PrimitiveBoundsResult::Valid;
        };

        for (uint32_t tile = 0; tile < tileCount; ++tile) {
            lightTiles::TileReceiverBounds& tileBounds =
                lightingTileWorldBounds_[tile];
            for (uint32_t reference = tileOffsets_[tile];
                 reference < tileOffsets_[tile + 1u]; ++reference) {
                lightTiles::WorldAabb primitiveBounds{};
                const auto result = boundsAtTile(
                    refs_[reference], tile, primitiveBounds);
                if (result == lightTiles::PrimitiveBoundsResult::Invalid)
                    return false;
                if (result != lightTiles::PrimitiveBoundsResult::Valid)
                    continue;
                if (!tileBounds.valid) {
                    tileBounds.world = primitiveBounds;
                    tileBounds.valid = true;
                } else {
                    for (size_t axis = 0; axis < 3; ++axis) {
                        tileBounds.world.minimum[axis] = std::min(
                            tileBounds.world.minimum[axis],
                            primitiveBounds.minimum[axis]);
                        tileBounds.world.maximum[axis] = std::max(
                            tileBounds.world.maximum[axis],
                            primitiveBounds.maximum[axis]);
                    }
                }
            }
        }

        const auto isGlobalAt = [this](size_t lightIndex) {
            const VoodkaEnhancedLightingLightV1& light =
                lightingLights_[lightIndex];
            return light.type == VK_ENHANCED_LIGHTING_LIGHT_AMBIENT_IRRADIANCE ||
                   light.type == VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL ||
                   light.range_m == 0.0f;
        };
        const auto sphereAt = [this](size_t lightIndex) {
            const VoodkaEnhancedLightingLightV1& light =
                lightingLights_[lightIndex];
            return lightTiles::InfluenceSphere{
                {light.position_world_m[0], light.position_world_m[1],
                 light.position_world_m[2]},
                light.range_m};
        };

        std::array<uint32_t, kMaximumTileCount> lightCounts{};
        uint64_t referenceCount = 0;
        uint64_t intersectionTests = 0;
        const uint64_t maximumIntersectionTests =
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
            testMaximumLightTileIntersectionTests_;
#else
            kMaximumLightTileIntersectionTests;
#endif
        const uint64_t maximumReferences =
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
            testMaximumLightTileReferences_;
#else
            kMaximumTileReferences;
#endif
        const lightTiles::ListBuildResult countResult =
            lightTiles::countTileBounds(
                lightingTileWorldBounds_.data(), tileCount,
                lightingLights_.size(),
                maximumIntersectionTests / 2u, maximumReferences,
                isGlobalAt, sphereAt,
                lightCounts.data(), lightCounts.size(),
                referenceCount, intersectionTests);
        lightingTileListStats_.candidateIntersectionTests =
            intersectionTests <=
                    std::numeric_limits<uint64_t>::max() / 2u
                ? intersectionTests * 2u :
                    std::numeric_limits<uint64_t>::max();
        if (countResult == lightTiles::ListBuildResult::WorkBudgetExceeded ||
            countResult ==
                lightTiles::ListBuildResult::ReferenceBudgetExceeded) {
            lightingTileListStats_.mode = kLightingTileListModeBruteForce;
            return true;
        }
        if (countResult != lightTiles::ListBuildResult::Ready) return false;

        const size_t offsetCount = static_cast<size_t>(tileCount) + 1u;
        FrameStoragePlan storage = currentFrameStoragePlan();
        storage.lightingTileOffsets = std::max(
            storage.lightingTileOffsets, offsetCount);
        storage.lightingTileReferences = std::max(
            storage.lightingTileReferences,
            static_cast<size_t>(referenceCount));
        if (!frameStorageWithinBudget(storage)) {
            lightingTileListStats_.mode = kLightingTileListModeBruteForce;
            return true;
        }
        try {
            lightingTileOffsets_.reserve(offsetCount);
            lightingTileReferences_.reserve(
                static_cast<size_t>(referenceCount));
            if (!frameStorageWithinBudget(currentFrameStoragePlan())) {
                std::vector<uint32_t>().swap(lightingTileOffsets_);
                std::vector<uint32_t>().swap(lightingTileReferences_);
                lightingTileListStats_.mode = kLightingTileListModeBruteForce;
                return true;
            }
            lightingTileOffsets_.resize(offsetCount);
            lightingTileReferences_.resize(
                static_cast<size_t>(referenceCount));
        } catch (...) {
            std::vector<uint32_t>().swap(lightingTileOffsets_);
            std::vector<uint32_t>().swap(lightingTileReferences_);
            lightingTileListStats_.mode = kLightingTileListModeBruteForce;
            return true;
        }
        if (!lightTiles::buildOffsets(
                lightCounts.data(), tileCount, lightingTileOffsets_.data(),
                lightingTileOffsets_.size(), referenceCount) ||
            !lightTiles::scatterTileBounds(
                lightingTileWorldBounds_.data(), tileCount,
                lightingLights_.size(),
                lightingTileOffsets_.data(), lightingTileOffsets_.size(),
                lightingTileReferences_.data(),
                lightingTileReferences_.size(), isGlobalAt, sphereAt))
            return false;

        lightingTileListsBruteForce_ = false;
        lightingTileListStats_.mode = kLightingTileListModeBinned;
        lightingTileListStats_.lightReferences = referenceCount;
        for (uint32_t tile = 0; tile < tileCount; ++tile)
            lightingTileListStats_.maximumLightsPerTile = std::max(
                lightingTileListStats_.maximumLightsPerTile,
                lightCounts[tile]);
        return true;
    }

    bool visibilityBufferRasterConfigurationSupported() const {
        return options_.zbuffer && activeAAMode_ == VK_ENHANCED_AA_NONE &&
               rasterScale_ == 1u;
    }

    void activateVisibilityBufferMode() {
        frameVisibilityBufferStats_.activeMode =
            VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS;
        frameVisibilityBufferStats_.coveredFragments = 0;
        frameVisibilityBufferStats_.visibleFragments = 0;
        frameVisibilityBufferStats_.visibilityBytes = 0;
        if (requestedLightingOpaqueMode_ !=
            VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER)
            return;

        const size_t sampleCount = static_cast<size_t>(width_) * height_;
        if (!visibilityBufferRasterConfigurationSupported()) {
            frameVisibilityBufferStats_.fallbackReason =
                kVisibilityFallbackUnsupported;
            return;
        }
        if (depth_.size() < sampleCount ||
            visibilitySamples_.size() < sampleCount) {
            frameVisibilityBufferStats_.fallbackReason =
                kVisibilityFallbackStorage;
            return;
        }
        if (!lightingFrameActive_ || prepared_.empty() ||
            prepared_.size() > std::numeric_limits<uint32_t>::max()) {
            frameVisibilityBufferStats_.fallbackReason =
                kVisibilityFallbackUnsupported;
            return;
        }
        for (const PreparedPrimitive& primitive : prepared_) {
            if (primitive.kind != PrimitiveKind::Triangle ||
                !primitive.depthTest ||
                primitive.lightingAttributeIndex == kNoLightingInput ||
                primitive.lightingAttributeIndex >=
                    lightingAttributes_.size() ||
                primitive.materialOperation !=
                    VK_ENHANCED_PROJECTED_MATERIAL_INDEXED) {
                frameVisibilityBufferStats_.fallbackReason =
                    kVisibilityFallbackUnsupported;
                return;
            }
        }

        std::fill(visibilitySamples_.begin(),
                  visibilitySamples_.begin() + sampleCount,
                  VisibilitySample{});
        visibilityBufferActive_ = true;
        frameVisibilityBufferStats_.activeMode =
            VK_ENHANCED_LIGHTING_OPAQUE_MODE_VISIBILITY_BUFFER;
        frameVisibilityBufferStats_.visibilityBytes =
            static_cast<uint64_t>(sampleCount) *
            (sizeof(float) + sizeof(VisibilitySample));
    }

    void rasterVisibilityTriangle(const PreparedPrimitive& primitive,
                                  uint32_t preparedPrimitiveIndex,
                                  int tileMinX, int tileMinY,
                                  int tileMaxX, int tileMaxY,
                                  TileRenderStats* stats) {
        TriangleRasterSetup localSetup;
        const TriangleRasterSetup* setupPointer = nullptr;
        if (!getTriangleRasterSetup(primitive, localSetup, setupPointer))
            return;
        const TriangleRasterSetup& setup = *setupPointer;
        const int minX = std::max(primitive.minX, tileMinX);
        const int maxX = std::min(primitive.maxX, tileMaxX);
        const int minY = std::max(primitive.minY, tileMinY);
        const int maxY = std::min(primitive.maxY, tileMaxY);
        if (minX > maxX || minY > maxY || setup.area <= 0) return;

        const ScreenVertex& v0 = primitive.vertex[0];
        const ScreenVertex& v1 = primitive.vertex[1];
        const ScreenVertex& v2 = primitive.vertex[2];
        const double inverseArea = setup.inverseArea;
        const int64_t startX = static_cast<int64_t>(minX) *
            kVisibilityRasterSubpixelScale +
            kVisibilityRasterSubpixelScale / 2;
        const int64_t startY = static_cast<int64_t>(minY) *
            kVisibilityRasterSubpixelScale +
            kVisibilityRasterSubpixelScale / 2;
        const int64_t stepX0 = setup.edgeStepX[0];
        const int64_t stepX1 = setup.edgeStepX[1];
        const int64_t stepX2 = setup.edgeStepX[2];
        const int64_t stepY0 = setup.edgeStepY[0];
        const int64_t stepY1 = setup.edgeStepY[1];
        const int64_t stepY2 = setup.edgeStepY[2];
        int64_t rowEdge0 = preparedEdgeAtFixedPoint(
            primitive.vertex, setup, 0, startX, startY);
        int64_t rowEdge1 = preparedEdgeAtFixedPoint(
            primitive.vertex, setup, 1, startX, startY);
        int64_t rowEdge2 = preparedEdgeAtFixedPoint(
            primitive.vertex, setup, 2, startX, startY);
        for (int y = minY; y <= maxY; ++y) {
            int64_t edge0 = rowEdge0;
            int64_t edge1 = rowEdge1;
            int64_t edge2 = rowEdge2;
            for (int x = minX; x <= maxX; ++x) {
                if (stats) ++stats->coverageTests;
                if (sampleCoveredByTriangle(setup, edge0, edge1, edge2)) {
                    if (stats) {
                        ++stats->coveredSamples;
                        ++stats->visibilityCandidates;
                    }
                    const double weights[3]{
                        edge0 * inverseArea,
                        edge1 * inverseArea,
                        edge2 * inverseArea};
                    const double q = weights[0] * v0.invDepth +
                                     weights[1] * v1.invDepth +
                                     weights[2] * v2.invDepth;
                    if (q > 0.0 && std::isfinite(q)) {
                        const size_t pixel =
                            static_cast<size_t>(y) * pitch_ + x;
                        const float depth = static_cast<float>(q);
                        VisibilitySample& current =
                            visibilitySamples_[pixel];
                        bool wins = depth > depth_[pixel];
                        if (!wins && depth == depth_[pixel] &&
                            current.preparedPrimitiveIndex !=
                                std::numeric_limits<uint32_t>::max()) {
                            const LightingPrimitiveAttributes& candidateAttrs =
                                lightingAttributes_[
                                    primitive.lightingAttributeIndex];
                            const PreparedPrimitive& currentPrimitive =
                                prepared_[current.preparedPrimitiveIndex];
                            const LightingPrimitiveAttributes& currentAttrs =
                                lightingAttributes_[
                                    currentPrimitive.lightingAttributeIndex];
                            wins = candidateAttrs.primitiveId <
                                       currentAttrs.primitiveId ||
                                (candidateAttrs.primitiveId ==
                                     currentAttrs.primitiveId &&
                                 preparedPrimitiveIndex <
                                     current.preparedPrimitiveIndex);
                        }
                        if (wins) {
                            uint32_t barycentric1 = static_cast<uint32_t>(
                                std::floor(std::clamp(weights[1], 0.0, 1.0) *
                                           kVisibilityBarycentricMax));
                            uint32_t barycentric2 = static_cast<uint32_t>(
                                std::floor(std::clamp(weights[2], 0.0, 1.0) *
                                           kVisibilityBarycentricMax));
                            if (barycentric1 + barycentric2 >
                                kVisibilityBarycentricMaxInteger)
                                barycentric2 =
                                    kVisibilityBarycentricMaxInteger -
                                    barycentric1;
                            depth_[pixel] = depth;
                            current.preparedPrimitiveIndex =
                                preparedPrimitiveIndex;
                            current.barycentric1 =
                                static_cast<uint16_t>(barycentric1);
                            current.barycentric2 =
                                static_cast<uint16_t>(barycentric2);
                        }
                    }
                }
                edge0 += stepX0;
                edge1 += stepX1;
                edge2 += stepX2;
            }
            rowEdge0 += stepY0;
            rowEdge1 += stepY1;
            rowEdge2 += stepY2;
        }
    }

    void sampleLinearLightingTexture(
        const PreparedPrimitive& primitive,
        const TriangleRasterSetup& setup, double q, double uOverQ,
        double vOverQ, TileRenderStats* stats,
        uint16_t textureLinearQ16[3]) const {
        const TriangleAttributePlaneGradients& planes =
            setup.attributeGradients;
        PerspectiveUv footprint{};
        const bool hasFootprint = recoverPerspectiveUv(
            q, uOverQ, vOverQ,
            planes.reciprocalDepthDx * rasterScale_,
            planes.reciprocalDepthDy * rasterScale_,
            planes.uOverDepthDx * rasterScale_,
            planes.uOverDepthDy * rasterScale_,
            planes.vOverDepthDx * rasterScale_,
            planes.vOverDepthDy * rasterScale_, footprint);
        const double u = hasFootprint ? footprint.u : uOverQ / q;
        const double v = hasFootprint ? footprint.v : vOverQ / q;
        MipLodSelection lod{};
        const MipLodSelection* selectedLod = nullptr;
        TextureFootprint textureFootprint{};
        const TextureFootprint* selectedFootprint = nullptr;
        const bool hasMips =
            (primitive.generatedMips &&
             !primitive.generatedMips->levels.empty()) ||
            primitive.authoredMipCount > 0;
        if (hasFootprint && hasMips) {
            if (primitive.texture.filter == kTextureFilterTrilinear) {
                const uint32_t maxLevel = primitive.generatedMips
                    ? static_cast<uint32_t>(
                          primitive.generatedMips->levels.size())
                    : primitive.authoredMipCount;
                lod = selectTrilinearMipLevels(footprint, maxLevel);
                if (lod.valid) selectedLod = &lod;
            } else if (primitive.texture.filter ==
                           kTextureFilterAnisotropic ||
                       primitive.texture.filter == kTextureFilterEwa) {
                textureFootprint = analyzeTextureFootprint(footprint);
                if (textureFootprint.valid)
                    selectedFootprint = &textureFootprint;
            }
        }
        (void)sampleColorGeneric<VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT>(
            primitive.texture, u, v, 15, setup.inverseTextureWidth,
            setup.inverseTextureHeight, stats, primitive.generatedMips,
            primitive.authoredMips, primitive.authoredMipCount,
            hasFootprint ? &footprint : nullptr,
            selectedLod, selectedFootprint, textureLinearQ16);
    }

    void renderVisibilityTile(uint32_t tile, TileRenderStats* stats,
                              uint32_t phase = 0) {
        const uint32_t tileSize = frameTileSize_;
        const uint32_t tx = tile % tilesX_;
        const uint32_t ty = tile / tilesX_;
        const int tileMinX = static_cast<int>(tx * tileSize);
        const int tileMinY = static_cast<int>(ty * tileSize);
        const int tileMaxX = std::min(
            tileMinX + static_cast<int>(tileSize) - 1,
            static_cast<int>(width_) - 1);
        const int tileMaxY = std::min(
            tileMinY + static_cast<int>(tileSize) - 1,
            static_cast<int>(height_) - 1);
        if (phase != 2u) {
            for (uint32_t reference = tileOffsets_[tile];
                 reference < tileOffsets_[tile + 1u]; ++reference) {
                const uint32_t preparedIndex = refs_[reference];
                if (preparedIndex >= prepared_.size()) continue;
                rasterVisibilityTriangle(
                    prepared_[preparedIndex], preparedIndex,
                    tileMinX, tileMinY, tileMaxX, tileMaxY, stats);
            }
        }

        if (phase == 1u) return;
        for (int y = tileMinY; y <= tileMaxY; ++y) {
            for (int x = tileMinX; x <= tileMaxX; ++x) {
                const size_t pixel = static_cast<size_t>(y) * pitch_ + x;
                const VisibilitySample& visibility =
                    visibilitySamples_[pixel];
                if (visibility.preparedPrimitiveIndex >= prepared_.size())
                    continue;
                const PreparedPrimitive& primitive =
                    prepared_[visibility.preparedPrimitiveIndex];
                if (primitive.lightingAttributeIndex >=
                    lightingAttributes_.size()) {
                    lightingFailure_.store(true, std::memory_order_relaxed);
                    continue;
                }

                const double weight1 =
                    static_cast<double>(visibility.barycentric1) /
                    kVisibilityBarycentricMax;
                const double weight2 =
                    static_cast<double>(visibility.barycentric2) /
                    kVisibilityBarycentricMax;
                const double weights[3]{1.0 - weight1 - weight2,
                                        weight1, weight2};
                const double q =
                    weights[0] * primitive.vertex[0].invDepth +
                    weights[1] * primitive.vertex[1].invDepth +
                    weights[2] * primitive.vertex[2].invDepth;
                if (!(q > 0.0) || !std::isfinite(q)) {
                    lightingFailure_.store(true, std::memory_order_relaxed);
                    continue;
                }
                const double uOverQ =
                    weights[0] * primitive.vertex[0].uOverDepth +
                    weights[1] * primitive.vertex[1].uOverDepth +
                    weights[2] * primitive.vertex[2].uOverDepth;
                const double vOverQ =
                    weights[0] * primitive.vertex[0].vOverDepth +
                    weights[1] * primitive.vertex[1].vOverDepth +
                    weights[2] * primitive.vertex[2].vOverDepth;
                TriangleRasterSetup localSetup;
                const TriangleRasterSetup* setup = nullptr;
                if (!getTriangleRasterSetup(primitive, localSetup, setup)) {
                    lightingFailure_.store(true, std::memory_order_relaxed);
                    continue;
                }
                uint16_t textureLinearQ16[3]{};
                const auto shade = [&]() {
                    sampleLinearLightingTexture(
                        primitive, *setup, q, uOverQ, vOverQ, stats,
                        textureLinearQ16);
                    const uint32_t tileIndex =
                        lightingTileForInternalPixel(pixel);
                    storeLightingSampleWithWeights(
                        primitive, tileIndex, pixel, q, weights,
                        textureLinearQ16, lightingHdrSamples_[pixel], nullptr,
                        stats);
                };
                if (stats) {
                    const uint64_t ordinal =
                        stats->materialShadingCalls++;
                    if ((ordinal & kMaterialTimingSampleMask) == 0) {
                        const auto shadeStart = RendererClock::now();
                        shade();
                        stats->materialShadingSampledNanoseconds +=
                            elapsedNanoseconds(shadeStart,
                                               RendererClock::now());
                        ++stats->materialShadingTimedCalls;
                    } else {
                        shade();
                    }
                    ++stats->shadedSamples;
                    ++stats->visibilityVisibleSamples;
                } else {
                    shade();
                }
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
                captureLightingSampleForTestingWithWeights(
                    primitive, pixel, weights, q);
#endif
            }
        }
    }

    bool makeGtaoSurfaceFromVisibility(
        size_t pixel, ambientOcclusion::GtaoSurfacePoint& output,
        double& outputInverseDepth) const {
        output = {};
        outputInverseDepth = 0.0;
        if (pixel >= visibilitySamples_.size()) return false;
        const VisibilitySample& sample = visibilitySamples_[pixel];
        if (sample.preparedPrimitiveIndex >= prepared_.size()) return true;
        const PreparedPrimitive& primitive =
            prepared_[sample.preparedPrimitiveIndex];
        if (primitive.lightingAttributeIndex >= lightingAttributes_.size())
            return false;
        const double weight1 = static_cast<double>(sample.barycentric1) /
                               kVisibilityBarycentricMax;
        const double weight2 = static_cast<double>(sample.barycentric2) /
                               kVisibilityBarycentricMax;
        const double weights[3]{1.0 - weight1 - weight2, weight1, weight2};
        double inverseDepth = 0.0;
        for (size_t vertex = 0; vertex < 3; ++vertex)
            inverseDepth += weights[vertex] * primitive.vertex[vertex].invDepth;
        if (!(inverseDepth > 0.0) || !std::isfinite(inverseDepth))
            return false;

        const LightingPrimitiveAttributes& attributes =
            lightingAttributes_[primitive.lightingAttributeIndex];
        if (attributes.materialIndex >= lightingMaterials_.size()) return false;
        double position[3]{};
        double normal[3]{};
        for (size_t axis = 0; axis < 3; ++axis) {
            double positionOverDepth = 0.0;
            double normalOverDepth = 0.0;
            for (size_t vertex = 0; vertex < 3; ++vertex) {
                positionOverDepth += weights[vertex] *
                    attributes.vertex[vertex].positionOverDepth[axis];
                normalOverDepth += weights[vertex] *
                    attributes.vertex[vertex].normalOverDepth[axis];
            }
            position[axis] = positionOverDepth / inverseDepth;
            normal[axis] = normalOverDepth / inverseDepth;
        }
        lightingMath::UnitVec3d unitNormal{};
        if (lightingMath::makeUnitDirection(
                {normal[0], normal[1], normal[2]}, unitNormal) !=
            lightingMath::MathResult::Success)
            return true;
        const double viewDepth =
            attributes.cameraDepthScaleToMeters / inverseDepth;
        if (!(viewDepth > 0.0) || !std::isfinite(viewDepth) ||
            viewDepth > std::numeric_limits<float>::max())
            return false;
        for (size_t axis = 0; axis < 3; ++axis) {
            const double relative = position[axis] -
                lightingResolve_.camera_position_world_m[axis];
            if (!std::isfinite(relative) ||
                std::abs(relative) > std::numeric_limits<float>::max())
                return false;
            output.position_relative_to_camera[axis] =
                static_cast<float>(relative);
        }
        output.normal_world[0] = static_cast<float>(unitNormal.value.x);
        output.normal_world[1] = static_cast<float>(unitNormal.value.y);
        output.normal_world[2] = static_cast<float>(unitNormal.value.z);
        output.view_depth_m = static_cast<float>(viewDepth);
        output.valid = 1;
        outputInverseDepth = inverseDepth;
        return true;
    }

    bool buildGtaoSurfaceSamples() {
        if (lightingGtaoSettings_.enabled == 0) return true;
        const uint32_t halfWidth = width_ / 2u + width_ % 2u;
        const uint32_t halfHeight = height_ / 2u + height_ % 2u;
        const size_t required = static_cast<size_t>(halfWidth) * halfHeight;
        if (gtaoSurfacePoints_.size() < required ||
            visibilitySamples_.size() <
                static_cast<size_t>(pitch_) * height_)
            return false;
        for (uint32_t halfY = 0; halfY < halfHeight; ++halfY) {
            for (uint32_t halfX = 0; halfX < halfWidth; ++halfX) {
                ambientOcclusion::GtaoSurfacePoint nearest{};
                double nearestInverseDepth = 0.0;
                for (uint32_t dy = 0; dy < 2; ++dy) {
                    const uint32_t fullY = halfY * 2u + dy;
                    if (fullY >= height_) continue;
                    for (uint32_t dx = 0; dx < 2; ++dx) {
                        const uint32_t fullX = halfX * 2u + dx;
                        if (fullX >= width_) continue;
                        const size_t fullPixel =
                            static_cast<size_t>(fullY) * pitch_ + fullX;
                        ambientOcclusion::GtaoSurfacePoint candidate{};
                        double inverseDepth = 0.0;
                        if (!makeGtaoSurfaceFromVisibility(
                                fullPixel, candidate, inverseDepth))
                            return false;
                        if (candidate.valid != 0 &&
                            inverseDepth > nearestInverseDepth) {
                            nearest = candidate;
                            nearestInverseDepth = inverseDepth;
                        }
                    }
                }
                gtaoSurfacePoints_[
                    static_cast<size_t>(halfY) * halfWidth + halfX] = nearest;
            }
        }
        return true;
    }

    bool rasterizeTiles() {
        const uint32_t tileCount = tilesX_ * tilesY_;
        const bool parallel = shouldParallelizeTiles(tileCount);
        if (statsEnabled_)
            std::fill(tileStats_.begin(), tileStats_.end(), TileRenderStats{});
        if (lightingGtaoSettings_.enabled != 0 && !visibilityBufferActive_) {
#if defined(VOODKA_REFERENCE_BUILD)
            if (!gtaoUnsupportedVisibilityReported_) {
                gtaoUnsupportedVisibilityReported_ = true;
                vk::logPrint(
                    "[lighting] GTAO skipped for unsupported frame; preserving forward lighting (visibility-fallback=%u)\n",
                    frameVisibilityBufferStats_.fallbackReason);
            }
#endif
            lightingGtaoSettings_.enabled = 0;
        }

        if (visibilityBufferActive_ && lightingGtaoSettings_.enabled != 0) {
            executor_.run(tileCount,
                          [this](uint32_t tile) {
                              const auto start = statsEnabled_
                                  ? RendererClock::now()
                                  : RendererClock::time_point{};
                              TileRenderStats* stats = statsEnabled_
                                  ? &tileStats_[tile] : nullptr;
                              renderVisibilityTile(tile, stats, 1u);
                              if (statsEnabled_)
                                  tileStats_[tile].rasterWorkerNanoseconds +=
                                      elapsedNanoseconds(
                                          start, RendererClock::now());
                          }, parallel);
            if (lightingFailure_.load(std::memory_order_relaxed) ||
                !buildGtaoSurfaceSamples())
                return false;

            const size_t halfWidth = width_ / 2u + width_ % 2u;
            const size_t halfHeight = height_ / 2u + height_ % 2u;
            const size_t totalSamples = halfWidth * halfHeight;
            const uint32_t taskCount = static_cast<uint32_t>(std::min<size_t>(
                std::max<uint32_t>(1u, tileCount), totalSamples));
            const bool parallelAo =
                totalSamples >= kMinimumParallelGtaoSurfaceSamples &&
                taskCount >= executor_.workerCount() &&
                executor_.workerCount() > 1;
            executor_.run(taskCount,
                          [this, totalSamples, taskCount](uint32_t task) {
                              const size_t quotient = totalSamples / taskCount;
                              const size_t remainder = totalSamples % taskCount;
                              const size_t first = quotient * task +
                                  std::min<size_t>(task, remainder);
                              const size_t count = quotient +
                                  (task < remainder ? 1u : 0u);
                              if (!ambientOcclusion::
                                      computeHalfResolutionGtaoRange(
                                          gtaoSurfacePoints_.data(),
                                          width_ / 2u + width_ % 2u,
                                          height_ / 2u + height_ % 2u,
                                          width_, height_, gtaoSettings_,
                                          gtaoFactors_.data(), first,
                                          first + count))
                                  lightingFailure_.store(
                                      true, std::memory_order_relaxed);
                          }, parallelAo);
            if (lightingFailure_.load(std::memory_order_relaxed))
                return false;

            executor_.run(tileCount,
                          [this](uint32_t tile) {
                              const auto start = statsEnabled_
                                  ? RendererClock::now()
                                  : RendererClock::time_point{};
                              TileRenderStats* stats = statsEnabled_
                                  ? &tileStats_[tile] : nullptr;
                              renderVisibilityTile(tile, stats, 2u);
                              if (statsEnabled_)
                                  tileStats_[tile].rasterWorkerNanoseconds +=
                                      elapsedNanoseconds(
                                          start, RendererClock::now());
                          }, parallel);
            if (statsEnabled_) {
                accumulateTileStats();
#if defined(VOODKA_REFERENCE_BUILD) || \
    defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
                captureTileRasterProfile();
#endif
            }
            return !lightingFailure_.load(std::memory_order_relaxed);
        }

        executor_.run(tileCount,
                      [this](uint32_t tile) {
                          if (!statsEnabled_) {
                              if (visibilityBufferActive_)
                                  renderVisibilityTile(tile, nullptr);
                              else
                                  renderTile(tile, nullptr);
                              return;
                          }
                          const auto tileStart = RendererClock::now();
                          if (visibilityBufferActive_)
                              renderVisibilityTile(tile, &tileStats_[tile]);
                          else
                              renderTile(tile, &tileStats_[tile]);
                          tileStats_[tile].rasterWorkerNanoseconds =
                              elapsedNanoseconds(tileStart,
                                                 RendererClock::now());
                      }, parallel);
        if (statsEnabled_) {
            accumulateTileStats();
#if defined(VOODKA_REFERENCE_BUILD) || \
    defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
            captureTileRasterProfile();
#endif
        }
        return true;
    }

#if defined(VOODKA_REFERENCE_BUILD) || \
    defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    void captureTileRasterProfile() {
        if (!tileRasterProfileEnabled_ || !statsEnabled_ ||
            tileStats_.empty())
            return;

        VoodkaEnhancedTileRasterProfileV1 profile{};
        profile.struct_size = sizeof(profile);
        profile.version = 1;
        profile.tiles_x = tilesX_;
        profile.tiles_y = tilesY_;
        profile.tile_count = tileStats_.size();
        profile.raster_ns_min = std::numeric_limits<uint64_t>::max();

        double meanRasterNs = 0.0;
        double meanShadedSamples = 0.0;
        double rasterM2 = 0.0;
        double shadedM2 = 0.0;
        double rasterShadedCovariance = 0.0;
        uint64_t count = 0;
        for (const TileRenderStats& tile : tileStats_) {
            const uint64_t rasterNs = tile.rasterWorkerNanoseconds;
            const uint64_t shadedSamples = tile.shadedSamples;
            ++count;
            profile.raster_ns_sum += rasterNs;
            profile.raster_ns_min =
                std::min(profile.raster_ns_min, rasterNs);
            profile.raster_ns_max =
                std::max(profile.raster_ns_max, rasterNs);
            profile.shaded_samples_max =
                std::max(profile.shaded_samples_max, shadedSamples);

            const double rasterDelta =
                static_cast<double>(rasterNs) - meanRasterNs;
            meanRasterNs += rasterDelta / static_cast<double>(count);
            const double shadedDelta =
                static_cast<double>(shadedSamples) - meanShadedSamples;
            meanShadedSamples +=
                shadedDelta / static_cast<double>(count);
            rasterM2 += rasterDelta *
                (static_cast<double>(rasterNs) - meanRasterNs);
            shadedM2 += shadedDelta *
                (static_cast<double>(shadedSamples) - meanShadedSamples);
            rasterShadedCovariance += rasterDelta *
                (static_cast<double>(shadedSamples) - meanShadedSamples);
        }

        profile.raster_ns_mean =
            static_cast<uint64_t>(std::llround(meanRasterNs));
        profile.shaded_samples_mean =
            static_cast<uint64_t>(std::llround(meanShadedSamples));
        profile.raster_ns_stddev = static_cast<uint64_t>(std::llround(
            std::sqrt(rasterM2 / static_cast<double>(count))));
        profile.shaded_samples_stddev = static_cast<uint64_t>(std::llround(
            std::sqrt(shadedM2 / static_cast<double>(count))));
        const double denominator = std::sqrt(rasterM2 * shadedM2);
        if (denominator > 0.0) {
            const double correlation = std::clamp(
                rasterShadedCovariance / denominator, -1.0, 1.0);
            profile.raster_time_sample_correlation_milli =
                static_cast<int32_t>(std::llround(correlation * 1000.0));
        }
        frameTileRasterProfile_ = profile;
    }
#endif

    void accumulateTileStats() {
        if (statsEnabled_) {
            for (const TileRenderStats& tile : tileStats_) {
                frameTileWorkProfile_.edge_outside_references +=
                    tile.edgeOutsideReferences;
                frameTileWorkProfile_.edge_intersecting_references +=
                    tile.edgeIntersectingReferences;
                frameTileWorkProfile_.edge_inside_references +=
                    tile.edgeInsideReferences;
                frameTileWorkProfile_.coarse_rejected_references +=
                    tile.coarseRejectedReferences;
                frameTileWorkProfile_.coarse_rejected_coverage_samples +=
                    tile.coarseRejectedCoverageSamples;
                frameStats_.covered_samples += tile.coveredSamples;
                frameStats_.shaded_samples += tile.shadedSamples;
                frameStats_.nearest_samples += tile.nearestSamples;
                frameStats_.bilinear_samples += tile.bilinearSamples;
                frameStats_.indexed_texel_reads += tile.indexedTexelReads;
                frameAAStats_.coverage_tests += tile.coverageTests;
                frameAAStats_.covered_samples += tile.coveredSamples;
                frameAAStats_.covered_pixels += tile.coveredPixels;
                frameAAStats_.shaded_samples += tile.shadedSamples;
                frameAAStats_.shaded_pixels += tile.shadedPixels;
                frameAAStats_.refinement_requested +=
                    tile.refinementRequested;
                frameAAStats_.refinement_granted += tile.refinementGranted;
                frameVisibilityBufferStats_.coveredFragments +=
                    tile.visibilityCandidates;
                frameVisibilityBufferStats_.visibleFragments +=
                    tile.visibilityVisibleSamples;
                if (tile.materialShadingTimedCalls != 0) {
                    const uint64_t samplingNs =
                        tile.materialShadingSampledNanoseconds *
                        tile.materialShadingCalls /
                        tile.materialShadingTimedCalls;
                    frameTimingStats_.material_shading_worker_ns += samplingNs;
                    frameGeometryProfile_.sampling_worker_ns += samplingNs;
                    frameGeometryProfile_.raster_non_sampling_worker_ns +=
                        tile.rasterWorkerNanoseconds > samplingNs
                            ? tile.rasterWorkerNanoseconds - samplingNs : 0;
                } else {
                    frameGeometryProfile_.raster_non_sampling_worker_ns +=
                        tile.rasterWorkerNanoseconds;
                }
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
                frameEwaStats_.ewa_samples += tile.ewaSamples;
                frameEwaStats_.source_texel_taps += tile.ewaTexelTaps;
                frameEwaStats_.fallback_samples += tile.ewaFallbackSamples;
                frameEwaStats_.max_taps_per_sample = std::max(
                    frameEwaStats_.max_taps_per_sample,
                    tile.maximumEwaTaps);
#endif
            }
        }
    }

    bool rasterizeAdaptiveRefinements() {
        if (frameRefinementStats_.selected_pixels == 0) return true;
        const uint32_t tileCount = tilesX_ * tilesY_;
        const bool parallel = shouldParallelizeTiles(tileCount);
        if (statsEnabled_)
            std::fill(tileStats_.begin(), tileStats_.end(), TileRenderStats{});
        executor_.run(tileCount,
                      [this](uint32_t tile) {
                          renderAdaptiveRefinementTile(
                              tile, statsEnabled_ ? &tileStats_[tile] : nullptr);
                      }, parallel);
        if (statsEnabled_) accumulateTileStats();
        return true;
    }

    bool selectAdaptiveRefinements() {
        const size_t logicalPixels =
            static_cast<size_t>(frame_->width) * frame_->height;
        if (adaptiveCandidateFlags_.size() < logicalPixels ||
            adaptiveCandidateCost_.size() < logicalPixels ||
            adaptiveCandidateMap_.size() < logicalPixels ||
            refinementColor_.empty())
            return false;

        const uint32_t varianceThreshold =
            options_.color_space == VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT
                ? 4096u
                : options_.color_space ==
                      VK_ENHANCED_COLOR_SPACE_COMPATIBILITY
                    ? 6u : 24u;
        const auto sampleComponent = [this](size_t sample, uint32_t channel) {
            if (!workingColor_.empty())
                return static_cast<uint32_t>(
                    workingColor_[sample * 3u + channel]);
            return paletteWorkingComponent(color_[sample], channel);
        };
        for (uint32_t y = 0; y < frame_->height; ++y) {
            for (uint32_t x = 0; x < frame_->width; ++x) {
                const size_t logicalPixel =
                    static_cast<size_t>(y) * frame_->width + x;
                if (coveragePixelFlags_.empty() ||
                    coveragePixelFlags_[logicalPixel] == 0)
                    continue;
                const size_t first =
                    static_cast<size_t>(y * 2u) * pitch_ + x * 2u;
                const size_t samples[4] = {
                    first, first + 1, first + pitch_, first + pitch_ + 1};
                bool highVariance = false;
                for (uint32_t channel = 0; channel < 3 && !highVariance;
                     ++channel) {
                    uint32_t minimum = sampleComponent(samples[0], channel);
                    uint32_t maximum = minimum;
                    for (uint32_t i = 1; i < 4; ++i) {
                        const uint32_t component =
                            sampleComponent(samples[i], channel);
                        minimum = std::min(minimum, component);
                        maximum = std::max(maximum, component);
                    }
                    highVariance = maximum - minimum >= varianceThreshold;
                }
                if (highVariance)
                    adaptiveCandidateFlags_[logicalPixel] |= 0x04u;
            }
        }

        std::fill_n(adaptiveCandidateCost_.begin(), logicalPixels, 0u);
        for (const PreparedPrimitive& primitive : prepared_) {
            if (primitive.kind != PrimitiveKind::Triangle) continue;
            const int minX = std::max(0, primitive.minX / 2);
            const int maxX = std::min(
                static_cast<int>(frame_->width) - 1, primitive.maxX / 2);
            const int minY = std::max(0, primitive.minY / 2);
            const int maxY = std::min(
                static_cast<int>(frame_->height) - 1, primitive.maxY / 2);
            for (int y = minY; y <= maxY; ++y) {
                const size_t row = static_cast<size_t>(y) * frame_->width;
                for (int x = minX; x <= maxX; ++x) {
                    const size_t logicalPixel = row + static_cast<size_t>(x);
                    if (adaptiveCandidateFlags_[logicalPixel] == 0) continue;
                    adaptiveCandidateCost_[logicalPixel] +=
                        kAdaptiveRefinementSamples;
                }
            }
        }

        uint64_t requestedWork = 0;
        uint64_t edgeCandidates = 0;
        uint64_t highVarianceCandidates = 0;
        for (size_t pixel = 0; pixel < logicalPixels; ++pixel) {
            const uint8_t flags = adaptiveCandidateFlags_[pixel];
            if ((flags & (0x01u | 0x02u)) != 0) ++edgeCandidates;
            if ((flags & 0x04u) != 0) ++highVarianceCandidates;
            if (flags != 0)
                requestedWork += adaptiveCandidateCost_[pixel];
        }

        const uint64_t budget = aaConfig_.refinement_budget;
        const size_t slotCapacity =
            refinementColor_.size() / kAdaptiveRefinementSamples;
        uint64_t grantedWork = 0;
        uint64_t selectedPixels = 0;
        size_t nextSlot = 0;
        std::fill(tileCursor_.begin(), tileCursor_.end(), 0u);
        constexpr uint8_t kRefinementPriorities[] = {0x01u, 0x02u, 0x04u};
        for (const uint8_t priority : kRefinementPriorities) {
            for (size_t pixel = 0; pixel < logicalPixels; ++pixel) {
                const uint8_t flags = adaptiveCandidateFlags_[pixel];
                if ((flags & priority) == 0 || adaptiveCandidateMap_[pixel] != 0)
                    continue;
                const uint64_t cost = adaptiveCandidateCost_[pixel];
                if (cost == 0 || cost > budget - grantedWork ||
                    nextSlot >= slotCapacity)
                    continue;
                adaptiveCandidateMap_[pixel] =
                    static_cast<uint32_t>(nextSlot + 1u);
                const uint32_t x = static_cast<uint32_t>(pixel % frame_->width);
                const uint32_t y = static_cast<uint32_t>(pixel / frame_->width);
                const uint32_t internalX = x * 2u;
                const uint32_t internalY = y * 2u;
                const uint32_t tile =
                    (internalY / frameTileSize_) * tilesX_ +
                    internalX / frameTileSize_;
                if (tile >= tileCursor_.size()) return false;
                tileCursor_[tile] = 1;
                const uint8_t background = backbuffer_[
                    static_cast<size_t>(y) * frame_->pitch + x];
                std::fill_n(
                    refinementColor_.begin() +
                        nextSlot * kAdaptiveRefinementSamples,
                    kAdaptiveRefinementSamples, background);
                if (!refinementWorkingColor_.empty()) {
                    for (uint32_t channel = 0; channel < 3; ++channel) {
                        const uint16_t component =
                            static_cast<uint16_t>(paletteWorkingComponent(
                                background, channel));
                        for (uint32_t sample = 0;
                             sample < kAdaptiveRefinementSamples; ++sample)
                            refinementWorkingColor_[
                                nextSlot * kAdaptiveRefinementSamples * 3u +
                                sample * 3u + channel] =
                                    component;
                    }
                }
                if (!refinementDepth_.empty())
                    std::fill_n(
                        refinementDepth_.begin() +
                            nextSlot * kAdaptiveRefinementSamples,
                        kAdaptiveRefinementSamples, 0.0f);
                grantedWork += cost;
                ++selectedPixels;
                ++nextSlot;
            }
        }

        frameRefinementStats_.frame_id = renderFrameSerial_ + 1u;
        frameRefinementStats_.requested_work = requestedWork;
        frameRefinementStats_.granted_work = grantedWork;
        frameRefinementStats_.work_budget = budget;
        frameRefinementStats_.selected_pixels = selectedPixels;
        frameRefinementStats_.edge_candidate_pixels = edgeCandidates;
        frameRefinementStats_.high_variance_candidate_pixels =
            highVarianceCandidates;
        frameRefinementStats_.budget_saturated =
            requestedWork > grantedWork ? 1u : 0u;
        frameAAStats_.refinement_requested = requestedWork;
        frameAAStats_.refinement_granted = grantedWork;
        return true;
    }

    // Raster-kernel boundary: one worker owns the tile's coverage, depth, and
    // color writes; triangle and point kernels share the immutable setup data.
    void renderTile(uint32_t tile, TileRenderStats* stats) {
        const uint32_t tileSize = frameTileSize_;
        const uint32_t tx = tile % tilesX_;
        const uint32_t ty = tile / tilesX_;
        const int tileMinX = static_cast<int>(tx * tileSize);
        const int tileMinY = static_cast<int>(ty * tileSize);
        const int tileMaxX = std::min(tileMinX + static_cast<int>(tileSize) - 1,
                                      static_cast<int>(width_) - 1);
        const int tileMaxY = std::min(tileMinY + static_cast<int>(tileSize) - 1,
                                      static_cast<int>(height_) - 1);
        for (uint32_t i = tileOffsets_[tile]; i < tileOffsets_[tile + 1]; ++i) {
            const PreparedPrimitive& p = prepared_[refs_[i]];
            if (p.kind == PrimitiveKind::Triangle) {
                const bool fast = (p.texture.flags & kTextureSamplingFast256Repeat) != 0;
                const bool hasSecondary = p.materialOperation ==
                    VK_ENHANCED_PROJECTED_MATERIAL_INDEX_ADD;
                if (activeAAMode_ == VK_ENHANCED_AA_COVERAGE4 ||
                    activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE) {
                    switch (options_.color_space) {
                    case VK_ENHANCED_COLOR_SPACE_COMPATIBILITY:
                        if (hasSecondary)
                            rasterTriangleCoverage4<false,
                                VK_ENHANCED_COLOR_SPACE_COMPATIBILITY, true>(
                                    p, tileMinX, tileMinY,
                                    tileMaxX, tileMaxY, stats);
                        else if (fast)
                            rasterTriangleCoverage4<true,
                                VK_ENHANCED_COLOR_SPACE_COMPATIBILITY, false>(
                                    p, tileMinX, tileMinY,
                                    tileMaxX, tileMaxY, stats);
                        else
                            rasterTriangleCoverage4<false,
                                VK_ENHANCED_COLOR_SPACE_COMPATIBILITY, false>(
                                    p, tileMinX, tileMinY,
                                    tileMaxX, tileMaxY, stats);
                        break;
                    case VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB:
                        if (hasSecondary)
                            rasterTriangleCoverage4<false,
                                VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB, true>(
                                    p, tileMinX, tileMinY,
                                    tileMaxX, tileMaxY, stats);
                        else
                            rasterTriangleCoverage4<false,
                                VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB, false>(
                                    p, tileMinX, tileMinY,
                                    tileMaxX, tileMaxY, stats);
                        break;
                    case VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT:
                        if (hasSecondary)
                            rasterTriangleCoverage4<false,
                                VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT, true>(
                                    p, tileMinX, tileMinY,
                                    tileMaxX, tileMaxY, stats);
                        else
                            rasterTriangleCoverage4<false,
                                VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT, false>(
                                    p, tileMinX, tileMinY,
                                    tileMaxX, tileMaxY, stats);
                        break;
                    default:
                        break;
                    }
                } else switch (options_.color_space) {
                case VK_ENHANCED_COLOR_SPACE_COMPATIBILITY:
                    if (hasSecondary)
                        rasterTriangle<false,
                                       VK_ENHANCED_COLOR_SPACE_COMPATIBILITY,
                                       true>(
                            p, tileMinX, tileMinY, tileMaxX, tileMaxY, stats);
                    else if (fast)
                        rasterTriangle<true,
                                       VK_ENHANCED_COLOR_SPACE_COMPATIBILITY,
                                       false>(
                            p, tileMinX, tileMinY, tileMaxX, tileMaxY, stats);
                    else
                        rasterTriangle<false,
                                       VK_ENHANCED_COLOR_SPACE_COMPATIBILITY,
                                       false>(
                            p, tileMinX, tileMinY, tileMaxX, tileMaxY, stats);
                    break;
                case VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB:
                    if (hasSecondary)
                        rasterTriangle<false,
                                       VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB,
                                       true>(
                            p, tileMinX, tileMinY, tileMaxX, tileMaxY, stats);
                    else
                        rasterTriangle<false,
                                       VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB,
                                       false>(
                            p, tileMinX, tileMinY, tileMaxX, tileMaxY, stats);
                    break;
                case VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT:
                    if (hasSecondary)
                        rasterTriangle<false,
                                       VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT,
                                       true>(
                            p, tileMinX, tileMinY, tileMaxX, tileMaxY, stats);
                    else
                        rasterTriangle<false,
                                       VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT,
                                       false>(
                            p, tileMinX, tileMinY, tileMaxX, tileMaxY, stats);
                    break;
                default:
                    break;
                }
            } else {
                rasterPoint(p, stats);
            }
        }
    }

    void renderAdaptiveRefinementTile(uint32_t tile,
                                      TileRenderStats* stats) {
        if (tile >= tileCursor_.size() || tileCursor_[tile] == 0) return;
        const uint32_t tileSize = frameTileSize_;
        const uint32_t tx = tile % tilesX_;
        const uint32_t ty = tile / tilesX_;
        const int tileMinX = static_cast<int>(tx * tileSize / 2u);
        const int tileMinY = static_cast<int>(ty * tileSize / 2u);
        const int tileMaxX = std::min(
            static_cast<int>((tx * tileSize + tileSize - 1u) / 2u),
            static_cast<int>(frame_->width) - 1);
        const int tileMaxY = std::min(
            static_cast<int>((ty * tileSize + tileSize - 1u) / 2u),
            static_cast<int>(frame_->height) - 1);
        for (uint32_t i = tileOffsets_[tile]; i < tileOffsets_[tile + 1]; ++i) {
            const PreparedPrimitive& p = prepared_[refs_[i]];
            if (p.kind != PrimitiveKind::Triangle) continue;
            const bool fast = (p.texture.flags &
                               kTextureSamplingFast256Repeat) != 0;
            const bool hasSecondary = p.materialOperation ==
                VK_ENHANCED_PROJECTED_MATERIAL_INDEX_ADD;
            switch (options_.color_space) {
            case VK_ENHANCED_COLOR_SPACE_COMPATIBILITY:
                if (hasSecondary)
                    rasterTriangleAdaptiveRefinement<false,
                        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY, true>(
                            p, tileMinX, tileMinY, tileMaxX, tileMaxY, stats);
                else if (fast)
                    rasterTriangleAdaptiveRefinement<true,
                        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY, false>(
                            p, tileMinX, tileMinY, tileMaxX, tileMaxY, stats);
                else
                    rasterTriangleAdaptiveRefinement<false,
                        VK_ENHANCED_COLOR_SPACE_COMPATIBILITY, false>(
                            p, tileMinX, tileMinY, tileMaxX, tileMaxY, stats);
                break;
            case VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB:
                rasterTriangleAdaptiveRefinement<false,
                    VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB, false>(
                        p, tileMinX, tileMinY, tileMaxX, tileMaxY, stats);
                break;
            case VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT:
                rasterTriangleAdaptiveRefinement<false,
                    VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT, false>(
                        p, tileMinX, tileMinY, tileMaxX, tileMaxY, stats);
                break;
            default:
                break;
            }
        }
    }

    template<bool FastTexture, uint32_t ColorSpace, bool HasSecondary>
    void rasterTriangleAdaptiveRefinement(
        const PreparedPrimitive& p, int tileMinX, int tileMinY,
        int tileMaxX, int tileMaxY, TileRenderStats* stats) {
        TriangleRasterSetup localSetup;
        const TriangleRasterSetup* setupPointer = nullptr;
        if (!getTriangleRasterSetup(p, localSetup, setupPointer)) return;
        const TriangleRasterSetup& setup = *setupPointer;
        const ScreenVertex& v0 = p.vertex[0];
        const ScreenVertex& v1 = p.vertex[1];
        const ScreenVertex& v2 = p.vertex[2];
        const int minX = std::max(tileMinX, p.minX / 2);
        const int maxX = std::min(tileMaxX, p.maxX / 2);
        const int minY = std::max(tileMinY, p.minY / 2);
        const int maxY = std::min(tileMaxY, p.maxY / 2);
        if (minX > maxX || minY > maxY) return;
        const uint32_t lightingTileIndex =
            (static_cast<uint32_t>(tileMinY) * 2u / frameTileSize_) *
                tilesX_ +
            static_cast<uint32_t>(tileMinX) * 2u / frameTileSize_;
        if (setup.area <= 0) return;
        const double inverseArea = setup.inverseArea;
        const auto covered = [topLeftMask = setup.topLeftMask](
            int64_t e0, int64_t e1, int64_t e2) {
            return (e0 > 0 || (e0 == 0 && (topLeftMask & 1u))) &&
                   (e1 > 0 || (e1 == 0 && (topLeftMask & 2u))) &&
                   (e2 > 0 || (e2 == 0 && (topLeftMask & 4u)));
        };
        const TriangleAttributePlaneGradients& planes =
            setup.attributeGradients;
        const double dqdx = planes.reciprocalDepthDx;
        const double dqdy = planes.reciprocalDepthDy;
        const double duOverQdx = planes.uOverDepthDx;
        const double duOverQdy = planes.uOverDepthDy;
        const double dvOverQdx = planes.vOverDepthDx;
        const double dvOverQdy = planes.vOverDepthDy;
        double du1OverQdx = 0.0;
        double du1OverQdy = 0.0;
        double dv1OverQdx = 0.0;
        double dv1OverQdy = 0.0;
        if constexpr (HasSecondary) {
            du1OverQdx = planes.u1OverDepthDx;
            du1OverQdy = planes.u1OverDepthDy;
            dv1OverQdx = planes.v1OverDepthDx;
            dv1OverQdy = planes.v1OverDepthDy;
        }
        const double inverseWidth = setup.inverseTextureWidth;
        const double inverseHeight = setup.inverseTextureHeight;
        const auto shadeSample = [&](double q, double uOverQ,
                                     double vOverQ, double u1OverQ,
                                     double v1OverQ, size_t hdrSample,
                                     int64_t edge0, int64_t edge1,
                                     int64_t edge2,
                                     uint16_t* workingOutput,
                                     TileRenderStats* sampleStats) -> uint8_t {
            if (!(q > 0.0) || !std::isfinite(q)) return 0;
            PerspectiveUv footprint{};
            const bool hasFootprint = recoverPerspectiveUv(
                q, uOverQ, vOverQ,
                dqdx * rasterScale_, dqdy * rasterScale_,
                duOverQdx * rasterScale_, duOverQdy * rasterScale_,
                dvOverQdx * rasterScale_, dvOverQdy * rasterScale_,
                footprint);
            const double u = hasFootprint ? footprint.u : uOverQ / q;
            const double v = hasFootprint ? footprint.v : vOverQ / q;
            if (lightingFrameActive_ &&
                p.lightingAttributeIndex != kNoLightingInput) {
                uint16_t textureLinearQ16[3]{};
                uint8_t basePaletteIndex = 0;
                sampleLightingAlbedo<HasSecondary>(
                    p, u, v, u1OverQ / q, v1OverQ / q, inverseWidth,
                    inverseHeight, sampleStats,
                    hasFootprint ? &footprint : nullptr, textureLinearQ16,
                    p3IndexedBaseLightingActive() && HasSecondary
                        ? &basePaletteIndex : nullptr);
                const uint8_t lightingResult = storeLightingSample(
                    p, lightingTileIndex,
                    std::numeric_limits<size_t>::max(), q, edge0, edge1,
                    edge2, inverseArea,
                    textureLinearQ16, refinementHdrSamples_[hdrSample],
                    workingOutput, sampleStats);
                return p3IndexedBaseLightingActive() && HasSecondary
                    ? basePaletteIndex : lightingResult;
            }
            if (lightingFrameActive_)
                refinementHdrSamples_[hdrSample].generation = 0;
            if constexpr (HasSecondary) {
                const uint8_t first = sampleIndexedNearestRaw(
                    p.texture, u, v, sampleStats);
                const uint8_t second = sampleIndexedNearestRaw(
                    p.secondaryTexture, u1OverQ / q, v1OverQ / q,
                    sampleStats);
                const uint8_t index = static_cast<uint8_t>(
                    static_cast<uint32_t>(first) +
                    static_cast<uint32_t>(second));
                storePaletteIndexColor<ColorSpace>(index, workingOutput);
                return index;
            } else if constexpr (FastTexture &&
                         ColorSpace == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY) {
                return sampleColor256(p.texture.pixels, u, v, p.shade,
                                      p.texture.filter, sampleStats,
                                      workingOutput);
            } else {
                MipLodSelection lod{};
                const MipLodSelection* selectedLod = nullptr;
                TextureFootprint textureFootprint{};
                const TextureFootprint* selectedFootprint = nullptr;
                const bool hasMips =
                    (p.generatedMips && !p.generatedMips->levels.empty()) ||
                    p.authoredMipCount > 0;
                if (hasFootprint && hasMips) {
                    if (p.texture.filter == kTextureFilterTrilinear) {
                        const uint32_t maxLevel = p.generatedMips
                            ? static_cast<uint32_t>(p.generatedMips->levels.size())
                            : p.authoredMipCount;
                        lod = selectTrilinearMipLevels(footprint, maxLevel);
                        if (lod.valid) selectedLod = &lod;
                    } else if (p.texture.filter == kTextureFilterAnisotropic ||
                               p.texture.filter == kTextureFilterEwa) {
                        textureFootprint = analyzeTextureFootprint(footprint);
                        if (textureFootprint.valid)
                            selectedFootprint = &textureFootprint;
                    }
                }
                return sampleColorGeneric<ColorSpace>(
                    p.texture, u, v, p.shade, inverseWidth, inverseHeight,
                    sampleStats, p.generatedMips, p.authoredMips,
                    p.authoredMipCount,
                    hasFootprint ? &footprint : nullptr,
                    selectedLod, selectedFootprint, workingOutput);
            }
        };

        for (int y = minY; y <= maxY; ++y) {
            for (int x = minX; x <= maxX; ++x) {
                const size_t logicalPixel =
                    static_cast<size_t>(y) * frame_->width + x;
                const uint32_t encodedSlot =
                    adaptiveCandidateMap_[logicalPixel];
                if (encodedSlot == 0) continue;
                const size_t slotBase =
                    static_cast<size_t>(encodedSlot - 1u) *
                    kAdaptiveRefinementSamples;
                bool pixelShaded = false;
                for (uint32_t sy = 0; sy < kAdaptiveRefinementGrid; ++sy) {
                    for (uint32_t sx = 0; sx < kAdaptiveRefinementGrid; ++sx) {
                        const uint32_t sampleIndex =
                            sy * kAdaptiveRefinementGrid + sx;
                        const int64_t px = static_cast<int64_t>(x) * 512 +
                            static_cast<int64_t>(sx * 2u + 1u) *
                                (256u / kAdaptiveRefinementGrid);
                        const int64_t py = static_cast<int64_t>(y) * 512 +
                            static_cast<int64_t>(sy * 2u + 1u) *
                                (256u / kAdaptiveRefinementGrid);
                        const int64_t e0 = preparedEdgeAtFixedPoint(p.vertex, setup, 0, px, py);
                        const int64_t e1 = preparedEdgeAtFixedPoint(p.vertex, setup, 1, px, py);
                        const int64_t e2 = preparedEdgeAtFixedPoint(p.vertex, setup, 2, px, py);
                        if (stats) ++stats->coverageTests;
                        if (!covered(e0, e1, e2)) continue;
                        if (stats) ++stats->coveredSamples;
                        const double w0 = e0 * inverseArea;
                        const double w1 = e1 * inverseArea;
                        const double w2 = 1.0 - w0 - w1;
                        const double q = w0 * v0.invDepth +
                                         w1 * v1.invDepth +
                                         w2 * v2.invDepth;
                        const float depthValue = static_cast<float>(q);
                        const size_t sample = slotBase + sampleIndex;
                        if (!(q > 0.0) || (p.depthTest && options_.zbuffer &&
                            depthValue <= refinementDepth_[sample]))
                            continue;
                        if (p.depthTest && options_.zbuffer)
                            refinementDepth_[sample] = depthValue;
                        const double uOverQ = w0 * v0.uOverDepth +
                            w1 * v1.uOverDepth + w2 * v2.uOverDepth;
                        const double vOverQ = w0 * v0.vOverDepth +
                            w1 * v1.vOverDepth + w2 * v2.vOverDepth;
                        double u1OverQ = 0.0, v1OverQ = 0.0;
                        if constexpr (HasSecondary) {
                            u1OverQ = w0 * v0.u1OverDepth +
                                w1 * v1.u1OverDepth + w2 * v2.u1OverDepth;
                            v1OverQ = w0 * v0.v1OverDepth +
                                w1 * v1.v1OverDepth + w2 * v2.v1OverDepth;
                        }
                        uint16_t* workingOutput = refinementWorkingColor_.empty()
                            ? nullptr
                            : refinementWorkingColor_.data() + sample * 3u;
                        const auto shadeOperation = [&]() {
                            return shadeSample(q, uOverQ, vOverQ,
                                u1OverQ, v1OverQ, sample, e0, e1, e2,
                                workingOutput, stats);
                        };
                        uint8_t color = 0;
                        if (!stats) {
                            color = shadeOperation();
                        } else {
                            const uint64_t ordinal =
                                stats->materialShadingCalls++;
                            if ((ordinal & kMaterialTimingSampleMask) == 0) {
                                const auto shadeStart = RendererClock::now();
                                color = shadeOperation();
                                stats->materialShadingSampledNanoseconds +=
                                    elapsedNanoseconds(shadeStart,
                                                       RendererClock::now());
                                ++stats->materialShadingTimedCalls;
                            } else {
                                color = shadeOperation();
                            }
                            ++stats->shadedSamples;
                        }
                        refinementColor_[sample] = color;
                        pixelShaded = true;
                    }
                }
                if (stats && pixelShaded) ++stats->shadedPixels;
            }
        }
    }

    void rasterPoint(const PreparedPrimitive& p, TileRenderStats* stats) {
        const float pointDepth = static_cast<float>(p.pointInvDepth);
        if (activeAAMode_ == VK_ENHANCED_AA_COVERAGE4 ||
            activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE) {
            const int groupX = p.minX & ~1;
            const int groupY = p.minY & ~1;
            const size_t logicalPixel =
                static_cast<size_t>(groupY / 2) * frame_->width + groupX / 2;
            const Command& command = commands_[p.exactCommand];
            const uint8_t index = paletteQuantizer_.shadeMap()[p.shade][
                static_cast<uint8_t>(command.pointColor)];
            uint16_t workingSample[3]{};
            if (!workingColor_.empty()) {
                double rgb[3]{};
                const double factor = 0.25 + 0.75 * p.shade / 15.0;
                for (uint32_t channel = 0; channel < 3; ++channel)
                    rgb[channel] = paletteWorkingComponent(
                        static_cast<uint8_t>(command.pointColor), channel) * factor;
                switch (options_.color_space) {
                case VK_ENHANCED_COLOR_SPACE_COMPATIBILITY:
                    storeWorkingSample<VK_ENHANCED_COLOR_SPACE_COMPATIBILITY>(
                        rgb, workingSample);
                    break;
                case VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB:
                    storeWorkingSample<VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB>(
                        rgb, workingSample);
                    break;
                case VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT:
                    storeWorkingSample<VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT>(
                        rgb, workingSample);
                    break;
                default:
                    break;
                }
            }
            uint8_t visibleMask = 0;
            for (int sy = 0; sy < 2; ++sy) {
                for (int sx = 0; sx < 2; ++sx) {
                    const uint32_t sampleIndex =
                        static_cast<uint32_t>(sy * 2 + sx);
                    const size_t pixel =
                        static_cast<size_t>(groupY + sy) * pitch_ +
                        groupX + sx;
                    if (options_.zbuffer && pointDepth <= depth_[pixel])
                        continue;
                    visibleMask |= static_cast<uint8_t>(1u << sampleIndex);
                    if (options_.zbuffer)
                        depth_[pixel] = pointDepth;
                    color_[pixel] = index;
                    if (lightingFrameActive_)
                        lightingHdrSamples_[pixel].generation = 0;
                    if (!workingColor_.empty())
                        std::copy_n(workingSample, 3,
                            workingColor_.data() + pixel * 3u);
                }
            }
            if (stats) {
                stats->coverageTests += 4;
                stats->coveredSamples += 4;
                stats->coveredPixels += visibleMask != 0;
                stats->shadedSamples += visibleMask != 0;
                stats->shadedPixels += visibleMask != 0;
            }
            if (visibleMask != 0 &&
                (statsEnabled_ ||
                 activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE) &&
                !coveragePixelFlags_.empty())
                coveragePixelFlags_[logicalPixel] |= visibleMask;
            return;
        }
        const size_t pixel = static_cast<size_t>(p.minY) * pitch_ + p.minX;
        if (stats) ++stats->coveredSamples;
        if (options_.zbuffer) {
            if (pointDepth <= depth_[pixel]) return;
            depth_[pixel] = pointDepth;
        }
        if (stats) ++stats->shadedSamples;
        const Command& command = commands_[p.exactCommand];
        color_[pixel] = paletteQuantizer_.shadeMap()[p.shade][static_cast<uint8_t>(command.pointColor)];
        if (lightingFrameActive_)
            lightingHdrSamples_[pixel].generation = 0;
        if (!workingColor_.empty()) {
            double rgb[3]{};
            const double factor = 0.25 + 0.75 * p.shade / 15.0;
            for (uint32_t channel = 0; channel < 3; ++channel)
                rgb[channel] = paletteWorkingComponent(
                    static_cast<uint8_t>(command.pointColor), channel) * factor;
            uint16_t* workingOutput = workingColor_.data() + pixel * 3u;
            switch (options_.color_space) {
            case VK_ENHANCED_COLOR_SPACE_COMPATIBILITY:
                storeWorkingSample<VK_ENHANCED_COLOR_SPACE_COMPATIBILITY>(
                    rgb, workingOutput);
                break;
            case VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB:
                storeWorkingSample<VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB>(
                    rgb, workingOutput);
                break;
            case VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT:
                storeWorkingSample<VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT>(
                    rgb, workingOutput);
                break;
            default:
                break;
            }
        }
    }

    // Sampler boundary: wrap, filter, mip, palette, and material-specific
    // operations are specialized here without changing their scene contract.
    static double normalizeCoordinate(double coordinate, uint32_t extent,
                                     double inverseExtent,
                                     uint32_t wrapMode) {
        if (wrapMode == VK_ENHANCED_WRAP_REPEAT) {
            coordinate -= std::floor(coordinate * inverseExtent) * extent;
            return coordinate;
        }
        return std::clamp(coordinate, 0.0, static_cast<double>(extent - 1));
    }

    static uint8_t transformIndex(uint8_t index,
                                  const TextureSamplingState& texture) {
        if (!(texture.flags & kTextureSamplingIndexOffset))
            return index;
        return static_cast<uint8_t>(static_cast<uint32_t>(index) +
                                    static_cast<uint32_t>(texture.indexOffset));
    }

    uint8_t sampleIndexedNearestRaw(const TextureSamplingState& texture,
                                    double u, double v,
                                    TileRenderStats* stats) const {
        if (!texture.pixels || texture.width == 0 || texture.height == 0)
            return 0;
        u = normalizeCoordinate(u, texture.width,
                                1.0 / texture.width, texture.wrapU);
        v = normalizeCoordinate(v, texture.height,
                                1.0 / texture.height, texture.wrapV);
        const uint32_t x = static_cast<uint32_t>(std::floor(u));
        const uint32_t y = static_cast<uint32_t>(std::floor(v));
        if (stats) {
            ++stats->nearestSamples;
            ++stats->indexedTexelReads;
        }
        uint8_t index = texture.pixels[
            static_cast<size_t>(y) * texture.rowStride + x];
        return (texture.flags & kTextureSamplingIndexOffset)
            ? transformIndex(index, texture) : index;
    }

    template<uint32_t ColorSpace>
    void storePaletteIndexColor(uint8_t index,
                                uint16_t* workingOutput) const {
        if (!workingOutput) return;
        double rgb[3]{};
        for (uint32_t channel = 0; channel < 3; ++channel)
            rgb[channel] = paletteWorkingComponentFor<ColorSpace>(index, channel);
        storeWorkingSample<ColorSpace>(rgb, workingOutput);
    }

    template<bool HasSecondary>
    void sampleLightingAlbedo(
        const PreparedPrimitive& primitive, double u, double v,
        double secondaryU, double secondaryV, double inverseWidth,
        double inverseHeight, TileRenderStats* stats,
        const PerspectiveUv* footprint, uint16_t output[3],
        uint8_t* basePaletteIndexOutput = nullptr) const {
        if constexpr (HasSecondary) {
            const uint8_t primaryIndex = sampleIndexedNearestRaw(
                primitive.texture, u, v, stats);
            const uint8_t secondaryIndex = sampleIndexedNearestRaw(
                primitive.secondaryTexture, secondaryU, secondaryV, stats);
            const uint8_t combinedIndex = static_cast<uint8_t>(
                static_cast<uint32_t>(primaryIndex) + secondaryIndex);
            if (basePaletteIndexOutput)
                *basePaletteIndexOutput = combinedIndex;
            storePaletteIndexColor<
                VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT>(combinedIndex, output);
        } else {
            sampleColorGeneric<VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT>(
                primitive.texture, u, v, 15, inverseWidth, inverseHeight,
                stats, primitive.generatedMips, primitive.authoredMips,
                primitive.authoredMipCount, footprint, nullptr, nullptr,
                output);
        }
    }

    uint8_t sampleColor256(const uint8_t* pixels, double u, double v,
                           uint8_t shade, uint32_t filter,
                           TileRenderStats* stats,
                           uint16_t* workingOutput = nullptr) const {
        u -= std::floor(u / 256.0) * 256.0;
        v -= std::floor(v / 256.0) * 256.0;
        if (filter == VK_ENHANCED_FILTER_NEAREST) {
            const uint32_t x = static_cast<uint32_t>(std::floor(u)) & 255u;
            const uint32_t y = static_cast<uint32_t>(std::floor(v)) & 255u;
            if (stats) {
                ++stats->nearestSamples;
                ++stats->indexedTexelReads;
            }
            const uint8_t index = pixels[y * 256u + x];
            if (workingOutput) {
                double rgb[3]{};
                const double factor = 0.25 + 0.75 * shade / 15.0;
                for (uint32_t channel = 0; channel < 3; ++channel)
                    rgb[channel] = paletteQuantizer_.paletteRgb6()[index * 3u + channel] * factor;
                storeWorkingSample<VK_ENHANCED_COLOR_SPACE_COMPATIBILITY>(
                    rgb, workingOutput);
            }
            return paletteQuantizer_.shadeMap()[shade][index];
        }

        const uint32_t x0 = static_cast<uint32_t>(std::floor(u)) & 255u;
        const uint32_t y0 = static_cast<uint32_t>(std::floor(v)) & 255u;
        const uint32_t x1 = (x0 + 1) & 255u;
        const uint32_t y1 = (y0 + 1) & 255u;
        const double fx = u - std::floor(u);
        const double fy = v - std::floor(v);
        const uint8_t i00 = pixels[y0 * 256u + x0];
        const uint8_t i10 = pixels[y0 * 256u + x1];
        const uint8_t i01 = pixels[y1 * 256u + x0];
        const uint8_t i11 = pixels[y1 * 256u + x1];
        if (stats) {
            ++stats->bilinearSamples;
            stats->indexedTexelReads += 4;
        }
        double rgb[3]{};
        for (int c = 0; c < 3; ++c) {
            const double c00 = paletteQuantizer_.paletteRgb6()[i00 * 3 + c];
            const double c10 = paletteQuantizer_.paletteRgb6()[i10 * 3 + c];
            const double c01 = paletteQuantizer_.paletteRgb6()[i01 * 3 + c];
            const double c11 = paletteQuantizer_.paletteRgb6()[i11 * 3 + c];
            const double top = c00 + (c10 - c00) * fx;
            const double bottom = c01 + (c11 - c01) * fx;
            const double factor = 0.25 + 0.75 * shade / 15.0;
            rgb[c] = (top + (bottom - top) * fy) * factor;
        }
        storeWorkingSample<VK_ENHANCED_COLOR_SPACE_COMPATIBILITY>(
            rgb, workingOutput);
        return colorCubeLookupCompatibility(
            static_cast<uint8_t>(std::clamp(std::lround(rgb[0]), 0l, 255l)),
            static_cast<uint8_t>(std::clamp(std::lround(rgb[1]), 0l, 255l)),
            static_cast<uint8_t>(std::clamp(std::lround(rgb[2]), 0l, 255l)));
    }

    template<uint32_t ColorSpace>
    void sampleMipLevel(const TextureSamplingState& texture,
                        const GeneratedMipChain* mipChain,
                        const VoodkaEnhancedMipLevelV1* authoredMips,
                        uint32_t authoredMipCount,
                        uint32_t levelIndex, double u, double v,
                        double inverseWidth, double inverseHeight,
                        double rgb[3]) const {
        const bool baseLevel = levelIndex == 0;
        const bool generated = !baseLevel && mipChain;
        const GeneratedMipLevel* generatedMip = generated
            ? &mipChain->levels[levelIndex - 1] : nullptr;
        const VoodkaEnhancedMipLevelV1* authoredMip =
            !baseLevel && !generated && levelIndex <= authoredMipCount
                ? &authoredMips[levelIndex - 1] : nullptr;
        const uint32_t width = baseLevel ? texture.width
            : generated ? generatedMip->width : authoredMip->width;
        const uint32_t height = baseLevel ? texture.height
            : generated ? generatedMip->height : authoredMip->height;
        double levelU = u;
        double levelV = v;
        if (!baseLevel) {
            // Texel coordinates use integer centers. Align those centers to
            // the normalized extent of the mip level before filtering.
            levelU = (u + 0.5) * (width * inverseWidth) - 0.5;
            levelV = (v + 0.5) * (height * inverseHeight) - 0.5;
            if (texture.wrapU == VK_ENHANCED_WRAP_REPEAT) {
                if (levelU < 0.0) levelU += width;
                else if (levelU >= width) levelU -= width;
            } else {
                levelU = std::clamp(levelU, 0.0, static_cast<double>(width - 1));
            }
            if (texture.wrapV == VK_ENHANCED_WRAP_REPEAT) {
                if (levelV < 0.0) levelV += height;
                else if (levelV >= height) levelV -= height;
            } else {
                levelV = std::clamp(levelV, 0.0, static_cast<double>(height - 1));
            }
        }

        const double floorU = std::floor(levelU);
        const double floorV = std::floor(levelV);
        const uint32_t x0 = static_cast<uint32_t>(floorU);
        const uint32_t y0 = static_cast<uint32_t>(floorV);
        const uint32_t x1 = texture.wrapU == VK_ENHANCED_WRAP_REPEAT
            ? (x0 + 1 < width ? x0 + 1 : 0)
            : std::min(x0 + 1, width - 1);
        const uint32_t y1 = texture.wrapV == VK_ENHANCED_WRAP_REPEAT
            ? (y0 + 1 < height ? y0 + 1 : 0)
            : std::min(y0 + 1, height - 1);
        const double fx = levelU - floorU;
        const double fy = levelV - floorV;
        const size_t offsets[4] = {
            static_cast<size_t>(y0) * width + x0,
            static_cast<size_t>(y0) * width + x1,
            static_cast<size_t>(y1) * width + x0,
            static_cast<size_t>(y1) * width + x1,
        };
        uint8_t indexSamples[4]{};
        const bool indexedLevel = baseLevel ||
            (authoredMip && authoredMip->format == VK_ENHANCED_TEXEL_INDEX8);
        const uint32_t sourceX[4]{x0, x1, x0, x1};
        const uint32_t sourceY[4]{y0, y0, y1, y1};
        if (indexedLevel) {
            const uint8_t* source = baseLevel ? texture.pixels : authoredMip->pixels;
            const uint32_t sourceStride = baseLevel
                ? texture.rowStride : authoredMip->row_stride;
            indexSamples[0] = source[
                static_cast<size_t>(y0) * sourceStride + x0];
            indexSamples[1] = source[static_cast<size_t>(y0) * sourceStride + x1];
            indexSamples[2] = source[static_cast<size_t>(y1) * sourceStride + x0];
            indexSamples[3] = source[static_cast<size_t>(y1) * sourceStride + x1];
            if (texture.flags & kTextureSamplingIndexOffset) {
                for (uint8_t& index : indexSamples)
                    index = transformIndex(index, texture);
            }
        }

        const auto loadComponent = [&](uint32_t tap, uint32_t channel) {
            if (indexedLevel)
                return static_cast<double>(paletteWorkingComponentFor<ColorSpace>(
                    indexSamples[tap], channel));
            if (generated) {
                const size_t component = offsets[tap] * 3u + channel;
                if constexpr (ColorSpace == VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT)
                    return static_cast<double>(generatedMip->linearQ16[component]);
                else
                    return static_cast<double>(generatedMip->rgb8[component]);
            }
            const uint8_t encoded = authoredMip->pixels[
                static_cast<size_t>(sourceY[tap]) * authoredMip->row_stride +
                static_cast<size_t>(sourceX[tap]) * 3u + channel];
            if constexpr (ColorSpace == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY)
                return static_cast<double>(
                    (static_cast<uint32_t>(encoded) * 63u + 127u) / 255u);
            else if constexpr (ColorSpace == VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB)
                return static_cast<double>(encoded);
            else
                return static_cast<double>(srgbToLinearQ16()[encoded]);
        };
        if (filterKernels_ && filterKernels_->backend !=
                                  VK_ENHANCED_SIMD_BACKEND_SCALAR) {
            double taps[4][4]{};
            for (uint32_t tap = 0; tap < 4; ++tap)
                for (uint32_t channel = 0; channel < 3; ++channel)
                    taps[tap][channel] = loadComponent(tap, channel);
            double filtered[4]{};
            filterBilinear(filterKernels_, taps, fx, fy, filtered);
            std::copy_n(filtered, 3, rgb);
        } else {
            for (uint32_t channel = 0; channel < 3; ++channel) {
                double components[4]{};
                for (uint32_t tap = 0; tap < 4; ++tap)
                    components[tap] = loadComponent(tap, channel);
                const double top = components[0] +
                    (components[1] - components[0]) * fx;
                const double bottom = components[2] +
                    (components[3] - components[2]) * fx;
                rgb[channel] = top + (bottom - top) * fy;
            }
        }
    }

    template<uint32_t ColorSpace>
    void sampleMipTexelWorking(const TextureSamplingState& texture,
                               const GeneratedMipChain* mipChain,
                               const VoodkaEnhancedMipLevelV1* authoredMips,
                               uint32_t authoredMipCount,
                               uint32_t levelIndex, uint32_t x, uint32_t y,
                               double rgb[3]) const {
        const bool baseLevel = levelIndex == 0;
        const bool generated = !baseLevel && mipChain;
        const GeneratedMipLevel* generatedMip = generated
            ? &mipChain->levels[levelIndex - 1] : nullptr;
        const VoodkaEnhancedMipLevelV1* authoredMip =
            !baseLevel && !generated && levelIndex <= authoredMipCount
                ? &authoredMips[levelIndex - 1] : nullptr;
        if (baseLevel || (authoredMip &&
                          authoredMip->format == VK_ENHANCED_TEXEL_INDEX8)) {
            const uint8_t* source = baseLevel ? texture.pixels
                                               : authoredMip->pixels;
            const uint32_t stride = baseLevel ? texture.rowStride
                                               : authoredMip->row_stride;
            uint8_t index = source[static_cast<size_t>(y) * stride + x];
            if (texture.flags & kTextureSamplingIndexOffset)
                index = transformIndex(index, texture);
            for (uint32_t channel = 0; channel < 3; ++channel)
                rgb[channel] = paletteWorkingComponentFor<ColorSpace>(
                    index, channel);
            return;
        }

        if (generated) {
            const size_t component =
                (static_cast<size_t>(y) * generatedMip->width + x) * 3u;
            for (uint32_t channel = 0; channel < 3; ++channel) {
                if constexpr (ColorSpace == VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT)
                    rgb[channel] = generatedMip->linearQ16[component + channel];
                else
                    rgb[channel] = generatedMip->rgb8[component + channel];
            }
            return;
        }

        const size_t component = static_cast<size_t>(y) * authoredMip->row_stride +
                                 static_cast<size_t>(x) * 3u;
        for (uint32_t channel = 0; channel < 3; ++channel) {
            const uint8_t encoded = authoredMip->pixels[component + channel];
            if constexpr (ColorSpace == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY)
                rgb[channel] = (static_cast<uint32_t>(encoded) * 63u + 127u) / 255u;
            else if constexpr (ColorSpace == VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB)
                rgb[channel] = encoded;
            else
                rgb[channel] = srgbToLinearQ16()[encoded];
        }
    }

    template<uint32_t ColorSpace>
    void sampleMipFilteredWorking(const TextureSamplingState& texture,
                                  const GeneratedMipChain* mipChain,
                                  const VoodkaEnhancedMipLevelV1* authoredMips,
                                  uint32_t authoredMipCount,
                                  const MipLodSelection& lod,
                                  double u, double v,
                                  double inverseWidth, double inverseHeight,
                                  double rgb[3]) const {
        u = normalizeCoordinate(u, texture.width, inverseWidth, texture.wrapU);
        v = normalizeCoordinate(v, texture.height, inverseHeight, texture.wrapV);
        double lowerRgb[4]{};
        double upperRgb[4]{};
        sampleMipLevel<ColorSpace>(
            texture, mipChain, authoredMips, authoredMipCount,
            lod.lowerLevel, u, v, inverseWidth, inverseHeight, lowerRgb);
        if (lod.upperLevel == lod.lowerLevel) {
            std::copy_n(lowerRgb, 3, upperRgb);
        } else {
            sampleMipLevel<ColorSpace>(
                texture, mipChain, authoredMips, authoredMipCount,
                lod.upperLevel, u, v, inverseWidth, inverseHeight, upperRgb);
        }
        const double inverseWeightScale =
            1.0 / static_cast<double>(kTrilinearLodWeightScale);
        const double lowerWeight = kTrilinearLodWeightScale - lod.weightQ12;
        if (filterKernels_ && filterKernels_->backend !=
                                  VK_ENHANCED_SIMD_BACKEND_SCALAR) {
            double filtered[4]{};
            filterTrilinear(filterKernels_,
                lowerRgb, upperRgb, lowerWeight, lod.weightQ12,
                inverseWeightScale, filtered);
            std::copy_n(filtered, 3, rgb);
        } else {
            for (uint32_t channel = 0; channel < 3; ++channel)
                rgb[channel] = (lowerRgb[channel] * lowerWeight +
                                upperRgb[channel] * lod.weightQ12) *
                               inverseWeightScale;
        }
    }

    template<uint32_t ColorSpace>
    uint8_t shadeAndQuantizeWorkingColor(double rgb[3], uint8_t shade,
                                         uint16_t* workingOutput = nullptr) const {
        const double shadeFactor = 0.25 + 0.75 * shade / 15.0;
        if (filterKernels_ && filterKernels_->backend !=
                                  VK_ENHANCED_SIMD_BACKEND_SCALAR) {
            double color[4]{rgb[0], rgb[1], rgb[2], 0.0};
            filterScale(filterKernels_, color, shadeFactor);
            std::copy_n(color, 3, rgb);
        } else {
            for (uint32_t channel = 0; channel < 3; ++channel)
                rgb[channel] *= shadeFactor;
        }
        storeWorkingSample<ColorSpace>(rgb, workingOutput);
        if constexpr (ColorSpace == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY) {
            return colorCubeLookupCompatibility(
                static_cast<uint8_t>(std::clamp(std::lround(rgb[0]), 0l, 255l)),
                static_cast<uint8_t>(std::clamp(std::lround(rgb[1]), 0l, 255l)),
                static_cast<uint8_t>(std::clamp(std::lround(rgb[2]), 0l, 255l)));
        } else {
            const uint32_t maximum = ColorSpace == VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT
                ? 65535u : 255u;
            const uint32_t r = static_cast<uint32_t>(
                std::clamp(std::lround(rgb[0]), 0l, static_cast<long>(maximum)));
            const uint32_t g = static_cast<uint32_t>(
                std::clamp(std::lround(rgb[1]), 0l, static_cast<long>(maximum)));
            const uint32_t b = static_cast<uint32_t>(
                std::clamp(std::lround(rgb[2]), 0l, static_cast<long>(maximum)));
            if constexpr (ColorSpace == VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB)
                return colorCubeLookupDisplay(r, g, b);
            else
                return colorCubeLookupLinear(r, g, b);
        }
    }

    static bool indexedMipLevel(const GeneratedMipChain* mipChain,
                                const VoodkaEnhancedMipLevelV1* authoredMips,
                                uint32_t level) {
        return level == 0 || (!mipChain &&
            authoredMips[level - 1].format == VK_ENHANCED_TEXEL_INDEX8);
    }

    static void countFilteredSamples(TileRenderStats* stats,
                                     const GeneratedMipChain* mipChain,
                                     const VoodkaEnhancedMipLevelV1* authoredMips,
                                     const MipLodSelection& lod,
                                     uint32_t tapCount) {
        if (!stats) return;
        ++stats->bilinearSamples;
        uint32_t indexedLevels = indexedMipLevel(
            mipChain, authoredMips, lod.lowerLevel) ? 1u : 0u;
        if (lod.upperLevel != lod.lowerLevel && indexedMipLevel(
                mipChain, authoredMips, lod.upperLevel))
            ++indexedLevels;
        stats->indexedTexelReads += static_cast<uint64_t>(tapCount) *
                                    indexedLevels * 4u;
    }

    template<uint32_t ColorSpace>
    uint8_t sampleColorTrilinear(const TextureSamplingState& texture,
                                 const GeneratedMipChain* mipChain,
                                 const VoodkaEnhancedMipLevelV1* authoredMips,
                                 uint32_t authoredMipCount,
                                 const PerspectiveUv& footprint,
                                 const MipLodSelection* selectedLod,
                                 double u, double v, uint8_t shade,
                                 double inverseWidth, double inverseHeight,
                                 TileRenderStats* stats,
                                 uint16_t* workingOutput) const {
        const uint32_t maxLevel = mipChain
            ? static_cast<uint32_t>(mipChain->levels.size())
            : authoredMipCount;
        const MipLodSelection localLod = selectedLod && selectedLod->valid
            ? *selectedLod : selectTrilinearMipLevels(footprint, maxLevel);
        if (!localLod.valid) {
            TextureSamplingState bilinear = texture;
            bilinear.filter = VK_ENHANCED_FILTER_BILINEAR;
            return sampleColorGeneric<ColorSpace>(
                bilinear, u, v, shade, inverseWidth, inverseHeight, stats,
                nullptr, nullptr, 0, nullptr, nullptr, nullptr, workingOutput);
        }
        double rgb[3]{};
        sampleMipFilteredWorking<ColorSpace>(
            texture, mipChain, authoredMips, authoredMipCount, localLod,
            u, v, inverseWidth, inverseHeight, rgb);
        countFilteredSamples(stats, mipChain, authoredMips, localLod, 1);
        return shadeAndQuantizeWorkingColor<ColorSpace>(rgb, shade,
                                                        workingOutput);
    }

    template<uint32_t ColorSpace>
    uint8_t sampleColorAnisotropic(
        const TextureSamplingState& texture, const GeneratedMipChain* mipChain,
        const VoodkaEnhancedMipLevelV1* authoredMips,
        uint32_t authoredMipCount, const PerspectiveUv& footprint,
        const TextureFootprint* selectedFootprint, double u, double v,
        uint8_t shade, double inverseWidth, double inverseHeight,
        TileRenderStats* stats, uint16_t* workingOutput) const {
        const uint32_t maxLevel = mipChain
            ? static_cast<uint32_t>(mipChain->levels.size())
            : authoredMipCount;
        const TextureFootprint localFootprint =
            selectedFootprint && selectedFootprint->valid
                ? *selectedFootprint : analyzeTextureFootprint(footprint);
        if (!localFootprint.valid) {
            TextureSamplingState bilinear = texture;
            bilinear.filter = VK_ENHANCED_FILTER_BILINEAR;
            return sampleColorGeneric<ColorSpace>(
                bilinear, u, v, shade, inverseWidth, inverseHeight, stats,
                nullptr, nullptr, 0, nullptr, nullptr, nullptr, workingOutput);
        }

        const double major = localFootprint.major;
        const double minor = std::max(localFootprint.minor, 1.0);
        const double ratio = std::max(major, 1.0) / minor;
        const double lodMajor = std::log2(std::max(major, 1.0));
        const double lodTwo = std::log2(std::max({minor, major * 0.5, 1.0}));
        const double lodFour = std::log2(std::max({minor, major * 0.25, 1.0}));
        if (texture.anisotropicTapCap <= 1)
            return sampleColorTrilinear<ColorSpace>(
                texture, mipChain, authoredMips, authoredMipCount,
                footprint, nullptr, u, v, shade, inverseWidth,
                inverseHeight, stats, workingOutput);

        std::array<double, 4> positions{};
        uint32_t tapCount = 1;
        double lod = lodMajor;
        if (texture.anisotropicTapCap == 2) {
            if (ratio > kAnisotropicTwoTapStart) {
                tapCount = 2;
                if (ratio < kAnisotropicTwoTapEnd) {
                    const double blend = smoothUnitInterval(
                        (ratio - kAnisotropicTwoTapStart) /
                        (kAnisotropicTwoTapEnd - kAnisotropicTwoTapStart));
                    const double offset = 0.25 * blend;
                    positions[0] = -offset;
                    positions[1] = offset;
                    lod = lodMajor + (lodTwo - lodMajor) * blend;
                } else {
                    positions[0] = -0.25;
                    positions[1] = 0.25;
                    lod = lodTwo;
                }
            }
        } else if (ratio > kAnisotropicTwoTapStart &&
                   ratio < kAnisotropicTwoTapEnd) {
            const double blend = smoothUnitInterval(
                (ratio - kAnisotropicTwoTapStart) /
                (kAnisotropicTwoTapEnd - kAnisotropicTwoTapStart));
            const double offset = 0.25 * blend;
            positions[0] = -offset;
            positions[1] = offset;
            tapCount = 2;
            lod = lodMajor + (lodTwo - lodMajor) * blend;
        } else if (ratio >= kAnisotropicTwoTapEnd &&
                   ratio < kAnisotropicFourTapEnd) {
            const double blend = smoothUnitInterval(
                (ratio - kAnisotropicTwoTapEnd) /
                (kAnisotropicFourTapEnd - kAnisotropicTwoTapEnd));
            constexpr std::array<double, 4> twoTapPositions{
                -0.25, -0.25, 0.25, 0.25};
            constexpr std::array<double, 4> fourTapPositions{
                -0.375, -0.125, 0.125, 0.375};
            for (uint32_t tap = 0; tap < positions.size(); ++tap)
                positions[tap] = twoTapPositions[tap] +
                    (fourTapPositions[tap] - twoTapPositions[tap]) * blend;
            tapCount = 4;
            lod = lodTwo + (lodFour - lodTwo) * blend;
        } else if (ratio >= kAnisotropicFourTapEnd) {
            positions = {-0.375, -0.125, 0.125, 0.375};
            tapCount = 4;
            lod = lodFour;
        }

        const MipLodSelection localLod = selectMipLevelsFromLod(lod, maxLevel);
        if (!localLod.valid) {
            TextureSamplingState bilinear = texture;
            bilinear.filter = VK_ENHANCED_FILTER_BILINEAR;
            return sampleColorGeneric<ColorSpace>(
                bilinear, u, v, shade, inverseWidth, inverseHeight, stats,
                nullptr, nullptr, 0, nullptr, nullptr, nullptr, workingOutput);
        }
        double rgb[3]{};
        for (uint32_t tap = 0; tap < tapCount; ++tap) {
            double sampleRgb[3]{};
            sampleMipFilteredWorking<ColorSpace>(
                texture, mipChain, authoredMips, authoredMipCount, localLod,
                u + localFootprint.majorU * major * positions[tap],
                v + localFootprint.majorV * major * positions[tap],
                inverseWidth, inverseHeight, sampleRgb);
            for (uint32_t channel = 0; channel < 3; ++channel)
                rgb[channel] += sampleRgb[channel] / tapCount;
        }
        countFilteredSamples(stats, mipChain, authoredMips, localLod, tapCount);
        return shadeAndQuantizeWorkingColor<ColorSpace>(rgb, shade,
                                                        workingOutput);
    }

    template<uint32_t ColorSpace>
    uint8_t sampleColorEwa(
        const TextureSamplingState& texture, const GeneratedMipChain* mipChain,
        const VoodkaEnhancedMipLevelV1* authoredMips,
        uint32_t authoredMipCount, const PerspectiveUv& footprint,
        const TextureFootprint* selectedFootprint, double u, double v,
        uint8_t shade, double inverseWidth, double inverseHeight,
        TileRenderStats* stats, uint16_t* workingOutput) const {
        const uint32_t maxLevel = mipChain
            ? static_cast<uint32_t>(mipChain->levels.size())
            : authoredMipCount;
        const auto fallbackToTrilinear = [&] {
            if (stats) ++stats->ewaFallbackSamples;
            return sampleColorTrilinear<ColorSpace>(
                texture, mipChain, authoredMips, authoredMipCount,
                footprint, nullptr, u, v, shade, inverseWidth,
                inverseHeight, stats, workingOutput);
        };

        const TextureFootprint localFootprint =
            selectedFootprint && selectedFootprint->valid
                ? *selectedFootprint : analyzeTextureFootprint(footprint);
        if (!localFootprint.valid || localFootprint.major <= 1.0)
            return fallbackToTrilinear();

        // Choose LOD from the short axis so the EWA ellipse retains the long
        // axis footprint instead of collapsing it into an isotropic mip.
        const double lodValue = std::log2(std::max(localFootprint.minor, 1.0));
        const MipLodSelection lod =
            selectMipLevelsFromLod(lodValue, maxLevel);
        if (!lod.valid) return fallbackToTrilinear();

        struct EwaRegion {
            uint32_t level = 0;
            uint32_t width = 0;
            uint32_t height = 0;
            double centerU = 0.0;
            double centerV = 0.0;
            double coefficientA = 0.0;
            double coefficientB = 0.0;
            double coefficientC = 0.0;
            int64_t minX = 0;
            int64_t maxX = -1;
            int64_t minY = 0;
            int64_t maxY = -1;
            uint64_t candidateCount = 0;
        };
        struct EwaTexelTap {
            uint32_t x;
            uint32_t y;
            uint16_t weight;
            uint8_t region;
        };

        const uint32_t levelIndices[2]{lod.lowerLevel, lod.upperLevel};
        const uint32_t activeLevels = lod.lowerLevel == lod.upperLevel ? 1u : 2u;
        EwaRegion regions[2]{};
        uint64_t candidateCount = 0;
        u = normalizeCoordinate(u, texture.width, inverseWidth, texture.wrapU);
        v = normalizeCoordinate(v, texture.height, inverseHeight, texture.wrapV);
        for (uint32_t regionIndex = 0; regionIndex < activeLevels;
             ++regionIndex) {
            EwaRegion& region = regions[regionIndex];
            region.level = levelIndices[regionIndex];
            const bool baseLevel = region.level == 0;
            const bool generated = !baseLevel && mipChain;
            const GeneratedMipLevel* generatedMip = generated
                ? &mipChain->levels[region.level - 1] : nullptr;
            const VoodkaEnhancedMipLevelV1* authoredMip =
                !baseLevel && !generated && region.level <= authoredMipCount
                    ? &authoredMips[region.level - 1] : nullptr;
            region.width = baseLevel ? texture.width
                : generated ? generatedMip->width : authoredMip->width;
            region.height = baseLevel ? texture.height
                : generated ? generatedMip->height : authoredMip->height;
            const double scaleU = region.width * inverseWidth;
            const double scaleV = region.height * inverseHeight;
            region.centerU = (u + 0.5) * scaleU - 0.5;
            region.centerV = (v + 0.5) * scaleV - 0.5;
            region.centerU = normalizeCoordinate(
                region.centerU, region.width, 1.0 / region.width,
                texture.wrapU);
            region.centerV = normalizeCoordinate(
                region.centerV, region.height, 1.0 / region.height,
                texture.wrapV);

            PerspectiveUv levelFootprint = footprint;
            levelFootprint.dudx *= scaleU;
            levelFootprint.dudy *= scaleU;
            levelFootprint.dvdx *= scaleV;
            levelFootprint.dvdy *= scaleV;
            const TextureFootprint ellipse =
                analyzeTextureFootprint(levelFootprint);
            if (!ellipse.valid) return fallbackToTrilinear();

            // The one-texel reconstruction support accounts for the source
            // texel footprint and guarantees coverage for every sample phase.
            const double radiusMajor = std::max(1.0, ellipse.major * 0.5);
            const double radiusMinor = std::max(1.0, ellipse.minor * 0.5);
            const double inverseMajorSquared = 1.0 / (radiusMajor * radiusMajor);
            const double inverseMinorSquared = 1.0 / (radiusMinor * radiusMinor);
            const double majorU = ellipse.majorU;
            const double majorV = ellipse.majorV;
            region.coefficientA = majorU * majorU * inverseMajorSquared +
                                  majorV * majorV * inverseMinorSquared;
            region.coefficientB = majorU * majorV *
                (inverseMajorSquared - inverseMinorSquared);
            region.coefficientC = majorV * majorV * inverseMajorSquared +
                                  majorU * majorU * inverseMinorSquared;
            const double extentU = std::hypot(
                majorU * radiusMajor, majorV * radiusMinor);
            const double extentV = std::hypot(
                majorV * radiusMajor, majorU * radiusMinor);
            if (!std::isfinite(extentU) || !std::isfinite(extentV) ||
                extentU > kEwaMaximumCandidates ||
                extentV > kEwaMaximumCandidates)
                return fallbackToTrilinear();

            const double minX = std::ceil(region.centerU - extentU);
            const double maxX = std::floor(region.centerU + extentU);
            const double minY = std::ceil(region.centerV - extentV);
            const double maxY = std::floor(region.centerV + extentV);
            if (!std::isfinite(minX) || !std::isfinite(maxX) ||
                !std::isfinite(minY) || !std::isfinite(maxY) ||
                maxX < minX || maxY < minY)
                return fallbackToTrilinear();
            region.minX = static_cast<int64_t>(minX);
            region.maxX = static_cast<int64_t>(maxX);
            region.minY = static_cast<int64_t>(minY);
            region.maxY = static_cast<int64_t>(maxY);
            const uint64_t candidateWidth =
                static_cast<uint64_t>(region.maxX - region.minX + 1);
            const uint64_t candidateHeight =
                static_cast<uint64_t>(region.maxY - region.minY + 1);
            if (candidateWidth > kEwaMaximumCandidates ||
                candidateHeight > kEwaMaximumCandidates ||
                candidateWidth * candidateHeight >
                    kEwaMaximumCandidates - candidateCount)
                return fallbackToTrilinear();
            region.candidateCount = candidateWidth * candidateHeight;
            candidateCount += region.candidateCount;
        }

        std::array<EwaTexelTap, kEwaMaximumTaps> taps;
        uint32_t tapCount = 0;
        for (uint32_t regionIndex = 0; regionIndex < activeLevels;
             ++regionIndex) {
            const EwaRegion& region = regions[regionIndex];
            const double levelWeight = regionIndex == 0
                ? static_cast<double>(kTrilinearLodWeightScale - lod.weightQ12) /
                      kTrilinearLodWeightScale
                : static_cast<double>(lod.weightQ12) /
                      kTrilinearLodWeightScale;
            if (levelWeight == 0.0) continue;
            for (int64_t y = region.minY; y <= region.maxY; ++y) {
                const double deltaY = static_cast<double>(y) - region.centerV;
                double deltaX =
                    static_cast<double>(region.minX) - region.centerU;
                double q = region.coefficientA * deltaX * deltaX +
                    2.0 * region.coefficientB * deltaX * deltaY +
                    region.coefficientC * deltaY * deltaY;
                double qStep = 2.0 * region.coefficientA * deltaX +
                    2.0 * region.coefficientB * deltaY +
                    region.coefficientA;
                for (int64_t x = region.minX; x <= region.maxX; ++x) {
                    if (q >= 0.0 && q < 1.0) {
                        const uint32_t weightIndex = std::min(
                            kEwaWeightTableSize - 1,
                            static_cast<uint32_t>(q *
                                (kEwaWeightTableSize - 1)));
                        const uint16_t weight = kEwaWeightTable[weightIndex];
                        if (weight != 0) {
                            if (tapCount == taps.size())
                                return fallbackToTrilinear();
                            const auto wrapCoordinate = [](int64_t coordinate,
                                                           uint32_t extent,
                                                           uint32_t wrapMode) {
                                if (wrapMode == VK_ENHANCED_WRAP_CLAMP)
                                    return static_cast<uint32_t>(std::clamp<int64_t>(
                                        coordinate, 0, extent - 1));
                                int64_t wrapped = coordinate % extent;
                                if (wrapped < 0) wrapped += extent;
                                return static_cast<uint32_t>(wrapped);
                            };
                            taps[tapCount++] = {
                                wrapCoordinate(x, region.width, texture.wrapU),
                                wrapCoordinate(y, region.height, texture.wrapV),
                                weight, static_cast<uint8_t>(regionIndex)};
                        }
                    }
                    q += qStep;
                    qStep += 2.0 * region.coefficientA;
                    deltaX += 1.0;
                }
            }
        }
        if (tapCount == 0) return fallbackToTrilinear();

        double levelRgb[2][3]{};
        double levelWeightSum[2]{};
        uint64_t indexedTexelTaps = 0;
        for (uint32_t tapIndex = 0; tapIndex < tapCount; ++tapIndex) {
            const EwaTexelTap& tap = taps[tapIndex];
            const EwaRegion& region = regions[tap.region];
            double texelRgb[3]{};
            sampleMipTexelWorking<ColorSpace>(
                texture, mipChain, authoredMips, authoredMipCount,
                region.level, tap.x, tap.y, texelRgb);
            const double weight = static_cast<double>(tap.weight) / 65535.0;
            for (uint32_t channel = 0; channel < 3; ++channel)
                levelRgb[tap.region][channel] += texelRgb[channel] * weight;
            levelWeightSum[tap.region] += weight;
            const bool indexedLevel = region.level == 0 || (!mipChain &&
                authoredMips[region.level - 1].format == VK_ENHANCED_TEXEL_INDEX8);
            if (indexedLevel) ++indexedTexelTaps;
        }
        if (!(levelWeightSum[0] > 0.0) ||
            (activeLevels == 2 && !(levelWeightSum[1] > 0.0)))
            return fallbackToTrilinear();
        for (uint32_t channel = 0; channel < 3; ++channel) {
            levelRgb[0][channel] /= levelWeightSum[0];
            if (activeLevels == 2)
                levelRgb[1][channel] /= levelWeightSum[1];
        }

        double rgb[3]{};
        if (activeLevels == 1) {
            std::copy_n(levelRgb[0], 3, rgb);
        } else if (filterKernels_ && filterKernels_->backend !=
                                         VK_ENHANCED_SIMD_BACKEND_SCALAR) {
            double filtered[4]{};
            filterTrilinear(
                filterKernels_, levelRgb[0], levelRgb[1],
                kTrilinearLodWeightScale - lod.weightQ12, lod.weightQ12,
                1.0 / kTrilinearLodWeightScale, filtered);
            std::copy_n(filtered, 3, rgb);
        } else {
            const double upperWeight = static_cast<double>(lod.weightQ12) /
                                       kTrilinearLodWeightScale;
            for (uint32_t channel = 0; channel < 3; ++channel)
                rgb[channel] = levelRgb[0][channel] * (1.0 - upperWeight) +
                               levelRgb[1][channel] * upperWeight;
        }
        if (stats) {
            ++stats->bilinearSamples;
            stats->indexedTexelReads += indexedTexelTaps;
            ++stats->ewaSamples;
            stats->ewaTexelTaps += tapCount;
            stats->maximumEwaTaps = std::max(
                stats->maximumEwaTaps, tapCount);
        }
        return shadeAndQuantizeWorkingColor<ColorSpace>(rgb, shade,
                                                        workingOutput);
    }

    template<uint32_t ColorSpace>
    uint8_t sampleColorGeneric(const TextureSamplingState& texture,
                               double u, double v, uint8_t shade,
                               double inverseWidth, double inverseHeight,
                               TileRenderStats* stats,
                               const GeneratedMipChain* mipChain = nullptr,
                               const VoodkaEnhancedMipLevelV1* authoredMips = nullptr,
                               uint32_t authoredMipCount = 0,
                               const PerspectiveUv* footprint = nullptr,
                               const MipLodSelection* selectedLod = nullptr,
                               const TextureFootprint* anisotropicFootprint = nullptr,
                               uint16_t* workingOutput = nullptr) const {
        if (!texture.pixels) {
            if (workingOutput) {
                double rgb[3]{};
                const double factor = 0.25 + 0.75 * shade / 15.0;
                for (uint32_t channel = 0; channel < 3; ++channel)
                    rgb[channel] = paletteWorkingComponentFor<ColorSpace>(0, channel) *
                                   factor;
                storeWorkingSample<ColorSpace>(rgb, workingOutput);
            }
            return paletteQuantizer_.shadeMap()[shade][0];
        }
        if (texture.filter == kTextureFilterTrilinear ||
            texture.filter == kTextureFilterAnisotropic ||
            texture.filter == kTextureFilterEwa) {
            const bool hasMipChain =
                (mipChain && !mipChain->levels.empty()) || authoredMipCount > 0;
            if (hasMipChain && footprint) {
                if (texture.filter == kTextureFilterAnisotropic)
                    return sampleColorAnisotropic<ColorSpace>(
                        texture, mipChain, authoredMips, authoredMipCount,
                        *footprint, anisotropicFootprint, u, v, shade,
                        inverseWidth, inverseHeight, stats, workingOutput);
                if (texture.filter == kTextureFilterEwa)
                    return sampleColorEwa<ColorSpace>(
                        texture, mipChain, authoredMips, authoredMipCount,
                        *footprint, anisotropicFootprint, u, v, shade,
                        inverseWidth, inverseHeight, stats, workingOutput);
                return sampleColorTrilinear<ColorSpace>(
                    texture, mipChain, authoredMips, authoredMipCount,
                    *footprint, selectedLod, u, v, shade,
                    inverseWidth, inverseHeight, stats, workingOutput);
            }
            TextureSamplingState bilinear = texture;
            bilinear.filter = VK_ENHANCED_FILTER_BILINEAR;
            return sampleColorGeneric<ColorSpace>(
                bilinear, u, v, shade, inverseWidth, inverseHeight, stats,
                nullptr, nullptr, 0, nullptr, nullptr, nullptr, workingOutput);
        }
        u = normalizeCoordinate(u, texture.width, inverseWidth,
                                texture.wrapU);
        v = normalizeCoordinate(v, texture.height, inverseHeight,
                                texture.wrapV);
        const uint32_t x0 = static_cast<uint32_t>(std::floor(u));
        const uint32_t y0 = static_cast<uint32_t>(std::floor(v));
        if (texture.filter == VK_ENHANCED_FILTER_NEAREST) {
            if (stats) {
                ++stats->nearestSamples;
                ++stats->indexedTexelReads;
            }
            uint8_t index = texture.pixels[
                static_cast<size_t>(y0) * texture.rowStride + x0];
            if (texture.flags & kTextureSamplingIndexOffset)
                index = transformIndex(index, texture);
            if (workingOutput) {
                double rgb[3]{};
                const double factor = 0.25 + 0.75 * shade / 15.0;
                for (uint32_t channel = 0; channel < 3; ++channel)
                    rgb[channel] = paletteWorkingComponentFor<ColorSpace>(
                        index, channel) * factor;
                storeWorkingSample<ColorSpace>(rgb, workingOutput);
            }
            return paletteQuantizer_.shadeMap()[shade][index];
        }

        const uint32_t x1 = texture.wrapU == VK_ENHANCED_WRAP_REPEAT
            ? (x0 + 1 < texture.width ? x0 + 1 : 0)
            : std::min(x0 + 1, texture.width - 1);
        const uint32_t y1 = texture.wrapV == VK_ENHANCED_WRAP_REPEAT
            ? (y0 + 1 < texture.height ? y0 + 1 : 0)
            : std::min(y0 + 1, texture.height - 1);
        const double fx = u - std::floor(u);
        const double fy = v - std::floor(v);
        uint8_t i00 = texture.pixels[static_cast<size_t>(y0) * texture.rowStride + x0];
        uint8_t i10 = texture.pixels[static_cast<size_t>(y0) * texture.rowStride + x1];
        uint8_t i01 = texture.pixels[static_cast<size_t>(y1) * texture.rowStride + x0];
        uint8_t i11 = texture.pixels[static_cast<size_t>(y1) * texture.rowStride + x1];
        if (texture.flags & kTextureSamplingIndexOffset) {
            i00 = transformIndex(i00, texture);
            i10 = transformIndex(i10, texture);
            i01 = transformIndex(i01, texture);
            i11 = transformIndex(i11, texture);
        }
        if (stats) {
            ++stats->bilinearSamples;
            stats->indexedTexelReads += 4;
        }
        double rgb[3]{};
        const double factor = 0.25 + 0.75 * shade / 15.0;
        if (filterKernels_ && filterKernels_->backend !=
                                  VK_ENHANCED_SIMD_BACKEND_SCALAR) {
            const std::array<uint8_t, 4> indices{i00, i10, i01, i11};
            double taps[4][4]{};
            for (uint32_t tap = 0; tap < 4; ++tap)
                for (uint32_t channel = 0; channel < 3; ++channel)
                    taps[tap][channel] =
                        paletteWorkingComponentFor<ColorSpace>(
                            indices[tap], channel);
            double filtered[4]{};
            filterBilinear(filterKernels_, taps, fx, fy, filtered);
            filterScale(filterKernels_, filtered, factor);
            std::copy_n(filtered, 3, rgb);
        } else {
            for (int c = 0; c < 3; ++c) {
                const double c00 = paletteWorkingComponentFor<ColorSpace>(i00, c);
                const double c10 = paletteWorkingComponentFor<ColorSpace>(i10, c);
                const double c01 = paletteWorkingComponentFor<ColorSpace>(i01, c);
                const double c11 = paletteWorkingComponentFor<ColorSpace>(i11, c);
                const double top = c00 + (c10 - c00) * fx;
                const double bottom = c01 + (c11 - c01) * fx;
                rgb[c] = (top + (bottom - top) * fy) * factor;
            }
        }
        storeWorkingSample<ColorSpace>(rgb, workingOutput);
        if constexpr (ColorSpace == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY) {
            return colorCubeLookupCompatibility(
                static_cast<uint8_t>(std::clamp(std::lround(rgb[0]), 0l, 255l)),
                static_cast<uint8_t>(std::clamp(std::lround(rgb[1]), 0l, 255l)),
                static_cast<uint8_t>(std::clamp(std::lround(rgb[2]), 0l, 255l)));
        } else {
            const uint32_t maximum = ColorSpace == VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT
                ? 65535u : 255u;
            const uint32_t r = static_cast<uint32_t>(
                std::clamp(std::lround(rgb[0]), 0l, static_cast<long>(maximum)));
            const uint32_t g = static_cast<uint32_t>(
                std::clamp(std::lround(rgb[1]), 0l, static_cast<long>(maximum)));
            const uint32_t b = static_cast<uint32_t>(
                std::clamp(std::lround(rgb[2]), 0l, static_cast<long>(maximum)));
            if constexpr (ColorSpace == VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB)
                return colorCubeLookupDisplay(r, g, b);
            else
                return colorCubeLookupLinear(r, g, b);
        }
    }

    template<bool FastTexture, uint32_t ColorSpace, bool HasSecondary>
    void rasterTriangleCoverage4(const PreparedPrimitive& p,
                                 int tileMinX, int tileMinY,
                                 int tileMaxX, int tileMaxY,
                                 TileRenderStats* stats) {
        TriangleRasterSetup localSetup;
        const TriangleRasterSetup* setupPointer = nullptr;
        if (!getTriangleRasterSetup(p, localSetup, setupPointer)) return;
        const TriangleRasterSetup& setup = *setupPointer;
        const ScreenVertex& v0 = p.vertex[0];
        const ScreenVertex& v1 = p.vertex[1];
        const ScreenVertex& v2 = p.vertex[2];
        const int firstX = std::max(tileMinX, p.minX & ~1);
        const int firstY = std::max(tileMinY, p.minY & ~1);
        const int lastX = std::min(tileMaxX - 1, p.maxX);
        const int lastY = std::min(tileMaxY - 1, p.maxY);
        if (firstX > lastX || firstY > lastY) return;

        if (setup.area <= 0) return;
        const int lastGroupX = firstX + ((lastX - firstX) / 2) * 2;
        const int lastGroupY = firstY + ((lastY - firstY) / 2) * 2;
        const int firstLogicalGroupX = firstX & ~1;
        const int firstLogicalGroupY = firstY & ~1;
        const int lastLogicalGroupX = lastGroupX & ~1;
        const int lastLogicalGroupY = lastGroupY & ~1;
        const int64_t sampleMinimumOffset =
            activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE ? 16 : 64;
        const int64_t sampleMaximumOffset = 512 - sampleMinimumOffset;
        const uint64_t candidateGroupsX =
            static_cast<uint64_t>((lastX - firstX) / 2 + 1);
        const uint64_t candidateGroupsY =
            static_cast<uint64_t>((lastY - firstY) / 2 + 1);
        if (classifyAndMaybeRejectTileRect(
                p.vertex, setup,
                static_cast<int64_t>(firstLogicalGroupX) * 256 +
                    sampleMinimumOffset,
                static_cast<int64_t>(firstLogicalGroupY) * 256 +
                    sampleMinimumOffset,
                static_cast<int64_t>(lastLogicalGroupX) * 256 +
                    sampleMaximumOffset,
                static_cast<int64_t>(lastLogicalGroupY) * 256 +
                    sampleMaximumOffset,
                candidateGroupsX * candidateGroupsY * 4u, stats))
            return;
        const double inverseArea = setup.inverseArea;
        const auto sampleCovered = [&setup](
            int64_t e0, int64_t e1, int64_t e2) {
            return sampleCoveredByTriangle(setup, e0, e1, e2);
        };
        // A fixed rotated-grid 4x pattern distributes samples across the
        // logical pixel instead of using the corners of a regular 2x2 grid.
        // Coordinates are in the scale-2 raster's 24.8 fixed-point units;
        // each logical pixel spans 512 units.
        constexpr int32_t sampleOffsetX[4] = {192, 448, 64, 320};
        constexpr int32_t sampleOffsetY[4] = {64, 192, 320, 448};
        const TriangleAttributePlaneGradients& planes =
            setup.attributeGradients;
        const double dqdx = planes.reciprocalDepthDx;
        const double dqdy = planes.reciprocalDepthDy;
        const double duOverQdx = planes.uOverDepthDx;
        const double duOverQdy = planes.uOverDepthDy;
        const double dvOverQdx = planes.vOverDepthDx;
        const double dvOverQdy = planes.vOverDepthDy;
        double du1OverQdx = 0.0;
        double du1OverQdy = 0.0;
        double dv1OverQdx = 0.0;
        double dv1OverQdy = 0.0;
        if constexpr (HasSecondary) {
            du1OverQdx = planes.u1OverDepthDx;
            du1OverQdy = planes.u1OverDepthDy;
            dv1OverQdx = planes.v1OverDepthDx;
            dv1OverQdy = planes.v1OverDepthDy;
        }
        const double inverseWidth = setup.inverseTextureWidth;
        const double inverseHeight = setup.inverseTextureHeight;
        const auto shadeAt = [&](double q, double uOverQ, double vOverQ,
                                 double u1OverQ, double v1OverQ,
                                 size_t pixel, int64_t edge0,
                                 int64_t edge1, int64_t edge2,
                                 uint16_t* workingOutput,
                                 TileRenderStats* sampleStats) -> uint8_t {
            const auto shadeOperation = [&]() -> uint8_t {
            if (!(q > 0.0) || !std::isfinite(q)) return 0;
            PerspectiveUv footprint{};
            const bool hasFootprint = recoverPerspectiveUv(
                q, uOverQ, vOverQ,
                dqdx * rasterScale_, dqdy * rasterScale_,
                duOverQdx * rasterScale_, duOverQdy * rasterScale_,
                dvOverQdx * rasterScale_, dvOverQdy * rasterScale_,
                footprint);
            const double u = hasFootprint ? footprint.u : uOverQ / q;
            const double v = hasFootprint ? footprint.v : vOverQ / q;
            if (lightingFrameActive_ &&
                p.lightingAttributeIndex != kNoLightingInput) {
                uint16_t textureLinearQ16[3]{};
                sampleLightingAlbedo<HasSecondary>(
                    p, u, v, u1OverQ / q, v1OverQ / q, inverseWidth,
                    inverseHeight, sampleStats,
                    hasFootprint ? &footprint : nullptr, textureLinearQ16);
                return storeLightingSample(
                    p, lightingTileForInternalPixel(pixel), pixel, q,
                    edge0, edge1, edge2, inverseArea,
                    textureLinearQ16, lightingHdrSamples_[pixel],
                    workingOutput, sampleStats);
            }
            if (lightingFrameActive_)
                lightingHdrSamples_[pixel].generation = 0;
            if constexpr (HasSecondary) {
                const uint8_t first = sampleIndexedNearestRaw(
                    p.texture, u, v, sampleStats);
                const uint8_t second = sampleIndexedNearestRaw(
                    p.secondaryTexture, u1OverQ / q, v1OverQ / q,
                    sampleStats);
                const uint8_t index = static_cast<uint8_t>(
                    static_cast<uint32_t>(first) +
                    static_cast<uint32_t>(second));
                storePaletteIndexColor<ColorSpace>(index, workingOutput);
                return index;
            } else if constexpr (FastTexture &&
                         ColorSpace == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY) {
                return sampleColor256(p.texture.pixels, u, v, p.shade,
                                      p.texture.filter, sampleStats,
                                      workingOutput);
            } else {
                MipLodSelection lod{};
                const MipLodSelection* selectedLod = nullptr;
                TextureFootprint textureFootprint{};
                const TextureFootprint* selectedFootprint = nullptr;
                const bool hasMips =
                    (p.generatedMips && !p.generatedMips->levels.empty()) ||
                    p.authoredMipCount > 0;
                if (hasFootprint && hasMips) {
                    if (p.texture.filter == kTextureFilterTrilinear) {
                        const uint32_t maxLevel = p.generatedMips
                            ? static_cast<uint32_t>(
                                  p.generatedMips->levels.size())
                            : p.authoredMipCount;
                        lod = selectTrilinearMipLevels(footprint, maxLevel);
                        if (lod.valid) selectedLod = &lod;
                    } else if (p.texture.filter ==
                                   kTextureFilterAnisotropic ||
                               p.texture.filter == kTextureFilterEwa) {
                        textureFootprint =
                            analyzeTextureFootprint(footprint);
                        if (textureFootprint.valid)
                            selectedFootprint = &textureFootprint;
                    }
                }
                return sampleColorGeneric<ColorSpace>(
                    p.texture, u, v, p.shade, inverseWidth, inverseHeight,
                    sampleStats, p.generatedMips, p.authoredMips,
                    p.authoredMipCount,
                    hasFootprint ? &footprint : nullptr,
                    selectedLod, selectedFootprint, workingOutput);
            }
            };
            if (!sampleStats) return shadeOperation();
            const uint64_t sampleOrdinal =
                sampleStats->materialShadingCalls++;
            if ((sampleOrdinal & kMaterialTimingSampleMask) != 0)
                return shadeOperation();
            const auto shadeStart = RendererClock::now();
            const uint8_t result = shadeOperation();
            sampleStats->materialShadingSampledNanoseconds +=
                elapsedNanoseconds(shadeStart, RendererClock::now());
            ++sampleStats->materialShadingTimedCalls;
            return result;
        };

        struct CoverageSample {
            int x = 0;
            int y = 0;
            size_t pixel = 0;
            double q = 0.0;
            double uOverQ = 0.0;
            double vOverQ = 0.0;
            double u1OverQ = 0.0;
            double v1OverQ = 0.0;
            int64_t edge[3]{};
        };
        for (int groupY = firstY; groupY <= lastY; groupY += 2) {
            for (int groupX = firstX; groupX <= lastX; groupX += 2) {
                CoverageSample samples[4]{};
                uint8_t coverageMask = 0;
                uint8_t visibleMask = 0;
                for (int sy = 0; sy < 2; ++sy) {
                    for (int sx = 0; sx < 2; ++sx) {
                        const uint32_t sampleIndex =
                            static_cast<uint32_t>(sy * 2 + sx);
                        CoverageSample& sample = samples[sampleIndex];
                        sample.x = groupX + sx;
                        sample.y = groupY + sy;
                        sample.pixel = static_cast<size_t>(sample.y) * pitch_ +
                                       sample.x;
                        const int64_t logicalPixelX = groupX / 2;
                        const int64_t logicalPixelY = groupY / 2;
                        const int64_t px = logicalPixelX * 512 +
                            sampleOffsetX[sampleIndex];
                        const int64_t py = logicalPixelY * 512 +
                            sampleOffsetY[sampleIndex];
                        const int64_t e0 = preparedEdgeAtFixedPoint(p.vertex, setup, 0, px, py);
                        const int64_t e1 = preparedEdgeAtFixedPoint(p.vertex, setup, 1, px, py);
                        const int64_t e2 = preparedEdgeAtFixedPoint(p.vertex, setup, 2, px, py);
                        if (!sampleCovered(e0, e1, e2)) continue;
                        sample.edge[0] = e0;
                        sample.edge[1] = e1;
                        sample.edge[2] = e2;
                        coverageMask |= static_cast<uint8_t>(1u << sampleIndex);
                        const double w0 = e0 * inverseArea;
                        const double w1 = e1 * inverseArea;
                        const double w2 = 1.0 - w0 - w1;
                        sample.q = w0 * v0.invDepth +
                                   w1 * v1.invDepth + w2 * v2.invDepth;
                        sample.uOverQ = w0 * v0.uOverDepth +
                                        w1 * v1.uOverDepth +
                                        w2 * v2.uOverDepth;
                        sample.vOverQ = w0 * v0.vOverDepth +
                                        w1 * v1.vOverDepth +
                                        w2 * v2.vOverDepth;
                        if constexpr (HasSecondary) {
                            sample.u1OverQ = w0 * v0.u1OverDepth +
                                w1 * v1.u1OverDepth + w2 * v2.u1OverDepth;
                            sample.v1OverQ = w0 * v0.v1OverDepth +
                                w1 * v1.v1OverDepth + w2 * v2.v1OverDepth;
                        }
                        const float sampleDepth =
                            static_cast<float>(sample.q);
                        if (sample.q > 0.0 &&
                            (!p.depthTest || !options_.zbuffer ||
                             sampleDepth > depth_[sample.pixel])) {
                            visibleMask |= static_cast<uint8_t>(
                                1u << sampleIndex);
                            if (p.depthTest && options_.zbuffer)
                                depth_[sample.pixel] = sampleDepth;
                        }
                    }
                }

                if (stats) {
                    stats->coverageTests += 4;
                    stats->coveredSamples +=
                        (coverageMask & 1u) + ((coverageMask >> 1) & 1u) +
                        ((coverageMask >> 2) & 1u) +
                        ((coverageMask >> 3) & 1u);
                    if (visibleMask != 0) ++stats->coveredPixels;
                }
                if (activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE &&
                    !adaptiveCandidateFlags_.empty()) {
                    const int64_t logicalPixelX = groupX / 2;
                    const int64_t logicalPixelY = groupY / 2;
                    const int64_t x0 = logicalPixelX * 512;
                    const int64_t x1 = (logicalPixelX + 1) * 512;
                    const int64_t y0 = logicalPixelY * 512;
                    const int64_t y1 = (logicalPixelY + 1) * 512;
                    const auto edgeCrossesSquare = [&](size_t edgeIndex) {
                        const int64_t values[4] = {
                            preparedEdgeAtFixedPoint(p.vertex, setup, edgeIndex, x0, y0),
                            preparedEdgeAtFixedPoint(p.vertex, setup, edgeIndex, x1, y0),
                            preparedEdgeAtFixedPoint(p.vertex, setup, edgeIndex, x0, y1),
                            preparedEdgeAtFixedPoint(p.vertex, setup, edgeIndex, x1, y1)};
                        const auto limits = std::minmax_element(
                            std::begin(values), std::end(values));
                        return *limits.first <= 0 && *limits.second >= 0;
                    };
                    const bool edgeCrosses =
                        edgeCrossesSquare(0) || edgeCrossesSquare(1) ||
                        edgeCrossesSquare(2);
                    if (coverageMask != 0x0f && edgeCrosses) {
                        const size_t logicalPixel =
                            static_cast<size_t>(logicalPixelY) * frame_->width +
                            static_cast<size_t>(logicalPixelX);
                        adaptiveCandidateFlags_[logicalPixel] |=
                            coverageMask == 0 ? 0x02u : 0x01u;
                    }
                }
                if (visibleMask == 0) continue;
                if ((statsEnabled_ ||
                     activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE) &&
                    !coveragePixelFlags_.empty()) {
                    const size_t logicalPixel =
                        static_cast<size_t>(groupY / 2) * frame_->width +
                        groupX / 2;
                    coveragePixelFlags_[logicalPixel] |= visibleMask;
                }

                const bool boundary = visibleMask != 0x0f;
                const bool materialNeedsSamples = p.materialHint !=
                    VK_ENHANCED_MATERIAL_HINT_ORDINARY_COLOR;
                const bool sampleShade =
                    (boundary &&
                     (aaConfig_.sample_shading &
                      VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES)) ||
                    (materialNeedsSamples &&
                     (aaConfig_.sample_shading &
                      VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS)) ||
                    HasSecondary ||
                    (lightingFrameActive_ &&
                     p.lightingAttributeIndex != kNoLightingInput);
                uint32_t shadedCalls = 0;
                if (sampleShade) {
                    for (uint32_t i = 0; i < 4; ++i) {
                        if ((visibleMask & (1u << i)) == 0) continue;
                        uint16_t workingSample[3]{};
                        const uint8_t index = shadeAt(
                            samples[i].q, samples[i].uOverQ,
                            samples[i].vOverQ, samples[i].u1OverQ,
                            samples[i].v1OverQ, samples[i].pixel,
                            samples[i].edge[0], samples[i].edge[1],
                            samples[i].edge[2],
                            workingColor_.empty() ? nullptr : workingSample,
                            stats);
                        color_[samples[i].pixel] = index;
                        if (!workingColor_.empty())
                            std::copy_n(workingSample, 3,
                                workingColor_.data() + samples[i].pixel * 3u);
                        ++shadedCalls;
                    }
                } else {
                    double q = 0.0, uOverQ = 0.0, vOverQ = 0.0;
                    double u1OverQ = 0.0, v1OverQ = 0.0;
                    uint32_t visibleCount = 0;
                    for (uint32_t i = 0; i < 4; ++i) {
                        if ((visibleMask & (1u << i)) == 0) continue;
                        q += samples[i].q;
                        uOverQ += samples[i].uOverQ;
                        vOverQ += samples[i].vOverQ;
                        u1OverQ += samples[i].u1OverQ;
                        v1OverQ += samples[i].v1OverQ;
                        ++visibleCount;
                    }
                    const double reciprocalCount = 1.0 / visibleCount;
                    uint16_t workingSample[3]{};
                    const uint8_t index = shadeAt(
                        q * reciprocalCount, uOverQ * reciprocalCount,
                        vOverQ * reciprocalCount, u1OverQ * reciprocalCount,
                        v1OverQ * reciprocalCount, samples[0].pixel,
                        samples[0].edge[0], samples[0].edge[1],
                        samples[0].edge[2],
                        workingColor_.empty() ? nullptr : workingSample, stats);
                    for (uint32_t i = 0; i < 4; ++i) {
                        if ((visibleMask & (1u << i)) == 0) continue;
                        color_[samples[i].pixel] = index;
                        if (lightingFrameActive_)
                            lightingHdrSamples_[samples[i].pixel].generation = 0;
                        if (!workingColor_.empty())
                            std::copy_n(workingSample, 3,
                                workingColor_.data() + samples[i].pixel * 3u);
                    }
                    shadedCalls = 1;
                }
                if (stats) {
                    stats->shadedSamples += shadedCalls;
                    if (shadedCalls != 0) ++stats->shadedPixels;
                }
            }
        }
    }

    template<bool FastTexture, uint32_t ColorSpace, bool HasSecondary>
    void rasterTriangle(const PreparedPrimitive& p, int tileMinX, int tileMinY,
                        int tileMaxX, int tileMaxY, TileRenderStats* stats) {
        TriangleRasterSetup localSetup;
        const TriangleRasterSetup* setupPointer = nullptr;
        if (!getTriangleRasterSetup(p, localSetup, setupPointer)) return;
        const TriangleRasterSetup& setup = *setupPointer;
        const ScreenVertex& v0 = p.vertex[0];
        const ScreenVertex& v1 = p.vertex[1];
        const ScreenVertex& v2 = p.vertex[2];
        const int minX = std::max(p.minX, tileMinX);
        const int maxX = std::min(p.maxX, tileMaxX);
        const int minY = std::max(p.minY, tileMinY);
        const int maxY = std::min(p.maxY, tileMaxY);
        if (minX > maxX || minY > maxY) return;

        if (setup.area <= 0) return;
        const uint64_t candidateSamples =
            static_cast<uint64_t>(maxX - minX + 1) *
            static_cast<uint64_t>(maxY - minY + 1);
        if (classifyAndMaybeRejectTileRect(
                p.vertex, setup,
                static_cast<int64_t>(minX) * 256 + 128,
                static_cast<int64_t>(minY) * 256 + 128,
                static_cast<int64_t>(maxX) * 256 + 128,
                static_cast<int64_t>(maxY) * 256 + 128,
                candidateSamples, stats))
            return;
        const int64_t startX = static_cast<int64_t>(minX) * 256 + 128;
        const int64_t startY = static_cast<int64_t>(minY) * 256 + 128;
        const int64_t stepX0 = setup.edgeStepX[0];
        const int64_t stepX1 = setup.edgeStepX[1];
        const int64_t stepX2 = setup.edgeStepX[2];
        const auto sampleCovered = [&setup](
            int64_t e0, int64_t e1, int64_t e2) {
            return sampleCoveredByTriangle(setup, e0, e1, e2);
        };

        const double invArea = setup.inverseArea;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
        const int64_t stepY0 = setup.edgeStepY[0];
        const int64_t stepY1 = setup.edgeStepY[1];
        const int64_t stepY2 = setup.edgeStepY[2];
        const bool scalarUvOracle =
            g_scalarUvOracle.load(std::memory_order_acquire);
        const double dw0dx = stepX0 * invArea;
        const double dw1dx = stepX1 * invArea;
        const double dw2dx = stepX2 * invArea;
        const double dw0dy = stepY0 * invArea;
        const double dw1dy = stepY1 * invArea;
        const double dw2dy = stepY2 * invArea;
#else
        constexpr bool scalarUvOracle = false;
#endif
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
        const bool scalarLightingPairOracle =
            g_scalarLightingPairOracle.load(std::memory_order_acquire);
#else
        constexpr bool scalarLightingPairOracle = false;
#endif
        CameraSourceLightingPairPlan cameraPairPlan{};
        bool cameraPairEligible = false;
        if constexpr (!HasSecondary)
            cameraPairEligible = prepareCameraSourceLightingPairPlan(
                p, lightingTileForInternalPixel(
                       static_cast<size_t>(minY) * pitch_ + minX),
                cameraPairPlan);
        double rowW0 = preparedEdgeAtFixedPoint(p.vertex, setup, 0, startX, startY) * invArea;
        double rowW1 = preparedEdgeAtFixedPoint(p.vertex, setup, 1, startX, startY) * invArea;
        double rowW2 = preparedEdgeAtFixedPoint(p.vertex, setup, 2, startX, startY) * invArea;
        int64_t rowE0 = preparedEdgeAtFixedPoint(p.vertex, setup, 0, startX, startY);
        int64_t rowE1 = preparedEdgeAtFixedPoint(p.vertex, setup, 1, startX, startY);
        int64_t rowE2 = preparedEdgeAtFixedPoint(p.vertex, setup, 2, startX, startY);
        const TriangleAttributePlaneGradients& planes =
            setup.attributeGradients;
        const double dqdx = planes.reciprocalDepthDx;
        const double dqdy = planes.reciprocalDepthDy;
        const double duOverQdx = planes.uOverDepthDx;
        const double duOverQdy = planes.uOverDepthDy;
        const double dvOverQdx = planes.vOverDepthDx;
        const double dvOverQdy = planes.vOverDepthDy;
        double du1OverQdx = 0.0;
        double du1OverQdy = 0.0;
        double dv1OverQdx = 0.0;
        double dv1OverQdy = 0.0;
        if constexpr (HasSecondary) {
            du1OverQdx = planes.u1OverDepthDx;
            du1OverQdy = planes.u1OverDepthDy;
            dv1OverQdx = planes.v1OverDepthDx;
            dv1OverQdy = planes.v1OverDepthDy;
        }
        double rowQ = rowW0 * v0.invDepth + rowW1 * v1.invDepth +
                      rowW2 * v2.invDepth;
        double rowUOverQ = rowW0 * v0.uOverDepth + rowW1 * v1.uOverDepth +
                           rowW2 * v2.uOverDepth;
        double rowVOverQ = rowW0 * v0.vOverDepth + rowW1 * v1.vOverDepth +
                           rowW2 * v2.vOverDepth;
        double rowU1OverQ = rowW0 * v0.u1OverDepth +
                            rowW1 * v1.u1OverDepth +
                            rowW2 * v2.u1OverDepth;
        double rowV1OverQ = rowW0 * v0.v1OverDepth +
                            rowW1 * v1.v1OverDepth +
                            rowW2 * v2.v1OverDepth;
        for (int y = minY; y <= maxY; ++y) {
            double q = rowQ;
            double uOverQ = rowUOverQ;
            double vOverQ = rowVOverQ;
            double u1OverQ = 0.0;
            double v1OverQ = 0.0;
            if constexpr (HasSecondary) {
                u1OverQ = rowU1OverQ;
                v1OverQ = rowV1OverQ;
            }
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
            double oracleW0 = rowW0;
            double oracleW1 = rowW1;
            double oracleW2 = rowW2;
#endif
            int64_t e0 = rowE0;
            int64_t e1 = rowE1;
            int64_t e2 = rowE2;
            for (int blockX = minX; blockX <= maxX;) {
                const int alignedBlockCount =
                    kPerspectiveBlockSize - (blockX % kPerspectiveBlockSize);
                const int blockCount = std::min(alignedBlockCount,
                                                maxX - blockX + 1);
                PerspectiveUv blockStart{};
                voodka::PerspectiveUvPair perspectivePair{};
                PerspectiveUv perspectiveUvPair[2]{};
                bool hasPerspectivePair = false;
                const bool trilinearPrimitive =
                    p.texture.filter == kTextureFilterTrilinear;
                const bool anisotropicPrimitive =
                    p.texture.filter == kTextureFilterAnisotropic;
                const bool ewaPrimitive = p.texture.filter == kTextureFilterEwa;
                const bool hasMips =
                    (p.generatedMips && !p.generatedMips->levels.empty()) ||
                    p.authoredMipCount > 0;
                const bool needsPerPixelFootprint =
                    (trilinearPrimitive || anisotropicPrimitive || ewaPrimitive) &&
                    hasMips &&
                    q > 0.0 && std::isfinite(q) &&
                    std::abs(dqdx * (1.0 / q)) >
                        kTrilinearBlockRelativeQThreshold;
                bool pairRasterCandidate = cameraPairEligible &&
                    !scalarUvOracle && !scalarLightingPairOracle &&
                    blockCount == 2;
                // Admit pairs atomically: any uncovered or depth-rejected
                // lane stays on the existing scalar path, with no writes
                // reordered around the rasterizer's per-pixel checks.
                if (!scalarUvOracle && perspectivePairKernel_ &&
                    blockCount == 2 &&
                    needsPerPixelFootprint) {
                    const bool bothCovered =
                        sampleCovered(e0, e1, e2) &&
                        sampleCovered(e0 + stepX0, e1 + stepX1,
                                      e2 + stepX2);
                    const double secondQ = q + dqdx;
                    const float firstDepth = static_cast<float>(q);
                    const float secondDepth = static_cast<float>(secondQ);
                    const size_t firstPixel =
                        static_cast<size_t>(y) * pitch_ + blockX;
                    const size_t secondPixel = firstPixel + 1;
                    const bool bothPassDepth = q > 0.0 && secondQ > 0.0 &&
                        (!p.depthTest || !options_.zbuffer ||
                         (firstDepth > depth_[firstPixel] &&
                          secondDepth > depth_[secondPixel]));
                    if (bothCovered && bothPassDepth) {
                        hasPerspectivePair =
                            perspectivePairKernel_(
                                q, uOverQ, vOverQ,
                                dqdx, dqdy,
                                duOverQdx, duOverQdy,
                                dvOverQdx, dvOverQdy,
                                perspectivePair);
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
                        if (hasPerspectivePair)
                            g_perspectivePairBatchCount.fetch_add(
                                1, std::memory_order_relaxed);
#endif
                    }
                }
                if (hasPerspectivePair) {
                    perspectiveUvPair[0] =
                        perspectiveUvLane(perspectivePair, 0);
                    perspectiveUvPair[1] =
                        perspectiveUvLane(perspectivePair, 1);
                    blockStart = perspectiveUvLane(perspectivePair, 0);
                }
                bool hasApproximateNext = false;
                double nextU = 0.0;
                double nextV = 0.0;
                MipLodSelection blockMipLod{};
                MipLodSelection perspectiveMipLodPair[2]{};
                bool reuseBlockMipLod = false;
                TextureFootprint blockAnisotropicFootprint{};
                TextureFootprint anisotropicFootprintPair[2]{};
                bool reuseBlockAnisotropicFootprint = false;
                struct PendingLightingPairLane {
                    bool valid = false;
                    size_t pixel = 0;
                    double q = 0.0;
                    double weights[3]{};
                    uint16_t textureLinearQ16[3]{};
                };
                PendingLightingPairLane pendingLightingPair{};
                if ((trilinearPrimitive || anisotropicPrimitive || ewaPrimitive) &&
                    hasMips) {
                    const bool hasRecoveredBlockStart = hasPerspectivePair ||
                        recoverPerspectiveUv(
                            q, uOverQ, vOverQ, dqdx, dqdy,
                            duOverQdx, duOverQdy,
                            dvOverQdx, dvOverQdy, blockStart);
                    if (hasRecoveredBlockStart && trilinearPrimitive) {
                        const uint32_t maxLevel = p.generatedMips
                            ? static_cast<uint32_t>(p.generatedMips->levels.size())
                            : p.authoredMipCount;
                        if (hasPerspectivePair) {
                            selectTrilinearMipLevelsPair(
                                perspectiveUvPair, maxLevel,
                                perspectiveMipLodPair);
                            blockMipLod = perspectiveMipLodPair[0];
                        } else {
                            blockMipLod = selectTrilinearMipLevels(
                                blockStart, maxLevel);
                        }
                        reuseBlockMipLod = blockMipLod.valid &&
                            std::abs(dqdx * blockStart.inverseQ) <=
                                kTrilinearBlockRelativeQThreshold;
                    } else if (hasRecoveredBlockStart &&
                               (anisotropicPrimitive || ewaPrimitive)) {
                        if (hasPerspectivePair) {
                            analyzeTextureFootprintPair(
                                perspectiveUvPair,
                                anisotropicFootprintPair);
                            blockAnisotropicFootprint =
                                anisotropicFootprintPair[0];
                        } else {
                            blockAnisotropicFootprint =
                                analyzeTextureFootprint(blockStart);
                        }
                        reuseBlockAnisotropicFootprint =
                            blockAnisotropicFootprint.valid &&
                            std::abs(dqdx * blockStart.inverseQ) <=
                                kTrilinearBlockRelativeQThreshold;
                    }
                }
                for (int offset = 0; offset < blockCount; ++offset) {
                    const int x = blockX + offset;
                    const bool inside = hasPerspectivePair ||
                                        sampleCovered(e0, e1, e2);
                    if (inside) {
                        if (stats) ++stats->coveredSamples;
                        const size_t pixel = static_cast<size_t>(y) * pitch_ + x;
                        double sampleQ = hasPerspectivePair
                            ? perspectivePair.q[offset] : q;
                        double sampleUOverQ = hasPerspectivePair
                            ? perspectivePair.uOverQ[offset] : uOverQ;
                        double sampleVOverQ = hasPerspectivePair
                            ? perspectivePair.vOverQ[offset] : vOverQ;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
                        if (scalarUvOracle) {
                            sampleQ = oracleW0 * v0.invDepth +
                                      oracleW1 * v1.invDepth +
                                      oracleW2 * v2.invDepth;
                            sampleUOverQ = oracleW0 * v0.uOverDepth +
                                           oracleW1 * v1.uOverDepth +
                                           oracleW2 * v2.uOverDepth;
                            sampleVOverQ = oracleW0 * v0.vOverDepth +
                                           oracleW1 * v1.vOverDepth +
                                           oracleW2 * v2.vOverDepth;
                        }
#endif
                        const float sampleDepth =
                            static_cast<float>(sampleQ);
                        if (sampleQ > 0.0 &&
                            (!p.depthTest || !options_.zbuffer ||
                             sampleDepth > depth_[pixel])) {
                            if (stats) ++stats->shadedSamples;
                            if (p.depthTest && options_.zbuffer)
                                depth_[pixel] = sampleDepth;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
                            captureLightingSampleForTesting(
                                p, pixel, e0, e1, e2, invArea, sampleQ);
#endif
                            double u = 0.0;
                            double v = 0.0;
                            PerspectiveUv mipFilterFootprint{};
                            bool hasMipFilterFootprint = false;
                            const bool mipFiltered = trilinearPrimitive ||
                                anisotropicPrimitive || ewaPrimitive;
                            if (mipFiltered) {
                                if (offset == 0 && !scalarUvOracle &&
                                    ((trilinearPrimitive && blockMipLod.valid) ||
                                     ((anisotropicPrimitive || ewaPrimitive) &&
                                      blockAnisotropicFootprint.valid))) {
                                    mipFilterFootprint = blockStart;
                                    hasMipFilterFootprint = true;
                                } else if (hasPerspectivePair) {
                                    mipFilterFootprint = perspectiveUvLane(
                                        perspectivePair,
                                        static_cast<size_t>(offset));
                                    hasMipFilterFootprint = true;
                                } else {
                                    hasMipFilterFootprint = recoverPerspectiveUv(
                                        sampleQ, sampleUOverQ, sampleVOverQ,
                                        dqdx, dqdy, duOverQdx, duOverQdy,
                                        dvOverQdx, dvOverQdy,
                                        mipFilterFootprint);
                                }
                                if (hasMipFilterFootprint) {
                                    u = mipFilterFootprint.u;
                                    v = mipFilterFootprint.v;
                                } else {
                                    resolvePerspectiveUvExact(
                                        sampleQ, sampleUOverQ, sampleVOverQ,
                                        scalarUvOracle, u, v);
                                }
                            } else if (scalarUvOracle) {
                                u = sampleUOverQ / sampleQ;
                                v = sampleVOverQ / sampleQ;
                            } else if (offset == 0 &&
                                       (hasPerspectivePair ||
                                        recoverPerspectiveUv(
                                            q, uOverQ, vOverQ,
                                            dqdx, dqdy,
                                            duOverQdx, duOverQdy,
                                            dvOverQdx, dvOverQdy,
                                            blockStart))) {
                                if (hasPerspectivePair)
                                    blockStart = perspectiveUvLane(
                                        perspectivePair, 0);
                                u = blockStart.u;
                                v = blockStart.v;
                                if (blockCount > 1)
                                    hasApproximateNext =
                                        approximateNextPerspectiveUv(
                                            blockStart, q + dqdx, dqdx,
                                            nextU, nextV);
                            } else if (offset == 1 && !scalarUvOracle &&
                                       hasApproximateNext) {
                                const bool nearestBoundaryRisk =
                                    p.texture.filter == VK_ENHANCED_FILTER_NEAREST &&
                                    (std::abs(nextU - std::round(nextU)) <=
                                         kPerspectiveUvErrorTolerance ||
                                     std::abs(nextV - std::round(nextV)) <=
                                         kPerspectiveUvErrorTolerance);
                                if (nearestBoundaryRisk) {
                                    if (hasPerspectivePair) {
                                        u = perspectivePair.u[offset];
                                        v = perspectivePair.v[offset];
                                    } else {
                                        resolvePerspectiveUvExact(
                                            q, uOverQ, vOverQ,
                                            scalarUvOracle, u, v);
                                    }
                                } else {
                                    u = nextU;
                                    v = nextV;
                                }
                            } else {
                                if (hasPerspectivePair) {
                                    u = perspectivePair.u[offset];
                                    v = perspectivePair.v[offset];
                                } else {
                                    resolvePerspectiveUvExact(
                                        q, uOverQ, vOverQ,
                                        scalarUvOracle, u, v);
                                }
                            }
                            uint16_t* workingOutput = workingColor_.empty()
                                ? nullptr : workingColor_.data() + pixel * 3u;
                            const bool timeMaterialShading = stats &&
                                ((stats->materialShadingCalls++ &
                                  kMaterialTimingSampleMask) == 0);
                            const auto materialShadingStart =
                                timeMaterialShading
                                    ? RendererClock::now()
                                    : RendererClock::time_point{};
                            if (lightingFrameActive_ &&
                                p.lightingAttributeIndex != kNoLightingInput) {
                                uint16_t textureLinearQ16[3]{};
                                const double secondaryU =
                                    u1OverQ / sampleQ;
                                const double secondaryV =
                                    v1OverQ / sampleQ;
                                sampleLightingAlbedo<HasSecondary>(
                                    p, u, v, secondaryU, secondaryV,
                                    setup.inverseTextureWidth,
                                    setup.inverseTextureHeight, stats,
                                    hasMipFilterFootprint
                                        ? &mipFilterFootprint : nullptr,
                                    textureLinearQ16);
                                if (pairRasterCandidate && offset == 0) {
                                    pendingLightingPair.valid = true;
                                    pendingLightingPair.pixel = pixel;
                                    pendingLightingPair.q = sampleQ;
                                    pendingLightingPair.weights[0] =
                                        e0 * invArea;
                                    pendingLightingPair.weights[1] =
                                        e1 * invArea;
                                    pendingLightingPair.weights[2] =
                                        e2 * invArea;
                                    std::copy_n(
                                        textureLinearQ16, 3,
                                        pendingLightingPair.textureLinearQ16);
                                    color_[pixel] = 0;
                                } else if (pairRasterCandidate && offset == 1 &&
                                           pendingLightingPair.valid &&
                                           pixel == pendingLightingPair.pixel + 1u) {
                                    const double pairQ[2]{
                                        pendingLightingPair.q, sampleQ};
                                    const double pairWeights[2][3]{
                                        {pendingLightingPair.weights[0],
                                         pendingLightingPair.weights[1],
                                         pendingLightingPair.weights[2]},
                                        {e0 * invArea, e1 * invArea,
                                         e2 * invArea}};
                                    const uint16_t pairTexture[2][3]{
                                        {pendingLightingPair.textureLinearQ16[0],
                                         pendingLightingPair.textureLinearQ16[1],
                                         pendingLightingPair.textureLinearQ16[2]},
                                        {textureLinearQ16[0], textureLinearQ16[1],
                                         textureLinearQ16[2]}};
                                    uint16_t* pairWorkingOutput[2]{
                                        workingColor_.empty() ? nullptr
                                            : workingColor_.data() +
                                                pendingLightingPair.pixel * 3u,
                                        workingOutput};
                                    storeLightingSamplePairWithWeights(
                                        p, lightingTileForInternalPixel(pixel),
                                        pendingLightingPair.pixel, pairQ,
                                        pairWeights, pairTexture,
                                        pairWorkingOutput, stats,
                                        cameraPairPlan);
                                    pendingLightingPair.valid = false;
                                } else {
                                    const double weights[3]{
                                        e0 * invArea, e1 * invArea,
                                        e2 * invArea};
                                    color_[pixel] =
                                        storeLightingSampleWithWeights(
                                            p,
                                            lightingTileForInternalPixel(pixel),
                                            pixel, sampleQ, weights,
                                            textureLinearQ16,
                                            lightingHdrSamples_[pixel],
                                            workingOutput, stats);
                                }
                            } else {
                                if (lightingFrameActive_)
                                    lightingHdrSamples_[pixel].generation = 0;
                                if constexpr (HasSecondary) {
                                const double secondaryU =
                                    u1OverQ / sampleQ;
                                const double secondaryV =
                                    v1OverQ / sampleQ;
                                const uint8_t firstIndex =
                                    sampleIndexedNearestRaw(
                                        p.texture, u, v, stats);
                                const uint8_t secondIndex =
                                    sampleIndexedNearestRaw(
                                        p.secondaryTexture, secondaryU,
                                        secondaryV, stats);
                                const uint8_t index = static_cast<uint8_t>(
                                    static_cast<uint32_t>(firstIndex) +
                                    static_cast<uint32_t>(secondIndex));
                                color_[pixel] = index;
                                storePaletteIndexColor<ColorSpace>(
                                    index, workingOutput);
                            } else if constexpr (FastTexture &&
                                          ColorSpace == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY) {
                                color_[pixel] = sampleColor256(
                                    p.texture.pixels, u, v, p.shade,
                                    p.texture.filter, stats, workingOutput);
                            } else {
                                const MipLodSelection* selectedMipLod = nullptr;
                                if (!scalarUvOracle && hasPerspectivePair &&
                                    trilinearPrimitive && hasMips) {
                                    selectedMipLod =
                                        offset == 1 && reuseBlockMipLod
                                            ? &blockMipLod
                                            : &perspectiveMipLodPair[offset];
                                } else if (blockMipLod.valid &&
                                           !scalarUvOracle &&
                                           (offset == 0 || reuseBlockMipLod)) {
                                    selectedMipLod = &blockMipLod;
                                }
                                const TextureFootprint* selectedFootprint = nullptr;
                                if (!scalarUvOracle && hasPerspectivePair &&
                                    (anisotropicPrimitive || ewaPrimitive) &&
                                    hasMips) {
                                    selectedFootprint =
                                        offset == 1 &&
                                                reuseBlockAnisotropicFootprint
                                            ? &blockAnisotropicFootprint
                                            : &anisotropicFootprintPair[offset];
                                } else if (blockAnisotropicFootprint.valid &&
                                           !scalarUvOracle &&
                                           (anisotropicPrimitive || ewaPrimitive) &&
                                           (offset == 0 ||
                                            reuseBlockAnisotropicFootprint)) {
                                    selectedFootprint =
                                        &blockAnisotropicFootprint;
                                }
                                color_[pixel] = sampleColorGeneric<ColorSpace>(
                                    p.texture, u, v, p.shade,
                                    setup.inverseTextureWidth,
                                    setup.inverseTextureHeight, stats,
                                    p.generatedMips,
                                    p.authoredMips, p.authoredMipCount,
                                    hasMipFilterFootprint
                                        ? &mipFilterFootprint : nullptr,
                                    selectedMipLod, selectedFootprint,
                                    workingOutput);
                                }
                            }
                            if (timeMaterialShading) {
                                stats->materialShadingSampledNanoseconds +=
                                    elapsedNanoseconds(materialShadingStart,
                                                       RendererClock::now());
                                ++stats->materialShadingTimedCalls;
                            }
                        }
                    }
                    e0 += stepX0;
                    e1 += stepX1;
                    e2 += stepX2;
                    q += dqdx;
                    uOverQ += duOverQdx;
                    vOverQ += dvOverQdx;
                    if constexpr (HasSecondary) {
                        u1OverQ += du1OverQdx;
                        v1OverQ += dv1OverQdx;
                    }
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
                    oracleW0 += dw0dx;
                    oracleW1 += dw1dx;
                    oracleW2 += dw2dx;
#endif
                }
                if (pendingLightingPair.valid) {
                    uint16_t* pendingWorkingOutput = workingColor_.empty()
                        ? nullptr
                        : workingColor_.data() +
                              pendingLightingPair.pixel * 3u;
                    color_[pendingLightingPair.pixel] =
                        storeLightingSampleWithWeights(
                            p,
                            lightingTileForInternalPixel(
                                pendingLightingPair.pixel),
                            pendingLightingPair.pixel,
                            pendingLightingPair.q,
                            pendingLightingPair.weights,
                            pendingLightingPair.textureLinearQ16,
                            lightingHdrSamples_[pendingLightingPair.pixel],
                            pendingWorkingOutput, stats);
                }
                blockX += blockCount;
            }
            rowQ += dqdy;
            rowUOverQ += duOverQdy;
            rowVOverQ += dvOverQdy;
            if constexpr (HasSecondary) {
                rowU1OverQ += du1OverQdy;
                rowV1OverQ += dv1OverQdy;
            }
            rowE0 += setup.edgeStepY[0];
            rowE1 += setup.edgeStepY[1];
            rowE2 += setup.edgeStepY[2];
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
            rowW0 += dw0dy;
            rowW1 += dw1dy;
            rowW2 += dw2dy;
#endif
        }
    }

    template <typename RowFunction>
    void forEachLogicalResolveRow(RowFunction&& rowFunction) {
        // Keep each claim cache-friendly while leaving a useful number of
        // jobs for dynamic balancing on the logical output surface.
        constexpr uint32_t kRowsPerJob = 2;
        const uint32_t taskCount =
            (frame_->height + kRowsPerJob - 1u) / kRowsPerJob;
        const uint64_t logicalPixels =
            static_cast<uint64_t>(frame_->width) * frame_->height;
        const bool parallel = taskCount >= 32u && logicalPixels >= 32768u &&
                              executor_.workerCount() > 1u;
        if (!parallel) {
            for (uint32_t y = 0; y < frame_->height; ++y) rowFunction(y);
            return;
        }
        executor_.run(taskCount,
            [this, &rowFunction, kRowsPerJob](uint32_t task) {
                const uint32_t begin = task * kRowsPerJob;
                const uint32_t end = std::min(
                    frame_->height, begin + kRowsPerJob);
                for (uint32_t y = begin; y < end; ++y) rowFunction(y);
            }, true);
    }

    temporalLighting::FrameKey makeTemporalLightingFrameKey() const noexcept {
        uint64_t materialRevision = hashRevisionWord(
            kFnv1a64OffsetBasis, lightingMaterials_.size());
        for (const VoodkaEnhancedLightingMaterialV1& material :
             lightingMaterials_) {
            materialRevision = hashRevisionWord(materialRevision,
                                                material.stable_id);
            materialRevision = hashRevisionWord(materialRevision,
                                                material.revision);
        }
        uint64_t lightingRevision = hashRevisionWord(
            kFnv1a64OffsetBasis, lightingFrame_.lighting_revision);
        lightingRevision = hashRevisionWord(lightingRevision,
                                            lightingLights_.size());
        for (const VoodkaEnhancedLightingLightV1& light : lightingLights_) {
            lightingRevision = hashRevisionWord(lightingRevision,
                                                light.stable_id);
            lightingRevision = hashRevisionWord(lightingRevision,
                                                light.revision);
        }
        lightingRevision = hashRevisionWord(
            lightingRevision, lightingFrame_.depth.space);
        lightingRevision = hashRevisionWord(
            lightingRevision, lightingFrame_.depth.compare);
        lightingRevision = hashRevisionFloat(
            lightingRevision, lightingFrame_.depth.near_m);
        lightingRevision = hashRevisionFloat(
            lightingRevision, lightingFrame_.depth.far_m);
        lightingRevision = hashRevisionFloat(
            lightingRevision, lightingFrame_.depth.constant_bias_m);
        lightingRevision = hashRevisionFloat(
            lightingRevision, lightingFrame_.depth.slope_bias_scale);
        lightingRevision = hashRevisionFloat(
            lightingRevision, lightingFrame_.depth.max_bias_m);
        lightingRevision = hashRevisionWord(
            lightingRevision, lightingGtaoSettings_.enabled);
        lightingRevision = hashRevisionWord(
            lightingRevision, lightingGtaoSettings_.sample_count);
        lightingRevision = hashRevisionFloat(
            lightingRevision, lightingGtaoSettings_.radius_m);
        lightingRevision = hashRevisionFloat(
            lightingRevision, lightingGtaoSettings_.intensity);
        lightingRevision = hashRevisionFloat(
            lightingRevision, lightingGtaoSettings_.bias_m);
        lightingRevision = hashRevisionFloat(
            lightingRevision, lightingGtaoSettings_.depth_sigma_m);
        lightingRevision = hashRevisionFloat(
            lightingRevision, lightingGtaoSettings_.normal_power);
        lightingRevision = hashRevisionWord(
            lightingRevision, shadowSettings_.map_width);
        lightingRevision = hashRevisionWord(
            lightingRevision, shadowSettings_.map_height);
        lightingRevision = hashRevisionWord(
            lightingRevision, shadowUseDirectionalCascades_ ? 1u : 0u);
        lightingRevision = hashRevisionWord(
            lightingRevision, shadowSettings_.directional_cascade_count);
        lightingRevision = hashRevisionWord(
            lightingRevision, shadowSettings_.pcf_radius_texels);
        lightingRevision = hashRevisionFloat(
            lightingRevision, shadowSettings_.cascade_split_lambda);
        lightingRevision = hashRevisionFloat(
            lightingRevision, shadowSettings_.cascade_overlap_fraction);
        lightingRevision = hashRevisionFloat(
            lightingRevision, shadowSettings_.directional_padding_m);
        lightingRevision = hashRevisionFloat(
            lightingRevision, shadowSettings_.spot_near_m);
        lightingRevision = hashRevisionWord(
            lightingRevision, rayShadowSettings_.enabled);
        lightingRevision = hashRevisionWord(
            lightingRevision, rayShadowSettings_.maximum_area_samples);
        lightingRevision = hashRevisionWord(
            lightingRevision, rayShadowSettings_.maximum_rays_per_tile);
        return {frame_->width,
                frame_->height,
                lightingFrame_.scene_revision,
                materialRevision,
                lightingRevision,
                paletteQuantizer_.paletteEpoch(),
                temporalMotionMap_.environment_revision,
                temporalMotionMap_.caller_epoch};
    }

    temporalLighting::Settings currentTemporalLightingSettings() const noexcept {
        return {temporalLightingSettings_.maximum_history_length,
                temporalLightingSettings_.maximum_history_weight,
                temporalLightingSettings_.absolute_depth_tolerance_m,
                temporalLightingSettings_.relative_depth_tolerance,
                temporalLightingSettings_.minimum_normal_dot,
                temporalLightingSettings_.maximum_motion_pixels};
    }

    bool findTemporalShadowVisibility(
        size_t pixelIndex, const LightingPrimitiveAttributes& attributes,
        double q, const lightingMath::Vec3d& geometricNormal,
        float& outputVisibility) const noexcept {
        if (!temporalShadingActive_ ||
            temporalFrameContext_.history_valid == 0 || !frame_ ||
            temporalShadowVisibility_.size() <
                static_cast<size_t>(frame_->width) * frame_->height ||
            shadowLightIndex_ >= lightingLights_.size() ||
            lightingLights_[shadowLightIndex_].casts_shadow == 0 ||
            lightingLights_[shadowLightIndex_].type ==
                VK_ENHANCED_LIGHTING_LIGHT_RECTANGLE ||
            !(q > 0.0) || !std::isfinite(q))
            return false;
        const uint32_t x = static_cast<uint32_t>(pixelIndex % pitch_);
        const uint32_t y = static_cast<uint32_t>(pixelIndex / pitch_);
        if (x >= frame_->width || y >= frame_->height) return false;
        temporalLighting::CurrentPixel current{};
        current.view_depth_m = static_cast<float>(
            attributes.cameraDepthScaleToMeters / q);
        if (!std::isfinite(current.view_depth_m) ||
            current.view_depth_m <= 0.0f)
            return false;
        current.normal_world[0] = static_cast<float>(geometricNormal.x);
        current.normal_world[1] = static_cast<float>(geometricNormal.y);
        current.normal_world[2] = static_cast<float>(geometricNormal.z);
        current.instance_id = attributes.instanceId;
        current.primitive_id = attributes.primitiveId;
        current.geometry_revision = attributes.geometryRevision;
        current.valid = 1;
        const auto* motionRow = reinterpret_cast<const uint8_t*>(
            temporalMotionMap_.pixels) +
            static_cast<size_t>(y) *
                temporalMotionMap_.row_stride_bytes;
        VoodkaEnhancedTemporalMotionV1 motion{};
        std::memcpy(&motion,
                    motionRow + static_cast<size_t>(x) * sizeof(motion),
                    sizeof(motion));
        std::copy_n(motion.motion_to_previous_pixels, 2,
                    current.motion_to_previous_pixels);
        const temporalLighting::HistoryPixel* history = nullptr;
        if (!temporalLighting::findReusableHistory(
                temporalFrameContext_, current, x, y, history) || !history)
            return false;
        outputVisibility = history->shadow_visibility;
        return true;
    }

    void prepareTemporalLightingFrameForShading() noexcept {
        temporalShadingActive_ = false;
        temporalFrameContext_ = {};
        temporalFrameWriteIndex_ = 0;
        if (temporalLightingSettings_.enabled == 0 ||
            !temporalMotionMapBound_ || !visibilityBufferActive_ ||
            activeAAMode_ != VK_ENHANCED_AA_NONE || rasterScale_ != 1 ||
            !frame_ || width_ != frame_->width ||
            height_ != frame_->height)
            return;
        const size_t sampleCount =
            static_cast<size_t>(frame_->width) * frame_->height;
        if (temporalHistory_[0].size() < sampleCount ||
            temporalHistory_[1].size() < sampleCount)
            return;
        const temporalLighting::FrameKey key =
            makeTemporalLightingFrameKey();
        temporalFrameWriteIndex_ = 1u - temporalHistoryReadIndex_;
        temporalShadingActive_ = temporalLighting::prepareFrame(
            temporalHistory_[temporalHistoryReadIndex_].data(),
            temporalHistory_[temporalHistoryReadIndex_].size(),
            &temporalHistoryMetadata_[temporalHistoryReadIndex_], key,
            currentTemporalLightingSettings(), temporalFrameContext_);
        if (temporalShadingActive_ &&
            temporalShadowVisibility_.size() >= sampleCount)
            std::fill_n(temporalShadowVisibility_.data(), sampleCount, 1.0f);
        if (!temporalShadingActive_)
            invalidateTemporalHistory();
    }

    void resolveLightingToLogicalFramebuffer() {
        const auto& linearPalette = paletteQuantizer_.linearPaletteQ16();
        const bool temporalActive = temporalShadingActive_;
        const temporalLighting::FrameContext& temporalContext =
            temporalFrameContext_;
        const uint32_t temporalWriteIndex = temporalFrameWriteIndex_;
        temporalFrameStats_ = {};
        temporalRowStats_.fill(temporalLighting::Stats{});
        if (!temporalActive && temporalLightingSettings_.enabled != 0)
            invalidateTemporalHistory();

        forEachLogicalResolveRow([this, &linearPalette, temporalActive,
                                  &temporalContext,
                                  temporalWriteIndex](uint32_t y) {
            temporalLighting::Stats& rowTemporalStats =
                temporalRowStats_[y];
            for (uint32_t x = 0; x < frame_->width; ++x) {
                const size_t logicalPixel =
                    static_cast<size_t>(y) * frame_->width + x;
                const uint32_t encodedSlot =
                    activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE
                        ? adaptiveCandidateMap_[logicalPixel] : 0;
                const bool refined = encodedSlot != 0;
                const size_t refinementBase = refined
                    ? static_cast<size_t>(encodedSlot - 1u) *
                        kAdaptiveRefinementSamples
                    : 0;
                const uint32_t sampleCount = refined
                    ? kAdaptiveRefinementSamples
                    : rasterScale_ * rasterScale_;
                uint8_t p3BasePaletteIndex = 0;
                double radianceSum[3]{};
                for (uint32_t sampleIndex = 0;
                     sampleIndex < sampleCount; ++sampleIndex) {
                    const LightingHdrSample* hdr = nullptr;
                    uint8_t paletteIndex = 0;
                    if (refined) {
                        const size_t sample = refinementBase + sampleIndex;
                        hdr = &refinementHdrSamples_[sample];
                        paletteIndex = refinementColor_[sample];
                    } else {
                        const uint32_t sx = sampleIndex % rasterScale_;
                        const uint32_t sy = sampleIndex / rasterScale_;
                        const size_t pixel =
                            static_cast<size_t>(y * rasterScale_ + sy) *
                                pitch_ + x * rasterScale_ + sx;
                        hdr = &lightingHdrSamples_[pixel];
                        paletteIndex = color_[pixel];
                    }
                    if (sampleIndex == 0)
                        p3BasePaletteIndex = paletteIndex;
                    if (hdr->generation == lightingSampleGeneration_) {
                        for (uint32_t channel = 0; channel < 3; ++channel)
                            radianceSum[channel] += hdr->radiance[channel];
                    } else {
                        const size_t paletteOffset =
                            static_cast<size_t>(paletteIndex) * 3u;
                        for (uint32_t channel = 0; channel < 3; ++channel)
                            radianceSum[channel] +=
                                linearPalette[paletteOffset + channel] /
                                65535.0;
                    }
                }

                if (temporalActive) {
                    temporalLighting::CurrentPixel current{};
                    const size_t pixel =
                        static_cast<size_t>(y) * pitch_ + x;
                    ambientOcclusion::GtaoSurfacePoint surface{};
                    double inverseDepth = 0.0;
                    if (makeGtaoSurfaceFromVisibility(
                            pixel, surface, inverseDepth) &&
                        surface.valid != 0 &&
                        pixel < visibilitySamples_.size()) {
                        const VisibilitySample& visibility =
                            visibilitySamples_[pixel];
                        if (visibility.preparedPrimitiveIndex <
                            prepared_.size()) {
                            const PreparedPrimitive& primitive =
                                prepared_[visibility.preparedPrimitiveIndex];
                            if (primitive.lightingAttributeIndex <
                                lightingAttributes_.size()) {
                                const LightingPrimitiveAttributes& attributes =
                                    lightingAttributes_[
                                        primitive.lightingAttributeIndex];
                                current.valid = 1;
                                current.instance_id = attributes.instanceId;
                                current.primitive_id = attributes.primitiveId;
                                current.geometry_revision =
                                    attributes.geometryRevision;
                                current.view_depth_m = surface.view_depth_m;
                                std::copy_n(surface.normal_world, 3,
                                            current.normal_world);
                            }
                        }
                    }
                    const uint8_t* motionRow =
                        reinterpret_cast<const uint8_t*>(
                            temporalMotionMap_.pixels) +
                        static_cast<size_t>(y) *
                            temporalMotionMap_.row_stride_bytes;
                    VoodkaEnhancedTemporalMotionV1 motion{};
                    std::memcpy(&motion,
                                motionRow + static_cast<size_t>(x) *
                                    sizeof(motion),
                                sizeof(motion));
                    std::copy_n(motion.motion_to_previous_pixels, 2,
                                current.motion_to_previous_pixels);
                    for (uint32_t channel = 0; channel < 3; ++channel)
                        current.radiance_linear_rgb[channel] =
                            static_cast<float>(radianceSum[channel] /
                                               sampleCount);
                    const size_t temporalPixel =
                        static_cast<size_t>(y) * pitch_ + x;
                    current.shadow_visibility =
                        temporalPixel < temporalShadowVisibility_.size()
                            ? temporalShadowVisibility_[temporalPixel]
                            : 1.0f;
                    temporalLighting::ResolvedPixel temporalResolved{};
                    temporalLighting::HistoryPixel& nextHistory =
                        temporalHistory_[temporalWriteIndex][logicalPixel];
                    if (temporalLighting::processPixelAccumulate(
                            temporalContext, current, x, y, temporalResolved,
                            nextHistory, rowTemporalStats) !=
                        temporalLighting::Result::Success) {
                        lightingFailure_.store(true,
                                               std::memory_order_relaxed);
                    } else {
                        for (uint32_t channel = 0; channel < 3; ++channel)
                            radianceSum[channel] =
                                temporalResolved.radiance_linear_rgb[channel] *
                                sampleCount;
                    }
                }

                uint32_t mappedLinearQ16[3]{};
                for (uint32_t channel = 0; channel < 3; ++channel) {
                    const double average = radianceSum[channel] / sampleCount;
                    const double mapped = toneMapLightingValue(average);
                    mappedLinearQ16[channel] = static_cast<uint32_t>(
                        std::lround(mapped * 65535.0));
                }
                uint8_t resolved = p3IndexedBaseLightingActive()
                    ? p3BasePaletteIndex
                    : outputMode_ == VK_ENHANCED_OUTPUT_ORDERED_DITHER
                        ? orderedDitherPaletteIndex(
                              mappedLinearQ16[0], mappedLinearQ16[1],
                              mappedLinearQ16[2], x, y)
                        : quantizeWorkingColor(
                              mappedLinearQ16[0], mappedLinearQ16[1],
                              mappedLinearQ16[2]);
                backbuffer_[static_cast<size_t>(y) * frame_->pitch + x] =
                    resolved;
                if (outputMode_ == VK_ENHANCED_OUTPUT_RGBA8) {
                    const size_t rgbaOffset = logicalPixel * 4u;
                    for (uint32_t channel = 0; channel < 3; ++channel)
                        rgbaOutput_[rgbaOffset + channel] =
                            workingComponentToSrgb(static_cast<uint16_t>(
                                mappedLinearQ16[channel]));
                    rgbaOutput_[rgbaOffset + 3u] = 255;
                }
            }
        });
        if (temporalLightingSettings_.enabled != 0) {
            temporalFrameProcessed_ = true;
            if (temporalActive &&
                !lightingFailure_.load(std::memory_order_relaxed)) {
                temporalHistoryMetadata_[temporalWriteIndex].key =
                    temporalContext.key;
                temporalHistoryMetadata_[temporalWriteIndex].valid = 1;
                temporalHistoryReadIndex_ = temporalWriteIndex;
            } else {
                invalidateTemporalHistory();
            }
            for (uint32_t y = 0; y < frame_->height; ++y) {
                const temporalLighting::Stats& row = temporalRowStats_[y];
                temporalFrameStats_.samples += row.samples;
                temporalFrameStats_.reused += row.reused;
                temporalFrameStats_.invalid_current += row.invalid_current;
                temporalFrameStats_.frame_key_reset += row.frame_key_reset;
                temporalFrameStats_.motion_rejected += row.motion_rejected;
                temporalFrameStats_.out_of_bounds += row.out_of_bounds;
                temporalFrameStats_.identity_rejected += row.identity_rejected;
                temporalFrameStats_.depth_rejected += row.depth_rejected;
                temporalFrameStats_.normal_rejected += row.normal_rejected;
            }
        }
    }

    // Resolve boundary: indexed/RGBA output and AA resolve consume the private
    // staging surfaces only after geometry preparation and raster succeed.
    void resolveToLogicalFramebuffer() {
        if (statsEnabled_ &&
            (activeAAMode_ == VK_ENHANCED_AA_COVERAGE4 ||
             activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE)) {
            frameAAStats_.covered_pixels = 0;
            frameAAStats_.resolved_edge_pixels = 0;
            for (uint32_t y = 0; y < frame_->height; ++y) {
                for (uint32_t x = 0; x < frame_->width; ++x) {
                    const size_t logicalPixel =
                        static_cast<size_t>(y) * frame_->width + x;
                    if (!coveragePixelFlags_.empty() &&
                        coveragePixelFlags_[logicalPixel] != 0)
                        ++frameAAStats_.covered_pixels;
                    const size_t first =
                        static_cast<size_t>(y * rasterScale_) * pitch_ +
                        x * rasterScale_;
                    bool edgePixel = false;
                    if (!workingColor_.empty()) {
                        for (uint32_t sy = 0; sy < rasterScale_; ++sy) {
                            for (uint32_t sx = 0; sx < rasterScale_; ++sx) {
                                const size_t pixel = first +
                                    static_cast<size_t>(sy) * pitch_ + sx;
                                for (uint32_t channel = 0; channel < 3; ++channel)
                                    edgePixel |= workingColor_[pixel * 3u + channel] !=
                                        workingColor_[first * 3u + channel];
                            }
                        }
                    } else {
                        const uint8_t firstIndex = color_[first];
                        for (uint32_t sy = 0; sy < rasterScale_; ++sy)
                            for (uint32_t sx = 0; sx < rasterScale_; ++sx)
                                edgePixel |= color_[first +
                                    static_cast<size_t>(sy) * pitch_ + sx] !=
                                    firstIndex;
                    }
                    if (edgePixel) ++frameAAStats_.resolved_edge_pixels;
                }
            }
        }
        if (lightingFrameActive_) {
            resolveLightingToLogicalFramebuffer();
            return;
        }
        if (outputMode_ != VK_ENHANCED_OUTPUT_INDEXED) {
            const uint32_t scale = rasterScale_;
            forEachLogicalResolveRow([this, scale](uint32_t y) {
                for (uint32_t x = 0; x < frame_->width; ++x) {
                    const size_t logicalPixel =
                        static_cast<size_t>(y) * frame_->width + x;
                    const uint32_t encodedSlot =
                        activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE
                            ? adaptiveCandidateMap_[logicalPixel] : 0;
                    const bool refined = encodedSlot != 0;
                    const size_t refinementBase = refined
                        ? static_cast<size_t>(encodedSlot - 1u) *
                            kAdaptiveRefinementSamples : 0;
                    const uint32_t sampleCount = refined
                        ? kAdaptiveRefinementSamples : scale * scale;
                    uint32_t indexedSum[3]{};
                    uint32_t workingSum[3]{};
                    uint8_t firstIndex = 0;
                    bool identicalIndices = true;
                    const bool preserveIndexedOutput =
                        outputMode_ == VK_ENHANCED_OUTPUT_RGBA8;
                    for (uint32_t sampleIndex = 0;
                         sampleIndex < sampleCount; ++sampleIndex) {
                        uint8_t index = 0;
                        size_t workingOffset = 0;
                        if (refined) {
                            const size_t sample = refinementBase + sampleIndex;
                            index = refinementColor_[sample];
                            workingOffset = sample * 3u;
                        } else {
                            const uint32_t sx = sampleIndex % scale;
                            const uint32_t sy = sampleIndex / scale;
                            const size_t pixel =
                                static_cast<size_t>(y * scale + sy) * pitch_ +
                                x * scale + sx;
                            index = color_[pixel];
                            workingOffset = pixel * 3u;
                        }
                        for (uint32_t channel = 0; channel < 3; ++channel) {
                            workingSum[channel] += refined
                                ? refinementWorkingColor_[workingOffset + channel]
                                : workingColor_[workingOffset + channel];
                            if (preserveIndexedOutput)
                                indexedSum[channel] +=
                                    paletteWorkingComponent(index, channel);
                        }
                        if (preserveIndexedOutput) {
                            if (sampleIndex == 0) firstIndex = index;
                            else if (index != firstIndex)
                                identicalIndices = false;
                        }
                    }
                    uint8_t resolved = 0;
                    if (preserveIndexedOutput) {
                        resolved = firstIndex;
                    }
                    if (preserveIndexedOutput && !identicalIndices) {
                        const uint32_t r =
                            (indexedSum[0] + sampleCount / 2) / sampleCount;
                        const uint32_t g =
                            (indexedSum[1] + sampleCount / 2) / sampleCount;
                        const uint32_t b =
                            (indexedSum[2] + sampleCount / 2) / sampleCount;
                        if (options_.color_space ==
                            VK_ENHANCED_COLOR_SPACE_COMPATIBILITY)
                            resolved = colorCubeLookupCompatibility(
                                static_cast<uint8_t>(r),
                                static_cast<uint8_t>(g),
                                static_cast<uint8_t>(b));
                        else
                            resolved = quantizeWorkingColor(r, g, b);
                    }
                    const size_t targetPixel =
                        static_cast<size_t>(y) * frame_->pitch + x;
                    if (outputMode_ == VK_ENHANCED_OUTPUT_ORDERED_DITHER) {
                        const uint32_t r =
                            (workingSum[0] + sampleCount / 2) / sampleCount;
                        const uint32_t g =
                            (workingSum[1] + sampleCount / 2) / sampleCount;
                        const uint32_t b =
                            (workingSum[2] + sampleCount / 2) / sampleCount;
                        resolved = orderedDitherPaletteIndex(r, g, b, x, y);
                    }
                    backbuffer_[targetPixel] = resolved;

                    if (outputMode_ == VK_ENHANCED_OUTPUT_RGBA8) {
                        const size_t rgbaOffset =
                            (static_cast<size_t>(y) * frame_->width + x) * 4u;
                        for (uint32_t channel = 0; channel < 3; ++channel) {
                            const uint16_t component = static_cast<uint16_t>(
                                (workingSum[channel] + sampleCount / 2) /
                                sampleCount);
                            rgbaOutput_[rgbaOffset + channel] =
                                workingComponentToSrgb(component);
                        }
                        rgbaOutput_[rgbaOffset + 3] = 255;
                    }
                }
            });
            return;
        }
        if (rasterScale_ == 1) {
            for (uint32_t y = 0; y < frame_->height; ++y)
                std::memcpy(backbuffer_ + static_cast<size_t>(y) * frame_->pitch,
                            color_.data() + static_cast<size_t>(y) * pitch_,
                            frame_->width);
            return;
        }
        const uint32_t scale = rasterScale_;
        const uint32_t sampleCount = scale * scale;
        forEachLogicalResolveRow([this, scale, sampleCount](uint32_t y) {
            for (uint32_t x = 0; x < frame_->width; ++x) {
                const size_t logicalPixel =
                    static_cast<size_t>(y) * frame_->width + x;
                const uint32_t encodedSlot =
                    activeAAMode_ == VK_ENHANCED_AA_ADAPTIVE
                        ? adaptiveCandidateMap_[logicalPixel] : 0;
                const bool refined = encodedSlot != 0;
                const size_t refinementBase = refined
                    ? static_cast<size_t>(encodedSlot - 1u) *
                        kAdaptiveRefinementSamples : 0;
                const uint32_t resolvedSampleCount = refined
                    ? kAdaptiveRefinementSamples : sampleCount;
                uint32_t sum[3]{};
                uint8_t firstIndex = 0;
                bool identicalIndices = true;
                for (uint32_t sampleIndex = 0;
                     sampleIndex < resolvedSampleCount; ++sampleIndex) {
                    uint8_t index = 0;
                    if (refined) {
                        index = refinementColor_[refinementBase + sampleIndex];
                    } else {
                        const uint32_t sx = sampleIndex % scale;
                        const uint32_t sy = sampleIndex / scale;
                        index = color_[(y * scale + sy) * pitch_ + x * scale + sx];
                    }
                    if (sampleIndex == 0) firstIndex = index;
                    else if (index != firstIndex) identicalIndices = false;
                    for (int channel = 0; channel < 3; ++channel)
                        sum[channel] += paletteWorkingComponent(
                            index, static_cast<uint32_t>(channel));
                }
                uint8_t resolved = firstIndex;
                if (!identicalIndices) {
                    const uint32_t r = (sum[0] + resolvedSampleCount / 2) /
                                       resolvedSampleCount;
                    const uint32_t g = (sum[1] + resolvedSampleCount / 2) /
                                       resolvedSampleCount;
                    const uint32_t b = (sum[2] + resolvedSampleCount / 2) /
                                       resolvedSampleCount;
                    if (options_.color_space == VK_ENHANCED_COLOR_SPACE_COMPATIBILITY)
                        resolved = colorCubeLookupCompatibility(
                            static_cast<uint8_t>(r), static_cast<uint8_t>(g),
                            static_cast<uint8_t>(b));
                    else
                        resolved = quantizeWorkingColor(r, g, b);
                }
                backbuffer_[static_cast<size_t>(y) * frame_->pitch + x] = resolved;
            }
        });
    }

    VoodkaEnhancedRendererOptions options_{VK_ENHANCED_RENDERER_EXACT, 1, 1,
                                           VK_ENHANCED_FILTER_BILINEAR, 0,
                                           VK_ENHANCED_COLOR_SPACE_COMPATIBILITY};
    VoodkaWaterRuntimeConfigV1 waterConfig_{
        VK_WATER_RUNTIME_CONFIG_V1_SIZE, VK_WATER_RUNTIME_CONFIG_VERSION_1,
        VK_WATER_RUNTIME_REFLECTION | VK_WATER_RUNTIME_CAUSTICS, 0, 0};
    VoodkaEnhancedAAConfigV1 aaConfig_{
        sizeof(VoodkaEnhancedAAConfigV1),
        VK_ENHANCED_AA_CONFIG_VERSION_1,
        VK_ENHANCED_AA_NONE,
        VK_ENHANCED_AA_SAMPLE_SHADING_BOUNDARIES |
            VK_ENHANCED_AA_SAMPLE_SHADING_MATERIAL_HINTS,
        0, 0};
    uint32_t activeAAMode_ = VK_ENHANCED_AA_NONE;
    uint32_t rasterScale_ = 1;
    uint32_t aaFallbackReason_ = VK_ENHANCED_AA_FALLBACK_NONE;
    qualityController::Controller qualityController_{};
    VoodkaEnhancedQualityControllerStatsV1 lastQualityControllerStats_{};
    bool hasLastQualityControllerStats_ = false;
    uint64_t qualityFrameSerial_ = 0;
    RendererClock::time_point qualityFrameStart_{};
    uint32_t qualityAppliedLevel_ = 0;
    uint32_t qualityAppliedActions_ = 0;
    uint32_t qualityMemoryActions_ = 0;
    uint32_t qualityFallbackReason_ =
        VK_ENHANCED_QUALITY_FALLBACK_NONE;
    uint64_t qualityRequiredStorageBytes_ = 0;
    uint64_t qualityMandatoryStorageBytes_ = 0;
    uint64_t qualityMemoryBudgetBytes_ = 0;
    bool qualityForceForwardPlus_ = false;
    bool qualityLowerLightingRateActive_ = false;
    sceneFrame::ContractStorage sceneFrameContract_{};
    bool sceneFrameContractActive_ = false;
    uint32_t sceneLightingProfile_ =
        VK_ENHANCED_SCENE_LIGHTING_PROFILE_DISABLED;
    uint32_t requestedSceneLightingProfile_ =
        VK_ENHANCED_SCENE_LIGHTING_PROFILE_DISABLED;
    uint32_t requestedCameraSourceColorSpace_ =
        VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT;
    bool sceneLightingProfileActivationFailed_ = false;
    bool gtaoUnsupportedVisibilityReported_ = false;
    const VoodkaEnhancedProjectedSceneProfileV1* projectedSceneProfile_ = nullptr;
    uint32_t sceneInputMode_ = VK_ENHANCED_SCENE_INPUT_MODE_PROJECTED;
    uint32_t sceneTransformMode_ =
        VK_ENHANCED_SCENE_TRANSFORM_MODE_LEGACY;
    bool cameraProjectionActive_ = false;
    VoodkaEnhancedCameraProjectionV1 cameraProjectionProfile_{};
    ProjectionParameters cameraProjection_ =
        sceneGeometry::makeVoodkaReferenceProjection(kLogicalWidth,
                                                     kLogicalHeight);
    double cameraDepthScale_ = 1.0;
    double cameraDepthOffset_ = kProjectionDepthOffset;
    double cameraDepthScaleToMeters_ = 1.0;
    uint64_t cameraGeometryLightingFrameId_ = 0;
    uint64_t sceneFrameId_ = 0;
    VoodkaRenderFrameContext* frame_ = nullptr;
    VoodkaRenderWorkerContext* worker_ = nullptr;
    VoodkaRenderFrameContext paletteFallbackFrameContext_{};
    VoodkaRenderWorkerContext paletteFallbackWorkerContext_{};
    bool paletteFallbackFrameContextValid_ = false;
    uint8_t* backbuffer_ = nullptr;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
    uint32_t pitch_ = 0;
    uint32_t tilesX_ = 0;
    uint32_t tilesY_ = 0;
    uint32_t frameTileSize_ = kTileSize;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    size_t testFrameMemoryBudgetBytes_ = kMaximumRendererFrameMemoryBytes;
    uint64_t testQualityFrameTimeNs_ = 0;
    uint64_t testMaximumLightTileIntersectionTests_ =
        kMaximumLightTileIntersectionTests;
    uint64_t testMaximumLightTileReferences_ = kMaximumTileReferences;
#endif
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    uint32_t benchmarkTileSize_ = 0;
    bool coarseTileRejectionForBenchmark_ = false;
    bool coarseTileRejectionOverrideSet_ = false;
    bool tileWorkProfileForBenchmark_ = false;
#endif
#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    bool benchmarkForceLightingBruteForce_ = false;
#endif
    bool activeFrame_ = false;
    bool fallback_ = false;
    bool enhancedFrameReady_ = false;
    uint32_t outputMode_ = VK_ENHANCED_OUTPUT_INDEXED;
    uint32_t postFilterMode_ = VK_ENHANCED_POST_FILTER_NONE;
    bool rgbaFrameReady_ = false;
    bool hasPresentPalette_ = false;
    std::array<uint8_t, 768> presentPaletteRgb6_{};
    std::array<uint8_t, 768> presentPaletteRgb8_{};
    std::array<uint16_t, 768> presentPaletteLinearQ16_{};
    lightingMath::ScreenRollLightingHistory screenRollLightingHistory_{};
    uint32_t p3ScreenRollHistorySceneId_ = 0;
    bool p3ScreenRollHistoryEnabled_ = false;
    bool p3ScreenRollHistoryPrewarmed_ = false;
    bool p3ScreenRollHistoryAttempted_ = false;
    bool statsEnabled_ = false;
    std::array<uint8_t, 768> framePaletteRgb6_{};
    bool expectedIndexedReady_ = false;
    bool hasLastStats_ = false;
    bool hasLastDepthStats_ = false;
    bool hasLastDepthStatsV2_ = false;
    bool hasLastAAStats_ = false;
    bool hasLastRefinementStats_ = false;
    uint64_t additionalProbePixelBudget_ =
        std::numeric_limits<uint64_t>::max();
    uint64_t renderFrameSerial_ = 0;
    VoodkaEnhancedRendererStats frameStats_{};
    VoodkaEnhancedRendererStats lastStats_{};
    VoodkaEnhancedDepthStatsV1 frameDepthStats_{};
    VoodkaEnhancedDepthStatsV1 lastDepthStats_{};
    VoodkaEnhancedDepthStatsV2 frameDepthStatsV2_{};
    VoodkaEnhancedDepthStatsV2 lastDepthStatsV2_{};
    VoodkaEnhancedAAStatsV1 frameAAStats_{};
    VoodkaEnhancedAAStatsV1 lastAAStats_{};
    bool hasLastTimingStats_ = false;
    bool hasLastLightingRateStats_ = false;
    VoodkaEnhancedTimingStatsV1 frameTimingStats_{};
    VoodkaEnhancedTimingStatsV1 lastTimingStats_{};
    VoodkaEnhancedLightingRateStatsV1 lastLightingRateStats_{};
    bool hasLastGeometryProfile_ = false;
    VoodkaEnhancedGeometryProfileV1 frameGeometryProfile_{};
    VoodkaEnhancedGeometryProfileV1 lastGeometryProfile_{};
    bool hasLastTileWorkProfile_ = false;
    VoodkaEnhancedTileWorkProfileV1 frameTileWorkProfile_{};
    VoodkaEnhancedTileWorkProfileV1 lastTileWorkProfile_{};
#if defined(VOODKA_REFERENCE_BUILD) || \
    defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    bool tileRasterProfileEnabled_ = false;
    bool hasLastTileRasterProfile_ = false;
    VoodkaEnhancedTileRasterProfileV1 frameTileRasterProfile_{};
    VoodkaEnhancedTileRasterProfileV1 lastTileRasterProfile_{};
#endif
    VoodkaEnhancedGeometryProfileV1 pendingSceneGeometryProfile_{};
    bool hasLastVisibilityStats_ = false;
    VoodkaEnhancedVisibilityStatsV1 visibilityStats_{};
    VoodkaEnhancedVisibilityStatsV1 lastVisibilityStats_{};
    std::array<RendererClock::time_point, 5> sceneProfileStageStarts_{};
    std::array<bool, 5> sceneProfileStageActive_{};
    std::array<bool, 5> sceneProfileStageInFrame_{};
    std::array<RendererClock::time_point, 5> p3StartupProfileStageStarts_{};
    std::array<bool, 5> p3StartupProfileStageActive_{};
    RendererClock::time_point p4SceneSubmitStageStart_{};
    bool p4SceneSubmitStageActive_ = false;
    uint64_t p4SceneSubmitWallNs_ = 0;
    VoodkaEnhancedRefinementStatsV1 frameRefinementStats_{};
    VoodkaEnhancedRefinementStatsV1 lastRefinementStats_{};
#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
    VoodkaEnhancedEwaStatsV1 frameEwaStats_{};
    VoodkaEnhancedEwaStatsV1 lastEwaStats_{};
#endif
    voodka::enhanced::PaletteQuantizer paletteQuantizer_;
    GeneratedMipCache mipCache_;
    VoodkaEnhancedLightingFrameV1 lightingFrame_{};
    VoodkaEnhancedLightingResolveV1 lightingResolve_{};
    std::array<uint16_t, kToneMapResolveTableEntryCount>
        toneMapResolveTable_{};
    uint32_t toneMapResolveTableToneMap_ = UINT32_MAX;
    bool toneMapResolveTableReady_ = false;
    bool lightingFrameActive_ = false;
    bool lightingRateLightsEligible_ = false;
    bool lightingEnvironmentBound_ = false;
    uint32_t lightingEnvironmentFlags_ = 0;
    uint32_t lightingEnvironmentMipCount_ = 0;
    std::array<lightingMath::Rgbd, 9> lightingDiffuseSh9_{};
    std::array<environmentLighting::Rgb32fEnvironmentView,
               VK_ENHANCED_LIGHTING_ENVIRONMENT_MAX_MIPS>
        lightingEnvironmentMips_{};
    std::array<double, VK_ENHANCED_LIGHTING_ENVIRONMENT_MAX_MIPS>
        lightingEnvironmentRoughness_{};
    VoodkaEnhancedLightingGtaoSettingsV1 lightingGtaoSettings_{
        sizeof(VoodkaEnhancedLightingGtaoSettingsV1),
        VK_ENHANCED_LIGHTING_GTAO_SETTINGS_VERSION_1,
        0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {0, 0, 0}};
    VoodkaEnhancedLightingGtaoSettingsV1 configuredGtaoSettings_{
        sizeof(VoodkaEnhancedLightingGtaoSettingsV1),
        VK_ENHANCED_LIGHTING_GTAO_SETTINGS_VERSION_1,
        0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {0, 0, 0}};
    VoodkaEnhancedTemporalLightingSettingsV1 temporalLightingSettings_{
        sizeof(VoodkaEnhancedTemporalLightingSettingsV1),
        VK_ENHANCED_TEMPORAL_LIGHTING_SETTINGS_VERSION_1,
        0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0};
    VoodkaEnhancedTemporalMotionMapV1 temporalMotionMap_{};
    bool temporalMotionMapBound_ = false;
    bool temporalShadingActive_ = false;
    bool temporalFrameProcessed_ = false;
    temporalLighting::FrameContext temporalFrameContext_{};
    uint32_t temporalFrameWriteIndex_ = 0;
    std::array<temporalLighting::HistoryMetadata, 2>
        temporalHistoryMetadata_{};
    uint32_t temporalHistoryReadIndex_ = 0;
    temporalLighting::Stats temporalFrameStats_{};
    std::array<temporalLighting::Stats, kLogicalHeight>
        temporalRowStats_{};
    VoodkaEnhancedTemporalLightingStatsV1 lastTemporalLightingStats_{};
    bool hasLastTemporalLightingStats_ = false;
    ambientOcclusion::GtaoSettings gtaoSettings_{};
    VoodkaEnhancedShadowSettingsV2 shadowSettings_{
        sizeof(VoodkaEnhancedShadowSettingsV2),
        VK_ENHANCED_SHADOW_SETTINGS_VERSION_2,
        kDefaultShadowMapWidth,
        kDefaultShadowMapHeight,
        1,
        0,
        0.5f,
        0.1f,
        kDefaultDirectionalShadowPaddingMeters,
        kDefaultSpotShadowNearMeters,
        {0, 0}};
    VoodkaEnhancedShadowSettingsV2 configuredShadowSettings_{
        sizeof(VoodkaEnhancedShadowSettingsV2),
        VK_ENHANCED_SHADOW_SETTINGS_VERSION_2,
        kDefaultShadowMapWidth,
        kDefaultShadowMapHeight,
        1,
        0,
        0.5f,
        0.1f,
        kDefaultDirectionalShadowPaddingMeters,
        kDefaultSpotShadowNearMeters,
        {0, 0}};
    VoodkaEnhancedRayShadowSettingsV1 rayShadowSettings_{
        sizeof(VoodkaEnhancedRayShadowSettingsV1),
        VK_ENHANCED_RAY_SHADOW_SETTINGS_VERSION_1,
        0,
        4,
        0,
        {0, 0, 0}};
    VoodkaEnhancedRayShadowSettingsV1 configuredRayShadowSettings_{
        sizeof(VoodkaEnhancedRayShadowSettingsV1),
        VK_ENHANCED_RAY_SHADOW_SETTINGS_VERSION_1,
        0,
        4,
        0,
        {0, 0, 0}};
    bool shadowUseDirectionalCascades_ = false;
    uint32_t shadowLightIndex_ = kNoLightingInput;
    bool shadowMapActive_ = false;
    bool rayShadowLightActive_ = false;
    bool rayShadowReady_ = false;
    bool shadowCacheValid_ = false;
    uint64_t shadowCachedSceneRevision_ = 0;
    uint64_t shadowCachedLightingRevision_ = 0;
    VoodkaEnhancedLightingLightV1 shadowCachedLight_{};
    VoodkaEnhancedShadowSettingsV2 shadowCachedSettings_{};
    bool shadowCachedDirectionalCascades_ = false;
    float shadowCachedConstantBiasMeters_ = 0.0f;
    float shadowCachedMaximumBiasMeters_ = 0.0f;
    float shadowCachedSlopeBiasScale_ = 0.0f;
    std::array<shadowMaps::View, 4> shadowViews_{};
    uint32_t shadowViewCount_ = 0;
    shadowMaps::BuildStats shadowCachedBuildStats_{};
    ShadowMapFrameStats frameShadowMapStats_{};
    ShadowMapFrameStats lastShadowMapStats_{};
    bool hasLastShadowMapStats_ = false;
    VoodkaEnhancedRayShadowStatsTestV1 frameRayShadowStats_{};
    VoodkaEnhancedRayShadowStatsTestV1 lastRayShadowStats_{};
    bool hasLastRayShadowStats_ = false;
    uint32_t rayTileCount_ = 0;
    mutable std::array<RayTileStats, kMaximumTileCount> rayTileStats_{};
    mutable std::atomic<uint64_t> shadowPcfTapCount_{0};
    mutable std::atomic<uint64_t> shadowCascadeBlendCount_{0};
    uint32_t lightingSampleGeneration_ = 0;
    std::atomic<bool> lightingFailure_{false};
    const voodka::EnhancedFilterKernels* filterKernels_ = nullptr;
    voodka::PerspectivePairKernel perspectivePairKernel_ = nullptr;
    std::vector<Command> commands_;
    std::vector<LightingCommandInput> lightingInputs_;
    std::vector<ShadowCasterKey> shadowCasterKeys_;
    std::vector<float> shadowDepth_;
    std::vector<rayShadows::Triangle> rayShadowTriangles_;
    rayShadows::TriangleBvh rayShadowBvh_;
    std::vector<VoodkaEnhancedLightingMaterialV1> lightingMaterials_;
    std::vector<lightingMath::SurfaceMapBinding> lightingSurfaceMaps_;
    std::vector<lightingMath::OcclusionMapBinding> lightingOcclusionMaps_;
    bool lightingOcclusionMapsBound_ = false;
    std::vector<lightingMath::PreparedGgxMaterial>
        lightingPreparedMaterials_;
    std::vector<VoodkaEnhancedLightingLightV1> lightingLights_;
    std::vector<PreparedLightingLight> lightingPreparedLights_;
    std::vector<lightTiles::TileReceiverBounds> lightingTileWorldBounds_;
    std::vector<uint32_t> lightingTileOffsets_;
    std::vector<uint32_t> lightingTileReferences_;
    bool lightingTileListsBruteForce_ = true;
    LightingTileListStats lightingTileListStats_{};
    LightingTileListStats lastLightingTileListStats_{};
    bool hasLastLightingTileListStats_ = false;
    uint32_t requestedLightingOpaqueMode_ =
        VK_ENHANCED_LIGHTING_OPAQUE_MODE_FORWARD_PLUS;
    bool visibilityBufferActive_ = false;
    bool hasLastVisibilityBufferStats_ = false;
    VisibilityBufferStats frameVisibilityBufferStats_{};
    VisibilityBufferStats lastVisibilityBufferStats_{};
    std::vector<VoodkaWaterSurfaceCommandV1> waterCommands_;
    bool waterSubmitted_ = false;
    std::vector<PreparedPrimitive> prepared_;
    std::vector<LightingPrimitiveAttributes> lightingAttributes_;
    std::vector<TriangleRasterSetup> triangleSetups_;
    std::vector<uint8_t> color_;
    std::vector<uint16_t> workingColor_;
    std::vector<uint8_t> rgbaOutput_;
    std::vector<uint8_t> expectedIndexedOutput_;
    std::vector<uint8_t> indexedFallbackSnapshot_;
    std::vector<uint8_t> indexedOverlayScratch_;
    std::vector<VoodkaRgba16LinearPremultiplied> spriteLinearScratch_;
    std::vector<float> spriteDepthScratch_;
    std::array<PendingLegacySprite, kMaximumPendingLegacySprites>
        pendingSprites_{};
    size_t pendingSpriteCount_ = 0;
    std::array<VoodkaLegacyIndexedSpanV1,
               kMaximumPendingLegacyIndexedSpans> pendingIndexedSpans_{};
    size_t pendingIndexedSpanCount_ = 0;
    bool pendingIndexedOverlaySnapshotReady_ = false;
    bool pendingCameraRevealMask_ = false;
    bool pendingSpriteFailure_ = false;
    bool pendingCameraSourceOverlaysForNextFrame_ = false;
    std::vector<uint8_t> rgbaPostFilterScratch_;
    std::vector<float> depth_;
    std::vector<VisibilitySample> visibilitySamples_;
    std::vector<ambientOcclusion::GtaoSurfacePoint> gtaoSurfacePoints_;
    std::vector<uint8_t> gtaoFactors_;
    std::vector<uint8_t> coveragePixelFlags_;
    std::vector<uint8_t> adaptiveCandidateFlags_;
    std::vector<uint32_t> adaptiveCandidateCost_;
    std::vector<uint32_t> adaptiveCandidateMap_;
    std::vector<uint8_t> refinementColor_;
    std::vector<uint16_t> refinementWorkingColor_;
    std::vector<LightingHdrSample> lightingHdrSamples_;
    std::vector<CoarseLightingSample> coarseLightingSamples_;
    std::vector<LightingHdrSample> refinementHdrSamples_;
    // Raster workers own disjoint pixels; each winner writes one visibility
    // value before the owner-thread temporal resolve reads the completed map.
    mutable std::vector<float> temporalShadowVisibility_;
    std::array<std::vector<temporalLighting::HistoryPixel>, 2>
        temporalHistory_{};
    std::vector<float> refinementDepth_;
    std::vector<uint32_t> tileCounts_;
    std::vector<uint32_t> tileOffsets_;
    std::vector<uint32_t> tileCursor_;
    std::vector<uint32_t> refs_;
    std::vector<TileRenderStats> tileStats_;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    bool testFailNextAAAllocation_ = false;
    bool testFailNextWater_ = false;
    bool testCaptureLightingSamples_ = false;
    std::vector<VoodkaEnhancedLightingSampleTestV1> testLightingSamples_;
#endif
    TileExecutor executor_;
};

EnhancedRenderer g_renderer;

} // namespace

extern "C" extern "C" uint32_t vk_enhanced_renderer_tiled(void) {
    return g_renderer.rendererTiled() ? 1u : 0u;
}

extern "C" int vk_enhanced_configure_water_v1(
    const VoodkaWaterRuntimeConfigV1* config) {
    return g_renderer.configureWater(config);
}

extern "C" uint32_t vk_enhanced_water_config_v1(
    VoodkaWaterRuntimeConfigV1* config) {
    return g_renderer.waterConfig(config);
}

int vk_enhanced_configure(const VoodkaEnhancedRendererOptions* options) {
    return options ? g_renderer.configure(*options) : 0;
}

extern "C" int vk_enhanced_configure_aa_v1(
    const VoodkaEnhancedAAConfigV1* config) {
    return config ? g_renderer.configureAA(*config) : 0;
}

extern "C" int vk_enhanced_configure_post_filter_v1(
    const VoodkaEnhancedPostFilterConfigV1* config) {
    return config ? g_renderer.configurePostFilter(*config) : 0;
}

extern "C" uint32_t vk_enhanced_get_last_aa_stats_v1(
    VoodkaEnhancedAAStatsV1* stats) {
    return g_renderer.getLastAAStats(stats);
}

extern "C" uint32_t vk_enhanced_get_last_timing_stats_v1(
    VoodkaEnhancedTimingStatsV1* stats) {
    return g_renderer.getLastTimingStats(stats);
}

extern "C" uint32_t vk_enhanced_get_last_refinement_stats_v1(
    VoodkaEnhancedRefinementStatsV1* stats) {
    return g_renderer.getLastRefinementStats(stats);
}

extern "C" int vk_enhanced_set_output_mode(uint32_t mode) {
    return g_renderer.setOutputMode(mode);
}

extern "C" uint32_t vk_submit_legacy_indexed_sprite_v1(
    const VoodkaLegacyIndexedSpriteV1* command) {
    return g_renderer.submitLegacyIndexedSprite(command);
}

extern "C" uint32_t vk_submit_legacy_indexed_span_batch_v1(
    const VoodkaLegacyIndexedSpanBatchV1* batch) {
    return g_renderer.submitLegacyIndexedSpanBatch(batch);
}

extern "C" uint32_t vk_capture_legacy_indexed_overlay_source_v1(
    const uint8_t* pixels, uint32_t byteLength) {
    return g_renderer.captureLegacyIndexedOverlaySource(pixels, byteLength);
}

extern "C" uint32_t vk_capture_legacy_indexed_reveal_mask_v1(
    const uint8_t* revealedFrame, uint32_t byteLength) {
    return g_renderer.captureLegacyIndexedRevealMask(revealedFrame,
                                                     byteLength);
}

extern "C" uint32_t vk_submit_sprite_v1(
    const VoodkaSpriteAssetViewV1* asset,
    const VoodkaSpriteCommandV1* command) {
    return g_renderer.submitSpriteV1(asset, command);
}

extern "C" uint32_t vk_submit_projected_sprite_polygon_v1(
    const VoodkaSpriteAssetViewV1* asset,
    const VoodkaSpriteCommandV1* command,
    const VoodkaSpriteProjectedPolygonV1* polygon) {
    return g_renderer.submitProjectedSpritePolygonV1(asset, command, polygon);
}

extern "C" uint32_t vk_submit_camera_sprite_quad_v1(
    const VoodkaSpriteAssetViewV1* asset,
    const VoodkaSpriteCommandV1* command,
    const VoodkaEnhancedCameraSpriteQuadV1* quad) {
    return g_renderer.submitCameraSpriteQuadV1(asset, command, quad);
}

extern "C" uint32_t vk_enhanced_take_rgba_frame(
    VoodkaEnhancedRgbaFrameV1* frame) {
    return g_renderer.takeRgbaFrame(frame);
}

extern "C" uint32_t vk_enhanced_prepare_present_frame(
    const uint8_t* indexedFrame, uint32_t rowStride,
    const uint8_t paletteRgb6[768]) {
    return g_renderer.preparePresentFrame(indexedFrame, rowStride,
                                          paletteRgb6);
}

extern "C" uint32_t vk_enhanced_prepare_present_frame_v1(
    const uint8_t* indexedFrame, uint32_t rowStride,
    const uint8_t paletteRgb6[768],
    const VoodkaRenderIndexedCompatibilityProfileV1* profile) {
    return g_renderer.preparePresentFrame(indexedFrame, rowStride,
                                          paletteRgb6, profile);
}

extern "C" uint64_t vk_enhanced_get_palette_epoch(void) {
    return g_renderer.paletteEpoch();
}

extern "C" void vk_enhanced_set_stats_enabled(int enabled) {
    g_renderer.setStatsEnabled(enabled != 0);
}

extern "C" uint32_t vk_enhanced_get_last_stats(
    VoodkaEnhancedRendererStats* stats) {
    return g_renderer.getLastStats(stats);
}

extern "C" uint32_t vk_enhanced_get_last_depth_stats_v1(
    VoodkaEnhancedDepthStatsV1* stats) {
    return g_renderer.getLastDepthStats(stats);
}

extern "C" uint32_t vk_enhanced_get_last_depth_stats_v2(
    VoodkaEnhancedDepthStatsV2* stats) {
    return g_renderer.getLastDepthStatsV2(stats);
}

extern "C" void vk_enhanced_profile_stage_v1(uint32_t stage,
                                               uint32_t begin) {
    g_renderer.profileStage(stage, begin);
}

extern "C" void vk_enhanced_profile_presentation_v1(
    uint64_t uploadNs, uint64_t drawNs, uint64_t presentNs) {
    g_renderer.profilePresentation(uploadNs, drawNs, presentNs);
}

extern "C" uint32_t vk_enhanced_get_last_geometry_profile_v1(
    VoodkaEnhancedGeometryProfileV1* profile) {
    return g_renderer.getLastGeometryProfile(profile);
}

extern "C" uint64_t vk_enhanced_take_p4_scene_submit_wall_ns_v1(void) {
    return g_renderer.takeP4SceneSubmitWallNs();
}

extern "C" uint32_t vk_enhanced_get_last_visibility_stats_v1(
    VoodkaEnhancedVisibilityStatsV1* stats) {
    return g_renderer.getLastVisibilityStats(stats);
}

#if defined(VOODKA_REFERENCE_BUILD) || \
    defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
extern "C" uint32_t vk_enhanced_get_last_tile_work_profile_v1(
    VoodkaEnhancedTileWorkProfileV1* profile) {
    return g_renderer.getLastTileWorkProfile(profile);
}

extern "C" uint32_t vk_enhanced_get_last_tile_raster_profile_v1(
    VoodkaEnhancedTileRasterProfileV1* profile) {
    return g_renderer.getLastTileRasterProfile(profile);
}
#endif

#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
extern "C" void vk_enhanced_get_last_ewa_stats(
    VoodkaEnhancedEwaStatsV1* stats) {
    g_renderer.getLastEwaStats(stats);
}

extern "C" uint32_t vk_enhanced_active_workers(void) {
    return g_renderer.activeWorkerCount();
}

extern "C" int vk_enhanced_set_tile_raster_profile_for_benchmark(
    int enabled) {
    return g_renderer.setTileRasterProfileForBenchmark(enabled);
}

#if defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
extern "C" void vk_enhanced_set_scalar_lighting_pairs_for_benchmark(
    int scalar) {
    g_scalarLightingPairOracle.store(scalar != 0,
                                    std::memory_order_release);
}

extern "C" int vk_enhanced_set_tile_batch_for_benchmark(uint32_t batchSize) {
    return g_renderer.setTileBatchForBenchmark(batchSize);
}

extern "C" int vk_enhanced_set_worker_diagnostics_for_benchmark(int enabled) {
    return g_renderer.setWorkerDiagnosticsForBenchmark(enabled);
}

extern "C" void vk_enhanced_reset_worker_diagnostics_for_benchmark(void) {
    g_renderer.resetWorkerDiagnosticsForBenchmark();
}

extern "C" uint32_t vk_enhanced_get_worker_diagnostics_for_benchmark(
    uint64_t* taskCounts, uint64_t* cpuTime100ns, uint64_t* wallTime100ns,
    uint64_t* cpuCycles, uint32_t capacity) {
    return g_renderer.getWorkerDiagnosticsForBenchmark(
        taskCounts, cpuTime100ns, wallTime100ns, cpuCycles, capacity);
}

extern "C" uint32_t vk_enhanced_benchmark_get_lighting_tile_list_stats(
    VoodkaEnhancedLightingTileListStatsTestV1* stats) {
    return g_renderer.getLightingTileListStatsForBenchmark(stats);
}

extern "C" uint32_t vk_enhanced_benchmark_get_visibility_buffer_stats(
    VoodkaEnhancedVisibilityBufferStatsTestV1* stats) {
    return g_renderer.getVisibilityBufferStatsForBenchmark(stats);
}

extern "C" uint32_t vk_enhanced_benchmark_get_shadow_map_stats(
    VoodkaEnhancedShadowMapStatsTestV1* stats) {
    return g_renderer.getShadowMapStats(stats);
}

extern "C" uint32_t vk_enhanced_benchmark_get_shadow_map_stats_v2(
    VoodkaEnhancedShadowMapStatsTestV2* stats) {
    return g_renderer.getShadowMapStatsV2(stats);
}

extern "C" uint32_t vk_enhanced_benchmark_get_ray_shadow_stats_v1(
    VoodkaEnhancedRayShadowStatsTestV1* stats) {
    return g_renderer.getRayShadowStatsV1(stats);
}

extern "C" int vk_enhanced_set_lighting_brute_force_for_benchmark(
    int enabled) {
    return g_renderer.setLightingBruteForceForBenchmark(enabled);
}
#endif

extern "C" int vk_enhanced_set_tile_size_for_benchmark(uint32_t tileSize) {
    return g_renderer.setTileSizeForBenchmark(tileSize);
}

extern "C" int vk_enhanced_set_coarse_tile_rejection_for_benchmark(
    int enabled) {
    return g_renderer.setCoarseTileRejectionForBenchmark(enabled);
}

extern "C" int vk_enhanced_set_tile_work_profile_for_benchmark(int enabled) {
    return g_renderer.setTileWorkProfileForBenchmark(enabled);
}

extern "C" int vk_enhanced_set_filter_backend(uint32_t backend) {
    if (!filterBackendAvailable(backend)) return 0;
    dispatch::setFilterBackendRequest(backend);
    dispatch::setPerspectiveBackendRequest(backend);
    return 1;
}

extern "C" int vk_enhanced_set_perspective_backend(uint32_t backend) {
    if (!filterBackendAvailable(backend)) return 0;
    dispatch::setPerspectiveBackendRequest(backend);
    return 1;
}

extern "C" uint32_t vk_enhanced_get_filter_backend(void) {
    return g_renderer.activeFilterBackend();
}

extern "C" uint32_t vk_enhanced_filter_backend_available(uint32_t backend) {
    return filterBackendAvailable(backend) ? 1u : 0u;
}

extern "C" void vk_enhanced_get_mip_cache_stats(
    VoodkaEnhancedMipCacheStats* stats) {
    g_renderer.getMipCacheStats(stats);
}
#endif

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
extern "C" void vk_enhanced_test_fail_next_worker_start(void) {
    g_renderer.testFailNextWorkerStartForTesting();
}

extern "C" void vk_enhanced_test_fail_next_aa_allocation(void) {
    g_renderer.testFailNextAAAllocationForTesting();
}

extern "C" void vk_enhanced_test_fail_next_water_v1(void) {
    g_renderer.testFailNextWaterForTesting();
}

extern "C" void vk_enhanced_test_set_quality_frame_time_ns(
    uint64_t frameTimeNs) {
    g_renderer.setQualityFrameTimeForTesting(frameTimeNs);
}

extern "C" int vk_enhanced_test_set_frame_memory_budget(uint64_t bytes) {
    return g_renderer.setFrameMemoryBudgetForTesting(bytes);
}

extern "C" int vk_enhanced_test_set_lighting_tile_list_budgets(
    uint64_t maximumWork, uint64_t maximumReferences) {
    return g_renderer.setLightingTileListBudgetsForTesting(
        maximumWork, maximumReferences);
}

extern "C" uint32_t vk_enhanced_test_verify_tone_map_resolve_table_v1(
    uint32_t toneMap, uint32_t* maximumSrgbByteDelta) {
    return g_renderer.verifyToneMapResolveTableForTesting(
        toneMap, maximumSrgbByteDelta);
}

extern "C" int vk_enhanced_test_capture_lighting_samples(int enabled) {
    return g_renderer.captureLightingSamplesForTesting(enabled);
}

extern "C" uint32_t vk_enhanced_test_get_lighting_tile_list_stats(
    VoodkaEnhancedLightingTileListStatsTestV1* stats) {
    return g_renderer.getLightingTileListStatsForTesting(stats);
}

extern "C" uint32_t vk_enhanced_test_get_visibility_buffer_stats(
    VoodkaEnhancedVisibilityBufferStatsTestV1* stats) {
    return g_renderer.getVisibilityBufferStatsForTesting(stats);
}

extern "C" uint32_t vk_enhanced_test_get_shadow_map_stats(
    VoodkaEnhancedShadowMapStatsTestV1* stats) {
    return g_renderer.getShadowMapStats(stats);
}

extern "C" uint32_t vk_enhanced_test_get_shadow_map_stats_v2(
    VoodkaEnhancedShadowMapStatsTestV2* stats) {
    return g_renderer.getShadowMapStatsV2(stats);
}

extern "C" uint32_t vk_enhanced_test_get_ray_shadow_stats_v1(
    VoodkaEnhancedRayShadowStatsTestV1* stats) {
    return g_renderer.getRayShadowStatsV1(stats);
}

extern "C" uint32_t vk_enhanced_test_get_lighting_tile_list_for_pixel(
    uint32_t x, uint32_t y, uint32_t* lightIndices,
    uint32_t lightIndexCapacity, uint32_t* lightCount) {
    return g_renderer.getLightingTileListForPixelForTesting(
        x, y, lightIndices, lightIndexCapacity, lightCount);
}

extern "C" uint32_t vk_enhanced_test_get_lighting_sample(
    uint32_t x, uint32_t y, VoodkaEnhancedLightingSampleTestV1* sample) {
    return g_renderer.getLightingSampleForTesting(x, y, sample);
}

extern "C" uint32_t vk_enhanced_test_get_lighting_radiance(
    uint32_t x, uint32_t y,
    VoodkaEnhancedLightingRadianceTestV1* radiance) {
    return g_renderer.getLightingRadianceForTesting(x, y, radiance);
}

extern "C" uint32_t vk_enhanced_test_active_tasks(void) {
    return g_renderer.activeTaskCount();
}

extern "C" void vk_enhanced_test_set_scalar_uv_oracle(int enabled) {
    g_scalarUvOracle.store(enabled != 0, std::memory_order_release);
}

extern "C" void vk_enhanced_test_set_scalar_lighting_pair_oracle(
    int enabled) {
    g_scalarLightingPairOracle.store(enabled != 0,
                                    std::memory_order_release);
}

extern "C" uint64_t vk_enhanced_test_lighting_pair_batches(void) {
    return g_lightingPairBatchCount.load(std::memory_order_relaxed);
}

extern "C" uint64_t vk_enhanced_test_perspective_pair_batches(void) {
    return g_perspectivePairBatchCount.load(std::memory_order_relaxed);
}

extern "C" void vk_enhanced_test_get_palette_entry(
    uint32_t index, uint8_t displayRgb[3], uint16_t linearRgb[3]) {
    g_renderer.testGetPaletteEntry(index, displayRgb, linearRgb);
}

extern "C" uint32_t vk_enhanced_test_get_mip_level(
    uint64_t textureIdentity, uint32_t levelIndex, uint32_t* width,
    uint32_t* height, uint32_t* componentBytes, const void** data,
    uint64_t* byteLength) {
    return g_renderer.testGetMipLevel(
        textureIdentity, levelIndex, width, height, componentBytes, data,
        byteLength);
}

extern "C" uint32_t vk_enhanced_test_verify_palette_quantizer(void) {
    return g_renderer.testVerifyPaletteQuantizer();
}

extern "C" uint32_t vk_enhanced_test_verify_perspective_math(void) {
    return verifyPerspectiveRecoveryMath();
}
extern "C" uint32_t vk_enhanced_test_verify_triangle_edge_bounds(void) {
    ScreenVertex vertices[3]{};
    vertices[0].x = -kMaximumSafeTriangleCoordinate;
    vertices[0].y = -kMaximumSafeTriangleCoordinate;
    vertices[1].x = kMaximumSafeTriangleCoordinate;
    vertices[1].y = -kMaximumSafeTriangleCoordinate;
    vertices[2].x = -kMaximumSafeTriangleCoordinate;
    vertices[2].y = kMaximumSafeTriangleCoordinate;
    const int64_t span =
        static_cast<int64_t>(kMaximumSafeTriangleCoordinate) * 2;
    const int64_t expectedArea = span * span;
    if (!areTriangleCoordinatesSafeForEdgeMath(vertices) ||
        edgeFunction(vertices[0], vertices[1], vertices[2].x, vertices[2].y) !=
            expectedArea)
        return 0;
    vertices[2].x = kMaximumSafeTriangleCoordinate + 1;
    return areTriangleCoordinatesSafeForEdgeMath(vertices) ? 0u : 1u;
}
extern "C" const VoodkaRenderFrameDescV1*
vk_enhanced_test_scene_frame_desc_v1(void) {
    return g_renderer.testSceneFrameDescV1();
}
extern "C" const VoodkaEnhancedTextureViewV1*
vk_enhanced_test_scene_texture_view_v1(uint32_t slot) {
    return g_renderer.testSceneTextureViewV1(slot);
}
#endif

extern "C" int vk_enhanced_begin_frame(VoodkaRenderFrameContext* frame,
                                        VoodkaRenderWorkerContext* worker) {
    return g_renderer.beginFrame(frame, worker);
}

extern "C" int vk_enhanced_begin_frame_v1(
    VoodkaRenderFrameContext* frame, VoodkaRenderWorkerContext* worker,
    const VoodkaEnhancedFrameQualityV1* quality) {
    return g_renderer.beginFrameV1(frame, worker, quality);
}

extern "C" uint32_t vk_enhanced_configure_quality_controller_v1(
    const VoodkaEnhancedQualityControllerSettingsV1* settings) {
    return g_renderer.configureQualityControllerV1(settings);
}

extern "C" uint32_t vk_enhanced_reset_quality_controller_v1(void) {
    return g_renderer.resetQualityController();
}

extern "C" uint32_t vk_enhanced_get_quality_controller_stats_v1(
    VoodkaEnhancedQualityControllerStatsV1* stats) {
    return g_renderer.getQualityControllerStatsV1(stats);
}

extern "C" uint32_t vk_enhanced_get_lighting_rate_stats_v1(
    VoodkaEnhancedLightingRateStatsV1* stats) {
    return g_renderer.getLightingRateStatsV1(stats);
}

extern "C" int vk_enhanced_begin_projected_scene_frame_v1(
    VoodkaRenderFrameContext* frame, VoodkaRenderWorkerContext* worker,
    uint32_t sceneId) {
    return g_renderer.beginProjectedSceneFrameV1(frame, worker, sceneId);
}

extern "C" int vk_enhanced_set_scene_input_mode_v1(uint32_t mode) {
    return g_renderer.setSceneInputModeV1(mode);
}

extern "C" int vk_enhanced_set_scene_transform_mode_v1(uint32_t mode) {
    return g_renderer.setSceneTransformModeV1(mode);
}

extern "C" int vk_enhanced_transform_scene_vertices_v1(
    const VoodkaEnhancedSceneTransformInputV1* input) {
    return g_renderer.transformSceneVerticesV1(input);
}

extern "C" int vk_enhanced_transform_scene_vertices_v2(
    const VoodkaEnhancedSceneTransformInputV2* input) {
    return g_renderer.transformSceneVerticesV2(input);
}

extern "C" int vk_enhanced_begin_scene_input_frame_v1(
    VoodkaRenderFrameContext* frame, VoodkaRenderWorkerContext* worker,
    const VoodkaEnhancedCameraProjectionV1* projection) {
    return g_renderer.beginSceneInputFrameV1(frame, worker, projection);
}

extern "C" void vk_enhanced_submit_projected_triangle_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exactTriangle,
    const VoodkaRenderMaterial* material) {
    g_renderer.submitProjectedTriangleV1(worker, exactTriangle, material);
}

extern "C" void vk_enhanced_submit_camera_triangle_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exactTriangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedCameraTriangleInputV1* input) {
    g_renderer.submitCameraTriangleV1(
        worker, exactTriangle, material, input);
}

extern "C" void vk_enhanced_submit_camera_triangle_v2(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exactTriangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedCameraTriangleInputV2* input) {
    g_renderer.submitCameraTriangleV2(
        worker, exactTriangle, material, input);
}

extern "C" void vk_enhanced_submit_camera_triangle_v3(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exactTriangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedCameraTriangleInputV3* input) {
    g_renderer.submitCameraTriangleV3(
        worker, exactTriangle, material, input);
}

extern "C" int vk_enhanced_begin_scene_frame_v1(
    VoodkaRenderFrameContext* frame, VoodkaRenderWorkerContext* worker,
    uint32_t sceneId, uint32_t modPos, uint32_t retraceDelta,
    const uint64_t* textureBases, uint32_t textureCount,
    const VoodkaVrWorldProfileV1* worldProfile) {
    return g_renderer.beginSceneFrameV1(
        frame, worker, sceneId, modPos, retraceDelta, textureBases,
        textureCount, worldProfile);
}

extern "C" uint32_t vk_enhanced_set_scene_lighting_profile_v1(
    uint32_t profile) {
    return g_renderer.setSceneLightingProfileV1(profile);
}

extern "C" uint32_t vk_enhanced_prepare_scene_v1(uint32_t sceneId) {
    return g_renderer.prepareSceneV1(sceneId);
}

extern "C" uint32_t
vk_enhanced_scene_lighting_profile_activation_failed_v1(void) {
    return g_renderer.sceneLightingProfileActivationFailedV1();
}

extern "C" uint32_t vk_enhanced_submit_water_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaWaterSurfaceCommandV1* command) {
    return g_renderer.submitWater(worker, command);
}

extern "C" void vk_enhanced_submit_triangle(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exactTriangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedTriangleInput* input) {
    g_renderer.submitTriangle(worker, exactTriangle, material, input);
}

extern "C" void vk_enhanced_submit_triangle_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exactTriangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedTriangleInput* input,
    const VoodkaEnhancedTextureViewV1* textureView,
    const VoodkaEnhancedSamplerStateV1* samplerState) {
    g_renderer.submitTriangleV1(worker, exactTriangle, material, input,
                                textureView, samplerState);
}

extern "C" void vk_enhanced_submit_triangle_v2(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exactTriangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedTriangleInput* input,
    const VoodkaEnhancedTextureViewV1* textureView,
    const VoodkaEnhancedSamplerStateV2* samplerState) {
    g_renderer.submitTriangleV2(worker, exactTriangle, material, input,
                                textureView, samplerState);
}

extern "C" uint32_t vk_enhanced_prepare_mesh_clip_outcodes_v1(
    VoodkaRenderWorkerContext* worker, const int32_t* cameraXYZ,
    uint32_t vertexCount, uint8_t* outcodes, uint32_t outcodeCapacity,
    uint32_t* instanceOutcode) {
    return g_renderer.prepareMeshClipOutcodesV1(
        worker, cameraXYZ, vertexCount, outcodes, outcodeCapacity,
        instanceOutcode);
}

extern "C" void vk_enhanced_submit_triangle_v3(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exactTriangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedTriangleInputV2* input) {
    g_renderer.submitTriangleV3(worker, exactTriangle, material, input);
}

extern "C" void vk_enhanced_submit_lighting_triangle_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exactTriangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedTriangleInputV2* cameraInput,
    const VoodkaEnhancedLightingTriangleV1* lightingInput) {
    g_renderer.submitLightingTriangleV1(
        worker, exactTriangle, material, cameraInput, lightingInput);
}

extern "C" uint32_t vk_enhanced_set_lighting_frame_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaEnhancedLightingFrameV1* frame,
    const VoodkaEnhancedLightingResolveV1* resolve) {
    return g_renderer.setLightingFrameV1(worker, frame, resolve);
}

extern "C" uint32_t vk_enhanced_lighting_frame_active_v1(
    VoodkaRenderWorkerContext* worker) {
    return g_renderer.lightingFrameActiveV1(worker);
}

extern "C" uint32_t vk_enhanced_get_p2_camera_position_world_m_v1(
    VoodkaRenderWorkerContext* worker, float world_position_m[3]) {
    return g_renderer.getP2CameraPositionWorldMetersV1(
        worker, world_position_m);
}

extern "C" uint32_t vk_enhanced_get_vr_world_camera_position_world_m_v1(
    VoodkaRenderWorkerContext* worker, float world_position_m[3]) {
    return g_renderer.getVrWorldCameraPositionWorldMetersV1(
        worker, world_position_m);
}

extern "C" uint32_t vk_enhanced_set_lighting_surface_maps_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaEnhancedLightingSurfaceMapsV1* maps,
    uint32_t map_count) {
    return g_renderer.setLightingSurfaceMapsV1(worker, maps, map_count);
}

extern "C" uint32_t vk_enhanced_set_lighting_opaque_mode_v1(
    VoodkaRenderWorkerContext* worker, uint32_t mode) {
    return g_renderer.setLightingOpaqueModeV1(worker, mode);
}

extern "C" uint32_t vk_enhanced_configure_lighting_shadows_v1(
    const VoodkaEnhancedShadowSettingsV1* settings) {
    return g_renderer.configureLightingShadowsV1(settings);
}

extern "C" uint32_t vk_enhanced_configure_lighting_shadows_v2(
    const VoodkaEnhancedShadowSettingsV2* settings) {
    return g_renderer.configureLightingShadowsV2(settings);
}

extern "C" uint32_t vk_enhanced_configure_lighting_ray_shadows_v1(
    const VoodkaEnhancedRayShadowSettingsV1* settings) {
    return g_renderer.configureLightingRayShadowsV1(settings);
}

extern "C" uint32_t vk_enhanced_set_lighting_environment_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaEnhancedLightingEnvironmentV1* environment) {
    return g_renderer.setLightingEnvironmentV1(worker, environment);
}

extern "C" uint32_t vk_enhanced_set_lighting_occlusion_maps_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaEnhancedLightingOcclusionMapV1* maps,
    uint32_t map_count) {
    return g_renderer.setLightingOcclusionMapsV1(worker, maps, map_count);
}

extern "C" uint32_t vk_enhanced_configure_lighting_gtao_v1(
    const VoodkaEnhancedLightingGtaoSettingsV1* settings) {
    return g_renderer.configureLightingGtaoV1(settings);
}

extern "C" uint32_t vk_enhanced_configure_temporal_lighting_v1(
    const VoodkaEnhancedTemporalLightingSettingsV1* settings) {
    return g_renderer.configureTemporalLightingV1(settings);
}

extern "C" uint32_t vk_enhanced_set_temporal_motion_map_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaEnhancedTemporalMotionMapV1* motion_map) {
    return g_renderer.setTemporalMotionMapV1(worker, motion_map);
}

extern "C" uint32_t vk_enhanced_reset_temporal_lighting_v1(void) {
    return g_renderer.resetTemporalLighting();
}

extern "C" uint32_t vk_enhanced_get_last_temporal_lighting_stats_v1(
    VoodkaEnhancedTemporalLightingStatsV1* stats) {
    return g_renderer.getLastTemporalLightingStats(stats);
}

extern "C" uint32_t vk_enhanced_preload_lighting_environment_tables_v1(void) {
    return g_renderer.preloadLightingEnvironmentTablesV1();
}

extern "C" uint32_t vk_enhanced_prepare_vr_world_normals_v1(
    VoodkaRenderWorkerContext* worker, const uint8_t* arenaBase,
    uint32_t objectOffset) {
    return g_renderer.prepareVrWorldNormalsV1(
        worker, arenaBase, objectOffset);
}

extern "C" void vk_enhanced_submit_vr_world_lighting_triangle_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exactTriangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedTriangleInputV2* cameraInput,
    const VoodkaEnhancedVrWorldLightingTriangleV1* lightingInput) {
    g_renderer.submitVrWorldLightingTriangleV1(
        worker, exactTriangle, material, cameraInput, lightingInput);
}

extern "C" void vk_enhanced_vr_world_attribute_failure_v1(
    VoodkaRenderWorkerContext* worker) {
    g_renderer.failVrWorldAttributeFrame(worker);
}

extern "C" uint32_t vk_enhanced_prepare_p2_world_normals_v1(
    VoodkaRenderWorkerContext* worker, const uint8_t* arenaBase,
    uint32_t objectOffset) {
    return vk_enhanced_prepare_vr_world_normals_v1(
        worker, arenaBase, objectOffset);
}

extern "C" void vk_enhanced_submit_p2_lighting_triangle_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exactTriangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedTriangleInputV2* cameraInput,
    const VoodkaEnhancedP2LightingTriangleV1* lightingInput) {
    vk_enhanced_submit_vr_world_lighting_triangle_v1(
        worker, exactTriangle, material, cameraInput, lightingInput);
}

extern "C" void vk_enhanced_p2_attribute_failure_v1(
    VoodkaRenderWorkerContext* worker) {
    vk_enhanced_vr_world_attribute_failure_v1(worker);
}

extern "C" void vk_enhanced_submit_point(
    VoodkaRenderWorkerContext* worker, const int32_t cameraXYZ[3],
    const int32_t screenXY[2], uint32_t color) {
    g_renderer.submitPoint(worker, cameraXYZ, screenXY, color);
}

extern "C" void vk_enhanced_end_frame(VoodkaRenderFrameContext* frame,
                                       VoodkaRenderWorkerContext* worker) {
    g_renderer.endFrame(frame, worker);
}

extern "C" uint32_t vk_enhanced_p3_history_begin_copy_v1(
    uint32_t slot_count) {
    return g_renderer.beginP3ScreenRollHistoryCopyV1(slot_count);
}

extern "C" uint32_t vk_enhanced_p3_history_record_row_v1(
    uint32_t destination_y, uint32_t logical_slot,
    const uint8_t* source_segment, uint64_t packed_span) {
    return g_renderer.recordP3ScreenRollHistoryRowV1(
        destination_y, logical_slot, source_segment, packed_span);
}

extern "C" void vk_enhanced_p3_history_rotate_v1(void) {
    g_renderer.rotateP3ScreenRollLightingHistoryV1();
}
