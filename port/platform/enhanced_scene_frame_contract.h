#ifndef VOODKA_ENHANCED_SCENE_FRAME_CONTRACT_H
#define VOODKA_ENHANCED_SCENE_FRAME_CONTRACT_H

#include "../demo/voodka/render/demo_render_contract.h"
#include "enhanced_renderer.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace voodka::enhanced::scene_frame {

struct ContractStorage {
    VoodkaRenderFrameDescV1 frame{};
    VoodkaRenderTargetViewV1 target{};
    VoodkaRenderPaletteViewV1 palette{};
    VoodkaRenderSceneProfileV1 profile{};
    std::array<VoodkaRenderTextureViewV1,
               VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY> textures{};
    std::array<VoodkaRenderMaterialViewV1,
               VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY> materials{};
    std::array<VoodkaEnhancedTextureViewV1,
               VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY> enhancedTextures{};
    std::array<VoodkaEnhancedSamplerStateV1,
               VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY> enhancedSamplers{};
    uint32_t enhancedTextureMask = 0;
};

void build(ContractStorage& contract,
           const VoodkaRenderFrameContext& frameContext,
           uint32_t sceneId, uint32_t modPos, uint32_t retraceDelta,
           const uint64_t* textureBases, uint32_t textureCount,
           const VoodkaVrWorldProfileV1& worldProfile,
           uint64_t targetAddress, uint64_t targetBytes, uint64_t frameId,
           const uint8_t* paletteRgb6, size_t paletteByteLength,
           uint64_t paletteEpoch, uint32_t outputMode);

} // namespace voodka::enhanced::scene_frame

#endif
