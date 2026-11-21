// Direct parity test for the inline P3/P4/P8 scanline setup macros.
#include "scanline_setup_probe.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

static_assert(sizeof(VoodkaScanlineSetupProbeV1) == 100);
static_assert(offsetof(VoodkaScanlineSetupProbeV1, dy1) == 48);
static_assert(offsetof(VoodkaScanlineSetupProbeV1, uv0_du) == 68);
static_assert(offsetof(VoodkaScanlineSetupProbeV1, pom) == 84);
static_assert(offsetof(VoodkaScanlineSetupProbeV1, middle_uv1) == 96);
static_assert(sizeof(VoodkaPackedUvStepProbeV1) == 16);

namespace {

using Probe = VoodkaScanlineSetupProbeV1;

int32_t signed32(uint32_t bits) {
    if (bits <= 0x7fffffffu) return static_cast<int32_t>(bits);
    return -1 - static_cast<int32_t>(~bits);
}

int32_t sub32(int32_t lhs, int32_t rhs) {
    return signed32(static_cast<uint32_t>(lhs) - static_cast<uint32_t>(rhs));
}

int32_t shl32(int32_t value, unsigned count) {
    return signed32(static_cast<uint32_t>(value) << count);
}

int32_t divide32(int32_t numerator, int32_t denominator) {
    return static_cast<int32_t>(static_cast<int64_t>(numerator) / denominator);
}

int32_t signed16(uint16_t value) {
    return value <= 0x7fffu ? static_cast<int32_t>(value)
                            : static_cast<int32_t>(value) - 0x10000;
}

uint32_t multiply32(int32_t lhs, int32_t rhs) {
    return static_cast<uint32_t>(lhs) * static_cast<uint32_t>(rhs);
}

void storeLowWord(uint32_t& destination, uint16_t value) {
    destination = (destination & 0xffff0000u) | value;
}

int32_t nonzeroEdge(int32_t delta, bool* flatTop = nullptr) {
    if (delta != 0) return delta;
    if (flatTop != nullptr) *flatTop = true;
    return 1;
}

void referenceSetup(Probe& probe, bool dualUv) {
    auto& v = probe.vertices;
    const auto swapVertex = [&v, dualUv](size_t lhs, size_t rhs) {
        const int32_t x = v[lhs].x;
        const int32_t y = v[lhs].y;
        const uint32_t uv0 = v[lhs].uv0;
        const uint32_t uv1 = v[lhs].uv1;
        v[lhs].x = v[rhs].x;
        v[lhs].y = v[rhs].y;
        v[lhs].uv0 = v[rhs].uv0;
        v[rhs].x = x;
        v[rhs].y = y;
        v[rhs].uv0 = uv0;
        if (dualUv) {
            v[lhs].uv1 = v[rhs].uv1;
            v[rhs].uv1 = uv1;
        }
    };

    // The source uses strict comparisons, preserving the original order for
    // equal Y values.
    if (v[1].y < v[0].y) swapVertex(0, 1);
    if (v[2].y < v[0].y) swapVertex(0, 2);
    if (v[2].y < v[1].y) swapVertex(1, 2);

    bool flatTop = false;
    probe.pom = 0;
    probe.dy1 = nonzeroEdge(sub32(v[1].y, v[0].y), &flatTop);
    probe.dy2 = nonzeroEdge(sub32(v[2].y, v[1].y));
    probe.dy3 = nonzeroEdge(sub32(v[2].y, v[0].y));

    probe.dx2 = divide32(shl32(sub32(v[2].x, v[0].x), 16), probe.dy3);
    const auto componentStep = [](uint32_t start, uint32_t end, unsigned shift,
                                 int32_t divisor) {
        const uint16_t startComponent = static_cast<uint16_t>(start >> shift);
        const uint16_t endComponent = static_cast<uint16_t>(end >> shift);
        const int32_t delta = static_cast<int32_t>(endComponent) - startComponent;
        return static_cast<uint16_t>(divide32(delta, divisor));
    };

    storeLowWord(probe.uv0_du,
                 componentStep(v[0].uv0, v[2].uv0, 0, probe.dy3));
    storeLowWord(probe.uv0_dv,
                 componentStep(v[0].uv0, v[2].uv0, 16, probe.dy3));
    if (dualUv) {
        storeLowWord(probe.uv1_du,
                     componentStep(v[0].uv1, v[2].uv1, 0, probe.dy3));
        storeLowWord(probe.uv1_dv,
                     componentStep(v[0].uv1, v[2].uv1, 16, probe.dy3));
    }

    if (flatTop) {
        probe.pom = static_cast<uint16_t>(v[0].x);
        probe.long_edge_x = shl32(v[0].x, 16);
        v[0].x = shl32(v[1].x, 16);
        probe.middle_uv0 = v[0].uv0;
        if (dualUv) probe.middle_uv1 = v[0].uv1;
        return;
    }

    probe.dx1 = divide32(shl32(sub32(v[1].x, v[0].x), 16), probe.dy1);
    const uint32_t longOffset = multiply32(probe.dy1, probe.dx2) >> 16;
    probe.pom = static_cast<uint16_t>(static_cast<uint32_t>(v[0].x) + longOffset);

    const auto middleComponent = [dy = probe.dy1](uint32_t first, uint16_t step,
                                                   unsigned shift) {
        const uint16_t initial = static_cast<uint16_t>(first >> shift);
        const int32_t signedStep = signed16(step);
        const uint32_t product = multiply32(dy, signedStep);
        return static_cast<uint16_t>(static_cast<uint32_t>(initial) + product);
    };
    const uint16_t uv0U = middleComponent(v[0].uv0, probe.uv0_du, 0);
    const uint16_t uv0V = middleComponent(v[0].uv0, probe.uv0_dv, 16);
    probe.middle_uv0 = static_cast<uint32_t>(uv0U) |
                       (static_cast<uint32_t>(uv0V) << 16);
    if (dualUv) {
        const uint16_t uv1U = middleComponent(v[0].uv1, probe.uv1_du, 0);
        const uint16_t uv1V = middleComponent(v[0].uv1, probe.uv1_dv, 16);
        probe.middle_uv1 = static_cast<uint32_t>(uv1U) |
                           (static_cast<uint32_t>(uv1V) << 16);
    }

    probe.long_edge_x = shl32(v[0].x, 16);
    v[0].x = probe.long_edge_x;
}

void seedOutputs(Probe& probe, uint32_t seedValue) {
    auto* output = reinterpret_cast<uint8_t*>(&probe) + offsetof(Probe, dy1);
    constexpr size_t outputWords = (sizeof(Probe) - offsetof(Probe, dy1)) /
                                   sizeof(uint32_t);
    for (size_t i = 0; i < outputWords; ++i) {
        seedValue = seedValue * 1664525u + 1013904223u;
        std::memcpy(output + i * sizeof(seedValue), &seedValue, sizeof(seedValue));
    }
}

bool runCase(const Probe& input, bool dualUv, size_t index) {
    Probe expected = input;
    Probe actual = input;
    referenceSetup(expected, dualUv);
    if (dualUv) {
        vk_scanline_setup_probe_dual(&actual);
    } else {
        vk_scanline_setup_probe_single(&actual);
    }
    if (std::memcmp(&expected, &actual, sizeof(Probe)) == 0) return true;

    const auto* expectedBytes = reinterpret_cast<const uint8_t*>(&expected);
    const auto* actualBytes = reinterpret_cast<const uint8_t*>(&actual);
    size_t offset = 0;
    while (offset < sizeof(Probe) && expectedBytes[offset] == actualBytes[offset]) ++offset;
    std::fprintf(stderr,
                 "scanline setup mismatch case=%zu channels=%u byte=%zu expected=%02x actual=%02x\n",
                 index, dualUv ? 2u : 1u, offset,
                 static_cast<unsigned>(expectedBytes[offset]),
                 static_cast<unsigned>(actualBytes[offset]));
    return false;
}

uint32_t nextRandom(uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return state;
}

bool runPackedStepCase(const VoodkaPackedUvStepProbeV1& input, size_t index) {
    VoodkaPackedUvStepProbeV1 actual = input;
    const uint16_t startU = static_cast<uint16_t>(input.start_uv);
    const uint16_t startV = static_cast<uint16_t>(input.start_uv >> 16);
    const uint16_t endU = static_cast<uint16_t>(input.end_uv);
    const uint16_t endV = static_cast<uint16_t>(input.end_uv >> 16);
    const int32_t du = divide32(static_cast<int32_t>(endU) - startU, input.width);
    const int32_t dv = divide32(static_cast<int32_t>(endV) - startV, input.width);
    const uint32_t expected =
        (static_cast<uint32_t>(static_cast<uint16_t>(du)) << 16) |
        static_cast<uint16_t>(dv);

    vk_scanline_packed_uv_step_probe(&actual);
    if (actual.start_uv == input.start_uv && actual.end_uv == input.end_uv &&
        actual.width == input.width && actual.packed_step == expected) {
        return true;
    }
    std::fprintf(stderr,
                 "packed UV step mismatch case=%zu width=%d expected=%08x actual=%08x\n",
                 index, input.width, expected, actual.packed_step);
    return false;
}

int32_t randomWord(uint32_t& state) {
    return static_cast<int32_t>(nextRandom(state) & 0xffffu) - 32768;
}

} // namespace

