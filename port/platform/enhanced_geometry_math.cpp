// Pure enhanced geometry calculations shared by preparation and raster setup.
#include "enhanced_geometry_math.h"

#include "../core/engine/render_state.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace voodka::enhanced::geometry {

double clipPlaneDistance(const ClipVertex& vertex, unsigned plane) {
    switch (plane) {
    case 0: return vertex.depth - kNearDepth;
    case 1: return kFarDepth - vertex.depth;
    case 2:
        return vertex.x + (kProjectionXCenter / kProjectionFocal) *
                              vertex.depth;
    case 3:
        return ((VK_RENDER_WIDTH - kProjectionXCenter) / kProjectionFocal) *
                   vertex.depth - vertex.x;
    case 4:
        return vertex.y + (kProjectionYCenter / kProjectionFocal) *
                              vertex.depth;
    case 5:
        return ((VK_RENDER_HEIGHT - kProjectionYCenter) / kProjectionFocal) *
                   vertex.depth - vertex.y;
    default:
        return std::numeric_limits<double>::quiet_NaN();
    }
}

double clipPlaneDistance(const ClipVertex& vertex, unsigned plane,
                         const ProjectionParameters& projection) {
    if (projection.focalX == kProjectionFocal &&
        projection.focalY == kProjectionFocal &&
        projection.centerX == kProjectionXCenter &&
        projection.centerY == kProjectionYCenter &&
        projection.nearDepth == kNearDepth &&
        projection.farDepth == kFarDepth)
        return clipPlaneDistance(vertex, plane);
    switch (plane) {
    case 0: return vertex.depth - projection.nearDepth;
    case 1: return projection.farDepth - vertex.depth;
    case 2: return projection.centerX * vertex.depth +
                   projection.focalX * vertex.x;
    case 3:
        return (VK_RENDER_WIDTH - projection.centerX) * vertex.depth -
               projection.focalX * vertex.x;
    case 4: return projection.centerY * vertex.depth +
                   projection.focalY * vertex.y;
    case 5:
        return (VK_RENDER_HEIGHT - projection.centerY) * vertex.depth -
               projection.focalY * vertex.y;
    default:
        return std::numeric_limits<double>::quiet_NaN();
    }
}

uint32_t clipOutcode(const ClipVertex& vertex) {
    static constexpr ProjectionParameters kDefaultProjection{};
    return clipOutcode(vertex, kDefaultProjection);
}

uint32_t clipOutcode(const ClipVertex& vertex,
                     const ProjectionParameters& projection) {
    uint32_t outcode = 0;
    for (unsigned plane = 0; plane < kClipPlaneCount; ++plane) {
        if (clipPlaneDistance(vertex, plane, projection) < 0.0)
            outcode |= 1u << plane;
    }
    return outcode;
}

ClipVertex interpolateClipVertex(const ClipVertex& a, const ClipVertex& b,
                                 double t) {
    return {
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.depth + (b.depth - a.depth) * t,
        a.u + (b.u - a.u) * t,
        a.v + (b.v - a.v) * t,
        a.u1 + (b.u1 - a.u1) * t,
        a.v1 + (b.v1 - a.v1) * t,
    };
}

bool clipPolygonAgainstPlane(const ClipVertex* input, size_t inputCount,
                             ClipVertex* output, size_t& outputCount,
                             unsigned plane) {
    static constexpr ProjectionParameters kDefaultProjection{};
    return clipPolygonAgainstPlane(input, inputCount, output, outputCount,
                                   plane, kDefaultProjection);
}

bool clipPolygonAgainstPlane(const ClipVertex* input, size_t inputCount,
                             ClipVertex* output, size_t& outputCount,
                             unsigned plane,
                             const ProjectionParameters& projection) {
    outputCount = 0;
    if (plane >= kClipPlaneCount || inputCount > kClipVertexCapacity ||
        (inputCount != 0 && (!input || !output)))
        return false;
    if (inputCount == 0) return true;

    ClipVertex previous = input[inputCount - 1];
    double previousDistance =
        clipPlaneDistance(previous, plane, projection);
    bool previousInside = previousDistance >= 0.0;
    for (size_t i = 0; i < inputCount; ++i) {
        const ClipVertex current = input[i];
        const double currentDistance =
            clipPlaneDistance(current, plane, projection);
        const bool currentInside = currentDistance >= 0.0;
        if (currentInside != previousInside) {
            const double denominator = previousDistance - currentDistance;
            if (denominator == 0.0 ||
                outputCount >= kMaximumClipOutputVertices)
                return false;
            const double t = previousDistance / denominator;
            output[outputCount++] = interpolateClipVertex(previous, current, t);
        }
        if (currentInside) {
            if (outputCount >= kMaximumClipOutputVertices) return false;
            output[outputCount++] = current;
        }
        previous = current;
        previousDistance = currentDistance;
        previousInside = currentInside;
    }
    return true;
}

