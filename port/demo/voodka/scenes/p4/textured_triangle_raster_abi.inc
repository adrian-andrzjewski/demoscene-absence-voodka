; textured_triangle_raster_abi.inc - NASM offsets for DemoP4RasterTriangleArgsV1.

%ifndef DEMO_P4_RASTER_ABI_INC
%define DEMO_P4_RASTER_ABI_INC

; Keep synchronized with textured_triangle_raster_abi.h; the Toolset layout probe checks the
; values against the C structure.
%define DEMO_P4_RASTER_ARGS_V1_XY          0
%define DEMO_P4_RASTER_ARGS_V1_UV          24
%define DEMO_P4_RASTER_ARGS_V1_TEXTURE     40
%define DEMO_P4_RASTER_ARGS_V1_SCREEN      48
%define DEMO_P4_RASTER_ARGS_V1_COLOR       56
%define DEMO_P4_RASTER_ARGS_V1_SIZE        64

%endif
