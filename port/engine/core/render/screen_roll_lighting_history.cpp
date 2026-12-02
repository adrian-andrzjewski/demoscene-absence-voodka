#include "screen_roll_lighting_history.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace voodka::render::lighting {
namespace {

constexpr size_t kRgbChannelCount = 3;
constexpr float kMaximumFiniteBinary16 = 65504.0f;

uint16_t positiveFloatToBinary16(float value) noexcept {
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    const uint32_t exponent = (bits >> 23u) & 0xffu;
    uint32_t mantissa = bits & 0x7fffffu;
    int32_t halfExponent = static_cast<int32_t>(exponent) - 127 + 15;
    if (halfExponent <= 0) {
        if (halfExponent < -10) return 0;
        mantissa |= 0x800000u;
        const uint32_t shift = static_cast<uint32_t>(14 - halfExponent);
        const uint32_t rounded = mantissa >> shift;
        const uint32_t remainder = mantissa & ((uint32_t{1} << shift) - 1u);
        const uint32_t halfway = uint32_t{1} << (shift - 1u);
        return static_cast<uint16_t>(rounded +
            (remainder > halfway ||
             (remainder == halfway && (rounded & 1u) != 0u)));
    }
    if (halfExponent >= 31) return 0x7c00u;
    uint32_t roundedMantissa = mantissa >> 13u;
    const uint32_t remainder = mantissa & 0x1fffu;
    if (remainder > 0x1000u ||
        (remainder == 0x1000u && (roundedMantissa & 1u) != 0u)) {
        ++roundedMantissa;
        if (roundedMantissa == 0x400u) {
            roundedMantissa = 0;
            ++halfExponent;
            if (halfExponent >= 31) return 0x7c00u;
        }
    }
    return static_cast<uint16_t>(
        (static_cast<uint32_t>(halfExponent) << 10u) | roundedMantissa);
}

float binary16ToPositiveFloat(uint16_t value) noexcept {
    const uint32_t exponent = (value >> 10u) & 0x1fu;
    uint32_t mantissa = value & 0x3ffu;
    uint32_t floatBits = 0;
    if (exponent == 0) {
        if (mantissa == 0) return 0.0f;
        int32_t floatExponent = 113;
        while ((mantissa & 0x400u) == 0u) {
            mantissa <<= 1u;
            --floatExponent;
        }
        mantissa &= 0x3ffu;
        floatBits = (static_cast<uint32_t>(floatExponent) << 23u) |
                    (mantissa << 13u);
    } else if (exponent == 0x1fu) {
        floatBits = 0x7f800000u | (mantissa << 13u);
    } else {
        floatBits = ((exponent + 112u) << 23u) | (mantissa << 13u);
    }
    float output = 0.0f;
    std::memcpy(&output, &floatBits, sizeof(output));
    return output;
}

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
    size_t currentBytes = 0;
    size_t historyComponentCount = 0;
    size_t historyBytes = 0;
    size_t diffuseHistoryBytes = 0;
    size_t validityBytes = 0;
    size_t rowBytes = 0;
    size_t slotBytes = 0;
    if (!multiplySize(width, height, pixels) ||
        !multiplySize(pixels, slotCount, sampleCount) ||
        !multiplySize(pixels, sizeof(PaletteLightingResponse),
                      currentBytes) ||
        !multiplySize(sampleCount, kRgbChannelCount,
                      historyComponentCount) ||
        !multiplySize(historyComponentCount, sizeof(float),
                      historyBytes) ||
        !multiplySize(historyComponentCount, sizeof(uint16_t),
                      diffuseHistoryBytes) ||
        sampleCount > std::numeric_limits<size_t>::max() - 63u ||
        !multiplySize((sampleCount + 63u) / 64u, sizeof(uint64_t),
                      validityBytes) ||
        !multiplySize(height, sizeof(ScreenRollLightingRow), rowBytes) ||
        !multiplySize(static_cast<size_t>(slotCount) * 2u, sizeof(uint32_t),
                      slotBytes)) {
        output = 0;
        return false;
    }
    size_t total = 0;
    if (!addSize(currentBytes, historyBytes, total) ||
        !addSize(total, diffuseHistoryBytes, total) ||
        !addSize(total, validityBytes, total) ||
        !addSize(total, rowBytes, total) ||
        !addSize(total, slotBytes, output)) {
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
    size_t historyComponents = 0;
    size_t validityWords = 0;
    if (!multiplySize(width, height, pixels) ||
        !multiplySize(pixels, slotCount, historySamples) ||
        !multiplySize(historySamples, kRgbChannelCount,
                      historyComponents) ||
        historySamples > std::numeric_limits<size_t>::max() - 63u) {
        release();
        return false;
    }
    validityWords = (historySamples + 63u) / 64u;
    try {
        std::vector<PaletteLightingResponse> current(pixels);
        std::vector<float> history(historyComponents);
        std::vector<uint16_t> diffuseHistory(historyComponents);
        std::vector<uint64_t> historyValid(validityWords, 0);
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
        history_base_independent_.swap(history);
        history_diffuse_palette_albedo_.swap(diffuseHistory);
        history_valid_.swap(historyValid);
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
    std::vector<float>().swap(history_base_independent_);
    std::vector<uint16_t>().swap(history_diffuse_palette_albedo_);
    std::vector<uint64_t>().swap(history_valid_);
    std::vector<uint32_t>().swap(logical_to_physical_);
    std::vector<uint32_t>().swap(slot_generation_);
    std::vector<ScreenRollLightingRow>().swap(rows_);
}

void ScreenRollLightingHistory::reset() noexcept {
    std::fill(current_.begin(), current_.end(), PaletteLightingResponse{});
    std::fill(history_base_independent_.begin(),
              history_base_independent_.end(), 0.0f);
    std::fill(history_diffuse_palette_albedo_.begin(),
              history_diffuse_palette_albedo_.end(), uint16_t{0});
    std::fill(history_valid_.begin(), history_valid_.end(), uint64_t{0});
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
    const size_t slotStart = static_cast<size_t>(physical) * pixel_count_;
    const size_t historyComponentStart = slotStart * kRgbChannelCount;
    for (size_t pixel = 0; pixel < pixel_count_; ++pixel) {
        const size_t validityIndex = slotStart + pixel;
        const uint64_t validityMask =
            uint64_t{1} << (validityIndex % 64u);
        history_valid_[validityIndex / 64u] &= ~validityMask;
        const PaletteLightingResponse& response = current_[pixel];
        if (response.generation != generation) continue;
        bool valid = true;
        for (size_t channel = 0; channel < kRgbChannelCount; ++channel) {
            const float independent = response.base_independent[channel];
            const float diffuse =
                response.diffuse_per_palette_albedo[channel];
            if (!std::isfinite(independent) || independent < 0.0f ||
                !std::isfinite(diffuse) || diffuse < 0.0f ||
                diffuse > kMaximumFiniteBinary16) {
                valid = false;
                break;
            }
            const size_t component =
                historyComponentStart + pixel * kRgbChannelCount + channel;
            history_base_independent_[component] = independent;
            history_diffuse_palette_albedo_[component] =
                positiveFloatToBinary16(diffuse);
        }
        if (valid) {
            history_valid_[validityIndex / 64u] |= validityMask;
        }
    }
    slot_generation_[physical] = generation;
}

bool ScreenRollLightingHistory::response(
    uint32_t logicalSlot, size_t pixel, uint32_t generation,
    PaletteLightingResponse& output) const noexcept {
    output = {};
    if (!configured() || logicalSlot >= slot_count_ ||
        pixel >= pixel_count_ || generation == 0)
        return false;
    const uint32_t physical = logical_to_physical_[logicalSlot];
    if (slot_generation_[physical] != generation) return false;
    const size_t sample = static_cast<size_t>(physical) * pixel_count_ + pixel;
    if ((history_valid_[sample / 64u] &
         (uint64_t{1} << (sample % 64u))) == 0)
        return false;
    const size_t component = sample * kRgbChannelCount;
    for (size_t channel = 0; channel < kRgbChannelCount; ++channel) {
        output.base_independent[channel] =
            history_base_independent_[component + channel];
        output.diffuse_per_palette_albedo[channel] =
            binary16ToPositiveFloat(
                history_diffuse_palette_albedo_[component + channel]);
    }
    output.generation = generation;
    return true;
}

bool ScreenRollLightingHistory::response(
    uint32_t logicalSlot, size_t pixel,
    PaletteLightingResponse& output) const noexcept {
    output = {};
    if (!configured() || logicalSlot >= slot_count_ || pixel >= pixel_count_)
        return false;
    const uint32_t physical = logical_to_physical_[logicalSlot];
    const uint32_t generation = slot_generation_[physical];
    return response(logicalSlot, pixel, generation, output);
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
           history_base_independent_.capacity() * sizeof(float) +
           history_diffuse_palette_albedo_.capacity() * sizeof(uint16_t) +
           history_valid_.capacity() * sizeof(uint64_t) +
           logical_to_physical_.capacity() * sizeof(uint32_t) +
           slot_generation_.capacity() * sizeof(uint32_t) +
           rows_.capacity() * sizeof(ScreenRollLightingRow);
}

bool recomposePaletteLighting(
    const PaletteLightingResponse& response,
    const uint16_t paletteLinearQ16[3], float output[3]) noexcept {
    if (!paletteLinearQ16 || !output || response.generation == 0) return false;
    for (size_t channel = 0; channel < kRgbChannelCount; ++channel) {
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
