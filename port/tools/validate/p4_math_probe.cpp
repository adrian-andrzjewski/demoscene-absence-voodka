#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

struct P4Record {
    uint32_t mapIndex;
    uint16_t colorPlane;
    uint8_t visible;
    uint8_t phong;
};
static_assert(sizeof(P4Record) == 8);

struct CameraVertex {
    int32_t x;
    int32_t y;
    int32_t z;
};
static_assert(sizeof(CameraVertex) == 12);

constexpr uint32_t kP4FaceCount = 994;
constexpr uint32_t kBenchRepetitions = 2048;
constexpr size_t kSamples = 7;

extern "C" uint32_t vk_p4_face_material_index_probe(uint32_t offset);
extern "C" uint32_t vk_p4_projection_v1(
    const CameraVertex* vertices, int16_t* outputXY, uint32_t count,
    uint32_t repetitions);
extern "C" uint32_t vk_p4_face_lookup_divide_bench(
    const uint16_t* offsets, const P4Record* records, uint32_t count,
    uint32_t repetitions);
extern "C" uint32_t vk_p4_face_lookup_multiply_bench(
    const uint16_t* offsets, const P4Record* records, uint32_t count,
    uint32_t repetitions);

template <size_t N>
double median(std::array<double, N> values) {
    std::sort(values.begin(), values.end());
    return values[N / 2];
}

int32_t signedWord(uint16_t value) {
    return value <= 0x7fffu ? static_cast<int32_t>(value)
                            : static_cast<int32_t>(value) - 0x10000;
}

std::array<int16_t, 567 * 2> projectionOracle(
    const std::array<CameraVertex, 567>& vertices) {
    std::array<int16_t, 567 * 2> output{};
    for (size_t i = 0; i < vertices.size(); ++i) {
        const int32_t denominator = vertices[i].z + 7600;
        const int32_t xQuotient = static_cast<int32_t>(
            (static_cast<int64_t>(192) * vertices[i].x) / denominator);
        const int32_t yQuotient = static_cast<int32_t>(
            (static_cast<int64_t>(160) * vertices[i].y) / denominator);
        output[i * 2] = static_cast<int16_t>(signedWord(
            static_cast<uint16_t>(static_cast<uint16_t>(xQuotient) + 160u)));
        output[i * 2 + 1] = static_cast<int16_t>(signedWord(
            static_cast<uint16_t>(static_cast<uint16_t>(yQuotient) + 100u)));
    }
    return output;
}

uint32_t projectionChecksum(const std::array<int16_t, 567 * 2>& output) {
    uint32_t checksum = 0;
    for (int16_t value : output)
        checksum += static_cast<uint32_t>(static_cast<int32_t>(value));
    return checksum;
}

std::array<CameraVertex, 567> makeProjectionWorkload() {
    std::array<CameraVertex, 567> vertices{};
    uint32_t random = 0x4d595df4u;
    auto next = [&random]() {
        random = random * 1664525u + 1013904223u;
        return random;
    };
    for (CameraVertex& vertex : vertices) {
        vertex.x = static_cast<int32_t>(next() % 9201u) - 4600;
        vertex.y = static_cast<int32_t>(next() % 9201u) - 4600;
        vertex.z = static_cast<int32_t>(next() % 10601u) - 6600;
    }
    return vertices;
}

bool checkProjectionKernel(const std::array<CameraVertex, 567>& vertices) {
    const auto expectedOutput = projectionOracle(vertices);
    std::array<int16_t, 567 * 2> actualOutput{};
    const uint32_t actualChecksum = vk_p4_projection_v1(
        vertices.data(), actualOutput.data(),
        static_cast<uint32_t>(vertices.size()), 1);
    if (actualOutput == expectedOutput &&
        actualChecksum == projectionChecksum(expectedOutput))
        return true;
    for (size_t i = 0; i < expectedOutput.size(); ++i) {
        if (actualOutput[i] != expectedOutput[i]) {
            std::fprintf(stderr,
                         "P4 projection mismatch vertex=%zu axis=%zu expected=%d actual=%d\n",
                         i / 2, i % 2, expectedOutput[i], actualOutput[i]);
            return false;
        }
    }
    std::fprintf(stderr,
                 "P4 projection checksum mismatch expected=%u actual=%u\n",
                 projectionChecksum(expectedOutput), actualChecksum);
    return false;
}

bool runProjectionBenchmark(
    const std::array<CameraVertex, 567>& vertices) {
    constexpr uint32_t repetitions = 2048;
    std::array<int16_t, 567 * 2> output{};
    std::array<double, kSamples> nsPerVertex{};
    const uint32_t expected = projectionChecksum(projectionOracle(vertices)) *
                              repetitions;
    for (double& sample : nsPerVertex) {
        const auto begin = std::chrono::steady_clock::now();
        const uint32_t actual = vk_p4_projection_v1(
            vertices.data(), output.data(),
            static_cast<uint32_t>(vertices.size()), repetitions);
        const auto end = std::chrono::steady_clock::now();
        if (actual != expected) {
            std::fprintf(stderr,
                         "P4 projection benchmark checksum mismatch expected=%u actual=%u\n",
                         expected, actual);
            return false;
        }
        sample = std::chrono::duration<double, std::nano>(end - begin)
                     .count() / (vertices.size() * repetitions);
    }
    std::printf("P4 projection (shared production integer macro, %zu vertices): %.2f ns/vertex pair\n",
                vertices.size(), median(nsPerVertex));
    return true;
}

