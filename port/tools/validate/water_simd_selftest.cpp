#include "water_simd.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.simd: %s\n", message);
    return condition;
}

uint16_t randomBits(uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return static_cast<uint16_t>(state >> 11);
}

bool compareRipple(uint32_t backend) {
    constexpr uint32_t stride = 128;
    constexpr uint32_t count = 256;
    std::vector<int16_t> source(stride * 2 + count);
    std::vector<int16_t> baseline(source.size());
    std::vector<int16_t> candidate(source.size());
    uint32_t seed = 0x51ce1234u;
    for (auto& value : source) value = static_cast<int16_t>(randomBits(seed));
    baseline = source;
    candidate = source;
    vk_water_ripple_i16_row(VK_WATER_SIMD_SCALAR, source.data() + stride,
                            baseline.data() + stride, count, stride, 6);
    vk_water_ripple_i16_row(backend, source.data() + stride,
                            candidate.data() + stride, count, stride, 6);
    return std::memcmp(baseline.data(), candidate.data(), baseline.size() * sizeof(int16_t)) == 0;
}

bool compareShade(uint32_t backend) {
    constexpr uint32_t count = 1001;
    std::vector<float> left(count);
    std::vector<float> right(count);
    std::vector<float> baseline(count);
    std::vector<float> candidate(count);
    uint32_t seed = 0x9f0a1234u;
    for (uint32_t i = 0; i < count; ++i) {
        left[i] = static_cast<float>(randomBits(seed)) / 4096.0f;
        right[i] = static_cast<float>(randomBits(seed)) / 8192.0f;
    }
    vk_water_shade_float_row(VK_WATER_SIMD_SCALAR, left.data(), right.data(),
                             baseline.data(), count);
    vk_water_shade_float_row(backend, left.data(), right.data(),
                             candidate.data(), count);
    return std::memcmp(baseline.data(), candidate.data(), count * sizeof(float)) == 0;
}

}  // namespace

int main() {
    const uint32_t backends[] = {VK_WATER_SIMD_SCALAR, VK_WATER_SIMD_SSE2,
                                 VK_WATER_SIMD_AVX2};
    for (uint32_t backend : backends) {
        if (!expect(vk_water_simd_available(backend) == 1,
                    "declared backend unavailable"))
            return 1;
        if (!expect(compareRipple(backend), "ripple row bit parity failed"))
            return 1;
        if (!expect(compareShade(backend), "shade row bit parity failed"))
            return 1;
        std::printf("water.simd: backend=%u ripple/shade bit-identical\n", backend);
    }
    return 0;
}
