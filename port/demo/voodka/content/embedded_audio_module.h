/* Demo-owned preparation of the embedded tracker module for Engine.Audio. */

#ifndef VOODKA_DEMO_EMBEDDED_AUDIO_MODULE_H
#define VOODKA_DEMO_EMBEDDED_AUDIO_MODULE_H

#include "vpk1_decode.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Definitions are emitted by the generated NASM embedded runtime. */
extern const uint8_t voodka_embedded_payload[];
extern const uint32_t voodka_embedded_payload_size;
extern const uint32_t voodka_embedded_module_size;
extern uint8_t voodka_embedded_module_decoded[];

VoodkaVpk1Status vk_demo_prepare_embedded_audio_module_v1(void);

#ifdef __cplusplus
}
#endif

#endif
