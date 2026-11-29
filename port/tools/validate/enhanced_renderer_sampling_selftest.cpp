#include "enhanced_renderer_test_support.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace voodka::test::enhanced_renderer {
namespace {
// BEGIN unchanged sampling test bodies
bool testPaletteAwareMipGeneration() {
    setVgaPalette();
    const auto repeatSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_NEAREST, VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT);
    const auto clampSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_NEAREST, VK_ENHANCED_WRAP_CLAMP,
        VK_ENHANCED_WRAP_CLAMP);
    const Options displayOptions{
        1, 0, VK_ENHANCED_FILTER_NEAREST, 1, false, false,
        VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB};

    auto getLevel = [](uint64_t identity, uint32_t expectedWidth,
                       uint32_t expectedHeight, uint32_t expectedComponentBytes,
                       const void** data, uint64_t* bytes) {
        uint32_t width = 0;
        uint32_t height = 0;
        uint32_t componentBytes = 0;
        if (!vk_enhanced_test_get_mip_level(identity, 0, &width, &height,
                                            &componentBytes, data, bytes))
            return false;
        return width == expectedWidth && height == expectedHeight &&
               componentBytes == expectedComponentBytes;
    };

    const std::array<uint8_t, 3> oddTexture{0, 0, 63};
    auto oddView = makeTextureView(oddTexture.data(), oddTexture.size(), 3, 1, 3);
    oddView.palette_identity = 0x564f4f4400000101ull;
    const TriangleJob oddJob{simpleTriangle(5550), oddTexture.data()};
    Surface repeatSurface(0), repeatBaseline(0);
    if (!check(renderWithView({oddJob}, oddView, &repeatSampler,
                              displayOptions, repeatSurface),
               "mip repeat edge", "repeat-edge mip generation failed"))
        return false;
    auto uncachedOddView = oddView;
    uncachedOddView.palette_identity = 0;
    if (!check(renderWithView({oddJob}, uncachedOddView, &repeatSampler,
                             displayOptions, repeatBaseline) &&
               repeatSurface.logicalPixels() == repeatBaseline.logicalPixels(),
               "mip output compatibility", "building a chain changed base-level output"))
        return false;
    VoodkaEnhancedMipCacheStats statsAfterRepeat{};
    vk_enhanced_get_mip_cache_stats(&statsAfterRepeat);
    const void* repeatData = nullptr;
    uint64_t repeatBytes = 0;
    if (!check(getLevel(oddView.palette_identity, 2, 1, 1,
                        &repeatData, &repeatBytes) && repeatBytes == 6,
               "mip dimensions", "odd-sized texture did not produce ceil-halved RGB8 levels"))
        return false;
    const auto* repeatRgb = static_cast<const uint8_t*>(repeatData);
    uint8_t displayZero[3]{};
    uint16_t linearZero[3]{};
    uint8_t displayEdge[3]{};
    uint16_t linearEdge[3]{};
    vk_enhanced_test_get_palette_entry(0, displayZero, linearZero);
    vk_enhanced_test_get_palette_entry(63, displayEdge, linearEdge);
    for (uint32_t channel = 0; channel < 3; ++channel) {
        const uint8_t expected = static_cast<uint8_t>(
            (static_cast<uint32_t>(displayZero[channel]) +
             displayEdge[channel] + 1u) / 2u);
        if (!check(repeatRgb[3u + channel] == expected,
                   "mip repeat edge", "odd repeat edge was not filtered across the seam"))
            return false;
    }
    Surface repeatHit(0);
    if (!check(renderWithView({oddJob}, oddView, &repeatSampler,
                              displayOptions, repeatHit),
               "mip cache hit", "cached chain could not be reused"))
        return false;
    VoodkaEnhancedMipCacheStats statsAfterHit{};
    vk_enhanced_get_mip_cache_stats(&statsAfterHit);
    if (!check(statsAfterHit.builds == statsAfterRepeat.builds &&
               statsAfterHit.hits > statsAfterRepeat.hits,
               "mip cache hit", "repeated resource did not reuse its generated chain"))
        return false;

    Surface clampSurface(0);
    if (!check(renderWithView({oddJob}, oddView, &clampSampler,
                              displayOptions, clampSurface),
               "mip clamp edge", "clamp-edge mip generation failed"))
        return false;
    const void* clampData = nullptr;
    uint64_t clampBytes = 0;
    if (!check(getLevel(oddView.palette_identity, 2, 1, 1,
                        &clampData, &clampBytes),
               "mip clamp edge", "wrap mode was not part of the mip cache key"))
        return false;
    const auto* clampRgb = static_cast<const uint8_t*>(clampData);
    for (uint32_t channel = 0; channel < 3; ++channel) {
        if (!check(clampRgb[3u + channel] == displayEdge[channel],
                   "mip clamp edge", "clamped odd edge did not replicate its final texel"))
            return false;
    }

    const std::array<uint8_t, 4> transformedTexture{0, 1, 2, 3};
    auto transformedView = makeTextureView(
        transformedTexture.data(), transformedTexture.size(), 2, 2, 2);
    transformedView.palette_identity = 0x564f4f4400000202ull;
    transformedView.palette_epoch = 9;
    transformedView.index_offset = 1;
    transformedView.transform_flags = VK_ENHANCED_TEXTURE_TRANSFORM_INDEX_OFFSET;
    const TriangleJob transformedJob{
        simpleTriangle(5550), transformedTexture.data()};
    Surface transformedDisplay(0);
    if (!check(renderWithView({transformedJob}, transformedView, &repeatSampler,
                              displayOptions, transformedDisplay),
               "mip transform order", "transformed texture chain failed"))
        return false;
    const void* transformedData = nullptr;
    uint64_t transformedBytes = 0;
    if (!check(getLevel(transformedView.palette_identity, 1, 1, 1,
                        &transformedData, &transformedBytes) && transformedBytes == 3,
               "mip transform order", "transformed 2x2 chain has wrong dimensions"))
        return false;
    const auto* transformedRgb = static_cast<const uint8_t*>(transformedData);
    uint32_t expectedDisplay[3]{};
    for (uint32_t index = 1; index <= 4; ++index) {
        uint8_t display[3]{};
        uint16_t linear[3]{};
        vk_enhanced_test_get_palette_entry(index, display, linear);
        for (uint32_t channel = 0; channel < 3; ++channel)
            expectedDisplay[channel] += display[channel];
    }
    for (uint32_t channel = 0; channel < 3; ++channel) {
        expectedDisplay[channel] = (expectedDisplay[channel] + 2u) / 4u;
        if (!check(transformedRgb[channel] == expectedDisplay[channel],
                   "mip transform order", "index offset was not applied before palette lookup"))
            return false;
    }

    const auto previousDisplay = std::array<uint8_t, 3>{
        transformedRgb[0], transformedRgb[1], transformedRgb[2]};
    g_palette[3] = static_cast<uint8_t>((g_palette[3] + 19u) % 64u);
    Surface paletteChangedSurface(0);
    if (!check(renderWithView({transformedJob}, transformedView, &repeatSampler,
                              displayOptions, paletteChangedSurface),
               "mip palette epoch", "palette change prevented base-level rendering"))
        return false;
    VoodkaEnhancedMipCacheStats statsAfterPaletteChange{};
    vk_enhanced_get_mip_cache_stats(&statsAfterPaletteChange);
    if (!check(statsAfterPaletteChange.builds > statsAfterHit.builds,
               "mip palette epoch", "renderer palette epoch did not rebuild dependent mips"))
        return false;
    const void* changedData = nullptr;
    uint64_t changedBytes = 0;
    if (!check(getLevel(transformedView.palette_identity, 1, 1, 1,
                        &changedData, &changedBytes),
               "mip palette epoch", "updated palette chain was not cached"))
        return false;
    const auto* changedRgb = static_cast<const uint8_t*>(changedData);
    if (!check(!std::equal(previousDisplay.begin(), previousDisplay.end(), changedRgb),
               "mip palette epoch", "palette edit left cached mip colors stale"))
        return false;

    Options linearOptions = displayOptions;
    linearOptions.colorSpace = VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT;
    Surface linearSurface(0);
    if (!check(renderWithView({transformedJob}, transformedView, &repeatSampler,
                              linearOptions, linearSurface),
               "mip linear storage", "linear-light chain failed to generate"))
        return false;
    const void* linearData = nullptr;
    uint64_t linearBytes = 0;
    if (!check(getLevel(transformedView.palette_identity, 1, 1, 2,
                        &linearData, &linearBytes) && linearBytes == 6,
               "mip linear storage", "linear-light chain did not retain Q16 components"))
        return false;
    uint32_t expectedLinear[3]{};
    for (uint32_t index = 1; index <= 4; ++index) {
        uint8_t display[3]{};
        uint16_t linear[3]{};
        vk_enhanced_test_get_palette_entry(index, display, linear);
        for (uint32_t channel = 0; channel < 3; ++channel)
            expectedLinear[channel] += linear[channel];
    }
    const auto* linearQ16 = static_cast<const uint16_t*>(linearData);
    for (uint32_t channel = 0; channel < 3; ++channel) {
        expectedLinear[channel] = (expectedLinear[channel] + 2u) / 4u;
        if (!check(linearQ16[channel] == expectedLinear[channel],
                   "mip supersampled reference", "2x2 linear mip differs from its exact box average"))
            return false;
    }

    Options compatibilityOptions = displayOptions;
    compatibilityOptions.colorSpace = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY;
    Surface compatibilitySurface(0);
    if (!check(renderWithView({transformedJob}, transformedView, &repeatSampler,
                              compatibilityOptions, compatibilitySurface),
               "mip compatibility", "compatibility-domain chain failed to generate"))
        return false;
    const void* compatibilityData = nullptr;
    uint64_t compatibilityBytes = 0;
    if (!check(getLevel(transformedView.palette_identity, 1, 1, 1,
                        &compatibilityData, &compatibilityBytes) &&
               compatibilityBytes == 3,
               "mip compatibility", "compatibility chain used the wrong component size"))
        return false;
    const auto* compatibilityRgb =
        static_cast<const uint8_t*>(compatibilityData);
    uint32_t expectedCompatibility[3]{};
    for (uint32_t index = 1; index <= 4; ++index)
        for (uint32_t channel = 0; channel < 3; ++channel)
            expectedCompatibility[channel] += g_palette[index * 3u + channel];
    for (uint32_t channel = 0; channel < 3; ++channel) {
        expectedCompatibility[channel] =
            (expectedCompatibility[channel] + 2u) / 4u;
        if (!check(compatibilityRgb[channel] == expectedCompatibility[channel],
                   "mip compatibility", "legacy working palette values were not preserved"))
            return false;
    }

    VoodkaEnhancedMipCacheStats beforeEviction{};
    vk_enhanced_get_mip_cache_stats(&beforeEviction);
    std::vector<std::vector<uint8_t>> largeTextures;
    largeTextures.reserve(9);
    for (uint32_t i = 0; i < 9; ++i) {
        largeTextures.emplace_back(1024u * 1024u, static_cast<uint8_t>(i));
        auto largeView = makeTextureView(
            largeTextures.back().data(), largeTextures.back().size(),
            1024, 1024, 1024);
        largeView.palette_identity = 0x564f4f4400001000ull + i;
        const TriangleJob largeJob{
            simpleTriangle(5550), largeTextures.back().data()};
        Surface largeSurface(0);
        if (!check(renderWithView({largeJob}, largeView, &repeatSampler,
                                  displayOptions, largeSurface),
                   "mip cache budget", "large texture frame failed"))
            return false;
    }
    VoodkaEnhancedMipCacheStats afterEviction{};
    vk_enhanced_get_mip_cache_stats(&afterEviction);
    const void* evictedData = nullptr;
    uint32_t evictedWidth = 0;
    uint32_t evictedHeight = 0;
    uint32_t evictedComponentBytes = 0;
    uint64_t evictedBytes = 0;
    const bool oldestWasEvicted = !vk_enhanced_test_get_mip_level(
        0x564f4f4400001000ull, 0, &evictedWidth, &evictedHeight,
        &evictedComponentBytes, &evictedData, &evictedBytes);
    if (!check(afterEviction.bytes <= 8u * 1024u * 1024u &&
               afterEviction.entries <= 8 && oldestWasEvicted,
               "mip cache budget", "LRU cache exceeded its payload budget or retained its oldest chain"))
        return false;

    std::vector<uint8_t> oversizedTexture(4096u * 4096u, 5);
    auto oversizedView = makeTextureView(
        oversizedTexture.data(), oversizedTexture.size(), 4096, 4096, 4096);
    oversizedView.palette_identity = 0x564f4f4400002000ull;
    const TriangleJob oversizedJob{
        simpleTriangle(5550), oversizedTexture.data()};
    Surface oversizedSurface(0);
    if (!check(renderWithView({oversizedJob}, oversizedView, &repeatSampler,
                              displayOptions, oversizedSurface),
               "mip cache budget", "over-budget texture lost its base-level path"))
        return false;
    VoodkaEnhancedMipCacheStats afterOversized{};
    vk_enhanced_get_mip_cache_stats(&afterOversized);
    const bool oversizedWasSkipped = !vk_enhanced_test_get_mip_level(
        oversizedView.palette_identity, 0, &evictedWidth, &evictedHeight,
        &evictedComponentBytes, &evictedData, &evictedBytes);
    const bool sameBaseOutput =
        repeatHit.logicalPixels() == repeatBaseline.logicalPixels();
    if (!check(afterOversized.bytes == afterEviction.bytes &&
               afterOversized.builds == afterEviction.builds &&
               oversizedWasSkipped && sameBaseOutput,
               "mip cache budget", "budget skip changed base rendering or cache usage"))
        return false;

    const std::array<uint8_t, 2> tinyTexture{0, 1};
    const TriangleJob tinyJob{simpleTriangle(5550), tinyTexture.data()};
    Surface tinySurface(0);
    for (uint32_t i = 0; i < 140; ++i) {
        auto tinyView = makeTextureView(
            tinyTexture.data(), tinyTexture.size(), 1, 2, 1);
        tinyView.palette_identity = 0x564f4f4400003000ull + i;
        if (!check(renderWithView({tinyJob}, tinyView, &repeatSampler,
                                  displayOptions, tinySurface),
                   "mip cache entry cap", "tiny texture frame failed"))
            return false;
    }
    VoodkaEnhancedMipCacheStats afterEntryCap{};
    vk_enhanced_get_mip_cache_stats(&afterEntryCap);
    setGrayPalette();
    return check(afterEntryCap.entries <= 128 &&
                 afterEntryCap.bytes <= 8u * 1024u * 1024u,
                 "mip cache entry cap", "small chains exceeded cache entry or payload limits");
}

