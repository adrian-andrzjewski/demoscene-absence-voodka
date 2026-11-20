// Optional C++ tiled renderer used by VOODKA_REFERENCE when explicitly
// selected. The shipped VOODKA target keeps the exact assembly renderer.
#include "enhanced_renderer.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <mutex>
#include <new>
#include <thread>
#include <utility>
#include <vector>

extern "C" void vk_tm_face(VoodkaRenderWorkerContext*,
                            const VoodkaRenderTriangle*,
                            const VoodkaRenderMaterial*);
extern "C" void vk_get_palette(uint8_t* rgb768);

namespace {

constexpr int kLogicalWidth = VK_RENDER_WIDTH;
constexpr int kLogicalHeight = VK_RENDER_HEIGHT;
constexpr int kTileSize = 16;
constexpr double kProjectionFocal = 185.0;
constexpr double kProjectionXCenter = 160.0;
constexpr double kProjectionYCenter = 100.0;
constexpr double kProjectionDepthOffset = 185.0 * 16.0;
constexpr double kNearDepth = kProjectionDepthOffset + 1.0;
constexpr double kFarDepth = 262144.0;
constexpr size_t kInitialCommandCapacity = 16384;
constexpr size_t kMaximumCommandCapacity = 131072;
constexpr size_t kMaximumTileReferences = 8u * 1024u * 1024u;

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
std::atomic<bool> g_failNextWorkerStart{false};
#endif

enum class PrimitiveKind : uint32_t {
    Triangle,
    Point,
};

struct Command {
    PrimitiveKind kind = PrimitiveKind::Triangle;
    VoodkaEnhancedTriangleInput input{};
    VoodkaRenderTriangle exactTriangle{};
    VoodkaRenderMaterial material{};
    VoodkaEnhancedTextureViewV1 textureView{};
    VoodkaEnhancedSamplerStateV1 samplerState{};
    int32_t pointCamera[3]{};
    int32_t pointScreen[2]{};
    uint32_t pointColor = 0;
};

struct ClipVertex {
    double x = 0.0;
    double y = 0.0;
    double depth = 0.0;
    double u = 0.0;
    double v = 0.0;
};

struct ScreenVertex {
    int32_t x = 0;
    int32_t y = 0;
    double invDepth = 0.0;
    double uOverDepth = 0.0;
    double vOverDepth = 0.0;
};

struct TextureSamplingState {
    const uint8_t* pixels = nullptr;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t rowStride = 0;
    int32_t indexOffset = 0;
    uint8_t filter = VK_ENHANCED_FILTER_NEAREST;
    uint8_t wrapU = VK_ENHANCED_WRAP_REPEAT;
    uint8_t wrapV = VK_ENHANCED_WRAP_REPEAT;
    uint8_t flags = 0;
};
static_assert(sizeof(TextureSamplingState) == 32);

constexpr uint8_t kTextureSamplingIndexOffset = 0x01;
constexpr uint8_t kTextureSamplingFast256Repeat = 0x02;

struct PreparedPrimitive {
    PrimitiveKind kind = PrimitiveKind::Triangle;
    ScreenVertex vertex[3]{};
    TextureSamplingState texture{};
    int minX = 0;
    int minY = 0;
    int maxX = -1;
    int maxY = -1;
    uint32_t exactCommand = 0;
    uint8_t shade = 15;
    uint8_t pointColor = 0;
    double pointInvDepth = 0.0;
};

struct TileRenderStats {
    uint64_t coveredSamples = 0;
    uint64_t shadedSamples = 0;
    uint64_t nearestSamples = 0;
    uint64_t bilinearSamples = 0;
    uint64_t indexedTexelReads = 0;
};

bool hasValidImageStorage(const uint8_t* pixels, uint64_t byteLength,
                          uint32_t width, uint32_t height,
                          uint32_t rowStride, uint32_t format) {
    if (!pixels || width == 0 || height == 0) return false;
    uint64_t bytesPerPixel = 0;
    if (format == VK_ENHANCED_TEXEL_INDEX8) bytesPerPixel = 1;
    else if (format == VK_ENHANCED_TEXEL_RGB8) bytesPerPixel = 3;
    else return false;
    const uint64_t rowBytes = static_cast<uint64_t>(width) * bytesPerPixel;
    if (rowStride < rowBytes) return false;
    const uint64_t priorRows = static_cast<uint64_t>(height - 1);
    if (priorRows != 0 && rowStride >
        (std::numeric_limits<uint64_t>::max() - rowBytes) / priorRows)
        return false;
    const uint64_t requiredBytes = priorRows * rowStride + rowBytes;
    return requiredBytes <= byteLength;
}

bool isValidTextureViewV1(const VoodkaEnhancedTextureViewV1& view) {
    if (view.struct_size < sizeof(VoodkaEnhancedTextureViewV1) ||
        view.version != VK_ENHANCED_TEXTURE_VIEW_VERSION_1 ||
        view.format != VK_ENHANCED_TEXEL_INDEX8 || view.reserved != 0 ||
        (view.transform_flags & ~VK_ENHANCED_TEXTURE_TRANSFORM_INDEX_OFFSET) != 0 ||
        (!(view.transform_flags & VK_ENHANCED_TEXTURE_TRANSFORM_INDEX_OFFSET) &&
         view.index_offset != 0) ||
        !hasValidImageStorage(view.pixels, view.byte_length, view.width,
                              view.height, view.row_stride, view.format))
        return false;
    if (view.mip_level_count > VK_ENHANCED_MAX_MIP_LEVELS ||
        ((view.mip_level_count == 0) != (view.mip_levels == nullptr)))
        return false;

    uint32_t expectedWidth = view.width;
    uint32_t expectedHeight = view.height;
    for (uint32_t i = 0; i < view.mip_level_count; ++i) {
        expectedWidth = std::max(1u, expectedWidth / 2);
        expectedHeight = std::max(1u, expectedHeight / 2);
        const VoodkaEnhancedMipLevelV1& level = view.mip_levels[i];
        if (level.width != expectedWidth || level.height != expectedHeight ||
            !hasValidImageStorage(level.pixels, level.byte_length,
                                  level.width, level.height,
                                  level.row_stride, level.format))
            return false;
    }
    return true;
}

bool isValidSamplerStateV1(const VoodkaEnhancedSamplerStateV1& sampler) {
    return sampler.struct_size >= sizeof(VoodkaEnhancedSamplerStateV1) &&
           sampler.version == VK_ENHANCED_SAMPLER_STATE_VERSION_1 &&
           sampler.filter <= VK_ENHANCED_SAMPLER_FILTER_BILINEAR &&
           sampler.wrap_u <= VK_ENHANCED_WRAP_CLAMP &&
           sampler.wrap_v <= VK_ENHANCED_WRAP_CLAMP;
}

VoodkaEnhancedSamplerStateV1 defaultSamplerState() {
    return {sizeof(VoodkaEnhancedSamplerStateV1),
            VK_ENHANCED_SAMPLER_STATE_VERSION_1,
            VK_ENHANCED_SAMPLER_FILTER_INHERIT,
            VK_ENHANCED_WRAP_REPEAT,
            VK_ENHANCED_WRAP_REPEAT};
}

int64_t edge(const ScreenVertex& a, const ScreenVertex& b,
             int64_t px, int64_t py) {
    return static_cast<int64_t>(b.x - a.x) * (py - a.y) -
           static_cast<int64_t>(b.y - a.y) * (px - a.x);
}

bool isTopLeft(const ScreenVertex& a, const ScreenVertex& b) {
    const int32_t dx = b.x - a.x;
    const int32_t dy = b.y - a.y;
    return dy < 0 || (dy == 0 && dx > 0);
}

double planeDistance(const ClipVertex& v, unsigned plane) {
    switch (plane) {
    case 0: return v.depth - kNearDepth;
    case 1: return kFarDepth - v.depth;
    case 2: return v.x + (kProjectionXCenter / kProjectionFocal) * v.depth;
    case 3: return ((kLogicalWidth - kProjectionXCenter) /
                    kProjectionFocal) * v.depth - v.x;
    case 4: return v.y + (kProjectionYCenter / kProjectionFocal) * v.depth;
    default: return ((kLogicalHeight - kProjectionYCenter) /
                     kProjectionFocal) * v.depth - v.y;
    }
}

ClipVertex interpolate(const ClipVertex& a, const ClipVertex& b, double t) {
    return {
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.depth + (b.depth - a.depth) * t,
        a.u + (b.u - a.u) * t,
        a.v + (b.v - a.v) * t,
    };
}

bool clipAgainstPlane(const ClipVertex* input, size_t inputCount,
                      ClipVertex* output, size_t& outputCount,
                      unsigned plane) {
    outputCount = 0;
    if (inputCount == 0) return true;
    ClipVertex previous = input[inputCount - 1];
    double previousDistance = planeDistance(previous, plane);
    bool previousInside = previousDistance >= 0.0;
    for (size_t i = 0; i < inputCount; ++i) {
        const ClipVertex current = input[i];
        const double currentDistance = planeDistance(current, plane);
        const bool currentInside = currentDistance >= 0.0;
        if (currentInside != previousInside) {
            const double denominator = previousDistance - currentDistance;
            if (denominator == 0.0 || outputCount >= 11) return false;
            const double t = previousDistance / denominator;
            output[outputCount++] = interpolate(previous, current, t);
        }
        if (currentInside) {
            if (outputCount >= 11) return false;
            output[outputCount++] = current;
        }
        previous = current;
        previousDistance = currentDistance;
        previousInside = currentInside;
    }
    return true;
}

class TileExecutor {
public:
    ~TileExecutor() { stop(); }

