#include "software_sprite_compositor.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <limits>
#include <utility>
#include <vector>

namespace {

int g_failures = 0;

#define CHECK(expression) \
    do { \
        if (!(expression)) { \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, \
                         #expression); \
            ++g_failures; \
        } \
    } while (0)

VoodkaSpriteAssetViewV1 indexedAsset(const uint8_t* pixels, uint32_t width,
                                    uint32_t height, uint32_t stride,
                                    const uint8_t* palette,
                                    uint32_t alphaMode, uint32_t key) {
    VoodkaSpriteAssetViewV1 asset{};
    asset.struct_size = sizeof(asset);
    asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
    asset.pixels = pixels;
    asset.byte_length = static_cast<uint64_t>(stride) * height;
    asset.content_identity = 1;
    asset.width = width;
    asset.height = height;
    asset.row_stride_bytes = stride;
    asset.pixel_format = VOODKA_SPRITE_PIXEL_INDEX8;
    asset.alpha_mode = alphaMode;
    asset.color_encoding = VOODKA_SPRITE_ENCODING_VGA_DAC6;
    asset.key_index = key;
    asset.palette = palette;
    asset.palette_byte_length = 768;
    asset.palette_identity = 2;
    asset.palette_epoch = 1;
    asset.palette_format = VOODKA_SPRITE_PALETTE_DAC6_RGB;
    return asset;
}

VoodkaSpriteCommandV1 command(uint32_t sourceWidth, uint32_t sourceHeight) {
    VoodkaSpriteCommandV1 result{};
    result.struct_size = sizeof(result);
    result.version = VOODKA_SPRITE_COMMAND_VERSION_1;
    result.transform[0] = 1.0;
    result.transform[4] = 1.0;
    result.clip_right = 320;
    result.clip_bottom = 200;
    result.source_width = sourceWidth;
    result.source_height = sourceHeight;
    result.sampler = VOODKA_SPRITE_FILTER_NEAREST;
    result.blend_mode = VOODKA_SPRITE_BLEND_SOURCE_OVER;
    result.coverage_mode = VOODKA_SPRITE_COVERAGE_BINARY;
    result.depth_policy = VOODKA_SPRITE_DEPTH_DISABLED;
    for (uint16_t& tint : result.tint_linear_rgba) tint = 65535;
    result.source_factor = VOODKA_SPRITE_FACTOR_ONE;
    result.destination_factor = VOODKA_SPRITE_FACTOR_ZERO;
    return result;
}

struct TargetStorage {
    uint32_t width;
    uint32_t height;
    uint32_t stride;
    std::vector<VoodkaRgba16LinearPremultiplied> color;
    std::vector<float> depth;
    VoodkaSpriteTargetV1 view{};

    TargetStorage(uint32_t w, uint32_t h, bool withDepth = false)
        : width(w), height(h), stride(w * sizeof(VoodkaRgba16LinearPremultiplied)),
          color(static_cast<size_t>(w) * h) {
        view.struct_size = sizeof(view);
        view.version = VOODKA_SPRITE_TARGET_VERSION_1;
        view.pixels = reinterpret_cast<uint8_t*>(color.data());
        view.byte_length = static_cast<uint64_t>(stride) * height;
        view.width = width;
        view.height = height;
        view.row_stride_bytes = stride;
        view.pixel_format = VOODKA_SPRITE_TARGET_RGBA16_LINEAR_PREMULTIPLIED;
        if (withDepth) {
            depth.assign(static_cast<size_t>(w) * h,
                         std::numeric_limits<float>::infinity());
            view.depth = depth.data();
            view.depth_byte_length = depth.size() * sizeof(float);
            view.depth_row_stride_bytes = width * sizeof(float);
            view.depth_format = VOODKA_SPRITE_TARGET_DEPTH_FLOAT32;
        }
    }

    TargetStorage(const TargetStorage&) = delete;
    TargetStorage& operator=(const TargetStorage&) = delete;
    TargetStorage(TargetStorage&& other) noexcept
        : width(other.width), height(other.height), stride(other.stride),
          color(std::move(other.color)), depth(std::move(other.depth)),
          view(other.view) {
        rebind();
    }
    TargetStorage& operator=(TargetStorage&& other) noexcept {
        if (this == &other) return *this;
        width = other.width;
        height = other.height;
        stride = other.stride;
        color = std::move(other.color);
        depth = std::move(other.depth);
        view = other.view;
        rebind();
        return *this;
    }

    VoodkaRgba16LinearPremultiplied& at(uint32_t x, uint32_t y) {
        return color[static_cast<size_t>(y) * width + x];
    }