bool testTrilinearMipSampling(const std::string& reportDirectory) {
    setGrayPalette();
    constexpr uint32_t textureSize = 256;
    std::vector<uint8_t> checker(textureSize * textureSize);
    for (uint32_t y = 0; y < textureSize; ++y)
        for (uint32_t x = 0; x < textureSize; ++x)
            checker[static_cast<size_t>(y) * textureSize + x] =
                ((x + y) & 1u) ? 63 : 0;

    auto mipView = makeTextureView(
        checker.data(), checker.size(), textureSize, textureSize, textureSize);
    mipView.palette_identity = 0x564f4f444b414d50ull;
    mipView.palette_epoch = 1;
    auto baseOnlyView = mipView;
    baseOnlyView.palette_identity = 0;
    const auto trilinearSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_TRILINEAR, VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT);
    const auto bilinearSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_BILINEAR, VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_WRAP_REPEAT);

    const auto makeFootprintJob = [&](double rho, double phase) {
        const double baseU = rho > 3.0 ? 16.0 + phase
                                       : 64.0 - 22.5 * rho + phase;
        const double baseV = rho > 3.0 ? 16.0 + phase
                                       : 64.0 - 24.5 * rho + phase;
        const auto input = makeTriangle(
            {128, 68, 5550, baseU, baseV},
            {192, 68, 5550, baseU + 64.0 * rho, baseV},
            {128, 132, 5550, baseU, baseV + 64.0 * rho});
        return TriangleJob{input, checker.data()};
    };

    std::array<uint8_t, 16> bilinearPhases{};
    std::array<uint8_t, 16> trilinearPhases{};
    std::array<std::vector<uint8_t>, 16> bilinearFrames{};
    std::array<std::vector<uint8_t>, 16> trilinearFrames{};
    const Options displayOptions{
        1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false,
        VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB};
    for (uint32_t phase = 0; phase < bilinearPhases.size(); ++phase) {
        const TriangleJob job = makeFootprintJob(3.5, phase / 16.0);
        Surface bilinearSurface(0), trilinearSurface(0);
        if (!check(renderWithView({job}, baseOnlyView, &bilinearSampler,
                                  displayOptions, bilinearSurface) &&
                   renderWithView({job}, mipView, &trilinearSampler,
                                  displayOptions, trilinearSurface),
                   "trilinear phase sweep", "phase sample failed to render"))
            return false;
        bilinearPhases[phase] = bilinearSurface.at(150, 92);
        trilinearPhases[phase] = trilinearSurface.at(150, 92);
        bilinearFrames[phase] = bilinearSurface.logicalPixels();
        trilinearFrames[phase] = trilinearSurface.logicalPixels();
    }
    const auto phaseRange = [](const auto& samples) {
        const auto bounds = std::minmax_element(samples.begin(), samples.end());
        return static_cast<uint32_t>(*bounds.second - *bounds.first);
    };
    if (!check(phaseRange(bilinearPhases) >= 8,
               "trilinear phase sweep", "base bilinear reference did not expose checker shimmer"))
        return false;
    if (!check(phaseRange(trilinearPhases) <= 1,
               "trilinear phase sweep", "generated mip sampling did not suppress phase shimmer"))
        return false;
    const auto temporalVariance = [](const auto& frames) {
        double totalVariance = 0.0;
        const size_t pixelCount = frames.front().size();
        for (size_t pixel = 0; pixel < pixelCount; ++pixel) {
            double mean = 0.0;
            for (const auto& frame : frames) mean += frame[pixel];
            mean /= frames.size();
            double variance = 0.0;
            for (const auto& frame : frames) {
                const double delta = frame[pixel] - mean;
                variance += delta * delta;
            }
            totalVariance += variance / frames.size();
        }
        return totalVariance / pixelCount;
    };
    const double bilinearVariance = temporalVariance(bilinearFrames);
    const double trilinearVariance = temporalVariance(trilinearFrames);
    if (!check(trilinearVariance <= bilinearVariance * 0.01,
               "trilinear temporal variance", "phase sweep variance remained too high"))
        return false;
    std::fprintf(stdout,
        "[enhanced_renderer] checker phase luminance-index variance bilinear=%.6f trilinear=%.6f ratio=%.6f\n",
        bilinearVariance, trilinearVariance,
        bilinearVariance > 0.0 ? trilinearVariance / bilinearVariance : 0.0);
    const TriangleJob minified = makeFootprintJob(3.5, 0.25);

    uint32_t mipWidth = 0;
    uint32_t mipHeight = 0;
    uint32_t componentBytes = 0;
    uint64_t mipBytes = 0;
    const void* mipPixels = nullptr;
    if (!check(vk_enhanced_test_get_mip_level(
                   mipView.palette_identity, 0, &mipWidth, &mipHeight,
                   &componentBytes, &mipPixels, &mipBytes) &&
               mipWidth == 128 && mipHeight == 128 && mipPixels && mipBytes,
               "trilinear generated chain", "sampling did not prepare a valid first mip"))
        return false;

    std::vector<uint8_t> authoredIndices(128u * 128u, 63);
    VoodkaEnhancedMipLevelV1 authoredIndexLevel{
        authoredIndices.data(), authoredIndices.size(), 128, 128, 128,
        VK_ENHANCED_TEXEL_INDEX8};
    auto authoredIndexView = baseOnlyView;
    authoredIndexView.mip_levels = &authoredIndexLevel;
    authoredIndexView.mip_level_count = 1;
    Surface authoredIndexSurface(0);
    if (!check(renderWithView({minified}, authoredIndexView, &trilinearSampler,
                              displayOptions, authoredIndexSurface),
               "trilinear authored INDEX8 mip", "indexed mip level failed to render"))
        return false;

    std::vector<uint8_t> authoredRgb(128u * 128u * 3u, 255);
    VoodkaEnhancedMipLevelV1 authoredRgbLevel{
        authoredRgb.data(), authoredRgb.size(), 128, 128, 128u * 3u,
        VK_ENHANCED_TEXEL_RGB8};
    auto authoredRgbView = baseOnlyView;
    authoredRgbView.mip_levels = &authoredRgbLevel;
    authoredRgbView.mip_level_count = 1;
    Surface authoredRgbSurface(0);
    if (!check(renderWithView({minified}, authoredRgbView, &trilinearSampler,
                              displayOptions, authoredRgbSurface),
               "trilinear authored RGB8 mip", "RGB mip level failed to render"))
        return false;
    const auto whiteTexture = solidTexture(63);
    const auto whiteView = makeTextureView(
        whiteTexture.data(), whiteTexture.size(), 256, 256, 256);
    const TriangleJob whiteJob{minified.input, whiteTexture.data()};
    Surface whiteBaseSurface(0);
    if (!check(renderWithView({whiteJob}, whiteView, &bilinearSampler,
                              displayOptions, whiteBaseSurface) &&
               authoredIndexSurface.logicalPixels() == whiteBaseSurface.logicalPixels() &&
               authoredRgbSurface.logicalPixels() == whiteBaseSurface.logicalPixels(),
               "trilinear authored mip formats",
               "INDEX8/RGB8 mip interpretation did not match its white-color reference"))
        return false;

    if (!reportDirectory.empty()) {
        const TriangleJob captureJob = makeFootprintJob(3.5, 0.25);
        std::ofstream capture(reportDirectory + "/trilinear_mip_comparison.raw",
                              std::ios::binary | std::ios::trunc);
        for (const auto* mode : {&bilinearSampler, &trilinearSampler}) {
            Surface surface(0);
            if (!capture ||
                !renderWithView({captureJob},
                    mode == &bilinearSampler ? baseOnlyView : mipView,
                    mode, displayOptions, surface))
                return check(false, "trilinear visual capture",
                             "could not render comparison image");
            const std::vector<uint8_t> pixels = surface.logicalPixels();
            capture.write(reinterpret_cast<const char*>(pixels.data()),
                          static_cast<std::streamsize>(pixels.size()));
            for (uint8_t channel : g_palette) {
                const uint8_t sixBit = static_cast<uint8_t>(
                    (channel * 63u + 127u) / 255u);
                capture.put(static_cast<char>(sixBit));
            }
        }
        if (!capture)
            return check(false, "trilinear visual capture",
                         "failed writing comparison frames");
    }

    std::array<uint8_t, 9> lodBoundarySamples{};
    constexpr std::array<double, 9> footprintScales{
        1.80, 1.85, 1.90, 1.95, 2.00, 2.05, 2.10, 2.15, 2.20};
    for (size_t i = 0; i < footprintScales.size(); ++i) {
        const TriangleJob job = makeFootprintJob(footprintScales[i], 0.0);
        Surface surface(0);
        if (!check(renderWithView({job}, mipView, &trilinearSampler,
                                  displayOptions, surface),
                   "trilinear LOD boundary", "scale sweep sample failed to render"))
            return false;
        lodBoundarySamples[i] = surface.at(150, 92);
    }
    uint32_t maxBoundaryDelta = 0;
    for (size_t i = 1; i < lodBoundarySamples.size(); ++i) {
        const uint32_t difference = lodBoundarySamples[i] > lodBoundarySamples[i - 1]
            ? lodBoundarySamples[i] - lodBoundarySamples[i - 1]
            : lodBoundarySamples[i - 1] - lodBoundarySamples[i];
        maxBoundaryDelta = std::max(maxBoundaryDelta, difference);
        if (!check(difference <= 8, "trilinear LOD boundary",
                   "palette output jumped while crossing a mip boundary"))
            return false;
    }
    std::fprintf(stdout,
        "[enhanced_renderer] trilinear LOD sweep rho=1.80..2.20 max_adjacent_palette_delta=%u\n",
        maxBoundaryDelta);

    Surface trilinearBaseOnly(0), explicitBilinear(0);
    if (!check(renderWithView({minified}, baseOnlyView, &trilinearSampler,
                              {1, 0, VK_ENHANCED_FILTER_BILINEAR, 1},
                              trilinearBaseOnly) &&
               renderWithView({minified}, baseOnlyView, &bilinearSampler,
                              {1, 0, VK_ENHANCED_FILTER_BILINEAR, 1},
                              explicitBilinear),
               "trilinear base fallback", "base-only fallback frame failed"))
        return false;
    if (!check(trilinearBaseOnly.logicalPixels() == explicitBilinear.logicalPixels(),
               "trilinear base fallback", "missing mip data changed bilinear output"))
        return false;

    std::vector<TriangleJob> parallelJobs(64, minified);
    Surface serialSurface(0), parallelSurface(0);
    if (!check(renderWithView(parallelJobs, mipView, &trilinearSampler,
                              {1, 0, VK_ENHANCED_FILTER_BILINEAR, 1}, serialSurface) &&
               renderWithView(parallelJobs, mipView, &trilinearSampler,
                              {1, 0, VK_ENHANCED_FILTER_BILINEAR, 4}, parallelSurface),
               "trilinear worker determinism", "serial or worker frame failed"))
        return false;
    if (!check(serialSurface.logicalPixels() == parallelSurface.logicalPixels(),
               "trilinear worker determinism", "output changed across worker counts"))
        return false;
    const uint32_t activeWorkers = vk_enhanced_active_workers();

    const TriangleJob perspectiveJob{
        makeTriangle({128, 68, 5550, 16.0, 16.0},
                     {192, 68, 5570, 240.0, 16.0},
                     {128, 132, 5530, 16.0, 240.0}),
        checker.data()};
    Surface blockLodSurface(0), scalarLodSurface(0);
    if (!check(renderWithView({perspectiveJob}, mipView, &trilinearSampler,
                              displayOptions, blockLodSurface),
               "trilinear perspective LOD", "block-selected LOD frame failed"))
        return false;
    {
        ScalarUvOracleScope scalarLodOracle(true);
        if (!check(renderWithView({perspectiveJob}, mipView, &trilinearSampler,
                                  displayOptions, scalarLodSurface),
                   "trilinear perspective LOD", "per-sample LOD oracle frame failed"))
            return false;
    }
    const auto blockPixels = blockLodSurface.logicalPixels();
    const auto scalarPixels = scalarLodSurface.logicalPixels();
    size_t lodOracleDifferences = 0;
    for (size_t i = 0; i < blockPixels.size(); ++i)
        if (blockPixels[i] != scalarPixels[i]) ++lodOracleDifferences;
    if (!check(lodOracleDifferences <= 32,
               "trilinear perspective LOD",
               "two-pixel LOD reuse diverged from the per-sample oracle"))
        return false;
    std::fprintf(stdout,
        "[enhanced_renderer] trilinear worker_count=%u per-sample_Lod_oracle_differences=%zu\n",
        activeWorkers, lodOracleDifferences);

    for (uint32_t colorSpace = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY;
         colorSpace <= VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT; ++colorSpace) {
        Surface surface(0);
        const Options colorSpaceOptions{
            1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false, colorSpace};
        if (!check(renderWithView({minified}, mipView, &trilinearSampler,
                                  colorSpaceOptions, surface),
                   "trilinear color space", "a configured working space failed to render"))
            return false;
    }
    return check(g_exactFallbackCalls == 0, "trilinear sampling",
                 "valid trilinear descriptors selected exact fallback");
}

