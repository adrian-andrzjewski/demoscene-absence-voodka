#include "enhanced_shadow_map.h"

#include "../engine/core/render/geometry_pipeline.h"
#include "../engine/core/render/lighting_math.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace {

namespace geometry = voodka::engine::render;
namespace lighting = voodka::render::lighting;
using voodka::engine::render::ScreenVertex;
using voodka::engine::render::TriangleRasterSetup;
using LightingTriangle = VoodkaEnhancedLightingTriangleV1;

constexpr int64_t kShadowSubpixelScale = 256;
constexpr size_t kClipVertexCapacity = geometry::kClipVertexCapacity;
constexpr size_t kShadowClipPlaneCount = 6;

struct Vec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

struct ClipVertex {
    Vec3 world{};
};

struct ProjectedVertex {
    ScreenVertex screen{};
    double metric_depth = 0.0;
};

double dot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 subtract(Vec3 a, Vec3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3 scale(Vec3 value, double scalar) {
    return {value.x * scalar, value.y * scalar, value.z * scalar};
}

Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x};
}

bool normalize(Vec3 input, Vec3& output) {
    const double lengthSquared = dot(input, input);
    if (!(lengthSquared > 0.0) || !std::isfinite(lengthSquared))
        return false;
    const double inverseLength = 1.0 / std::sqrt(lengthSquared);
    output = scale(input, inverseLength);
    return std::isfinite(output.x) && std::isfinite(output.y) &&
           std::isfinite(output.z);
}

Vec3 readPosition(const VoodkaEnhancedLightingVertexV1& vertex) {
    return {vertex.position_world_m[0], vertex.position_world_m[1],
            vertex.position_world_m[2]};
}

Vec3 readLightVector(const float value[3]) {
    return {value[0], value[1], value[2]};
}

const LightingTriangle& triangleAt(const void* triangleData,
                                   size_t triangleStride, size_t index) {
    const auto* bytes = static_cast<const uint8_t*>(triangleData);
    return *reinterpret_cast<const LightingTriangle*>(
        bytes + triangleStride * index);
}

bool makeBasis(const VoodkaEnhancedLightingLightV1& light,
               voodka::enhanced::shadows::View& view) {
    Vec3 forward{};
    if (!normalize(readLightVector(light.direction_world), forward))
        return false;
    const Vec3 referenceUp = std::abs(forward.y) > 0.99
        ? Vec3{1.0, 0.0, 0.0}
        : Vec3{0.0, 1.0, 0.0};
    Vec3 right{};
    if (!normalize(cross(referenceUp, forward), right)) return false;
    const Vec3 up = cross(forward, right);
    view.right[0] = right.x;
    view.right[1] = right.y;
    view.right[2] = right.z;
    view.up[0] = up.x;
    view.up[1] = up.y;
    view.up[2] = up.z;
    view.forward[0] = forward.x;
    view.forward[1] = forward.y;
    view.forward[2] = forward.z;
    return true;
}

Vec3 right(const voodka::enhanced::shadows::View& view) {
    return {view.right[0], view.right[1], view.right[2]};
}

Vec3 up(const voodka::enhanced::shadows::View& view) {
    return {view.up[0], view.up[1], view.up[2]};
}

Vec3 forward(const voodka::enhanced::shadows::View& view) {
    return {view.forward[0], view.forward[1], view.forward[2]};
}

Vec3 lightPosition(const voodka::enhanced::shadows::View& view) {
    return {view.position[0], view.position[1], view.position[2]};
}

