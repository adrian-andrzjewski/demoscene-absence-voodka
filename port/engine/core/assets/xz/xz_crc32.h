/* CRC32 interface used by the single-call XZ stream decoder. */

#ifndef VOODKA_XZ_CRC32_H
#define VOODKA_XZ_CRC32_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

uint32_t voodka_xz_crc32(const uint8_t* data, size_t size, uint32_t crc);

#ifdef __cplusplus
}
#endif

#endif