bool projectClipVertex(const ClipVertex& input, uint32_t rasterScale,
                       ScreenVertex& output) {
    static constexpr ProjectionParameters kDefaultProjection{};
    return projectClipVertex(input, kDefaultProjection, rasterScale, output);
}

bool projectClipVertex(const ClipVertex& input,
                       const ProjectionParameters& projection,
                       uint32_t rasterScale, ScreenVertex& output) {
    if (rasterScale == 0 || rasterScale > 4 ||
        !(input.depth > 0.0) || !std::isfinite(input.depth) ||
        !std::isfinite(input.x) || !std::isfinite(input.y) ||
        !std::isfinite(input.u) || !std::isfinite(input.v) ||
        !std::isfinite(input.u1) || !std::isfinite(input.v1))
        return false;

    const double inverseDepth = 1.0 / input.depth;
    const double screenX =
        (projection.centerX + projection.focalX * input.x * inverseDepth) *
        rasterScale;
    const double screenY =
        (projection.centerY + projection.focalY * input.y * inverseDepth) *
        rasterScale;
    const double fixedX = screenX * 256.0;
    const double fixedY = screenY * 256.0;
    if (!std::isfinite(inverseDepth) || !std::isfinite(fixedX) ||
        !std::isfinite(fixedY) ||
        fixedX < std::numeric_limits<int32_t>::min() ||
        fixedX > std::numeric_limits<int32_t>::max() ||
        fixedY < std::numeric_limits<int32_t>::min() ||
        fixedY > std::numeric_limits<int32_t>::max())
        return false;

    output.x = static_cast<int32_t>(std::llround(fixedX));
    output.y = static_cast<int32_t>(std::llround(fixedY));
    output.invDepth = inverseDepth;
    output.uOverDepth = input.u * inverseDepth;
    output.vOverDepth = input.v * inverseDepth;
    output.u1OverDepth = input.u1 * inverseDepth;
    output.v1OverDepth = input.v1 * inverseDepth;
    return std::isfinite(output.uOverDepth) &&
           std::isfinite(output.vOverDepth) &&
           std::isfinite(output.u1OverDepth) &&
           std::isfinite(output.v1OverDepth);
}

int64_t edgeFunction(const ScreenVertex& a, const ScreenVertex& b,
                     int64_t px, int64_t py) {
    const int64_t dx = static_cast<int64_t>(b.x) - a.x;
    const int64_t dy = static_cast<int64_t>(b.y) - a.y;
    return dx * (py - a.y) - dy * (px - a.x);
}

bool isTopLeftEdge(const ScreenVertex& a, const ScreenVertex& b) {
    const int64_t dx = static_cast<int64_t>(b.x) - a.x;
    const int64_t dy = static_cast<int64_t>(b.y) - a.y;
    return dy < 0 || (dy == 0 && dx > 0);
}

bool areTriangleCoordinatesSafeForEdgeMath(const ScreenVertex* vertices) {
    if (!vertices) return false;
    for (size_t i = 0; i < 3; ++i) {
        if (vertices[i].x < -kMaximumSafeTriangleCoordinate ||
            vertices[i].x > kMaximumSafeTriangleCoordinate ||
            vertices[i].y < -kMaximumSafeTriangleCoordinate ||
            vertices[i].y > kMaximumSafeTriangleCoordinate)
            return false;
    }
    return true;
}

int64_t preparedEdgeAtFixedPoint(const ScreenVertex vertices[3],
                                 const TriangleRasterSetup& setup,
                                 size_t edgeIndex, int64_t px, int64_t py) {
    static constexpr size_t kEdgeStartVertex[3] = {1, 2, 0};
    if (!vertices || edgeIndex >= 3) return 0;
    const ScreenVertex& start = vertices[kEdgeStartVertex[edgeIndex]];
    const int64_t coefficientX = setup.edgeStepX[edgeIndex] / 256;
    const int64_t coefficientY = setup.edgeStepY[edgeIndex] / 256;
    return coefficientY * (py - start.y) +
           coefficientX * (px - start.x);
}