bool prepareView(const void* triangleData, size_t triangleStride,
                 size_t triangleCount,
                 const VoodkaEnhancedLightingLightV1& light,
                 const VoodkaEnhancedShadowSettingsV1& settings,
                 voodka::enhanced::shadows::View& view) {
    view = {};
    view.projection_type = light.type;
    view.width = settings.map_width;
    view.height = settings.map_height;
    view.aspect = static_cast<double>(settings.map_width) /
                  static_cast<double>(settings.map_height);
    if (triangleCount == 0) return true;

    const bool directional =
        light.type == VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL;
    const bool spot = light.type == VK_ENHANCED_LIGHTING_LIGHT_SPOT;
    if ((!directional && !spot) || (spot &&
        (!(light.outer_cone_cos > 0.0f) ||
         !(light.outer_cone_cos < 1.0f))))
        return false;
    if (!makeBasis(light, view)) return false;
    if (spot) {
        const Vec3 position = readLightVector(light.position_world_m);
        view.position[0] = position.x;
        view.position[1] = position.y;
        view.position[2] = position.z;
        const double cosine = light.outer_cone_cos;
        view.tangent_half_vertical_fov =
            std::sqrt(std::max(0.0, 1.0 - cosine * cosine)) / cosine;
        if (!(view.tangent_half_vertical_fov > 0.0) ||
            !std::isfinite(view.tangent_half_vertical_fov))
            return false;
        view.texel_width_scale = 2.0 * view.tangent_half_vertical_fov *
            view.aspect / view.width;
        view.texel_height_scale = 2.0 * view.tangent_half_vertical_fov /
                                  view.height;
        double maximumDepth = -std::numeric_limits<double>::infinity();
        const Vec3 fwd = forward(view);
        for (size_t triangle = 0; triangle < triangleCount; ++triangle) {
            for (const auto& vertex :
                 triangleAt(triangleData, triangleStride, triangle).vertex) {
                const double depth =
                    dot(subtract(readPosition(vertex), position), fwd);
                maximumDepth = std::max(maximumDepth, depth);
            }
        }
        view.near_depth = settings.spot_near_m;
        if (light.range_m > 0.0f) {
            if (!(light.range_m > settings.spot_near_m)) return false;
            view.far_depth = light.range_m;
        } else {
            view.far_depth = std::max(
                maximumDepth + settings.directional_padding_m,
                view.near_depth + settings.directional_padding_m);
        }
        if (!(view.far_depth > view.near_depth) ||
            !std::isfinite(view.far_depth))
            return false;
        view.valid = true;
        return true;
    }

    double minimumX = std::numeric_limits<double>::infinity();
    double maximumX = -std::numeric_limits<double>::infinity();
    double minimumY = std::numeric_limits<double>::infinity();
    double maximumY = -std::numeric_limits<double>::infinity();
    double minimumDepth = std::numeric_limits<double>::infinity();
    double maximumDepth = -std::numeric_limits<double>::infinity();
    const Vec3 rightAxis = right(view);
    const Vec3 upAxis = up(view);
    const Vec3 forwardAxis = forward(view);
    for (size_t triangle = 0; triangle < triangleCount; ++triangle) {
        for (const auto& vertex :
             triangleAt(triangleData, triangleStride, triangle).vertex) {
            const Vec3 position = readPosition(vertex);
            minimumX = std::min(minimumX, dot(position, rightAxis));
            maximumX = std::max(maximumX, dot(position, rightAxis));
            minimumY = std::min(minimumY, dot(position, upAxis));
            maximumY = std::max(maximumY, dot(position, upAxis));
            minimumDepth = std::min(minimumDepth,
                                    dot(position, forwardAxis));
            maximumDepth = std::max(maximumDepth,
                                    dot(position, forwardAxis));
        }
    }
    const double padding = settings.directional_padding_m;
    view.minimum_x = minimumX - padding;
    view.maximum_x = maximumX + padding;
    view.minimum_y = minimumY - padding;
    view.maximum_y = maximumY + padding;
    view.near_depth = minimumDepth - padding;
    view.far_depth = maximumDepth + padding;
    view.valid = std::isfinite(view.minimum_x) &&
        std::isfinite(view.maximum_x) &&
        std::isfinite(view.minimum_y) &&
        std::isfinite(view.maximum_y) &&
        std::isfinite(view.near_depth) && std::isfinite(view.far_depth) &&
        view.maximum_x > view.minimum_x &&
        view.maximum_y > view.minimum_y && view.far_depth > view.near_depth;
    if (view.valid) {
        view.texel_width_scale =
            (view.maximum_x - view.minimum_x) / view.width;
        view.texel_height_scale =
            (view.maximum_y - view.minimum_y) / view.height;
    }
    return view.valid;
}

double planeDistance(Vec3 world,
                     const voodka::enhanced::shadows::View& view,
                     size_t plane) {
    const Vec3 fwd = forward(view);
    if (view.projection_type == VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL) {
        const double x = dot(world, right(view));
        const double y = dot(world, up(view));
        const double depth = dot(world, fwd);
        switch (plane) {
            case 0: return x - view.minimum_x;
            case 1: return view.maximum_x - x;
            case 2: return y - view.minimum_y;
            case 3: return view.maximum_y - y;
            case 4: return depth - view.near_depth;
            default: return view.far_depth - depth;
        }
    }
    const Vec3 delta = subtract(world, lightPosition(view));
    const double x = dot(delta, right(view));
    const double y = dot(delta, up(view));
    const double depth = dot(delta, fwd);
    const double halfWidth = view.tangent_half_vertical_fov *
                             view.aspect * depth;
    const double halfHeight = view.tangent_half_vertical_fov * depth;
    switch (plane) {
        case 0: return x + halfWidth;
        case 1: return halfWidth - x;
        case 2: return y + halfHeight;
        case 3: return halfHeight - y;
        case 4: return depth - view.near_depth;
        default: return view.far_depth - depth;
    }
}

ClipVertex interpolate(const ClipVertex& a, const ClipVertex& b,
                       double amount) {
    const Vec3 delta = subtract(b.world, a.world);
    return {Vec3{a.world.x + delta.x * amount,
                 a.world.y + delta.y * amount,
                 a.world.z + delta.z * amount}};
}

