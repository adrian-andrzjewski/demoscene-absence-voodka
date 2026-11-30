#include "triangle_bvh.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace voodka::render::shadows {
namespace {

constexpr uint32_t kLeafTriangleCount = 4;
constexpr uint32_t kInvalidNode = std::numeric_limits<uint32_t>::max();
constexpr size_t kMaximumTriangleCount =
    static_cast<size_t>(std::numeric_limits<uint32_t>::max()) / 2u;

double component(const Vec3d& value, size_t axis) noexcept {
    return axis == 0 ? value.x : axis == 1 ? value.y : value.z;
}

bool finite(const Vec3d& value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y) &&
           std::isfinite(value.z);
}

void includePoint(double bounds[3][2], const Vec3d& point) noexcept {
    for (size_t axis = 0; axis < 3; ++axis) {
        const double value = component(point, axis);
        bounds[axis][0] = std::min(bounds[axis][0], value);
        bounds[axis][1] = std::max(bounds[axis][1], value);
    }
}

void includeBounds(double destination[3][2],
                   const double sourceMinimum[3],
                   const double sourceMaximum[3]) noexcept {
    for (size_t axis = 0; axis < 3; ++axis) {
        destination[axis][0] =
            std::min(destination[axis][0], sourceMinimum[axis]);
        destination[axis][1] =
            std::max(destination[axis][1], sourceMaximum[axis]);
    }
}

bool positionsEqual(const Triangle& a, const Triangle& b) noexcept {
    for (size_t vertex = 0; vertex < 3; ++vertex) {
        if (a.vertex[vertex].x != b.vertex[vertex].x ||
            a.vertex[vertex].y != b.vertex[vertex].y ||
            a.vertex[vertex].z != b.vertex[vertex].z)
            return false;
    }
    return true;
}

bool addBytes(size_t& total, size_t count, size_t elementBytes) noexcept {
    if (count > std::numeric_limits<size_t>::max() / elementBytes)
        return false;
    const size_t bytes = count * elementBytes;
    if (total > std::numeric_limits<size_t>::max() - bytes) return false;
    total += bytes;
    return true;
}

}  // namespace

size_t TriangleBvh::requiredStorageBytesFor(
    size_t triangle_count) noexcept {
    if (triangle_count > kMaximumTriangleCount ||
        triangle_count > std::numeric_limits<size_t>::max() / 2u)
        return std::numeric_limits<size_t>::max();
    size_t total = 0;
    if (!addBytes(total, triangle_count, sizeof(Triangle)) ||
        !addBytes(total, triangle_count, sizeof(uint32_t)) ||
        !addBytes(total, triangle_count * 2u, sizeof(Node)))
        return std::numeric_limits<size_t>::max();
    return total;
}

size_t TriangleBvh::storageBytes() const noexcept {
    size_t total = 0;
    if (!addBytes(total, triangles_.capacity(), sizeof(Triangle)) ||
        !addBytes(total, ordered_indices_.capacity(), sizeof(uint32_t)) ||
        !addBytes(total, nodes_.capacity(), sizeof(Node)))
        return std::numeric_limits<size_t>::max();
    return total;
}

bool TriangleBvh::reserveForTriangles(size_t triangle_count) noexcept {
    if (triangle_count > kMaximumTriangleCount ||
        triangle_count > std::numeric_limits<size_t>::max() / 2u)
        return false;
    try {
        if (triangles_.capacity() < triangle_count)
            triangles_.reserve(triangle_count);
        if (ordered_indices_.capacity() < triangle_count)
            ordered_indices_.reserve(triangle_count);
        const size_t maximumNodes = triangle_count * 2u;
        if (nodes_.capacity() < maximumNodes)
            nodes_.reserve(maximumNodes);
    } catch (...) {
        return false;
    }
    return true;
}

bool TriangleBvh::validInput(const Triangle* triangles,
                             size_t triangle_count) const noexcept {
    if ((!triangles && triangle_count != 0) ||
        triangle_count > kMaximumTriangleCount)
        return false;
    for (size_t index = 0; index < triangle_count; ++index) {
        const Triangle& triangle = triangles[index];
        if (triangle.instance_id == 0 || triangle.primitive_id == 0 ||
            static_cast<uint32_t>(triangle.cull_mode) >
                static_cast<uint32_t>(TriangleCullMode::Front))
            return false;
        for (const Vec3d& vertex : triangle.vertex)
            if (!finite(vertex)) return false;
    }
    return true;
}

bool TriangleBvh::sameTopology(const Triangle* triangles,
                               size_t triangle_count) const noexcept {
    if (triangle_count != triangles_.size()) return false;
    for (size_t index = 0; index < triangle_count; ++index) {
        if (triangles[index].instance_id != triangles_[index].instance_id ||
            triangles[index].primitive_id != triangles_[index].primitive_id ||
            triangles[index].cull_mode != triangles_[index].cull_mode)
            return false;
    }
    return true;
}

