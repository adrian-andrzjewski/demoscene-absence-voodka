#ifndef VOODKA_AA_POST_FILTER_H
#define VOODKA_AA_POST_FILTER_H

#include <stdint.h>

namespace voodka::render {

/* Directional FXAA-style edge reconstruction for display-encoded RGBA8.
 * The source and destination must be distinct. Alpha is copied unchanged.
 * Returns false for invalid dimensions, strides, or pointers. */
bool applyFxaaRgba8(const uint8_t* source, uint32_t sourceStride,
                    uint8_t* destination, uint32_t destinationStride,
                    uint32_t width, uint32_t height);

} // namespace voodka::render

#endif