bool clipTriangle(const VoodkaEnhancedLightingTriangleV1& triangle,
                  const voodka::enhanced::shadows::View& view,
                  std::array<ClipVertex, kClipVertexCapacity>& first,
                  std::array<ClipVertex, kClipVertexCapacity>& second,
                  ClipVertex*& output, size_t& outputCount,
                  bool& clipped) {
    first[0].world = readPosition(triangle.vertex[0]);
    first[1].world = readPosition(triangle.vertex[1]);
    first[2].world = readPosition(triangle.vertex[2]);
    ClipVertex* input = first.data();
    ClipVertex* next = second.data();
    size_t count = 3;
    clipped = false;
    for (size_t plane = 0; plane < kShadowClipPlaneCount; ++plane) {
        size_t nextCount = 0;
        const ClipVertex& last = input[count - 1u];
        double lastDistance = planeDistance(last.world, view, plane);
        bool lastInside = lastDistance >= 0.0;
        for (size_t i = 0; i < count; ++i) {
            const ClipVertex& current = input[i];
            const double currentDistance =
                planeDistance(current.world, view, plane);
            const bool currentInside = currentDistance >= 0.0;
            if (lastInside != currentInside) {
                if (nextCount >= kClipVertexCapacity) return false;
                const double denominator = lastDistance - currentDistance;
                if (denominator == 0.0 || !std::isfinite(denominator))
                    return false;
                const double amount = std::clamp(
                    lastDistance / denominator, 0.0, 1.0);
                next[nextCount++] = interpolate(last, current, amount);
                clipped = true;
            }
            if (currentInside) {
                if (nextCount >= kClipVertexCapacity) return false;
                next[nextCount++] = current;
            } else {
                clipped = true;
            }
            lastDistance = currentDistance;
            lastInside = currentInside;
        }
        count = nextCount;
        std::swap(input, next);
        if (count < 3) {
            output = input;
            outputCount = count;
            return true;
        }
    }
    output = input;
    outputCount = count;
    return true;
}

bool projectVertex(Vec3 world,
                   const voodka::enhanced::shadows::View& view,
                   ProjectedVertex& output) {
    double normalizedX = 0.0;
    double normalizedY = 0.0;
    if (view.projection_type == VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL) {
        const double x = dot(world, right(view));
        const double y = dot(world, up(view));
        output.metric_depth = dot(world, forward(view)) - view.near_depth;
        normalizedX = (x - view.minimum_x) /
                      (view.maximum_x - view.minimum_x);
        normalizedY = (y - view.minimum_y) /
                      (view.maximum_y - view.minimum_y);
        output.screen.invDepth = 1.0;
    } else {
        const Vec3 delta = subtract(world, lightPosition(view));
        const double depth = dot(delta, forward(view));
        if (!(depth > 0.0)) return false;
        const double x = dot(delta, right(view));
        const double y = dot(delta, up(view));
        output.metric_depth = depth;
        normalizedX = 0.5 + 0.5 * x /
            (depth * view.tangent_half_vertical_fov * view.aspect);
        normalizedY = 0.5 + 0.5 * y /
            (depth * view.tangent_half_vertical_fov);
        output.screen.invDepth = 1.0 / depth;
    }
    const double screenX = normalizedX * view.width;
    const double screenY = (1.0 - normalizedY) * view.height;
    const double fixedX = screenX * kShadowSubpixelScale;
    const double fixedY = screenY * kShadowSubpixelScale;
    if (!std::isfinite(fixedX) || !std::isfinite(fixedY) ||
        !std::isfinite(output.metric_depth) ||
        fixedX < -geometry::kMaximumSafeTriangleCoordinate ||
        fixedX > geometry::kMaximumSafeTriangleCoordinate ||
        fixedY < -geometry::kMaximumSafeTriangleCoordinate ||
        fixedY > geometry::kMaximumSafeTriangleCoordinate)
        return false;
    output.screen.x = static_cast<int32_t>(std::llround(fixedX));
    output.screen.y = static_cast<int32_t>(std::llround(fixedY));
    return output.metric_depth >= 0.0 &&
           std::isfinite(output.screen.invDepth) &&
           output.screen.invDepth > 0.0;
}

bool covered(const TriangleRasterSetup& setup, int64_t edge0,
             int64_t edge1, int64_t edge2) {
    const int64_t edges[3]{edge0, edge1, edge2};
    for (size_t i = 0; i < 3; ++i) {
        if (edges[i] < 0 ||
            (edges[i] == 0 && (setup.topLeftMask & (1u << i)) == 0))
            return false;
    }
    return true;
}