bool TriangleBvh::samePositions(const Triangle* triangles,
                                size_t triangle_count) const noexcept {
    if (triangle_count != triangles_.size()) return false;
    for (size_t index = 0; index < triangle_count; ++index)
        if (!positionsEqual(triangles[index], triangles_[index])) return false;
    return true;
}

UpdateResult TriangleBvh::update(const Triangle* triangles,
                                 size_t triangle_count) noexcept {
    if (!validInput(triangles, triangle_count)) return UpdateResult::Failed;
    if (triangle_count == 0) {
        if (triangles_.empty() && nodes_.empty()) {
            ++reuse_count_;
            return UpdateResult::Reused;
        }
        triangles_.clear();
        ordered_indices_.clear();
        nodes_.clear();
        ++rebuild_count_;
        return UpdateResult::Rebuilt;
    }
    if (!reserveForTriangles(triangle_count)) return UpdateResult::Failed;
    const bool compatibleTopology = sameTopology(triangles, triangle_count);
    if (compatibleTopology && !nodes_.empty() &&
        samePositions(triangles, triangle_count)) {
        ++reuse_count_;
        return UpdateResult::Reused;
    }
    triangles_.resize(triangle_count);
    std::copy_n(triangles, triangle_count, triangles_.begin());
    if (compatibleTopology && !nodes_.empty()) {
        refit();
        ++refit_count_;
        return UpdateResult::Refitted;
    }
    if (!build()) return UpdateResult::Failed;
    ++rebuild_count_;
    return UpdateResult::Rebuilt;
}

TriangleBvh::Bounds TriangleBvh::triangleBounds(
    const Triangle& triangle) const noexcept {
    Bounds bounds{};
    for (size_t axis = 0; axis < 3; ++axis) {
        bounds.minimum[axis] = std::numeric_limits<double>::infinity();
        bounds.maximum[axis] = -std::numeric_limits<double>::infinity();
    }
    for (const Vec3d& vertex : triangle.vertex)
        for (size_t axis = 0; axis < 3; ++axis) {
            const double value = component(vertex, axis);
            bounds.minimum[axis] = std::min(bounds.minimum[axis], value);
            bounds.maximum[axis] = std::max(bounds.maximum[axis], value);
        }
    return bounds;
}

bool TriangleBvh::build() noexcept {
    try {
        ordered_indices_.resize(triangles_.size());
        std::iota(ordered_indices_.begin(), ordered_indices_.end(), 0u);
        nodes_.clear();
        if (!triangles_.empty())
            buildNode(0, static_cast<uint32_t>(triangles_.size()));
    } catch (...) {
        nodes_.clear();
        ordered_indices_.clear();
        return false;
    }
    return true;
}

uint32_t TriangleBvh::buildNode(uint32_t first, uint32_t count) noexcept {
    const uint32_t nodeIndex = static_cast<uint32_t>(nodes_.size());
    nodes_.push_back({});
    Node& initialNode = nodes_[nodeIndex];
    double bounds[3][2]{};
    double centroidBounds[3][2]{};
    for (size_t axis = 0; axis < 3; ++axis) {
        bounds[axis][0] = std::numeric_limits<double>::infinity();
        bounds[axis][1] = -std::numeric_limits<double>::infinity();
        centroidBounds[axis][0] = std::numeric_limits<double>::infinity();
        centroidBounds[axis][1] = -std::numeric_limits<double>::infinity();
    }
    for (uint32_t offset = 0; offset < count; ++offset) {
        const Triangle& triangle = triangles_[ordered_indices_[first + offset]];
        const Bounds triangleBox = triangleBounds(triangle);
        for (size_t axis = 0; axis < 3; ++axis) {
            bounds[axis][0] = std::min(bounds[axis][0],
                                       triangleBox.minimum[axis]);
            bounds[axis][1] = std::max(bounds[axis][1],
                                       triangleBox.maximum[axis]);
            const double center = triangleBox.minimum[axis] +
                (triangleBox.maximum[axis] - triangleBox.minimum[axis]) * 0.5;
            centroidBounds[axis][0] =
                std::min(centroidBounds[axis][0], center);
            centroidBounds[axis][1] =
                std::max(centroidBounds[axis][1], center);
        }
    }
    for (size_t axis = 0; axis < 3; ++axis) {
        initialNode.bounds.minimum[axis] = bounds[axis][0];
        initialNode.bounds.maximum[axis] = bounds[axis][1];
    }
    initialNode.left = kInvalidNode;
    initialNode.right = kInvalidNode;
    initialNode.first = first;
    initialNode.count = count;
    if (count <= kLeafTriangleCount) return nodeIndex;

    size_t splitAxis = 0;
    double splitExtent = centroidBounds[0][1] - centroidBounds[0][0];
    for (size_t axis = 1; axis < 3; ++axis) {
        const double extent = centroidBounds[axis][1] - centroidBounds[axis][0];
        if (extent > splitExtent) {
            splitAxis = axis;
            splitExtent = extent;
        }
    }
    const auto centerAt = [this, splitAxis](uint32_t index) {
        const Bounds bounds = triangleBounds(triangles_[index]);
        return bounds.minimum[splitAxis] +
            (bounds.maximum[splitAxis] - bounds.minimum[splitAxis]) * 0.5;
    };
    const auto lessIndex = [&centerAt, this](uint32_t left, uint32_t right) {
        const double leftCenter = centerAt(left);
        const double rightCenter = centerAt(right);
        if (leftCenter != rightCenter) return leftCenter < rightCenter;
        const Triangle& a = triangles_[left];
        const Triangle& b = triangles_[right];
        if (a.instance_id != b.instance_id)
            return a.instance_id < b.instance_id;
        if (a.primitive_id != b.primitive_id)
            return a.primitive_id < b.primitive_id;
        return left < right;
    };
    std::sort(ordered_indices_.begin() + first,
              ordered_indices_.begin() + first + count, lessIndex);
    const uint32_t leftCount = count / 2u;
    const uint32_t left = buildNode(first, leftCount);
    const uint32_t right = buildNode(first + leftCount, count - leftCount);
    nodes_[nodeIndex].left = left;
    nodes_[nodeIndex].right = right;
    nodes_[nodeIndex].count = 0;
    return nodeIndex;
}

