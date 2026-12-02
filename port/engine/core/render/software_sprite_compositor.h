#ifndef VOODKA_SOFTWARE_SPRITE_COMPOSITOR_H
#define VOODKA_SOFTWARE_SPRITE_COMPOSITOR_H

#include <array>
#include <cstddef>
#include <cstdint>

/* CPU sprite composition contracts. Source views are immutable for the
 * duration of a call; targets are caller-owned. All rectangles are half-open.
 * RGBA16 targets and RGBA16_LINEAR_PREMULTIPLIED sources use linear-light
 * channels in [0, 65535]. */
enum {
    VOODKA_SPRITE_ASSET_VIEW_VERSION_1 = 1,
    VOODKA_SPRITE_ASSET_VIEW_V1_SIZE = 112,
    VOODKA_SPRITE_COMMAND_VERSION_1 = 1,
    VOODKA_SPRITE_COMMAND_V1_SIZE = 152,
    VOODKA_SPRITE_TARGET_VERSION_1 = 1,
    VOODKA_SPRITE_TARGET_V1_SIZE = 88,
    VOODKA_SPRITE_PIXEL_INDEX8 = 1,
    VOODKA_SPRITE_PIXEL_RGBA8 = 2,
    VOODKA_SPRITE_PIXEL_RGBA16_LINEAR_PREMULTIPLIED = 3,
    /* Coverage-only byte; command tint supplies its straight linear color. */
    VOODKA_SPRITE_PIXEL_MASK8 = 4,
    VOODKA_SPRITE_ALPHA_OPAQUE = 0,
    VOODKA_SPRITE_ALPHA_COLOR_KEY = 1,
    VOODKA_SPRITE_ALPHA_STRAIGHT = 2,
    VOODKA_SPRITE_ALPHA_PREMULTIPLIED = 3,
    VOODKA_SPRITE_ENCODING_VGA_DAC6 = 1,
    VOODKA_SPRITE_ENCODING_SRGB = 2,
    VOODKA_SPRITE_ENCODING_LINEAR = 3,
    VOODKA_SPRITE_PALETTE_DAC6_RGB = 1,
    VOODKA_SPRITE_PALETTE_RGB8 = 2,
    VOODKA_SPRITE_FILTER_NEAREST = 0,
    VOODKA_SPRITE_FILTER_BILINEAR = 1,
    VOODKA_SPRITE_FILTER_BICUBIC_MITCHELL = 2,
    /* Linear-premultiplied mip chain with bilinear/trilinear minification. */
    VOODKA_SPRITE_FILTER_TRILINEAR = 3,
    VOODKA_SPRITE_BLEND_SOURCE_OVER = 0,
    VOODKA_SPRITE_BLEND_ADD = 1,
    VOODKA_SPRITE_BLEND_SUBTRACT = 2,
    VOODKA_SPRITE_BLEND_MULTIPLY = 3,
    VOODKA_SPRITE_BLEND_SCREEN = 4,
    VOODKA_SPRITE_BLEND_OVERLAY = 5,
    VOODKA_SPRITE_BLEND_SOFT_LIGHT = 6,
    VOODKA_SPRITE_BLEND_HARD_LIGHT = 7,
    VOODKA_SPRITE_BLEND_MINIMUM = 8,
    VOODKA_SPRITE_BLEND_MAXIMUM = 9,
    VOODKA_SPRITE_BLEND_DIFFERENCE = 10,
    VOODKA_SPRITE_BLEND_CUSTOM_FACTORS = 11,
    VOODKA_SPRITE_FACTOR_ZERO = 0,
    VOODKA_SPRITE_FACTOR_ONE = 1,
    VOODKA_SPRITE_FACTOR_SOURCE_ALPHA = 2,
    VOODKA_SPRITE_FACTOR_INV_SOURCE_ALPHA = 3,
    VOODKA_SPRITE_FACTOR_DEST_ALPHA = 4,
    VOODKA_SPRITE_FACTOR_INV_DEST_ALPHA = 5,
    VOODKA_SPRITE_FACTOR_SOURCE_COLOR = 6,
    VOODKA_SPRITE_FACTOR_INV_SOURCE_COLOR = 7,
    VOODKA_SPRITE_FACTOR_DEST_COLOR = 8,
    VOODKA_SPRITE_FACTOR_INV_DEST_COLOR = 9,
    VOODKA_SPRITE_COVERAGE_BINARY = 0,
    /* Shade each covered 2x2 subsample independently. */
    VOODKA_SPRITE_COVERAGE_EDGE_2X2 = 1,
    /* Shade once at the covered-sample centroid; blend by 2x2 coverage. */
    VOODKA_SPRITE_COVERAGE_GEOMETRY_2X2 = 2,
    VOODKA_SPRITE_DEPTH_DISABLED = 0,
    VOODKA_SPRITE_DEPTH_TEST_READ = 1,
    VOODKA_SPRITE_DEPTH_TEST_WRITE = 2,
    VOODKA_SPRITE_TARGET_RGBA16_LINEAR_PREMULTIPLIED = 1,
    VOODKA_SPRITE_TARGET_DEPTH_NONE = 0,
    VOODKA_SPRITE_TARGET_DEPTH_FLOAT32 = 1,
    VOODKA_SPRITE_RGBA8_SRGB_TARGET_VERSION_1 = 1,
    VOODKA_SPRITE_RGBA8_SRGB_TARGET_V1_SIZE = 48,
    VOODKA_SPRITE_PROJECTED_POLYGON_VERSION_1 = 1,
    VOODKA_SPRITE_PROJECTED_POLYGON_MAX_VERTICES = 11,
    VOODKA_SPRITE_PROJECTED_VERTEX_V1_SIZE = 32,
    VOODKA_SPRITE_PROJECTED_POLYGON_V1_SIZE = 368,
    VOODKA_SPRITE_INDEX_COPY = 0,
    VOODKA_SPRITE_INDEX_ADD_OFFSET = 1,
    VOODKA_INDEXED_SPAN_SET = 0,
    VOODKA_INDEXED_SPAN_ADD_OFFSET = 1,
    VOODKA_INDEXED_SPAN_BATCH_VERSION_1 = 1,
    VOODKA_INDEXED_SPAN_BATCH_V1_SIZE = 24,
    VOODKA_INDEXED_SPAN_BATCH_MAX_COUNT_V1 = 1024,
    VOODKA_SPRITE_STATUS_INVALID = 0,
    VOODKA_SPRITE_STATUS_DRAWN = 1,
    VOODKA_SPRITE_STATUS_CLIPPED = 2,
    VOODKA_SPRITE_SIMD_BACKEND_SSE2 = 1,
    VOODKA_SPRITE_SIMD_BACKEND_AVX2 = 2,
    VOODKA_SPRITE_COMMAND_FLAG_PIXEL_ART_SNAP = 1u << 0,
};

