; voodka_abi.inc - NASM offsets for records in voodka_abi.h.
;
; The C/C++ header asserts each size and offset. The startup and P4 raster
; probes exercise these assembly reads against the C++-constructed records.

%ifndef VOODKA_ABI_INC
%define VOODKA_ABI_INC

; Keep synchronized with VOODKA_ARENA_SIZE_BYTES in voodka_abi.h. The arena
; provider probe checks the runtime capacity against that C ABI constant.
%define VOODKA_ARENA_SIZE_BYTES         0x04000000

; Keep synchronized with VoodkaEngineMemoryStatus in voodka_abi.h.
%define VOODKA_ENGINE_MEMORY_SUCCESS              0
%define VOODKA_ENGINE_MEMORY_INVALID_ARGUMENT     1
%define VOODKA_ENGINE_MEMORY_NOT_INITIALIZED      2
%define VOODKA_ENGINE_MEMORY_ALREADY_INITIALIZED  3
%define VOODKA_ENGINE_MEMORY_OUT_OF_MEMORY        4

%define VOODKA_APP_CFG_HWND              0
%define VOODKA_APP_CFG_REC_DIR            8
%define VOODKA_APP_CFG_DIAG_DIR           16
%define VOODKA_APP_CFG_TIMELINE_PATH      24
%define VOODKA_APP_CFG_MUSIC_PATH         32
%define VOODKA_APP_CFG_ASM_AUDIO          40
%define VOODKA_APP_CFG_REFERENCE_AUDIO    44
%define VOODKA_APP_CFG_ASM_PRESENTER      48
%define VOODKA_APP_CFG_AUTO_PAUSE_MS      52
%define VOODKA_APP_CFG_AUTO_CLOSE_MS      56
%define VOODKA_APP_CFG_ARENA_RESERVED_PREFIX 60
%define VOODKA_APP_CFG_SIZE               64

%define VOODKA_P4_ARGS_XY                 0
%define VOODKA_P4_ARGS_UV                 24
%define VOODKA_P4_ARGS_TEXTURE            40
%define VOODKA_P4_ARGS_SCREEN             48
%define VOODKA_P4_ARGS_COLOR              56
%define VOODKA_P4_ARGS_SIZE               64

%endif
