#ifndef VOODKA_ENHANCED_PERSPECTIVE_MATH_H
#define VOODKA_ENHANCED_PERSPECTIVE_MATH_H

#include "enhanced_renderer_simd.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace voodka {
namespace enhanced {
namespace perspective {

constexpr double kErrorTolerance = 1.0 / 4096.0;
constexpr uint32_t kLodWeightScale = 1u << 12;
constexpr uint32_t kWeightTableSize = 256;

inline constexpr std::array<uint8_t, 64> kBayer8{
     0, 32,  8, 40,  2, 34, 10, 42,
    48, 16, 56, 24, 50, 18, 58, 26,
    12, 44,  4, 36, 14, 46,  6, 38,
    60, 28, 52, 20, 62, 30, 54, 22,
     3, 35, 11, 43,  1, 33,  9, 41,
    51, 19, 59, 27, 49, 17, 57, 25,
    15, 47,  7, 39, 13, 45,  5, 37,
    63, 31, 55, 23, 61, 29, 53, 21,
};

constexpr std::array<uint16_t, kWeightTableSize> makeWeightTable() {
    std::array<uint16_t, kWeightTableSize> result{};
    for (uint32_t i = 0; i < result.size(); ++i) {
        const double radiusSquared =
            static_cast<double>(i) / (result.size() - 1);
        const double remainder = 1.0 - radiusSquared;
        result[i] = static_cast<uint16_t>(
            remainder * remainder * 65535.0 + 0.5);
    }
    return result;
}

inline constexpr std::array<uint16_t, kWeightTableSize> kWeightTable =
    makeWeightTable();

struct PerspectiveUv {
    double u = 0.0;
    double v = 0.0;
    double dudx = 0.0;
    double dvdx = 0.0;
    double dudy = 0.0;
    double dvdy = 0.0;
    double inverseQ = 0.0;
};

struct MipLodSelection {
    uint32_t lowerLevel = 0;
    uint32_t upperLevel = 0;
    uint32_t weightQ12 = 0;
    bool valid = false;
};

struct TextureFootprint {
    double major = 0.0;
    double minor = 0.0;
    double majorU = 1.0;
    double majorV = 0.0;
    bool valid = false;
};

PerspectiveUv perspectiveUvLane(const voodka::PerspectiveUvPair& pair,
                                size_t lane);
bool recoverPerspectiveUv(double q, double uOverQ, double vOverQ,
                          double dqdx, double dqdy,
                          double duOverQdx, double duOverQdy,
                          double dvOverQdx, double dvOverQdy,
                          PerspectiveUv& result);
MipLodSelection selectTrilinearMipLevels(const PerspectiveUv& footprint,
                                         uint32_t maxLevel);
TextureFootprint analyzeTextureFootprint(const PerspectiveUv& footprint);
void selectTrilinearMipLevelsPair(const PerspectiveUv pair[2],
                                  uint32_t maxLevel,
                                  MipLodSelection result[2]);
void analyzeTextureFootprintPair(const PerspectiveUv pair[2],
                                 TextureFootprint result[2]);
MipLodSelection selectMipLevelsFromLod(double lod, uint32_t maxLevel);
double smoothUnitInterval(double value);
bool approximateNextPerspectiveUv(const PerspectiveUv& start, double qNext,
                                  double dqdx, double& u, double& v);
void resolvePerspectiveUvExact(double q, double uOverQ, double vOverQ,
                               bool scalarOracle, double& u, double& v);
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
uint32_t verifyPerspectiveRecoveryMath();
#endif

}  // namespace perspective
}  // namespace enhanced
}  // namespace voodka

#endif
