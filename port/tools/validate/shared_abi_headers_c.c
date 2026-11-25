// Compile Engine and Demo boundary headers as C as well as C++. This keeps
// each owner contract's C compatibility in the build graph.

#include "engine_memory_abi.h"
#include "engine_indexed_presenter.h"
#include "demo_product_abi.h"
#include "textured_triangle_raster_abi.h"
#include "engine_audio_contract.h"
#include "engine_audio_pcm_stream.h"
#include "engine_audio_runtime.h"
#include "engine_window_title.h"
#include "engine_file_writer.h"
#include "engine_window.h"
#include "engine_input_win32.h"
#include "demo_compatibility_abi.h"
#include "demo_timeline_abi.h"
#include "demo_render_contract.h"

int demo_compatibility_abi_header_cpp_probe(void);

int main(void) {
    return sizeof(wchar_t) == 2u &&
                   sizeof(EngineFileWriterHandle) == sizeof(void*) &&
                   sizeof(EngineWindowCreateInfoV1) == 64u &&
                   offsetof(EngineWindowCreateInfoV1, event_callback) == 48u &&
                   sizeof(EngineWindowGeometryV1) == 32u &&
                    sizeof(EngineInputAutomationConfigV1) == 32u &&
                    offsetof(EngineInputAutomationConfigV1, window) == 24u &&
                   sizeof(DemoProductStartupConfigV1) == 64u &&
                   offsetof(DemoProductStartupConfigV1, arenaReservedPrefixBytes) == 60u &&
                   sizeof(DemoP4RasterTriangleArgsV1) == 64u &&
                   sizeof(VoodkaVrWorldProfileV1) ==
                       VK_VR_WORLD_PROFILE_V1_SIZE &&
                   VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY == 10 &&
                    sizeof(EngineAudioModuleView) == 24 &&
                    sizeof(EngineAudioConfig) == 16 &&
                    sizeof(EngineAudioModuleInfo) == 24 &&
                    ENGINE_AUDIO_PROFILE_FT2_14CH_44100_S16_STEREO == 1 &&
                    sizeof(EngineAudioRuntimeInfo) == ENGINE_AUDIO_RUNTIME_INFO_SIZE &&
                    offsetof(EngineAudioRuntimeInfo, elapsed_seconds) == 32 &&
                    sizeof(EngineAudioSeekResult) == ENGINE_AUDIO_SEEK_RESULT_SIZE &&
                    offsetof(EngineAudioSeekResult, reached_modpos) == 16 &&
                   demo_compatibility_abi_header_cpp_probe() == 0
               ? 0
               : 1;
}
