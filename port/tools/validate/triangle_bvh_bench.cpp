#include "triangle_bvh.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <thread>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using voodka::render::shadows::QueryStats;
using voodka::render::shadows::Ray;
using voodka::render::shadows::Triangle;
using voodka::render::shadows::TriangleBvh;
using voodka::render::shadows::TriangleCullMode;
using voodka::render::shadows::UpdateResult;
using voodka::render::shadows::Vec3d;

constexpr size_t kTriangleCount = 2048;
constexpr size_t kRayCount = 512;
constexpr uint32_t kTrials = 9;
constexpr uint32_t kRepeatedUpdates = 256;

double nanoseconds(Clock::duration duration) {
    return std::chrono::duration<double, std::nano>(duration).count();
}

double percentile(std::array<double, kTrials> values, double fraction) {
    std::sort(values.begin(), values.end());
    const size_t index = static_cast<size_t>(std::ceil(
        fraction * static_cast<double>(values.size()))) - 1u;
    return values[std::min(index, values.size() - 1u)];
}

std::vector<Triangle> makeTriangles() {
    std::vector<Triangle> triangles(kTriangleCount);
    for (size_t index = 0; index < triangles.size(); ++index) {
        const double centerX = static_cast<double>(index % 64u) * 2.0;
        const double centerY = static_cast<double>(index / 64u) * 2.0;
        const double depth = 5.0 + static_cast<double>((index * 37u) % 31u) *
                                      0.25;
        triangles[index] = {{
            {centerX - 0.8, centerY - 0.8, depth},
            {centerX + 0.8, centerY - 0.8, depth},
            {centerX, centerY + 0.8, depth}},
            1, static_cast<uint64_t>(index + 1u), TriangleCullMode::None};
    }
    return triangles;
}

std::array<Ray, kRayCount> makeRays(const std::vector<Triangle>& triangles) {
    std::array<Ray, kRayCount> rays{};
    for (size_t index = 0; index < rays.size(); ++index) {
        const size_t triangleIndex = (index * 127u) % triangles.size();
        const Triangle& triangle = triangles[triangleIndex];
        if (index % 4u == 0) {
            rays[index] = {{1000.0 + static_cast<double>(index), -100.0, 0.0},
                           {0.0, 0.0, 1.0}, 0.0, 200.0};
        } else {
            rays[index] = {{(triangle.vertex[0].x +
                              triangle.vertex[1].x +
                              triangle.vertex[2].x) / 3.0,
                             (triangle.vertex[0].y +
                              triangle.vertex[1].y +
                              triangle.vertex[2].y) / 3.0,
                             0.0},
                           {0.0, 0.0, 1.0}, 0.0, 200.0};
        }
    }
    return rays;
}

bool runQueries(const TriangleBvh& bvh,
                const std::vector<Triangle>& triangles,
                const std::array<Ray, kRayCount>& rays,
                bool bruteForce, uint64_t& checksum,
                uint64_t& nodeTests, uint64_t& triangleTests) {
    checksum = 0;
    nodeTests = 0;
    triangleTests = 0;
    for (size_t index = 0; index < rays.size(); ++index) {
        bool visible = false;
        QueryStats stats{};
        const bool succeeded = bruteForce
            ? TriangleBvh::bruteForceOccluded(
                  triangles.data(), triangles.size(), rays[index], visible,
                  &stats)
            : bvh.occluded(rays[index], visible, &stats);
        if (!succeeded) return false;
        checksum += visible ? (index + 1u) : 0u;
        nodeTests += stats.node_tests;
        triangleTests += stats.triangle_tests;
    }
    return true;
}

}  // namespace

