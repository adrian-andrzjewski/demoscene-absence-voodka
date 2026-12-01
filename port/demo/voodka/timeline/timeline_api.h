// timeline_api.h - Demo-owned scene progress and frame-trace interfaces.
#pragma once

#include <cstdint>

namespace vk {

// Optional frame-level A/V witness. Values are sampled by the Demo progress
// adapter from the existing Engine clock and audio services.
void timelineInit(const char* path);
void timelineFrame(uint64_t frame, uint64_t qpcUs, uint32_t modpos);
void timelineClose();

#if defined(VOODKA_REFERENCE_BUILD)
// Reference-only replay stimulus for deterministic scene validation.
bool timelineReplayInit(const char* path, bool fast);
bool timelineReplayModPos(uint64_t frame, uint32_t* modpos);
bool timelineReplayFast();

// Optional, bounded event tape for scenes that sample ModPos multiple times
// between frame-boundary timeline rows. Capture and replay are mutually
// exclusive and exist only in the C++ Reference host.
bool timelineModPosReadTraceInit(const char* capturePath,
                                 const char* replayPath);
uint32_t timelineModPosReadLive(uint32_t modpos);
bool timelineReplayModPosRead(uint32_t* modpos);
bool timelineModPosReadTraceClose();
#endif

// Scene progress is sampled once after each logical frame wait. The reference
// presenter uses the retained ModPos for the frame that is being presented.
void progressInit(void* hwnd);
void progressUpdate();
#if defined(VOODKA_REFERENCE_BUILD)
uint32_t currentFrameModPos();
#endif

} // namespace vk