bool rasterizeTriangle(const ProjectedVertex input[3],
                       const voodka::enhanced::shadows::View& view,
                       float* depth, voodka::enhanced::shadows::BuildStats& stats) {
    ProjectedVertex vertices[3]{input[0], input[1], input[2]};
    int64_t area = geometry::edgeFunction(
        vertices[0].screen, vertices[1].screen,
        vertices[2].screen.x, vertices[2].screen.y);
    if (area == 0) return true;
    if (area < 0) {
        std::swap(vertices[1], vertices[2]);
        area = -area;
    }
    const ScreenVertex screenVertices[3]{vertices[0].screen,
                                         vertices[1].screen,
                                         vertices[2].screen};
    TriangleRasterSetup setup{};
    geometry::initializeTriangleRasterSetup(
        setup, screenVertices, area, false, 0, 0);
    if (setup.area <= 0) return false;

    const int64_t minimumFixedX = std::min({
        static_cast<int64_t>(vertices[0].screen.x),
        static_cast<int64_t>(vertices[1].screen.x),
        static_cast<int64_t>(vertices[2].screen.x)});
    const int64_t maximumFixedX = std::max({
        static_cast<int64_t>(vertices[0].screen.x),
        static_cast<int64_t>(vertices[1].screen.x),
        static_cast<int64_t>(vertices[2].screen.x)});
    const int64_t minimumFixedY = std::min({
        static_cast<int64_t>(vertices[0].screen.y),
        static_cast<int64_t>(vertices[1].screen.y),
        static_cast<int64_t>(vertices[2].screen.y)});
    const int64_t maximumFixedY = std::max({
        static_cast<int64_t>(vertices[0].screen.y),
        static_cast<int64_t>(vertices[1].screen.y),
        static_cast<int64_t>(vertices[2].screen.y)});
    const int minimumX = static_cast<int>(std::max<int64_t>(
        0, minimumFixedX / kShadowSubpixelScale - 1));
    const int maximumX = static_cast<int>(std::min<int64_t>(
        static_cast<int64_t>(view.width) - 1,
        maximumFixedX / kShadowSubpixelScale));
    const int minimumY = static_cast<int>(std::max<int64_t>(
        0, minimumFixedY / kShadowSubpixelScale - 1));
    const int maximumY = static_cast<int>(std::min<int64_t>(
        static_cast<int64_t>(view.height) - 1,
        maximumFixedY / kShadowSubpixelScale));
    if (minimumX > maximumX || minimumY > maximumY) return true;
    ++stats.rasterized_triangles;
    const double inverseArea = setup.inverseArea;
    const int64_t firstX = static_cast<int64_t>(minimumX) *
                           kShadowSubpixelScale +
                           kShadowSubpixelScale / 2;
    const int64_t edgeStepX[3]{setup.edgeStepX[0], setup.edgeStepX[1],
                               setup.edgeStepX[2]};
    for (int y = minimumY; y <= maximumY; ++y) {
        const int64_t sampleY = static_cast<int64_t>(y) *
                                kShadowSubpixelScale +
                                kShadowSubpixelScale / 2;
        int64_t edges[3]{
            geometry::preparedEdgeAtFixedPoint(
                screenVertices, setup, 0, firstX, sampleY),
            geometry::preparedEdgeAtFixedPoint(
                screenVertices, setup, 1, firstX, sampleY),
            geometry::preparedEdgeAtFixedPoint(
                screenVertices, setup, 2, firstX, sampleY)};
        for (int x = minimumX; x <= maximumX; ++x) {
            if (covered(setup, edges[0], edges[1], edges[2])) {
                const double weight[3]{edges[0] * inverseArea,
                                       edges[1] * inverseArea,
                                       edges[2] * inverseArea};
                double metricDepth = 0.0;
                if (view.projection_type ==
                    VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL) {
                    metricDepth = weight[0] * vertices[0].metric_depth +
                                  weight[1] * vertices[1].metric_depth +
                                  weight[2] * vertices[2].metric_depth;
                } else {
                    const double reciprocalDepth =
                        weight[0] * vertices[0].screen.invDepth +
                        weight[1] * vertices[1].screen.invDepth +
                        weight[2] * vertices[2].screen.invDepth;
                    if (!(reciprocalDepth > 0.0) ||
                        !std::isfinite(reciprocalDepth))
                        return false;
                    metricDepth = 1.0 / reciprocalDepth;
                }
                if (!std::isfinite(metricDepth) || metricDepth < 0.0)
                    return false;
                const size_t pixel = static_cast<size_t>(y) * view.width +
                                     static_cast<uint32_t>(x);
                const float depthValue = static_cast<float>(metricDepth);
                if (depthValue < depth[pixel]) {
                    depth[pixel] = depthValue;
                    ++stats.depth_writes;
                }
            }
            for (size_t edge = 0; edge < 3; ++edge)
                edges[edge] += edgeStepX[edge];
        }
    }
    return true;
}

bool initializeDirectionalCascadeView(
    const VoodkaEnhancedLightingLightV1& light,
    const VoodkaEnhancedShadowSettingsV2& settings,
    const voodka::enhanced::shadows::DirectionalCascadeFit& fit,
    voodka::enhanced::shadows::View& view) {
    using voodka::enhanced::shadows::View;
    view = {};
    if (light.type != VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL ||
        !std::isfinite(fit.tangent_half_horizontal_fov) ||
        !std::isfinite(fit.tangent_half_vertical_fov) ||
        !std::isfinite(fit.receiver_near_depth_m) ||
        !std::isfinite(fit.receiver_far_depth_m) ||
        !(fit.tangent_half_horizontal_fov > 0.0) ||
        !(fit.tangent_half_vertical_fov > 0.0) ||
        !(fit.receiver_near_depth_m > 0.0) ||
        !(fit.receiver_far_depth_m > fit.receiver_near_depth_m))
        return false;
    view.projection_type = light.type;
    view.width = settings.map_width;
    view.height = settings.map_height;
    view.aspect = static_cast<double>(settings.map_width) /
                  static_cast<double>(settings.map_height);
    view.receiver_near_depth = fit.receiver_near_depth_m;
    view.receiver_far_depth = fit.receiver_far_depth_m;
    if (!makeBasis(light, view)) return false;

    const Vec3 cameraPosition{
        fit.camera_position_world_m[0], fit.camera_position_world_m[1],
        fit.camera_position_world_m[2]};
    if (!std::isfinite(cameraPosition.x) ||
        !std::isfinite(cameraPosition.y) ||
        !std::isfinite(cameraPosition.z))
        return false;
    const double tangentRadius = std::sqrt(
        1.0 + fit.tangent_half_horizontal_fov *
                  fit.tangent_half_horizontal_fov +
              fit.tangent_half_vertical_fov *
                  fit.tangent_half_vertical_fov);
    const double halfExtent = fit.receiver_far_depth_m * tangentRadius +
                              settings.directional_padding_m;
    if (!(halfExtent > 0.0) || !std::isfinite(halfExtent)) return false;
    const double texelWidth = 2.0 * halfExtent / view.width;
    const double texelHeight = 2.0 * halfExtent / view.height;
    const Vec3 rightAxis = right(view);
    const Vec3 upAxis = up(view);
    const double centerX = dot(cameraPosition, rightAxis);
    const double centerY = dot(cameraPosition, upAxis);
    const double snappedCenterX = std::round(centerX / texelWidth) * texelWidth;
    const double snappedCenterY = std::round(centerY / texelHeight) * texelHeight;
    view.minimum_x = snappedCenterX - halfExtent;
    view.maximum_x = snappedCenterX + halfExtent;
    view.minimum_y = snappedCenterY - halfExtent;
    view.maximum_y = snappedCenterY + halfExtent;
    view.texel_width_scale = texelWidth;
    view.texel_height_scale = texelHeight;
    return std::isfinite(view.minimum_x) &&
        std::isfinite(view.maximum_x) && std::isfinite(view.minimum_y) &&
        std::isfinite(view.maximum_y);
}