int main() {
    const std::vector<Triangle> triangles = makeTriangles();
    const std::array<Ray, kRayCount> rays = makeRays(triangles);
    std::array<double, kTrials> buildNs{};
    for (uint32_t trial = 0; trial < kTrials; ++trial) {
        TriangleBvh candidate;
        const auto start = Clock::now();
        if (candidate.update(triangles.data(), triangles.size()) !=
            UpdateResult::Rebuilt) {
            std::fprintf(stderr, "triangle BVH build failed\n");
            return 1;
        }
        buildNs[trial] = nanoseconds(Clock::now() - start);
    }

    TriangleBvh bvh;
    if (bvh.update(triangles.data(), triangles.size()) !=
        UpdateResult::Rebuilt)
        return 1;
    const auto movedTriangles = [&triangles]() {
        std::vector<Triangle> moved = triangles;
        for (Triangle& triangle : moved)
            for (Vec3d& vertex : triangle.vertex)
                vertex.z += 0.125;
        return moved;
    }();

    std::array<double, kTrials> reuseNs{};
    std::array<double, kTrials> refitNs{};
    for (uint32_t trial = 0; trial < kTrials; ++trial) {
        auto start = Clock::now();
        for (uint32_t repeat = 0; repeat < kRepeatedUpdates; ++repeat)
            if (bvh.update(triangles.data(), triangles.size()) !=
                UpdateResult::Reused)
                return 1;
        reuseNs[trial] = nanoseconds(Clock::now() - start) /
                         kRepeatedUpdates;
        start = Clock::now();
        for (uint32_t repeat = 0; repeat < kRepeatedUpdates; ++repeat) {
            const bool useMoved = (repeat & 1u) == 0;
            const auto result = bvh.update(
                useMoved ? movedTriangles.data() : triangles.data(),
                triangles.size());
            if (result != UpdateResult::Refitted) return 1;
        }
        refitNs[trial] = nanoseconds(Clock::now() - start) /
                         kRepeatedUpdates;
    }
    if (bvh.update(triangles.data(), triangles.size()) ==
        UpdateResult::Failed)
        return 1;

    std::array<double, kTrials> bvhNs{};
    std::array<double, kTrials> bruteNs{};
    uint64_t bvhNodeTests = 0;
    uint64_t bvhTriangleTests = 0;
    uint64_t bruteTriangleTests = 0;
    uint64_t expectedChecksum = 0;
    for (uint32_t trial = 0; trial < kTrials; ++trial) {
        uint64_t checksum = 0;
        uint64_t nodes = 0;
        uint64_t tests = 0;
        if ((trial & 1u) == 0) {
            auto start = Clock::now();
            if (!runQueries(bvh, triangles, rays, false, checksum,
                            nodes, tests))
                return 1;
            bvhNs[trial] = nanoseconds(Clock::now() - start) / kRayCount;
            if (trial == 0) {
                expectedChecksum = checksum;
                bvhNodeTests = nodes;
                bvhTriangleTests = tests;
            } else if (checksum != expectedChecksum) {
                return 1;
            }
            start = Clock::now();
            if (!runQueries(bvh, triangles, rays, true, checksum,
                            nodes, tests))
                return 1;
            bruteNs[trial] = nanoseconds(Clock::now() - start) / kRayCount;
            if (checksum != expectedChecksum) return 1;
            bruteTriangleTests = tests;
        } else {
            auto start = Clock::now();
            if (!runQueries(bvh, triangles, rays, true, checksum,
                            nodes, tests))
                return 1;
            bruteNs[trial] = nanoseconds(Clock::now() - start) / kRayCount;
            if (trial == 1) {
                expectedChecksum = checksum;
                bruteTriangleTests = tests;
            } else if (checksum != expectedChecksum) {
                return 1;
            }
            start = Clock::now();
            if (!runQueries(bvh, triangles, rays, false, checksum,
                            nodes, tests))
                return 1;
            bvhNs[trial] = nanoseconds(Clock::now() - start) / kRayCount;
            if (checksum != expectedChecksum) return 1;
            bvhNodeTests = nodes;
            bvhTriangleTests = tests;
        }
    }

    const double bvhMedian = percentile(bvhNs, 0.50);
    const double bruteMedian = percentile(bruteNs, 0.50);
    std::printf("triangle_bvh_bench cpu_threads=%u triangles=%zu rays=%zu samples=%u\n",
                std::thread::hardware_concurrency(), triangles.size(),
                rays.size(), kTrials);
    std::printf("build_ns p50=%.0f p95=%.0f; reuse_ns/update p50=%.1f p95=%.1f; refit_ns/update p50=%.0f p95=%.0f\n",
                percentile(buildNs, 0.50), percentile(buildNs, 0.95),
                percentile(reuseNs, 0.50), percentile(reuseNs, 0.95),
                percentile(refitNs, 0.50), percentile(refitNs, 0.95));
    std::printf("query_ns/ray BVH p50=%.1f p95=%.1f brute p50=%.1f p95=%.1f paired_median_ratio=%.4f checksum=%llu\n",
                bvhMedian, percentile(bvhNs, 0.95),
                bruteMedian, percentile(bruteNs, 0.95),
                bvhMedian / bruteMedian,
                static_cast<unsigned long long>(expectedChecksum));
    std::printf("work_per_%zu_rays BVH nodes=%llu triangles=%llu brute_triangles=%llu hierarchy_bytes=%llu updates=reuse:%llu refit:%llu rebuild:%llu\n",
                rays.size(),
                static_cast<unsigned long long>(bvhNodeTests),
                static_cast<unsigned long long>(bvhTriangleTests),
                static_cast<unsigned long long>(bruteTriangleTests),
                static_cast<unsigned long long>(bvh.storageBytes()),
                static_cast<unsigned long long>(bvh.reuseCount()),
                static_cast<unsigned long long>(bvh.refitCount()),
                static_cast<unsigned long long>(bvh.rebuildCount()));
    return 0;
}
