#ifndef VOODKA_DEMO_REFERENCE_SCENE_GEOMETRY_POLICY_H
#define VOODKA_DEMO_REFERENCE_SCENE_GEOMETRY_POLICY_H

#include "geometry_pipeline.h"

#include <cstddef>
#include <cstdint>

namespace voodka::demo::reference {

inline constexpr double kVoodkaProjectionFocal = 185.0;
inline constexpr double kVoodkaProjectionXCenter = 160.0;
inline constexpr double kVoodkaProjectionYCenter = 100.0;
inline constexpr double kVoodkaProjectionDepthOffset = 185.0 * 16.0;
inline constexpr double kVoodkaNearDepth = kVoodkaProjectionDepthOffset + 1.0;
inline constexpr double kVoodkaFarDepth = 262144.0;

constexpr voodka::engine::render::ProjectionParameters
makeVoodkaReferenceProjection(
    uint32_t viewportWidth, uint32_t viewportHeight) {
    return {viewportWidth, viewportHeight, kVoodkaProjectionFocal,
            kVoodkaProjectionFocal, kVoodkaProjectionXCenter,
            kVoodkaProjectionYCenter, kVoodkaNearDepth, kVoodkaFarDepth,
            {{1.0, 0.0, kVoodkaProjectionXCenter / kVoodkaProjectionFocal,
              0.0},
             {-1.0, 0.0,
              (static_cast<double>(viewportWidth) -
               kVoodkaProjectionXCenter) / kVoodkaProjectionFocal,
              0.0},
             {0.0, 1.0, kVoodkaProjectionYCenter / kVoodkaProjectionFocal,
              0.0},
             {0.0, -1.0,
              (static_cast<double>(viewportHeight) -
               kVoodkaProjectionYCenter) / kVoodkaProjectionFocal,
              0.0}}};
}

constexpr voodka::engine::render::ProjectionParameters
makeVoodkaCameraProfileProjection(
    uint32_t viewportWidth, uint32_t viewportHeight,
    double focalX, double focalY, double centerX, double centerY,
    double nearDepth, double farDepth) {
    return {viewportWidth, viewportHeight, focalX, focalY, centerX, centerY,
            nearDepth, farDepth,
            {{focalX, 0.0, centerX, 0.0},
             {-focalX, 0.0,
              static_cast<double>(viewportWidth) - centerX, 0.0},
             {0.0, focalY, centerY, 0.0},
             {0.0, -focalY,
              static_cast<double>(viewportHeight) - centerY, 0.0}}};
}

/* Build the VOODKA scene engine's 1024-unit Euler convention in double precision. */
void buildVoodkaSceneEulerMatrix1024(const int32_t angles[3], double matrix[9]);

/* Apply the VOODKA source transform and optionally adapt source normals to UV0. */
bool transformVoodkaSceneVerticesDouble(
    const int16_t* sourcePositions, size_t sourceStrideBytes,
    size_t vertexCount, const int16_t* sourceNormals,
    double* cameraPositions, double* normalUv0, double* cameraNormals,
    const int32_t objectAngles[3], const int32_t cameraAngles[3],
    double translationX, double translationY, double translationZ,
    double normalUvBiasU, double normalUvBiasV);

}  // namespace voodka::demo::reference

#endif
