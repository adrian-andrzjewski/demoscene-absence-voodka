; engine_memory_abi.inc - NASM constants for Engine.Memory.

%ifndef ENGINE_MEMORY_ABI_INC
%define ENGINE_MEMORY_ABI_INC

; Keep in sync with engine_memory_abi.h. The Toolset ABI layout probe checks
; these values against the C definitions.
%define ENGINE_MEMORY_ARENA_SIZE_BYTES          0x04000000

%define ENGINE_MEMORY_STATUS_SUCCESS_V1         0
%define ENGINE_MEMORY_STATUS_INVALID_ARGUMENT_V1 1
%define ENGINE_MEMORY_STATUS_NOT_INITIALIZED_V1  2
%define ENGINE_MEMORY_STATUS_ALREADY_INITIALIZED_V1 3
%define ENGINE_MEMORY_STATUS_OUT_OF_MEMORY_V1    4

%endif
