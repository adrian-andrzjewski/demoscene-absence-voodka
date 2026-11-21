#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

extern "C" void vk_water_ripple_step_p2(const std::int16_t*, std::int16_t*);
extern "C" void vk_water_ripple_step_p5(const std::int16_t*, std::int16_t*);
extern "C" void vk_water_ripple_step_p7(const std::int16_t*, std::int16_t*);

namespace {

using StepFunction = void (*)(const std::int16_t*, std::int16_t*);

struct Kernel {
    const char* name;
    std::size_t width;
    unsigned damping;
    StepFunction step;
};

std::int32_t signed16(std::uint16_t bits) {
    return bits <= 0x7fffu ? static_cast<std::int32_t>(bits)
                           : static_cast<std::int32_t>(bits) - 0x10000;
}

std::int16_t toI16(std::uint16_t bits) {
    return static_cast<std::int16_t>(signed16(bits));
}

std::int32_t arithmeticShiftRight(std::int32_t value, unsigned shift) {
    if (value >= 0) return value >> shift;
    const std::int32_t divisor = 1 << shift;
    return -(((-value) + divisor - 1) / divisor);
}

std::int16_t rippleStep(std::int16_t north, std::int16_t south,
                        std::int16_t east, std::int16_t west,
                        std::int16_t previous, unsigned damping) {
    std::uint16_t sumBits = 0;
    sumBits = static_cast<std::uint16_t>(sumBits +
                                        static_cast<std::uint16_t>(north));
    sumBits = static_cast<std::uint16_t>(sumBits +
                                        static_cast<std::uint16_t>(south));
    sumBits = static_cast<std::uint16_t>(sumBits +
                                        static_cast<std::uint16_t>(east));
    sumBits = static_cast<std::uint16_t>(sumBits +
                                        static_cast<std::uint16_t>(west));

    const std::int32_t average = arithmeticShiftRight(signed16(sumBits), 1);
    const auto deltaBits = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(average) -
        static_cast<std::uint16_t>(previous));
    const std::int32_t delta = signed16(deltaBits);
    const std::int32_t damped = arithmeticShiftRight(delta, damping);
    return static_cast<std::int16_t>(signed16(static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(delta) - static_cast<std::uint16_t>(damped))));
}

std::uint32_t nextRandom(std::uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

std::int16_t randomI16(std::uint32_t& state) {
    return toI16(static_cast<std::uint16_t>(nextRandom(state) >> 8));
}

bool checkKernel(const Kernel& kernel) {
    constexpr std::uint32_t kEdgeCases = 8 * 8 * 8 * 8 * 8;
    constexpr std::uint32_t kRandomCases = 16384;
    constexpr std::uint32_t kCases = kEdgeCases + kRandomCases;
    constexpr std::array<std::uint16_t, 8> kEdges = {
        0x0000, 0x0001, 0x0002, 0x7fff,
        0x8000, 0xfffe, 0xffff, 0x5555,
    };
    constexpr std::size_t kCenterRow = 1;
    constexpr std::size_t kCenterColumn = 1;
    const std::size_t centerIndex = kernel.width * kCenterRow + kCenterColumn;
    std::vector<std::int16_t> neighbors(kernel.width * 3);
    std::vector<std::int16_t> oldAndNext(kernel.width * 3);
    auto* sourceCenter = neighbors.data() + centerIndex;
    auto* destinationCenter = oldAndNext.data() + centerIndex;
    std::uint32_t randomState = 0x9e3779b9u ^
        static_cast<std::uint32_t>(kernel.width * 31 + kernel.damping);

    for (std::uint32_t index = 0; index < kCases; ++index) {
        std::int16_t north = randomI16(randomState);
        std::int16_t south = randomI16(randomState);
        std::int16_t east = randomI16(randomState);
        std::int16_t west = randomI16(randomState);
        std::int16_t previous = randomI16(randomState);
        if (index < kEdgeCases) {
            north = toI16(kEdges[(index >> 12) & 7]);
            south = toI16(kEdges[(index >> 9) & 7]);
            east = toI16(kEdges[(index >> 6) & 7]);
            west = toI16(kEdges[(index >> 3) & 7]);
            previous = toI16(kEdges[index & 7]);
        }

        sourceCenter[-static_cast<std::ptrdiff_t>(kernel.width)] = north;
        sourceCenter[static_cast<std::ptrdiff_t>(kernel.width)] = south;
        sourceCenter[1] = east;
        sourceCenter[-1] = west;
        *destinationCenter = previous;
        const std::int16_t expected = rippleStep(
            north, south, east, west, previous, kernel.damping);

        kernel.step(sourceCenter, destinationCenter);
        if (*destinationCenter != expected) {
            std::fprintf(stderr,
                         "%s case %u: expected %d, got %d\n",
                         kernel.name, index, static_cast<int>(expected),
                         static_cast<int>(*destinationCenter));
            return false;
        }
    }
    return true;
}

} // namespace

int main() {
    constexpr std::array<Kernel, 3> kKernels = {{
        {"P2 stride=320 damping=6", 320, 6, vk_water_ripple_step_p2},
        {"P5 stride=128 damping=6", 128, 6, vk_water_ripple_step_p5},
        {"P7 stride=160 damping=4", 160, 4, vk_water_ripple_step_p7},
    }};

    for (const Kernel& kernel : kKernels) {
        if (!checkKernel(kernel)) return 1;
    }
    std::printf("water_ripple_step_selftest: %u edge combinations and %u randomized cases per P2/P5/P7 specialization passed\n",
                8u * 8u * 8u * 8u * 8u, 16384u);
    return 0;
}
