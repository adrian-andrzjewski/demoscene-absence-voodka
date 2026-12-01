#include "scene_geometry_policy.h"

#include <cmath>
#include <cstdint>

namespace voodka::demo::reference {

namespace {

double sceneSin(int64_t angleUnits) {
    const int64_t normalized = (angleUnits % 1024 + 1024) % 1024;
    constexpr double kTwoPi = 6.283185307179586476925286766559;
    return std::sin(static_cast<double>(normalized) * (kTwoPi / 1024.0));
}

double sceneCos(int64_t angleUnits) {
    const int64_t normalized = (angleUnits % 1024 + 1024) % 1024;
    constexpr double kTwoPi = 6.283185307179586476925286766559;
    return std::cos(static_cast<double>(normalized) * (kTwoPi / 1024.0));
}

void buildSceneEulerMatrix1024Wide(const int64_t angles[3], double m[9]) {
    const double sx = sceneSin(angles[0]);
    const double cx = sceneCos(angles[0]);
    const double sy = sceneSin(angles[1]);
    const double cy = sceneCos(angles[1]);
    const double sz = sceneSin(angles[2]);
    const double cz = sceneCos(angles[2]);

    // Keep the scene engine's matrix element order and signs. The difference
    // from the NASM path is that no Q15 coefficient or per-vertex product is
    // narrowed before the result reaches the enhanced camera clipper.
    m[0] = cy * cz;
    m[1] = sx * sy * cz - cx * sz;
    m[2] = sx * sz + cx * sy * cz;
    m[3] = cy * sz;
    m[4] = cx * cz + sx * sy * sz;
    // ENGINE.ASM and P4.ASM both build ob6 as (cx*sy*sz - sx*cz).
    // Keep that source convention here; the opposite sign reverses the
    // source-Z contribution to camera Y when this coefficient is nonzero.
    m[5] = cx * sy * sz - sx * cz;
    m[6] = -sy;
    m[7] = sx * cy;
    m[8] = cx * cy;
}

void multiplyMatrixVector(const double matrix[9], double x, double y,
                           double z, double& outX, double& outY,
                           double& outZ) {
    outX = matrix[0] * x + matrix[1] * y + matrix[2] * z;
    outY = matrix[3] * x + matrix[4] * y + matrix[5] * z;
    outZ = matrix[6] * x + matrix[7] * y + matrix[8] * z;
}

}  // namespace

void buildVoodkaSceneEulerMatrix1024(const int32_t angles[3], double matrix[9]) {
    if (!angles || !matrix) return;
    const int64_t wideAngles[3]{angles[0], angles[1], angles[2]};
    buildSceneEulerMatrix1024Wide(wideAngles, matrix);
}

bool transformVoodkaSceneVerticesDouble(
    const int16_t* sourcePositions, size_t sourceStrideBytes,
    size_t vertexCount, const int16_t* sourceNormals,
    double* cameraPositions, double* normalUv0, double* cameraNormals,
    const int32_t objectAngles[3], const int32_t cameraAngles[3],
    double translationX, double translationY, double translationZ,
    double normalUvBiasU, double normalUvBiasV) {
    if (!sourcePositions || !cameraPositions || !objectAngles ||
        !cameraAngles || vertexCount == 0 || vertexCount > 65536 ||
        sourceStrideBytes < 3 * sizeof(int16_t) ||
        sourceStrideBytes > 4096 || (sourceStrideBytes & 1u) != 0 ||
        !std::isfinite(translationX) || !std::isfinite(translationY) ||
        !std::isfinite(translationZ) ||
        ((sourceNormals == nullptr) !=
         (normalUv0 == nullptr && cameraNormals == nullptr)) ||
        (cameraNormals && !sourceNormals) ||
        (normalUv0 && (!std::isfinite(normalUvBiasU) ||
                       !std::isfinite(normalUvBiasV))))
        return false;

    double objectMatrix[9]{};
    double cameraMatrix[9]{};
    const int64_t wideObjectAngles[3]{objectAngles[0], objectAngles[1],
                                      objectAngles[2]};
    const int64_t wideCameraAngles[3]{cameraAngles[0], cameraAngles[1],
                                      cameraAngles[2]};
    buildSceneEulerMatrix1024Wide(wideObjectAngles, objectMatrix);
    buildSceneEulerMatrix1024Wide(wideCameraAngles, cameraMatrix);

    double normalMatrix[9]{};
    if (normalUv0) {
        const int64_t inverseObjectAngles[3]{
            -static_cast<int64_t>(objectAngles[0]),
            -static_cast<int64_t>(objectAngles[1]),
            -static_cast<int64_t>(objectAngles[2]),
        };
        buildSceneEulerMatrix1024Wide(inverseObjectAngles, normalMatrix);
    }

    const auto* sourceBytes =
        reinterpret_cast<const uint8_t*>(sourcePositions);
    const auto* normalBytes =
        reinterpret_cast<const uint8_t*>(sourceNormals);
    for (size_t i = 0; i < vertexCount; ++i) {
        const auto* source = reinterpret_cast<const int16_t*>(
            sourceBytes + i * sourceStrideBytes);
        double objectX = 0.0;
        double objectY = 0.0;
        double objectZ = 0.0;
        multiplyMatrixVector(objectMatrix, source[0], source[1], source[2],
                             objectX, objectY, objectZ);

        double cameraX = 0.0;
        double cameraY = 0.0;
        double cameraZ = 0.0;
        multiplyMatrixVector(cameraMatrix, objectX, objectY, objectZ,
                             cameraX, cameraY, cameraZ);
        cameraPositions[i * 3 + 0] = cameraX + translationX;
        cameraPositions[i * 3 + 1] = cameraY + translationY;
        cameraPositions[i * 3 + 2] = cameraZ + translationZ;
        if (!std::isfinite(cameraPositions[i * 3 + 0]) ||
            !std::isfinite(cameraPositions[i * 3 + 1]) ||
            !std::isfinite(cameraPositions[i * 3 + 2]))
            return false;

        if (normalUv0) {
            const auto* normal = reinterpret_cast<const int16_t*>(
                normalBytes + i * sourceStrideBytes);
            double normalX = 0.0;
            double normalY = 0.0;
            double normalZ = 0.0;
            multiplyMatrixVector(normalMatrix, normal[0], normal[1],
                                 normal[2], normalX, normalY, normalZ);
            normalUv0[i * 2 + 0] = normalUvBiasU + normalX;
            normalUv0[i * 2 + 1] = normalUvBiasV + normalY;
            if (!std::isfinite(normalUv0[i * 2 + 0]) ||
                !std::isfinite(normalUv0[i * 2 + 1]))
                return false;
        }
        if (cameraNormals) {
            const auto* normal = reinterpret_cast<const int16_t*>(
                normalBytes + i * sourceStrideBytes);
            double objectNormalX = 0.0;
            double objectNormalY = 0.0;
            double objectNormalZ = 0.0;
            multiplyMatrixVector(objectMatrix, normal[0], normal[1],
                                 normal[2], objectNormalX, objectNormalY,
                                 objectNormalZ);
            double cameraNormalX = 0.0;
            double cameraNormalY = 0.0;
            double cameraNormalZ = 0.0;
            multiplyMatrixVector(cameraMatrix, objectNormalX, objectNormalY,
                                 objectNormalZ, cameraNormalX,
                                 cameraNormalY, cameraNormalZ);
            cameraNormals[i * 3 + 0] = cameraNormalX;
            cameraNormals[i * 3 + 1] = cameraNormalY;
            cameraNormals[i * 3 + 2] = cameraNormalZ;
            if (!std::isfinite(cameraNormalX) ||
                !std::isfinite(cameraNormalY) ||
                !std::isfinite(cameraNormalZ))
                return false;
        }
    }
    return true;
}


}  // namespace voodka::demo::reference