bool checkAllUint16Offsets() {
    for (uint32_t offset = 0; offset <= UINT16_MAX; ++offset) {
        const uint32_t actual = vk_p4_face_material_index_probe(offset);
        const uint32_t expected = offset / 6u;
        if (actual != expected) {
            std::fprintf(stderr,
                         "P4 face index mismatch offset=%u expected=%u actual=%u\n",
                         offset, expected, actual);
            return false;
        }
    }
    return true;
}

uint32_t expectedChecksumBase(
    const std::array<uint16_t, kP4FaceCount>& offsets,
    const std::array<P4Record, kP4FaceCount>& records) {
    uint32_t checksum = 0;
    for (size_t i = 0; i < offsets.size(); ++i) {
        const uint32_t index = offsets[i] / 6u;
        const P4Record& record = records[index];
        checksum += record.mapIndex + record.colorPlane + record.visible +
                    record.phong + offsets[i];
    }
    return checksum;
}

bool runBenchmark() {
    std::array<uint16_t, kP4FaceCount> offsets{};
    std::array<P4Record, kP4FaceCount> records{};
    for (uint32_t i = 0; i < kP4FaceCount; ++i) {
        offsets[i] = static_cast<uint16_t>(i * 6u);
        records[i] = {i & 3u, static_cast<uint16_t>(i * 17u),
                      static_cast<uint8_t>(i & 1u),
                      static_cast<uint8_t>((i % 7u) == 0)};
    }

    const uint32_t checksumBase = expectedChecksumBase(offsets, records);
    const uint32_t expected = checksumBase * kBenchRepetitions;
    const uint32_t oldWarm = vk_p4_face_lookup_divide_bench(
        offsets.data(), records.data(), kP4FaceCount, 1);
    const uint32_t newWarm = vk_p4_face_lookup_multiply_bench(
        offsets.data(), records.data(), kP4FaceCount, 1);
    if (oldWarm != newWarm || oldWarm != checksumBase) {
        std::fprintf(stderr,
                     "P4 face lookup warm-up checksum mismatch old=%u new=%u expected=%u\n",
                     oldWarm, newWarm, checksumBase);
        return false;
    }

    std::array<double, kSamples> divideNs{};
    std::array<double, kSamples> multiplyNs{};
    const double faceCalls =
        static_cast<double>(kP4FaceCount) * kBenchRepetitions;
    for (size_t sample = 0; sample < kSamples; ++sample) {
        auto measure = [&](bool multiply, double& elapsedNs) {
            const auto start = std::chrono::steady_clock::now();
            const uint32_t checksum = multiply
                ? vk_p4_face_lookup_multiply_bench(
                      offsets.data(), records.data(), kP4FaceCount,
                      kBenchRepetitions)
                : vk_p4_face_lookup_divide_bench(
                      offsets.data(), records.data(), kP4FaceCount,
                      kBenchRepetitions);
            const auto stop = std::chrono::steady_clock::now();
            if (checksum != expected) {
                std::fprintf(stderr,
                             "P4 face lookup checksum mismatch candidate=%u expected=%u\n",
                             checksum, expected);
                return false;
            }
            elapsedNs = std::chrono::duration<double, std::nano>(stop - start)
                            .count() / faceCalls;
            return true;
        };
        if ((sample & 1u) == 0) {
            if (!measure(false, divideNs[sample]) ||
                !measure(true, multiplyNs[sample]))
                return false;
        } else {
            if (!measure(true, multiplyNs[sample]) ||
                !measure(false, divideNs[sample]))
                return false;
        }
    }

    const double divideMedian = median(divideNs);
    const double multiplyMedian = median(multiplyNs);
    std::printf("P4 face lookup (%u offsets, %u repetitions): two-IDIV %.2f ns/face; exact MUL/SHR %.2f ns/face; %.2fx faster\n",
                kP4FaceCount, kBenchRepetitions, divideMedian,
                multiplyMedian, divideMedian / multiplyMedian);
    return true;
}

} // namespace

int main(int argc, char** argv) {
    if (!checkAllUint16Offsets()) return 1;
    std::puts("P4 face offset divide-by-six identity matched all 65,536 unsigned 16-bit values");
    const auto projectionVertices = makeProjectionWorkload();
    if (!checkProjectionKernel(projectionVertices)) return 1;
    if (argc == 1) return 0;
    if (argc == 2 && std::strcmp(argv[1], "--bench") == 0)
        return runProjectionBenchmark(projectionVertices) && runBenchmark()
            ? 0 : 1;
    std::fprintf(stderr, "usage: p4_math_probe [--bench]\n");
    return 2;
}
