#include "triangle_bvh.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <limits>

namespace {

using voodka::render::shadows::QueryStats;
using voodka::render::shadows::Ray;
using voodka::render::shadows::Triangle;
using voodka::render::shadows::TriangleBvh;
using voodka::render::shadows::TriangleCullMode;
using voodka::render::shadows::UpdateResult;
using voodka::render::shadows::Vec3d;

bool check(bool condition, const char* message) {
    if (condition) return true;
    std::fprintf(stderr, "[triangle_bvh] FAIL: %s\n", message);
    return false;
}

Triangle makeTriangle(Vec3d a, Vec3d b, Vec3d c,
                      uint64_t primitive_id) {
    return {{a, b, c}, 1, primitive_id, TriangleCullMode::None};
}

bool compareRaySet(const TriangleBvh& bvh,
                   const std::array<Triangle, 6>& triangles) {
    uint64_t compared = 0;
    uint64_t visible = 0;
    uint64_t occluded = 0;
    uint64_t nodeTests = 0;
    uint64_t triangleTests = 0;
    for (int32_t y = -24; y <= 24; ++y) {
        for (int32_t x = -24; x <= 24; ++x) {
            const double fx = static_cast<double>(x) / 17.0;
            const double fy = static_cast<double>(y) / 17.0;
            const double dx = static_cast<double>((x * 13 + y * 7) % 19) /
                              37.0;
            const double dy = static_cast<double>((x * 5 - y * 11) % 17) /
                              41.0;
            const Ray ray{{fx, fy, 0.0}, {dx, dy, 1.0}, 0.0, 12.0};
            bool accelerated = false;
            bool reference = false;
            QueryStats queryStats{};
            if (!bvh.occluded(ray, accelerated, &queryStats) ||
                !TriangleBvh::bruteForceOccluded(
                    triangles.data(), triangles.size(), ray, reference) ||
                accelerated != reference)
                return false;
            ++compared;
            if (accelerated) ++occluded;
            else ++visible;
            nodeTests += queryStats.node_tests;
            triangleTests += queryStats.triangle_tests;
        }
    }
    std::printf("[triangle_bvh] deterministic corpus: rays=%llu visible=%llu occluded=%llu nodes=%llu triangles=%llu\n",
                static_cast<unsigned long long>(compared),
                static_cast<unsigned long long>(visible),
                static_cast<unsigned long long>(occluded),
                static_cast<unsigned long long>(nodeTests),
                static_cast<unsigned long long>(triangleTests));
    return compared == 2401 && visible != 0 && occluded != 0 &&
           nodeTests != 0 && triangleTests < compared * triangles.size();
}

}  // namespace

int main() {
    std::array<Triangle, 6> triangles{
        makeTriangle({-2.0, -2.0, 5.0}, {2.0, -2.0, 5.0},
                     {2.0, 2.0, 5.0}, 1),
        makeTriangle({-2.0, -2.0, 5.0}, {2.0, 2.0, 5.0},
                     {-2.0, 2.0, 5.0}, 2),
        makeTriangle({-1.0, -1.0, 8.0}, {1.0, -1.0, 8.0},
                     {0.0, 1.0, 8.0}, 3),
        makeTriangle({3.0, -1.0, 4.0}, {4.0, -1.0, 4.0},
                     {3.5, 1.0, 4.0}, 4),
        makeTriangle({-4.0, 0.0, 6.0}, {-3.0, 1.0, 6.0},
                     {-3.0, -1.0, 6.0}, 5),
        makeTriangle({0.0, 3.0, 3.0}, {1.0, 4.0, 3.0},
                     {-1.0, 4.0, 3.0}, 6),
    };
    TriangleBvh bvh;
    if (!check(bvh.update(triangles.data(), triangles.size()) ==
                   UpdateResult::Rebuilt,
               "initial triangle set did not build") ||
        !check(bvh.triangleCount() == triangles.size() && bvh.nodeCount() > 1,
               "built hierarchy has the wrong shape") ||
        !check(compareRaySet(bvh, triangles),
               "BVH disagreed with brute-force visibility"))
        return 1;

    for (uint32_t frame = 0; frame < 100; ++frame)
        if (!check(bvh.update(triangles.data(), triangles.size()) ==
                       UpdateResult::Reused,
                   "unchanged geometry did not reuse the hierarchy"))
            return 1;
    if (!check(bvh.rebuildCount() == 1 && bvh.refitCount() == 0 &&
                   bvh.reuseCount() == 100,
               "static hierarchy update counters are incorrect"))
        return 1;

    triangles[2].vertex[0].z = 9.0;
    triangles[2].vertex[1].z = 9.0;
    triangles[2].vertex[2].z = 9.0;
    if (!check(bvh.update(triangles.data(), triangles.size()) ==
                   UpdateResult::Refitted,
               "same-identity deformation did not refit") ||
        !check(compareRaySet(bvh, triangles),
               "refitted hierarchy disagreed with brute force") ||
        !check(bvh.rebuildCount() == 1 && bvh.refitCount() == 1,
               "dynamic refit unexpectedly rebuilt the hierarchy"))
        return 1;

    const Ray frontFacing{{0.0, 0.0, 0.0}, {0.0, 0.0, 1.0}, 0.0, 10.0};
    Triangle winding = makeTriangle({-1.0, -1.0, 2.0},
                                    {1.0, -1.0, 2.0},
                                    {0.0, 1.0, 2.0}, 7);
    bool cullHit = true;
    bool cullReference = true;
    winding.cull_mode = TriangleCullMode::Back;
    if (!check(TriangleBvh::bruteForceOccluded(
                   &winding, 1, frontFacing, cullReference) && !cullReference,
               "back-face culling retained a back-facing ray hit"))
        return 1;
    winding.cull_mode = TriangleCullMode::Front;
    TriangleBvh cullBvh;
    if (!check(cullBvh.update(&winding, 1) == UpdateResult::Rebuilt &&
                   cullBvh.occluded(frontFacing, cullHit) && cullHit,
               "front-face culling rejected a back-facing ray hit"))
        return 1;

    Triangle invalid = winding;
    invalid.primitive_id = 0;
    if (!check(bvh.update(&invalid, 1) == UpdateResult::Failed,
               "zero stable primitive identity was accepted"))
        return 1;
    bool invalidRayHit = false;
    const Ray invalidRay{{0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}, 0.0, 1.0};
    if (!check(!bvh.occluded(invalidRay, invalidRayHit),
               "zero direction ray was accepted"))
        return 1;

    std::printf("[triangle_bvh] static reuse=100, dynamic refits=1, rebuilds=1, storage=%llu bytes; all checks passed\n",
                static_cast<unsigned long long>(bvh.storageBytes()));
    return 0;
}