    void start(uint32_t backgroundThreads) {
        stop();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            // Workers start with observedGeneration == 0. Reset the dispatch
            // sequence before releasing them so a first frame cannot race a
            // late-starting thread that would otherwise skip that dispatch.
            generation_ = 0;
        }
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
        if (backgroundThreads != 0 &&
            g_failNextWorkerStart.exchange(false, std::memory_order_acq_rel))
            return;
#endif
        try {
            for (uint32_t i = 0; i < backgroundThreads; ++i)
                threads_.emplace_back([this] { workerLoop(); });
        } catch (...) {
            stop();
        }
    }

    uint32_t workerCount() const {
        return 1u + static_cast<uint32_t>(threads_.size());
    }

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    uint32_t activeTaskCount() const {
        return activeTasks_.load(std::memory_order_acquire);
    }
#endif

    void run(uint32_t count, const std::function<void(uint32_t)>& task,
             bool parallel) {
        if (count == 0) return;
        if (!parallel || threads_.empty()) {
            for (uint32_t i = 0; i < count; ++i) task(i);
            return;
        }

        {
            std::lock_guard<std::mutex> lock(mutex_);
            task_ = task;
            count_ = count;
            next_.store(0, std::memory_order_relaxed);
            remaining_ = static_cast<uint32_t>(threads_.size());
            ++generation_;
        }
        startCv_.notify_all();
        runClaimedTasks();
        std::unique_lock<std::mutex> lock(mutex_);
        doneCv_.wait(lock, [this] { return remaining_ == 0; });
        task_ = {};
    }

private:
    void stop() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopping_ = true;
            ++generation_;
        }
        startCv_.notify_all();
        for (auto& thread : threads_) {
            if (thread.joinable()) thread.join();
        }
        threads_.clear();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stopping_ = false;
            task_ = {};
            count_ = 0;
            remaining_ = 0;
        }
    }

    void runClaimedTasks() {
        const uint32_t count = count_;
        while (true) {
            const uint32_t index = next_.fetch_add(1, std::memory_order_relaxed);
            if (index >= count) break;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
            activeTasks_.fetch_add(1, std::memory_order_acq_rel);
#endif
            task_(index);
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
            activeTasks_.fetch_sub(1, std::memory_order_acq_rel);
#endif
        }
    }

    void workerLoop() {
        std::unique_lock<std::mutex> lock(mutex_);
        uint64_t observedGeneration = 0;
        while (true) {
            startCv_.wait(lock, [this, observedGeneration] {
                return stopping_ || generation_ != observedGeneration;
            });
            if (stopping_) return;
            observedGeneration = generation_;
            lock.unlock();
            runClaimedTasks();
            lock.lock();
            if (--remaining_ == 0) doneCv_.notify_one();
        }
    }

    std::vector<std::thread> threads_;
    std::mutex mutex_;
    std::condition_variable startCv_;
    std::condition_variable doneCv_;
    std::function<void(uint32_t)> task_;
    std::atomic<uint32_t> next_{0};
    uint32_t count_ = 0;
    uint32_t remaining_ = 0;
    uint64_t generation_ = 0;
    bool stopping_ = false;
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    std::atomic<uint32_t> activeTasks_{0};
#endif
};

class EnhancedRenderer {
public:
    int configure(const VoodkaEnhancedRendererOptions& options) {
        if (activeFrame_ || options.renderer > VK_ENHANCED_RENDERER_TILED ||
            options.scale == 0 || options.scale > VK_ENHANCED_MAX_SCALE ||
            options.zbuffer > 1 || options.filter > VK_ENHANCED_FILTER_BILINEAR ||
            options.workers > VK_ENHANCED_MAX_WORKERS)
            return 0;

        const uint32_t backgroundThreads =
            options.renderer == VK_ENHANCED_RENDERER_TILED
                ? backgroundThreadCount(options.workers)
                : 0;
        // If worker creation fails under resource pressure, start() joins any
        // partial pool and leaves run() to execute tiles on the caller.
        executor_.start(backgroundThreads);
        commands_.clear();
        prepared_.clear();
        try {
            if (options.renderer == VK_ENHANCED_RENDERER_TILED &&
                commands_.capacity() < kInitialCommandCapacity)
                commands_.reserve(kInitialCommandCapacity);
        } catch (...) {
            executor_.start(0);
            options_ = {VK_ENHANCED_RENDERER_EXACT, 1, 1,
                        VK_ENHANCED_FILTER_BILINEAR, 0};
            return 0;
        }
        options_ = options;
        if (options.renderer == VK_ENHANCED_RENDERER_EXACT)
            hasLastStats_ = false;
        return 1;
    }

