#include "audio_service_abi.h"
#include "engine_audio_contract.h"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

namespace {
constexpr uint32_t kStateCapacity = 20000;
constexpr uint32_t kTraceCapacity = 4096;
constexpr uint32_t kScratchCapacityFrames = 65536;
constexpr uint32_t kScratchFramesPerTick = 31;

bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "engine audio storage: %s\n", message);
    return condition;
}

EngineAudioModuleView make_view(const std::vector<uint8_t>& bytes) {
    return EngineAudioModuleView{
        ENGINE_AUDIO_MODULE_VIEW_SIZE,
        ENGINE_AUDIO_ABI_VERSION,
        bytes.data(),
        static_cast<uint32_t>(bytes.size()),
        0,
    };
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: engine_audio_storage_probe <module.mod>\n");
        return 2;
    }

    std::ifstream input(argv[1], std::ios::binary);
    if (!input) {
        std::fprintf(stderr, "engine audio storage: cannot open module\n");
        return 2;
    }
    std::vector<uint8_t> module((std::istreambuf_iterator<char>(input)), {});
    EngineAudioConfig config{
        ENGINE_AUDIO_CONFIG_SIZE,
        ENGINE_AUDIO_ABI_VERSION,
        ENGINE_AUDIO_PROFILE_FT2_14CH_44100_S16_STEREO,
        0,
    };

    AudioAssemblyStorage storage{};
    EngineAudioModuleView view = make_view(module);
    bool ok = check(engine_audio_storage_prepare(&view, &config, &storage) ==
                        ENGINE_AUDIO_STATUS_OK,
                    "real soundtrack storage initialization");
    ok &= check(storage.module == module.data() &&
                    storage.moduleSize == static_cast<uint32_t>(module.size()) &&
                    storage.stateFrames > 0 &&
                    storage.stateFrames <= kStateCapacity &&
                    storage.totalFrames > 0 && storage.orderCount > 0 &&
                    storage.rowsPerLoop > 0 &&
                    storage.rowsPerLoop <= kTraceCapacity &&
                    storage.maxTickFrames > 0 &&
                    storage.scratchFrames ==
                        storage.maxTickFrames * kScratchFramesPerTick &&
                    storage.scratchFrames <= kScratchCapacityFrames,
                "bounded populated storage descriptor");
    ok &= check(storage.tickStarts && storage.modposByTick &&
                    storage.tickTimesMs && storage.states &&
                    storage.ringSamples && storage.ringMarkers &&
                    storage.producerStates && storage.producerPcm &&
                    storage.producerHistory,
                "all Engine-owned storage views are present");

    if (storage.tickStarts && storage.modposByTick && storage.tickTimesMs) {
        ok &= check(storage.tickStarts[0] == 0 &&
                        storage.tickStarts[storage.stateFrames] ==
                            storage.totalFrames,
                    "cumulative frame table includes terminal frame");
        for (uint32_t i = 0; i < storage.stateFrames; ++i) {
            const bool timeWentBackwards = i + 1 < storage.stateFrames &&
                storage.tickTimesMs[i + 1] < storage.tickTimesMs[i];
            if (storage.tickStarts[i + 1] <= storage.tickStarts[i] ||
                timeWentBackwards) {
                ok &= check(false, "frame and time tables are monotonic");
                break;
            }
            if ((storage.modposByTick[i] >> 8) >= storage.orderCount) {
                ok &= check(false, "ModPos order remains inside module order table");
                break;
            }
        }
    }

    std::vector<uint8_t> oversized(ENGINE_AUDIO_MODULE_MAX_BYTES + 1u);
    EngineAudioModuleView oversizedView = make_view(oversized);
    AudioAssemblyStorage rejected{};
    ok &= check(engine_audio_storage_prepare(
                    &oversizedView, &config, &rejected) ==
                    ENGINE_AUDIO_STATUS_MODULE_TOO_LARGE,
                "oversized module rejected before table generation");
    ok &= check(rejected.module == nullptr && rejected.stateFrames == 0 &&
                    rejected.tickStarts == nullptr,
                "failed initialization leaves storage descriptor cleared");

    std::vector<uint8_t> truncated(1u);
    EngineAudioModuleView truncatedView = make_view(truncated);
    ok &= check(engine_audio_storage_prepare(
                    &truncatedView, &config, &rejected) ==
                    ENGINE_AUDIO_STATUS_INVALID_MODULE,
                "truncated module rejected by Engine parser");
    ok &= check(engine_audio_storage_prepare(
                    &view, &config, nullptr) ==
                    ENGINE_AUDIO_STATUS_INVALID_ARGUMENT,
                "null storage descriptor rejected without a write");
    ok &= check(engine_audio_storage_prepare(
                    &view, nullptr, &rejected) ==
                    ENGINE_AUDIO_STATUS_INVALID_ARGUMENT,
                "null config rejected with a cleared descriptor");
    ok &= check(rejected.module == nullptr && rejected.stateFrames == 0 &&
                    rejected.tickStarts == nullptr,
                "invalid config leaves storage descriptor cleared");

    if (ok) {
        std::printf("engine_audio_storage_probe: PASS states=%u frames=%u "
                    "orders=%u rows=%u scratch=%u\n",
                    storage.stateFrames, storage.totalFrames,
                    storage.orderCount, storage.rowsPerLoop,
                    storage.scratchFrames);
    }
    return ok ? 0 : 1;
}
