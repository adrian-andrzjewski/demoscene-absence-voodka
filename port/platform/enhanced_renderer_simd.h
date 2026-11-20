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

struct EnhancedFilterKernels {
    uint32_t backend;
    BilinearColorKernel bilinear;
    TrilinearColorKernel trilinear;
    ScaleColorKernel scale;
};

void enhancedBilinearAvx2(const double taps[4][4], double fx, double fy,
                          double output[4]);
void enhancedTrilinearAvx2(const double lower[4], const double upper[4],
                           double lowerWeight, double upperWeight,
                           double inverseWeightScale, double output[4]);
void enhancedScaleAvx2(double color[4], double scale);

} // namespace voodka

#endif
