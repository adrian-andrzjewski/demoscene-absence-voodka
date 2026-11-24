/* vpk1_decode.h - Demo-owned fixed embedded-payload container contract. */

#ifndef VOODKA_DEMO_VPK1_DECODE_H
#define VOODKA_DEMO_VPK1_DECODE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum VoodkaVpk1Status {
    VOODKA_VPK1_OK = 0,
    VOODKA_VPK1_INVALID_ARGUMENT,
    VOODKA_VPK1_TRUNCATED_HEADER,
    VOODKA_VPK1_INVALID_MAGIC,
    VOODKA_VPK1_UNSUPPORTED_VERSION,
    VOODKA_VPK1_UNSUPPORTED_CODEC,
    VOODKA_VPK1_INVALID_DIRECTORY,
    VOODKA_VPK1_UNKNOWN_ASSET,
    VOODKA_VPK1_INVALID_RANGE,
    VOODKA_VPK1_OUTPUT_SIZE_MISMATCH,
    VOODKA_VPK1_XZ_DECODE_FAILED
} VoodkaVpk1Status;

/*
 * Decode one of Demo's fixed VPK1 asset IDs (1=vodka.dat, 2=amnezja2.mod).
 * Payload and output are borrowed for this call; output is valid only on
 * VOODKA_VPK1_OK. This adapter delegates only the compressed byte span to
 * Engine.Assets and performs no file lookup or allocation.
 */
VoodkaVpk1Status voodka_decode_embedded_asset(uint32_t asset_id,
                                             const uint8_t *payload,
                                             uint32_t payload_size,
                                             uint8_t *output,
                                             uint32_t output_size);

#ifdef __cplusplus
}
#endif

#endif
