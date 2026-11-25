; shared_abi_layout_constants.asm - NASM-side ABI layout witness.

BITS 64
DEFAULT REL

%include "engine_memory_abi.inc"
%include "demo_product_abi.inc"
%include "textured_triangle_raster_abi.inc"

global toolset_shared_abi_layout_constants_v1

section .rdata align=8
align 8
toolset_shared_abi_layout_constants_v1:
        dq ENGINE_MEMORY_ARENA_SIZE_BYTES
        dq ENGINE_MEMORY_STATUS_SUCCESS_V1
        dq ENGINE_MEMORY_STATUS_INVALID_ARGUMENT_V1
        dq ENGINE_MEMORY_STATUS_NOT_INITIALIZED_V1
        dq ENGINE_MEMORY_STATUS_ALREADY_INITIALIZED_V1
        dq ENGINE_MEMORY_STATUS_OUT_OF_MEMORY_V1

        dq DEMO_STARTUP_CONFIG_V1_HWND
        dq DEMO_STARTUP_CONFIG_V1_REC_DIR
        dq DEMO_STARTUP_CONFIG_V1_DIAG_DIR
        dq DEMO_STARTUP_CONFIG_V1_TIMELINE_PATH
        dq DEMO_STARTUP_CONFIG_V1_MUSIC_PATH
        dq DEMO_STARTUP_CONFIG_V1_ASM_AUDIO
        dq DEMO_STARTUP_CONFIG_V1_REFERENCE_AUDIO
        dq DEMO_STARTUP_CONFIG_V1_ASM_PRESENTER
        dq DEMO_STARTUP_CONFIG_V1_AUTO_PAUSE_MS
        dq DEMO_STARTUP_CONFIG_V1_AUTO_CLOSE_MS
        dq DEMO_STARTUP_CONFIG_V1_ARENA_RESERVED_PREFIX
        dq DEMO_STARTUP_CONFIG_V1_SIZE

        dq DEMO_P4_RASTER_ARGS_V1_XY
        dq DEMO_P4_RASTER_ARGS_V1_UV
        dq DEMO_P4_RASTER_ARGS_V1_TEXTURE
        dq DEMO_P4_RASTER_ARGS_V1_SCREEN
        dq DEMO_P4_RASTER_ARGS_V1_COLOR
        dq DEMO_P4_RASTER_ARGS_V1_SIZE

section .note.GNU-stack noalloc noexec nowrite progbits
