#pragma once

// C++ model of CODE/P4/P4.ASM's integer face scan converter. This is used by
// VOODKA_REFERENCE and the NASM raster probe; the shipped renderer remains
// the assembly implementation in p4_raster.asm.

#include <algorithm>
#include <cstddef>
#include <cstdint>

struct ProcessorekNevosolekDrawArgs {
    int32_t xy[6];
    uint32_t uv[3];
    const uint8_t* texture;
    uint8_t* screen;
    uint32_t color;
};

static_assert(offsetof(ProcessorekNevosolekDrawArgs, texture) == 40);
static_assert(offsetof(ProcessorekNevosolekDrawArgs, screen) == 48);
static_assert(offsetof(ProcessorekNevosolekDrawArgs, color) == 56);

namespace p4_raster_reference {

inline int32_t signed32(uint32_t value) {
    if (value <= 0x7fffffffu) return static_cast<int32_t>(value);
    return -1 - static_cast<int32_t>(~value);
}

inline int32_t signed16(uint16_t value) {
    return value <= 0x7fffu ? static_cast<int32_t>(value)
                            : static_cast<int32_t>(value) - 0x10000;
}

inline uint16_t low16(int32_t value) {
    return static_cast<uint16_t>(static_cast<uint32_t>(value));
}

inline int32_t sub32(int32_t a, int32_t b) {
    return signed32(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

inline uint32_t mul32(int32_t a, int32_t b) {
    return static_cast<uint32_t>(a) * static_cast<uint32_t>(b);
}

inline int32_t divide32(int32_t numerator, int32_t denominator) {
    return static_cast<int32_t>(static_cast<int64_t>(numerator) / denominator);
}

inline void drawTriangle(const ProcessorekNevosolekDrawArgs* args) {
    struct Vertex {
        int32_t x;
        int32_t y;
        uint32_t uv;
    } v[3] = {
        {args->xy[0], args->xy[1], args->uv[0]},
        {args->xy[2], args->xy[3], args->uv[1]},
        {args->xy[4], args->xy[5], args->uv[2]},
    };

    if (v[1].y < v[0].y) { const Vertex t = v[0]; v[0] = v[1]; v[1] = t; }
    if (v[2].y < v[0].y) { const Vertex t = v[0]; v[0] = v[2]; v[2] = t; }
    if (v[2].y < v[1].y) { const Vertex t = v[1]; v[1] = v[2]; v[2] = t; }

    int32_t x1 = v[0].x, y1 = v[0].y, p1 = signed32(v[0].uv);
    int32_t x2 = v[1].x, y2 = v[1].y, p2 = signed32(v[1].uv);
    int32_t x3 = v[2].x, y3 = v[2].y, p3 = signed32(v[2].uv);

    // These are the source's signed word viewport comparisons. P4 submits
    // sign-extended 16-bit projected coordinates through the unchanged ABI.
    if (signed16(low16(y1)) >= 199 || signed16(low16(y3)) < 0) return;

    int32_t dy1 = sub32(y2, y1);
    const bool flatTop = dy1 == 0;
    if (flatTop) dy1 = 1;
    int32_t dy2 = sub32(y3, y2);
    if (dy2 == 0) dy2 = 1;
    int32_t dy3 = sub32(y3, y1);
    if (dy3 == 0) dy3 = 1;

    const int32_t dx2 = divide32(
        signed32(static_cast<uint32_t>(sub32(x3, x1)) << 16), dy3);
    const uint16_t pd1 = low16(divide32(
        static_cast<int32_t>(static_cast<uint16_t>(p3) - static_cast<uint16_t>(p1)), dy3));
    const uint16_t pd2 = low16(divide32(
        static_cast<int32_t>(static_cast<uint16_t>(static_cast<uint32_t>(p3) >> 16) -
                             static_cast<uint16_t>(static_cast<uint32_t>(p1) >> 16)), dy3));

    int32_t pom = 0;
    int32_t dx1 = 0;
    int32_t xs;
    int32_t mem;
    if (flatTop) {
        pom = signed16(low16(x1));
        xs = signed32(static_cast<uint32_t>(x1) << 16);
        x1 = signed32(static_cast<uint32_t>(x2) << 16);
        mem = p1;
    } else {
        dx1 = divide32(
            signed32(static_cast<uint32_t>(sub32(x2, x1)) << 16), dy1);
        const uint32_t longOffset = mul32(dy1, dx2) >> 16;
        pom = signed16(static_cast<uint16_t>(static_cast<uint32_t>(x1) + longOffset));

        const uint16_t memU = static_cast<uint16_t>(
            static_cast<uint32_t>(p1) + mul32(dy1, pd1));
        const uint16_t memV = static_cast<uint16_t>(
            (static_cast<uint32_t>(p1) >> 16) + mul32(dy1, pd2));
        mem = signed32(static_cast<uint32_t>(memU) |
                       (static_cast<uint32_t>(memV) << 16));
        x1 = signed32(static_cast<uint32_t>(x1) << 16);
        xs = x1;
    }

    int32_t rowOffset = signed32(mul32(y1, 320));
    const int32_t middleOffset = signed32(mul32(y2, 320));
    if (y3 >= 199) {
        const int32_t clip = sub32(y3, 199);
        dy3 = sub32(dy3, clip);
    }
    if (dy3 <= 0) return;

    // The source swaps the 8.8 U/V words before forming the 16-bit texture
    // address. Its paired 16-bit row updates and 32-bit pixel add are kept.
    p1 = signed32((static_cast<uint32_t>(p1) << 16) |
                  (static_cast<uint32_t>(p1) >> 16));

    uint16_t widthBits = static_cast<uint16_t>(low16(x2) - low16(pom));
    int32_t widthSigned = signed16(widthBits);
    if (widthBits == 0) widthSigned = 1;
    const bool drawRightToLeft = widthSigned < 0;
    uint32_t width = static_cast<uint32_t>(widthSigned < 0 ? -widthSigned : widthSigned);

    const uint16_t stepU = low16(divide32(
        static_cast<int32_t>(static_cast<uint16_t>(p2) - static_cast<uint16_t>(mem)),
        static_cast<int32_t>(width)));
    uint32_t step = static_cast<uint32_t>(stepU) << 16;
    const uint16_t stepV = low16(divide32(
        static_cast<int32_t>(static_cast<uint16_t>(static_cast<uint32_t>(p2) >> 16) -
                             static_cast<uint16_t>(static_cast<uint32_t>(mem) >> 16)),
        static_cast<int32_t>(width)));
    step |= stepV;

    if (rowOffset < 0) {
        while (dy3 > 0 && rowOffset < 0) {
            if (rowOffset == middleOffset) {
                dx1 = divide32(
                    signed32(static_cast<uint32_t>(sub32(x3, x2)) << 16), dy2);
            }
            x1 = signed32(static_cast<uint32_t>(x1) + static_cast<uint32_t>(dx1));
            xs = signed32(static_cast<uint32_t>(xs) + static_cast<uint32_t>(dx2));
            const uint16_t u = static_cast<uint16_t>(p1) + pd2;
            const uint16_t vhi = static_cast<uint16_t>(static_cast<uint32_t>(p1) >> 16) + pd1;
            p1 = signed32(static_cast<uint32_t>(u) | (static_cast<uint32_t>(vhi) << 16));
            rowOffset = sub32(rowOffset, -320);
            --dy3;
        }
    }
    if (dy3 <= 0 || rowOffset < 0) return;

    const uint8_t color = static_cast<uint8_t>(args->color);
    uint8_t* row = args->screen + rowOffset;
    while (dy3 > 0) {
        if (rowOffset == middleOffset) {
            dx1 = divide32(
                signed32(static_cast<uint32_t>(sub32(x3, x2)) << 16), dy2);
        }

        if (drawRightToLeft) {
            int32_t left = signed16(static_cast<uint16_t>(static_cast<uint32_t>(x1) >> 16));
            int32_t right = signed16(static_cast<uint16_t>(static_cast<uint32_t>(xs) >> 16));
            if (left < 320 && right >= 0) {
                uint32_t attr = static_cast<uint32_t>(p1);
                if (right >= 319) {
                    const int32_t steps = (std::max)(1, right - 319);
                    attr += step * static_cast<uint32_t>(steps);
                    right -= steps;
                }
                if (left < 0) left = 0;
                const int32_t span = right - left;
                if (span >= 0) {
                    int32_t x = right;
                    for (int32_t count = span + 1; count > 0; --count, --x) {
                        const uint32_t uv = attr;
                        const uint32_t u = (uv >> 24) & 0xffu;
                        const uint32_t vcoord = (uv >> 8) & 0xffu;
                        const uint8_t texel = args->texture[(vcoord << 8) | u];
                        row[x] = static_cast<uint8_t>(texel + color);
                        attr += step;
                    }
                }
            }
        } else {
            int32_t left = signed16(static_cast<uint16_t>(static_cast<uint32_t>(xs) >> 16));
            int32_t right = signed16(static_cast<uint16_t>(static_cast<uint32_t>(x1) >> 16));
            if (left < 320 && right >= 0) {
                uint32_t attr = static_cast<uint32_t>(p1);
                if (left < 0) {
                    const int32_t steps = -left;
                    attr += step * static_cast<uint32_t>(steps);
                    left = 0;
                }
                if (right >= 319) right = 319;
                const int32_t span = right - left;
                if (span >= 0) {
                    int32_t x = left;
                    for (int32_t count = span + 1; count > 0; --count, ++x) {
                        const uint32_t uv = attr;
                        const uint32_t u = (uv >> 24) & 0xffu;
                        const uint32_t vcoord = (uv >> 8) & 0xffu;
                        const uint8_t texel = args->texture[(vcoord << 8) | u];
                        row[x] = static_cast<uint8_t>(texel + color);
                        attr += step;
                    }
                }
            }
        }

        x1 = signed32(static_cast<uint32_t>(x1) + static_cast<uint32_t>(dx1));
        xs = signed32(static_cast<uint32_t>(xs) + static_cast<uint32_t>(dx2));
        const uint16_t u = static_cast<uint16_t>(p1) + pd2;
        const uint16_t vhi = static_cast<uint16_t>(static_cast<uint32_t>(p1) >> 16) + pd1;
        p1 = signed32(static_cast<uint32_t>(u) | (static_cast<uint32_t>(vhi) << 16));
        rowOffset = sub32(rowOffset, -320);
        row += 320;
        --dy3;
    }
}

} // namespace p4_raster_reference