void TriangleBvh::refit() noexcept {
    for (size_t reverse = nodes_.size(); reverse != 0; --reverse) {
        Node& node = nodes_[reverse - 1u];
        double bounds[3][2]{};
        for (size_t axis = 0; axis < 3; ++axis) {
            bounds[axis][0] = std::numeric_limits<double>::infinity();
            bounds[axis][1] = -std::numeric_limits<double>::infinity();
        }
        if (node.count != 0) {
            for (uint32_t offset = 0; offset < node.count; ++offset) {
                const Triangle& triangle =
                    triangles_[ordered_indices_[node.first + offset]];
                for (const Vec3d& vertex : triangle.vertex)
                    includePoint(bounds, vertex);
            }
        } else {
            const Node& left = nodes_[node.left];
            const Node& right = nodes_[node.right];
            includeBounds(bounds, left.bounds.minimum, left.bounds.maximum);
            includeBounds(bounds, right.bounds.minimum, right.bounds.maximum);
        }
        for (size_t axis = 0; axis < 3; ++axis) {
            node.bounds.minimum[axis] = bounds[axis][0];
            node.bounds.maximum[axis] = bounds[axis][1];
        }
    }
}

bool TriangleBvh::validRay(const Ray& ray) noexcept {
    return finite(ray.origin) && finite(ray.direction) &&
           std::isfinite(ray.t_min) && !std::isnan(ray.t_max) &&
           ray.t_min >= 0.0 && ray.t_max > ray.t_min &&
           (ray.direction.x != 0.0 || ray.direction.y != 0.0 ||
            ray.direction.z != 0.0);
}

bool TriangleBvh::intersectBounds(const Bounds& bounds, const Ray& ray,
                                  double maximum_distance) noexcept {
    double nearDistance = ray.t_min;
    double farDistance = std::min(ray.t_max, maximum_distance);
    for (size_t axis = 0; axis < 3; ++axis) {
        const double origin = component(ray.origin, axis);
        const double direction = component(ray.direction, axis);
        if (direction == 0.0) {
            if (origin < bounds.minimum[axis] ||
                origin > bounds.maximum[axis])
                return false;
            continue;
        }
        const double inverseDirection = 1.0 / direction;
        double first = (bounds.minimum[axis] - origin) * inverseDirection;
        double second = (bounds.maximum[axis] - origin) * inverseDirection;
        if (first > second) std::swap(first, second);
        nearDistance = std::max(nearDistance, first);
        farDistance = std::min(farDistance, second);
        if (farDistance < nearDistance || nearDistance >= maximum_distance)
            return false;
    }
    return farDistance >= nearDistance && nearDistance < maximum_distance;
}