bool testAnisotropicMipSampling(const std::string& reportDirectory) {
    setGrayPalette();
    constexpr uint32_t textureSize = 256;
    std::vector<uint8_t> acrossMinor(textureSize * textureSize);
    std::vector<uint8_t> acrossMajor(textureSize * textureSize);
    for (uint32_t y = 0; y < textureSize; ++y) {
        for (uint32_t x = 0; x < textureSize; ++x) {
            acrossMinor[static_cast<size_t>(y) * textureSize + x] =
                ((static_cast<int>(x) - static_cast<int>(y)) & 1) ? 63 : 0;
            acrossMajor[static_cast<size_t>(y) * textureSize + x] =
                ((x + y) & 1u) ? 63 : 0;
        }
    }
    auto minorView = makeTextureView(
        acrossMinor.data(), acrossMinor.size(), textureSize, textureSize,
        textureSize);
    minorView.palette_identity = 0x564f4f444b414e4full;
    minorView.palette_epoch = 1;
    auto majorView = makeTextureView(
        acrossMajor.data(), acrossMajor.size(), textureSize, textureSize,
        textureSize);
    majorView.palette_identity = 0x564f4f444b414e50ull;
    majorView.palette_epoch = 1;
    auto baseMinorView = minorView;
    baseMinorView.palette_identity = 0;
    auto baseMajorView = majorView;
    baseMajorView.palette_identity = 0;

    const auto anisotropicSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const auto trilinearSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_TRILINEAR,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const auto bilinearSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_BILINEAR,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const Options displayOptions{
        1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false,
        VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB};

    const auto makeObliqueJob = [](const uint8_t* texture, double phase) {
        // The UV Jacobian columns are (2.7, 2.3) and (2.3, 2.7), giving
        // major/minor singular values 5.0/0.4 and a diagonal major axis.
        const double u = 20.0 + phase;
        const double v = 20.0 + phase;
        return TriangleJob{
            makeTriangle({120, 60, 5550, u, v},
                         {200, 60, 5550, u + 216.0, v + 184.0},
                         {120, 140, 5550, u + 184.0, v + 216.0}),
            texture};
    };
    const TriangleJob minorJob = makeObliqueJob(acrossMinor.data(), 0.0);
    Surface trilinearSurface(0), anisotropicSurface(0);
    if (!check(renderWithView({minorJob}, minorView, &trilinearSampler,
                              displayOptions, trilinearSurface) &&
               renderWithView({minorJob}, minorView, &anisotropicSampler,
                              displayOptions, anisotropicSurface),
               "anisotropic detail retention", "oblique checker failed to render"))
        return false;

    uint32_t authoredWidth = 0;
    uint32_t authoredHeight = 0;
    uint32_t authoredComponentBytes = 0;
    uint64_t authoredBytes = 0;
    const void* authoredData = nullptr;
    if (!check(vk_enhanced_test_get_mip_level(
                   minorView.palette_identity, 0, &authoredWidth,
                   &authoredHeight, &authoredComponentBytes,
                   &authoredData, &authoredBytes) &&
               authoredWidth == 128 && authoredHeight == 128 &&
               authoredComponentBytes == 1 && authoredData && authoredBytes,
               "anisotropic generated mip", "first generated level was unavailable"))
        return false;
    VoodkaEnhancedMipLevelV1 authoredLevel{
        static_cast<const uint8_t*>(authoredData), authoredBytes,
        authoredWidth, authoredHeight, authoredWidth * 3u,
        VK_ENHANCED_TEXEL_RGB8};
    auto authoredView = baseMinorView;
    authoredView.mip_levels = &authoredLevel;
    authoredView.mip_level_count = 1;
    Surface authoredAnisotropicSurface(0);
    if (!check(renderWithView({minorJob}, authoredView, &anisotropicSampler,
                              displayOptions, authoredAnisotropicSurface) &&
               authoredAnisotropicSurface.logicalPixels() ==
                   anisotropicSurface.logicalPixels(),
               "anisotropic authored mip",
               "caller RGB8 mip output differs from its generated-level equivalent"))
        return false;

    VoodkaEnhancedRendererStats anisotropicStats{};
    {
        RendererStatsScope statsScope;
        Surface statsSurface(0);
        if (!check(renderWithView({minorJob}, minorView, &anisotropicSampler,
                                  displayOptions, statsSurface) &&
                   vk_enhanced_get_last_stats(&anisotropicStats),
                   "anisotropic sample stats", "diagnostic render did not complete"))
            return false;
    }
    if (!check(anisotropicStats.shaded_samples > 0 &&
               anisotropicStats.bilinear_samples == anisotropicStats.shaded_samples &&
               anisotropicStats.indexed_texel_reads ==
                   anisotropicStats.shaded_samples * 16u,
               "anisotropic sample stats",
               "output samples or four-probe indexed reads were miscounted"))
        return false;

    const auto interior = [](int x, int y) {
        return x >= 128 && x < 192 && y >= 68 && y < 132 && x + y < 258;
    };
    uint64_t trilinearDetail = 0;
    uint64_t anisotropicDetail = 0;
    uint64_t trilinearError = 0;
    uint64_t anisotropicError = 0;
    uint64_t comparisonPixels = 0;
    constexpr uint32_t referenceTaps = 32;
    const double axis = 1.0 / std::sqrt(2.0);
    const auto sampleCheckerDisplay = [&](double u, double v) {
        u -= std::floor(u / textureSize) * textureSize;
        v -= std::floor(v / textureSize) * textureSize;
        const double floorU = std::floor(u);
        const double floorV = std::floor(v);
        const uint32_t x0 = static_cast<uint32_t>(floorU) & 255u;
        const uint32_t y0 = static_cast<uint32_t>(floorV) & 255u;
        const uint32_t x1 = (x0 + 1u) & 255u;
        const uint32_t y1 = (y0 + 1u) & 255u;
        const double fx = u - floorU;
        const double fy = v - floorV;
        const auto value = [&](uint32_t x, uint32_t y) {
            return acrossMinor[static_cast<size_t>(y) * textureSize + x]
                ? 255.0 : 0.0;
        };
        const double top = value(x0, y0) + (value(x1, y0) - value(x0, y0)) * fx;
        const double bottom = value(x0, y1) + (value(x1, y1) - value(x0, y1)) * fx;
        return top + (bottom - top) * fy;
    };
    const double shadeFactor = 0.25 + 0.75 * 14.0 / 15.0;
    for (int y = 68; y < 132; ++y) {
        for (int x = 128; x < 192; ++x) {
            if (!interior(x, y)) continue;
            double reference = 0.0;
            const double centerU = 20.0 + 2.7 * (x + 0.5 - 120.0) +
                                   2.3 * (y + 0.5 - 60.0);
            const double centerV = 20.0 + 2.3 * (x + 0.5 - 120.0) +
                                   2.7 * (y + 0.5 - 60.0);
            for (uint32_t tap = 0; tap < referenceTaps; ++tap) {
                const double position =
                    (static_cast<double>(tap) + 0.5) / referenceTaps - 0.5;
                reference += sampleCheckerDisplay(
                    centerU + axis * 5.0 * position,
                    centerV + axis * 5.0 * position) / referenceTaps;
            }
            const uint8_t referenceIndex = static_cast<uint8_t>(std::clamp(
                std::lround(reference * shadeFactor * 63.0 / 255.0), 0l, 63l));
            const uint8_t tri = trilinearSurface.at(x, y);
            const uint8_t aniso = anisotropicSurface.at(x, y);
            trilinearError += static_cast<uint64_t>(std::abs(
                static_cast<int>(tri) - referenceIndex));
            anisotropicError += static_cast<uint64_t>(std::abs(
                static_cast<int>(aniso) - referenceIndex));
            if (interior(x + 1, y)) {
                trilinearDetail += static_cast<uint64_t>(std::abs(
                    static_cast<int>(tri) - trilinearSurface.at(x + 1, y)));
                anisotropicDetail += static_cast<uint64_t>(std::abs(
                    static_cast<int>(aniso) - anisotropicSurface.at(x + 1, y)));
            }
            ++comparisonPixels;
        }
    }
    const double trilinearMae = static_cast<double>(trilinearError) / comparisonPixels;
    const double anisotropicMae = static_cast<double>(anisotropicError) / comparisonPixels;
    std::fprintf(stdout,
        "[enhanced_renderer] anisotropic 5.0:0.4 footprint detail=%llu/%llu high_sample_MAE=%.3f/%.3f (trilinear/anisotropic)\n",
        static_cast<unsigned long long>(trilinearDetail),
        static_cast<unsigned long long>(anisotropicDetail),
        trilinearMae, anisotropicMae);
    if (!check(comparisonPixels > 100 && anisotropicDetail > trilinearDetail * 4 &&
               anisotropicMae < trilinearMae * 0.65 && anisotropicMae < 12.0,
               "anisotropic detail retention",
               "four-tap output did not retain detail or approach the 32-tap reference"))
        return false;

    if (!reportDirectory.empty()) {
        Surface referenceSurface(0);
        for (int y = 68; y < 132; ++y) {
            for (int x = 128; x < 192; ++x) {
                if (!interior(x, y)) continue;
                double reference = 0.0;
                const double centerU = 20.0 + 2.7 * (x + 0.5 - 120.0) +
                                       2.3 * (y + 0.5 - 60.0);
                const double centerV = 20.0 + 2.3 * (x + 0.5 - 120.0) +
                                       2.7 * (y + 0.5 - 60.0);
                for (uint32_t tap = 0; tap < referenceTaps; ++tap) {
                    const double position =
                        (static_cast<double>(tap) + 0.5) / referenceTaps - 0.5;
                    reference += sampleCheckerDisplay(
                        centerU + axis * 5.0 * position,
                        centerV + axis * 5.0 * position) / referenceTaps;
                }
                referenceSurface.pixels[static_cast<size_t>(y) * kPitch + x] =
                    static_cast<uint8_t>(std::clamp(std::lround(
                        reference * shadeFactor * 63.0 / 255.0), 0l, 63l));
            }
        }
        std::ofstream capture(
            reportDirectory + "/anisotropic_mip_comparison.raw",
            std::ios::binary | std::ios::trunc);
        for (const Surface* surface : {&trilinearSurface,
                                       &anisotropicSurface,
                                       &referenceSurface}) {
            if (!capture)
                return check(false, "anisotropic visual capture",
                             "could not open comparison capture");
            const std::vector<uint8_t> pixels = surface->logicalPixels();
            capture.write(reinterpret_cast<const char*>(pixels.data()),
                          static_cast<std::streamsize>(pixels.size()));
            for (uint8_t channel : g_palette) {
                const uint8_t sixBit = static_cast<uint8_t>(
                    (channel * 63u + 127u) / 255u);
                capture.put(static_cast<char>(sixBit));
            }
        }
        if (!capture)
            return check(false, "anisotropic visual capture",
                         "failed writing comparison frames");
    }

    std::array<std::vector<uint8_t>, 8> bilinearMajorFrames{};
    std::array<std::vector<uint8_t>, 8> trilinearMajorFrames{};
    std::array<std::vector<uint8_t>, 8> anisotropicMajorFrames{};
    for (uint32_t phase = 0; phase < bilinearMajorFrames.size(); ++phase) {
        const TriangleJob job = makeObliqueJob(
            acrossMajor.data(), static_cast<double>(phase) / 8.0);
        Surface bilinear(0), trilinear(0), anisotropic(0);
        if (!check(renderWithView({job}, baseMajorView, &bilinearSampler,
                                  displayOptions, bilinear) &&
                   renderWithView({job}, majorView, &trilinearSampler,
                                  displayOptions, trilinear) &&
                   renderWithView({job}, majorView, &anisotropicSampler,
                                  displayOptions, anisotropic),
                   "anisotropic phase sweep", "translated oblique checker failed to render"))
            return false;
        bilinearMajorFrames[phase] = bilinear.logicalPixels();
        trilinearMajorFrames[phase] = trilinear.logicalPixels();
        anisotropicMajorFrames[phase] = anisotropic.logicalPixels();
    }
    const auto phaseVariance = [&](const auto& frames) {
        double sum = 0.0;
        uint64_t count = 0;
        for (int y = 68; y < 132; ++y) {
            for (int x = 128; x < 192; ++x) {
                if (!interior(x, y)) continue;
                double mean = 0.0;
                for (const auto& frame : frames)
                    mean += frame[static_cast<size_t>(y) * kWidth + x];
                mean /= frames.size();
                for (const auto& frame : frames) {
                    const double delta =
                        frame[static_cast<size_t>(y) * kWidth + x] - mean;
                    sum += delta * delta;
                }
                count += frames.size();
            }
        }
        return sum / count;
    };
    const double bilinearVariance = phaseVariance(bilinearMajorFrames);
    const double trilinearVariance = phaseVariance(trilinearMajorFrames);
    const double anisotropicVariance = phaseVariance(anisotropicMajorFrames);
    std::fprintf(stdout,
        "[enhanced_renderer] anisotropic major-axis phase variance bilinear=%.4f trilinear=%.4f anisotropic=%.4f\n",
        bilinearVariance, trilinearVariance, anisotropicVariance);
    if (!check(bilinearVariance > 0.0 &&
               anisotropicVariance < bilinearVariance * 0.25,
               "anisotropic phase stability",
               "four-tap major-axis integration did not suppress phase shimmer"))
        return false;

    constexpr double minorFootprint = 1.2;
    uint8_t centerSamples[41]{};
    for (uint32_t i = 0; i < 41; ++i) {
        const double ratio = 1.0 + i * 0.1;
        const double major = minorFootprint * ratio;
        const double u0 = 128.0 - major * 16.0;
        const double v0 = 127.7 - major * 16.0;
        const double duDx = (major + minorFootprint) * 0.5;
        const double dvDx = (major - minorFootprint) * 0.5;
        const double duDy = dvDx;
        const double dvDy = duDx;
        const TriangleJob job{
            makeTriangle({144, 84, 5550, u0, v0},
                         {176, 84, 5550, u0 + duDx * 32.0,
                          v0 + dvDx * 32.0},
                         {144, 116, 5550, u0 + duDy * 32.0,
                          v0 + dvDy * 32.0}),
            acrossMajor.data()};
        Surface surface(0);
        if (!check(renderWithView({job}, majorView, &anisotropicSampler,
                                  displayOptions, surface),
                   "anisotropic quality transition", "ratio sweep failed to render"))
            return false;
        centerSamples[i] = surface.at(152, 96);
    }
    uint32_t maxTransitionDelta = 0;
    for (size_t i = 1; i < 41; ++i) {
        const uint32_t delta = static_cast<uint32_t>(std::abs(
            static_cast<int>(centerSamples[i]) - centerSamples[i - 1]));
        maxTransitionDelta = std::max(maxTransitionDelta, delta);
    }
    std::fprintf(stdout,
        "[enhanced_renderer] anisotropic tap-class sweep ratio=1.0..5.0 max_adjacent_palette_delta=%u\n",
        maxTransitionDelta);
    if (!check(maxTransitionDelta <= 12,
               "anisotropic quality transition",
               "output jumped across the one/two/four-probe transitions"))
        return false;

    const TriangleJob perspectiveJob{
        makeTriangle({120, 60, 5350, 20.0, 20.0},
                     {200, 60, 5550, 236.0, 204.0},
                     {120, 140, 5750, 204.0, 236.0}),
        acrossMinor.data()};
    Surface blockSurface(0), scalarSurface(0);
    if (!check(renderWithView({perspectiveJob}, minorView,
                              &anisotropicSampler, displayOptions, blockSurface),
               "anisotropic perspective oracle", "block footprint failed to render"))
        return false;
    {
        ScalarUvOracleScope scalarOracle(true);
        if (!check(renderWithView({perspectiveJob}, minorView,
                                  &anisotropicSampler, displayOptions, scalarSurface),
                   "anisotropic perspective oracle", "per-sample oracle failed to render"))
            return false;
    }
    const auto blockPixels = blockSurface.logicalPixels();
    const auto scalarPixels = scalarSurface.logicalPixels();
    size_t perspectiveDifferences = 0;
    for (size_t i = 0; i < blockPixels.size(); ++i)
        perspectiveDifferences += blockPixels[i] != scalarPixels[i];
    std::fprintf(stdout,
        "[enhanced_renderer] anisotropic perspective block/scalar differences=%zu\n",
        perspectiveDifferences);
    if (!check(perspectiveDifferences <= 64,
               "anisotropic perspective oracle",
               "block footprint diverged excessively from per-sample evaluation"))
        return false;

    const std::vector<TriangleJob> parallelJobs(64, minorJob);
    Surface serialSurface(0), parallelSurface(0);
    if (!check(renderWithView(parallelJobs, minorView, &anisotropicSampler,
                              {1, 0, VK_ENHANCED_FILTER_BILINEAR, 1}, serialSurface) &&
               renderWithView(parallelJobs, minorView, &anisotropicSampler,
                              {1, 0, VK_ENHANCED_FILTER_BILINEAR, 4}, parallelSurface),
               "anisotropic worker determinism", "serial/worker render failed"))
        return false;
    if (!check(serialSurface.logicalPixels() == parallelSurface.logicalPixels() &&
               vk_enhanced_active_workers() == 4,
               "anisotropic worker determinism",
               "parallel output changed or failed to activate four workers"))
        return false;

    Surface noMipAnisotropic(0), noMipBilinear(0);
    if (!check(renderWithView({minorJob}, baseMinorView, &anisotropicSampler,
                              displayOptions, noMipAnisotropic) &&
               renderWithView({minorJob}, baseMinorView, &bilinearSampler,
                              displayOptions, noMipBilinear) &&
               noMipAnisotropic.logicalPixels() == noMipBilinear.logicalPixels(),
               "anisotropic base fallback",
               "missing mips did not preserve the base bilinear fallback"))
        return false;

    for (uint32_t colorSpace = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY;
         colorSpace <= VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT; ++colorSpace) {
        Surface surface(0);
        const Options colorOptions{
            1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false, colorSpace};
        if (!check(renderWithView({minorJob}, minorView, &anisotropicSampler,
                                  colorOptions, surface),
                   "anisotropic color space", "a working color space failed"))
            return false;
    }
    return check(g_exactFallbackCalls == 0, "anisotropic filtering",
                 "valid anisotropic input selected exact fallback");
}

