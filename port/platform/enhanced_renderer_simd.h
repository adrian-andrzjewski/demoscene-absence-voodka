#ifndef VOODKA_ENHANCED_RENDERER_SIMD_H
#define VOODKA_ENHANCED_RENDERER_SIMD_H

#include <stdint.h>

namespace voodka {

using BilinearColorKernel = void (*)(const double taps[4][4], double fx,
                                     double fy, double output[4]);
using TrilinearColorKernel = void (*)(const double lower[4],
                                      const double upper[4],
                                      double lowerWeight,
                                      double upperWeight,
                                      double inverseWeightScale,
                                      double output[4]);
using ScaleColorKernel = void (*)(double color[4], double scale);

struct PerspectiveUvPair {
    double q[2]{};
    double uOverQ[2]{};
    double vOverQ[2]{};
    double u[2]{};
    double v[2]{};
    double dudx[2]{};
    double dvdx[2]{};
    double dudy[2]{};
    double dvdy[2]{};
    double inverseQ[2]{};
};

using PerspectivePairKernel = bool (*)(
    double q, double uOverQ, double vOverQ,
    double dqdx, double dqdy,
    double duOverQdx, double duOverQdy,
    double dvOverQdx, double dvOverQdy,
    PerspectiveUvPair& output);

struct EnhancedFilterKernels {
    uint32_t backend;
    BilinearColorKernel bilinear;
    TrilinearColorKernel trilinear;
    ScaleColorKernel scale;
    PerspectivePairKernel perspectivePair;
};

void enhancedBilinearAvx2(const double taps[4][4], double fx, double fy,
                          double output[4]);
void enhancedTrilinearAvx2(const double lower[4], const double upper[4],
                           double lowerWeight, double upperWeight,
                           double inverseWeightScale, double output[4]);
void enhancedScaleAvx2(double color[4], double scale);
bool enhancedPerspectivePairAvx2(
    double q, double uOverQ, double vOverQ,
    double dqdx, double dqdy,
    double duOverQdx, double duOverQdy,
    double dvOverQdx, double dvOverQdy,
    PerspectiveUvPair& output);

} // namespace voodka

#endif
