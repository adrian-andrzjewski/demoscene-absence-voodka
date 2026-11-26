/* embedded_audio_module.cpp - prepare the borrowed module for Engine.Audio. */

#include "embedded_audio_module.h"

extern "C" VoodkaVpk1Status vk_demo_prepare_embedded_audio_module_v1(void) {
    static bool prepared = false;
    if (prepared) return VOODKA_VPK1_OK;

    const VoodkaVpk1Status status = voodka_decode_embedded_asset(
        2u, voodka_embedded_payload, voodka_embedded_payload_size,
        voodka_embedded_module_decoded, voodka_embedded_module_size);
    if (status == VOODKA_VPK1_OK) prepared = true;
    return status;
}