typedef struct VoodkaSpriteAssetViewV1 {
    uint32_t struct_size;
    uint32_t version;
    const uint8_t* pixels;
    uint64_t byte_length;
    uint64_t content_identity;
    uint32_t width;
    uint32_t height;
    uint32_t row_stride_bytes;
    uint32_t pixel_format;
    uint32_t alpha_mode;
    uint32_t color_encoding;
    uint32_t key_index;
    uint32_t reserved0;
    const uint8_t* palette;
    uint64_t palette_byte_length;
    uint64_t palette_identity;
    uint64_t palette_epoch;
    uint32_t palette_format;
    uint32_t reserved[3];
} VoodkaSpriteAssetViewV1;

typedef struct VoodkaSpriteCommandV1 {
    uint32_t struct_size;
    uint32_t version;
    /* source edge coordinates -> destination coordinates:
     * x'=m00*x + m01*y + tx; y'=m10*x + m11*y + ty. */
    double transform[6];
    int32_t clip_left;
    int32_t clip_top;
    int32_t clip_right;
    int32_t clip_bottom;
    uint32_t source_x;
    uint32_t source_y;
    uint32_t source_width;
    uint32_t source_height;
    uint32_t sampler;
    uint32_t blend_mode;
    uint32_t coverage_mode;
    uint32_t depth_policy;
    float depth_value;
    uint32_t flags;
    uint16_t tint_linear_rgba[4];
    uint32_t layer_id;
    uint32_t submission_ordinal;
    uint32_t source_factor;
    uint32_t destination_factor;
    uint32_t index_operation;
    int32_t index_offset;
    uint32_t reserved[2];
} VoodkaSpriteCommandV1;

typedef struct VoodkaSpriteTargetV1 {
    uint32_t struct_size;
    uint32_t version;
    uint8_t* pixels;
    uint64_t byte_length;
    uint32_t width;
    uint32_t height;
    uint32_t row_stride_bytes;
    uint32_t pixel_format;
    float* depth;
    uint64_t depth_byte_length;
    uint32_t depth_row_stride_bytes;
    uint32_t depth_format;
    uint32_t reserved[5];
} VoodkaSpriteTargetV1;

