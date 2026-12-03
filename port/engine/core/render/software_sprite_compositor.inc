; Offsets for VoodkaLegacyIndexedSpriteV1 in software_sprite_compositor.h.
%define LSB1_SIZE                  0
%define LSB1_VERSION               4
%define LSB1_SOURCE                8
%define LSB1_SOURCE_BYTES          16
%define LSB1_TARGET                24
%define LSB1_TARGET_BYTES          32
%define LSB1_SOURCE_WIDTH          40
%define LSB1_SOURCE_HEIGHT         44
%define LSB1_SOURCE_STRIDE         48
%define LSB1_TARGET_WIDTH          52
%define LSB1_TARGET_HEIGHT         56
%define LSB1_TARGET_STRIDE         60
%define LSB1_DESTINATION_X         64
%define LSB1_DESTINATION_Y         68
%define LSB1_KEY_MODE              72
%define LSB1_KEY_INDEX             76
%define LSB1_INDEX_OPERATION       80
%define LSB1_INDEX_OFFSET          84
%define LSB1_RESERVED              88
%define LSB1_RESERVED1             92
%define LSB1_BYTES                 96

%define SPRITE_ALPHA_OPAQUE        0
%define SPRITE_ALPHA_COLOR_KEY     1
%define SPRITE_INDEX_COPY          0
%define SPRITE_INDEX_ADD_OFFSET    1
%define SPRITE_STATUS_INVALID      0
%define SPRITE_STATUS_DRAWN        1
%define SPRITE_STATUS_CLIPPED      2
%define LISP1_PIXEL_OFFSET         0
%define LISP1_PIXEL_COUNT          4
%define LISP1_OPERATION             8
%define LISP1_OPERAND              12
%define LISP1_BYTES                16
%define LSBP1_SIZE                  0
%define LSBP1_VERSION               4
%define LSBP1_SPANS                 8
%define LSBP1_SPAN_COUNT           16
%define LSBP1_RESERVED             20
%define LSBP1_BYTES                24
%define INDEXED_SPAN_SET            0
%define INDEXED_SPAN_ADD_OFFSET     1
%define INDEXED_SPAN_BATCH_MAX_COUNT 1024
%define VOODKA_SPRITE_SIMD_BACKEND_SSE2 1
%define VOODKA_SPRITE_SIMD_BACKEND_AVX2 2

extern vk_submit_legacy_indexed_sprite_v1
extern vk_submit_legacy_indexed_span_batch_v1
extern vk_capture_legacy_indexed_overlay_source_v1

%macro VOODKA_LEGACY_SPRITE_TARGET 1
        mov     dword [rel %1 + LSB1_SIZE], LSB1_BYTES
        mov     dword [rel %1 + LSB1_VERSION], 1
        mov     qword [rel %1 + LSB1_TARGET_BYTES], 64000
        mov     dword [rel %1 + LSB1_TARGET_WIDTH], 320
        mov     dword [rel %1 + LSB1_TARGET_HEIGHT], 200
        mov     dword [rel %1 + LSB1_TARGET_STRIDE], 320
        mov     dword [rel %1 + LSB1_KEY_MODE], SPRITE_ALPHA_COLOR_KEY
        mov     dword [rel %1 + LSB1_INDEX_OPERATION], SPRITE_INDEX_COPY
        mov     dword [rel %1 + LSB1_INDEX_OFFSET], 0
        mov     dword [rel %1 + LSB1_RESERVED], 0
        mov     dword [rel %1 + LSB1_RESERVED1], 0
%endmacro

%macro VOODKA_LEGACY_SPRITE_SUBMIT 1
        lea     rcx, [rel %1]
        call    vk_submit_legacy_indexed_sprite_v1
%endmacro