    void setStatsEnabled(bool enabled) { statsEnabled_ = enabled; }

    uint32_t getLastStats(VoodkaEnhancedRendererStats* stats) const {
        if (!stats) return 0;
        *stats = lastStats_;
        return hasLastStats_ ? 1u : 0u;
    }

    uint32_t activeWorkerCount() const { return executor_.workerCount(); }
#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
    uint32_t activeTaskCount() const { return executor_.activeTaskCount(); }
#endif

    int beginFrame(VoodkaRenderFrameContext* frame,
                   VoodkaRenderWorkerContext* worker) {
        if (options_.renderer != VK_ENHANCED_RENDERER_TILED || activeFrame_ ||
            !frame || !worker || !frame->backbuffer ||
            frame->width != kLogicalWidth || frame->height != kLogicalHeight ||
            frame->pitch < frame->width)
            return 0;

        const uint32_t width = frame->width * options_.scale;
        const uint32_t height = frame->height * options_.scale;
        const size_t pixels = static_cast<size_t>(width) * height;
        try {
            color_.resize(pixels);
            if (options_.zbuffer)
                depth_.resize(pixels);
            else
                depth_.clear();
            prepared_.clear();
            commands_.clear();
        } catch (...) {
            return 0;
        }

        frame_ = frame;
        worker_ = worker;
        width_ = width;
        height_ = height;
        pitch_ = width;
        backbuffer_ = reinterpret_cast<uint8_t*>(frame->backbuffer);
        if (frame->palette) {
            std::memcpy(palette_.data(),
                        reinterpret_cast<const void*>(frame->palette),
                        palette_.size());
        } else {
            vk_get_palette(palette_.data());
        }
        rebuildPaletteTablesIfNeeded();

        std::fill(depth_.begin(), depth_.end(), 0.0f);
        for (uint32_t y = 0; y < height_; ++y) {
            const uint32_t logicalY = y / options_.scale;
            for (uint32_t x = 0; x < width_; ++x) {
                const uint32_t logicalX = x / options_.scale;
                color_[static_cast<size_t>(y) * pitch_ + x] =
                    backbuffer_[static_cast<size_t>(logicalY) * frame->pitch + logicalX];
            }
        }
        fallback_ = false;
        frameStats_ = {};
        activeFrame_ = true;
        return 1;
    }

    void submitTriangle(VoodkaRenderWorkerContext* worker,
                        const VoodkaRenderTriangle* exactTriangle,
                        const VoodkaRenderMaterial* material,
                        const VoodkaEnhancedTriangleInput* input) {
        if (!activeFrame_ || worker != worker_ || !exactTriangle ||
            !material || !input)
            return;
        Command command{};
        command.kind = PrimitiveKind::Triangle;
        command.input = *input;
        command.exactTriangle = *exactTriangle;
        command.material = *material;
        command.textureView = legacyTextureView(material->texture0);
        command.samplerState = defaultSamplerState();
        submit(command);
    }

    void submitTriangleV1(VoodkaRenderWorkerContext* worker,
                          const VoodkaRenderTriangle* exactTriangle,
                          const VoodkaRenderMaterial* material,
                          const VoodkaEnhancedTriangleInput* input,
                          const VoodkaEnhancedTextureViewV1* textureView,
                          const VoodkaEnhancedSamplerStateV1* samplerState) {
        if (!activeFrame_ || worker != worker_ || !exactTriangle ||
            !material || !input)
            return;
        Command command{};
        command.kind = PrimitiveKind::Triangle;
        command.input = *input;
        command.exactTriangle = *exactTriangle;
        command.material = *material;
        if (!textureView || !isValidTextureViewV1(*textureView) ||
            (samplerState && !isValidSamplerStateV1(*samplerState))) {
            fallbackAll();
            drawExact(command);
            return;
        }
        command.textureView = *textureView;
        command.samplerState = samplerState ? *samplerState : defaultSamplerState();
        submit(command);
    }

    void submitPoint(VoodkaRenderWorkerContext* worker,
                     const int32_t cameraXYZ[3], const int32_t screenXY[2],
                     uint32_t color) {
        if (!activeFrame_ || worker != worker_ || !cameraXYZ || !screenXY)
            return;
        Command command{};
        command.kind = PrimitiveKind::Point;
        std::copy(cameraXYZ, cameraXYZ + 3, command.pointCamera);
        std::copy(screenXY, screenXY + 2, command.pointScreen);
        command.pointColor = color & 0xffu;
        submit(command);
    }

    void endFrame(VoodkaRenderFrameContext* frame,
                  VoodkaRenderWorkerContext* worker) {
        if (!activeFrame_ || frame != frame_ || worker != worker_) return;
        if (!fallback_) {
            try {
                if (!preparePrimitives() || !buildTileBins() || !rasterizeTiles())
                    fallbackAll();
                else
                    resolveToLogicalFramebuffer();
            } catch (...) {
                fallbackAll();
            }
        }
        if (statsEnabled_) {
            frameStats_.frame_id = ++renderFrameSerial_;
            frameStats_.worker_count = executor_.workerCount();
            frameStats_.primitive_count = prepared_.size();
            frameStats_.tile_count = static_cast<uint64_t>(tilesX_) * tilesY_;
            frameStats_.fallback = fallback_ ? 1u : 0u;
            if (fallback_) {
                frameStats_.covered_samples = 0;
                frameStats_.shaded_samples = 0;
                frameStats_.nearest_samples = 0;
                frameStats_.bilinear_samples = 0;
                frameStats_.indexed_texel_reads = 0;
            }
            lastStats_ = frameStats_;
            hasLastStats_ = true;
        } else {
            hasLastStats_ = false;
        }
        activeFrame_ = false;
        frame_ = nullptr;
        worker_ = nullptr;
        backbuffer_ = nullptr;
        commands_.clear();
        prepared_.clear();
        refs_.clear();
    }

private:
    static VoodkaEnhancedTextureViewV1 legacyTextureView(const uint8_t* pixels) {
        VoodkaEnhancedTextureViewV1 view{};
        view.struct_size = sizeof(VoodkaEnhancedTextureViewV1);
        view.version = VK_ENHANCED_TEXTURE_VIEW_VERSION_1;
        view.pixels = pixels;
        if (pixels) {
            view.byte_length = 256u * 256u;
            view.width = 256;
            view.height = 256;
            view.row_stride = 256;
        }
        view.format = VK_ENHANCED_TEXEL_INDEX8;
        return view;
    }