bool TriangleBvh::intersectTriangle(const Triangle& triangle,
                                    const Ray& ray, bool& hit) noexcept {
    hit = false;
    const Vec3d edge1{
        triangle.vertex[1].x - triangle.vertex[0].x,
        triangle.vertex[1].y - triangle.vertex[0].y,
        triangle.vertex[1].z - triangle.vertex[0].z};
    const Vec3d edge2{
        triangle.vertex[2].x - triangle.vertex[0].x,
        triangle.vertex[2].y - triangle.vertex[0].y,
        triangle.vertex[2].z - triangle.vertex[0].z};
    const Vec3d normal{
        edge1.y * edge2.z - edge1.z * edge2.y,
        edge1.z * edge2.x - edge1.x * edge2.z,
        edge1.x * edge2.y - edge1.y * edge2.x};
    const double facing = normal.x * ray.direction.x +
                          normal.y * ray.direction.y +
                          normal.z * ray.direction.z;
    if ((triangle.cull_mode == TriangleCullMode::Back && facing >= 0.0) ||
        (triangle.cull_mode == TriangleCullMode::Front && facing <= 0.0))
        return true;

    size_t kz = 0;
    if (std::abs(ray.direction.y) > std::abs(ray.direction.x)) kz = 1;
    if (std::abs(ray.direction.z) > std::abs(component(ray.direction, kz)))
        kz = 2;
    const double dominantDirection = component(ray.direction, kz);
    if (dominantDirection == 0.0) return true;
    size_t kx = (kz + 1u) % 3u;
    size_t ky = (kx + 1u) % 3u;
    if (dominantDirection < 0.0) std::swap(kx, ky);

    const double shearX = component(ray.direction, kx) / dominantDirection;
    const double shearY = component(ray.direction, ky) / dominantDirection;
    const double inverseDominant = 1.0 / dominantDirection;
    double projected[3][3]{};
    for (size_t vertex = 0; vertex < 3; ++vertex) {
        const Vec3d translated{
            triangle.vertex[vertex].x - ray.origin.x,
            triangle.vertex[vertex].y - ray.origin.y,
            triangle.vertex[vertex].z - ray.origin.z};
        const double z = component(translated, kz);
        projected[vertex][0] =
            component(translated, kx) - shearX * z;
        projected[vertex][1] =
            component(translated, ky) - shearY * z;
        projected[vertex][2] = z * inverseDominant;
    }
    const double edge0 = projected[1][0] * projected[2][1] -
                         projected[1][1] * projected[2][0];
    const double edge1Value = projected[2][0] * projected[0][1] -
                              projected[2][1] * projected[0][0];
    const double edge2Value = projected[0][0] * projected[1][1] -
                              projected[0][1] * projected[1][0];
    const bool hasNegative = edge0 < 0.0 || edge1Value < 0.0 ||
                             edge2Value < 0.0;
    const bool hasPositive = edge0 > 0.0 || edge1Value > 0.0 ||
                             edge2Value > 0.0;
    if (hasNegative && hasPositive) return true;
    const double determinant = edge0 + edge1Value + edge2Value;
    if (determinant == 0.0) return true;
    const double distance =
        (edge0 * projected[0][2] + edge1Value * projected[1][2] +
         edge2Value * projected[2][2]) / determinant;
    if (!std::isfinite(distance) || distance < ray.t_min ||
        distance >= ray.t_max)
        return true;
    hit = true;
    return true;
}

bool TriangleBvh::occluded(const Ray& ray, bool& output,
                           QueryStats* stats) const noexcept {
    output = false;
    if (stats) *stats = {};
    if (!validRay(ray)) return false;
    if (nodes_.empty()) return true;
    uint32_t pending[64]{};
    size_t pendingCount = 1;
    pending[0] = 0;
    while (pendingCount != 0) {
        const Node& node = nodes_[pending[--pendingCount]];
        if (stats) ++stats->node_tests;
        if (!intersectBounds(node.bounds, ray, ray.t_max)) continue;
        if (node.count == 0) {
            if (pendingCount + 2u > sizeof(pending) / sizeof(pending[0]))
                return false;
            pending[pendingCount++] = node.right;
            pending[pendingCount++] = node.left;
            continue;
        }
        for (uint32_t offset = 0; offset < node.count; ++offset) {
            if (stats) ++stats->triangle_tests;
            bool hit = false;
            if (!intersectTriangle(
                    triangles_[ordered_indices_[node.first + offset]], ray,
                    hit))
                return false;
            if (hit) {
                output = true;
                return true;
            }
        }
    }
    return true;
}

bool TriangleBvh::bruteForceOccluded(const Triangle* triangles,
                                     size_t triangle_count, const Ray& ray,
                                     bool& output,
                                     QueryStats* stats) noexcept {
    output = false;
    if (stats) *stats = {};
    if ((!triangles && triangle_count != 0) || !validRay(ray) ||
        triangle_count > kMaximumTriangleCount)
        return false;
    for (size_t index = 0; index < triangle_count; ++index) {
        if (stats) ++stats->triangle_tests;
        bool hit = false;
        if (!intersectTriangle(triangles[index], ray, hit)) return false;
        if (hit) {
            output = true;
            return true;
        }
    }
    return true;
}

}  // namespace voodka::render::shadows
