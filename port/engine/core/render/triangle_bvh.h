#ifndef VOODKA_TRIANGLE_BVH_H
#define VOODKA_TRIANGLE_BVH_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace voodka::render::shadows {

struct Vec3d {
    double x;
    double y;
    double z;
};

enum class TriangleCullMode : uint32_t {
    None = 0,
    Back = 1,
    Front = 2,
};

struct Triangle {
    Vec3d vertex[3];
    uint64_t instance_id;
    uint64_t primitive_id;
    TriangleCullMode cull_mode;
};

/* direction is a ray parameter direction; normalize it when distances in
 * meters are required. The accepted parameter interval is closed at t_min and
 * open at t_max so a sampled emitter endpoint is not treated as a caster. */
struct Ray {
    Vec3d origin;
    Vec3d direction;
    double t_min;
    double t_max;
};

struct QueryStats {
    uint64_t node_tests = 0;
    uint64_t triangle_tests = 0;
};

enum class UpdateResult : uint32_t {
    Failed = 0,
    Rebuilt = 1,
    Refitted = 2,
    Reused = 3,
};

/* Deterministic binary SAH-free BVH for small immutable frame snapshots.
 * Storage is retained across frames. A stable identity sequence with changed
 * vertex positions takes the bottom-up refit path; unchanged geometry reuses
 * all nodes without rebuilding. */
class TriangleBvh {
public:
    TriangleBvh() = default;
    TriangleBvh(const TriangleBvh&) = delete;
    TriangleBvh& operator=(const TriangleBvh&) = delete;
    TriangleBvh(TriangleBvh&&) = default;
    TriangleBvh& operator=(TriangleBvh&&) = default;

    static size_t requiredStorageBytesFor(size_t triangle_count) noexcept;
    size_t storageBytes() const noexcept;
    size_t triangleCount() const noexcept { return triangles_.size(); }
    size_t nodeCount() const noexcept { return nodes_.size(); }
    uint64_t rebuildCount() const noexcept { return rebuild_count_; }
    uint64_t refitCount() const noexcept { return refit_count_; }
    uint64_t reuseCount() const noexcept { return reuse_count_; }

    bool reserveForTriangles(size_t triangle_count) noexcept;
    UpdateResult update(const Triangle* triangles, size_t triangle_count) noexcept;
    bool occluded(const Ray& ray, bool& output,
                  QueryStats* stats = nullptr) const noexcept;

    static bool bruteForceOccluded(const Triangle* triangles,
                                   size_t triangle_count, const Ray& ray,
                                   bool& output,
                                   QueryStats* stats = nullptr) noexcept;

private:
    struct Bounds {
        double minimum[3];
        double maximum[3];
    };

    struct Node {
        Bounds bounds;
        uint32_t left;
        uint32_t right;
        uint32_t first;
        uint32_t count;
    };

    bool validInput(const Triangle* triangles,
                    size_t triangle_count) const noexcept;
    bool sameTopology(const Triangle* triangles,
                      size_t triangle_count) const noexcept;
    bool samePositions(const Triangle* triangles,
                       size_t triangle_count) const noexcept;
    bool build() noexcept;
    uint32_t buildNode(uint32_t first, uint32_t count) noexcept;
    void refit() noexcept;
    Bounds triangleBounds(const Triangle& triangle) const noexcept;
    static bool validRay(const Ray& ray) noexcept;
    static bool intersectBounds(const Bounds& bounds, const Ray& ray,
                                double maximum_distance) noexcept;
    static bool intersectTriangle(const Triangle& triangle, const Ray& ray,
                                  bool& hit) noexcept;

    std::vector<Triangle> triangles_;
    std::vector<uint32_t> ordered_indices_;
    std::vector<Node> nodes_;
    uint64_t rebuild_count_ = 0;
    uint64_t refit_count_ = 0;
    uint64_t reuse_count_ = 0;
};

}  // namespace voodka::render::shadows

#endif