    void rebind() {
        view.pixels = reinterpret_cast<uint8_t*>(color.data());
        view.depth = depth.empty() ? nullptr : depth.data();
    }
};

void makePalette(std::array<uint8_t, 768>& palette) {
    palette.fill(0);
    palette[3] = 63;       // index 1: red
    palette[3 * 2 + 1] = 63; // index 2: green
    palette[3 * 3 + 2] = 63; // index 3: blue
    palette[3 * 4] = 31;
    palette[3 * 4 + 1] = 31;
    palette[3 * 4 + 2] = 31;
    palette[3 * 0x60] = 63; // P3's nonzero key index is an ordinary color.
}

void testTransferTables() {
    const auto& decode = voodka::render::srgbToLinearQ16V1();
    const auto& encode = voodka::render::linearQ16ToSrgb8V1();
    CHECK(decode.front() == 0);
    CHECK(decode.back() == 65535);
    CHECK(encode.front() == 0);
    CHECK(encode.back() == 255);
    for (uint32_t value = 1; value < decode.size(); ++value)
        CHECK(decode[value] >= decode[value - 1]);
    for (uint32_t value = 0; value < 256; ++value) {
        CHECK(voodka_srgb8_to_linear16_v1(static_cast<uint8_t>(value)) ==
              decode[value]);
        CHECK(voodka_linear16_to_srgb8_v1(decode[value]) == value);
    }
    CHECK(voodka::render::multiplyUnorm16(65535, 65535) == 65535);
    CHECK(voodka::render::multiplyUnorm16(32768, 32768) == 16384);
    CHECK(voodka::render::multiplyUnorm16(65535, 32768) == 32768);
}

void testSourceOverAndBlendModes() {
    VoodkaRgba16LinearPremultiplied source{32768, 0, 0, 32768};
    VoodkaRgba16LinearPremultiplied destination{0, 0, 65535, 65535};
    voodka::render::sourceOverPremultiplied(source, destination);
    CHECK(destination.r == 32768);
    CHECK(destination.g == 0);
    CHECK(destination.b == 32767);
    CHECK(destination.a == 65535);

    source = {65535, 0, 0, 65535};
    destination = {0, 32768, 0, 65535};
    voodka::render::blendPremultiplied(
        source, destination, VOODKA_SPRITE_BLEND_MULTIPLY,
        VOODKA_SPRITE_FACTOR_ONE, VOODKA_SPRITE_FACTOR_ZERO);
    CHECK(destination.r == 0 && destination.g == 0 && destination.b == 0);
    CHECK(destination.a == 65535);

    source = {65535, 0, 0, 65535};
    destination = {0, 32768, 0, 65535};
    voodka::render::blendPremultiplied(
        source, destination, VOODKA_SPRITE_BLEND_CUSTOM_FACTORS,
        VOODKA_SPRITE_FACTOR_SOURCE_ALPHA,
        VOODKA_SPRITE_FACTOR_INV_SOURCE_ALPHA);
    CHECK(destination.r == 65535 && destination.g == 0 &&
          destination.b == 0 && destination.a == 65535);
}

void testSourceOverSpanSimdParity() {
    const uint32_t backend = voodka_indexed_sprite_backend_v1();
    CHECK(backend == VOODKA_SPRITE_SIMD_BACKEND_SSE2 ||
          backend == VOODKA_SPRITE_SIMD_BACKEND_AVX2);

    constexpr uint32_t kPixelCount = 513;
    constexpr uint8_t kGuard = 0xa7;
    std::vector<uint8_t> sourceBytes(
        1u + static_cast<size_t>(kPixelCount) * 8u + 1u, kGuard);
    std::vector<uint8_t> initialBytes(
        3u + static_cast<size_t>(kPixelCount) * 8u + 2u, kGuard);
    uint32_t random = 0x9367ab1du;
    auto nextRandom = [&]() {
        random = random * 1664525u + 1013904223u;
        return static_cast<uint16_t>(random >> 16);
    };
    for (uint32_t pixel = 0; pixel < kPixelCount; ++pixel) {
        const uint16_t alpha = nextRandom();
        VoodkaRgba16LinearPremultiplied source{
            static_cast<uint16_t>((static_cast<uint32_t>(alpha) * nextRandom()) /
                                  65535u),
            static_cast<uint16_t>((static_cast<uint32_t>(alpha) * nextRandom()) /
                                  65535u),
            static_cast<uint16_t>((static_cast<uint32_t>(alpha) * nextRandom()) /
                                  65535u),
            alpha};
        if ((pixel % 7u) == 0) source.r = 65535;
        const uint16_t destinationAlpha = nextRandom();
        VoodkaRgba16LinearPremultiplied destination{
            static_cast<uint16_t>(
                (static_cast<uint32_t>(destinationAlpha) * nextRandom()) /
                65535u),
            static_cast<uint16_t>(
                (static_cast<uint32_t>(destinationAlpha) * nextRandom()) /
                65535u),
            static_cast<uint16_t>(
                (static_cast<uint32_t>(destinationAlpha) * nextRandom()) /
                65535u),
            destinationAlpha};
        if ((pixel % 11u) == 0) destination.b = 65535;
        std::memcpy(sourceBytes.data() + 1u + pixel * 8u,
                    &source, sizeof(source));
        std::memcpy(initialBytes.data() + 3u + pixel * 8u,
                    &destination, sizeof(destination));
    }

    for (uint32_t count = 0; count <= kPixelCount; ++count) {
        auto scalar = initialBytes;
        auto sse2 = initialBytes;
        auto dispatched = initialBytes;
        auto avx2 = initialBytes;
        voodka::render::sourceOverPremultipliedSpanScalarV1(
            sourceBytes.data() + 1u, scalar.data() + 3u, count);
        voodka::render::sourceOverPremultipliedSpanSse2V1(
            sourceBytes.data() + 1u, sse2.data() + 3u, count);
        voodka::render::sourceOverPremultipliedSpanV1(
            sourceBytes.data() + 1u, dispatched.data() + 3u, count);
        CHECK(scalar == sse2);
        CHECK(scalar == dispatched);
        if (backend == VOODKA_SPRITE_SIMD_BACKEND_AVX2) {
            voodka::render::sourceOverPremultipliedSpanAvx2V1(
                sourceBytes.data() + 1u, avx2.data() + 3u, count);
            CHECK(scalar == avx2);
        }
        CHECK(std::all_of(scalar.begin(), scalar.begin() + 3,
                          [=](uint8_t value) { return value == kGuard; }));
        CHECK(std::all_of(scalar.end() - 2, scalar.end(),
                          [=](uint8_t value) { return value == kGuard; }));
    }

    constexpr uint32_t kAssetWidth = 11;
    constexpr uint32_t kAssetHeight = 5;
    constexpr uint32_t kTargetWidth = 16;
    constexpr uint32_t kTargetHeight = 8;
    constexpr uint32_t kAssetStride = kAssetWidth * 8u + 3u;
    constexpr uint32_t kTargetStride = kTargetWidth * 8u + 5u;
    std::vector<uint8_t> assetBytes(1u + kAssetStride * kAssetHeight, 0x5d);
    std::vector<uint8_t> initialTarget(2u + kTargetStride * kTargetHeight, 0xc3);
    for (uint32_t y = 0; y < kAssetHeight; ++y) {
        for (uint32_t x = 0; x < kAssetWidth; ++x) {
            const uint16_t alpha = static_cast<uint16_t>(
                ((x * 37u + y * 59u) & 0xffu) * 257u);
            const VoodkaRgba16LinearPremultiplied pixel{
                static_cast<uint16_t>(alpha / 3u),
                static_cast<uint16_t>(alpha / 5u),
                static_cast<uint16_t>(alpha / 7u), alpha};
            std::memcpy(assetBytes.data() + 1u + y * kAssetStride + x * 8u,
                        &pixel, sizeof(pixel));
        }
    }
    for (uint32_t y = 0; y < kTargetHeight; ++y) {
        for (uint32_t x = 0; x < kTargetWidth; ++x) {
            const VoodkaRgba16LinearPremultiplied pixel{
                static_cast<uint16_t>(x * 1800u),
                static_cast<uint16_t>(y * 2400u),
                static_cast<uint16_t>((x + y) * 1100u), 65535};
            std::memcpy(initialTarget.data() + 2u + y * kTargetStride + x * 8u,
                        &pixel, sizeof(pixel));
        }
    }

    VoodkaSpriteAssetViewV1 asset{};
    asset.struct_size = sizeof(asset);
    asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
    asset.pixels = assetBytes.data() + 1u;
    asset.byte_length = assetBytes.size() - 1u;
    asset.content_identity = 0x5350524954450001ull;
    asset.width = kAssetWidth;
    asset.height = kAssetHeight;
    asset.row_stride_bytes = kAssetStride;
    asset.pixel_format = VOODKA_SPRITE_PIXEL_RGBA16_LINEAR_PREMULTIPLIED;
    asset.alpha_mode = VOODKA_SPRITE_ALPHA_PREMULTIPLIED;
    asset.color_encoding = VOODKA_SPRITE_ENCODING_LINEAR;

    VoodkaSpriteCommandV1 command{};
    command.struct_size = sizeof(command);
    command.version = VOODKA_SPRITE_COMMAND_VERSION_1;
    command.transform[0] = 1.0;
    command.transform[2] = 2.0;
    command.transform[4] = 1.0;
    command.transform[5] = 1.0;
    command.clip_left = 5;
    command.clip_top = 2;
    command.clip_right = 11;
    command.clip_bottom = 4;
    command.source_x = 1;
    command.source_y = 1;
    command.source_width = 8;
    command.source_height = 3;
    command.sampler = VOODKA_SPRITE_FILTER_NEAREST;
    command.blend_mode = VOODKA_SPRITE_BLEND_SOURCE_OVER;
    command.coverage_mode = VOODKA_SPRITE_COVERAGE_BINARY;
    command.depth_policy = VOODKA_SPRITE_DEPTH_DISABLED;
    for (uint16_t& tint : command.tint_linear_rgba) tint = 65535;
    command.source_factor = VOODKA_SPRITE_FACTOR_ONE;
    command.destination_factor = VOODKA_SPRITE_FACTOR_ZERO;

    auto scalarTargetBytes = initialTarget;
    auto dispatchTargetBytes = initialTarget;
    const auto makeTarget = [=](std::vector<uint8_t>& bytes) {
        VoodkaSpriteTargetV1 target{};
        target.struct_size = sizeof(target);
        target.version = VOODKA_SPRITE_TARGET_VERSION_1;
        target.pixels = bytes.data() + 2u;
        target.byte_length = bytes.size() - 2u;
        target.width = kTargetWidth;
        target.height = kTargetHeight;
        target.row_stride_bytes = kTargetStride;
        target.pixel_format =
            VOODKA_SPRITE_TARGET_RGBA16_LINEAR_PREMULTIPLIED;
        return target;
    };
    VoodkaSpriteTargetV1 scalarTarget = makeTarget(scalarTargetBytes);
    VoodkaSpriteTargetV1 dispatchTarget = makeTarget(dispatchTargetBytes);
    CHECK(voodka::render::compositeSpriteScalarV1(
              asset, command, scalarTarget) == VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(voodka::render::compositeSpriteV1(
              asset, command, dispatchTarget) == VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(scalarTargetBytes == dispatchTargetBytes);
}

uint16_t unorm16(double value) {
    return static_cast<uint16_t>(std::lround(value * 65535.0));
}

void testNamedBlendModeReferenceValues() {
    constexpr uint32_t modes[] = {
        VOODKA_SPRITE_BLEND_ADD,
        VOODKA_SPRITE_BLEND_SUBTRACT,
        VOODKA_SPRITE_BLEND_MULTIPLY,
        VOODKA_SPRITE_BLEND_SCREEN,
        VOODKA_SPRITE_BLEND_OVERLAY,
        VOODKA_SPRITE_BLEND_SOFT_LIGHT,
        VOODKA_SPRITE_BLEND_HARD_LIGHT,
        VOODKA_SPRITE_BLEND_MINIMUM,
        VOODKA_SPRITE_BLEND_MAXIMUM,
        VOODKA_SPRITE_BLEND_DIFFERENCE,
    };
    constexpr double expected[][3] = {
        {1.0, 0.95, 0.8},
        {0.5, 0.0, 0.4},
        {0.1875, 0.15, 0.12},
        {0.8125, 0.8, 0.68},
        {0.625, 0.3, 0.36},
        {0.65625, 0.324, 0.456},
        {0.375, 0.6, 0.24},
        {0.25, 0.2, 0.2},
        {0.75, 0.75, 0.6},
        {0.5, 0.55, 0.4},
    };
    for (size_t modeIndex = 0; modeIndex < std::size(modes); ++modeIndex) {
        const VoodkaRgba16LinearPremultiplied source{
            unorm16(0.25), unorm16(0.75), unorm16(0.2), 65535};
        VoodkaRgba16LinearPremultiplied result{
            unorm16(0.75), unorm16(0.2), unorm16(0.6), 65535};
        voodka::render::blendPremultiplied(
            source, result, modes[modeIndex], VOODKA_SPRITE_FACTOR_ONE,
            VOODKA_SPRITE_FACTOR_ZERO);
        const uint16_t actual[] = {result.r, result.g, result.b};
        for (size_t channel = 0; channel < std::size(actual); ++channel) {
            const int difference = std::abs(
                static_cast<int>(actual[channel]) -
                static_cast<int>(unorm16(expected[modeIndex][channel])));
            if (difference > 2) {
                std::fprintf(stderr,
                    "blend reference mismatch mode=%u channel=%zu actual=%u expected=%u diff=%d\n",
                    modes[modeIndex], channel, actual[channel],
                    unorm16(expected[modeIndex][channel]), difference);
            }
            CHECK(difference <= 2);
        }
        CHECK(result.a == 65535);
        CHECK(result.r <= result.a && result.g <= result.a &&
              result.b <= result.a);
    }
}

void testKeyModesAndClipping() {
    std::array<uint8_t, 768> palette{};
    makePalette(palette);
    const std::array<uint8_t, 4> pixels{1, 2, 3, 4};
    auto asset = indexedAsset(pixels.data(), 2, 2, 2, palette.data(),
                              VOODKA_SPRITE_ALPHA_COLOR_KEY, 0);
    auto draw = command(2, 2);
    draw.transform[2] = -1.0;
    draw.transform[5] = -1.0;
    TargetStorage target(3, 3);
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &target.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(target.at(0, 0).r == target.at(0, 0).g &&
          target.at(0, 0).g == target.at(0, 0).b &&
          target.at(0, 0).a == 65535); // clipped source texel [1,1] = index 4
    CHECK(target.at(1, 0).a == 0 && target.at(0, 1).a == 0);

    draw = command(2, 2);
    draw.transform[2] = 1.0;
    draw.transform[5] = 1.0;
    draw.clip_left = 2;
    draw.clip_top = 2;
    draw.clip_right = 3;
    draw.clip_bottom = 3;
    target = TargetStorage(3, 3);
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &target.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(target.at(2, 2).r == target.at(2, 2).g &&
          target.at(2, 2).g == target.at(2, 2).b &&
          target.at(2, 2).a == 65535);
    CHECK(target.at(1, 2).a == 0 && target.at(2, 1).a == 0);

    const std::array<uint8_t, 2> specialKeyPixels{0x60, 2};
    asset = indexedAsset(specialKeyPixels.data(), 2, 1, 2, palette.data(),
                         VOODKA_SPRITE_ALPHA_COLOR_KEY, 0x60);
    draw = command(2, 1);
    target = TargetStorage(2, 1);
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &target.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(target.at(0, 0).a == 0); // P3 key is 0x60, not zero.
    CHECK(target.at(1, 0).g == 65535);

    const std::array<uint8_t, 1> opaqueZero{0};
    asset = indexedAsset(opaqueZero.data(), 1, 1, 1, palette.data(),
                         VOODKA_SPRITE_ALPHA_OPAQUE, 0);
    palette[0] = 63;
    draw = command(1, 1);
    target = TargetStorage(1, 1);
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &target.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(target.at(0, 0).r == 65535 && target.at(0, 0).a == 65535);
}

void testOpaqueIndexedSrgbSpecialization() {
    std::array<uint8_t, 768> palette{};
    palette[244 * 3 + 0] = 1;
    palette[244 * 3 + 1] = 2;
    palette[244 * 3 + 2] = 3;
    palette[243 * 3 + 0] = 63;
    palette[243 * 3 + 2] = 31;
    const std::array<uint8_t, 4> pixels{1, 0, 4, 3};
    auto asset = indexedAsset(pixels.data(), 4, 1, 4, palette.data(),
                              VOODKA_SPRITE_ALPHA_COLOR_KEY, 0);
    auto draw = command(4, 1);
    draw.transform[2] = -1.0;
    draw.transform[5] = 1.0;
    draw.index_operation = VOODKA_SPRITE_INDEX_ADD_OFFSET;
    draw.index_offset = 240;

    std::array<uint8_t, 32> rgba{};
    rgba.fill(0xa5);
    VoodkaSpriteRgba8SrgbTargetV1 target{};
    target.struct_size = sizeof(target);
    target.version = VOODKA_SPRITE_RGBA8_SRGB_TARGET_VERSION_1;
    target.pixels = rgba.data();
    target.byte_length = rgba.size();
    target.width = 3;
    target.height = 2;
    target.row_stride_bytes = 16;
    CHECK(voodka::render::compositeIndexedSpriteSrgb8OpaqueV1(
              asset, draw, target) == VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(rgba[16] == 0xa5 && rgba[17] == 0xa5 && rgba[18] == 0xa5 &&
          rgba[19] == 0xa5); // clipped keyed source preserves destination.
    CHECK(rgba[20] == 4 && rgba[21] == 8 && rgba[22] == 12 &&
          rgba[23] == 255);
    CHECK(rgba[24] == 255 && rgba[25] == 0 && rgba[26] == 125 &&
          rgba[27] == 255);
    CHECK(rgba[28] == 0xa5 && rgba[29] == 0xa5 && rgba[30] == 0xa5 &&
          rgba[31] == 0xa5); // row padding remains untouched.
    for (size_t i = 0; i < 16; ++i) CHECK(rgba[i] == 0xa5);

    const auto before = rgba;
    draw.transform[0] = 2.0;
    CHECK(voodka::render::compositeIndexedSpriteSrgb8OpaqueV1(
              asset, draw, target) == VOODKA_SPRITE_STATUS_INVALID);
    CHECK(rgba == before);
}

void testFilteredTransparentEdges() {
    const std::array<uint8_t, 8> rgba{
        255, 0, 0, 255,
        0, 0, 255, 0,
    };
    VoodkaSpriteAssetViewV1 asset{};
    asset.struct_size = sizeof(asset);
    asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
    asset.pixels = rgba.data();
    asset.byte_length = rgba.size();
    asset.width = 2;
    asset.height = 1;
    asset.row_stride_bytes = 8;
    asset.pixel_format = VOODKA_SPRITE_PIXEL_RGBA8;
    asset.alpha_mode = VOODKA_SPRITE_ALPHA_STRAIGHT;
    asset.color_encoding = VOODKA_SPRITE_ENCODING_SRGB;
    auto draw = command(2, 1);
    draw.transform[0] = 2.0;
    draw.sampler = VOODKA_SPRITE_FILTER_BILINEAR;
    TargetStorage target(4, 2);
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &target.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(target.at(1, 0).a > 0 && target.at(1, 0).a < 65535);
    CHECK(target.at(1, 0).r == target.at(1, 0).a);
    CHECK(target.at(1, 0).b == 0); // hidden transparent blue cannot bleed.

    draw.sampler = VOODKA_SPRITE_FILTER_BICUBIC_MITCHELL;
    target = TargetStorage(4, 2);
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &target.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    for (const auto& pixel : target.color) {
        CHECK(pixel.r <= pixel.a && pixel.g <= pixel.a && pixel.b <= pixel.a);
    }

    const std::array<uint8_t, 4> malformedPremultiplied{255, 32, 16, 64};
    asset.pixels = malformedPremultiplied.data();
    asset.byte_length = malformedPremultiplied.size();
    asset.width = 1;
    asset.height = 1;
    asset.row_stride_bytes = 4;
    asset.alpha_mode = VOODKA_SPRITE_ALPHA_PREMULTIPLIED;
    asset.color_encoding = VOODKA_SPRITE_ENCODING_LINEAR;
    draw = command(1, 1);
    target = TargetStorage(1, 1);
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &target.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(target.at(0, 0).r == target.at(0, 0).a);
    CHECK(target.at(0, 0).g <= target.at(0, 0).a &&
          target.at(0, 0).b <= target.at(0, 0).a);
}

void testTrilinearMipFilteringAndPaletteEpoch() {
    std::array<uint8_t, 768> palette{};
    palette[3] = 63;       // index 1: red
    palette[3 * 2 + 1] = 63; // index 2: green
    std::array<uint8_t, 16> pixels{};
    for (uint32_t y = 0; y < 4; ++y)
        for (uint32_t x = 0; x < 4; ++x)
            pixels[y * 4u + x] = ((x + y) & 1u) == 0 ? 1 : 0;
    auto asset = indexedAsset(pixels.data(), 4, 4, 4, palette.data(),
                              VOODKA_SPRITE_ALPHA_COLOR_KEY, 0);
    auto draw = command(4, 4);
    draw.transform[0] = 0.25;
    draw.transform[4] = 0.25;
    draw.sampler = VOODKA_SPRITE_FILTER_TRILINEAR;
    TargetStorage target(1, 1);
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &target.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(std::abs(static_cast<int>(target.at(0, 0).a) - 32768) <= 1);
    CHECK(std::abs(static_cast<int>(target.at(0, 0).r) - 32768) <= 1);
    CHECK(target.at(0, 0).g == 0 && target.at(0, 0).b == 0 &&
          target.at(0, 0).r == target.at(0, 0).a);

    // Same source identity and palette identity, new epoch: the cached mip
    // must be rebuilt from the updated VGA colors instead of returning red.
    palette[3] = 0;
    palette[3 * 1 + 1] = 63;
    asset.palette_epoch = 2;
    TargetStorage recolored(1, 1);
    CHECK(voodka_sprite_composite_scalar_v1(
              &asset, &draw, &recolored.view) == VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(std::abs(static_cast<int>(recolored.at(0, 0).a) - 32768) <= 1);
    CHECK(recolored.at(0, 0).r == 0 &&
          std::abs(static_cast<int>(recolored.at(0, 0).g) - 32768) <= 1 &&
          recolored.at(0, 0).b == 0 &&
          recolored.at(0, 0).g == recolored.at(0, 0).a);

    asset.content_identity = 0;
    TargetStorage unversioned(1, 1);
    CHECK(voodka_sprite_composite_scalar_v1(
              &asset, &draw, &unversioned.view) == VOODKA_SPRITE_STATUS_INVALID);
    CHECK(unversioned.at(0, 0).a == 0);
}

void testCoverageMaskTint() {
    const std::array<uint8_t, 3> mask{0, 128, 255};
    VoodkaSpriteAssetViewV1 asset{};
    asset.struct_size = sizeof(asset);
    asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
    asset.pixels = mask.data();
    asset.byte_length = mask.size();
    asset.content_identity = 42;
    asset.width = 3;
    asset.height = 1;
    asset.row_stride_bytes = 3;
    asset.pixel_format = VOODKA_SPRITE_PIXEL_MASK8;
    asset.alpha_mode = VOODKA_SPRITE_ALPHA_STRAIGHT;
    asset.color_encoding = VOODKA_SPRITE_ENCODING_LINEAR;
    auto draw = command(3, 1);
    draw.tint_linear_rgba[0] = 65535;
    draw.tint_linear_rgba[1] = 0;
    draw.tint_linear_rgba[2] = 0;
    TargetStorage target(3, 1);
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &target.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(target.at(0, 0).a == 0);
    CHECK(target.at(1, 0).a == 32896 && target.at(1, 0).r == 32896 &&
          target.at(1, 0).g == 0 && target.at(1, 0).b == 0);
    CHECK(target.at(2, 0).a == 65535 && target.at(2, 0).r == 65535 &&
          target.at(2, 0).g == 0 && target.at(2, 0).b == 0);
}

void testAffineCoverageAndDepth() {
    std::array<uint8_t, 768> palette{};
    makePalette(palette);
    const std::array<uint8_t, 4> pixels{1, 2, 3, 4};
    const auto asset = indexedAsset(pixels.data(), 2, 2, 2, palette.data(),
                                    VOODKA_SPRITE_ALPHA_OPAQUE, 0);
    auto draw = command(2, 2);
    draw.transform[0] = 0.0;
    draw.transform[1] = -1.0;
    draw.transform[2] = 2.0;
    draw.transform[3] = 1.0;
    draw.transform[4] = 0.0;
    draw.coverage_mode = VOODKA_SPRITE_COVERAGE_EDGE_2X2;
    TargetStorage target(2, 2, true);
    draw.depth_policy = VOODKA_SPRITE_DEPTH_TEST_WRITE;
    draw.depth_value = 2.0f;
    target.depth[0] = 1.0f;
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &target.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(target.at(0, 0).a == 0); // farther sprite fails depth test.
    draw.depth_value = 0.5f;
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &target.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(target.depth[0] == 0.5f);
    CHECK(target.at(0, 0).a != 0);

    draw.transform[0] = 1.0;
    draw.transform[1] = 2.0;
    draw.transform[3] = 2.0;
    draw.transform[4] = 4.0; // singular transform
    const auto before = target.color;
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &target.view) ==
          VOODKA_SPRITE_STATUS_INVALID);
    CHECK(std::memcmp(target.color.data(), before.data(),
                      target.color.size() * sizeof(target.color[0])) == 0);

    const auto fractionalAsset = indexedAsset(
        pixels.data(), 1, 1, 2, palette.data(), VOODKA_SPRITE_ALPHA_OPAQUE, 0);
    auto fractionalDraw = command(1, 1);
    fractionalDraw.transform[2] = 0.75;
    fractionalDraw.transform[5] = 0.75;
    fractionalDraw.coverage_mode = VOODKA_SPRITE_COVERAGE_EDGE_2X2;
    TargetStorage fractionalTarget(2, 2);
    CHECK(voodka_sprite_composite_scalar_v1(
              &fractionalAsset, &fractionalDraw, &fractionalTarget.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    for (const auto& pixel : fractionalTarget.color)
        CHECK(pixel.a == 16384);

    fractionalDraw.coverage_mode =
        VOODKA_SPRITE_COVERAGE_GEOMETRY_2X2;
    TargetStorage singleShadeTarget(2, 2);
    CHECK(voodka_sprite_composite_scalar_v1(
              &fractionalAsset, &fractionalDraw, &singleShadeTarget.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    for (const auto& pixel : singleShadeTarget.color)
        CHECK(pixel.a == 16384);
}

void testProjectiveSpritePolygon() {
    const auto makeRgbaAsset = [](const uint8_t* pixels, uint32_t width,
                                  uint32_t height, uint32_t stride,
                                  uint64_t identity) {
        VoodkaSpriteAssetViewV1 asset{};
        asset.struct_size = sizeof(asset);
        asset.version = VOODKA_SPRITE_ASSET_VIEW_VERSION_1;
        asset.pixels = pixels;
        asset.byte_length = static_cast<uint64_t>(stride) * height;
        asset.content_identity = identity;
        asset.width = width;
        asset.height = height;
        asset.row_stride_bytes = stride;
        asset.pixel_format = VOODKA_SPRITE_PIXEL_RGBA8;
        asset.alpha_mode = VOODKA_SPRITE_ALPHA_STRAIGHT;
        asset.color_encoding = VOODKA_SPRITE_ENCODING_SRGB;
        return asset;
    };
    const auto makeQuad = [](int32_t left24_8, int32_t top24_8,
                             int32_t right24_8, int32_t bottom24_8,
                             const double q[4], const double u[4],
                             const double v[4]) {
        VoodkaSpriteProjectedPolygonV1 polygon{};
        polygon.struct_size = sizeof(polygon);
        polygon.version = VOODKA_SPRITE_PROJECTED_POLYGON_VERSION_1;
        polygon.vertex_count = 4;
        const int32_t x[4] = {left24_8, right24_8, right24_8, left24_8};
        const int32_t y[4] = {top24_8, top24_8, bottom24_8, bottom24_8};
        for (size_t i = 0; i < 4; ++i) {
            polygon.vertex[i].x_24_8 = x[i];
            polygon.vertex[i].y_24_8 = y[i];
            polygon.vertex[i].inverse_depth = q[i];
            polygon.vertex[i].u_over_depth = u[i] * q[i];
            polygon.vertex[i].v_over_depth = v[i] * q[i];
        }
        return polygon;
    };

    std::array<uint8_t, 4u * 4u * 4u> texels{};
    const uint8_t colors[4][3] = {
        {255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0}};
    for (uint32_t y = 0; y < 4; ++y) {
        for (uint32_t x = 0; x < 4; ++x) {
            const size_t offset = (static_cast<size_t>(y) * 4u + x) * 4u;
            texels[offset + 0] = colors[x][0];
            texels[offset + 1] = colors[x][1];
            texels[offset + 2] = colors[x][2];
            texels[offset + 3] = 255;
        }
    }
    const auto asset = makeRgbaAsset(texels.data(), 4, 4, 16,
                                     UINT64_C(0x50524f4a53505231));
    auto draw = command(4, 4);
    draw.clip_right = 8;
    draw.clip_bottom = 8;
    draw.transform[0] = 0.0; // Projected route must not use affine state.
    const double q[4] = {1.0, 0.5, 0.5, 1.0};
    const double u[4] = {0.0, 4.0, 4.0, 0.0};
    const double v[4] = {0.0, 0.0, 4.0, 4.0};
    const auto polygon = makeQuad(1 * 256, 1 * 256, 7 * 256, 7 * 256,
                                  q, u, v);
    TargetStorage target(8, 8);
    VoodkaSpriteProjectedBoundsV1 bounds{};
    CHECK(voodka::render::validateSpriteProjectedPolygonV1(
              asset, draw, polygon, 8, 8, VOODKA_SPRITE_TARGET_DEPTH_NONE,
              bounds) == VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(bounds.left == 1 && bounds.top == 1 &&
          bounds.right == 7 && bounds.bottom == 7);
    CHECK(voodka::render::compositeSpriteProjectedPolygonV1(
              asset, draw, polygon, target.view) == VOODKA_SPRITE_STATUS_DRAWN);
    size_t covered = 0;
    for (uint32_t y = 0; y < 8; ++y) {
        for (uint32_t x = 0; x < 8; ++x) {
            const bool inside = x >= 1 && x < 7 && y >= 1 && y < 7;
            covered += target.at(x, y).a != 0;
            CHECK((target.at(x, y).a != 0) == inside);
        }
    }
    CHECK(covered == 36);
    // At this pixel perspective-correct u is below 2 and selects green. An
    // affine screen-space interpolation would select blue instead.
    CHECK(target.at(4, 3).g == 65535 && target.at(4, 3).b == 0);
    CHECK(target.at(1, 1).r == 65535 && target.at(1, 1).g == 0);

    std::array<uint8_t, 4u * 4u * 4u> translucentTexels{};
    for (size_t pixel = 0; pixel < translucentTexels.size() / 4u; ++pixel) {
        translucentTexels[pixel * 4u + 0] = 255;
        translucentTexels[pixel * 4u + 3] = 128;
    }
    const auto translucentAsset = makeRgbaAsset(
        translucentTexels.data(), 4, 4, 16,
        UINT64_C(0x50524f4a53505232));
    auto coverageDraw = command(4, 4);
    coverageDraw.clip_right = 8;
    coverageDraw.clip_bottom = 8;
    coverageDraw.coverage_mode = VOODKA_SPRITE_COVERAGE_EDGE_2X2;
    const double uniformQ[4] = {1.0, 1.0, 1.0, 1.0};
    const auto coveragePolygon = makeQuad(
        1 * 256 + 128, 1 * 256 + 128,
        5 * 256 + 128, 5 * 256 + 128,
        uniformQ, u, v);
    TargetStorage coverageTarget(8, 8);
    CHECK(voodka::render::compositeSpriteProjectedPolygonV1(
              translucentAsset, coverageDraw, coveragePolygon,
              coverageTarget.view) == VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(coverageTarget.at(1, 1).a == 8224); // one of four sub-samples.
    CHECK(coverageTarget.at(3, 3).a == 32896); // fan diagonal blends once.

    auto singleShadeCoverageDraw = coverageDraw;
    singleShadeCoverageDraw.coverage_mode =
        VOODKA_SPRITE_COVERAGE_GEOMETRY_2X2;
    TargetStorage singleShadeCoverageTarget(8, 8);
    CHECK(voodka::render::compositeSpriteProjectedPolygonV1(
              translucentAsset, singleShadeCoverageDraw, coveragePolygon,
              singleShadeCoverageTarget.view) == VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(singleShadeCoverageTarget.at(1, 1).a == 8224);
    CHECK(singleShadeCoverageTarget.at(3, 3).a == 32896);

    const std::array<uint8_t, 4> opaqueRed{255, 0, 0, 255};
    const auto opaqueRedAsset = makeRgbaAsset(
        opaqueRed.data(), 1, 1, 4, UINT64_C(0x50524f4a4d554c54));
    auto multiplyCoverageDraw = command(1, 1);
    multiplyCoverageDraw.clip_right = 8;
    multiplyCoverageDraw.clip_bottom = 8;
    multiplyCoverageDraw.blend_mode = VOODKA_SPRITE_BLEND_MULTIPLY;
    multiplyCoverageDraw.coverage_mode =
        VOODKA_SPRITE_COVERAGE_GEOMETRY_2X2;
    const double oneByOneU[4] = {0.0, 1.0, 1.0, 0.0};
    const double oneByOneV[4] = {0.0, 0.0, 1.0, 1.0};
    const auto multiplyPolygon = makeQuad(
        1 * 256 + 128, 1 * 256 + 128,
        5 * 256 + 128, 5 * 256 + 128,
        uniformQ, oneByOneU, oneByOneV);
    TargetStorage multiplyCoverageTarget(8, 8);
    for (auto& pixel : multiplyCoverageTarget.color)
        pixel = {32768, 32768, 32768, 65535};
    CHECK(voodka::render::compositeSpriteProjectedPolygonV1(
              opaqueRedAsset, multiplyCoverageDraw, multiplyPolygon,
              multiplyCoverageTarget.view) == VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(multiplyCoverageTarget.at(1, 1).r == 32768 &&
          multiplyCoverageTarget.at(1, 1).g >= 24575 &&
          multiplyCoverageTarget.at(1, 1).g <= 24577 &&
          multiplyCoverageTarget.at(1, 1).b ==
              multiplyCoverageTarget.at(1, 1).g);

    TargetStorage depthTarget(8, 8, true);
    const double linearDepthQ[4] = {1.0, 0.5, 0.5, 1.0};
    const auto depthPolygon = makeQuad(1 * 256, 1 * 256, 7 * 256, 7 * 256,
                                       linearDepthQ, u, v);
    auto depthDraw = command(4, 4);
    depthDraw.clip_right = 8;
    depthDraw.clip_bottom = 8;
    depthDraw.depth_policy = VOODKA_SPRITE_DEPTH_TEST_WRITE;
    CHECK(voodka::render::compositeSpriteProjectedPolygonV1(
              asset, depthDraw, depthPolygon, depthTarget.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(depthTarget.depth[1u * 8u + 1u] > 1.0f &&
          depthTarget.depth[1u * 8u + 1u] < 1.1f);
    CHECK(depthTarget.depth[3u * 8u + 4u] > 1.3f &&
          depthTarget.depth[3u * 8u + 4u] < 1.6f);

    TargetStorage occludedTarget(8, 8, true);
    occludedTarget.depth[3u * 8u + 4u] = 1.2f;
    depthDraw.depth_policy = VOODKA_SPRITE_DEPTH_TEST_READ;
    CHECK(voodka::render::compositeSpriteProjectedPolygonV1(
              asset, depthDraw, depthPolygon, occludedTarget.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(occludedTarget.at(4, 3).a == 0);
    CHECK(occludedTarget.at(1, 1).a == 65535);

    auto clippedDraw = draw;
    clippedDraw.clip_left = 4;
    VoodkaSpriteProjectedBoundsV1 clippedBounds{};
    CHECK(voodka::render::validateSpriteProjectedPolygonV1(
              asset, clippedDraw, polygon, 8, 8,
              VOODKA_SPRITE_TARGET_DEPTH_NONE, clippedBounds) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(clippedBounds.left == 4 && clippedBounds.right == 7);
    TargetStorage clippedTarget(8, 8);
    CHECK(voodka::render::compositeSpriteProjectedPolygonV1(
              asset, clippedDraw, polygon, clippedTarget.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(clippedTarget.at(3, 3).a == 0 && clippedTarget.at(4, 3).a == 65535);

    auto invalidPolygon = polygon;
    invalidPolygon.vertex[2].inverse_depth = 0.0;
    TargetStorage invalidTarget(8, 8);
    const auto invalidBefore = invalidTarget.color;
    CHECK(voodka::render::compositeSpriteProjectedPolygonV1(
              asset, draw, invalidPolygon, invalidTarget.view) ==
          VOODKA_SPRITE_STATUS_INVALID);
    CHECK(std::memcmp(invalidTarget.color.data(), invalidBefore.data(),
                      invalidTarget.color.size() *
                          sizeof(invalidTarget.color[0])) == 0);

    invalidPolygon = polygon;
    for (uint32_t i = 0; i < invalidPolygon.vertex_count; ++i)
        invalidPolygon.vertex[i].inverse_depth =
            std::numeric_limits<double>::max();
    CHECK(voodka::render::compositeSpriteProjectedPolygonV1(
              asset, draw, invalidPolygon, invalidTarget.view) ==
          VOODKA_SPRITE_STATUS_INVALID);
    CHECK(std::memcmp(invalidTarget.color.data(), invalidBefore.data(),
                      invalidTarget.color.size() *
                          sizeof(invalidTarget.color[0])) == 0);
}

uint32_t nextCorpusValue(uint32_t& state) noexcept {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

void testAffineClipGuardCorpus() {
    std::array<uint8_t, 768> palette{};
    makePalette(palette);
    const std::array<uint8_t, 20> pixels{
        1, 0, 2, 3, 0,
        4, 2, 0, 1, 3,
        0, 1, 4, 2, 0,
        3, 0, 1, 4, 2,
    };
    const auto asset = indexedAsset(
        pixels.data(), 5, 4, 5, palette.data(),
        VOODKA_SPRITE_ALPHA_COLOR_KEY, 0);
    constexpr uint32_t targetWidth = 17;
    constexpr uint32_t targetHeight = 13;
    constexpr uint32_t guardBytes = 16;
    constexpr uint32_t rowBytes = targetWidth *
        sizeof(VoodkaRgba16LinearPremultiplied);
    constexpr uint32_t rowStride = rowBytes + 16;
    constexpr size_t targetBytes =
        static_cast<size_t>(rowStride) * targetHeight;
    std::vector<uint8_t> storage(guardBytes + targetBytes + guardBytes, 0xa5);
    uint32_t state = 0x51f15e5du;
    const auto unit = [&]() {
        return static_cast<double>(nextCorpusValue(state)) / 4294967295.0;
    };

    for (uint32_t sampleIndex = 0; sampleIndex < 512; ++sampleIndex) {
        std::fill(storage.begin(), storage.end(), 0xa5);
        uint8_t* targetPixels = storage.data() + guardBytes;
        for (uint32_t y = 0; y < targetHeight; ++y)
            std::fill(targetPixels + static_cast<size_t>(y) * rowStride,
                      targetPixels + static_cast<size_t>(y) * rowStride + rowBytes,
                      0);

        VoodkaSpriteTargetV1 target{};
        target.struct_size = sizeof(target);
        target.version = VOODKA_SPRITE_TARGET_VERSION_1;
        target.pixels = targetPixels;
        target.byte_length = targetBytes;
        target.width = targetWidth;
        target.height = targetHeight;
        target.row_stride_bytes = rowStride;
        target.pixel_format =
            VOODKA_SPRITE_TARGET_RGBA16_LINEAR_PREMULTIPLIED;

        const double angle = unit() * 6.2831853071795864769;
        double scaleX = 0.3 + unit() * 2.2;
        double scaleY = 0.3 + unit() * 2.2;
        if ((sampleIndex & 1u) != 0) scaleX = -scaleX;
        if ((sampleIndex & 2u) != 0) scaleY = -scaleY;
        const double cosine = std::cos(angle);
        const double sine = std::sin(angle);
        auto draw = command(5, 4);
        draw.transform[0] = cosine * scaleX;
        draw.transform[1] = -sine * scaleY;
        draw.transform[2] = -18.0 + unit() * 50.0;
        draw.transform[3] = sine * scaleX;
        draw.transform[4] = cosine * scaleY;
        draw.transform[5] = -16.0 + unit() * 40.0;
        draw.clip_left = static_cast<int32_t>(unit() * 24.0) - 4;
        draw.clip_top = static_cast<int32_t>(unit() * 20.0) - 4;
        draw.clip_right = draw.clip_left +
            static_cast<int32_t>(unit() * 27.0);
        draw.clip_bottom = draw.clip_top +
            static_cast<int32_t>(unit() * 23.0);
        draw.sampler = sampleIndex % 4;
        draw.coverage_mode = (sampleIndex % 3 == 0)
            ? VOODKA_SPRITE_COVERAGE_EDGE_2X2
            : VOODKA_SPRITE_COVERAGE_BINARY;

        const uint32_t status = voodka_sprite_composite_scalar_v1(
            &asset, &draw, &target);
        CHECK(status == VOODKA_SPRITE_STATUS_DRAWN ||
              status == VOODKA_SPRITE_STATUS_CLIPPED);
        for (uint32_t guard = 0; guard < guardBytes; ++guard) {
            CHECK(storage[guard] == 0xa5);
            CHECK(storage[guardBytes + targetBytes + guard] == 0xa5);
        }
        for (uint32_t y = 0; y < targetHeight; ++y) {
            const uint8_t* padding = targetPixels +
                static_cast<size_t>(y) * rowStride + rowBytes;
            for (uint32_t byte = 0; byte < rowStride - rowBytes; ++byte)
                CHECK(padding[byte] == 0xa5);
            const auto* row = reinterpret_cast<const
                VoodkaRgba16LinearPremultiplied*>(targetPixels +
                    static_cast<size_t>(y) * rowStride);
            for (uint32_t x = 0; x < targetWidth; ++x) {
                CHECK(row[x].r <= row[x].a);
                CHECK(row[x].g <= row[x].a);
                CHECK(row[x].b <= row[x].a);
            }
        }
    }
}

void testInvalidDescriptorsAndDeterminism() {
    std::array<uint8_t, 768> palette{};
    makePalette(palette);
    const std::array<uint8_t, 1> pixels{1};
    auto asset = indexedAsset(pixels.data(), 1, 1, 1, palette.data(),
                              VOODKA_SPRITE_ALPHA_OPAQUE, 0);
    auto draw = command(1, 1);
    TargetStorage target(1, 1);
    const auto before = target.color;
    asset.byte_length = 0;
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &target.view) ==
          VOODKA_SPRITE_STATUS_INVALID);
    CHECK(std::memcmp(target.color.data(), before.data(),
                      target.color.size() * sizeof(target.color[0])) == 0);

    asset = indexedAsset(pixels.data(), 1, 1, 1, palette.data(),
                         VOODKA_SPRITE_ALPHA_OPAQUE, 0);
    draw.transform[0] = 0.0;
    draw.transform[4] = 0.0;
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &target.view) ==
          VOODKA_SPRITE_STATUS_INVALID);

    draw = command(1, 1);
    TargetStorage a(1, 1), b(1, 1);
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &a.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &b.view) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(std::memcmp(a.color.data(), b.color.data(), sizeof(a.color[0])) == 0);

    draw.transform[2] = 10.0;
    CHECK(voodka_sprite_composite_scalar_v1(&asset, &draw, &a.view) ==
          VOODKA_SPRITE_STATUS_CLIPPED);
}

void testIndexedScalarAndAssemblyParity() {
    const std::array<uint8_t, 12> source{
        1, 0x60, 3, 0xee,
        4, 5, 0x60, 0xee,
        7, 8, 9, 0xee,
    };
    std::array<uint8_t, 24> scalarTarget{};
    scalarTarget.fill(0xa5);
    auto asmTarget = scalarTarget;
    VoodkaLegacyIndexedSpriteV1 op{};
    op.struct_size = sizeof(op);
    op.version = 1;
    op.source = source.data();
    op.source_byte_length = source.size();
    op.target = scalarTarget.data();
    op.target_byte_length = scalarTarget.size();
    op.source_width = 3;
    op.source_height = 3;
    op.source_row_stride_bytes = 4;
    op.target_width = 5;
    op.target_height = 4;
    op.target_row_stride_bytes = 6;
    op.destination_x = -1;
    op.destination_y = 1;
    op.key_mode = VOODKA_SPRITE_ALPHA_COLOR_KEY;
    op.key_index = 0x60;
    op.index_operation = VOODKA_SPRITE_INDEX_ADD_OFFSET;
    op.index_offset = 240;
    CHECK(voodka::render::indexedSpriteBlitScalarV1(op) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    op.target = asmTarget.data();
    CHECK(voodka_indexed_sprite_blit_v1(&op) == VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(scalarTarget == asmTarget);
    CHECK(asmTarget[6] == 0xa5); // color key preserves the destination.
    CHECK(asmTarget[7] == static_cast<uint8_t>(3 + 240));
    CHECK(asmTarget[23] == 0xa5); // row padding stays untouched.

    op.source_byte_length = 1;
    const auto before = asmTarget;
    CHECK(voodka_indexed_sprite_blit_v1(&op) == VOODKA_SPRITE_STATUS_INVALID);
    CHECK(asmTarget == before);

    op.source_byte_length = source.size();
    op.destination_x = 20;
    CHECK(voodka_indexed_sprite_blit_v1(&op) == VOODKA_SPRITE_STATUS_CLIPPED);
    CHECK(asmTarget == before);

    std::array<uint8_t, 64> overlapping{};
    op.source = overlapping.data();
    op.source_byte_length = 12;
    op.target = overlapping.data() + 1;
    op.target_byte_length = 24;
    op.destination_x = 0;
    op.destination_y = 0;
    CHECK(voodka::render::indexedSpriteBlitScalarV1(op) ==
          VOODKA_SPRITE_STATUS_INVALID);
    CHECK(voodka_indexed_sprite_blit_v1(&op) == VOODKA_SPRITE_STATUS_INVALID);

    op.source = source.data();
    op.source_byte_length = source.size();
    op.target = reinterpret_cast<uint8_t*>(
        std::numeric_limits<uintptr_t>::max() - 8u);
    op.target_byte_length = 24;
    CHECK(voodka::render::indexedSpriteBlitScalarV1(op) ==
          VOODKA_SPRITE_STATUS_INVALID);
    CHECK(voodka_indexed_sprite_blit_v1(&op) == VOODKA_SPRITE_STATUS_INVALID);

    op.target = asmTarget.data();
    op.target_byte_length = asmTarget.size();
    op.key_index = 256;
    CHECK(voodka::render::indexedSpriteBlitScalarV1(op) ==
          VOODKA_SPRITE_STATUS_INVALID);
    CHECK(voodka_indexed_sprite_blit_v1(&op) == VOODKA_SPRITE_STATUS_INVALID);
}

void testIndexedVectorWidthScalarAndAssemblyParity() {
    constexpr uint32_t sourceWidth = 84;
    constexpr uint32_t sourceHeight = 3;
    constexpr uint32_t sourceStride = 89;
    constexpr uint32_t targetWidth = 89;
    constexpr uint32_t targetHeight = 5;
    constexpr uint32_t targetStride = 97;
    const uint32_t backend = voodka_indexed_sprite_backend_v1();
    CHECK(backend == VOODKA_SPRITE_SIMD_BACKEND_SSE2 ||
          backend == VOODKA_SPRITE_SIMD_BACKEND_AVX2);
    std::array<uint8_t, sourceStride * sourceHeight> source{};
    for (size_t i = 0; i < source.size(); ++i)
        source[i] = static_cast<uint8_t>((i * 37u + 11u) & 0xffu);
    std::array<uint8_t, targetStride * targetHeight> scalarTarget{};
    for (size_t i = 0; i < scalarTarget.size(); ++i)
        scalarTarget[i] = static_cast<uint8_t>((i * 13u + 0xa5u) & 0xffu);

    for (uint32_t keyMode : {VOODKA_SPRITE_ALPHA_OPAQUE,
                             VOODKA_SPRITE_ALPHA_COLOR_KEY}) {
        for (uint32_t indexOperation : {VOODKA_SPRITE_INDEX_COPY,
                                        VOODKA_SPRITE_INDEX_ADD_OFFSET}) {
            auto scalar = scalarTarget;
            auto simd = scalarTarget;
            VoodkaLegacyIndexedSpriteV1 op{};
            op.struct_size = sizeof(op);
            op.version = 1;
            op.source = source.data();
            op.source_byte_length = source.size();
            op.target = scalar.data();
            op.target_byte_length = scalar.size();
            op.source_width = sourceWidth;
            op.source_height = sourceHeight;
            op.source_row_stride_bytes = sourceStride;
            op.target_width = targetWidth;
            op.target_height = targetHeight;
            op.target_row_stride_bytes = targetStride;
            op.destination_x = -3;
            op.destination_y = 1;
            op.key_mode = keyMode;
            op.key_index = 0x60;
            op.index_operation = indexOperation;
            op.index_offset = 240;
            CHECK(voodka::render::indexedSpriteBlitScalarV1(op) ==
                  VOODKA_SPRITE_STATUS_DRAWN);
            op.target = simd.data();
            CHECK(voodka_indexed_sprite_blit_v1(&op) ==
                  VOODKA_SPRITE_STATUS_DRAWN);
            if (scalar != simd) {
                size_t mismatch = 0;
                while (mismatch < scalar.size() &&
                       scalar[mismatch] == simd[mismatch])
                    ++mismatch;
                std::fprintf(stderr,
                    "indexed SIMD mismatch backend=%u key=%u op=%u at=%zu scalar=%u simd=%u initial=%u src108=%u\n",
                    backend, keyMode, indexOperation, mismatch,
                    mismatch < scalar.size() ? scalar[mismatch] : 0u,
                    mismatch < simd.size() ? simd[mismatch] : 0u,
                    mismatch < scalarTarget.size() ? scalarTarget[mismatch] : 0u,
                    source[108]);
            }
            CHECK(scalar == simd);
            for (uint32_t y = 0; y < targetHeight; ++y) {
                for (uint32_t x = targetWidth; x < targetStride; ++x) {
                    const size_t index = static_cast<size_t>(y) * targetStride + x;
                    CHECK(simd[index] == scalarTarget[index]);
                }
            }
        }
    }
}

void testIndexedSpanBatchValidationAndOrder() {
    std::array<uint8_t, 16> target{};
    for (uint32_t index = 0; index < target.size(); ++index)
        target[index] = static_cast<uint8_t>(index);
    const std::array<VoodkaLegacyIndexedSpanV1, 5> spans{{
        {0, 3, VOODKA_INDEXED_SPAN_ADD_OFFSET, 80},
        {2, 2, VOODKA_INDEXED_SPAN_SET, 132},
        {5, 3, VOODKA_INDEXED_SPAN_ADD_OFFSET, 160},
        {5, 2, VOODKA_INDEXED_SPAN_SET, 212},
        {15, 1, VOODKA_INDEXED_SPAN_ADD_OFFSET, 2},
    }};
    VoodkaLegacyIndexedSpanBatchV1 batch{
        sizeof(VoodkaLegacyIndexedSpanBatchV1),
        VOODKA_INDEXED_SPAN_BATCH_VERSION_1,
        spans.data(), static_cast<uint32_t>(spans.size()), 0};
    CHECK(voodka::render::validateIndexedSpanBatchV1(target.size(), batch) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(voodka::render::indexedSpanBatchScalarV1(
              target.data(), target.size(), batch) ==
          VOODKA_SPRITE_STATUS_DRAWN);
    CHECK(target[0] == 80 && target[1] == 81 && target[2] == 132 &&
          target[3] == 132 && target[4] == 4);
    CHECK(target[5] == 212 && target[6] == 212 && target[7] == 167);
    CHECK(target[15] == 17);

    const auto before = target;
    auto invalidSpans = spans;
    invalidSpans.back().pixel_offset = 16;
    batch.spans = invalidSpans.data();
    CHECK(voodka::render::indexedSpanBatchScalarV1(
              target.data(), target.size(), batch) ==
          VOODKA_SPRITE_STATUS_INVALID);
    CHECK(target == before);
    invalidSpans = spans;
    invalidSpans[0].operation = VOODKA_INDEXED_SPAN_ADD_OFFSET + 1;
    batch.spans = invalidSpans.data();
    CHECK(voodka::render::validateIndexedSpanBatchV1(target.size(), batch) ==
          VOODKA_SPRITE_STATUS_INVALID);
    batch.spans = spans.data();
    batch.reserved = 1;
    CHECK(voodka::render::validateIndexedSpanBatchV1(target.size(), batch) ==
          VOODKA_SPRITE_STATUS_INVALID);
}

}  // namespace

int main() {
    testTransferTables();
    testSourceOverAndBlendModes();
    testSourceOverSpanSimdParity();
    testNamedBlendModeReferenceValues();
    testKeyModesAndClipping();
    testOpaqueIndexedSrgbSpecialization();
    testFilteredTransparentEdges();
    testTrilinearMipFilteringAndPaletteEpoch();
    testCoverageMaskTint();
    testAffineCoverageAndDepth();
    testProjectiveSpritePolygon();
    testAffineClipGuardCorpus();
    testInvalidDescriptorsAndDeterminism();
    testIndexedScalarAndAssemblyParity();
    testIndexedVectorWidthScalarAndAssemblyParity();
    testIndexedSpanBatchValidationAndOrder();
    if (g_failures != 0) {
        std::fprintf(stderr, "software sprite compositor: %d failure(s)\n",
                     g_failures);
        return 1;
    }
    std::puts("software sprite compositor scalar fixtures passed");
    return 0;
}