bool prepareDirectionalCascadeView(
    const void* triangleData, size_t triangleStride, size_t triangleCount,
    const VoodkaEnhancedLightingLightV1& light,
    const VoodkaEnhancedShadowSettingsV2& settings,
    const voodka::enhanced::shadows::DirectionalCascadeFit& fit,
    voodka::enhanced::shadows::View& view) {
    if (!initializeDirectionalCascadeView(light, settings, fit, view))
        return false;
    if (triangleCount == 0) return true;
    double minimumDepth = std::numeric_limits<double>::infinity();
    double maximumDepth = -std::numeric_limits<double>::infinity();
    const Vec3 forwardAxis = forward(view);
    for (size_t triangle = 0; triangle < triangleCount; ++triangle) {
        for (const auto& vertex :
             triangleAt(triangleData, triangleStride, triangle).vertex) {
            const double depth = dot(readPosition(vertex), forwardAxis);
            minimumDepth = std::min(minimumDepth, depth);
            maximumDepth = std::max(maximumDepth, depth);
        }
    }
    const double padding = settings.directional_padding_m;
    view.near_depth = minimumDepth - padding;
    view.far_depth = maximumDepth + padding;
    view.valid = std::isfinite(view.minimum_x) &&
        std::isfinite(view.maximum_x) && std::isfinite(view.minimum_y) &&
        std::isfinite(view.maximum_y) && std::isfinite(view.near_depth) &&
        std::isfinite(view.far_depth) && view.maximum_x > view.minimum_x &&
        view.maximum_y > view.minimum_y && view.far_depth > view.near_depth;
    return view.valid;
}

bool rasterizeMap(const void* triangleData, size_t triangleStride,
                  size_t triangleCount,
                  const voodka::enhanced::shadows::View& view,
                  float* depth,
                  voodka::enhanced::shadows::BuildStats& stats) {
    stats.source_triangles = triangleCount;
    if (triangleCount == 0 || !view.valid) return true;
    for (size_t triangleIndex = 0; triangleIndex < triangleCount;
         ++triangleIndex) {
        std::array<ClipVertex, kClipVertexCapacity> first{};
        std::array<ClipVertex, kClipVertexCapacity> second{};
        ClipVertex* polygon = nullptr;
        size_t polygonCount = 0;
        bool clipped = false;
        if (!clipTriangle(triangleAt(triangleData, triangleStride,
                                     triangleIndex),
                          view, first, second, polygon, polygonCount,
                          clipped))
            return false;
        if (clipped) ++stats.clipped_triangles;
        if (polygonCount < 3) continue;
        std::array<ProjectedVertex, kClipVertexCapacity> projected{};
        for (size_t vertex = 0; vertex < polygonCount; ++vertex)
            if (!projectVertex(polygon[vertex].world, view,
                               projected[vertex]))
                return false;
        for (size_t fan = 1; fan + 1 < polygonCount; ++fan) {
            const ProjectedVertex triangle[3]{
                projected[0], projected[fan], projected[fan + 1u]};
            if (!rasterizeTriangle(
                    triangle, view, depth, stats))
                return false;
        }
    }
    return true;
}

