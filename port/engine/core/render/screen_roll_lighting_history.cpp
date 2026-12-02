#include "screen_roll_lighting_history.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace voodka::render::lighting {
namespace {

bool multiplySize(size_t left, size_t right, size_t& output) noexcept {
    if (left != 0 && right > std::numeric_limits<size_t>::max() / left)
        return false;
    output = left * right;
    return true;
}

bool addSize(size_t left, size_t right, size_t& output) noexcept {
    if (right > std::numeric_limits<size_t>::max() - left) return false;
    output = left + right;
    return true;
}

}  // namespace

bool ScreenRollLightingHistory::requiredStorageBytes(
    uint32_t width, uint32_t height, uint32_t slotCount,
    size_t& output) noexcept {
    output = 0;
    if (width == 0 || height == 0 || width > UINT16_MAX ||
        slotCount < 2 || slotCount > UINT8_MAX + 1u)
        return false;
    size_t pixels = 0;
    size_t sampleCount = 0;
    size_t responseBytes = 0;
    size_t rowBytes = 0;
    size_t slotBytes = 0;
    if (!multiplySize(width, height, pixels) ||
        !multiplySize(pixels, static_cast<size_t>(slotCount) + 1u,
                     sampleCount) ||
        !multiplySize(sampleCount, sizeof(PaletteLightingResponse),
                      responseBytes) ||
        !multiplySize(height, sizeof(ScreenRollLightingRow), rowBytes) ||
        !multiplySize(static_cast<size_t>(slotCount) * 2u, sizeof(uint32_t),
                      slotBytes) ||
        !addSize(responseBytes, rowBytes, output) ||
        !addSize(output, slotBytes, output)) {
        output = 0;
        return false;
    }
    return true;
}

bool ScreenRollLightingHistory::configure(
    uint32_t width, uint32_t height, uint32_t slotCount,
    size_t byteBudget) noexcept {
    size_t requiredBytes = 0;
    if (!requiredStorageBytes(width, height, slotCount, requiredBytes) ||
        requiredBytes > byteBudget) {
        release();
        return false;
    }
    if (width_ == width && height_ == height && slot_count_ == slotCount &&
        configured()) {
        reset();
        return true;
    }

    size_t pixels = 0;
    size_t historySamples = 0;
    if (!multiplySize(width, height, pixels) ||
        !multiplySize(pixels, slotCount, historySamples)) {
        release();
        return false;
    }
    try {
        std::vector<PaletteLightingResponse> current(pixels);
        std::vector<PaletteLightingResponse> history(historySamples);
        std::vector<uint32_t> logicalToPhysical(slotCount);
        std::vector<uint32_t> slotGeneration(slotCount, 0);
        std::vector<ScreenRollLightingRow> rows(height);
        for (uint32_t slot = 0; slot < slotCount; ++slot)
            logicalToPhysical[slot] = slot;
        width_ = width;
        height_ = height;
        slot_count_ = slotCount;
        pixel_count_ = pixels;
        current_.swap(current);
        history_.swap(history);
        logical_to_physical_.swap(logicalToPhysical);
        slot_generation_.swap(slotGeneration);
        rows_.swap(rows);
        if (storageBytes() > byteBudget) {
            release();
            return false;
        }
        return true;
    } catch (...) {
        release();
        return false;
    }
}

void ScreenRollLightingHistory::release() noexcept {
    width_ = 0;
    height_ = 0;
    slot_count_ = 0;
    pixel_count_ = 0;
    std::vector<PaletteLightingResponse>().swap(current_);
    std::vector<PaletteLightingResponse>().swap(history_);
    std::vector<uint32_t>().swap(logical_to_physical_);
    std::vector<uint32_t>().swap(slot_generation_);
    std::vector<ScreenRollLightingRow>().swap(rows_);
}

void ScreenRollLightingHistory::reset() noexcept {
    std::fill(current_.begin(), current_.end(), PaletteLightingResponse{});
    std::fill(history_.begin(), history_.end(), PaletteLightingResponse{});
    std::fill(slot_generation_.begin(), slot_generation_.end(), 0u);
    for (uint32_t slot = 0; slot < logical_to_physical_.size(); ++slot)
        logical_to_physical_[slot] = slot;
    beginCopy();
}

void ScreenRollLightingHistory::beginCopy() noexcept {
    std::fill(rows_.begin(), rows_.end(), ScreenRollLightingRow{});
}