int main() {
    std::array<Probe, 6> cases{};
    // Inputs are deliberately unsorted, tied, flat-top, flat-bottom,
    // all-horizontal, and signed-coordinate cases.
    cases[0].vertices[0] = {20, 70, 0x81234001u, 0x7654fedcu};
    cases[0].vertices[1] = {-15, -20, 0xfedcba98u, 0x89abcdefu};
    cases[0].vertices[2] = {300, 25, 0x12345678u, 0x0badf00du};
    cases[1].vertices[0] = {100, 10, 0x00010002u, 0x00030004u};
    cases[1].vertices[1] = {200, 10, 0x00050006u, 0x00070008u};
    cases[1].vertices[2] = {-30, 80, 0xfff1fff2u, 0xfff3fff4u};
    cases[2].vertices[0] = {100, -50, 0x11112222u, 0x33334444u};
    cases[2].vertices[1] = {-200, 80, 0xaaaabbbbu, 0xccccddddu};
    cases[2].vertices[2] = {300, 80, 0x55556666u, 0x77778888u};
    cases[3].vertices[0] = {10, 20, 0x0000ffffu, 0xffff0000u};
    cases[3].vertices[1] = {20, 20, 0x80017fffu, 0x7fff8001u};
    cases[3].vertices[2] = {30, 20, 0xaaaa5555u, 0x5555aaaau};
    cases[4].vertices[0] = {-32768, -32768, 0x7fffffff, 0x80000000};
    cases[4].vertices[1] = {32767, 0, 0x80000001u, 0x7ffffffeu};
    cases[4].vertices[2] = {1234, 32767, 0xffff0001u, 0x0001ffffu};
    cases[5].vertices[0] = {4, 30, 0x01020304u, 0x11223344u};
    cases[5].vertices[1] = {4, 30, 0x55667788u, 0x99aabbccu};
    cases[5].vertices[2] = {-4, 30, 0xddeeff00u, 0x87654321u};

    size_t caseIndex = 0;
    for (Probe input : cases) {
        seedOutputs(input, static_cast<uint32_t>(caseIndex + 1));
        if (!runCase(input, false, caseIndex) || !runCase(input, true, caseIndex)) return 1;
        ++caseIndex;
    }

    uint32_t state = 0x6d2b79f5u;
    for (size_t i = 0; i < 10000; ++i) {
        Probe input{};
        for (auto& vertex : input.vertices) {
            vertex.x = randomWord(state);
            vertex.y = randomWord(state);
            vertex.uv0 = nextRandom(state);
            vertex.uv1 = nextRandom(state);
        }
        seedOutputs(input, nextRandom(state));
        if (!runCase(input, false, caseIndex) || !runCase(input, true, caseIndex)) return 1;
        ++caseIndex;
    }

    const VoodkaPackedUvStepProbeV1 fixedSteps[] = {
        {0x00000000u, 0x00010101u, 1, 0},
        {0xffff0000u, 0x0000ffffu, 17, 0},
        {0x7fff8000u, 0x80007fffu, 320, 0},
        {0x12345678u, 0x9abcdef0u, 32768, 0},
    };
    for (const auto& input : fixedSteps) {
        if (!runPackedStepCase(input, caseIndex++)) return 1;
    }
    for (size_t i = 0; i < 10000; ++i) {
        const VoodkaPackedUvStepProbeV1 input = {
            nextRandom(state), nextRandom(state),
            static_cast<int32_t>(nextRandom(state) % 32768u) + 1, 0};
        if (!runPackedStepCase(input, caseIndex++)) return 1;
    }

    std::printf("shared scanline setup parity: %zu triangle cases (single and dual UV), %zu packed-gradient cases\n",
                cases.size() + 10000,
                sizeof(fixedSteps) / sizeof(fixedSteps[0]) + 10000);
    return 0;
}
