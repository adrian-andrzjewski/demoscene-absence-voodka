#ifndef VOODKA_DEMO_SCENE_IDS_H
#define VOODKA_DEMO_SCENE_IDS_H

#include <stdint.h>

// Renderer scene tags share the canonical Demo IDs and remain fixed-width at
// every C++/NASM boundary. The D01 catalog is the sole numeric source.
enum : uint32_t {
#define VK_SCENE(symbol, id, token, display, start, end, entry, token_label, display_label) \
    VK_RENDER_SCENE_P##id = id,
#define VK_CUE(scene, modpos, effect, label)
#include "../timeline/scene_catalog.def"
#undef VK_CUE
#undef VK_SCENE
};

#endif
