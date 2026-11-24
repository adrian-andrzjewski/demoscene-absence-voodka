/* xz_decode.h - freestanding bounded XZ transform owned by Engine.Assets. */

#ifndef VOODKA_ENGINE_ASSETS_XZ_DECODE_H
#define VOODKA_ENGINE_ASSETS_XZ_DECODE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum VoodkaXzStatus {
    VOODKA_XZ_OK = 0,
    VOODKA_XZ_INVALID_ARGUMENT,
    VOODKA_XZ_WORKSPACE_EXHAUSTED,
    VOODKA_XZ_INVALID_STREAM,
    VOODKA_XZ_OUTPUT_LIMIT_REACHED,
    VOODKA_XZ_TRAILING_INPUT,
    VOODKA_XZ_OUTPUT_SIZE_MISMATCH
} VoodkaXzStatus;

/*
 * Decode exactly one complete XZ stream. Input and output are borrowed for
 * this call. The output is valid only on VOODKA_XZ_OK. Calls share a fixed
 * 128 KiB workspace and must be serialized.
 */
VoodkaXzStatus voodka_engine_xz_decode(const uint8_t *input,
                                       uint32_t input_size,
                                       uint8_t *output,
                                       uint32_t output_size);

#ifdef __cplusplus
}
#endif

#endif