bool sampleViewVisibility(
    const voodka::enhanced::shadows::View& view, const float* depth,
    size_t depthCount, const double worldPosition[3],
    const double receiverNormal[3], double constantBiasMeters,
    double slopeBiasScale, double maximumBiasMeters,
    uint32_t pcfRadiusTexels, double& visibility,
    voodka::enhanced::shadows::QueryStats* queryStats) noexcept {
    using voodka::enhanced::shadows::QueryStats;
    visibility = 1.0;
    if (!view.valid) return true;
    const size_t required = static_cast<size_t>(view.width) * view.height;
    if (!depth || view.width == 0 || view.height == 0 ||
        required / view.width != view.height || depthCount < required ||
        pcfRadiusTexels > 1)
        return false;

    const Vec3 world{worldPosition[0], worldPosition[1], worldPosition[2]};
    double x = 0.0;
    double y = 0.0;
    double receiverDepth = 0.0;
    if (view.projection_type == VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL) {
        x = dot(world, right(view));
        y = dot(world, up(view));
        receiverDepth = dot(world, forward(view)) - view.near_depth;
        if (receiverDepth < 0.0 || receiverDepth >
                view.far_depth - view.near_depth ||
            x < view.minimum_x || x > view.maximum_x ||
            y < view.minimum_y || y > view.maximum_y)
            return true;
        x = (x - view.minimum_x) /
            (view.maximum_x - view.minimum_x) * view.width;
        y = (1.0 - (y - view.minimum_y) /
            (view.maximum_y - view.minimum_y)) * view.height;
    } else if (view.projection_type == VK_ENHANCED_LIGHTING_LIGHT_SPOT) {
        const Vec3 delta = subtract(world, lightPosition(view));
        const double depthValue = dot(delta, forward(view));
        receiverDepth = depthValue;
        if (!(depthValue >= view.near_depth &&
              depthValue <= view.far_depth))
            return true;
        const double lightX = dot(delta, right(view));
        const double lightY = dot(delta, up(view));
        const double halfWidth = depthValue *
            view.tangent_half_vertical_fov * view.aspect;
        const double halfHeight = depthValue *
            view.tangent_half_vertical_fov;
        if (!(halfWidth > 0.0) || !(halfHeight > 0.0)) return true;
        x = (0.5 + 0.5 * lightX / halfWidth) * view.width;
        y = (0.5 - 0.5 * lightY / halfHeight) * view.height;
    } else {
        return false;
    }
    if (!std::isfinite(x) || !std::isfinite(y) ||
        !std::isfinite(receiverDepth) || x < 0.0 || y < 0.0 ||
        x >= view.width || y >= view.height)
        return true;

    const Vec3 normal{receiverNormal[0], receiverNormal[1],
                      receiverNormal[2]};
    const Vec3 rightAxis = right(view);
    const Vec3 upAxis = up(view);
    const Vec3 forwardAxis = forward(view);
    const double depthTexelScale =
        view.projection_type == VK_ENHANCED_LIGHTING_LIGHT_DIRECTIONAL
            ? 1.0 : receiverDepth;
    const double texelWidthMeters =
        view.texel_width_scale * depthTexelScale;
    const double texelHeightMeters =
        view.texel_height_scale * depthTexelScale;
    if (!(texelWidthMeters > 0.0) || !(texelHeightMeters > 0.0) ||
        !std::isfinite(texelWidthMeters) ||
        !std::isfinite(texelHeightMeters))
        return false;

    const double depthGradientDenominator = dot(normal, forwardAxis);
    double slopeBiasMeters = maximumBiasMeters;
    if (std::abs(depthGradientDenominator) >
        std::numeric_limits<double>::epsilon()) {
        const double depthPerLightX =
            std::abs(dot(normal, rightAxis) / depthGradientDenominator);
        const double depthPerLightY =
            std::abs(dot(normal, upAxis) / depthGradientDenominator);
        const double receiverFootprintTexels =
            0.5 + static_cast<double>(pcfRadiusTexels);
        const double filterFootprintDepthError = receiverFootprintTexels *
            (depthPerLightX * texelWidthMeters +
             depthPerLightY * texelHeightMeters);
        const double scaledSlopeBias =
            slopeBiasScale * filterFootprintDepthError;
        if (!std::isfinite(scaledSlopeBias))
            slopeBiasMeters = maximumBiasMeters;
        else
            slopeBiasMeters = std::min(maximumBiasMeters, scaledSlopeBias);
    }
    const double biasMeters = std::min(
        maximumBiasMeters, constantBiasMeters + slopeBiasMeters);
    const int sampleX = static_cast<int>(std::floor(x));
    const int sampleY = static_cast<int>(std::floor(y));
    const int radius = static_cast<int>(pcfRadiusTexels);
    const uint32_t diameter = pcfRadiusTexels * 2u + 1u;
    const uint64_t tapCount = static_cast<uint64_t>(diameter) * diameter;
    uint64_t visibleTaps = 0;
    for (int offsetY = -radius; offsetY <= radius; ++offsetY) {
        for (int offsetX = -radius; offsetX <= radius; ++offsetX) {
            const int tapX = sampleX + offsetX;
            const int tapY = sampleY + offsetY;
            bool casterValid = false;
            float casterDepth = std::numeric_limits<float>::infinity();
            if (tapX >= 0 && tapY >= 0 &&
                tapX < static_cast<int>(view.width) &&
                tapY < static_cast<int>(view.height)) {
                casterDepth = depth[static_cast<size_t>(tapY) * view.width +
                                    static_cast<uint32_t>(tapX)];
                casterValid = std::isfinite(casterDepth);
            }
            bool tapVisible = true;
            if (lighting::compareShadowDepth(
                    receiverDepth, casterDepth, casterValid, biasMeters,
                    tapVisible) != lighting::MathResult::Success)
                return false;
            visibleTaps += tapVisible ? 1u : 0u;
        }
    }
    visibility = static_cast<double>(visibleTaps) /
                 static_cast<double>(tapCount);
    if (queryStats) queryStats->pcf_taps += tapCount;
    return std::isfinite(visibility);
}

}  // namespace