bool testEwaMipSampling(const std::string& reportDirectory) {
    setGrayPalette();
    constexpr uint32_t textureSize = 256;
    std::vector<uint8_t> acrossMinor(textureSize * textureSize);
    for (uint32_t y = 0; y < textureSize; ++y)
        for (uint32_t x = 0; x < textureSize; ++x)
            acrossMinor[static_cast<size_t>(y) * textureSize + x] =
                ((static_cast<int>(x) - static_cast<int>(y)) & 1) ? 63 : 0;
    auto view = makeTextureView(
        acrossMinor.data(), acrossMinor.size(), textureSize, textureSize,
        textureSize);
    view.palette_identity = 0x564f4f444b414557ull;
    view.palette_epoch = 1;
    const auto ewaSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_EWA,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const auto anisotropicSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const auto trilinearSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_TRILINEAR,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const auto bilinearSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_BILINEAR,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const Options displayOptions{
        1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false,
        VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB};
    const auto makeObliqueJob = [&](const uint8_t* texture, double phase) {
        const double u = 20.0 + phase;
        const double v = 20.0 + phase;
        return TriangleJob{
            makeTriangle({120, 60, 5550, u, v},
                         {200, 60, 5550, u + 216.0, v + 184.0},
                         {120, 140, 5550, u + 184.0, v + 216.0}),
            texture};
    };
    const TriangleJob job = makeObliqueJob(acrossMinor.data(), 0.0);
    Surface ewaSurface(0), anisotropicSurface(0), trilinearSurface(0);
    if (!check(renderWithView({job}, view, &ewaSampler, displayOptions, ewaSurface) &&
               renderWithView({job}, view, &anisotropicSampler, displayOptions,
                              anisotropicSurface) &&
               renderWithView({job}, view, &trilinearSampler, displayOptions,
                              trilinearSurface),
               "EWA quality reference", "oblique checker failed to render"))
        return false;
    const auto ewaSamplerV2 = makeSamplerV2(
        VK_ENHANCED_SAMPLER_FILTER_EWA,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT,
        VK_ENHANCED_MATERIAL_HINT_ORDINARY_COLOR);
    Surface ewaV2Surface(0);
    if (!check(renderWithQualityPolicy(
                   {job}, {ewaSamplerV2}, view,
                   std::numeric_limits<uint64_t>::max(), displayOptions,
                   ewaV2Surface) &&
               ewaV2Surface.logicalPixels() == ewaSurface.logicalPixels(),
               "EWA sampler V2", "V2 material submission changed EWA output"))
        return false;

    VoodkaEnhancedEwaStatsV1 ewaStats{};
    {
        RendererStatsScope statsScope;
        Surface statsSurface(0);
        if (!check(renderWithView({job}, view, &ewaSampler, displayOptions,
                                  statsSurface),
                   "EWA diagnostics", "diagnostic frame failed to render"))
            return false;
        vk_enhanced_get_last_ewa_stats(&ewaStats);
    }
    if (!check(ewaStats.ewa_samples > 0 &&
               ewaStats.max_taps_per_sample > 0 &&
               ewaStats.max_taps_per_sample <= VK_ENHANCED_EWA_MAX_TAPS &&
               ewaStats.source_texel_taps <=
                   ewaStats.ewa_samples * VK_ENHANCED_EWA_MAX_TAPS &&
               ewaStats.fallback_samples == 0,
               "EWA tap cap", "normal EWA footprint exceeded its cap or fell back"))
        return false;

    const auto interior = [](int x, int y) {
        return x >= 128 && x < 192 && y >= 68 && y < 132 && x + y < 258;
    };
    const auto sampleCheckerDisplay = [&](double u, double v) {
        u -= std::floor(u / textureSize) * textureSize;
        v -= std::floor(v / textureSize) * textureSize;
        const double floorU = std::floor(u);
        const double floorV = std::floor(v);
        const uint32_t x0 = static_cast<uint32_t>(floorU) & 255u;
        const uint32_t y0 = static_cast<uint32_t>(floorV) & 255u;
        const uint32_t x1 = (x0 + 1u) & 255u;
        const uint32_t y1 = (y0 + 1u) & 255u;
        const double fx = u - floorU;
        const double fy = v - floorV;
        const auto value = [&](uint32_t x, uint32_t y) {
            return acrossMinor[static_cast<size_t>(y) * textureSize + x]
                ? 255.0 : 0.0;
        };
        const double top = value(x0, y0) + (value(x1, y0) - value(x0, y0)) * fx;
        const double bottom = value(x0, y1) + (value(x1, y1) - value(x0, y1)) * fx;
        return top + (bottom - top) * fy;
    };
    constexpr uint32_t referenceTaps = 128;
    const double axis = 1.0 / std::sqrt(2.0);
    const double shadeFactor = 0.25 + 0.75 * 14.0 / 15.0;
    uint64_t ewaError = 0;
    uint64_t anisotropicError = 0;
    uint64_t trilinearError = 0;
    uint64_t comparisonPixels = 0;
    Surface referenceSurface(0);
    for (int y = 68; y < 132; ++y) {
        for (int x = 128; x < 192; ++x) {
            if (!interior(x, y)) continue;
            double reference = 0.0;
            const double centerU = 20.0 + 2.7 * (x + 0.5 - 120.0) +
                                   2.3 * (y + 0.5 - 60.0);
            const double centerV = 20.0 + 2.3 * (x + 0.5 - 120.0) +
                                   2.7 * (y + 0.5 - 60.0);
            for (uint32_t tap = 0; tap < referenceTaps; ++tap) {
                const double position =
                    (static_cast<double>(tap) + 0.5) / referenceTaps - 0.5;
                reference += sampleCheckerDisplay(
                    centerU + axis * 5.0 * position,
                    centerV + axis * 5.0 * position) / referenceTaps;
            }
            const uint8_t referenceIndex = static_cast<uint8_t>(std::clamp(
                std::lround(reference * shadeFactor * 63.0 / 255.0), 0l, 63l));
            referenceSurface.pixels[static_cast<size_t>(y) * kPitch + x] =
                referenceIndex;
            ewaError += static_cast<uint64_t>(std::abs(
                static_cast<int>(ewaSurface.at(x, y)) - referenceIndex));
            anisotropicError += static_cast<uint64_t>(std::abs(
                static_cast<int>(anisotropicSurface.at(x, y)) - referenceIndex));
            trilinearError += static_cast<uint64_t>(std::abs(
                static_cast<int>(trilinearSurface.at(x, y)) - referenceIndex));
            ++comparisonPixels;
        }
    }
    const double ewaMae = static_cast<double>(ewaError) / comparisonPixels;
    const double anisotropicMae =
        static_cast<double>(anisotropicError) / comparisonPixels;
    const double trilinearMae = static_cast<double>(trilinearError) / comparisonPixels;
    std::fprintf(stdout,
        "[enhanced_renderer] EWA 5.0:0.4 footprint mean_taps=%.2f max_taps=%u high_sample_MAE(EWA/Feline/trilinear)=%.3f/%.3f/%.3f\n",
        static_cast<double>(ewaStats.source_texel_taps) / ewaStats.ewa_samples,
        ewaStats.max_taps_per_sample,
        ewaMae, anisotropicMae, trilinearMae);
    if (!check(comparisonPixels > 100 && ewaMae < 12.0 &&
               ewaMae <= anisotropicMae * 0.95 && ewaMae < trilinearMae,
               "EWA quality reference",
               "EWA did not preserve minor-axis detail against Feline and the 128-sample reference"))
        return false;

    std::vector<uint8_t> acrossMajor(textureSize * textureSize);
    for (uint32_t y = 0; y < textureSize; ++y)
        for (uint32_t x = 0; x < textureSize; ++x)
            acrossMajor[static_cast<size_t>(y) * textureSize + x] =
                ((x + y) & 1u) ? 63 : 0;
    auto majorView = makeTextureView(
        acrossMajor.data(), acrossMajor.size(), textureSize, textureSize,
        textureSize);
    majorView.palette_identity = 0x564f4f444b41454dull;
    majorView.palette_epoch = 1;
    auto majorBaseView = majorView;
    majorBaseView.palette_identity = 0;
    constexpr uint32_t phaseCount = 8;
    std::array<std::vector<uint8_t>, phaseCount> bilinearPhaseFrames{};
    std::array<std::vector<uint8_t>, phaseCount> anisotropicPhaseFrames{};
    std::array<std::vector<uint8_t>, phaseCount> ewaPhaseFrames{};
    for (uint32_t phase = 0; phase < phaseCount; ++phase) {
        const TriangleJob phaseJob = makeObliqueJob(
            acrossMajor.data(), static_cast<double>(phase) / phaseCount);
        Surface bilinearPhase(0), anisotropicPhase(0), ewaPhase(0);
        if (!check(renderWithView({phaseJob}, majorBaseView, &bilinearSampler,
                                  displayOptions, bilinearPhase) &&
                   renderWithView({phaseJob}, majorView, &anisotropicSampler,
                                  displayOptions, anisotropicPhase) &&
                   renderWithView({phaseJob}, majorView, &ewaSampler,
                                  displayOptions, ewaPhase),
                   "EWA phase stability", "translated checker frame failed to render"))
            return false;
        bilinearPhaseFrames[phase] = bilinearPhase.logicalPixels();
        anisotropicPhaseFrames[phase] = anisotropicPhase.logicalPixels();
        ewaPhaseFrames[phase] = ewaPhase.logicalPixels();
    }
    const auto phaseVariance = [&](const auto& frames) {
        double sum = 0.0;
        uint64_t count = 0;
        for (int y = 68; y < 132; ++y) {
            for (int x = 128; x < 192; ++x) {
                if (!interior(x, y)) continue;
                double mean = 0.0;
                for (const auto& frame : frames)
                    mean += frame[static_cast<size_t>(y) * kWidth + x];
                mean /= frames.size();
                for (const auto& frame : frames) {
                    const double delta =
                        frame[static_cast<size_t>(y) * kWidth + x] - mean;
                    sum += delta * delta;
                }
                count += frames.size();
            }
        }
        return sum / count;
    };
    const double bilinearPhaseVariance = phaseVariance(bilinearPhaseFrames);
    const double anisotropicPhaseVariance =
        phaseVariance(anisotropicPhaseFrames);
    const double ewaPhaseVariance = phaseVariance(ewaPhaseFrames);
    std::fprintf(stdout,
        "[enhanced_renderer] EWA major-axis phase variance bilinear=%.4f Feline=%.4f EWA=%.4f\n",
        bilinearPhaseVariance, anisotropicPhaseVariance, ewaPhaseVariance);
    if (!check(bilinearPhaseVariance > 0.0 &&
               ewaPhaseVariance < bilinearPhaseVariance * 0.25 &&
               ewaPhaseVariance <= anisotropicPhaseVariance * 1.2,
               "EWA phase stability",
               "EWA did not reduce phase shimmer relative to bilinear and Feline sampling"))
        return false;

    if (!reportDirectory.empty()) {
        std::ofstream capture(reportDirectory + "/ewa_mip_comparison.raw",
                              std::ios::binary | std::ios::trunc);
        for (const Surface* surface : {&trilinearSurface, &anisotropicSurface,
                                       &ewaSurface, &referenceSurface}) {
            if (!capture)
                return check(false, "EWA visual capture",
                             "could not open comparison capture");
            const std::vector<uint8_t> pixels = surface->logicalPixels();
            capture.write(reinterpret_cast<const char*>(pixels.data()),
                          static_cast<std::streamsize>(pixels.size()));
            for (uint8_t channel : g_palette) {
                const uint8_t sixBit = static_cast<uint8_t>(
                    (channel * 63u + 127u) / 255u);
                capture.put(static_cast<char>(sixBit));
            }
        }
        if (!capture)
            return check(false, "EWA visual capture", "capture write failed");
    }

    const TriangleJob capJob{
        makeTriangle({158, 98, 5550, 0.0, 0.0},
                     {161, 98, 5550, 240.0, 0.0},
                     {158, 101, 5550, 0.0, 0.0}),
        acrossMinor.data()};
    Surface capEwaSurface(0), capTrilinearSurface(0);
    VoodkaEnhancedEwaStatsV1 capStats{};
    {
        RendererStatsScope statsScope;
        if (!renderWithView({capJob}, view, &ewaSampler, displayOptions,
                            capEwaSurface))
            return check(false, "EWA cap fallback", "stress footprint failed to render");
        vk_enhanced_get_last_ewa_stats(&capStats);
    }
    if (!check(capStats.fallback_samples > 0 &&
               capStats.max_taps_per_sample <= VK_ENHANCED_EWA_MAX_TAPS &&
               renderWithView({capJob}, view, &trilinearSampler, displayOptions,
                              capTrilinearSurface) &&
               capEwaSurface.logicalPixels() == capTrilinearSurface.logicalPixels(),
               "EWA cap fallback",
               "oversized ellipse did not use bounded deterministic trilinear fallback"))
        return false;

    const auto clampEwaSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_EWA,
        VK_ENHANCED_WRAP_CLAMP, VK_ENHANCED_WRAP_CLAMP);
    const TriangleJob clampEdgeJob{
        makeTriangle({158, 98, 5550, 250.0, 250.0},
                     {161, 98, 5550, 255.0, 250.0},
                     {158, 101, 5550, 250.0, 255.0}),
        acrossMinor.data()};
    Surface clampEdgeSurface(0);
    VoodkaEnhancedEwaStatsV1 clampStats{};
    {
        RendererStatsScope statsScope;
        if (!check(renderWithView({clampEdgeJob}, view, &clampEwaSampler,
                                  displayOptions, clampEdgeSurface) &&
                   clampEdgeSurface.guardsIntact(),
                   "EWA clamp edge", "clamped footprint damaged or failed to render"))
            return false;
        vk_enhanced_get_last_ewa_stats(&clampStats);
    }
    if (!check(clampStats.ewa_samples > 0 &&
               clampStats.max_taps_per_sample <= VK_ENHANCED_EWA_MAX_TAPS,
               "EWA clamp edge", "clamped edge samples exceeded the fixed tap cap"))
        return false;

    auto baseOnlyView = view;
    baseOnlyView.palette_identity = 0;
    const TriangleJob minifiedJob{
        makeTriangle({128, 68, 5550, 16.0, 16.0},
                     {192, 68, 5550, 240.0, 16.0},
                     {128, 132, 5550, 16.0, 240.0}),
        acrossMinor.data()};
    std::array<VoodkaEnhancedMipLevelV1, 2> generatedRgbMips{};
    for (uint32_t level = 0; level < generatedRgbMips.size(); ++level) {
        uint32_t mipWidth = 0;
        uint32_t mipHeight = 0;
        uint32_t componentBytes = 0;
        uint64_t mipBytes = 0;
        const void* mipData = nullptr;
        if (!check(vk_enhanced_test_get_mip_level(
                       view.palette_identity, level, &mipWidth, &mipHeight,
                       &componentBytes, &mipData, &mipBytes) &&
                   mipWidth == (level == 0 ? 128u : 64u) &&
                   mipHeight == mipWidth && componentBytes == 1 && mipData &&
                   mipBytes == static_cast<uint64_t>(mipWidth) * mipHeight * 3u,
                   "EWA generated mip chain",
                   "the display RGB mip chain did not expose two valid levels"))
            return false;
        generatedRgbMips[level] = {
            static_cast<const uint8_t*>(mipData), mipBytes,
            mipWidth, mipHeight, mipWidth * 3u, VK_ENHANCED_TEXEL_RGB8};
    }
    auto authoredRgbView = baseOnlyView;
    authoredRgbView.mip_levels = generatedRgbMips.data();
    authoredRgbView.mip_level_count = generatedRgbMips.size();
    Surface generatedMipSurface(0), authoredRgbSurface(0);
    if (!check(renderWithView({minifiedJob}, view, &ewaSampler,
                              displayOptions, generatedMipSurface) &&
               renderWithView({minifiedJob}, authoredRgbView, &ewaSampler,
                              displayOptions, authoredRgbSurface) &&
               generatedMipSurface.logicalPixels() ==
                   authoredRgbSurface.logicalPixels(),
               "EWA authored RGB mips",
               "generated and caller-provided RGB levels produced different EWA output"))
        return false;

    std::vector<uint8_t> authoredIndex0(128u * 128u, 63);
    std::vector<uint8_t> authoredIndex1(64u * 64u, 63);
    std::array<VoodkaEnhancedMipLevelV1, 2> authoredIndexMips{{
        {authoredIndex0.data(), authoredIndex0.size(), 128, 128, 128,
         VK_ENHANCED_TEXEL_INDEX8},
        {authoredIndex1.data(), authoredIndex1.size(), 64, 64, 64,
         VK_ENHANCED_TEXEL_INDEX8}}};
    auto authoredIndexView = baseOnlyView;
    authoredIndexView.mip_levels = authoredIndexMips.data();
    authoredIndexView.mip_level_count = authoredIndexMips.size();
    auto whiteTexture = solidTexture(63);
    const auto whiteView = makeTextureView(
        whiteTexture.data(), whiteTexture.size(), 256, 256, 256);
    const TriangleJob whiteJob{minifiedJob.input, whiteTexture.data()};
    Surface authoredIndexSurface(0), whiteBilinearSurface(0);
    if (!check(renderWithView({minifiedJob}, authoredIndexView, &ewaSampler,
                              displayOptions, authoredIndexSurface) &&
               renderWithView({whiteJob}, whiteView, &bilinearSampler,
                              displayOptions, whiteBilinearSurface) &&
               authoredIndexSurface.logicalPixels() ==
                   whiteBilinearSurface.logicalPixels(),
               "EWA authored INDEX8 mips",
               "indexed mip texels did not use the captured palette and shade"))
        return false;

    Surface missingMipEwa(0), baseBilinear(0);
    if (!check(renderWithView({job}, baseOnlyView, &ewaSampler,
                              displayOptions, missingMipEwa) &&
               renderWithView({job}, baseOnlyView, &bilinearSampler,
                              displayOptions, baseBilinear) &&
               missingMipEwa.logicalPixels() == baseBilinear.logicalPixels(),
               "EWA base fallback", "missing mip data changed bilinear output"))
        return false;

    for (uint32_t colorSpace = VK_ENHANCED_COLOR_SPACE_COMPATIBILITY;
         colorSpace <= VK_ENHANCED_COLOR_SPACE_LINEAR_LIGHT; ++colorSpace) {
        Surface colorSurface(0);
        const Options colorOptions{
            1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false, colorSpace};
        if (!check(renderWithView({job}, view, &ewaSampler,
                                  colorOptions, colorSurface),
                   "EWA color spaces", "a working color space failed"))
            return false;
    }

    std::vector<TriangleJob> repeatedJobs(64, job);
    Surface serialSurface(0), parallelSurface(0);
    Options serialOptions = displayOptions;
    Options parallelOptions = displayOptions;
    parallelOptions.workers = 4;
    VoodkaEnhancedEwaStatsV1 parallelStats{};
    {
        RendererStatsScope statsScope;
        if (!renderWithView(repeatedJobs, view, &ewaSampler,
                            serialOptions, serialSurface) ||
            !renderWithView(repeatedJobs, view, &ewaSampler,
                            parallelOptions, parallelSurface))
            return check(false, "EWA worker determinism", "serial or parallel render failed");
        vk_enhanced_get_last_ewa_stats(&parallelStats);
    }
    return check(serialSurface.logicalPixels() == parallelSurface.logicalPixels() &&
                 parallelStats.max_taps_per_sample <= VK_ENHANCED_EWA_MAX_TAPS &&
                 parallelStats.ewa_samples > 0 && g_exactFallbackCalls == 0,
                 "EWA worker determinism",
                 "parallel output, bounded taps, or enhanced-path routing changed");
}

