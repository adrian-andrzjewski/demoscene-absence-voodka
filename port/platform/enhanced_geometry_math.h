#ifndef VOODKA_ENHANCED_GEOMETRY_MATH_H
#define VOODKA_ENHANCED_GEOMETRY_MATH_H

#include <cstddef>
#include <cstdint>

namespace voodka::enhanced::geometry {

inline constexpr uint32_t kClipPlaneCount = 6;
inline constexpr size_t kClipVertexCapacity = 12;
inline constexpr size_t kMaximumClipOutputVertices = 11;
inline constexpr double kProjectionFocal = 185.0;
inline constexpr double kProjectionXCenter = 160.0;
inline constexpr double kProjectionYCenter = 100.0;
inline constexpr double kProjectionDepthOffset = 185.0 * 16.0;
inline constexpr double kNearDepth = kProjectionDepthOffset + 1.0;
inline constexpr double kFarDepth = 262144.0;
inline constexpr int32_t kMaximumSafeTriangleCoordinate = (1 << 30) - 1;

struct ProjectionParameters {
    double focalX = kProjectionFocal;
    double focalY = kProjectionFocal;
    double centerX = kProjectionXCenter;
    double centerY = kProjectionYCenter;
    double nearDepth = kNearDepth;
    double farDepth = kFarDepth;
};

struct ClipVertex {
    double x = 0.0;
    double y = 0.0;
    double depth = 0.0;
    double u = 0.0;
    double v = 0.0;
    double u1 = 0.0;
    double v1 = 0.0;
};

struct ScreenVertex {
    int32_t x = 0;
    int32_t y = 0;
    double invDepth = 0.0;
    double uOverDepth = 0.0;
    double vOverDepth = 0.0;
    double u1OverDepth = 0.0;
    double v1OverDepth = 0.0;
};

struct TriangleAttributePlaneGradients {
    double reciprocalDepthDx = 0.0;
    double reciprocalDepthDy = 0.0;
    double uOverDepthDx = 0.0;
    double uOverDepthDy = 0.0;
    double vOverDepthDx = 0.0;
    double vOverDepthDy = 0.0;
    double u1OverDepthDx = 0.0;
    double u1OverDepthDy = 0.0;
    double v1OverDepthDx = 0.0;
    double v1OverDepthDy = 0.0;
};

struct TriangleRasterSetup {
    int64_t area = 0;
    double inverseArea = 0.0;
    int64_t edgeStepX[3]{};
    int64_t edgeStepY[3]{};
    uint8_t topLeftMask = 0;
    TriangleAttributePlaneGradients attributeGradients{};
    double inverseTextureWidth = 0.0;
    double inverseTextureHeight = 0.0;
};

enum class TriangleSampleRectClass : uint8_t {
    Invalid,
    Outside,
    Intersecting,
    Inside,
};

/* Signed distances for the canonical near, far, left, right, top, bottom
 * frustum planes. The plane boundary is inclusive (distance == 0). */
double clipPlaneDistance(const ClipVertex& vertex, unsigned plane);
double clipPlaneDistance(const ClipVertex& vertex, unsigned plane,
                         const ProjectionParameters& projection);
uint32_t clipOutcode(const ClipVertex& vertex);
uint32_t clipOutcode(const ClipVertex& vertex,
                     const ProjectionParameters& projection);
ClipVertex interpolateClipVertex(const ClipVertex& a, const ClipVertex& b,
                                 double t);
bool clipPolygonAgainstPlane(const ClipVertex* input, size_t inputCount,
                             ClipVertex* output, size_t& outputCount,
                             unsigned plane);
bool clipPolygonAgainstPlane(const ClipVertex* input, size_t inputCount,
                             ClipVertex* output, size_t& outputCount,
                             unsigned plane,
                             const ProjectionParameters& projection);

/* Project camera-space values to signed 1/256-pixel coordinates. This keeps
 * the legacy round-to-nearest rule and rejects invalid depth/overflow before
 * narrowing to int32. */
bool projectClipVertex(const ClipVertex& input, uint32_t rasterScale,
                       ScreenVertex& output);
bool projectClipVertex(const ClipVertex& input,
                       const ProjectionParameters& projection,
                       uint32_t rasterScale, ScreenVertex& output);

int64_t edgeFunction(const ScreenVertex& a, const ScreenVertex& b,
                     int64_t px, int64_t py);
bool isTopLeftEdge(const ScreenVertex& a, const ScreenVertex& b);
bool areTriangleCoordinatesSafeForEdgeMath(const ScreenVertex* vertices);
int64_t preparedEdgeAtFixedPoint(const ScreenVertex vertices[3],
                                 const TriangleRasterSetup& setup,
                                 size_t edgeIndex, int64_t px, int64_t py);
/* Conservatively classify every sample in an axis-aligned fixed-point
 * rectangle. Outside is safe for tile rejection; Inside proves all points
 * are covered under the triangle's top-left rule. */
TriangleSampleRectClass classifyTriangleSampleRect(
    const ScreenVertex vertices[3], const TriangleRasterSetup& setup,
    int64_t minX, int64_t minY, int64_t maxX, int64_t maxY);
void initializeTriangleRasterSetup(TriangleRasterSetup& setup,
                                   const ScreenVertex vertices[3],
                                   int64_t positiveArea, bool coverageGrid,
                                   uint32_t textureWidth,
                                   uint32_t textureHeight);

/* Build the scene engine's 1024-unit Euler convention in double precision. */
void buildSceneEulerMatrix1024(const int32_t angles[3], double matrix[9]);
/* Apply object rotation, camera rotation, then camera translation to signed
 * 16-bit source vertices. Optional normal UV output applies the inverse object
 * rotation and adds the supplied U/V bias. P4 passes true to preserve its
 * prep_rot1/2 matrix coefficient sign convention. */
bool transformSceneVerticesDouble(
    const int16_t* sourcePositions, size_t sourceStrideBytes,
    size_t vertexCount, const int16_t* sourceNormals,
    double* cameraPositions, double* normalUv0,
    const int32_t objectAngles[3], const int32_t cameraAngles[3],
    double translationX, double translationY, double translationZ,
    double normalUvBiasU, double normalUvBiasV,
    bool processorekMatrixConvention = false);

}  // namespace voodka::enhanced::geometry

#endif
