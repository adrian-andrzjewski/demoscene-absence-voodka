#ifndef VOODKA_ENHANCED_FILTER_DISPATCH_H
#define VOODKA_ENHANCED_FILTER_DISPATCH_H

#include "enhanced_renderer_simd.h"

#include <cstdint>

namespace voodka {
namespace enhanced {
namespace dispatch {

bool filterBackendAvailable(uint32_t backend);
const voodka::EnhancedFilterKernels* selectFilterKernels(uint32_t backend);

void filterBilinear(const voodka::EnhancedFilterKernels* kernels,
                    const double taps[4][4], double fx, double fy,
                    double output[4]);
void filterTrilinear(const voodka::EnhancedFilterKernels* kernels,
                     const double lower[4], const double upper[4],
                     double lowerWeight, double upperWeight,
                     double inverseWeightScale, double output[4]);
void filterScale(const voodka::EnhancedFilterKernels* kernels,
                 double color[4], double scale);

uint32_t requestedFilterBackend();
uint32_t requestedPerspectiveBackend();
void setFilterBackendRequest(uint32_t backend);
void setPerspectiveBackendRequest(uint32_t backend);

}  // namespace dispatch
}  // namespace enhanced
}  // namespace voodka

#endif