bool ScreenRollLightingHistory::recordRow(
    uint32_t y, uint32_t logicalSlot, const uint8_t* sourceSegment,
    uint32_t sourcePixel, uint32_t destinationX,
    uint32_t length) noexcept {
    if (!configured() || y >= height_ || logicalSlot >= slot_count_ ||
        !sourceSegment || sourcePixel >= pixel_count_ || length == 0 ||
        length > width_ - sourcePixel % width_ ||
        destinationX > width_ ||
        length > width_ - destinationX)
        return false;
    rows_[y] = {sourceSegment, sourcePixel,
                static_cast<uint16_t>(destinationX),
                static_cast<uint16_t>(length),
                static_cast<uint8_t>(logicalSlot), true};
    return true;
}

void ScreenRollLightingHistory::rotate() noexcept {
    if (!configured()) return;
    std::rotate(logical_to_physical_.begin(),
                logical_to_physical_.begin() + 1,
                logical_to_physical_.end());
    slot_generation_[logical_to_physical_.back()] = 0;
}

PaletteLightingResponse* ScreenRollLightingHistory::current(
    size_t pixel) noexcept {
    return pixel < current_.size() ? &current_[pixel] : nullptr;
}

void ScreenRollLightingHistory::commitCurrent(uint32_t generation) noexcept {
    if (!configured() || generation == 0) return;
    const uint32_t physical = logical_to_physical_.back();
    PaletteLightingResponse* destination =
        history_.data() + static_cast<size_t>(physical) * pixel_count_;
    for (size_t pixel = 0; pixel < pixel_count_; ++pixel) {
        destination[pixel] = current_[pixel].generation == generation
            ? current_[pixel] : PaletteLightingResponse{};
    }
    slot_generation_[physical] = generation;
}

const PaletteLightingResponse* ScreenRollLightingHistory::response(
    uint32_t logicalSlot, size_t pixel, uint32_t generation) const noexcept {
    if (!configured() || logicalSlot >= slot_count_ ||
        pixel >= pixel_count_ || generation == 0)
        return nullptr;
    const uint32_t physical = logical_to_physical_[logicalSlot];
    if (slot_generation_[physical] != generation) return nullptr;
    const PaletteLightingResponse& sample =
        history_[static_cast<size_t>(physical) * pixel_count_ + pixel];
    return sample.generation == generation ? &sample : nullptr;
}

const PaletteLightingResponse* ScreenRollLightingHistory::response(
    uint32_t logicalSlot, size_t pixel) const noexcept {
    if (!configured() || logicalSlot >= slot_count_ || pixel >= pixel_count_)
        return nullptr;
    const uint32_t physical = logical_to_physical_[logicalSlot];
    const uint32_t generation = slot_generation_[physical];
    if (generation == 0) return nullptr;
    const PaletteLightingResponse& sample =
        history_[static_cast<size_t>(physical) * pixel_count_ + pixel];
    return sample.generation == generation ? &sample : nullptr;
}

bool ScreenRollLightingHistory::copiedPixel(
    uint32_t y, uint32_t x, uint32_t& logicalSlot,
    uint8_t& paletteIndex, size_t& sourcePixel) const noexcept {
    if (!configured() || y >= rows_.size() || x >= width_) return false;
    const ScreenRollLightingRow& row = rows_[y];
    if (!row.active || x < row.destination_x ||
        x - row.destination_x >= row.length)
        return false;
    const uint8_t index = row.source[x - row.destination_x];
    if (index == 0) return false;
    logicalSlot = row.logical_slot;
    paletteIndex = index;
    sourcePixel = static_cast<size_t>(row.source_pixel) +
                  (x - row.destination_x);
    return true;
}

size_t ScreenRollLightingHistory::storageBytes() const noexcept {
    return current_.capacity() * sizeof(PaletteLightingResponse) +
           history_.capacity() * sizeof(PaletteLightingResponse) +
           logical_to_physical_.capacity() * sizeof(uint32_t) +
           slot_generation_.capacity() * sizeof(uint32_t) +
           rows_.capacity() * sizeof(ScreenRollLightingRow);
}

bool recomposePaletteLighting(
    const PaletteLightingResponse& response,
    const uint16_t paletteLinearQ16[3], float output[3]) noexcept {
    if (!paletteLinearQ16 || !output || response.generation == 0) return false;
    for (size_t channel = 0; channel < 3; ++channel) {
        const double value = response.base_independent[channel] +
            response.diffuse_per_palette_albedo[channel] *
                (paletteLinearQ16[channel] / 65535.0);
        if (!(value >= 0.0) ||
            value > std::numeric_limits<float>::max() ||
            !std::isfinite(value)) {
            output[0] = output[1] = output[2] = 0.0f;
            return false;
        }
        output[channel] = static_cast<float>(value);
    }
    return true;
}

}  // namespace voodka::render::lighting
