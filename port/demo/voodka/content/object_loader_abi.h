#ifndef VOODKA_DEMO_OBJECT_LOADER_ABI_H
#define VOODKA_DEMO_OBJECT_LOADER_ABI_H

#include <stddef.h>
#include <stdint.h>

/* Trusted-input compatibility ABI for the original Demo object loader.
 * `base` addresses the arena, `file_offset` is relative to that arena, and
 * `selector` is stored in the materialized 21-dword object record. The loader
 * mutates decoded vertex bytes and allocates records/scratch through lo_bump.
 * This ABI has no source length or destination capacity; malformed data must
 * be rejected by a bounded format view before calling it. */
#ifdef __cplusplus
extern "C" {
#endif

/* Private Win64 call record shared by object_normals.asm and its validation
 * probe. The assembly kernel uses the documented offsets below. */
typedef struct VoodkaDemoNormalJob {
    int32_t* vertexes;
    int32_t nverts;
    int32_t* faces;
    int32_t nfaces;
    int32_t* normals;
    int32_t* wersory;
    int32_t* count;
} VoodkaDemoNormalJob;

void vk_load_object(uint8_t* base, uint32_t file_offset, uint16_t selector);
void vk_calc_normals(VoodkaDemoNormalJob* job);
extern uint64_t lo_base;
extern uint32_t lo_bump;
extern uint32_t lo_objects[10];
extern uint32_t lo_number;

#ifdef __cplusplus
}

static_assert(sizeof(VoodkaDemoNormalJob) == 56);
static_assert(offsetof(VoodkaDemoNormalJob, vertexes) == 0);
static_assert(offsetof(VoodkaDemoNormalJob, nverts) == 8);
static_assert(offsetof(VoodkaDemoNormalJob, faces) == 16);
static_assert(offsetof(VoodkaDemoNormalJob, nfaces) == 24);
static_assert(offsetof(VoodkaDemoNormalJob, normals) == 32);
static_assert(offsetof(VoodkaDemoNormalJob, wersory) == 40);
static_assert(offsetof(VoodkaDemoNormalJob, count) == 48);
#endif

#endif