TriangleSampleRectClass classifyTriangleSampleRect(
    const ScreenVertex vertices[3], const TriangleRasterSetup& setup,
    int64_t minX, int64_t minY, int64_t maxX, int64_t maxY) {
    constexpr int64_t kMaximumSampleCoordinate = 1ll << 20;
    if (!vertices || setup.area <= 0 || minX > maxX || minY > maxY ||
        minX < -kMaximumSampleCoordinate ||
        minY < -kMaximumSampleCoordinate ||
        maxX > kMaximumSampleCoordinate ||
        maxY > kMaximumSampleCoordinate ||
        !areTriangleCoordinatesSafeForEdgeMath(vertices))
        return TriangleSampleRectClass::Invalid;

    static constexpr size_t kEdgeStartVertex[3] = {1, 2, 0};
    bool allEdgesContainRect = true;
    for (size_t edge = 0; edge < 3; ++edge) {
        const ScreenVertex& start = vertices[kEdgeStartVertex[edge]];
        const int64_t coefficientX = setup.edgeStepX[edge] / 256;
        const int64_t coefficientY = setup.edgeStepY[edge] / 256;
        const int64_t x0 = minX - start.x;
        const int64_t x1 = maxX - start.x;
        const int64_t y0 = minY - start.y;
        const int64_t y1 = maxY - start.y;
        const int64_t edgeValues[4]{
            coefficientY * y0 + coefficientX * x0,
            coefficientY * y0 + coefficientX * x1,
            coefficientY * y1 + coefficientX * x0,
            coefficientY * y1 + coefficientX * x1,
        };
        const auto limits = std::minmax_element(edgeValues, edgeValues + 4);
        const bool includesZero =
            (setup.topLeftMask & (1u << edge)) != 0;
        if (*limits.second < 0 ||
            (*limits.second == 0 && !includesZero))
            return TriangleSampleRectClass::Outside;
        if (*limits.first < 0 ||
            (*limits.first == 0 && !includesZero))
            allEdgesContainRect = false;
    }
    return allEdgesContainRect
        ? TriangleSampleRectClass::Inside
        : TriangleSampleRectClass::Intersecting;
}