    static uint32_t backgroundThreadCount(uint32_t requestedTotal) {
        uint32_t total = requestedTotal;
        if (total == 0) {
            const unsigned hc = std::thread::hardware_concurrency();
            total = hc > 1 ? std::min<uint32_t>(hc, VK_ENHANCED_MAX_WORKERS) : 1;
        }
        return total > 1 ? total - 1 : 0;
    }

    void submit(const Command& command) {
        if (fallback_) {
            drawExact(command);
            return;
        }
        if (commands_.size() >= kMaximumCommandCapacity) {
            fallbackAll();
            drawExact(command);
            return;
        }
        if (commands_.size() == commands_.capacity()) {
            const size_t nextCapacity = std::min(
                kMaximumCommandCapacity,
                std::max(commands_.capacity() * 2, kInitialCommandCapacity));
            try {
                commands_.reserve(nextCapacity);
            } catch (...) {
                fallbackAll();
                drawExact(command);
                return;
            }
        }
        commands_.push_back(command);
    }

    void drawExact(const Command& command) {
        if (command.kind == PrimitiveKind::Triangle) {
            // The enhanced path deliberately accepts triangles that the
            // legacy near-plane or 16-bit backface checks reject. Do not let a
            // resource-limit fallback replay those through the exact raster.
            if ((command.exactTriangle.flags & 1u) == 0) return;
            vk_tm_face(worker_, &command.exactTriangle, &command.material);
            return;
        }
        const int32_t x = command.pointScreen[0];
        const int32_t y = command.pointScreen[1];
        if (x >= 0 && x < static_cast<int32_t>(frame_->width) &&
            y >= 0 && y < static_cast<int32_t>(frame_->height))
            backbuffer_[static_cast<size_t>(y) * frame_->pitch + x] =
                static_cast<uint8_t>(command.pointColor);
    }

    void fallbackAll() {
        if (fallback_) return;
        fallback_ = true;
        for (const Command& command : commands_) drawExact(command);
    }

    void rebuildPaletteTablesIfNeeded() {
        uint64_t hash = 1469598103934665603ull;
        for (uint8_t channel : palette_) {
            hash ^= channel;
            hash *= 1099511628211ull;
        }
        if (hash == paletteHash_) return;
        paletteHash_ = hash;

        for (uint32_t r = 0; r < 16; ++r) {
            for (uint32_t g = 0; g < 16; ++g) {
                for (uint32_t b = 0; b < 16; ++b) {
                    const uint8_t rr = static_cast<uint8_t>(r * 17);
                    const uint8_t gg = static_cast<uint8_t>(g * 17);
                    const uint8_t bb = static_cast<uint8_t>(b * 17);
                    colorCube_[(r << 8) | (g << 4) | b] = nearestPalette(rr, gg, bb);
                }
            }
        }
        for (uint32_t shade = 0; shade < 16; ++shade) {
            const double factor = 0.25 + 0.75 * shade / 15.0;
            for (uint32_t index = 0; index < 256; ++index) {
                shadeMap_[shade][index] = nearestPalette(
                    static_cast<uint8_t>(std::lround(palette_[index * 3 + 0] * factor)),
                    static_cast<uint8_t>(std::lround(palette_[index * 3 + 1] * factor)),
                    static_cast<uint8_t>(std::lround(palette_[index * 3 + 2] * factor)));
            }
        }
    }

    uint8_t nearestPalette(uint8_t r, uint8_t g, uint8_t b) const {
        uint32_t bestDistance = std::numeric_limits<uint32_t>::max();
        uint8_t bestIndex = 0;
        for (uint32_t i = 0; i < 256; ++i) {
            const int dr = static_cast<int>(r) - palette_[i * 3 + 0];
            const int dg = static_cast<int>(g) - palette_[i * 3 + 1];
            const int db = static_cast<int>(b) - palette_[i * 3 + 2];
            const uint32_t distance = static_cast<uint32_t>(dr * dr + dg * dg + db * db);
            if (distance < bestDistance) {
                bestDistance = distance;
                bestIndex = static_cast<uint8_t>(i);
            }
        }
        return bestIndex;
    }

    uint8_t colorCubeLookup(uint8_t r, uint8_t g, uint8_t b) const {
        const uint32_t ri = (static_cast<uint32_t>(r) * 15 + 127) / 255;
        const uint32_t gi = (static_cast<uint32_t>(g) * 15 + 127) / 255;
        const uint32_t bi = (static_cast<uint32_t>(b) * 15 + 127) / 255;
        return colorCube_[(ri << 8) | (gi << 4) | bi];
    }

    uint8_t flatShade(const VoodkaEnhancedTriangleInput& input) const {
        const auto& a = input.vertex[0];
        const auto& b = input.vertex[1];
        const auto& c = input.vertex[2];
        const double abx = static_cast<double>(b.camera_x) - a.camera_x;
        const double aby = static_cast<double>(b.camera_y) - a.camera_y;
        const double abz = static_cast<double>(b.camera_z) - a.camera_z;
        const double acx = static_cast<double>(c.camera_x) - a.camera_x;
        const double acy = static_cast<double>(c.camera_y) - a.camera_y;
        const double acz = static_cast<double>(c.camera_z) - a.camera_z;
        const double nx = aby * acz - abz * acy;
        const double ny = abz * acx - abx * acz;
        const double nz = abx * acy - aby * acx;
        const double length = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (length < 1.0) return 15;
        // Camera-space light points toward the viewer. abs(dot) keeps the
        // optional path two-sided like the legacy scan converter.
        const double diffuse = std::abs((-0.20 * nx + 0.30 * ny - 0.93 * nz) / length);
        return static_cast<uint8_t>(std::lround((0.25 + 0.75 * diffuse) * 15.0));
    }

    bool preparePrimitives() {
        prepared_.clear();
        for (uint32_t commandIndex = 0; commandIndex < commands_.size(); ++commandIndex) {
            const Command& command = commands_[commandIndex];
            if (command.kind == PrimitiveKind::Point) {
                if (!preparePoint(command, commandIndex)) return false;
                continue;
            }
            if (!prepareTriangle(command, commandIndex)) return false;
        }
        return true;
    }

    bool preparePoint(const Command& command, uint32_t commandIndex) {
        const double depth = static_cast<double>(command.pointCamera[2]) +
                             kProjectionDepthOffset;
        if (depth < kNearDepth || depth > kFarDepth) return true;
        const double x = command.pointCamera[0];
        const double y = command.pointCamera[1];
        if (x + (kProjectionXCenter / kProjectionFocal) * depth < 0.0 ||
            ((kLogicalWidth - kProjectionXCenter) / kProjectionFocal) * depth - x < 0.0 ||
            y + (kProjectionYCenter / kProjectionFocal) * depth < 0.0 ||
            ((kLogicalHeight - kProjectionYCenter) / kProjectionFocal) * depth - y < 0.0)
            return true;
        const double sx = (kProjectionXCenter + kProjectionFocal * x / depth) * options_.scale;
        const double sy = (kProjectionYCenter + kProjectionFocal * y / depth) * options_.scale;
        const int px = static_cast<int>(std::floor(sx));
        const int py = static_cast<int>(std::floor(sy));
        if (px < 0 || px >= static_cast<int>(width_) ||
            py < 0 || py >= static_cast<int>(height_)) return true;
        PreparedPrimitive p{};
        p.kind = PrimitiveKind::Point;
        p.minX = p.maxX = px;
        p.minY = p.maxY = py;
        p.exactCommand = commandIndex;
        p.pointColor = static_cast<uint8_t>(command.pointColor);
        p.pointInvDepth = 1.0 / depth;
        prepared_.push_back(p);
        return true;
    }

