// demo_entry.h - the fixed product-composition boundary into the Demo.
//
// The Demo exposes one Microsoft x64 ABI entry, DemoStart32(), which mirrors
// the original DEMO.AS^ start32 flow. The product root binds it as a callback;
// generic host/mode code receives the callback instead of importing a Demo
// symbol. The host owns the arena and passes its unchanged base and size.

#pragma once
#include <cstdint>

// Stable callback type shared by exact/reference product composition roots.
// Called once after window, audio, and arena startup; returns product status.
typedef int (*VoodkaDemoEntryFn)(uint8_t* arenaBase, uint64_t arenaSize);

// Default VOODKA Demo entry. A product root may bind this to the callback type
// above; Engine host modules must not reference this symbol directly.
extern "C" int DemoStart32(uint8_t* arenaBase, uint64_t arenaSize);

// Progress hook the asm core may call; unused by default.
typedef void (*DemoProgressFn)(int part, uint32_t frame, uint32_t modpos);
extern "C" void DemoSetProgressHook(DemoProgressFn fn);
