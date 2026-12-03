// platform_abi.h - the single narrow contract between the NASM demo core and
// the C++ Windows integration layer.
//
// The arena provider exposes a bounded byte region. Product-specific address
// interpretation and overlays are owned by their product compatibility layer.
//
// Timing:
//   waitVbl() emulates the VGA retrace tick (~70 Hz) via a high-res clock;
//   getFrameCounter() mirrors the original `ramki`. 
//
// Functions declared in this namespace are the private C++ reference-host
// API. Demo product and EOS compatibility C exports have separate headers.
// NASM sources must not import these C++ names directly.

#pragma once
#include <cstddef>
#include <cstdint>
#include "demo_product_abi.h"

namespace vk {

// Source-compatibility alias for the reference host and existing probes. The
// record itself is globally declared in the C-compatible product ABI header.
using AppStartupConfig = ::DemoProductStartupConfigV1;

// ---- arena memory ----------------------------------------------------------
uint8_t* arena();                     // base of the demo arena
uint64_t arenaSize();                 // capacity; zero until the arena is active
// Initialize a bounded arena with the product-selected, 16-byte-aligned
// reserved prefix; reject invalid/conflicting active configurations.
bool     platformInit(uint32_t reservedPrefixBytes);
void     platformShutdown();          // release the arena and archive
uint32_t arenaAlloc(uint32_t bytes);  // allocate zeroed block -> offset (linear)
void     arenaFree(uint32_t offset);  // no-op free (mark released)
// embedded data archive (vodka.dat): Load_internal_file equivalent.
// name is a NUL-terminated ASCII path (e.g. "voodka.dat"). Returns offset
// into arena, or 0 on failure.
uint32_t loadInternalFile(const char* name);
// Validated staging view before loadInternalFile; arena-backed view afterward.
// Reacquire after loading and do not retain it past platformShutdown().
const void* archiveBytes();
size_t      archiveSize();

// ---- indexed presentation dimensions / palette ----------------------------
enum { kScreenW = 320, kScreenH = 200, kFramebufferBytes = kScreenW * kScreenH };
enum { kPaletteBytes = 768 };
bool initPresent(void* hwnd, int w, int h); // create D3D11 swapchain + resources
void shutdownPresent();                       // release all D3D11 resources
void setAssemblyPresenter(bool enabled);     // reference selector; production is assembly-only
void setPalette(const uint8_t r[256], const uint8_t g[256], const uint8_t b[256]);
void currentPalette(uint8_t out[768]);  // copy the current raw 6-bit VGA palette
void presentFrame();                      // palette+frame -> D3D11 -> present
void recInit(const char* dir);            // enable deterministic frame recording
#if defined(VOODKA_REFERENCE_BUILD)
void profileInit(const char* dir);       // stage metrics without frame dumps
void recSetModPosWindow(uint32_t enabled, uint32_t first, uint32_t last,
                        uint32_t stopAfterLast);
void diagSetNonuniformPaletteTransition(uint32_t modpos);
void diagSetPresentedReadbackModPos(uint32_t modpos);
void diagSetPresentedReadbackPresentIndex(uint32_t presentIndex);
void diagSetPresentedReadbackPaletteHash(uint64_t paletteHash);
void diagSetPresentedWhitePaletteReadback(uint32_t modpos);
#endif
void recClose();

// Presentation self-test: fills the arena framebuffer with a known pattern
// and uploads a known palette, bypassing the demo, so the GPU readback can
// be compared 1:1 against the expected image to isolate presentation bugs.
void selfTestPattern();

// Presentation diagnostics: when enabled, after each present the swapchain
// back buffer is copied back to CPU and, along with the source framebuffer
// and palette, saved to files for byte-level validation of the display path.
void diagReadbackInit(const char* dir);   // start readback capture into dir
void diagReadbackShutdown();
bool diagReadbackEnabled();

// ---- host timing -----------------------------------------------------------
bool     timerInit();          // initialize the shared QPC epoch and 70 Hz clock
uint64_t getFrameCounter();   // absolute completed emulated retrace ticks
void     waitVbl();           // block for the next pacing boundary
uint64_t getQpcUs();          // monotonic microseconds since timerInit

// ---- pause / resume (Space key) ----------------------------------------------
bool isPaused();            // current pause state (1 = paused)
void pauseToggle();         // toggle pause (WndProc Space key-down edge)

// ---- input -----------------------------------------------------------------
// PC scancode -> pressed (1)/released(0), mirrors EOS Key_Map.
bool inputInit(void* hwnd);       // start Engine's global ESC worker
bool inputShutdown();             // stop and join; false preserves state for retry
int  isKeyDown(int scancode);
void updateInput();           // pump Win32 messages; call each frame
void keyDown(uint8_t sc);     // Win32 WndProc hook
void keyUp(uint8_t sc);
void keyReset();
uint8_t* rawKeyMap();
void clearEscapeQueue();
bool escapeQueued();

// ---- lifecycle / quit ---------------------------------------------------------
// The demo core runs on the main thread (DemoStart32), so a window-close
// (WM_CLOSE -> WM_DESTROY -> PostQuitMessage) lands in updateInput() as a
// WM_QUIT message. It is recorded here; the per-frame choke points
// (waitVbl / presentFrame) observe it and run a full deterministic teardown.
void requestQuit();          // mark a quit request (earliest source wins)
bool quitRequested();        // ESC or a window-close is pending
void resetSelectors();       // release the emulated selector table

// ---- audio (project-owned tracker and mixer) ---------------------------------
int  audioInit(const char* modFilePath, int sampleRate);
void audioShutdown();
int  audioPlay();
int  audioStop();
uint32_t getModPos();         // Get_Info: song-position scalar for sync
uint32_t getModLength();      // total positions, for calibration
double   audioElapsedSec();   // monotonic playback elapsed seconds (audio clock)
void     audioPump();         // must be called periodically from main loop

// ---- seeking ----------------------------------------------------------------
// The demo timeline is ModPos as reported by the original EOS Get_Info: an
// order-list position in the high byte and a pattern ROW in the low byte, i.e.
//   ModPos = (orderIndex << 8) | row    (order index = position in the order list)
// This is the authoritative clock every ported scene compares against (e.g.
// swiatynia city exits at ModPos > 0xB3F, torus ustep village starts at
// 0x1400, ...). It is monotonic across module loops by adding `orders * 256`
// (== rowsPerLoop * 4) per loop. Seek can be
// expressed in several units:
//   audioSeekRows(modpos) : absolute ModPos ((order<<8)|row). Primary API.
//   audioSeekMs(ms)       : milliseconds from module start (incl. loops).
//   audioSeekOrder(order) : order-list index (pattern start, row 0).
// All return the actual ModPos ((order<<8)|row) reached, or 0 on failure. After
// a seek, getModPos() and the running demo both start from the new point,
// keeping audio and visuals synchronized regardless of entry position.
uint32_t audioSeekRows(uint32_t modpos);
uint32_t audioSeekMs(int ms);
uint32_t audioSeekOrder(int order);

// ---- audio self-check (--audiocheck) ----------------------------------------
// Exercise init/load/playback for `seconds`, verify tempo accuracy, audio-video
// drift and dropouts, log a full report. Returns 0 (pass) / nonzero (fail).
int  audioSelfCheck(int seconds);

// ---- logging ---------------------------------------------------------------
void logInit(const uint16_t* basename); // open caller-selected executable sidecar
void logPrint(const char* fmt, ...);      // printf-style to debugger+file
void logFlush();
void logShutdown();                    // flush, close file, delete lock

// ---- shutdown / exit ---------------------------------------------------------
// Deterministic wind-down, identical to the end-of-demo path. The shipped
// target owns the coordinator and quit handoff in demo_shutdown.asm; the
// reference target retains the C++ implementation as the differential oracle.
// Both paths stop and join input/audio workers, close recording/readback
// outputs, release D3D11/selector/arena state, destroy the window, and close
// the log. shutdownAndExit() additionally terminates the process so nothing
// outlives the closed window or assembly demo stack.
void shutdownAll();          // release all subsystems (safe on normal exit)
void shutdownAndExit();      // shutdownAll() then terminate the process

}  // namespace vk