    bool prepareTriangle(const Command& command, uint32_t commandIndex) {
        ClipVertex first[12]{};
        ClipVertex second[12]{};
        size_t count = 3;
        for (size_t i = 0; i < 3; ++i) {
            const auto& source = command.input.vertex[i];
            const uint32_t packed = source.uv_8_8;
            first[i] = {
                static_cast<double>(source.camera_x),
                static_cast<double>(source.camera_y),
                static_cast<double>(source.camera_z) + kProjectionDepthOffset,
                static_cast<double>(packed & 0xffffu) / 256.0,
                static_cast<double>(packed >> 16) / 256.0,
            };
        }
        ClipVertex* input = first;
        ClipVertex* output = second;
        for (unsigned plane = 0; plane < 6; ++plane) {
            size_t outputCount = 0;
            if (!clipAgainstPlane(input, count, output, outputCount, plane)) return false;
            count = outputCount;
            std::swap(input, output);
            if (count < 3) return true;
        }

        ScreenVertex polygon[12]{};
        for (size_t i = 0; i < count; ++i) {
            const double invDepth = 1.0 / input[i].depth;
            const double sx = (kProjectionXCenter + kProjectionFocal * input[i].x * invDepth) *
                              options_.scale;
            const double sy = (kProjectionYCenter + kProjectionFocal * input[i].y * invDepth) *
                              options_.scale;
            if (!std::isfinite(sx) || !std::isfinite(sy)) return false;
            polygon[i].x = static_cast<int32_t>(std::llround(sx * 256.0));
            polygon[i].y = static_cast<int32_t>(std::llround(sy * 256.0));
            polygon[i].invDepth = invDepth;
            polygon[i].uOverDepth = input[i].u * invDepth;
            polygon[i].vOverDepth = input[i].v * invDepth;
        }
        const uint8_t shade = flatShade(command.input);
        for (size_t i = 1; i + 1 < count; ++i) {
            PreparedPrimitive p{};
            p.kind = PrimitiveKind::Triangle;
            p.vertex[0] = polygon[0];
            p.vertex[1] = polygon[i];
            p.vertex[2] = polygon[i + 1];
            int64_t area = edge(p.vertex[0], p.vertex[1],
                                p.vertex[2].x, p.vertex[2].y);
            if (area == 0) continue;
            if (area < 0) std::swap(p.vertex[1], p.vertex[2]);
            const VoodkaEnhancedTextureViewV1& view = command.textureView;
            const VoodkaEnhancedSamplerStateV1& sampler = command.samplerState;
            const uint32_t filter = sampler.filter == VK_ENHANCED_SAMPLER_FILTER_INHERIT
                ? options_.filter
                : (sampler.filter == VK_ENHANCED_SAMPLER_FILTER_NEAREST
                       ? VK_ENHANCED_FILTER_NEAREST
                       : VK_ENHANCED_FILTER_BILINEAR);
            p.texture.pixels = view.pixels;
            p.texture.width = view.width;
            p.texture.height = view.height;
            p.texture.rowStride = view.row_stride;
            p.texture.indexOffset = view.index_offset;
            p.texture.filter = static_cast<uint8_t>(filter);
            p.texture.wrapU = static_cast<uint8_t>(sampler.wrap_u);
            p.texture.wrapV = static_cast<uint8_t>(sampler.wrap_v);
            if (view.transform_flags & VK_ENHANCED_TEXTURE_TRANSFORM_INDEX_OFFSET)
                p.texture.flags |= kTextureSamplingIndexOffset;
            if (view.width == 256 && view.height == 256 &&
                view.row_stride == 256 && sampler.wrap_u == VK_ENHANCED_WRAP_REPEAT &&
                sampler.wrap_v == VK_ENHANCED_WRAP_REPEAT &&
                !(view.transform_flags & VK_ENHANCED_TEXTURE_TRANSFORM_INDEX_OFFSET))
                p.texture.flags |= kTextureSamplingFast256Repeat;
            p.exactCommand = commandIndex;
            p.shade = shade;
            if (!setTriangleBounds(p)) continue;
            prepared_.push_back(p);
        }
        return true;
    }

    bool setTriangleBounds(PreparedPrimitive& p) const {
        const int32_t minSubX = std::min({p.vertex[0].x, p.vertex[1].x, p.vertex[2].x});
        const int32_t maxSubX = std::max({p.vertex[0].x, p.vertex[1].x, p.vertex[2].x});
        const int32_t minSubY = std::min({p.vertex[0].y, p.vertex[1].y, p.vertex[2].y});
        const int32_t maxSubY = std::max({p.vertex[0].y, p.vertex[1].y, p.vertex[2].y});
        p.minX = std::max(0, static_cast<int>(std::ceil(minSubX / 256.0 - 0.5)));
        p.maxX = std::min(static_cast<int>(width_) - 1,
                          static_cast<int>(std::floor(maxSubX / 256.0 - 0.5)));
        p.minY = std::max(0, static_cast<int>(std::ceil(minSubY / 256.0 - 0.5)));
        p.maxY = std::min(static_cast<int>(height_) - 1,
                          static_cast<int>(std::floor(maxSubY / 256.0 - 0.5)));
        return p.minX <= p.maxX && p.minY <= p.maxY;
    }

