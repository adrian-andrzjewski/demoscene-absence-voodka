#ifndef VOODKA_ENGINE_CORE_RENDER_TEMPORAL_LIGHTING_H
#define VOODKA_ENGINE_CORE_RENDER_TEMPORAL_LIGHTING_H

#include <cstddef>
#include <cstdint>

namespace voodka::engine::render::temporal_lighting {

enum class Result : uint32_t {
    Success = 0,
    InvalidArgument = 1,
};

struct FrameKey {
    uint32_t width = 0;
    uint32_t height = 0;
    uint64_t scene_revision = 0;
    uint64_t material_revision = 0;
    uint64_t lighting_revision = 0;
    uint64_t palette_revision = 0;
    uint64_t environment_revision = 0;
    uint64_t caller_epoch = 0;
};

struct Settings {
    uint32_t maximum_history_length = 8;
    float maximum_history_weight = 0.875f;
    float absolute_depth_tolerance_m = 0.01f;
    float relative_depth_tolerance = 0.01f;
    float minimum_normal_dot = 0.85f;
    float maximum_motion_pixels = 64.0f;
};

/* Motion is measured in output pixels and points from the current pixel
 * center to the previous frame's pixel center. Stable IDs are exact values,
 * not hashes, so a surface-key collision cannot admit stale history. */
struct CurrentPixel {
    float radiance_linear_rgb[3]{};
    float shadow_visibility = 1.0f;
    float view_depth_m = 0.0f;
    float normal_world[3]{};
    float motion_to_previous_pixels[2]{};
    uint64_t instance_id = 0;
    uint64_t primitive_id = 0;
    uint64_t geometry_revision = 0;
    uint8_t valid = 0;
    uint8_t reserved[7]{};
};

struct HistoryPixel {
    float radiance_linear_rgb[3]{};
    float shadow_visibility = 1.0f;
    float view_depth_m = 0.0f;
    float normal_world[3]{};
    uint64_t instance_id = 0;
    uint64_t primitive_id = 0;
    uint64_t geometry_revision = 0;
    uint16_t age = 0;
    uint8_t valid = 0;
    uint8_t reserved = 0;
};

struct ResolvedPixel {
    float radiance_linear_rgb[3]{};
    float shadow_visibility = 1.0f;
};

struct HistoryMetadata {
    FrameKey key{};
    uint8_t valid = 0;
    uint8_t reserved[7]{};
};

struct Stats {
    uint64_t samples = 0;
    uint64_t reused = 0;
    uint64_t invalid_current = 0;
    uint64_t frame_key_reset = 0;
    uint64_t motion_rejected = 0;
    uint64_t out_of_bounds = 0;
    uint64_t identity_rejected = 0;
    uint64_t depth_rejected = 0;
    uint64_t normal_rejected = 0;
};

/* Immutable, prevalidated frame inputs. Construct once before dispatch, then
 * share read-only across output-row workers. processPixelAccumulate appends
 * per-sample counters to caller-owned stats, so each worker can keep a private
 * accumulator without atomics. */
struct FrameContext {
    const HistoryPixel* previous = nullptr;
    size_t previous_count = 0;
    const HistoryMetadata* previous_metadata = nullptr;
    FrameKey key{};
    Settings settings{};
    uint8_t valid = 0;
    uint8_t history_valid = 0;
    uint8_t frame_key_changed = 0;
    uint8_t reserved = 0;
};

constexpr size_t kHistoryPixelBytes = sizeof(HistoryPixel);
static_assert(sizeof(HistoryPixel) == 64);

bool validateSettings(const Settings& settings) noexcept;
bool requiredHistoryBytes(uint32_t width, uint32_t height,
                          size_t& outputBytes) noexcept;

/* Processes a contiguous flattened range. previous is read-only and next is
 * written at matching output indices; disjoint calls may run concurrently.
 * Merge per-range Stats after workers join. current/resolved/next each have
 * at least sample_count elements. The frame key is global and must be set to
 * the exact scene/material/light/palette/environment revisions for the frame.
 */
Result processRange(const CurrentPixel* current, size_t currentCount,
                    const HistoryPixel* previous, size_t previousCount,
                    const HistoryMetadata* previousMetadata,
                    const FrameKey& currentKey, const Settings& settings,
                    size_t begin, size_t end, ResolvedPixel* resolved,
                    size_t resolvedCount, HistoryPixel* next,
                    size_t nextCount, Stats& outputStats) noexcept;

Result processPixel(const CurrentPixel& current,
                    const HistoryPixel* previous, size_t previousCount,
                    const HistoryMetadata* previousMetadata,
                    const FrameKey& currentKey, const Settings& settings,
                    uint32_t x, uint32_t y, ResolvedPixel& resolved,
                    HistoryPixel& next, Stats& outputStats) noexcept;

bool prepareFrame(const HistoryPixel* previous, size_t previousCount,
                  const HistoryMetadata* previousMetadata,
                  const FrameKey& currentKey, const Settings& settings,
                  FrameContext& outputContext) noexcept;

/* Returns the prior surface record only when it passes the same motion,
 * frame-key, identity, depth, and normal tests used by temporal accumulation.
 * The returned pointer is read-only and remains valid for the frame context's
 * lifetime. Callers may reuse individual history fields, such as visibility,
 * without duplicating reprojection or disocclusion rules. */
bool findReusableHistory(const FrameContext& context,
                         const CurrentPixel& current, uint32_t x, uint32_t y,
                         const HistoryPixel*& outputHistory) noexcept;

Result processPixelAccumulate(const FrameContext& context,
                              const CurrentPixel& current, uint32_t x,
                              uint32_t y, ResolvedPixel& resolved,
                              HistoryPixel& next,
                              Stats& accumulatedStats) noexcept;

bool sameFrameKey(const FrameKey& first, const FrameKey& second) noexcept;

} // namespace voodka::engine::render::temporal_lighting

#endif
