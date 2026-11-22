#include <xmmintrin.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>

#if !defined(_M_X64)
#error This benchmark targets the native Windows x64 renderer.
#endif

namespace {

constexpr double kUvTolerance = 1.0 / 4096.0;
constexpr double kNearReciprocalDepth = 1.0 / 262144.0;
constexpr double kFarReciprocalDepth = 1.0 / 2961.0;
constexpr double kInitialReciprocalError =
    1.5 / 4096.0 + 1.0 / 16777216.0;
constexpr double kNewtonReciprocalError =
    kInitialReciprocalError * kInitialReciprocalError /
        (1.0 - kInitialReciprocalError) +
    4.0 * 2.2204460492503131e-16;
constexpr double kT95Df8 = 2.306;
constexpr size_t kSpanCount = 1u << 16;

struct PerspectiveSpan {
    double q = 0.0;
    double uOverQ = 0.0;
    double vOverQ = 0.0;
    double dqdx = 0.0;
    double duOverQdx = 0.0;
    double dvOverQdx = 0.0;
};

struct Uv {
    double u = 0.0;
    double v = 0.0;
};

struct BlockCounters {
    uint64_t approximated = 0;
    uint64_t rejectedByErrorBound = 0;
    uint64_t rejectedByNearestGuard = 0;
    uint64_t rawNearestIndexChanges = 0;
    uint64_t guardedNearestIndexChanges = 0;
    double maximumUvError = 0.0;
};

volatile uint64_t g_sink = 0;

uint32_t nextRandom(uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return state;
}

double unitRandom(uint32_t& state) {
    return static_cast<double>(nextRandom(state)) / 4294967296.0;
}

double signedRandom(uint32_t& state) {
    return unitRandom(state) * 2.0 - 1.0;
}

std::vector<PerspectiveSpan> makeSpans() {
    std::vector<PerspectiveSpan> spans(kSpanCount);
    uint32_t state = 0x91e10da5u;
    for (size_t i = 0; i < spans.size(); ++i) {
        PerspectiveSpan& span = spans[i];
        const double qMin = kNearReciprocalDepth * 1.5;
        const double qMax = kFarReciprocalDepth * 0.75;
        span.q = qMin + unitRandom(state) * (qMax - qMin);
        const double u = 16.0 + unitRandom(state) * 224.0;
        const double v = 16.0 + unitRandom(state) * 224.0;
        const double slopeRange = (i & 1u) ? 0.015 : 0.004;
        const double relativeQ = signedRandom(state) * slopeRange;
        span.dqdx = span.q * relativeQ;
        const double dudx = signedRandom(state) * 1.5;
        const double dvdx = signedRandom(state) * 1.5;
        span.uOverQ = u * span.q;
        span.vOverQ = v * span.q;
        span.duOverQdx = dudx * span.q + u * span.dqdx;
        span.dvOverQdx = dvdx * span.q + v * span.dqdx;
    }
    return spans;
}

Uv divideUv(double q, double uOverQ, double vOverQ) {
    return {uOverQ / q, vOverQ / q};
}

Uv sharedReciprocalUv(double q, double uOverQ, double vOverQ) {
    const double inverseQ = 1.0 / q;
    return {uOverQ * inverseQ, vOverQ * inverseQ};
}

double reciprocalNewton(double q) {
    const float qFloat = static_cast<float>(q);
    const float seed = _mm_cvtss_f32(_mm_rcp_ss(_mm_set_ss(qFloat)));
    const double estimate = static_cast<double>(seed);
    return estimate * (2.0 - q * estimate);
}

Uv reciprocalNewtonUv(double q, double uOverQ, double vOverQ) {
    const double inverseQ = reciprocalNewton(q);
    return {uOverQ * inverseQ, vOverQ * inverseQ};
}

bool nearestBoundaryRisk(double value, double errorBound) {
    return std::abs(value - std::round(value)) <= errorBound + 1.0e-12;
}

Uv guardedReciprocalNewtonUv(double q, double uOverQ, double vOverQ,
                             uint64_t* fallbackCount = nullptr) {
    Uv result = reciprocalNewtonUv(q, uOverQ, vOverQ);
    const double uBound = std::abs(result.u) * kNewtonReciprocalError;
    const double vBound = std::abs(result.v) * kNewtonReciprocalError;
    if (nearestBoundaryRisk(result.u, uBound) ||
        nearestBoundaryRisk(result.v, vBound)) {
        if (fallbackCount) ++*fallbackCount;
        result = divideUv(q, uOverQ, vOverQ);
    }
    return result;
}

double blockErrorBound(double relativeQ, double derivative,
                       uint32_t offset) {
    const double relativeStep = relativeQ * offset;
    const double absoluteRelativeStep = std::abs(relativeStep);
    if (absoluteRelativeStep >= 1.0)
        return std::numeric_limits<double>::infinity();
    const double n = static_cast<double>(offset);
    const double amplification = n * n * n * relativeQ * relativeQ /
        (1.0 - absoluteRelativeStep);
    return std::abs(derivative) * amplification + 1.0e-12;
}

void evaluateBlocks(const std::vector<PerspectiveSpan>& spans,
                    uint32_t blockSize, std::vector<Uv>& output,
                    bool nearestFilter, BlockCounters* counters) {
    size_t outIndex = 0;
    for (const PerspectiveSpan& span : spans) {
        const Uv start = divideUv(span.q, span.uOverQ, span.vOverQ);
        const double inverseQ = 1.0 / span.q;
        const double dudx =
            (span.duOverQdx - start.u * span.dqdx) * inverseQ;
        const double dvdx =
            (span.dvOverQdx - start.v * span.dqdx) * inverseQ;
        const double relativeQ = span.dqdx * inverseQ;
        output[outIndex++] = start;
        for (uint32_t offset = 1; offset < blockSize; ++offset) {
            const double q = span.q + offset * span.dqdx;
            const double uOverQ =
                span.uOverQ + offset * span.duOverQdx;
            const double vOverQ =
                span.vOverQ + offset * span.dvOverQdx;
            const Uv exact = counters
                ? divideUv(q, uOverQ, vOverQ) : Uv{};
            const double uBound = blockErrorBound(relativeQ, dudx, offset);
            const double vBound = blockErrorBound(relativeQ, dvdx, offset);
            Uv candidate{};
            bool approximate = std::max(uBound, vBound) <= kUvTolerance;
            if (approximate) {
                const double n = static_cast<double>(offset);
                const double correction = 1.0 - n * relativeQ;
                candidate = {start.u + n * dudx * correction,
                             start.v + n * dvdx * correction};
                if (nearestFilter &&
                    (nearestBoundaryRisk(candidate.u, uBound) ||
                     nearestBoundaryRisk(candidate.v, vBound))) {
                    approximate = false;
                    if (counters) ++counters->rejectedByNearestGuard;
                }
            } else if (counters) {
                ++counters->rejectedByErrorBound;
            }
            if (!approximate)
                candidate = counters ? exact : divideUv(q, uOverQ, vOverQ);
            else if (counters) ++counters->approximated;
            output[outIndex++] = candidate;
            if (!counters) continue;
            counters->maximumUvError = std::max(
                counters->maximumUvError,
                std::max(std::abs(candidate.u - exact.u),
                         std::abs(candidate.v - exact.v)));
            if (std::floor(candidate.u) != std::floor(exact.u) ||
                std::floor(candidate.v) != std::floor(exact.v)) {
                ++counters->guardedNearestIndexChanges;
            }
            const Uv unguarded{
                start.u + offset * dudx * (1.0 - offset * relativeQ),
                start.v + offset * dvdx * (1.0 - offset * relativeQ)};
            if (std::floor(unguarded.u) != std::floor(exact.u) ||
                std::floor(unguarded.v) != std::floor(exact.v))
                ++counters->rawNearestIndexChanges;
        }
    }
}

template<class Recover>
double measurePointwise(const std::vector<PerspectiveSpan>& spans,
                        std::vector<Uv>& output, Recover recover) {
    const auto begin = std::chrono::steady_clock::now();
    for (size_t i = 0; i < spans.size(); ++i) {
        const PerspectiveSpan& span = spans[i];
        output[i] = recover(span.q, span.uOverQ, span.vOverQ);
    }
    const auto end = std::chrono::steady_clock::now();
    double checksum = 0.0;
    for (size_t i = 0; i < output.size(); i += 97)
        checksum += output[i].u + output[i].v;
    g_sink = static_cast<uint64_t>(std::abs(checksum) * 1000.0);
    return std::chrono::duration<double, std::nano>(end - begin).count() /
           static_cast<double>(spans.size());
}

double measureBlock(const std::vector<PerspectiveSpan>& spans,
                    uint32_t blockSize, std::vector<Uv>& output,
                    bool candidate, bool nearestFilter) {
    const auto begin = std::chrono::steady_clock::now();
    if (candidate) {
        evaluateBlocks(spans, blockSize, output, nearestFilter, nullptr);
    } else {
        size_t outIndex = 0;
        for (const PerspectiveSpan& span : spans) {
            for (uint32_t offset = 0; offset < blockSize; ++offset) {
                const double q = span.q + offset * span.dqdx;
                const double uOverQ =
                    span.uOverQ + offset * span.duOverQdx;
                const double vOverQ =
                    span.vOverQ + offset * span.dvOverQdx;
                output[outIndex++] = divideUv(q, uOverQ, vOverQ);
            }
        }
    }
    const auto end = std::chrono::steady_clock::now();
    double checksum = 0.0;
    for (size_t i = 0; i < output.size(); i += 97)
        checksum += output[i].u + output[i].v;
    g_sink = static_cast<uint64_t>(std::abs(checksum) * 1000.0);
    return std::chrono::duration<double, std::nano>(end - begin).count() /
           static_cast<double>(output.size());
}

bool validatePointwise(const std::vector<PerspectiveSpan>& spans) {
    uint64_t reciprocalNearestMismatches = 0;
    uint64_t reciprocalFallbacks = 0;
    double maximumReciprocalError = 0.0;
    for (const PerspectiveSpan& span : spans) {
        if (!(span.q >= kNearReciprocalDepth &&
              span.q <= kFarReciprocalDepth))
            return false;
        const Uv exact = divideUv(span.q, span.uOverQ, span.vOverQ);
        const Uv approximate = reciprocalNewtonUv(
            span.q, span.uOverQ, span.vOverQ);
        maximumReciprocalError = std::max(
            maximumReciprocalError,
            std::max(std::abs(approximate.u - exact.u),
                     std::abs(approximate.v - exact.v)));
        if (std::floor(approximate.u) != std::floor(exact.u) ||
            std::floor(approximate.v) != std::floor(exact.v))
            ++reciprocalNearestMismatches;
        const Uv guarded = guardedReciprocalNewtonUv(
            span.q, span.uOverQ, span.vOverQ, &reciprocalFallbacks);
        if (std::floor(guarded.u) != std::floor(exact.u) ||
            std::floor(guarded.v) != std::floor(exact.v) ||
            std::abs(guarded.u - exact.u) > kUvTolerance ||
            std::abs(guarded.v - exact.v) > kUvTolerance)
            return false;
    }

    std::printf("perspective recovery samples=%zu rcp_nr_max_uv_error=%.12g tolerance=%.9g nearest_raw_changes=%llu guarded_fallbacks=%llu guarded_index_changes=0\n",
                spans.size(), maximumReciprocalError, kUvTolerance,
                static_cast<unsigned long long>(reciprocalNearestMismatches),
                static_cast<unsigned long long>(reciprocalFallbacks));
    if (maximumReciprocalError > kUvTolerance) return false;
    uint64_t adversarialNearestChanges = 0;
    uint64_t adversarialGuardedChanges = 0;
    for (size_t i = 0; i < 4096; ++i) {
        const PerspectiveSpan& span = spans[i];
        const double integer = 16.0 + static_cast<double>(i % 224u);
        const double exactTarget = integer + ((i & 1u) ? 1.0e-6 : -1.0e-6);
        const double numerator = exactTarget * span.q;
        const Uv exact = divideUv(span.q, numerator, span.vOverQ);
        const Uv raw = reciprocalNewtonUv(span.q, numerator, span.vOverQ);
        const Uv guarded = guardedReciprocalNewtonUv(
            span.q, numerator, span.vOverQ);
        if (std::floor(raw.u) != std::floor(exact.u))
            ++adversarialNearestChanges;
        if (std::floor(guarded.u) != std::floor(exact.u) ||
            std::abs(guarded.u - exact.u) > kUvTolerance)
            ++adversarialGuardedChanges;
    }
    if (adversarialNearestChanges == 0 || adversarialGuardedChanges != 0)
        return false;
    std::printf("perspective nearest-boundary adversarial samples=4096 raw_index_changes=%llu guarded_index_changes=%llu\n",
                static_cast<unsigned long long>(adversarialNearestChanges),
                static_cast<unsigned long long>(adversarialGuardedChanges));
    for (uint32_t blockSize : {2u, 4u, 8u}) {
        std::vector<Uv> exact(spans.size() * blockSize);
        std::vector<Uv> candidate(exact.size());
        size_t outIndex = 0;
        for (const PerspectiveSpan& span : spans) {
            for (uint32_t offset = 0; offset < blockSize; ++offset) {
                exact[outIndex++] = divideUv(
                    span.q + offset * span.dqdx,
                    span.uOverQ + offset * span.duOverQdx,
                    span.vOverQ + offset * span.dvOverQdx);
            }
        }
        BlockCounters counters{};
        evaluateBlocks(spans, blockSize, candidate, true, &counters);
        for (size_t i = 0; i < candidate.size(); ++i) {
            if (std::abs(candidate[i].u - exact[i].u) > kUvTolerance ||
                std::abs(candidate[i].v - exact[i].v) > kUvTolerance ||
                std::floor(candidate[i].u) != std::floor(exact[i].u) ||
                std::floor(candidate[i].v) != std::floor(exact[i].v))
                return false;
            if (!(spans[i / blockSize].q +
                  (i % blockSize) * spans[i / blockSize].dqdx >=
                      kNearReciprocalDepth &&
                  spans[i / blockSize].q +
                  (i % blockSize) * spans[i / blockSize].dqdx <=
                      kFarReciprocalDepth))
                return false;
        }
        std::printf("perspective block=%u samples=%zu approximate=%llu error_fallback=%llu nearest_fallback=%llu max_uv_error=%.12g raw_nearest_changes=%llu guarded_nearest_changes=%llu\n",
                    blockSize, candidate.size(),
                    static_cast<unsigned long long>(counters.approximated),
                    static_cast<unsigned long long>(counters.rejectedByErrorBound),
                    static_cast<unsigned long long>(counters.rejectedByNearestGuard),
                    counters.maximumUvError,
                    static_cast<unsigned long long>(counters.rawNearestIndexChanges),
                    static_cast<unsigned long long>(counters.guardedNearestIndexChanges));
    }
    return true;
}

void printPairedSpeedup(const char* label, const std::array<double, 9>& values) {
    std::array<double, 9> sorted = values;
    std::sort(sorted.begin(), sorted.end());
    double mean = 0.0;
    for (double value : values) mean += value;
    mean /= values.size();
    double sumSquares = 0.0;
    for (double value : values) sumSquares += (value - mean) * (value - mean);
    const double deviation = std::sqrt(sumSquares / (values.size() - 1));
    const double halfWidth = kT95Df8 * deviation /
                             std::sqrt(static_cast<double>(values.size()));
    std::printf("perspective timing %s median_speedup=%.2f%% paired95ci=[%.2f%%,%.2f%%]\n",
                label, sorted[4], mean - halfWidth, mean + halfWidth);
}

bool runBenchmarks(const std::vector<PerspectiveSpan>& spans) {
    std::vector<Uv> pointOutput(spans.size());
    std::array<double, 9> sharedReciprocalSpeedup{};
    std::array<double, 9> reciprocalNewtonSpeedup{};
    std::array<double, 9> guardedReciprocalNewtonSpeedup{};
    for (size_t pair = 0; pair < sharedReciprocalSpeedup.size(); ++pair) {
        double divideNs = 0.0;
        double reciprocalNs = 0.0;
        double newtonNs = 0.0;
        double guardedNs = 0.0;
        if (pair & 1u) {
            reciprocalNs = measurePointwise(spans, pointOutput,
                [](double q, double u, double v) {
                    return sharedReciprocalUv(q, u, v);
                });
            newtonNs = measurePointwise(spans, pointOutput,
                [](double q, double u, double v) {
                    return reciprocalNewtonUv(q, u, v);
                });
            guardedNs = measurePointwise(spans, pointOutput,
                [](double q, double u, double v) {
                    return guardedReciprocalNewtonUv(q, u, v);
                });
            divideNs = measurePointwise(spans, pointOutput,
                [](double q, double u, double v) {
                    return divideUv(q, u, v);
                });
        } else {
            divideNs = measurePointwise(spans, pointOutput,
                [](double q, double u, double v) {
                    return divideUv(q, u, v);
                });
            reciprocalNs = measurePointwise(spans, pointOutput,
                [](double q, double u, double v) {
                    return sharedReciprocalUv(q, u, v);
                });
            newtonNs = measurePointwise(spans, pointOutput,
                [](double q, double u, double v) {
                    return reciprocalNewtonUv(q, u, v);
                });
            guardedNs = measurePointwise(spans, pointOutput,
                [](double q, double u, double v) {
                    return guardedReciprocalNewtonUv(q, u, v);
                });
        }
        sharedReciprocalSpeedup[pair] =
            100.0 * (divideNs - reciprocalNs) / divideNs;
        reciprocalNewtonSpeedup[pair] =
            100.0 * (divideNs - newtonNs) / divideNs;
        guardedReciprocalNewtonSpeedup[pair] =
            100.0 * (divideNs - guardedNs) / divideNs;
    }
    printPairedSpeedup("shared-double-reciprocal vs two divides",
                       sharedReciprocalSpeedup);
    printPairedSpeedup("float-rcp plus one double Newton (bilinear)",
                       reciprocalNewtonSpeedup);
    printPairedSpeedup("float-rcp plus one double Newton and nearest guard",
                       guardedReciprocalNewtonSpeedup);

    for (uint32_t blockSize : {2u, 4u, 8u}) {
        std::vector<Uv> output(spans.size() * blockSize);
        std::array<double, 9> bilinearSpeedups{};
        std::array<double, 9> nearestSpeedups{};
        for (size_t pair = 0; pair < bilinearSpeedups.size(); ++pair) {
            double exactNs = 0.0;
            double candidateNs = 0.0;
            if (pair & 1u) {
                candidateNs = measureBlock(
                    spans, blockSize, output, true, false);
                exactNs = measureBlock(
                    spans, blockSize, output, false, false);
            } else {
                exactNs = measureBlock(
                    spans, blockSize, output, false, false);
                candidateNs = measureBlock(
                    spans, blockSize, output, true, false);
            }
            bilinearSpeedups[pair] =
                100.0 * (exactNs - candidateNs) / exactNs;
            if (pair & 1u) {
                candidateNs = measureBlock(
                    spans, blockSize, output, true, true);
                exactNs = measureBlock(
                    spans, blockSize, output, false, true);
            } else {
                exactNs = measureBlock(
                    spans, blockSize, output, false, true);
                candidateNs = measureBlock(
                    spans, blockSize, output, true, true);
            }
            nearestSpeedups[pair] =
                100.0 * (exactNs - candidateNs) / exactNs;
        }
        char label[80]{};
        std::snprintf(label, sizeof(label),
                      "%u-pixel bilinear block (no index guard)", blockSize);
        printPairedSpeedup(label, bilinearSpeedups);
        std::snprintf(label, sizeof(label),
                      "%u-pixel nearest block (guarded)", blockSize);
        printPairedSpeedup(label, nearestSpeedups);
    }
    std::printf("perspective benchmark sink=%llu\n",
                static_cast<unsigned long long>(g_sink));
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    const bool runBench = argc == 2 && std::strcmp(argv[1], "--bench") == 0;
    if (argc > 2 || (argc == 2 && !runBench)) {
        std::fprintf(stderr, "usage: geometry_perspective_probe [--bench]\n");
        return 2;
    }
    const std::vector<PerspectiveSpan> spans = makeSpans();
    if (!validatePointwise(spans)) {
        std::fprintf(stderr, "perspective numeric or nearest-index validation failed\n");
        return 1;
    }
    if (runBench) return runBenchmarks(spans) ? 0 : 1;
    return 0;
}