    bool buildTileBins() {
        tilesX_ = (width_ + kTileSize - 1) / kTileSize;
        tilesY_ = (height_ + kTileSize - 1) / kTileSize;
        const uint32_t tileCount = tilesX_ * tilesY_;
        tileCounts_.assign(tileCount, 0);
        uint64_t referenceCount = 0;
        for (const PreparedPrimitive& primitive : prepared_) {
            const uint32_t tx0 = static_cast<uint32_t>(primitive.minX) / kTileSize;
            const uint32_t tx1 = static_cast<uint32_t>(primitive.maxX) / kTileSize;
            const uint32_t ty0 = static_cast<uint32_t>(primitive.minY) / kTileSize;
            const uint32_t ty1 = static_cast<uint32_t>(primitive.maxY) / kTileSize;
            for (uint32_t ty = ty0; ty <= ty1; ++ty) {
                for (uint32_t tx = tx0; tx <= tx1; ++tx) {
                    if (++referenceCount > kMaximumTileReferences) return false;
                    ++tileCounts_[ty * tilesX_ + tx];
                }
            }
        }
        tileOffsets_.resize(static_cast<size_t>(tileCount) + 1);
        tileOffsets_[0] = 0;
        for (uint32_t i = 0; i < tileCount; ++i)
            tileOffsets_[i + 1] = tileOffsets_[i] + tileCounts_[i];
        refs_.resize(static_cast<size_t>(referenceCount));
        tileCursor_ = tileOffsets_;
        for (uint32_t primitiveIndex = 0; primitiveIndex < prepared_.size(); ++primitiveIndex) {
            const PreparedPrimitive& primitive = prepared_[primitiveIndex];
            const uint32_t tx0 = static_cast<uint32_t>(primitive.minX) / kTileSize;
            const uint32_t tx1 = static_cast<uint32_t>(primitive.maxX) / kTileSize;
            const uint32_t ty0 = static_cast<uint32_t>(primitive.minY) / kTileSize;
            const uint32_t ty1 = static_cast<uint32_t>(primitive.maxY) / kTileSize;
            for (uint32_t ty = ty0; ty <= ty1; ++ty) {
                for (uint32_t tx = tx0; tx <= tx1; ++tx) {
                    const uint32_t tile = ty * tilesX_ + tx;
                    refs_[tileCursor_[tile]++] = primitiveIndex;
                }
            }
        }
        return true;
    }

    bool rasterizeTiles() {
        const uint32_t tileCount = tilesX_ * tilesY_;
        const bool parallel = tileCount >= 32 && prepared_.size() >= 48;
        if (statsEnabled_) {
            tileStats_.resize(tileCount);
            std::fill(tileStats_.begin(), tileStats_.end(), TileRenderStats{});
        }
        executor_.run(tileCount,
                      [this](uint32_t tile) {
                          renderTile(tile, statsEnabled_ ? &tileStats_[tile] : nullptr);
                      }, parallel);
        if (statsEnabled_) {
            for (const TileRenderStats& tile : tileStats_) {
                frameStats_.covered_samples += tile.coveredSamples;
                frameStats_.shaded_samples += tile.shadedSamples;
                frameStats_.nearest_samples += tile.nearestSamples;
                frameStats_.bilinear_samples += tile.bilinearSamples;
                frameStats_.indexed_texel_reads += tile.indexedTexelReads;
            }
        }
        return true;
    }

    void renderTile(uint32_t tile, TileRenderStats* stats) {
        const uint32_t tx = tile % tilesX_;
        const uint32_t ty = tile / tilesX_;
        const int tileMinX = static_cast<int>(tx * kTileSize);
        const int tileMinY = static_cast<int>(ty * kTileSize);
        const int tileMaxX = std::min(tileMinX + kTileSize - 1,
                                      static_cast<int>(width_) - 1);
        const int tileMaxY = std::min(tileMinY + kTileSize - 1,
                                      static_cast<int>(height_) - 1);
        for (uint32_t i = tileOffsets_[tile]; i < tileOffsets_[tile + 1]; ++i) {
            const PreparedPrimitive& p = prepared_[refs_[i]];
            if (p.kind == PrimitiveKind::Triangle) {
                if (p.texture.flags & kTextureSamplingFast256Repeat)
                    rasterTriangle<true>(p, tileMinX, tileMinY, tileMaxX, tileMaxY, stats);
                else
                    rasterTriangle<false>(p, tileMinX, tileMinY, tileMaxX, tileMaxY, stats);
            } else {
                rasterPoint(p, stats);
            }
        }
    }

    void rasterPoint(const PreparedPrimitive& p, TileRenderStats* stats) {
        const size_t pixel = static_cast<size_t>(p.minY) * pitch_ + p.minX;
        if (stats) ++stats->coveredSamples;
        if (options_.zbuffer) {
            if (p.pointInvDepth <= depth_[pixel]) return;
            depth_[pixel] = static_cast<float>(p.pointInvDepth);
        }
        if (stats) ++stats->shadedSamples;
        const Command& command = commands_[p.exactCommand];
        color_[pixel] = shadeMap_[p.shade][static_cast<uint8_t>(command.pointColor)];
    }

    static double normalizeCoordinate(double coordinate, uint32_t extent,
                                     double inverseExtent,
                                     uint32_t wrapMode) {
        if (wrapMode == VK_ENHANCED_WRAP_REPEAT) {
            coordinate -= std::floor(coordinate * inverseExtent) * extent;
            return coordinate;
        }
        return std::clamp(coordinate, 0.0, static_cast<double>(extent - 1));
    }

    static uint8_t transformIndex(uint8_t index,
                                  const TextureSamplingState& texture) {
        if (!(texture.flags & kTextureSamplingIndexOffset))
            return index;
        return static_cast<uint8_t>(static_cast<uint32_t>(index) +
                                    static_cast<uint32_t>(texture.indexOffset));
    }

    uint8_t sampleColor256(const uint8_t* pixels, double u, double v,
                           uint8_t shade, uint32_t filter,
                           TileRenderStats* stats) const {
        u -= std::floor(u / 256.0) * 256.0;
        v -= std::floor(v / 256.0) * 256.0;
        if (filter == VK_ENHANCED_FILTER_NEAREST) {
            const uint32_t x = static_cast<uint32_t>(std::floor(u)) & 255u;
            const uint32_t y = static_cast<uint32_t>(std::floor(v)) & 255u;
            if (stats) {
                ++stats->nearestSamples;
                ++stats->indexedTexelReads;
            }
            return shadeMap_[shade][pixels[y * 256u + x]];
        }

        const uint32_t x0 = static_cast<uint32_t>(std::floor(u)) & 255u;
        const uint32_t y0 = static_cast<uint32_t>(std::floor(v)) & 255u;
        const uint32_t x1 = (x0 + 1) & 255u;
        const uint32_t y1 = (y0 + 1) & 255u;
        const double fx = u - std::floor(u);
        const double fy = v - std::floor(v);
        const uint8_t i00 = pixels[y0 * 256u + x0];
        const uint8_t i10 = pixels[y0 * 256u + x1];
        const uint8_t i01 = pixels[y1 * 256u + x0];
        const uint8_t i11 = pixels[y1 * 256u + x1];
        if (stats) {
            ++stats->bilinearSamples;
            stats->indexedTexelReads += 4;
        }
        double rgb[3]{};
        for (int c = 0; c < 3; ++c) {
            const double c00 = palette_[i00 * 3 + c];
            const double c10 = palette_[i10 * 3 + c];
            const double c01 = palette_[i01 * 3 + c];
            const double c11 = palette_[i11 * 3 + c];
            const double top = c00 + (c10 - c00) * fx;
            const double bottom = c01 + (c11 - c01) * fx;
            const double factor = 0.25 + 0.75 * shade / 15.0;
            rgb[c] = (top + (bottom - top) * fy) * factor;
        }
        return colorCubeLookup(
            static_cast<uint8_t>(std::clamp(std::lround(rgb[0]), 0l, 255l)),
            static_cast<uint8_t>(std::clamp(std::lround(rgb[1]), 0l, 255l)),
            static_cast<uint8_t>(std::clamp(std::lround(rgb[2]), 0l, 255l)));
    }