/* Straight-alpha sRGB output view used by the exact opaque/keyed palette
 * fast path. The destination is expected to contain an opaque scene image. */
typedef struct VoodkaSpriteRgba8SrgbTargetV1 {
    uint32_t struct_size;
    uint32_t version;
    uint8_t* pixels;
    uint64_t byte_length;
    uint32_t width;
    uint32_t height;
    uint32_t row_stride_bytes;
    uint32_t reserved[3];
} VoodkaSpriteRgba8SrgbTargetV1;

/* A camera-projected sprite vertex. x/y are signed 1/256 logical-pixel
 * coordinates; q is reciprocal positive view depth; u_over_q/v_over_q are
 * source-subrectangle texel coordinates multiplied by q. A convex polygon is
 * clipped before submission and carries 3..11 vertices. */
typedef struct VoodkaSpriteProjectedVertexV1 {
    int32_t x_24_8;
    int32_t y_24_8;
    double inverse_depth;
    double u_over_depth;
    double v_over_depth;
} VoodkaSpriteProjectedVertexV1;

typedef struct VoodkaSpriteProjectedPolygonV1 {
    uint32_t struct_size;
    uint32_t version;
    uint32_t vertex_count;
    uint32_t reserved;
    VoodkaSpriteProjectedVertexV1 vertex[
        VOODKA_SPRITE_PROJECTED_POLYGON_MAX_VERTICES];
} VoodkaSpriteProjectedPolygonV1;

typedef struct VoodkaSpriteProjectedBoundsV1 {
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
} VoodkaSpriteProjectedBoundsV1;

typedef struct VoodkaLegacyIndexedSpriteV1 {
    uint32_t struct_size;
    uint32_t version;
    const uint8_t* source;
    uint64_t source_byte_length;
    uint8_t* target;
    uint64_t target_byte_length;
    uint32_t source_width;
    uint32_t source_height;
    uint32_t source_row_stride_bytes;
    uint32_t target_width;
    uint32_t target_height;
    uint32_t target_row_stride_bytes;
    int32_t destination_x;
    int32_t destination_y;
    uint32_t key_mode;
    uint32_t key_index;
    uint32_t index_operation;
    int32_t index_offset;
    uint32_t reserved[2];
} VoodkaLegacyIndexedSpriteV1;

/* Ordered operations over a linear INDEX8 target. This carries exact legacy
 * framebuffer edits that are authored outside triangle/sprite submission, so
 * an enhanced frame can replay them after its exact geometry fallback. */
typedef struct VoodkaLegacyIndexedSpanV1 {
    uint32_t pixel_offset;
    uint32_t pixel_count;
    uint32_t operation;
    int32_t operand;
} VoodkaLegacyIndexedSpanV1;

typedef struct VoodkaLegacyIndexedSpanBatchV1 {
    uint32_t struct_size;
    uint32_t version;
    const VoodkaLegacyIndexedSpanV1* spans;
    uint32_t span_count;
    uint32_t reserved;
} VoodkaLegacyIndexedSpanBatchV1;

typedef struct VoodkaRgba16LinearPremultiplied {
    uint16_t r;
    uint16_t g;
    uint16_t b;
    uint16_t a;
} VoodkaRgba16LinearPremultiplied;