namespace voodka::enhanced::shadows {

bool buildMap(const void* triangleData, size_t triangleStride,
              size_t triangleCount,
              const VoodkaEnhancedLightingLightV1& light,
              const VoodkaEnhancedShadowSettingsV1& settings,
              float* depth, size_t depthCount, View& view,
              BuildStats& stats) noexcept {
    stats = {};
    view = {};
    if ((!triangleData && triangleCount != 0) ||
        (triangleCount != 0 && triangleStride < sizeof(LightingTriangle)) ||
        !depth ||
        settings.map_width == 0 || settings.map_height == 0 ||
        static_cast<size_t>(settings.map_width) >
            std::numeric_limits<size_t>::max() / settings.map_height ||
        depthCount < static_cast<size_t>(settings.map_width) *
                         settings.map_height)
        return false;
    const size_t mapSamples = static_cast<size_t>(settings.map_width) *
                              settings.map_height;
    std::fill(depth, depth + mapSamples,
              std::numeric_limits<float>::infinity());
    stats.source_triangles = triangleCount;
    view.width = settings.map_width;
    view.height = settings.map_height;
    view.projection_type = light.type;
    if (!prepareView(triangleData, triangleStride, triangleCount, light,
                     settings, view))
        return false;
    return rasterizeMap(triangleData, triangleStride, triangleCount, view,
                        depth, stats);
}

double practicalCascadeSplit(double nearDepth, double farDepth,
                             double normalizedIndex,
                             double lambda) noexcept {
    if (!std::isfinite(nearDepth) || !std::isfinite(farDepth) ||
        !std::isfinite(normalizedIndex) || !std::isfinite(lambda) ||
        !(nearDepth > 0.0) || !(farDepth > nearDepth) ||
        normalizedIndex < 0.0 || normalizedIndex > 1.0 ||
        lambda < 0.0 || lambda > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    const double logarithmic = nearDepth * std::pow(
        farDepth / nearDepth, normalizedIndex);
    const double uniform = nearDepth + (farDepth - nearDepth) *
                                         normalizedIndex;
    return lambda * logarithmic + (1.0 - lambda) * uniform;
}

bool directionalCascadeFitMatches(
    const View& cachedView,
    const VoodkaEnhancedLightingLightV1& light,
    const VoodkaEnhancedShadowSettingsV2& settings,
    const DirectionalCascadeFit& fit) noexcept {
    View candidate{};
    if (!initializeDirectionalCascadeView(light, settings, fit, candidate))
        return false;
    return cachedView.width == candidate.width &&
           cachedView.height == candidate.height &&
           cachedView.minimum_x == candidate.minimum_x &&
           cachedView.maximum_x == candidate.maximum_x &&
           cachedView.minimum_y == candidate.minimum_y &&
           cachedView.maximum_y == candidate.maximum_y &&
           cachedView.texel_width_scale == candidate.texel_width_scale &&
           cachedView.texel_height_scale == candidate.texel_height_scale &&
           cachedView.receiver_near_depth ==
               candidate.receiver_near_depth &&
           cachedView.receiver_far_depth == candidate.receiver_far_depth;
}

bool buildDirectionalCascadeMap(
    const void* triangleData, size_t triangleStride, size_t triangleCount,
    const VoodkaEnhancedLightingLightV1& light,
    const VoodkaEnhancedShadowSettingsV2& settings,
    const DirectionalCascadeFit& fit, float* depth, size_t depthCount,
    View& view, BuildStats& stats) noexcept {
    stats = {};
    view = {};
    if ((!triangleData && triangleCount != 0) ||
        (triangleCount != 0 && triangleStride < sizeof(LightingTriangle)) ||
        vk_enhanced_lighting_validate_shadow_settings_v2(&settings) !=
            VK_ENHANCED_LIGHTING_VALID ||
        !depth || settings.map_width == 0 || settings.map_height == 0 ||
        static_cast<size_t>(settings.map_width) >
            std::numeric_limits<size_t>::max() / settings.map_height)
        return false;
    const size_t mapSamples = static_cast<size_t>(settings.map_width) *
                              settings.map_height;
    if (depthCount < mapSamples) return false;
    std::fill(depth, depth + mapSamples,
              std::numeric_limits<float>::infinity());
    if (!prepareDirectionalCascadeView(
            triangleData, triangleStride, triangleCount, light, settings,
            fit, view))
        return false;
    return rasterizeMap(triangleData, triangleStride, triangleCount, view,
                        depth, stats);
}

bool sampleVisible(const View& view, const float* depth, size_t depthCount,
                   const double worldPosition[3],
                   const double receiverNormal[3],
                   double constantBiasMeters, double slopeBiasScale,
                   double maximumBiasMeters, bool& visible) noexcept {
    visible = true;
    if (!worldPosition || !std::isfinite(worldPosition[0]) ||
        !std::isfinite(worldPosition[1]) ||
        !std::isfinite(worldPosition[2]) ||
        !receiverNormal || !std::isfinite(receiverNormal[0]) ||
        !std::isfinite(receiverNormal[1]) ||
        !std::isfinite(receiverNormal[2]) ||
        !std::isfinite(constantBiasMeters) ||
        !std::isfinite(slopeBiasScale) ||
        !std::isfinite(maximumBiasMeters) || constantBiasMeters < 0.0 ||
        slopeBiasScale < 0.0 || maximumBiasMeters < constantBiasMeters)
        return false;
    double visibility = 1.0;
    if (!sampleViewVisibility(view, depth, depthCount, worldPosition,
                              receiverNormal, constantBiasMeters,
                              slopeBiasScale, maximumBiasMeters, 0,
                              visibility, nullptr))
        return false;
    visible = visibility >= 1.0;
    return true;
}

bool sampleVisibility(const View* views, size_t viewCount,
                      const float* depth, size_t depthCount,
                      const double worldPosition[3],
                      const double receiverNormal[3],
                      double receiverViewDepthMeters,
                      double constantBiasMeters, double slopeBiasScale,
                      double maximumBiasMeters, uint32_t pcfRadiusTexels,
                      double cascadeOverlapFraction, double& visibility,
                      QueryStats* queryStats) noexcept {
    visibility = 1.0;
    if (queryStats) *queryStats = {};
    if (!views || viewCount == 0 || viewCount > 4 || !depth ||
        !worldPosition || !receiverNormal ||
        !std::isfinite(worldPosition[0]) ||
        !std::isfinite(worldPosition[1]) ||
        !std::isfinite(worldPosition[2]) ||
        !std::isfinite(receiverNormal[0]) ||
        !std::isfinite(receiverNormal[1]) ||
        !std::isfinite(receiverNormal[2]) ||
        !std::isfinite(receiverViewDepthMeters) ||
        !std::isfinite(constantBiasMeters) ||
        !std::isfinite(slopeBiasScale) ||
        !std::isfinite(maximumBiasMeters) ||
        !std::isfinite(cascadeOverlapFraction) ||
        constantBiasMeters < 0.0 || slopeBiasScale < 0.0 ||
        maximumBiasMeters < constantBiasMeters || pcfRadiusTexels > 1 ||
        cascadeOverlapFraction < 0.0 || cascadeOverlapFraction > 0.25)
        return false;
    const size_t width = views[0].width;
    const size_t height = views[0].height;
    if (width == 0 || height == 0 ||
        width > std::numeric_limits<size_t>::max() / height)
        return false;
    const size_t mapSamples = width * height;
    if (viewCount > std::numeric_limits<size_t>::max() / mapSamples ||
        depthCount < mapSamples * viewCount)
        return false;
    for (size_t index = 0; index < viewCount; ++index)
        if (views[index].width != width || views[index].height != height)
            return false;

    if (viewCount == 1) {
        return sampleViewVisibility(
            views[0], depth, depthCount, worldPosition, receiverNormal,
            constantBiasMeters, slopeBiasScale, maximumBiasMeters,
            pcfRadiusTexels, visibility, queryStats);
    }
    if (receiverViewDepthMeters < views[0].receiver_near_depth ||
        receiverViewDepthMeters > views[viewCount - 1].receiver_far_depth)
        return true;

    for (size_t boundaryIndex = 0; boundaryIndex + 1 < viewCount;
         ++boundaryIndex) {
        const double boundary = views[boundaryIndex].receiver_far_depth;
        const double previousWidth = boundary -
            views[boundaryIndex].receiver_near_depth;
        const double nextWidth = views[boundaryIndex + 1].receiver_far_depth -
            views[boundaryIndex + 1].receiver_near_depth;
        const double blendWidth = cascadeOverlapFraction *
                                  std::min(previousWidth, nextWidth);
        if (!(blendWidth > 0.0)) continue;
        const double blendStart = boundary - 0.5 * blendWidth;
        const double blendEnd = boundary + 0.5 * blendWidth;
        if (receiverViewDepthMeters < blendStart ||
            receiverViewDepthMeters > blendEnd)
            continue;
        const size_t nextMapOffset = (boundaryIndex + 1) * mapSamples;
        double firstVisibility = 1.0;
        double nextVisibility = 1.0;
        QueryStats firstStats{};
        QueryStats nextStats{};
        if (!sampleViewVisibility(
                views[boundaryIndex], depth + boundaryIndex * mapSamples,
                depthCount - boundaryIndex * mapSamples, worldPosition,
                receiverNormal, constantBiasMeters, slopeBiasScale,
                maximumBiasMeters, pcfRadiusTexels, firstVisibility,
                &firstStats) ||
            !sampleViewVisibility(
                views[boundaryIndex + 1], depth + nextMapOffset,
                depthCount - nextMapOffset, worldPosition, receiverNormal,
                constantBiasMeters, slopeBiasScale, maximumBiasMeters,
                pcfRadiusTexels, nextVisibility, &nextStats))
            return false;
        const double blend = std::clamp(
            (receiverViewDepthMeters - blendStart) / blendWidth, 0.0, 1.0);
        visibility = firstVisibility * (1.0 - blend) +
                     nextVisibility * blend;
        if (queryStats) {
            queryStats->pcf_taps = firstStats.pcf_taps + nextStats.pcf_taps;
            queryStats->cascade_blends = 1;
        }
        return true;
    }

    size_t selected = viewCount - 1;
    for (size_t index = 0; index < viewCount; ++index) {
        if (receiverViewDepthMeters <= views[index].receiver_far_depth) {
            selected = index;
            break;
        }
    }
    const size_t mapOffset = selected * mapSamples;
    return sampleViewVisibility(
        views[selected], depth + mapOffset, depthCount - mapOffset,
        worldPosition, receiverNormal, constantBiasMeters, slopeBiasScale,
        maximumBiasMeters, pcfRadiusTexels, visibility, queryStats);
}

}  // namespace voodka::enhanced::shadows