    uint8_t sampleColorGeneric(const TextureSamplingState& texture,
                               double u, double v, uint8_t shade,
                               double inverseWidth, double inverseHeight,
                               TileRenderStats* stats) const {
        if (!texture.pixels) return shadeMap_[shade][0];
        u = normalizeCoordinate(u, texture.width, inverseWidth,
                                texture.wrapU);
        v = normalizeCoordinate(v, texture.height, inverseHeight,
                                texture.wrapV);
        const uint32_t x0 = static_cast<uint32_t>(std::floor(u));
        const uint32_t y0 = static_cast<uint32_t>(std::floor(v));
        if (texture.filter == VK_ENHANCED_FILTER_NEAREST) {
            if (stats) {
                ++stats->nearestSamples;
                ++stats->indexedTexelReads;
            }
            uint8_t index = texture.pixels[
                static_cast<size_t>(y0) * texture.rowStride + x0];
            if (texture.flags & kTextureSamplingIndexOffset)
                index = transformIndex(index, texture);
            return shadeMap_[shade][index];
        }

        const uint32_t x1 = texture.wrapU == VK_ENHANCED_WRAP_REPEAT
            ? (x0 + 1 < texture.width ? x0 + 1 : 0)
            : std::min(x0 + 1, texture.width - 1);
        const uint32_t y1 = texture.wrapV == VK_ENHANCED_WRAP_REPEAT
            ? (y0 + 1 < texture.height ? y0 + 1 : 0)
            : std::min(y0 + 1, texture.height - 1);
        const double fx = u - std::floor(u);
        const double fy = v - std::floor(v);
        uint8_t i00 = texture.pixels[static_cast<size_t>(y0) * texture.rowStride + x0];
        uint8_t i10 = texture.pixels[static_cast<size_t>(y0) * texture.rowStride + x1];
        uint8_t i01 = texture.pixels[static_cast<size_t>(y1) * texture.rowStride + x0];
        uint8_t i11 = texture.pixels[static_cast<size_t>(y1) * texture.rowStride + x1];
        if (texture.flags & kTextureSamplingIndexOffset) {
            i00 = transformIndex(i00, texture);
            i10 = transformIndex(i10, texture);
            i01 = transformIndex(i01, texture);
            i11 = transformIndex(i11, texture);
        }
        if (stats) {
            ++stats->bilinearSamples;
            stats->indexedTexelReads += 4;
        }
        double rgb[3]{};
        for (int c = 0; c < 3; ++c) {
            const double c00 = palette_[i00 * 3 + c];
            const double c10 = palette_[i10 * 3 + c];
            const double c01 = palette_[i01 * 3 + c];
            const double c11 = palette_[i11 * 3 + c];
            const double top = c00 + (c10 - c00) * fx;
            const double bottom = c01 + (c11 - c01) * fx;
            const double factor = 0.25 + 0.75 * shade / 15.0;
            rgb[c] = (top + (bottom - top) * fy) * factor;
        }
        return colorCubeLookup(
            static_cast<uint8_t>(std::clamp(std::lround(rgb[0]), 0l, 255l)),
            static_cast<uint8_t>(std::clamp(std::lround(rgb[1]), 0l, 255l)),
            static_cast<uint8_t>(std::clamp(std::lround(rgb[2]), 0l, 255l)));
    }

    template<bool FastTexture>
    void rasterTriangle(const PreparedPrimitive& p, int tileMinX, int tileMinY,
                        int tileMaxX, int tileMaxY, TileRenderStats* stats) {
        double inverseWidth = 0.0;
        double inverseHeight = 0.0;
        if constexpr (!FastTexture) {
            if (p.texture.width != 0 && p.texture.height != 0) {
                inverseWidth = 1.0 / p.texture.width;
                inverseHeight = 1.0 / p.texture.height;
            }
        }
        const ScreenVertex& v0 = p.vertex[0];
        const ScreenVertex& v1 = p.vertex[1];
        const ScreenVertex& v2 = p.vertex[2];
        const int minX = std::max(p.minX, tileMinX);
        const int maxX = std::min(p.maxX, tileMaxX);
        const int minY = std::max(p.minY, tileMinY);
        const int maxY = std::min(p.maxY, tileMaxY);
        if (minX > maxX || minY > maxY) return;

        const int64_t area = edge(v0, v1, v2.x, v2.y);
        if (area <= 0) return;
        const bool tl0 = isTopLeft(v1, v2);
        const bool tl1 = isTopLeft(v2, v0);
        const bool tl2 = isTopLeft(v0, v1);
        const int64_t startX = static_cast<int64_t>(minX) * 256 + 128;
        const int64_t startY = static_cast<int64_t>(minY) * 256 + 128;
        const int64_t stepX0 = -static_cast<int64_t>(v2.y - v1.y) * 256;
        const int64_t stepX1 = -static_cast<int64_t>(v0.y - v2.y) * 256;
        const int64_t stepX2 = -static_cast<int64_t>(v1.y - v0.y) * 256;
        const int64_t stepY0 = static_cast<int64_t>(v2.x - v1.x) * 256;
        const int64_t stepY1 = static_cast<int64_t>(v0.x - v2.x) * 256;
        const int64_t stepY2 = static_cast<int64_t>(v1.x - v0.x) * 256;

        const double invArea = 1.0 / static_cast<double>(area);
        const double dw0dx = stepX0 * invArea;
        const double dw1dx = stepX1 * invArea;
        const double dw2dx = stepX2 * invArea;
        const double dw0dy = stepY0 * invArea;
        const double dw1dy = stepY1 * invArea;
        const double dw2dy = stepY2 * invArea;
        double rowW0 = edge(v1, v2, startX, startY) * invArea;
        double rowW1 = edge(v2, v0, startX, startY) * invArea;
        double rowW2 = edge(v0, v1, startX, startY) * invArea;
        for (int y = minY; y <= maxY; ++y) {
            double w0 = rowW0;
            double w1 = rowW1;
            double w2 = rowW2;
            const int64_t py = static_cast<int64_t>(y) * 256 + 128;
            int64_t e0 = edge(v1, v2, startX, py);
            int64_t e1 = edge(v2, v0, startX, py);
            int64_t e2 = edge(v0, v1, startX, py);
            for (int x = minX; x <= maxX; ++x) {
                const bool inside = (e0 > 0 || (e0 == 0 && tl0)) &&
                                    (e1 > 0 || (e1 == 0 && tl1)) &&
                                    (e2 > 0 || (e2 == 0 && tl2));
                if (inside) {
                    if (stats) ++stats->coveredSamples;
                    const double invDepth = w0 * v0.invDepth +
                                            w1 * v1.invDepth +
                                            w2 * v2.invDepth;
                    const size_t pixel = static_cast<size_t>(y) * pitch_ + x;
                    if (invDepth > 0.0 &&
                        (!options_.zbuffer || invDepth > depth_[pixel])) {
                        if (stats) ++stats->shadedSamples;
                        if (options_.zbuffer) depth_[pixel] = static_cast<float>(invDepth);
                        const double uOverDepth = w0 * v0.uOverDepth +
                                                  w1 * v1.uOverDepth +
                                                  w2 * v2.uOverDepth;
                        const double vOverDepth = w0 * v0.vOverDepth +
                                                  w1 * v1.vOverDepth +
                                                  w2 * v2.vOverDepth;
                        const double u = uOverDepth / invDepth;
                        const double v = vOverDepth / invDepth;
                        if constexpr (FastTexture) {
                            color_[pixel] = sampleColor256(
                                p.texture.pixels, u, v, p.shade,
                                p.texture.filter, stats);
                        } else {
                            color_[pixel] = sampleColorGeneric(
                                p.texture, u, v, p.shade,
                                inverseWidth, inverseHeight, stats);
                        }
                    }
                }
                e0 += stepX0;
                e1 += stepX1;
                e2 += stepX2;
                w0 += dw0dx;
                w1 += dw1dx;
                w2 += dw2dx;
            }
            rowW0 += dw0dy;
            rowW1 += dw1dy;
            rowW2 += dw2dy;
        }
    }

