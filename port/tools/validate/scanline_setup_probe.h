#pragma once

#include <cstdint>

struct VoodkaScanlineSetupProbeV1 {
    struct Vertex {
        int32_t x;
        int32_t y;
        uint32_t uv0;
        uint32_t uv1;
    } vertices[3];

    int32_t dy1;
    int32_t dy2;
    int32_t dy3;
    int32_t dx1;
    int32_t dx2;
    uint32_t uv0_du;
    uint32_t uv0_dv;
    uint32_t uv1_du;
    uint32_t uv1_dv;
    int32_t pom;
    int32_t long_edge_x;
    uint32_t middle_uv0;
    uint32_t middle_uv1;
};

struct VoodkaPackedUvStepProbeV1 {
    uint32_t start_uv;
    uint32_t end_uv;
    int32_t width;
    uint32_t packed_step;
};

extern "C" void vk_scanline_setup_probe_single(
    VoodkaScanlineSetupProbeV1* probe);
extern "C" void vk_scanline_setup_probe_dual(
    VoodkaScanlineSetupProbeV1* probe);
extern "C" void vk_scanline_packed_uv_step_probe(
    VoodkaPackedUvStepProbeV1* probe);
