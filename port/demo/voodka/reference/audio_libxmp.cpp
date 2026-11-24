// audio_libxmp.cpp - reference music path via vendored libxmp and Engine.Win32.
// Scenes sync to the module position via getModPos(); production uses assembly.
//
// NOTE: exact Sound Blaster mixing/filters are not bit-reproducible; this is
// an unavoidable difference. Position/timing sync is preserved.
//
// Engine.Win32 owns the event-driven WASAPI stream, endpoint negotiation,
// render worker, conversion to endpoint PCM/float, and device counters. This
// Demo.Reference module supplies signed-16 stereo frames and keeps libxmp,
// ModPos policy, seeking, and headless timeline advancement.

#include "platform_abi.h"
#include "timeline_api.h"
#include "engine_audio_pcm_stream.h"
#include <windows.h>
#include <xmp.h>
#include <cstdio>
#include <cstring>
#include <vector>

namespace vk {

namespace {
constexpr int kSampleRate = 44100;
constexpr int kChannels   = 2;
constexpr uint32_t kBufferDurationMs = 60;

xmp_context g_xmp = nullptr;
bool        g_xmpCsInitialized = false;
EngineAudioPcmStream* g_pcmStream = nullptr;
bool        g_pcmStreamRunning = false;
volatile long g_playing = 0;
volatile long g_order = 0, g_row = 0;
volatile long g_posBase = 0;          // rows accumulated across module loops
volatile long g_prevOrder = -1;       // for loop-wrap detection
volatile long g_rowsPerLoop = 0;      // rows in one full pass of the order list
CRITICAL_SECTION g_xmpCs = {};   // serializes ALL libxmp access (not thread-safe)

// diagnostics / self-check counters
bool g_asmAudioRequested = false;

// monotonic played-time bookkeeping (main-thread only: audioPump/seek/self-check)
long   g_loops = 0;       // whole passes completed since (re)start
double g_playedBase = 0;  // seconds accumulated across loops
double g_playedNow = 0;   // last known monotonic played-seconds

static bool queryPcmStreamInfo(EngineAudioPcmStreamInfoV1* info) {
    if (!info || !g_pcmStream) return false;
    *info = {};
    info->struct_size = ENGINE_AUDIO_PCM_STREAM_INFO_SIZE;
    info->abi_version = ENGINE_AUDIO_PCM_STREAM_ABI_VERSION;
    return engine_audio_pcm_stream_get_info(g_pcmStream, info) ==
           ENGINE_AUDIO_PCM_STREAM_OK;
}
}

void audioSetAssemblyMode(bool enabled) {
    g_asmAudioRequested = enabled;
}

uint32_t getModLength() {
    if (g_asmAudioRequested) return ::vk_audio_backend_mod_length();
    if (!g_xmp) return 0;
    xmp_module_info mi;
    EnterCriticalSection(&g_xmpCs);
    xmp_get_module_info(g_xmp, &mi);
    LeaveCriticalSection(&g_xmpCs);
    return mi.mod ? mi.mod->len : 0;
}

static void logModuleInfo() {
    xmp_module_info mi;
    EnterCriticalSection(&g_xmpCs);
    xmp_get_module_info(g_xmp, &mi);
    LeaveCriticalSection(&g_xmpCs);
    if (!mi.mod) return;
    logPrint("[audio] module \"%s\", type=%s, %d ch, %d orders, %d ins, %d pat\n",
             mi.mod->name, mi.mod->type, mi.mod->chn, mi.mod->len,
             mi.mod->ins, mi.mod->pat);
}

// rowsPerLoop: the number of pattern-rows in one full pass of the order list.
// Computed once after the module is loaded (libxmp data is immutable after
// load). Falls back to len*64 for safety.
static void computeRowsPerLoop() {
    if (!g_xmp) return;
    xmp_module_info mi;
    EnterCriticalSection(&g_xmpCs);
    xmp_get_module_info(g_xmp, &mi);
    if (mi.mod) {
        long total = 0;
        for (int i = 0; i < mi.mod->len; i++) {
            int p = mi.mod->xxo[i];
            if (p >= 0 && p < mi.mod->pat && mi.mod->xxp[p])
                total += mi.mod->xxp[p]->rows;
            else
                total += 64;   // unknown pattern: assume classic MOD 64 rows
        }
        _InterlockedExchange(&g_rowsPerLoop, total ? total : (long)mi.mod->len * 64);
    } else {
        _InterlockedExchange(&g_rowsPerLoop, (long)getModLength() * 64);
    }
    LeaveCriticalSection(&g_xmpCs);
}

// ---------------------------------------------------------------------------
// Seeking
// ---------------------------------------------------------------------------
// The demo timeline is the original EOS ModPos: (orderIndex << 8) | row.
// That is, the order-list index lives in the high byte and the pattern row in
// the low byte, so each order advances ModPos by 256 units (rows 0..63 land in
// 0x00..0x3F, leaving 0x40..0xFF as "one-past-the-end" boundary markers used by
// the part-window constants like 0x0B40). One full loop of the order list
// therefore spans rowsPerLoop * 4 ModPos units (rowsPerLoop/64 orders * 256).

// ModPos units spanned by one full pass of the order list.
static long modPosPerLoop() {
    long rpl = _InterlockedOr(&g_rowsPerLoop, 0);
    if (rpl <= 0) rpl = (long)getModLength() * 64;
    return rpl * 4;
}

// Convert an absolute ModPos ((order<<8)|row, possibly across loops) into the
// equivalent cumulative row count used internally by libxmp seeking.
static uint32_t modPosToRows(uint32_t mp) {
    long mpl = modPosPerLoop();
    if (mpl <= 0) return mp;
    long loop = (long)(mp / (uint32_t)mpl);
    long rest = (long)(mp % (uint32_t)mpl);
    long order = rest >> 8;
    long rowOff = rest & 0xff;      // may exceed 63 for "past-the-end" markers
    long rpl = _InterlockedOr(&g_rowsPerLoop, 0);
    if (rpl <= 0) rpl = (long)getModLength() * 64;
    return (uint32_t)((loop * rpl) + (order * 64) + rowOff);
}

// Break a cumulative row count into (loop, order, row). Returns true if resolvable.
static bool splitRows(uint32_t rows, long* loopOut, long* orderOut, long* rowOut) {
    long rpl = _InterlockedOr(&g_rowsPerLoop, 0);
    if (rpl <= 0) rpl = (long)getModLength() * 64;
    if (rpl <= 0) return false;
    long loop = (long)(rows / (uint32_t)rpl);
    long rest = (long)(rows % (uint32_t)rpl);

    xmp_module_info mi;
    EnterCriticalSection(&g_xmpCs);
    xmp_get_module_info(g_xmp, &mi);
    bool ok = false;
    if (mi.mod && mi.mod->len > 0) {
        long acc = 0;
        for (int o = 0; o < mi.mod->len; o++) {
            int p = mi.mod->xxo[o];
            long orderRows = (p >= 0 && p < mi.mod->pat && mi.mod->xxp[p])
                            ? mi.mod->xxp[p]->rows : 64;
            if (rest < acc + orderRows) {
                *loopOut = loop;
                *orderOut = o;
                *rowOut = rest - acc;
                ok = true;
                break;
            }
            acc += orderRows;
        }
        if (!ok && mi.mod->len > 0) {          // target at/after end of a pass
            *loopOut = loop == 0 ? 0 : loop;   // clamp into the last order
            *orderOut = mi.mod->len - 1;
            int p = mi.mod->xxo[*orderOut];
            long lastRows = (p >= 0 && p < mi.mod->pat && mi.mod->xxp[p])
                            ? mi.mod->xxp[p]->rows : 64;
            *rowOut = lastRows - 1;
            ok = true;
        }
    }
    LeaveCriticalSection(&g_xmpCs);
    return ok;
}

static bool seekRowsInternal(uint32_t rows) {
    long loop, order, row;
    if (!splitRows(rows, &loop, &order, &row)) return false;

    EnterCriticalSection(&g_xmpCs);
    xmp_set_position(g_xmp, (int)order);
    xmp_set_row(g_xmp, (int)row);
    LeaveCriticalSection(&g_xmpCs);

    InterlockedExchange(&g_posBase, loop * modPosPerLoop());
    InterlockedExchange(&g_prevOrder, order);
    InterlockedExchange(&g_order, order);
    InterlockedExchange(&g_row, row);
    return true;
}

uint32_t audioSeekRows(uint32_t mp) {
    if (g_asmAudioRequested) return ::vk_audio_backend_seek_rows(mp);
    if (!g_xmp) return 0;
    if (!seekRowsInternal(modPosToRows(mp))) return 0;
    return getModPos();                 // reached ModPos (original encoding)
}

uint32_t audioSeekOrder(int order) {
    if (g_asmAudioRequested) return ::vk_audio_backend_seek_order(order);
    if (!g_xmp) return 0;
    if (!seekRowsInternal(modPosToRows((uint32_t)((long)order << 8)))) return 0;
    return getModPos();                 // order start, row 0
}

uint32_t audioSeekMs(int ms) {
    if (g_asmAudioRequested) return ::vk_audio_backend_seek_ms(ms);
    if (!g_xmp) return 0;
    xmp_frame_info fi;
    EnterCriticalSection(&g_xmpCs);
    xmp_seek_time(g_xmp, ms);
    xmp_get_frame_info(g_xmp, &fi);
    LeaveCriticalSection(&g_xmpCs);
    if (modPosPerLoop() <= 0) return 0;
    long loop = 0;
    if (fi.total_time > 0 && ms > fi.total_time) {
        loop = ms / fi.total_time;
    }
    long base = loop * modPosPerLoop();
    InterlockedExchange(&g_posBase, base);
    InterlockedExchange(&g_prevOrder, fi.pos);
    InterlockedExchange(&g_order, fi.pos);
    InterlockedExchange(&g_row, fi.row);
    g_playedBase = loop * (fi.total_time > 0 ? fi.total_time * 0.001 : 1.0);
    g_loops = loop;
    return (uint32_t)(base + ((fi.pos << 8) | fi.row));
}

// ---------------------------------------------------------------------------
// Output plumbing
// ---------------------------------------------------------------------------
// Engine.Win32 owns the event-driven WASAPI endpoint and passes this callback a
// borrowed interleaved S16 buffer. libxmp consumes exactly
// frames*kChannels*sizeof(int16_t) bytes.
// ---------------------------------------------------------------------------
static uint32_t fillReferencePcm(void*, int16_t* dst, uint32_t frames) {
    const size_t sampleCount = static_cast<size_t>(frames) * kChannels;
    const size_t bytes = sampleCount * sizeof(int16_t);
    // Paused: keep the device fed with silence but DO NOT advance libxmp, so
    // the music (and ModPos) freeze at the exact current position/row. Resume
    // then continues seamlessly from that note.
    if (!InterlockedCompareExchange(&g_playing, 0, 0) || isPaused()) {
        memset(dst, 0, bytes);
        return ENGINE_AUDIO_PCM_FILL_OK;
    }

    EnterCriticalSection(&g_xmpCs);
    const int result = xmp_play_buffer(g_xmp, dst, static_cast<int>(bytes), 0);
    if (result != 0) {
        InterlockedExchange(&g_playing, 0);
        memset(dst, 0, bytes);
    }
    LeaveCriticalSection(&g_xmpCs);
    return result == 0 ? ENGINE_AUDIO_PCM_FILL_OK
                       : ENGINE_AUDIO_PCM_FILL_FAILED;
}

// ---------------------------------------------------------------------------
// Pump / position
// ---------------------------------------------------------------------------
void audioPump() {
    if (g_asmAudioRequested) {
        ::vk_audio_backend_pump();
        return;
    }
    if (!g_xmp) return;
    if (!InterlockedCompareExchange(&g_playing, 1, 0)) return;

    if (!g_pcmStreamRunning && !isPaused()) {
        // Headless mode (VOODKA_NOAUDIO or no audio device): no WASAPI render
        // thread, so advance the module manually at ~playback rate so the
        // timeline (ModPos) keeps moving for scene testing/--audiocheck.
        // (Skipped while paused so the timeline freezes like real audio.)
        static int64_t lastQpc = 0;
        static bool first = true;
        int64_t now = 0, freq = 0;
        QueryPerformanceCounter((LARGE_INTEGER*)&now);
        QueryPerformanceFrequency((LARGE_INTEGER*)&freq);
        if (first) { lastQpc = now; first = false; }
        int64_t elapsedUs = (now - lastQpc) * 1000000 / freq;
        lastQpc = now;
        if (elapsedUs > 0) {
            int frames = (int)(elapsedUs * kSampleRate / 1000000);
            if (frames > 0) {
                EnterCriticalSection(&g_xmpCs);
                static short silent[8192];
                while (frames > 0) {
                    int n = frames > 4096 ? 4096 : frames;
                    if (xmp_play_buffer(g_xmp, silent, n * kChannels * sizeof(short), 0) != 0)
                        break;
                    frames -= n;
                }
                LeaveCriticalSection(&g_xmpCs);
            }
        }
    }

    xmp_frame_info fi;
    EnterCriticalSection(&g_xmpCs);
    xmp_get_frame_info(g_xmp, &fi);
    LeaveCriticalSection(&g_xmpCs);

    // cumulative song position: when the order list wraps back to a lower
    // order, add one full loop of ModPos units so ModPos stays monotonic.
    long prev = _InterlockedOr(&g_prevOrder, 0);
    if (prev >= 0 && fi.pos < prev) {
        long mpl = modPosPerLoop();
        if (mpl > 0)
            _InterlockedExchange(&g_posBase, _InterlockedOr(&g_posBase, 0) + mpl);
        g_loops++;
        if (fi.total_time > 0) g_playedBase += fi.total_time * 0.001;
    }
    _InterlockedExchange(&g_prevOrder, fi.pos);
    InterlockedExchange(&g_order, fi.pos);
    InterlockedExchange(&g_row, fi.row);
    g_playedNow = g_playedBase + fi.time * 0.001;
}

uint32_t getModPos() {
#if defined(VOODKA_REFERENCE_BUILD)
    uint32_t replayedModPos = 0;
    if (timelineReplayModPos(getFrameCounter(), &replayedModPos))
        return replayedModPos;
#endif
    if (g_asmAudioRequested) return ::vk_audio_backend_modpos();
    long base = _InterlockedOr(&g_posBase, 0);
    long o = _InterlockedOr(&g_order, 0), r = _InterlockedOr(&g_row, 0);
    // original-encoding ModPos: (orderIndex << 8) | row, monotonic across loops
    uint32_t pos = (uint32_t)(base + ((o << 8) | r));
    static long hb = 0;
    if ((hb++ & 0x1ff) == 0)
        logPrint("[audio] ModPos=%u (order=%ld row=%ld base=%ld)\n", pos, o, r, base);
    return pos;
}

static double getPlayedSeconds() {
    return g_playedNow;
}

double audioElapsedSec() {
    if (g_asmAudioRequested) return ::vk_audio_backend_elapsed_seconds();
    return getPlayedSeconds();
}

// ---------------------------------------------------------------------------
// Init / shutdown
// ---------------------------------------------------------------------------
static bool loadModule(const char* modPath) {
    FILE* f = nullptr;
    if (fopen_s(&f, modPath, "rb") != 0 || !f) {
        logPrint("[audio] cannot open %s\n", modPath);
        return false;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    std::vector<uint8_t> buf((size_t)sz);
    size_t rd = fread(buf.data(), 1, (size_t)sz, f);
    fclose(f);
    if (rd != (size_t)sz) { logPrint("[audio] short read on %s\n", modPath); return false; }
    if (xmp_load_module_from_memory(g_xmp, buf.data(), (long)sz) < 0) {
        logPrint("[audio] libxmp failed to load module\n");
        return false;
    }
    if (xmp_start_player(g_xmp, kSampleRate, 0) != 0) {
        logPrint("[audio] xmp_start_player failed\n");
        return false;
    }
    return true;
}

int audioInit(const char* modPath, int) {
    if (g_asmAudioRequested)
        return ::vk_audio_backend_init(modPath, kSampleRate);
    if (!modPath) return 0;
    if (g_xmp) return 1;
    InitializeCriticalSection(&g_xmpCs);
    g_xmpCsInitialized = true;

    g_xmp = xmp_create_context();
    if (!g_xmp) {
        DeleteCriticalSection(&g_xmpCs);
        g_xmpCsInitialized = false;
        return 0;
    }

    if (!loadModule(modPath)) {
        xmp_free_context(g_xmp);
        g_xmp = nullptr;
        DeleteCriticalSection(&g_xmpCs);
        g_xmpCsInitialized = false;
        return 0;
    }
    computeRowsPerLoop();

    // VOODKA_NOAUDIO: intentionally skip the device entirely (diagnostics).
    bool skipDevice = GetEnvironmentVariableA("VOODKA_NOAUDIO", nullptr, 0) > 0;
    if (skipDevice) {
        logPrint("[audio] audio disabled (VOODKA_NOAUDIO); headless silent mode\n");
    } else {
        const EngineAudioPcmStreamConfigV1 config{
            ENGINE_AUDIO_PCM_STREAM_CONFIG_SIZE,
            ENGINE_AUDIO_PCM_STREAM_ABI_VERSION,
            kSampleRate,
            kChannels,
            kBufferDurationMs};
        uint32_t status = engine_audio_pcm_stream_create(
            &config, fillReferencePcm, nullptr, &g_pcmStream);
        if (status == ENGINE_AUDIO_PCM_STREAM_OK) {
            status = engine_audio_pcm_stream_start(g_pcmStream);
        }
        if (status == ENGINE_AUDIO_PCM_STREAM_OK) {
            g_pcmStreamRunning = true;
            EngineAudioPcmStreamInfoV1 info{
                ENGINE_AUDIO_PCM_STREAM_INFO_SIZE,
                ENGINE_AUDIO_PCM_STREAM_ABI_VERSION};
            if (engine_audio_pcm_stream_get_info(g_pcmStream, &info) ==
                ENGINE_AUDIO_PCM_STREAM_OK) {
                logPrint("[audio] stream fmt = %s %luHz %luch\n",
                         info.output_format == ENGINE_AUDIO_PCM_STREAM_FORMAT_F32
                             ? "IEEEFLOAT"
                             : "PCM",
                         static_cast<unsigned long>(info.sample_rate),
                         static_cast<unsigned long>(info.channel_count));
            }
        } else {
            EngineAudioPcmStreamInfoV1 info{
                ENGINE_AUDIO_PCM_STREAM_INFO_SIZE,
                ENGINE_AUDIO_PCM_STREAM_ABI_VERSION};
            int32_t nativeError = 0;
            if (g_pcmStream &&
                engine_audio_pcm_stream_get_info(g_pcmStream, &info) ==
                    ENGINE_AUDIO_PCM_STREAM_OK) {
                nativeError = info.native_error;
            }
            logPrint("[audio] Engine PCM stream unavailable status=%lu hr=%08x; degrading to silent headless playback\n",
                     static_cast<unsigned long>(status),
                     static_cast<unsigned>(nativeError));
        }
    }

    logModuleInfo();
    InterlockedExchange(&g_playing, 1);
    logPrint("[audio] module loaded, orders=%lu, %dHz, headless=%d\n",
             getModLength(), kSampleRate, g_pcmStreamRunning ? 0 : 1);
    return 1;
}

void audioShutdown() {
    if (g_asmAudioRequested) {
        ::vk_audio_backend_shutdown();
        return;
    }
    InterlockedExchange(&g_playing, 0);
    // Stop and join the Engine worker before releasing its borrowed callback
    // context or the libxmp state that callback uses.
    if (g_pcmStream) {
        engine_audio_pcm_stream_stop(g_pcmStream);
        engine_audio_pcm_stream_destroy(g_pcmStream);
        g_pcmStream = nullptr;
    }
    g_pcmStreamRunning = false;
    if (g_xmp && g_xmpCsInitialized) {
        EnterCriticalSection(&g_xmpCs);
        xmp_end_player(g_xmp);
        xmp_release_module(g_xmp);
        xmp_free_context(g_xmp);
        g_xmp = nullptr;
        LeaveCriticalSection(&g_xmpCs);
    }
    if (g_xmpCsInitialized) {
        DeleteCriticalSection(&g_xmpCs);
        g_xmpCsInitialized = false;
    }
    InterlockedExchange(&g_posBase, 0);
    InterlockedExchange(&g_prevOrder, -1);
    InterlockedExchange(&g_order, 0);
    InterlockedExchange(&g_row, 0);
    InterlockedExchange(&g_rowsPerLoop, 0);
    g_loops = 0;
    g_playedBase = 0;
    g_playedNow = 0;
}

int audioPlay() {
    if (g_asmAudioRequested) return ::vk_audio_backend_play();
    InterlockedExchange(&g_playing, 1); return 1;
}
int audioStop() {
    if (g_asmAudioRequested) return ::vk_audio_backend_stop();
    InterlockedExchange(&g_playing, 0); return 1;
}

// ---------------------------------------------------------------------------
// Self-check (--audiocheck): exercise init/load/playback for `seconds`,
// measure tempo accuracy + audio/video drift + dropouts, log a full report
// and return 0 (pass) / nonzero (fail).
// ---------------------------------------------------------------------------
int audioSelfCheck(int seconds) {
    if (g_asmAudioRequested)
        return ::vk_audio_backend_self_check(seconds);
    if (seconds <= 0) seconds = 20;
    if (!g_xmp) { logPrint("[audio] self-check: FAIL, no module loaded\n"); return 1; }

    int64_t freq = 0, w0 = 0, w1 = 0;
    QueryPerformanceFrequency((LARGE_INTEGER*)&freq);
    QueryPerformanceCounter((LARGE_INTEGER*)&w0);

    double p0 = getPlayedSeconds();
    long modpos0 = g_posBase + ((g_order << 8) | g_row);
    EngineAudioPcmStreamInfoV1 streamBefore{};
    const bool device = g_pcmStreamRunning &&
                        queryPcmStreamInfo(&streamBefore);
    audioPlay();

    // run for `seconds` of wall-clock time, pumping the timeline like the demo
    int frames = 0;
    for (;;) {
        QueryPerformanceCounter((LARGE_INTEGER*)&w1);
        int64_t elapsedUs = (w1 - w0) * 1000000 / freq;
        if (elapsedUs >= (int64_t)seconds * 1000000) break;
        // Service the queue so a window-close (X) aborts the check instead of
        // letting the process linger; WinMain's tail shuts audio down after.
        updateInput();
        if (quitRequested()) {
            logPrint("[audio] self-check aborted (ESC/window close)\n");
            shutdownAndExit();   // does not return
        }
        audioPump();
        Sleep(10);
        frames++;
    }

    double wallSec = (double)(w1 - w0) / (double)freq;
    double p1 = getPlayedSeconds();
    double playedSec = p1 - p0;            // libxmp internal clock (fi.time ms)
    long served = 0;
    long under = 0;
    long fillErr = 0;
    if (device) {
        EngineAudioPcmStreamInfoV1 streamAfter{};
        if (queryPcmStreamInfo(&streamAfter)) {
            served = static_cast<long>(streamAfter.device_frames -
                                       streamBefore.device_frames);
            under = static_cast<long>(streamAfter.underruns -
                                      streamBefore.underruns);
            fillErr = static_cast<long>(
                (streamAfter.callback_failures - streamBefore.callback_failures) +
                (streamAfter.render_failures - streamBefore.render_failures));
        } else {
            fillErr = 1;
        }
    }
    long modpos1 = g_posBase + ((g_order << 8) | g_row);
    long rowsAdv = modpos1 - modpos0;

    // Audible tempo = PCM frames actually delivered to the device / rate, vs
    // wall clock. libxmp's internal fi.time clock can drift a few tenths of a
    // percent from rendered samples (normal for MOD players), so it is reported
    // as informational only -- actual rendered-sample rate is the true tempo.
    double servedSec = (double)served / (double)kSampleRate;
    double tempo = wallSec > 0 ? servedSec / wallSec : 0.0;
    double driftMs = (servedSec - wallSec) * 1000.0;
    double decodeTempo = wallSec > 0 ? playedSec / wallSec : 0.0;

    logPrint("\n----- [audio] self-check report -----\n");
    logPrint("[audio] wall: %.2fs  pcm served: %.2fs  tempo=%.3f  drift=%+.0f ms\n",
             wallSec, servedSec, tempo, driftMs);
    logPrint("[audio] decode clock (fi.time): %.2fs (tempo=%.3f)\n",
             playedSec, decodeTempo);
    logPrint("[audio] ModPos advanced by %ld units (monotonic across loops)\n", rowsAdv);
    logPrint("[audio] frames served=%ld  underruns(dropouts)=%ld  fill errors=%ld\n",
             served, under, fillErr);
    logPrint("[audio] pumps=%d  stream=%s\n", frames,
             device ? "device" : "headless-silent");

    // Tempo reference: with a real device the audible/persisted rate is the PCM
    // frames served; headless has no device so the QPC-paced decode clock rules.
    double tempoRef = device ? tempo : decodeTempo;
    double driftRefMs = device ? driftMs : (playedSec - wallSec) * 1000.0;

    int pass = 1;
    if (playedSec <= 0.0) { logPrint("[audio] FAIL: audio did not advance\n"); pass = 0; }
    if (device && served <= 0) { logPrint("[audio] FAIL: no frames reached the device\n"); pass = 0; }
    if (wallSec > 0.5 && (tempoRef < 0.995 || tempoRef > 1.005)) {
        logPrint("[audio] FAIL: temno %.3f outside +-0.5%%\n", tempoRef); pass = 0;
    }
    if (driftRefMs > 250.0 || driftRefMs < -250.0) {
        logPrint("[audio] FAIL: drift %.0f ms > 250 ms\n", driftRefMs); pass = 0;
    }
    if (under > 0) { logPrint("[audio] FAIL: %ld dropout(s) -- playback not glitch-free\n", under); pass = 0; }
    if (fillErr > 0) { logPrint("[audio] FAIL: %ld fill error(s)\n", fillErr); pass = 0; }
    if (rowsAdv <= 0) { logPrint("[audio] FAIL: ModPos did not advance\n"); pass = 0; }

    logPrint("[audio] self-check: %s\n", pass ? "PASS" : "FAIL");
    logPrint("----- end report -----\n");
    return pass ? 0 : 1;
}

}  // namespace vk