namespace voodka::render {

const std::array<uint16_t, 256>& srgbToLinearQ16V1() noexcept;
const std::array<uint8_t, 65536>& linearQ16ToSrgb8V1() noexcept;
uint16_t multiplyUnorm16(uint16_t a, uint16_t b) noexcept;
void sourceOverPremultiplied(const VoodkaRgba16LinearPremultiplied& source,
                             VoodkaRgba16LinearPremultiplied& destination) noexcept;
/* Exact source-over span kernels for contiguous linear-premultiplied pixels.
 * The dispatched form selects the existing SSE2/AVX2 capability result;
 * scalar remains the bit-exact reference and handles tails in both kernels. */
void sourceOverPremultipliedSpanScalarV1(
    const uint8_t* source,
    uint8_t* destination,
    uint32_t pixelCount) noexcept;
void sourceOverPremultipliedSpanSse2V1(
    const uint8_t* source,
    uint8_t* destination,
    uint32_t pixelCount) noexcept;
void sourceOverPremultipliedSpanAvx2V1(
    const uint8_t* source,
    uint8_t* destination,
    uint32_t pixelCount) noexcept;
void sourceOverPremultipliedSpanV1(
    const uint8_t* source,
    uint8_t* destination,
    uint32_t pixelCount) noexcept;
void blendPremultiplied(const VoodkaRgba16LinearPremultiplied& source,
                        VoodkaRgba16LinearPremultiplied& destination,
                        uint32_t mode, uint32_t sourceFactor,
                        uint32_t destinationFactor) noexcept;
uint32_t compositeSpriteScalarV1(const VoodkaSpriteAssetViewV1& asset,
                                 const VoodkaSpriteCommandV1& command,
                                 VoodkaSpriteTargetV1& target) noexcept;
/* Workload-dispatched enhanced compositor. The scalar entry point above
 * remains the mathematical oracle and fallback for unsupported combinations. */
uint32_t compositeSpriteV1(const VoodkaSpriteAssetViewV1& asset,
                           const VoodkaSpriteCommandV1& command,
                           VoodkaSpriteTargetV1& target) noexcept;
/* Projective polygon route for camera/world-space sprites. Rasterization uses
 * the same fixed-point edge convention as enhanced geometry and perspective-
 * correct q/uq/vq interpolation. The command supplies source rectangle,
 * sampler, tint, blend, coverage, and depth policy; transform and depth_value
 * are ignored because position and depth come from the polygon vertices. */
uint32_t validateSpriteProjectedPolygonV1(
    const VoodkaSpriteAssetViewV1& asset,
    const VoodkaSpriteCommandV1& command,
    const VoodkaSpriteProjectedPolygonV1& polygon,
    uint32_t targetWidth, uint32_t targetHeight,
    uint32_t targetDepthFormat,
    VoodkaSpriteProjectedBoundsV1& bounds) noexcept;
uint32_t compositeSpriteProjectedPolygonV1(
    const VoodkaSpriteAssetViewV1& asset,
    const VoodkaSpriteCommandV1& command,
    const VoodkaSpriteProjectedPolygonV1& polygon,
    VoodkaSpriteTargetV1& target) noexcept;
/* Validates immutable asset/command metadata and computes whether its affine
 * bounds intersect a target extent. CLIPPED is a valid command result. */
uint32_t validateSpriteCommandScalarV1(
    const VoodkaSpriteAssetViewV1& asset,
    const VoodkaSpriteCommandV1& command,
    uint32_t targetWidth, uint32_t targetHeight,
    uint32_t targetDepthFormat) noexcept;
/* Exact binary-alpha source-over for integer-positioned indexed sprites.
 * Opaque samples replace the sRGB destination with the resolved palette
 * color; keyed samples preserve it. Other transforms and blend modes must
 * use the linear RGBA16 compositor. */
uint32_t compositeIndexedSpriteSrgb8OpaqueV1(
    const VoodkaSpriteAssetViewV1& asset,
    const VoodkaSpriteCommandV1& command,
    VoodkaSpriteRgba8SrgbTargetV1& target) noexcept;
uint32_t indexedSpriteBlitScalarV1(
    const VoodkaLegacyIndexedSpriteV1& command) noexcept;
uint32_t validateIndexedSpanBatchV1(
    uint64_t targetByteLength,
    const VoodkaLegacyIndexedSpanBatchV1& batch) noexcept;
uint32_t indexedSpanBatchScalarV1(
    uint8_t* target, uint64_t targetByteLength,
    const VoodkaLegacyIndexedSpanBatchV1& batch) noexcept;

}  // namespace voodka::render

static_assert(sizeof(VoodkaSpriteAssetViewV1) ==
              VOODKA_SPRITE_ASSET_VIEW_V1_SIZE);
static_assert(sizeof(VoodkaSpriteCommandV1) ==
              VOODKA_SPRITE_COMMAND_V1_SIZE);
static_assert(sizeof(VoodkaSpriteTargetV1) == VOODKA_SPRITE_TARGET_V1_SIZE);
static_assert(sizeof(VoodkaSpriteRgba8SrgbTargetV1) ==
              VOODKA_SPRITE_RGBA8_SRGB_TARGET_V1_SIZE);
static_assert(sizeof(VoodkaLegacyIndexedSpriteV1) == 96);
static_assert(sizeof(VoodkaLegacyIndexedSpanV1) == 16);
static_assert(sizeof(VoodkaLegacyIndexedSpanBatchV1) ==
              VOODKA_INDEXED_SPAN_BATCH_V1_SIZE);