void initializeTriangleRasterSetup(TriangleRasterSetup& setup,
                                   const ScreenVertex vertices[3],
                                   int64_t positiveArea, bool coverageGrid,
                                   uint32_t textureWidth,
                                   uint32_t textureHeight) {
    static constexpr size_t kEdgeStartVertex[3] = {1, 2, 0};
    static constexpr size_t kEdgeEndVertex[3] = {2, 0, 1};
    if (!vertices || positiveArea <= 0) {
        setup = {};
        return;
    }

    setup = {};
    setup.area = positiveArea;
    setup.inverseArea = 1.0 / static_cast<double>(positiveArea);
    const ScreenVertex& v0 = vertices[0];
    const ScreenVertex& v1 = vertices[1];
    const ScreenVertex& v2 = vertices[2];
    for (size_t i = 0; i < 3; ++i) {
        const ScreenVertex& a = vertices[kEdgeStartVertex[i]];
        const ScreenVertex& b = vertices[kEdgeEndVertex[i]];
        const int64_t dx = static_cast<int64_t>(b.x) - a.x;
        const int64_t dy = static_cast<int64_t>(b.y) - a.y;
        setup.edgeStepX[i] = -dy * 256;
        setup.edgeStepY[i] = dx * 256;
        if (isTopLeftEdge(a, b))
            setup.topLeftMask |= static_cast<uint8_t>(1u << i);
    }

    const double stepX0 = static_cast<double>(setup.edgeStepX[0]);
    const double stepX1 = static_cast<double>(setup.edgeStepX[1]);
    const double stepX2 = static_cast<double>(setup.edgeStepX[2]);
    const double stepY0 = static_cast<double>(setup.edgeStepY[0]);
    const double stepY1 = static_cast<double>(setup.edgeStepY[1]);
    const double stepY2 = static_cast<double>(setup.edgeStepY[2]);
    TriangleAttributePlaneGradients& gradients = setup.attributeGradients;
    if (coverageGrid) {
        gradients.reciprocalDepthDx =
            (stepX0 * v0.invDepth + stepX1 * v1.invDepth +
             stepX2 * v2.invDepth) * setup.inverseArea;
        gradients.reciprocalDepthDy =
            (stepY0 * v0.invDepth + stepY1 * v1.invDepth +
             stepY2 * v2.invDepth) * setup.inverseArea;
        gradients.uOverDepthDx =
            (stepX0 * v0.uOverDepth + stepX1 * v1.uOverDepth +
             stepX2 * v2.uOverDepth) * setup.inverseArea;
        gradients.uOverDepthDy =
            (stepY0 * v0.uOverDepth + stepY1 * v1.uOverDepth +
             stepY2 * v2.uOverDepth) * setup.inverseArea;
        gradients.vOverDepthDx =
            (stepX0 * v0.vOverDepth + stepX1 * v1.vOverDepth +
             stepX2 * v2.vOverDepth) * setup.inverseArea;
        gradients.vOverDepthDy =
            (stepY0 * v0.vOverDepth + stepY1 * v1.vOverDepth +
             stepY2 * v2.vOverDepth) * setup.inverseArea;
        gradients.u1OverDepthDx =
            (stepX0 * v0.u1OverDepth + stepX1 * v1.u1OverDepth +
             stepX2 * v2.u1OverDepth) * setup.inverseArea;
        gradients.u1OverDepthDy =
            (stepY0 * v0.u1OverDepth + stepY1 * v1.u1OverDepth +
             stepY2 * v2.u1OverDepth) * setup.inverseArea;
        gradients.v1OverDepthDx =
            (stepX0 * v0.v1OverDepth + stepX1 * v1.v1OverDepth +
             stepX2 * v2.v1OverDepth) * setup.inverseArea;
        gradients.v1OverDepthDy =
            (stepY0 * v0.v1OverDepth + stepY1 * v1.v1OverDepth +
             stepY2 * v2.v1OverDepth) * setup.inverseArea;
    } else {
        const double dw0dx = stepX0 * setup.inverseArea;
        const double dw1dx = stepX1 * setup.inverseArea;
        const double dw2dx = stepX2 * setup.inverseArea;
        const double dw0dy = stepY0 * setup.inverseArea;
        const double dw1dy = stepY1 * setup.inverseArea;
        const double dw2dy = stepY2 * setup.inverseArea;
        gradients.reciprocalDepthDx = dw0dx * v0.invDepth +
                                      dw1dx * v1.invDepth +
                                      dw2dx * v2.invDepth;
        gradients.reciprocalDepthDy = dw0dy * v0.invDepth +
                                      dw1dy * v1.invDepth +
                                      dw2dy * v2.invDepth;
        gradients.uOverDepthDx = dw0dx * v0.uOverDepth +
                                 dw1dx * v1.uOverDepth +
                                 dw2dx * v2.uOverDepth;
        gradients.uOverDepthDy = dw0dy * v0.uOverDepth +
                                 dw1dy * v1.uOverDepth +
                                 dw2dy * v2.uOverDepth;
        gradients.vOverDepthDx = dw0dx * v0.vOverDepth +
                                 dw1dx * v1.vOverDepth +
                                 dw2dx * v2.vOverDepth;
        gradients.vOverDepthDy = dw0dy * v0.vOverDepth +
                                 dw1dy * v1.vOverDepth +
                                 dw2dy * v2.vOverDepth;
        gradients.u1OverDepthDx = dw0dx * v0.u1OverDepth +
                                  dw1dx * v1.u1OverDepth +
                                  dw2dx * v2.u1OverDepth;
        gradients.u1OverDepthDy = dw0dy * v0.u1OverDepth +
                                  dw1dy * v1.u1OverDepth +
                                  dw2dy * v2.u1OverDepth;
        gradients.v1OverDepthDx = dw0dx * v0.v1OverDepth +
                                  dw1dx * v1.v1OverDepth +
                                  dw2dx * v2.v1OverDepth;
        gradients.v1OverDepthDy = dw0dy * v0.v1OverDepth +
                                  dw1dy * v1.v1OverDepth +
                                  dw2dy * v2.v1OverDepth;
    }
    setup.inverseTextureWidth = textureWidth != 0
        ? 1.0 / textureWidth : 0.0;
    setup.inverseTextureHeight = textureHeight != 0
        ? 1.0 / textureHeight : 0.0;
}

}  // namespace voodka::enhanced::geometry
