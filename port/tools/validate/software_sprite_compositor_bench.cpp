#include <windows.h>

#include "software_sprite_compositor.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <numeric>
#include <utility>
#include <vector>

namespace {

constexpr size_t kSamples = 7;
constexpr uint64_t kPixelsPerSample = 1u << 22;

struct Workload {
    uint32_t width;
    uint32_t height;
    uint32_t keyMode;
    uint32_t indexOperation;
    const char* label;
};

uint64_t ticksNow() {
    LARGE_INTEGER value{};
    QueryPerformanceCounter(&value);
    return static_cast<uint64_t>(value.QuadPart);
}

double ticksToNanoseconds(uint64_t ticks) {
    static const double frequency = [] {
        LARGE_INTEGER value{};
        QueryPerformanceFrequency(&value);
        return static_cast<double>(value.QuadPart);
    }();
    return static_cast<double>(ticks) * 1.0e9 /
           frequency;
}

double median(std::array<double, kSamples> values) {
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

double medianAbsoluteDeviation(const std::array<double, kSamples>& values,
                               double center) {
    std::array<double, kSamples> deviations{};
    for (size_t i = 0; i < values.size(); ++i)
        deviations[i] = std::abs(values[i] - center);
    return median(deviations);
}

VoodkaLegacyIndexedSpriteV1 makeCommand(
    const Workload& workload, const std::vector<uint8_t>& source,
    std::vector<uint8_t>& target) {
    VoodkaLegacyIndexedSpriteV1 command{};
    command.struct_size = sizeof(command);
    command.version = 1;
    command.source = source.data();
    command.source_byte_length = source.size();
    command.target = target.data();
    command.target_byte_length = target.size();
    command.source_width = workload.width;
    command.source_height = workload.height;
    command.source_row_stride_bytes = workload.width;
    command.target_width = workload.width;
    command.target_height = workload.height;
    command.target_row_stride_bytes = workload.width;
    command.key_mode = workload.keyMode;
    command.key_index = 0x60;
    command.index_operation = workload.indexOperation;
    command.index_offset = 240;
    return command;
}

bool benchmark(const Workload& workload) {
    const size_t totalPixels = static_cast<size_t>(workload.width) *
                               workload.height;
    const uint32_t iterations = static_cast<uint32_t>(std::max<uint64_t>(
        1u, kPixelsPerSample / totalPixels));
    std::vector<uint8_t> source(totalPixels);
    std::vector<uint8_t> initial(totalPixels);
    for (size_t i = 0; i < totalPixels; ++i) {
        source[i] = static_cast<uint8_t>((i * 37u + (i / 5u) * 11u) & 0xffu);
        if ((i & 3u) == 0) source[i] = 0x60;
        initial[i] = static_cast<uint8_t>((i * 13u + 0xa5u) & 0xffu);
    }
    std::vector<uint8_t> scalar = initial;
    std::vector<uint8_t> simd = initial;
    auto scalarCommand = makeCommand(workload, source, scalar);
    auto simdCommand = makeCommand(workload, source, simd);
    if (voodka::render::indexedSpriteBlitScalarV1(scalarCommand) !=
            VOODKA_SPRITE_STATUS_DRAWN ||
        voodka_indexed_sprite_blit_v1(&simdCommand) !=
            VOODKA_SPRITE_STATUS_DRAWN ||
        scalar != simd) {
        size_t mismatch = 0;
        while (mismatch < scalar.size() && scalar[mismatch] == simd[mismatch])
            ++mismatch;
        std::fprintf(stderr,
            "%s output preflight failed at %zu: scalar=%u simd=%u\n",
            workload.label, mismatch,
            mismatch < scalar.size() ? scalar[mismatch] : 0u,
            mismatch < simd.size() ? simd[mismatch] : 0u);
        return false;
    }

    std::array<double, kSamples> scalarNs{};
    std::array<double, kSamples> simdNs{};
    for (uint32_t warmup = 0; warmup < 8; ++warmup) {
        (void)voodka::render::indexedSpriteBlitScalarV1(scalarCommand);
        (void)voodka_indexed_sprite_blit_v1(&simdCommand);
    }
    for (size_t sample = 0; sample < kSamples; ++sample) {
        const auto runScalar = [&] {
            const uint64_t start = ticksNow();
            for (uint32_t i = 0; i < iterations; ++i)
                (void)voodka::render::indexedSpriteBlitScalarV1(scalarCommand);
            return ticksToNanoseconds(ticksNow() - start);
        };
        const auto runSimd = [&] {
            const uint64_t start = ticksNow();
            for (uint32_t i = 0; i < iterations; ++i)
                (void)voodka_indexed_sprite_blit_v1(&simdCommand);
            return ticksToNanoseconds(ticksNow() - start);
        };
        if ((sample & 1u) == 0) {
            scalarNs[sample] = runScalar();
            simdNs[sample] = runSimd();
        } else {
            simdNs[sample] = runSimd();
            scalarNs[sample] = runScalar();
        }
    }
    const double scalarMedian = median(scalarNs);
    const double simdMedian = median(simdNs);
    std::array<double, kSamples> speedups{};
    for (size_t i = 0; i < kSamples; ++i)
        speedups[i] = scalarNs[i] / simdNs[i];
    const double pairedSpeedup = median(speedups);
    const double scalarPerPixel = scalarMedian /
        (static_cast<double>(iterations) * totalPixels);
    const double simdPerPixel = simdMedian /
        (static_cast<double>(iterations) * totalPixels);
    std::printf("%-22s %4ux%-3u calls=%6u scalar-reference=%7.3f ns/pixel ",
        workload.label, workload.width, workload.height, iterations,
        scalarPerPixel);
    std::printf("SIMD-auto=%7.3f ns/pixel paired=%5.2fx MAD=%4.1f%%/%4.1f%%\n",
        simdPerPixel, pairedSpeedup,
        scalarMedian > 0.0 ? 100.0 * medianAbsoluteDeviation(
            scalarNs, scalarMedian) / scalarMedian : 0.0,
        simdMedian > 0.0 ? 100.0 * medianAbsoluteDeviation(
            simdNs, simdMedian) / simdMedian : 0.0);
    return true;
}

bool benchmarkLegacyLayerComposition() {
    constexpr uint32_t kFrameWidth = 320;
    constexpr uint32_t kFrameHeight = 200;
    constexpr uint32_t kSpriteWidth = 64;
    constexpr uint32_t kSpriteHeight = 50;
    constexpr uint32_t kFramePixels = kFrameWidth * kFrameHeight;
    constexpr uint32_t kIterations = 128;
    std::array<uint8_t, 768> palette{};
    for (size_t i = 0; i < palette.size(); ++i)
        palette[i] = static_cast<uint8_t>((i * 17u + i / 3u) % 64u);
    std::vector<uint8_t> sprite(kSpriteWidth * kSpriteHeight);
    for (size_t i = 0; i < sprite.size(); ++i) {
        sprite[i] = static_cast<uint8_t>((i * 19u + 7u) & 0xffu);
        if ((i % 5u) == 0) sprite[i] = 0;
    }

    VoodkaSpriteAssetViewV1 asset{};
    asset.struct_size = sizeof(asset);
    asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
    asset.pixels = sprite.data();
    asset.byte_length = sprite.size();
    asset.content_identity = 1;
    asset.width = kSpriteWidth;
    asset.height = kSpriteHeight;
    asset.row_stride_bytes = kSpriteWidth;
    asset.pixel_format = VOODKA_SPRITE_PIXEL_INDEX8;
    asset.alpha_mode = VOODKA_SPRITE_ALPHA_COLOR_KEY;
    asset.color_encoding = VOODKA_SPRITE_ENCODING_VGA_DAC6;
    asset.key_index = 0;
    asset.palette = palette.data();
    asset.palette_byte_length = palette.size();
    asset.palette_identity = 2;
    asset.palette_epoch = 1;
    asset.palette_format = VOODKA_SPRITE_PALETTE_DAC6_RGB;

    VoodkaSpriteCommandV1 command{};
    command.struct_size = sizeof(command);
    command.version = VOODKA_SPRITE_COMMAND_VERSION_1;
    command.transform[0] = 1.0;
    command.transform[2] = 127.0;
    command.transform[4] = 1.0;
    command.transform[5] = 73.0;
    command.clip_right = kFrameWidth;
    command.clip_bottom = kFrameHeight;
    command.source_width = kSpriteWidth;
    command.source_height = kSpriteHeight;
    command.sampler = VOODKA_SPRITE_FILTER_NEAREST;
    command.blend_mode = VOODKA_SPRITE_BLEND_SOURCE_OVER;
    command.coverage_mode = VOODKA_SPRITE_COVERAGE_BINARY;
    command.depth_policy = VOODKA_SPRITE_DEPTH_DISABLED;
    for (uint16_t& tint : command.tint_linear_rgba) tint = 65535;
    command.source_factor = VOODKA_SPRITE_FACTOR_ONE;
    command.destination_factor = VOODKA_SPRITE_FACTOR_ZERO;

    std::vector<uint8_t> baseRgba(static_cast<size_t>(kFramePixels) * 4u);
    for (size_t i = 0; i < kFramePixels; ++i) {
        baseRgba[i * 4u + 0] = static_cast<uint8_t>((i * 3u + 11u) & 0xffu);
        baseRgba[i * 4u + 1] = static_cast<uint8_t>((i * 5u + 41u) & 0xffu);
        baseRgba[i * 4u + 2] = static_cast<uint8_t>((i * 7u + 83u) & 0xffu);
        baseRgba[i * 4u + 3] = 255;
    }
    std::vector<uint8_t> oldRgba = baseRgba;
    std::vector<uint8_t> newRgba = baseRgba;
    std::vector<VoodkaRgba16LinearPremultiplied> linearBase(kFramePixels);
    std::vector<VoodkaRgba16LinearPremultiplied> linearWork(kFramePixels);
    const auto& decode = voodka::render::srgbToLinearQ16V1();
    const auto& encode = voodka::render::linearQ16ToSrgb8V1();
    for (size_t i = 0; i < kFramePixels; ++i) {
        linearBase[i] = {
            decode[baseRgba[i * 4u + 0]],
            decode[baseRgba[i * 4u + 1]],
            decode[baseRgba[i * 4u + 2]], 65535};
    }
    VoodkaSpriteTargetV1 linearTarget{};
    linearTarget.struct_size = sizeof(linearTarget);
    linearTarget.version = VOODKA_SPRITE_TARGET_VERSION_1;
    linearTarget.pixels = reinterpret_cast<uint8_t*>(linearWork.data());
    linearTarget.byte_length = linearWork.size() * sizeof(linearWork[0]);
    linearTarget.width = kFrameWidth;
    linearTarget.height = kFrameHeight;
    linearTarget.row_stride_bytes = kFrameWidth * sizeof(linearWork[0]);
    linearTarget.pixel_format =
        VOODKA_SPRITE_TARGET_RGBA16_LINEAR_PREMULTIPLIED;
    linearTarget.depth_format = VOODKA_SPRITE_TARGET_DEPTH_NONE;
    VoodkaSpriteRgba8SrgbTargetV1 rgbaTarget{};
    rgbaTarget.struct_size = sizeof(rgbaTarget);
    rgbaTarget.version = VOODKA_SPRITE_RGBA8_SRGB_TARGET_VERSION_1;
    rgbaTarget.pixels = newRgba.data();
    rgbaTarget.byte_length = newRgba.size();
    rgbaTarget.width = kFrameWidth;
    rgbaTarget.height = kFrameHeight;
    rgbaTarget.row_stride_bytes = kFrameWidth * 4u;

    const auto runOld = [&] {
        std::copy(linearBase.begin(), linearBase.end(), linearWork.begin());
        if (voodka::render::compositeSpriteScalarV1(
                asset, command, linearTarget) != VOODKA_SPRITE_STATUS_DRAWN)
            return false;
        for (size_t i = 0; i < kFramePixels; ++i) {
            oldRgba[i * 4u + 0] = encode[linearWork[i].r];
            oldRgba[i * 4u + 1] = encode[linearWork[i].g];
            oldRgba[i * 4u + 2] = encode[linearWork[i].b];
            oldRgba[i * 4u + 3] = static_cast<uint8_t>(
                (static_cast<uint32_t>(linearWork[i].a) * 255u + 32767u) /
                65535u);
        }
        return true;
    };
    const auto runNew = [&] {
        return voodka::render::compositeIndexedSpriteSrgb8OpaqueV1(
                   asset, command, rgbaTarget) == VOODKA_SPRITE_STATUS_DRAWN;
    };
    if (!runOld() || !runNew() || oldRgba != newRgba) {
        std::fprintf(stderr,
            "legacy sprite layer fast-path preflight failed (RGBA mismatch)\n");
        return false;
    }

    std::array<double, kSamples> oldNs{};
    std::array<double, kSamples> newNs{};
    for (uint32_t warmup = 0; warmup < 4; ++warmup) {
        if (!runOld() || !runNew()) return false;
    }
    for (size_t sample = 0; sample < kSamples; ++sample) {
        const auto measureOld = [&] {
            const uint64_t start = ticksNow();
            for (uint32_t i = 0; i < kIterations; ++i)
                if (!runOld()) return 0.0;
            return ticksToNanoseconds(ticksNow() - start) / kIterations;
        };
        const auto measureNew = [&] {
            const uint64_t start = ticksNow();
            for (uint32_t i = 0; i < kIterations; ++i)
                if (!runNew()) return 0.0;
            return ticksToNanoseconds(ticksNow() - start) / kIterations;
        };
        if ((sample & 1u) == 0) {
            oldNs[sample] = measureOld();
            newNs[sample] = measureNew();
        } else {
            newNs[sample] = measureNew();
            oldNs[sample] = measureOld();
        }
        if (oldNs[sample] <= 0.0 || newNs[sample] <= 0.0) return false;
    }
    const double oldMedian = median(oldNs);
    const double newMedian = median(newNs);
    std::array<double, kSamples> speedups{};
    for (size_t i = 0; i < kSamples; ++i)
        speedups[i] = oldNs[i] / newNs[i];
    std::printf(
        "legacy palette layer 64x50 in 320x200: linear full-frame=%7.3f ms, "
        "opaque sRGB direct=%7.3f ms, paired=%5.2fx, MAD=%4.1f%%/%4.1f%%; "
        "scratch reduced by %zu bytes\n",
        oldMedian / 1.0e6, newMedian / 1.0e6, median(speedups),
        100.0 * medianAbsoluteDeviation(oldNs, oldMedian) / oldMedian,
        100.0 * medianAbsoluteDeviation(newNs, newMedian) / newMedian,
        static_cast<size_t>(kFramePixels) *
            sizeof(VoodkaRgba16LinearPremultiplied));
    return true;
}

bool benchmarkSpriteSampling() {
    constexpr uint32_t kSourceWidth = 128;
    constexpr uint32_t kSourceHeight = 128;
    constexpr uint32_t kTargetWidth = 64;
    constexpr uint32_t kTargetHeight = 50;
    constexpr uint32_t kIterations = 12;
    const size_t sourcePixels =
        static_cast<size_t>(kSourceWidth) * kSourceHeight;
    const size_t targetPixels =
        static_cast<size_t>(kTargetWidth) * kTargetHeight;
    std::vector<VoodkaRgba16LinearPremultiplied> source(sourcePixels);
    std::vector<VoodkaRgba16LinearPremultiplied> initial(targetPixels);
    std::vector<VoodkaRgba16LinearPremultiplied> target(targetPixels);
    for (size_t pixel = 0; pixel < sourcePixels; ++pixel) {
        const uint16_t alpha = static_cast<uint16_t>(
            (pixel * 97u + (pixel / kSourceWidth) * 237u) & 0xffffu);
        const uint16_t r = static_cast<uint16_t>((pixel * 313u) & 0xffffu);
        const uint16_t g = static_cast<uint16_t>((pixel * 173u + 8191u) & 0xffffu);
        const uint16_t b = static_cast<uint16_t>((pixel * 61u + 29017u) & 0xffffu);
        source[pixel] = {
            static_cast<uint16_t>(static_cast<uint32_t>(r) * alpha / 65535u),
            static_cast<uint16_t>(static_cast<uint32_t>(g) * alpha / 65535u),
            static_cast<uint16_t>(static_cast<uint32_t>(b) * alpha / 65535u),
            alpha};
    }
    for (size_t pixel = 0; pixel < targetPixels; ++pixel)
        initial[pixel] = {
            static_cast<uint16_t>((pixel * 71u) & 0xffffu),
            static_cast<uint16_t>((pixel * 113u) & 0xffffu),
            static_cast<uint16_t>((pixel * 47u) & 0xffffu), 65535};

    VoodkaSpriteAssetViewV1 asset{};
    asset.struct_size = sizeof(asset);
    asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
    asset.pixels = reinterpret_cast<const uint8_t*>(source.data());
    asset.byte_length = source.size() * sizeof(source[0]);
    asset.content_identity = 0x5350524954454649ull;
    asset.width = kSourceWidth;
    asset.height = kSourceHeight;
    asset.row_stride_bytes = kSourceWidth * sizeof(source[0]);
    asset.pixel_format = VOODKA_SPRITE_PIXEL_RGBA16_LINEAR_PREMULTIPLIED;
    asset.alpha_mode = VOODKA_SPRITE_ALPHA_PREMULTIPLIED;
    asset.color_encoding = VOODKA_SPRITE_ENCODING_LINEAR;

    VoodkaSpriteTargetV1 spriteTarget{};
    spriteTarget.struct_size = sizeof(spriteTarget);
    spriteTarget.version = VOODKA_SPRITE_TARGET_VERSION_1;
    spriteTarget.pixels = reinterpret_cast<uint8_t*>(target.data());
    spriteTarget.byte_length = target.size() * sizeof(target[0]);
    spriteTarget.width = kTargetWidth;
    spriteTarget.height = kTargetHeight;
    spriteTarget.row_stride_bytes = kTargetWidth * sizeof(target[0]);
    spriteTarget.pixel_format =
        VOODKA_SPRITE_TARGET_RGBA16_LINEAR_PREMULTIPLIED;

    VoodkaSpriteCommandV1 command{};
    command.struct_size = sizeof(command);
    command.version = VOODKA_SPRITE_COMMAND_VERSION_1;
    command.transform[0] = 0.5;
    command.transform[2] = 0.25;
    command.transform[4] = 0.5;
    command.transform[5] = 0.5;
    command.clip_right = kTargetWidth;
    command.clip_bottom = kTargetHeight;
    command.source_width = kSourceWidth;
    command.source_height = kSourceHeight;
    command.blend_mode = VOODKA_SPRITE_BLEND_SOURCE_OVER;
    command.coverage_mode = VOODKA_SPRITE_COVERAGE_BINARY;
    command.depth_policy = VOODKA_SPRITE_DEPTH_DISABLED;
    std::fill_n(command.tint_linear_rgba, 4, uint16_t{65535});

    const std::array<std::pair<uint32_t, const char*>, 4> filters{{
        {VOODKA_SPRITE_FILTER_NEAREST, "nearest"},
        {VOODKA_SPRITE_FILTER_BILINEAR, "bilinear"},
        {VOODKA_SPRITE_FILTER_BICUBIC_MITCHELL, "Mitchell"},
        {VOODKA_SPRITE_FILTER_TRILINEAR, "trilinear"},
    }};
    for (const auto& [filter, label] : filters) {
        command.sampler = filter;
        const auto run = [&] {
            for (uint32_t iteration = 0; iteration < kIterations; ++iteration) {
                std::copy(initial.begin(), initial.end(), target.begin());
                if (voodka::render::compositeSpriteScalarV1(
                        asset, command, spriteTarget) !=
                    VOODKA_SPRITE_STATUS_DRAWN)
                    return false;
            }
            return true;
        };
        if (!run()) {
            std::fprintf(stderr, "sprite %s sampler preflight failed\n", label);
            return false;
        }
        for (uint32_t warmup = 0; warmup < 3; ++warmup)
            if (!run()) return false;
        std::array<double, kSamples> sampleNs{};
        for (size_t sample = 0; sample < kSamples; ++sample) {
            const uint64_t start = ticksNow();
            if (!run()) return false;
            sampleNs[sample] = ticksToNanoseconds(ticksNow() - start) /
                               kIterations;
        }
        const double center = median(sampleNs);
        const double pixelsPerFrame = static_cast<double>(targetPixels);
        uint64_t checksum = 0;
        for (const auto& pixel : target)
            checksum += static_cast<uint64_t>(pixel.r) + pixel.g +
                        pixel.b + pixel.a;
        std::printf(
            "sprite sampler %-9s 128x128 -> 64x50: median=%7.3f us/frame "
            "throughput=%6.2f Mpix/s MAD=%4.1f%% checksum=%016llx\n",
            label, center / 1.0e3, pixelsPerFrame / center * 1.0e3,
            100.0 * medianAbsoluteDeviation(sampleNs, center) / center,
            static_cast<unsigned long long>(checksum));
    }
    return true;
}

bool benchmarkProjectiveSpriteRasterization() {
    constexpr uint32_t kSourceWidth = 128;
    constexpr uint32_t kSourceHeight = 128;
    constexpr uint32_t kTargetWidth = 320;
    constexpr uint32_t kTargetHeight = 200;
    constexpr uint32_t kIterations = 4;
    const size_t sourcePixels =
        static_cast<size_t>(kSourceWidth) * kSourceHeight;
    const size_t targetPixels =
        static_cast<size_t>(kTargetWidth) * kTargetHeight;
    std::vector<VoodkaRgba16LinearPremultiplied> source(sourcePixels);
    std::vector<VoodkaRgba16LinearPremultiplied> initial(targetPixels);
    std::vector<VoodkaRgba16LinearPremultiplied> first(targetPixels);
    std::vector<VoodkaRgba16LinearPremultiplied> second(targetPixels);
    for (size_t pixel = 0; pixel < sourcePixels; ++pixel) {
        const uint16_t alpha = static_cast<uint16_t>(
            24000u + ((pixel * 197u + pixel / kSourceWidth * 53u) % 41536u));
        const uint16_t red = static_cast<uint16_t>((pixel * 313u) & 0xffffu);
        const uint16_t green = static_cast<uint16_t>(
            (pixel * 173u + 8191u) & 0xffffu);
        const uint16_t blue = static_cast<uint16_t>(
            (pixel * 61u + 29017u) & 0xffffu);
        source[pixel] = {
            static_cast<uint16_t>(static_cast<uint32_t>(red) * alpha / 65535u),
            static_cast<uint16_t>(static_cast<uint32_t>(green) * alpha / 65535u),
            static_cast<uint16_t>(static_cast<uint32_t>(blue) * alpha / 65535u),
            alpha};
    }
    for (size_t pixel = 0; pixel < targetPixels; ++pixel)
        initial[pixel] = {
            static_cast<uint16_t>((pixel * 71u) & 0xffffu),
            static_cast<uint16_t>((pixel * 113u) & 0xffffu),
            static_cast<uint16_t>((pixel * 47u) & 0xffffu), 65535};

    VoodkaSpriteAssetViewV1 asset{};
    asset.struct_size = sizeof(asset);
    asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
    asset.pixels = reinterpret_cast<const uint8_t*>(source.data());
    asset.byte_length = source.size() * sizeof(source[0]);
    asset.content_identity = 0x50524f4a53505254ull;
    asset.width = kSourceWidth;
    asset.height = kSourceHeight;
    asset.row_stride_bytes = kSourceWidth * sizeof(source[0]);
    asset.pixel_format = VOODKA_SPRITE_PIXEL_RGBA16_LINEAR_PREMULTIPLIED;
    asset.alpha_mode = VOODKA_SPRITE_ALPHA_PREMULTIPLIED;
    asset.color_encoding = VOODKA_SPRITE_ENCODING_LINEAR;

    VoodkaSpriteTargetV1 target{};
    target.struct_size = sizeof(target);
    target.version = VOODKA_SPRITE_TARGET_VERSION_1;
    target.byte_length = targetPixels * sizeof(first[0]);
    target.width = kTargetWidth;
    target.height = kTargetHeight;
    target.row_stride_bytes = kTargetWidth * sizeof(first[0]);
    target.pixel_format =
        VOODKA_SPRITE_TARGET_RGBA16_LINEAR_PREMULTIPLIED;

    VoodkaSpriteCommandV1 command{};
    command.struct_size = sizeof(command);
    command.version = VOODKA_SPRITE_COMMAND_VERSION_1;
    command.clip_right = kTargetWidth;
    command.clip_bottom = kTargetHeight;
    command.source_width = kSourceWidth;
    command.source_height = kSourceHeight;
    command.sampler = VOODKA_SPRITE_FILTER_BILINEAR;
    command.blend_mode = VOODKA_SPRITE_BLEND_SOURCE_OVER;
    command.coverage_mode = VOODKA_SPRITE_COVERAGE_EDGE_2X2;
    command.depth_policy = VOODKA_SPRITE_DEPTH_DISABLED;
    std::fill_n(command.tint_linear_rgba, 4, uint16_t{65535});

    VoodkaSpriteProjectedPolygonV1 polygon{};
    polygon.struct_size = sizeof(polygon);
    polygon.version = VOODKA_SPRITE_PROJECTED_POLYGON_VERSION_1;
    polygon.vertex_count = 4;
    polygon.vertex[0] = {8 * 256, 12 * 256, 1.0, 0.0, 0.0};
    polygon.vertex[1] = {310 * 256, 4 * 256, 0.5, 64.0, 0.0};
    polygon.vertex[2] = {318 * 256, 188 * 256, 0.5, 64.0, 64.0};
    polygon.vertex[3] = {2 * 256, 196 * 256, 1.0, 0.0, 128.0};

    const auto render = [&](const VoodkaSpriteCommandV1& renderCommand,
                            std::vector<VoodkaRgba16LinearPremultiplied>& output,
                            double* elapsedNs) {
        std::copy(initial.begin(), initial.end(), output.begin());
        target.pixels = reinterpret_cast<uint8_t*>(output.data());
        const uint64_t start = elapsedNs ? ticksNow() : 0;
        for (uint32_t iteration = 0; iteration < kIterations; ++iteration)
            if (voodka::render::compositeSpriteProjectedPolygonV1(
                    asset, renderCommand, polygon, target) !=
                VOODKA_SPRITE_STATUS_DRAWN)
                return false;
        if (elapsedNs)
            *elapsedNs = ticksToNanoseconds(ticksNow() - start) /
                         kIterations;
        return true;
    };
    const double testedPixels =
        static_cast<double>((318 - 2) * (196 - 4));
    const std::array<std::pair<uint32_t, uint32_t>, 4> modes{{
        {VOODKA_SPRITE_FILTER_NEAREST, VOODKA_SPRITE_COVERAGE_BINARY},
        {VOODKA_SPRITE_FILTER_BILINEAR, VOODKA_SPRITE_COVERAGE_BINARY},
        {VOODKA_SPRITE_FILTER_BILINEAR,
         VOODKA_SPRITE_COVERAGE_EDGE_2X2},
        {VOODKA_SPRITE_FILTER_BILINEAR,
         VOODKA_SPRITE_COVERAGE_GEOMETRY_2X2},
    }};
    const std::array<const char*, 4> labels{{
        "nearest/binary", "bilinear/binary", "bilinear/sample2x2",
        "bilinear/geometry2x2"}};
    for (size_t mode = 0; mode < modes.size(); ++mode) {
        command.sampler = modes[mode].first;
        command.coverage_mode = modes[mode].second;
        if (!render(command, first, nullptr) ||
            !render(command, second, nullptr) ||
            std::memcmp(first.data(), second.data(),
                        first.size() * sizeof(first[0])) != 0) {
            std::fprintf(stderr,
                "projective sprite %s deterministic preflight failed\n",
                labels[mode]);
            return false;
        }

        for (uint32_t warmup = 0; warmup < 4; ++warmup)
            if (!render(command, (warmup & 1u) ? first : second, nullptr))
                return false;
        std::array<double, kSamples> sampleNs{};
        for (double& elapsed : sampleNs)
            if (!render(command, first, &elapsed)) return false;
        const double center = median(sampleNs);
        uint64_t checksum = 0;
        for (const auto& pixel : first)
            checksum += static_cast<uint64_t>(pixel.r) + pixel.g +
                        pixel.b + pixel.a;
        std::printf(
            "projective sprite 128x128 -> 320x200: %-16s "
            "median=%7.3f us/composite bbox-throughput=%6.2f Mpix/s "
            "MAD=%4.1f%% checksum=%016llx\n",
            labels[mode], center / 1.0e3, testedPixels / center * 1.0e3,
            100.0 * medianAbsoluteDeviation(sampleNs, center) / center,
            static_cast<unsigned long long>(checksum));
    }
    return true;
}

bool benchmarkLinearSourceOverSpan(uint32_t width, uint32_t height,
                                   const char* label) {
    const uint32_t pixelCount = width * height;
    const uint32_t iterations = std::max<uint32_t>(
        1u, static_cast<uint32_t>((1u << 20) / pixelCount));
    std::vector<VoodkaRgba16LinearPremultiplied> source(pixelCount);
    std::vector<VoodkaRgba16LinearPremultiplied> initial(pixelCount);
    std::vector<VoodkaRgba16LinearPremultiplied> scalar(pixelCount);
    std::vector<VoodkaRgba16LinearPremultiplied> dispatched(pixelCount);
    uint32_t random = 0x42e1b37du;
    auto next = [&]() {
        random = random * 1664525u + 1013904223u;
        return static_cast<uint16_t>(random >> 16);
    };
    for (uint32_t pixel = 0; pixel < pixelCount; ++pixel) {
        const uint16_t sourceAlpha = next();
        source[pixel] = {
            static_cast<uint16_t>(
                static_cast<uint32_t>(sourceAlpha) * next() / 65535u),
            static_cast<uint16_t>(
                static_cast<uint32_t>(sourceAlpha) * next() / 65535u),
            static_cast<uint16_t>(
                static_cast<uint32_t>(sourceAlpha) * next() / 65535u),
            sourceAlpha};
        const uint16_t destinationAlpha = next();
        initial[pixel] = {
            static_cast<uint16_t>(
                static_cast<uint32_t>(destinationAlpha) * next() / 65535u),
            static_cast<uint16_t>(
                static_cast<uint32_t>(destinationAlpha) * next() / 65535u),
            static_cast<uint16_t>(
                static_cast<uint32_t>(destinationAlpha) * next() / 65535u),
            destinationAlpha};
    }

    const auto runScalar = [&] {
        std::copy(initial.begin(), initial.end(), scalar.begin());
        for (uint32_t iteration = 0; iteration < iterations; ++iteration)
            voodka::render::sourceOverPremultipliedSpanScalarV1(
                reinterpret_cast<const uint8_t*>(source.data()),
                reinterpret_cast<uint8_t*>(scalar.data()), pixelCount);
    };
    const auto runDispatched = [&] {
        std::copy(initial.begin(), initial.end(), dispatched.begin());
        for (uint32_t iteration = 0; iteration < iterations; ++iteration)
            voodka::render::sourceOverPremultipliedSpanV1(
                reinterpret_cast<const uint8_t*>(source.data()),
                reinterpret_cast<uint8_t*>(dispatched.data()), pixelCount);
    };
    voodka::render::sourceOverPremultipliedSpanScalarV1(
        reinterpret_cast<const uint8_t*>(source.data()),
        reinterpret_cast<uint8_t*>(scalar.data()), pixelCount);
    voodka::render::sourceOverPremultipliedSpanV1(
        reinterpret_cast<const uint8_t*>(source.data()),
        reinterpret_cast<uint8_t*>(dispatched.data()), pixelCount);
    if (std::memcmp(scalar.data(), dispatched.data(),
                    static_cast<size_t>(pixelCount) * sizeof(scalar[0])) != 0) {
        std::fprintf(stderr, "%s scalar/SIMD preflight differed\n", label);
        return false;
    }

    std::array<double, kSamples> scalarNs{};
    std::array<double, kSamples> dispatchedNs{};
    for (uint32_t warmup = 0; warmup < 4; ++warmup) {
        runScalar();
        runDispatched();
    }
    for (size_t sample = 0; sample < kSamples; ++sample) {
        const auto measure = [&](const auto& function) {
            const uint64_t start = ticksNow();
            function();
            return ticksToNanoseconds(ticksNow() - start);
        };
        if ((sample & 1u) == 0) {
            scalarNs[sample] = measure(runScalar);
            dispatchedNs[sample] = measure(runDispatched);
        } else {
            dispatchedNs[sample] = measure(runDispatched);
            scalarNs[sample] = measure(runScalar);
        }
    }
    const double scalarMedian = median(scalarNs);
    const double dispatchedMedian = median(dispatchedNs);
    std::array<double, kSamples> speedups{};
    for (size_t sample = 0; sample < kSamples; ++sample)
        speedups[sample] = scalarNs[sample] / dispatchedNs[sample];
    const double pixelsMeasured =
        static_cast<double>(pixelCount) * iterations;
    std::printf(
        "%-22s %4ux%-3u calls=%5u scalar=%7.3f ns/pixel "
        "SSE2/AVX2-dispatch=%7.3f ns/pixel paired=%5.2fx MAD=%4.1f%%/%4.1f%%\n",
        label, width, height, iterations,
        scalarMedian / pixelsMeasured, dispatchedMedian / pixelsMeasured,
        median(speedups),
        100.0 * medianAbsoluteDeviation(scalarNs, scalarMedian) / scalarMedian,
        100.0 * medianAbsoluteDeviation(dispatchedNs, dispatchedMedian) /
            dispatchedMedian);
    return true;
}

}  // namespace

int main() {
    LARGE_INTEGER frequency{};
    if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0) {
        std::fprintf(stderr, "QPC unavailable\n");
        return 1;
    }
    const uint32_t backend = voodka_indexed_sprite_backend_v1();
    std::printf("Indexed sprite kernel benchmark; QPC, 8 warmups, 7 alternating pairs; backend=%s\n",
        backend == VOODKA_SPRITE_SIMD_BACKEND_AVX2 ? "AVX2" : "SSE2");
    for (const Workload workload : {
             Workload{8, 8, VOODKA_SPRITE_ALPHA_OPAQUE,
                      VOODKA_SPRITE_INDEX_COPY, "tiny opaque copy"},
             Workload{64, 50, VOODKA_SPRITE_ALPHA_COLOR_KEY,
                      VOODKA_SPRITE_INDEX_COPY, "P4 keyed copy"},
             Workload{64, 64, VOODKA_SPRITE_ALPHA_COLOR_KEY,
                      VOODKA_SPRITE_INDEX_COPY, "scene keyed copy"},
             Workload{64, 64, VOODKA_SPRITE_ALPHA_COLOR_KEY,
                      VOODKA_SPRITE_INDEX_ADD_OFFSET, "P1 keyed index add"},
             Workload{256, 200, VOODKA_SPRITE_ALPHA_COLOR_KEY,
                      VOODKA_SPRITE_INDEX_COPY, "large keyed copy"},
             Workload{256, 200, VOODKA_SPRITE_ALPHA_OPAQUE,
                      VOODKA_SPRITE_INDEX_ADD_OFFSET, "large opaque add"}})
        if (!benchmark(workload)) return 2;
    if (!benchmarkLegacyLayerComposition()) return 3;
    if (!benchmarkSpriteSampling()) return 4;
    if (!benchmarkProjectiveSpriteRasterization()) return 5;
    for (const auto& workload : {
             std::array<uint32_t, 2>{8, 8},
             std::array<uint32_t, 2>{64, 50},
             std::array<uint32_t, 2>{256, 200}}) {
        const char* label = workload[0] == 8 ? "small premul source-over"
            : workload[0] == 64 ? "scene premul source-over"
                                : "large premul source-over";
        if (!benchmarkLinearSourceOverSpan(
                workload[0], workload[1], label))
            return 6;
    }
    return 0;
}
