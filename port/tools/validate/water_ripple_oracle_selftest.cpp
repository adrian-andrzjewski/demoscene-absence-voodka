#include "water_scene_profiles.h"
#include "water_types.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <vector>

extern "C" uint32_t vk_water_ripple_step_oracle_v1(const void* args);

namespace {

using StepFunction = uint32_t (*)(const void*);

int32_t signed16(uint16_t bits) {
    return bits <= 0x7fffu ? static_cast<int32_t>(bits)
                           : static_cast<int32_t>(bits) - 0x10000;
}

int32_t arithmeticShiftRight(int32_t value, unsigned shift) {
    if (value >= 0) return value >> shift;
    const int32_t divisor = 1 << shift;
    return -(((-value) + divisor - 1) / divisor);
}

int16_t rippleStep(int16_t north, int16_t south, int16_t east,
                   int16_t west, int16_t previous, unsigned damping) {
    uint16_t sum = 0;
    sum = static_cast<uint16_t>(sum + static_cast<uint16_t>(north));
    sum = static_cast<uint16_t>(sum + static_cast<uint16_t>(south));
    sum = static_cast<uint16_t>(sum + static_cast<uint16_t>(east));
    sum = static_cast<uint16_t>(sum + static_cast<uint16_t>(west));
    const int32_t average = arithmeticShiftRight(signed16(sum), 1);
    const auto difference = static_cast<uint16_t>(
        static_cast<uint16_t>(average) - static_cast<uint16_t>(previous));
    const int32_t delta = signed16(difference);
    const int32_t damped = arithmeticShiftRight(delta, damping);
    return static_cast<int16_t>(signed16(static_cast<uint16_t>(
        static_cast<uint16_t>(delta) - static_cast<uint16_t>(damped))));
}

uint32_t nextRandom(uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

int16_t randomI16(uint32_t& state) {
    return static_cast<int16_t>(signed16(static_cast<uint16_t>(nextRandom(state) >> 8)));
}

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "water.ripple_oracle: %s\n", message);
    return condition;
}

bool checkProfile(const VoodkaWaterEffectProfileV1* profile, StepFunction step) {
    const uint32_t width = profile->field_width;
    const uint32_t strideWords = profile->field_stride_bytes / 2;
    if (!expect(strideWords == width, "profile stride does not match field width"))
        return false;
    const uint32_t center = width + 1;
    std::vector<int16_t> source(width * 3);
    std::vector<int16_t> destination(width * 3);

    VoodkaWaterRippleOracleArgsV1 args{};
    args.version = VK_WATER_TYPES_VERSION_1;
    args.struct_size = VK_WATER_ORACLE_ARGS_V1_SIZE;
    args.profile_id = profile->scene_id;
    args.damping_shift = static_cast<uint16_t>(profile->damping_shift);
    args.source_stride_bytes = profile->field_stride_bytes;
    args.source_center = source.data() + center;
    args.destination = destination.data() + center;

    constexpr uint32_t kEdges = 8u * 8u * 8u * 8u * 8u;
    constexpr uint32_t kRandom = 16384u;
    constexpr std::array<uint16_t, 8> kEdgeValues = {
        0x0000, 0x0001, 0x0002, 0x7fff,
        0x8000, 0xfffe, 0xffff, 0x5555};
    uint32_t randomState = 0x51f0b7a9u ^ (static_cast<uint32_t>(width) << 8) ^
                           profile->damping_shift;

    for (uint32_t index = 0; index < kEdges + kRandom; ++index) {
        int16_t north = randomI16(randomState);
        int16_t south = randomI16(randomState);
        int16_t east = randomI16(randomState);
        int16_t west = randomI16(randomState);
        int16_t previous = randomI16(randomState);
        if (index < kEdges) {
            north = static_cast<int16_t>(signed16(kEdgeValues[(index >> 12) & 7u]));
            south = static_cast<int16_t>(signed16(kEdgeValues[(index >> 9) & 7u]));
            east = static_cast<int16_t>(signed16(kEdgeValues[(index >> 6) & 7u]));
            west = static_cast<int16_t>(signed16(kEdgeValues[(index >> 3) & 7u]));
            previous = static_cast<int16_t>(signed16(kEdgeValues[index & 7u]));
        }
        source[center - width] = north;
        source[center + width] = south;
        source[center + 1] = east;
        source[center - 1] = west;
        destination[center] = previous;

        const int16_t expected =
            rippleStep(north, south, east, west, previous, profile->damping_shift);
        const uint32_t status = step(&args);
        if (!expect(status == 1u, "oracle rejected a valid profile") ||
            !expect(destination[center] == expected,
                    "oracle result differs from the scalar reference"))
            return false;
    }

    const int16_t prior = destination[center];
    VoodkaWaterRippleOracleArgsV1 bad = args;
    bad.profile_id = 99;
    if (!expect(step(&bad) == 0u && destination[center] == prior,
                "unknown profile was accepted")) return false;
    bad = args;
    bad.source_stride_bytes += 2;
    if (!expect(step(&bad) == 0u && destination[center] == prior,
                "wrong stride was accepted")) return false;
    bad = args;
    bad.damping_shift = static_cast<uint16_t>(profile->damping_shift + 1u);
    if (!expect(step(&bad) == 0u && destination[center] == prior,
                "wrong damping was accepted")) return false;
    bad = args;
    bad.version = 0;
    if (!expect(step(&bad) == 0u && destination[center] == prior,
                "wrong version was accepted")) return false;
    bad = args;
    bad.source_center = nullptr;
    if (!expect(step(&bad) == 0u && destination[center] == prior,
                "null source was accepted")) return false;

    return true;
}

}  // namespace

int main() {
    constexpr std::array<uint16_t, 3> kScenes = {
        VK_WATER_SCENE_P2, VK_WATER_SCENE_P5, VK_WATER_SCENE_P7};
    for (uint16_t scene : kScenes) {
        const VoodkaWaterEffectProfileV1* profile = vk_water_scene_profile(scene);
        if (!expect(profile != nullptr, "missing profile") ||
            !expect(profile->field_stride_bytes % 2u == 0u,
                    "field stride is not word aligned"))
            return 1;
        if (!checkProfile(profile, vk_water_ripple_step_oracle_v1)) return 1;
        std::printf("water.ripple_oracle: scene=%u width=%u stride=%u damping=%u "
                    "32768 edge + 16384 random cases passed; invalid args rejected\n",
                    scene, profile->field_width, profile->field_stride_bytes,
                    profile->damping_shift);
    }
    return 0;
}