    void resolveToLogicalFramebuffer() {
        if (options_.scale == 1) {
            for (uint32_t y = 0; y < frame_->height; ++y)
                std::memcpy(backbuffer_ + static_cast<size_t>(y) * frame_->pitch,
                            color_.data() + static_cast<size_t>(y) * pitch_,
                            frame_->width);
            return;
        }
        const uint32_t scale = options_.scale;
        const uint32_t sampleCount = scale * scale;
        for (uint32_t y = 0; y < frame_->height; ++y) {
            for (uint32_t x = 0; x < frame_->width; ++x) {
                uint32_t sum[3]{};
                uint8_t firstIndex = 0;
                bool identicalIndices = true;
                for (uint32_t sy = 0; sy < scale; ++sy) {
                    for (uint32_t sx = 0; sx < scale; ++sx) {
                        const uint8_t index = color_[(y * scale + sy) * pitch_ + x * scale + sx];
                        if (sx == 0 && sy == 0) firstIndex = index;
                        else if (index != firstIndex) identicalIndices = false;
                        for (int channel = 0; channel < 3; ++channel)
                            sum[channel] += palette_[index * 3 + channel];
                    }
                }
                backbuffer_[static_cast<size_t>(y) * frame_->pitch + x] =
                    identicalIndices ? firstIndex : colorCubeLookup(
                        static_cast<uint8_t>((sum[0] + sampleCount / 2) / sampleCount),
                        static_cast<uint8_t>((sum[1] + sampleCount / 2) / sampleCount),
                        static_cast<uint8_t>((sum[2] + sampleCount / 2) / sampleCount));
            }
        }
    }

    VoodkaEnhancedRendererOptions options_{VK_ENHANCED_RENDERER_EXACT, 1, 1,
                                           VK_ENHANCED_FILTER_BILINEAR, 0};
    VoodkaRenderFrameContext* frame_ = nullptr;
    VoodkaRenderWorkerContext* worker_ = nullptr;
    uint8_t* backbuffer_ = nullptr;
    uint32_t width_ = 0;
    uint32_t height_ = 0;
    uint32_t pitch_ = 0;
    uint32_t tilesX_ = 0;
    uint32_t tilesY_ = 0;
    bool activeFrame_ = false;
    bool fallback_ = false;
    bool statsEnabled_ = false;
    bool hasLastStats_ = false;
    uint64_t renderFrameSerial_ = 0;
    VoodkaEnhancedRendererStats frameStats_{};
    VoodkaEnhancedRendererStats lastStats_{};
    uint64_t paletteHash_ = 0;
    std::array<uint8_t, 768> palette_{};
    std::array<uint8_t, 4096> colorCube_{};
    std::array<std::array<uint8_t, 256>, 16> shadeMap_{};
    std::vector<Command> commands_;
    std::vector<PreparedPrimitive> prepared_;
    std::vector<uint8_t> color_;
    std::vector<float> depth_;
    std::vector<uint32_t> tileCounts_;
    std::vector<uint32_t> tileOffsets_;
    std::vector<uint32_t> tileCursor_;
    std::vector<uint32_t> refs_;
    std::vector<TileRenderStats> tileStats_;
    TileExecutor executor_;
};

EnhancedRenderer g_renderer;

} // namespace

extern "C" int vk_enhanced_configure(const VoodkaEnhancedRendererOptions* options) {
    return options ? g_renderer.configure(*options) : 0;
}

extern "C" void vk_enhanced_set_stats_enabled(int enabled) {
    g_renderer.setStatsEnabled(enabled != 0);
}

extern "C" uint32_t vk_enhanced_get_last_stats(
    VoodkaEnhancedRendererStats* stats) {
    return g_renderer.getLastStats(stats);
}

#if defined(VOODKA_ENHANCED_RENDERER_TESTING) || \
    defined(VOODKA_ENHANCED_RENDERER_BENCHMARKING)
extern "C" uint32_t vk_enhanced_active_workers(void) {
    return g_renderer.activeWorkerCount();
}
#endif

#if defined(VOODKA_ENHANCED_RENDERER_TESTING)
extern "C" void vk_enhanced_test_fail_next_worker_start(void) {
    g_failNextWorkerStart.store(true, std::memory_order_release);
}

extern "C" uint32_t vk_enhanced_test_active_tasks(void) {
    return g_renderer.activeTaskCount();
}
#endif

extern "C" int vk_enhanced_begin_frame(VoodkaRenderFrameContext* frame,
                                        VoodkaRenderWorkerContext* worker) {
    return g_renderer.beginFrame(frame, worker);
}

extern "C" void vk_enhanced_submit_triangle(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exactTriangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedTriangleInput* input) {
    g_renderer.submitTriangle(worker, exactTriangle, material, input);
}

extern "C" void vk_enhanced_submit_triangle_v1(
    VoodkaRenderWorkerContext* worker,
    const VoodkaRenderTriangle* exactTriangle,
    const VoodkaRenderMaterial* material,
    const VoodkaEnhancedTriangleInput* input,
    const VoodkaEnhancedTextureViewV1* textureView,
    const VoodkaEnhancedSamplerStateV1* samplerState) {
    g_renderer.submitTriangleV1(worker, exactTriangle, material, input,
                                textureView, samplerState);
}

extern "C" void vk_enhanced_submit_point(
    VoodkaRenderWorkerContext* worker, const int32_t cameraXYZ[3],
    const int32_t screenXY[2], uint32_t color) {
    g_renderer.submitPoint(worker, cameraXYZ, screenXY, color);
}

extern "C" void vk_enhanced_end_frame(VoodkaRenderFrameContext* frame,
                                       VoodkaRenderWorkerContext* worker) {
    g_renderer.endFrame(frame, worker);
}
