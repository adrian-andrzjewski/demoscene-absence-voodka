#ifndef VOODKA_SCREEN_ROLL_LIGHTING_HISTORY_H
#define VOODKA_SCREEN_ROLL_LIGHTING_HISTORY_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace voodka::render::lighting {

struct PaletteLightingResponse {
    float base_independent[3]{};
    float diffuse_per_palette_albedo[3]{};
    uint32_t generation = 0;
};

struct ScreenRollLightingRow {
    const uint8_t* source = nullptr;
    uint32_t source_pixel = 0;
    uint16_t destination_x = 0;
    uint16_t length = 0;
    uint8_t logical_slot = 0;
    bool active = false;
};

/* Bounded response history for an indexed screen ring. Rows retain the source
 * INDEX8 segment only until the matching presentation call returns. */
class ScreenRollLightingHistory {
public:
    static bool requiredStorageBytes(uint32_t width, uint32_t height,
                                     uint32_t slot_count,
                                     size_t& output) noexcept;

    bool configure(uint32_t width, uint32_t height, uint32_t slot_count,
                   size_t byte_budget) noexcept;
    void release() noexcept;
    void reset() noexcept;
    void beginCopy() noexcept;
    bool recordRow(uint32_t y, uint32_t logical_slot,
                   const uint8_t* source_segment,
                   uint32_t source_pixel, uint32_t destination_x,
                   uint32_t length) noexcept;
    void rotate() noexcept;

    PaletteLightingResponse* current(size_t pixel) noexcept;
    void commitCurrent(uint32_t generation) noexcept;
    bool response(uint32_t logical_slot, size_t pixel,
                  uint32_t generation,
                  PaletteLightingResponse& output) const noexcept;
    bool response(uint32_t logical_slot, size_t pixel,
                  PaletteLightingResponse& output) const noexcept;
    bool copiedPixel(uint32_t y, uint32_t x, uint32_t& logical_slot,
                     uint8_t& palette_index,
                     size_t& source_pixel) const noexcept;

    size_t storageBytes() const noexcept;
    size_t pixelCount() const noexcept { return pixel_count_; }
    uint32_t width() const noexcept { return width_; }
    uint32_t height() const noexcept { return height_; }
    uint32_t slotCount() const noexcept { return slot_count_; }
    bool configured() const noexcept { return !current_.empty(); }

private:
    uint32_t width_ = 0;
    uint32_t height_ = 0;
    uint32_t slot_count_ = 0;
    size_t pixel_count_ = 0;
    std::vector<PaletteLightingResponse> current_;
    /* P3 stores only the base-independent camera-light response. The diffuse
     * palette-albedo term is zero for this profile; a per-pixel validity bit
     * and three float channels avoid storing redundant generation and diffuse
     * fields for every historical sample while preserving HDR values. */
    std::vector<float> history_base_independent_;
    std::vector<uint64_t> history_valid_;
    std::vector<uint32_t> logical_to_physical_;
    std::vector<uint32_t> slot_generation_;
    std::vector<ScreenRollLightingRow> rows_;
};

bool recomposePaletteLighting(const PaletteLightingResponse& response,
                              const uint16_t palette_linear_q16[3],
                              float output[3]) noexcept;

}  // namespace voodka::render::lighting

#endif
