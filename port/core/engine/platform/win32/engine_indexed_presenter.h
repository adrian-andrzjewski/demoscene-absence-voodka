// engine_indexed_presenter.h - synchronous indexed-frame Engine service.
#ifndef ENGINE_INDEXED_PRESENTER_H
#define ENGINE_INDEXED_PRESENTER_H

#include <stdint.h>
#include "render_state.h"

#ifdef __cplusplus
extern "C" {
#endif

// Exact-compatible assembly presenter wrapper. Target and palette storage are
// borrowed for this call; success is zero and failure is nonzero. Product
// policy, frame numbering, recording, and present ordering remain in Demo.
uint32_t voodka_engine_present_indexed_v1(
    const VoodkaRenderTargetViewV1* target,
    const VoodkaRenderPaletteViewV1* palette);

#ifdef __cplusplus
}
#endif

#endif // ENGINE_INDEXED_PRESENTER_H
