// scene_names.h - C++ view of the Demo-owned scene catalog.
#pragma once

#include <cstddef>
#include <cstdint>

namespace vk {

enum class SceneId : uint8_t {
#define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label) \
    symbol = id,
#define VK_CUE(scene, modpos, effect, label)
#include "../demo/voodka/timeline/scene_catalog.def"
#undef VK_CUE
#undef VK_SCENE
};

struct SceneDefinition {
    SceneId id;
    const char* token;
    const char* name;
    uint32_t startModPos;
    uint32_t endModPos;
    const char* entrySymbol;
};

constexpr SceneDefinition kSceneCatalog[] = {
#define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label) \
    {SceneId::symbol, token, display, start, end, #entry},
#define VK_CUE(scene, modpos, effect, label)
#include "../demo/voodka/timeline/scene_catalog.def"
#undef VK_CUE
#undef VK_SCENE
};

constexpr size_t kSceneCatalogCount =
    sizeof(kSceneCatalog) / sizeof(kSceneCatalog[0]);

constexpr bool sceneCatalogIsOrdered() {
    if (kSceneCatalogCount != 8) return false;
    for (size_t i = 0; i < kSceneCatalogCount; ++i) {
        if (static_cast<uint8_t>(kSceneCatalog[i].id) != i + 1 ||
            kSceneCatalog[i].startModPos >= kSceneCatalog[i].endModPos)
            return false;
        if (i + 1 < kSceneCatalogCount &&
            kSceneCatalog[i].endModPos != kSceneCatalog[i + 1].startModPos)
            return false;
    }
    return true;
}
static_assert(sceneCatalogIsOrdered(),
              "scene IDs and ModPos handoffs must remain contiguous");

constexpr const SceneDefinition* sceneDefinition(SceneId id) {
    for (const auto& scene : kSceneCatalog) {
        if (scene.id == id) return &scene;
    }
    return nullptr;
}

constexpr const char* sceneName(SceneId id) {
    const SceneDefinition* scene = sceneDefinition(id);
    return scene ? scene->name : "unknown scene";
}

constexpr uint32_t sceneStartModPos(SceneId id) {
    const SceneDefinition* scene = sceneDefinition(id);
    return scene ? scene->startModPos : 0;
}

constexpr uint32_t sceneEndModPos(SceneId id) {
    const SceneDefinition* scene = sceneDefinition(id);
    return scene ? scene->endModPos : 0;
}

constexpr int scenePart(SceneId id) {
    return static_cast<int>(id);
}

inline bool sceneTokenEquals(const char* token, const char* expected) {
    if (!token || !expected) return false;
    while (*token && *expected) {
        char a = *token++;
        char b = *expected++;
        if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
        if (a == '_') a = '-';
        if (b == '_') b = '-';
        if (a != b) return false;
    }
    return *token == 0 && *expected == 0;
}

inline int scenePartFromToken(const char* token) {
    if (!token) return 0;
    for (const auto& scene : kSceneCatalog) {
        if (sceneTokenEquals(token, scene.token)) return scenePart(scene.id);
    }
    return 0;
}

} // namespace vk