bool testAnisotropicQualityBudgets(const std::string& reportDirectory) {
    setVgaPalette();
    std::vector<uint8_t> texture(256u * 256u);
    std::vector<uint8_t> mip(128u * 128u);
    for (uint32_t y = 0; y < 256; ++y)
        for (uint32_t x = 0; x < 256; ++x)
            texture[static_cast<size_t>(y) * 256 + x] =
                ((x ^ y) & 1u) ? 200 : 24;
    for (uint32_t y = 0; y < 128; ++y)
        for (uint32_t x = 0; x < 128; ++x)
            mip[static_cast<size_t>(y) * 128 + x] =
                texture[static_cast<size_t>(y * 2) * 256 + x * 2];

    VoodkaEnhancedTextureViewV1 view = makeTextureView(
        texture.data(), texture.size(), 256, 256, 256);
    const VoodkaEnhancedMipLevelV1 mipLevel{
        mip.data(), mip.size(), 128, 128, 128, VK_ENHANCED_TEXEL_INDEX8};
    view.mip_levels = &mipLevel;
    view.mip_level_count = 1;

    const auto makeScreenJob = [&](int topY) {
        return TriangleJob{
            makeTriangle({80, topY, 4000, 20.0, 20.0},
                         {100, topY, 4000, 74.0, 66.0},
                         {80, topY + 12, 4000, 47.6, 52.4}),
            texture.data()};
    };
    const std::vector<TriangleJob> jobs{
        makeScreenJob(30), makeScreenJob(30), makeScreenJob(30)};
    const std::vector<VoodkaEnhancedSamplerStateV2> samplers{
        makeSamplerV2(VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
                     VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT,
                     VK_ENHANCED_MATERIAL_HINT_ORDINARY_COLOR),
        makeSamplerV2(VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
                     VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT,
                     VK_ENHANCED_MATERIAL_HINT_PIXEL_ART),
        makeSamplerV2(VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
                     VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT,
                     VK_ENHANCED_MATERIAL_HINT_LOOKUP_LIGHTMAP)};
    const Options serialOptions{
        1, 0, VK_ENHANCED_FILTER_BILINEAR, 1, false, false,
        VK_ENHANCED_COLOR_SPACE_DISPLAY_RGB};
    const VoodkaEnhancedRendererOptions config = rendererOptions(serialOptions);
    Surface rejectedQualitySurface(0);
    const VoodkaEnhancedFrameQualityV1 invalidQuality{
        sizeof(VoodkaEnhancedFrameQualityV1),
        VK_ENHANCED_FRAME_QUALITY_VERSION_1 + 1, 0};
    if (!vk_enhanced_configure(&config) ||
        !check(vk_enhanced_begin_frame_v1(
                   &rejectedQualitySurface.frame,
                   rejectedQualitySurface.worker.get(), &invalidQuality) == 0,
               "frame quality validation",
               "unsupported quality policy version was accepted"))
        return false;
    const VoodkaEnhancedSamplerStateV1 trilinearSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_TRILINEAR,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);
    const VoodkaEnhancedSamplerStateV1 anisotropicSampler = makeSampler(
        VK_ENHANCED_SAMPLER_FILTER_ANISOTROPIC,
        VK_ENHANCED_WRAP_REPEAT, VK_ENHANCED_WRAP_REPEAT);

    RendererStatsScope statsScope;
    const auto renderBudget = [&](uint64_t budget, uint32_t workers,
                                  Surface& surface,
                                  VoodkaEnhancedRendererStats& stats) {
        Options options = serialOptions;
        options.workers = workers;
        const bool rendered = renderWithQualityPolicy(
            jobs, samplers, view, budget, options, surface);
        return rendered && vk_enhanced_get_last_stats(&stats) != 0;
    };
    const auto checkReads = [&](const char* label, uint64_t budget,
                                uint64_t probesPerPixel,
                                VoodkaEnhancedRendererStats& stats) {
        Surface surface(0);
        if (!renderBudget(budget, 1, surface, stats) ||
            stats.shaded_samples == 0 || stats.shaded_samples % jobs.size() != 0)
            return check(false, label, "budgeted frame or stats failed");
        const uint64_t samplesPerMaterial =
            stats.shaded_samples / jobs.size();
        return check(stats.bilinear_samples == stats.shaded_samples &&
                     stats.indexed_texel_reads ==
                         samplesPerMaterial * probesPerPixel,
                     label,
                     "probe budget did not select the expected deterministic tap tier");
    };

    VoodkaEnhancedRendererStats zeroBudgetStats{};
    if (!checkReads("zero filter budget", 0, 12, zeroBudgetStats))
        return false;
    Surface zeroBudgetSurface(0), trilinearSurface(0);
    if (!renderBudget(0, 1, zeroBudgetSurface, zeroBudgetStats) ||
        !renderWithView(jobs, view, &trilinearSampler,
                        serialOptions, trilinearSurface) ||
        !check(zeroBudgetSurface.logicalPixels() ==
                   trilinearSurface.logicalPixels(),
               "zero filter budget",
               "trilinear budget fallback changed the selected filter output"))
        return false;

    VoodkaEnhancedRendererStats priorityStats{};
    if (!checkReads("material budget priority", 720, 40, priorityStats))
        return false;
    VoodkaEnhancedRendererStats pixelArtStats{};
    if (!checkReads("pixel-art budget tier", 960, 44, pixelArtStats))
        return false;
    VoodkaEnhancedRendererStats lookupStats{};
    if (!checkReads("lookup budget tier", 1200, 48, lookupStats))
        return false;

    Surface unlimitedSurface(0), legacyAnisotropicSurface(0);
    VoodkaEnhancedRendererStats unlimitedStats{};
    if (!renderBudget(std::numeric_limits<uint64_t>::max(), 1,
                      unlimitedSurface, unlimitedStats) ||
        !renderWithView(jobs, view, &anisotropicSampler,
                        serialOptions, legacyAnisotropicSurface) ||
        !check(unlimitedSurface.logicalPixels() ==
                   legacyAnisotropicSurface.logicalPixels(),
               "unlimited filter budget",
               "the versioned quality path changed legacy anisotropic output"))
        return false;

    Surface serialBudgetSurface(0), parallelBudgetSurface(0);
    VoodkaEnhancedRendererStats serialBudgetStats{};
    VoodkaEnhancedRendererStats parallelBudgetStats{};
    if (!renderBudget(960, 1, serialBudgetSurface, serialBudgetStats) ||
        !renderBudget(960, 4, parallelBudgetSurface, parallelBudgetStats) ||
        !check(serialBudgetSurface.logicalPixels() ==
                   parallelBudgetSurface.logicalPixels() &&
               sameRenderCounts(serialBudgetStats, parallelBudgetStats) &&
               parallelBudgetStats.worker_count == 4,
               "budget worker determinism",
               "quality allocation or output changed across worker counts"))
        return false;

    if (!reportDirectory.empty()) {
        std::vector<uint8_t> visualTexture(256u * 256u);
        std::vector<uint8_t> visualMip(128u * 128u);
        for (uint32_t y = 0; y < 256; ++y)
            for (uint32_t x = 0; x < 256; ++x)
                visualTexture[static_cast<size_t>(y) * 256 + x] =
                    (((x / 8) + (y / 8)) & 1u) ? 200 : 24;
        for (uint32_t y = 0; y < 128; ++y)
            for (uint32_t x = 0; x < 128; ++x)
                visualMip[static_cast<size_t>(y) * 128 + x] =
                    visualTexture[static_cast<size_t>(y * 2) * 256 + x * 2];
        VoodkaEnhancedTextureViewV1 visualView = makeTextureView(
            visualTexture.data(), visualTexture.size(), 256, 256, 256);
        const VoodkaEnhancedMipLevelV1 visualMipLevel{
            visualMip.data(), visualMip.size(), 128, 128, 128,
            VK_ENHANCED_TEXEL_INDEX8};
        visualView.mip_levels = &visualMipLevel;
        visualView.mip_level_count = 1;
        const TriangleJob visualJob{
            makeTriangle({10, 20, 4000, 20.0, 20.0},
                         {110, 20, 4000, 240.0, 200.0},
                         {10, 80, 4000, 128.0, 152.0}),
            visualTexture.data()};
        Surface oneTapSurface(0), twoTapSurface(0), fourTapSurface(0);
        if (!renderWithQualityPolicy({visualJob}, {samplers[0]}, visualView, 0,
                                     serialOptions, oneTapSurface) ||
            !renderWithQualityPolicy({visualJob}, {samplers[0]}, visualView,
                                     8000,
                                     serialOptions, twoTapSurface) ||
            !renderWithQualityPolicy(
                {visualJob}, {samplers[0]}, visualView,
                std::numeric_limits<uint64_t>::max(), serialOptions,
                fourTapSurface))
            return check(false, "quality budget visual capture",
                         "could not render one/two/four probe comparison");
        std::ofstream capture(
            reportDirectory + "/anisotropic_budget_comparison.raw",
            std::ios::binary | std::ios::trunc);
        for (const Surface* surface : {&oneTapSurface, &twoTapSurface,
                                       &fourTapSurface}) {
            if (!capture)
                return check(false, "quality budget visual capture",
                             "could not open comparison capture");
            const std::vector<uint8_t> pixels = surface->logicalPixels();
            capture.write(reinterpret_cast<const char*>(pixels.data()),
                          static_cast<std::streamsize>(pixels.size()));
            for (uint8_t channel : g_palette) {
                const uint8_t sixBit = static_cast<uint8_t>(
                    (channel * 63u + 127u) / 255u);
                capture.put(static_cast<char>(sixBit));
            }
        }
        if (!capture)
            return check(false, "quality budget visual capture",
                         "failed writing comparison capture");
    }

    std::fprintf(stdout,
        "[enhanced_renderer] quality budget shaded=%llu reads zero/4x/priority/pixel-art/lookup=%llu/%llu/%llu/%llu/%llu\n",
        static_cast<unsigned long long>(zeroBudgetStats.shaded_samples),
        static_cast<unsigned long long>(zeroBudgetStats.indexed_texel_reads),
        static_cast<unsigned long long>(unlimitedStats.indexed_texel_reads),
        static_cast<unsigned long long>(priorityStats.indexed_texel_reads),
        static_cast<unsigned long long>(pixelArtStats.indexed_texel_reads),
        static_cast<unsigned long long>(lookupStats.indexed_texel_reads));
    return check(g_exactFallbackCalls == 0, "quality budget",
                 "valid budget or material hint selected exact fallback");
}

// END unchanged sampling test bodies
} // namespace

bool runMipSamplingSelfTests(const std::string& reportDirectory) {
    return testPaletteAwareMipGeneration() &&
           testTrilinearMipSampling(reportDirectory) &&
           testAnisotropicMipSampling(reportDirectory) &&
           testEwaMipSampling(reportDirectory) &&
           testAnisotropicQualityBudgets(reportDirectory);
}

} // namespace voodka::test::enhanced_renderer
