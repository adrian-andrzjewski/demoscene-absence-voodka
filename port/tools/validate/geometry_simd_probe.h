#ifndef VOODKA_GEOMETRY_SIMD_PROBE_H
#define VOODKA_GEOMETRY_SIMD_PROBE_H

#include <cstdint>

namespace voodka::geometry_probe {

struct Vertex3i {
    int32_t x;
    int32_t y;
    int32_t z;
    bool operator==(const Vertex3i& other) const {
        return x == other.x && y == other.y && z == other.z;
    }
};
static_assert(sizeof(Vertex3i) == 12);

struct alignas(32) AoSoABlock8 {
    int32_t x[8];
    int32_t y[8];
    int32_t z[8];
};
static_assert(sizeof(AoSoABlock8) == 96);

struct CoverageRow {
    int64_t edge[3];
    int64_t stepX[3];
    uint32_t count;
    uint8_t topLeftMask;
    uint8_t reserved[3]{};
};

void transformSoAAvx2(int32_t* x, int32_t* y, int32_t* z,
                      uint32_t count, const int32_t* matrix);
void transformAoSoAAvx2(AoSoABlock8* blocks, uint32_t count,
                        const int32_t* matrix);
uint32_t coverageMaskAvx2(const CoverageRow& row);
void coverageMasksAvx2(const CoverageRow* rows, uint32_t rowCount,
                       uint32_t* masks);

}  // namespace voodka::geometry_probe

#endif
