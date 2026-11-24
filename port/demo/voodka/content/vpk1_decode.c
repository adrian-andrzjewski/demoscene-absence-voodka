/* vpk1_decode.c - fixed VOODKA embedded-payload routing policy. */

#include "vpk1_decode.h"

#include "xz_decode.h"

#include <stddef.h>

#define VOODKA_VPK1_FIXED_HEADER_BYTES 48u
#define VOODKA_VPK1_DIRECTORY_OFFSET 16u
#define VOODKA_VPK1_ENTRY_BYTES 16u
#define VOODKA_VPK1_ENTRY_COUNT 2u

typedef struct VoodkaVpk1Entry {
    uint32_t id;
    uint32_t decoded_size;
    uint32_t compressed_offset;
    uint32_t compressed_size;
} VoodkaVpk1Entry;

static uint32_t read_u32_le(const uint8_t *bytes) {
    return (uint32_t)bytes[0] |
           ((uint32_t)bytes[1] << 8) |
           ((uint32_t)bytes[2] << 16) |
           ((uint32_t)bytes[3] << 24);
}

static VoodkaVpk1Status read_entry(const uint8_t *payload,
                                   uint32_t payload_size,
                                   uint32_t index,
                                   VoodkaVpk1Entry *entry) {
    const uint32_t entry_offset = VOODKA_VPK1_DIRECTORY_OFFSET +
                                  index * VOODKA_VPK1_ENTRY_BYTES;
    const uint8_t *record = payload + entry_offset;

    entry->id = read_u32_le(record + 0);
    entry->decoded_size = read_u32_le(record + 4);
    entry->compressed_offset = read_u32_le(record + 8);
    entry->compressed_size = read_u32_le(record + 12);

    if ((entry->id != 1u && entry->id != 2u) || entry->decoded_size == 0u)
        return VOODKA_VPK1_INVALID_DIRECTORY;
    if (entry->compressed_offset < VOODKA_VPK1_FIXED_HEADER_BYTES ||
        entry->compressed_offset > payload_size ||
        entry->compressed_size == 0u ||
        entry->compressed_size > payload_size - entry->compressed_offset)
        return VOODKA_VPK1_INVALID_RANGE;
    return VOODKA_VPK1_OK;
}

VoodkaVpk1Status voodka_decode_embedded_asset(uint32_t asset_id,
                                             const uint8_t *payload,
                                             uint32_t payload_size,
                                             uint8_t *output,
                                             uint32_t output_size) {
    VoodkaVpk1Entry entries[VOODKA_VPK1_ENTRY_COUNT];
    const VoodkaVpk1Entry *selected = (const VoodkaVpk1Entry *)0;

    if (!payload || !output || payload_size == 0u || output_size == 0u)
        return VOODKA_VPK1_INVALID_ARGUMENT;
    if (payload_size < VOODKA_VPK1_FIXED_HEADER_BYTES)
        return VOODKA_VPK1_TRUNCATED_HEADER;
    if (payload[0] != 'V' || payload[1] != 'P' ||
        payload[2] != 'K' || payload[3] != '1')
        return VOODKA_VPK1_INVALID_MAGIC;
    if (payload[4] != 1u || payload[5] != 0u)
        return VOODKA_VPK1_UNSUPPORTED_VERSION;
    if (payload[6] != 1u || payload[7] != 0u)
        return VOODKA_VPK1_UNSUPPORTED_CODEC;
    if (read_u32_le(payload + 8) != VOODKA_VPK1_ENTRY_COUNT ||
        read_u32_le(payload + 12) != VOODKA_VPK1_FIXED_HEADER_BYTES)
        return VOODKA_VPK1_INVALID_DIRECTORY;
    if (asset_id != 1u && asset_id != 2u)
        return VOODKA_VPK1_UNKNOWN_ASSET;

    for (uint32_t i = 0; i < VOODKA_VPK1_ENTRY_COUNT; ++i) {
        VoodkaVpk1Status status = read_entry(payload, payload_size, i,
                                             &entries[i]);
        if (status != VOODKA_VPK1_OK) return status;
        if (i != 0u && entries[i].id == entries[0].id)
            return VOODKA_VPK1_INVALID_DIRECTORY;
        if (entries[i].id == asset_id) selected = &entries[i];
    }

    /* Each fixed asset owns a distinct compressed stream in the payload. */
    if (entries[0].compressed_offset <
        entries[1].compressed_offset + entries[1].compressed_size &&
        entries[1].compressed_offset <
        entries[0].compressed_offset + entries[0].compressed_size)
        return VOODKA_VPK1_INVALID_RANGE;
    if (!selected) return VOODKA_VPK1_UNKNOWN_ASSET;
    if (selected->decoded_size != output_size)
        return VOODKA_VPK1_OUTPUT_SIZE_MISMATCH;

    if (voodka_engine_xz_decode(payload + selected->compressed_offset,
                                selected->compressed_size,
                                output, output_size) != VOODKA_XZ_OK)
        return VOODKA_VPK1_XZ_DECODE_FAILED;
    return VOODKA_VPK1_OK;
}
