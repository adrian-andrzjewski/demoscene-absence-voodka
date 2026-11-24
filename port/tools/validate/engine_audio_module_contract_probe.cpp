// engine_audio_module_contract_probe.cpp - public Engine.Audio input contract.

#include "engine_audio_contract.h"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

namespace {

bool readFile(const char* path, std::vector<uint8_t>* bytes) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return false;
    bytes->assign(std::istreambuf_iterator<char>(input),
                  std::istreambuf_iterator<char>());
    return !bytes->empty() && bytes->size() <= UINT32_MAX;
}

bool check(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "engine audio contract: %s\n", message);
    return condition;
}

bool rejects(const EngineAudioModuleView* module,
             const EngineAudioConfig* config,
             EngineAudioStatus expected,
             EngineAudioModuleInfo* info) {
    *info = {};
    return engine_audio_module_validate(module, config, info) == expected &&
           info->struct_size == 0 && info->module_bytes == 0;
}

} // namespace

int main(int argc, char** argv) {
    static_assert(sizeof(EngineAudioModuleView) == 24);
    static_assert(sizeof(EngineAudioConfig) == 16);
    static_assert(sizeof(EngineAudioModuleInfo) == ENGINE_AUDIO_MODULE_INFO_SIZE);

    if (argc != 2) {
        std::fprintf(stderr,
                     "usage: engine_audio_module_contract_probe <module.mod>\n");
        return 2;
    }

    std::vector<uint8_t> bytes;
    if (!readFile(argv[1], &bytes)) {
        std::fprintf(stderr, "engine audio contract: cannot read module\n");
        return 1;
    }

    EngineAudioConfig config{
        ENGINE_AUDIO_CONFIG_SIZE,
        ENGINE_AUDIO_ABI_VERSION,
        ENGINE_AUDIO_PROFILE_FT2_14CH_44100_S16_STEREO,
        0};
    EngineAudioModuleView view{
        ENGINE_AUDIO_MODULE_VIEW_SIZE,
        ENGINE_AUDIO_ABI_VERSION,
        bytes.data(),
        static_cast<uint32_t>(bytes.size()),
        0};
    EngineAudioModuleInfo info{};

    bool ok = true;
    const uint32_t valid = engine_audio_module_validate(&view, &config, &info);
    ok &= check(valid == ENGINE_AUDIO_STATUS_OK &&
                    info.struct_size == ENGINE_AUDIO_MODULE_INFO_SIZE &&
                    info.abi_version == ENGINE_AUDIO_ABI_VERSION &&
                    info.module_bytes == bytes.size() &&
                    info.channel_count == 14 && info.order_count > 0 &&
                    info.rows_per_loop == info.order_count * 64,
                "canonical module validates under the fixed playback profile");
    const EngineAudioModuleInfo canonicalInfo = info;

    ok &= check(rejects(nullptr, &config, ENGINE_AUDIO_STATUS_INVALID_ARGUMENT,
                        &info),
                "null module view has a typed argument failure");
    ok &= check(rejects(&view, nullptr, ENGINE_AUDIO_STATUS_INVALID_ARGUMENT,
                        &info),
                "null configuration has a typed argument failure");
    ok &= check(engine_audio_module_validate(&view, &config, nullptr) ==
                    ENGINE_AUDIO_STATUS_INVALID_ARGUMENT,
                "null info output has a typed argument failure");

    EngineAudioModuleView badView = view;
    badView.data = nullptr;
    ok &= check(rejects(&badView, &config, ENGINE_AUDIO_STATUS_INVALID_VIEW,
                        &info),
                "null data pointer is rejected");
    badView = view;
    badView.byte_size = 0;
    ok &= check(rejects(&badView, &config, ENGINE_AUDIO_STATUS_INVALID_VIEW,
                        &info),
                "zero byte length is rejected");
    badView = view;
    badView.struct_size = ENGINE_AUDIO_MODULE_VIEW_SIZE - 4;
    ok &= check(rejects(&badView, &config, ENGINE_AUDIO_STATUS_INVALID_VIEW,
                        &info),
                "incompatible module view size is rejected");
    badView = view;
    badView.abi_version = ENGINE_AUDIO_ABI_VERSION + 1;
    ok &= check(rejects(&badView, &config, ENGINE_AUDIO_STATUS_INVALID_VIEW,
                        &info),
                "incompatible module view version is rejected");
    badView = view;
    badView.flags = 1;
    ok &= check(rejects(&badView, &config, ENGINE_AUDIO_STATUS_INVALID_VIEW,
                        &info),
                "unknown module view flags are rejected");
    badView = view;
    badView.byte_size = ENGINE_AUDIO_MODULE_MAX_BYTES + 1;
    ok &= check(rejects(&badView, &config,
                        ENGINE_AUDIO_STATUS_MODULE_TOO_LARGE, &info),
                "oversized module is rejected before parser access");

    EngineAudioConfig badConfig = config;
    badConfig.struct_size = ENGINE_AUDIO_CONFIG_SIZE - 4;
    ok &= check(rejects(&view, &badConfig,
                        ENGINE_AUDIO_STATUS_UNSUPPORTED_CONFIG, &info),
                "incompatible configuration size is rejected");
    badConfig = config;
    badConfig.abi_version = ENGINE_AUDIO_ABI_VERSION + 1;
    ok &= check(rejects(&view, &badConfig,
                        ENGINE_AUDIO_STATUS_UNSUPPORTED_CONFIG, &info),
                "incompatible configuration version is rejected");
    badConfig = config;
    badConfig.reserved = 1;
    ok &= check(rejects(&view, &badConfig,
                        ENGINE_AUDIO_STATUS_UNSUPPORTED_CONFIG, &info),
                "nonzero reserved configuration field is rejected");
    badConfig = config;
    badConfig.profile_id = 0x7fffffffu;
    ok &= check(rejects(&view, &badConfig,
                        ENGINE_AUDIO_STATUS_UNSUPPORTED_PROFILE, &info),
                "unknown playback profile is rejected");

    std::vector<uint8_t> malformed = bytes;
    malformed[1080] ^= 1;
    EngineAudioModuleView malformedView = view;
    malformedView.data = malformed.data();
    ok &= check(rejects(&malformedView, &config,
                        ENGINE_AUDIO_STATUS_INVALID_MODULE, &info),
                "invalid MOD signature is reported as an invalid module");

    if (!ok) return 1;
    std::printf("engine_audio_module_contract_probe: PASS bytes=%u orders=%u rows=%u profile=%u\n",
                canonicalInfo.module_bytes, canonicalInfo.order_count,
                canonicalInfo.rows_per_loop, config.profile_id);
    return 0;
}