static_assert(offsetof(VoodkaLegacyIndexedSpanV1, pixel_offset) == 0);
static_assert(offsetof(VoodkaLegacyIndexedSpanV1, operation) == 8);
static_assert(offsetof(VoodkaLegacyIndexedSpanBatchV1, spans) == 8);
static_assert(offsetof(VoodkaLegacyIndexedSpanBatchV1, span_count) == 16);
static_assert(sizeof(VoodkaRgba16LinearPremultiplied) == 8);
static_assert(offsetof(VoodkaSpriteAssetViewV1, pixels) == 8);
static_assert(offsetof(VoodkaSpriteAssetViewV1, width) == 32);
static_assert(offsetof(VoodkaSpriteAssetViewV1, palette) == 64);
static_assert(offsetof(VoodkaSpriteAssetViewV1, palette_format) == 96);
static_assert(offsetof(VoodkaSpriteCommandV1, transform) == 8);
static_assert(offsetof(VoodkaSpriteCommandV1, clip_left) == 56);
static_assert(offsetof(VoodkaSpriteCommandV1, sampler) == 88);
static_assert(offsetof(VoodkaSpriteCommandV1, flags) == 108);
static_assert(offsetof(VoodkaSpriteCommandV1, tint_linear_rgba) == 112);
static_assert(offsetof(VoodkaSpriteCommandV1, source_factor) == 128);
static_assert(offsetof(VoodkaSpriteTargetV1, depth) == 40);
static_assert(offsetof(VoodkaSpriteTargetV1, depth_format) == 60);
static_assert(offsetof(VoodkaSpriteRgba8SrgbTargetV1, pixels) == 8);
static_assert(offsetof(VoodkaSpriteRgba8SrgbTargetV1, row_stride_bytes) == 32);
static_assert(sizeof(VoodkaSpriteProjectedVertexV1) ==
              VOODKA_SPRITE_PROJECTED_VERTEX_V1_SIZE);
static_assert(sizeof(VoodkaSpriteProjectedPolygonV1) ==
              VOODKA_SPRITE_PROJECTED_POLYGON_V1_SIZE);
static_assert(offsetof(VoodkaSpriteProjectedPolygonV1, vertex) == 16);
static_assert(sizeof(VoodkaSpriteProjectedBoundsV1) == 16);
static_assert(offsetof(VoodkaLegacyIndexedSpriteV1, source) == 8);
static_assert(offsetof(VoodkaLegacyIndexedSpriteV1, source_byte_length) == 16);
static_assert(offsetof(VoodkaLegacyIndexedSpriteV1, target) == 24);
static_assert(offsetof(VoodkaLegacyIndexedSpriteV1, target_byte_length) == 32);
static_assert(offsetof(VoodkaLegacyIndexedSpriteV1, source_width) == 40);
static_assert(offsetof(VoodkaLegacyIndexedSpriteV1, target_row_stride_bytes) == 60);
static_assert(offsetof(VoodkaLegacyIndexedSpriteV1, destination_x) == 64);
static_assert(offsetof(VoodkaLegacyIndexedSpriteV1, key_mode) == 72);
static_assert(offsetof(VoodkaLegacyIndexedSpriteV1, reserved) == 88);

#ifdef __cplusplus
extern "C" {
#endif

/* Reusable scalar reference entry point. Invalid metadata or an unsupported
 * format returns INVALID without modifying the target. */
uint32_t voodka_sprite_composite_scalar_v1(
    const VoodkaSpriteAssetViewV1* asset,
    const VoodkaSpriteCommandV1* command,
    VoodkaSpriteTargetV1* target);
uint32_t voodka_sprite_validate_v1(
    const VoodkaSpriteAssetViewV1* asset,
    const VoodkaSpriteCommandV1* command,
    uint32_t target_width, uint32_t target_height,
    uint32_t target_depth_format);

/* NASM implementation linked into both the exact product and the reference
 * executable; this operation writes INDEX8 targets only. */
uint32_t voodka_indexed_sprite_blit_v1(
    const VoodkaLegacyIndexedSpriteV1* command);
/* Runtime-selected byte kernel backend: SSE2 (1) or AVX2 (2). */
uint32_t voodka_indexed_sprite_backend_v1(void);

uint16_t voodka_srgb8_to_linear16_v1(uint8_t value);
uint8_t voodka_linear16_to_srgb8_v1(uint16_t value);

#ifdef __cplusplus
}
#endif

#endif
