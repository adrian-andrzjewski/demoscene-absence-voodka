// Compile the public ABI header as C as well as C++. Layout checks live in the
// header; this executable exists to keep C compatibility in the build graph.

#include "voodka_abi.h"
#include "demo_timeline_abi.h"
#include "demo_render_contract.h"

int main(void) {
    return sizeof(VoodkaAppStartupConfig) == 64u &&
                   offsetof(VoodkaAppStartupConfig, arenaReservedPrefixBytes) == 60u &&
                   sizeof(ProcessorekNevosolekDrawArgs) == 64u &&
                   sizeof(VoodkaVrWorldProfileV1) ==
                       VK_VR_WORLD_PROFILE_V1_SIZE &&
                   VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY == 10
               ? 0
               : 1;
}
