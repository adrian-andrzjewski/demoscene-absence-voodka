#include "temporal_lighting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

namespace temporal = voodka::engine::render::temporal_lighting;

namespace {

bool check(bool condition, const char* name) {
    if (!condition) std::fprintf(stderr, "[temporal_lighting] FAILED: %s\n", name);
    return condition;
}

temporal::FrameKey frameKey(uint32_t width = 1, uint32_t height = 1) {
    return {width, height, 11, 17, 23, 31, 37, 41};
}

temporal::CurrentPixel currentPixel(float radiance, float shadow = 1.0f,
                                    uint64_t primitive = 3) {
    temporal::CurrentPixel pixel{};
    pixel.radiance_linear_rgb[0] = radiance;
    pixel.radiance_linear_rgb[1] = radiance * 0.5f;
    pixel.radiance_linear_rgb[2] = radiance * 0.25f;
    pixel.shadow_visibility = shadow;
    pixel.view_depth_m = 4.0f;
    pixel.normal_world[2] = 1.0f;
    pixel.instance_id = 2;
    pixel.primitive_id = primitive;
    pixel.geometry_revision = 5;
    pixel.valid = 1;
    return pixel;
}

bool processFrame(const std::vector<temporal::CurrentPixel>& current,
                  const temporal::FrameKey& key,
                  const temporal::Settings& settings,
                  const std::vector<temporal::HistoryPixel>& previous,
                  const temporal::HistoryMetadata& previousMetadata,
                  std::vector<temporal::ResolvedPixel>& resolved,
                  std::vector<temporal::HistoryPixel>& next,
                  temporal::Stats& stats) {
    resolved.resize(current.size());
    next.resize(current.size());
    if (temporal::processRange(
            current.data(), current.size(), previous.data(), previous.size(),
            &previousMetadata, key, settings, 0, current.size(),
            resolved.data(), resolved.size(), next.data(), next.size(), stats) !=
        temporal::Result::Success)
        return false;
    return true;
}

bool equalResolved(const temporal::ResolvedPixel& a,
                   const temporal::ResolvedPixel& b) {
    return a.radiance_linear_rgb[0] == b.radiance_linear_rgb[0] &&
           a.radiance_linear_rgb[1] == b.radiance_linear_rgb[1] &&
           a.radiance_linear_rgb[2] == b.radiance_linear_rgb[2] &&
           a.shadow_visibility == b.shadow_visibility;
}

bool equalHistory(const temporal::HistoryPixel& a,
                  const temporal::HistoryPixel& b) {
    return a.radiance_linear_rgb[0] == b.radiance_linear_rgb[0] &&
           a.radiance_linear_rgb[1] == b.radiance_linear_rgb[1] &&
           a.radiance_linear_rgb[2] == b.radiance_linear_rgb[2] &&
           a.shadow_visibility == b.shadow_visibility &&
           a.view_depth_m == b.view_depth_m &&
           a.normal_world[0] == b.normal_world[0] &&
           a.normal_world[1] == b.normal_world[1] &&
           a.normal_world[2] == b.normal_world[2] &&
           a.instance_id == b.instance_id &&
           a.primitive_id == b.primitive_id &&
           a.geometry_revision == b.geometry_revision &&
           a.age == b.age && a.valid == b.valid;
}

void addStats(const temporal::Stats& source, temporal::Stats& target) {
    target.samples += source.samples;
    target.reused += source.reused;
    target.invalid_current += source.invalid_current;
    target.frame_key_reset += source.frame_key_reset;
    target.motion_rejected += source.motion_rejected;
    target.out_of_bounds += source.out_of_bounds;
    target.identity_rejected += source.identity_rejected;
    target.depth_rejected += source.depth_rejected;
    target.normal_rejected += source.normal_rejected;
}

uint8_t linearToSrgb8(float value) {
    const float linear = std::clamp(value, 0.0f, 1.0f);
    const float srgb = linear <= 0.0031308f
        ? 12.92f * linear
        : 1.055f * std::pow(linear, 1.0f / 2.4f) - 0.055f;
    return static_cast<uint8_t>(std::lround(srgb * 255.0f));
}

void writeU16(std::ofstream& output, uint16_t value) {
    const char bytes[2]{static_cast<char>(value & 0xffu),
                        static_cast<char>((value >> 8u) & 0xffu)};
    output.write(bytes, sizeof(bytes));
}

void writeU32(std::ofstream& output, uint32_t value) {
    const char bytes[4]{static_cast<char>(value & 0xffu),
                        static_cast<char>((value >> 8u) & 0xffu),
                        static_cast<char>((value >> 16u) & 0xffu),
                        static_cast<char>((value >> 24u) & 0xffu)};
    output.write(bytes, sizeof(bytes));
}

bool writeBmp(const std::string& path, uint32_t width, uint32_t height,
              const std::vector<temporal::ResolvedPixel>& pixels) {
    const uint32_t rowBytes = (width * 3u + 3u) & ~3u;
    const uint32_t imageBytes = rowBytes * height;
    std::ofstream output(path, std::ios::binary);
    if (!output) return false;
    output.put('B');
    output.put('M');
    writeU32(output, 54u + imageBytes);
    writeU16(output, 0);
    writeU16(output, 0);
    writeU32(output, 54);
    writeU32(output, 40);
    writeU32(output, width);
    writeU32(output, height);
    writeU16(output, 1);
    writeU16(output, 24);
    writeU32(output, 0);
    writeU32(output, imageBytes);
    writeU32(output, 2835);
    writeU32(output, 2835);
    writeU32(output, 0);
    writeU32(output, 0);
    std::vector<char> row(rowBytes, 0);
    for (uint32_t fileY = 0; fileY < height; ++fileY) {
        const uint32_t y = height - 1u - fileY;
        for (uint32_t x = 0; x < width; ++x) {
            const temporal::ResolvedPixel& pixel =
                pixels[static_cast<size_t>(y) * width + x];
            const float visibility = pixel.shadow_visibility;
            const size_t offset = static_cast<size_t>(x) * 3u;
            row[offset + 0u] = static_cast<char>(linearToSrgb8(
                pixel.radiance_linear_rgb[2] * visibility));
            row[offset + 1u] = static_cast<char>(linearToSrgb8(
                pixel.radiance_linear_rgb[1] * visibility));
            row[offset + 2u] = static_cast<char>(linearToSrgb8(
                pixel.radiance_linear_rgb[0] * visibility));
        }
        output.write(row.data(), row.size());
    }
    return static_cast<bool>(output);
}

bool testAccumulationAndReprojection() {
    const temporal::Settings settings{};
    const temporal::FrameKey key = frameKey();
    temporal::HistoryMetadata emptyMetadata{};
    emptyMetadata.key = key;
    std::vector<temporal::CurrentPixel> current{currentPixel(1.0f, 0.25f)};
    std::vector<temporal::HistoryPixel> noHistory;
    std::vector<temporal::ResolvedPixel> firstResolved;
    std::vector<temporal::HistoryPixel> firstHistory;
    temporal::Stats firstStats{};
    if (!check(processFrame(current, key, settings, noHistory, emptyMetadata,
                            firstResolved, firstHistory, firstStats) &&
                   firstResolved[0].radiance_linear_rgb[0] == 1.0f &&
                   firstHistory[0].age == 1 && firstStats.reused == 0,
               "first frame seeds history without blending"))
        return false;

    current[0] = currentPixel(0.0f, 0.75f);
    temporal::HistoryMetadata firstMetadata{key, 1, {}};
    std::vector<temporal::ResolvedPixel> secondResolved;
    std::vector<temporal::HistoryPixel> secondHistory;
    temporal::Stats secondStats{};
    if (!check(processFrame(current, key, settings, firstHistory, firstMetadata,
                            secondResolved, secondHistory, secondStats) &&
                   std::abs(secondResolved[0].radiance_linear_rgb[0] - 0.5f) <
                       1.0e-6f &&
                   std::abs(secondResolved[0].shadow_visibility - 0.5f) <
                       1.0e-6f &&
                   secondHistory[0].age == 2 && secondStats.reused == 1,
               "history blends linear radiance and shadow terms with bounded weight"))
        return false;

    temporal::FrameContext lookupContext{};
    const temporal::HistoryPixel* reusable = nullptr;
    if (!check(temporal::prepareFrame(firstHistory.data(), firstHistory.size(),
                                      &firstMetadata, key, settings,
                                      lookupContext) &&
                   temporal::findReusableHistory(
                       lookupContext, current[0], 0, 0, reusable) &&
                   reusable == &firstHistory[0] &&
                   reusable->shadow_visibility == 0.25f,
               "history lookup exposes only validated reprojected surface data"))
        return false;
    temporal::CurrentPixel changedSurface = current[0];
    changedSurface.geometry_revision += 1u;
    if (!check(!temporal::findReusableHistory(
                   lookupContext, changedSurface, 0, 0, reusable) &&
                   reusable == nullptr,
               "history lookup rejects changed geometry revisions"))
        return false;

    std::vector<temporal::CurrentPixel> previousInputs{
        currentPixel(10.0f, 0.1f, 10),
        currentPixel(20.0f, 0.2f, 20),
        currentPixel(30.0f, 0.3f, 30)};
    std::vector<temporal::ResolvedPixel> priorResolved;
    std::vector<temporal::HistoryPixel> priorHistory;
    temporal::Stats priorStats{};
    if (!processFrame(previousInputs, frameKey(3, 1), settings, {},
                      temporal::HistoryMetadata{}, priorResolved,
                      priorHistory, priorStats))
        return false;

    std::vector<temporal::CurrentPixel> moved{
        currentPixel(8.0f, 0.9f, 20),
        currentPixel(8.0f, 0.9f, 10),
        currentPixel(8.0f, 0.9f, 40)};
    moved[0].motion_to_previous_pixels[0] = 1.0f;
    moved[1].motion_to_previous_pixels[0] = -1.0f;
    std::vector<temporal::ResolvedPixel> movedResolved;
    std::vector<temporal::HistoryPixel> movedHistory;
    temporal::HistoryMetadata priorMetadata{frameKey(3, 1), 1, {}};
    temporal::Stats movedStats{};
    if (!check(processFrame(moved, frameKey(3, 1), settings, priorHistory,
                            priorMetadata, movedResolved, movedHistory,
                            movedStats) &&
                   std::abs(movedResolved[0].radiance_linear_rgb[0] - 14.0f) <
                       1.0e-5f &&
                   std::abs(movedResolved[1].radiance_linear_rgb[0] - 9.0f) <
                       1.0e-5f &&
                   movedStats.reused == 2 && movedStats.identity_rejected == 1,
               "camera/object motion reprojects to matching stable surfaces"))
        return false;

    size_t historyBytes = 0;
    if (!check(temporal::requiredHistoryBytes(320, 200, historyBytes) &&
                   historyBytes == 320u * 200u * 2u * sizeof(temporal::HistoryPixel),
               "history memory preflight reports both ping-pong buffers"))
        return false;
    return true;
}

bool testPreparedFramePixelProcessing() {
    const temporal::Settings settings{};
    const temporal::FrameKey key = frameKey(3, 2);
    std::vector<temporal::CurrentPixel> seed(6);
    for (size_t index = 0; index < seed.size(); ++index)
        seed[index] = currentPixel(static_cast<float>(index + 1u), 0.5f,
                                   index + 1u);
    std::vector<temporal::ResolvedPixel> seedResolved;
    std::vector<temporal::HistoryPixel> history;
    temporal::Stats seedStats{};
    if (!processFrame(seed, key, settings, {}, temporal::HistoryMetadata{},
                      seedResolved, history, seedStats))
        return false;

    temporal::HistoryMetadata metadata{key, 1, {}};
    for (size_t index = 0; index < seed.size(); ++index) {
        seed[index].radiance_linear_rgb[0] += 0.25f;
        seed[index].motion_to_previous_pixels[0] =
            index % 2u == 0 ? 0.0f : -1.0f;
    }
    std::vector<temporal::ResolvedPixel> rangeResolved;
    std::vector<temporal::HistoryPixel> rangeNext;
    temporal::Stats rangeStats{};
    if (!processFrame(seed, key, settings, history, metadata, rangeResolved,
                      rangeNext, rangeStats))
        return false;

    temporal::FrameContext context{};
    if (!check(temporal::prepareFrame(history.data(), history.size(),
                                      &metadata, key, settings, context),
               "prevalidated temporal frame context builds"))
        return false;
    std::vector<temporal::ResolvedPixel> pixelResolved(seed.size());
    std::vector<temporal::HistoryPixel> pixelNext(seed.size());
    temporal::Stats pixelStats{};
    for (uint32_t y = 0; y < key.height; ++y) {
        for (uint32_t x = 0; x < key.width; ++x) {
            const size_t index = static_cast<size_t>(y) * key.width + x;
            if (temporal::processPixelAccumulate(
                    context, seed[index], x, y, pixelResolved[index],
                    pixelNext[index], pixelStats) != temporal::Result::Success)
                return check(false, "prevalidated temporal pixel runs");
        }
    }
    for (size_t index = 0; index < seed.size(); ++index)
        if (!equalResolved(rangeResolved[index], pixelResolved[index]) ||
            !equalHistory(rangeNext[index], pixelNext[index]))
            return check(false, "prevalidated pixel matches contiguous range");
    if (!check(pixelStats.samples == rangeStats.samples &&
                   pixelStats.reused == rangeStats.reused &&
                   pixelStats.identity_rejected ==
                       rangeStats.identity_rejected,
               "prevalidated pixel counters match range counters"))
        return false;
    temporal::ResolvedPixel rejectedResolved{};
    temporal::HistoryPixel rejectedHistory{};
    return check(temporal::processPixelAccumulate(
                     context, seed[0], key.width, 0,
                     rejectedResolved, rejectedHistory, pixelStats) ==
                     temporal::Result::InvalidArgument,
                 "prevalidated pixel rejects out-of-range coordinates");
}

bool testRejectionAndRevisionReset() {
    const temporal::Settings settings{};
    const temporal::FrameKey key = frameKey();
    std::vector<temporal::CurrentPixel> original{currentPixel(7.0f)};
    std::vector<temporal::ResolvedPixel> resolved;
    std::vector<temporal::HistoryPixel> previous;
    temporal::Stats stats{};
    if (!processFrame(original, key, settings, {}, temporal::HistoryMetadata{},
                      resolved, previous, stats))
        return false;
    temporal::HistoryMetadata metadata{key, 1, {}};

    const auto rejectsCurrent = [&](temporal::CurrentPixel changed,
                                    const char* reason, uint64_t expected) {
        std::vector<temporal::CurrentPixel> input{changed};
        std::vector<temporal::ResolvedPixel> output;
        std::vector<temporal::HistoryPixel> next;
        temporal::Stats local{};
        return check(processFrame(input, key, settings, previous, metadata,
                                  output, next, local) &&
                         output[0].radiance_linear_rgb[0] ==
                             changed.radiance_linear_rgb[0] &&
                         next[0].age == 1 && local.reused == 0 &&
                         expected != 0,
                     reason);
    };

    temporal::CurrentPixel changed = currentPixel(0.5f, 1.0f, 8);
    if (!rejectsCurrent(changed, "primitive identity change rejects history", 1))
        return false;
    changed = currentPixel(0.5f);
    changed.geometry_revision++;
    if (!rejectsCurrent(changed, "geometry revision change rejects history", 1))
        return false;
    changed = currentPixel(0.5f);
    changed.view_depth_m = 5.0f;
    if (!rejectsCurrent(changed, "depth disocclusion rejects history", 1))
        return false;
    changed = currentPixel(0.5f);
    changed.normal_world[2] = 0.0f;
    changed.normal_world[1] = 1.0f;
    if (!rejectsCurrent(changed, "normal discontinuity rejects history", 1))
        return false;
    changed = currentPixel(0.5f);
    changed.motion_to_previous_pixels[0] = 100.0f;
    if (!rejectsCurrent(changed, "excessive motion rejects history", 1))
        return false;

    const std::array<uint64_t temporal::FrameKey::*, 6> revisions{
        &temporal::FrameKey::scene_revision,
        &temporal::FrameKey::material_revision,
        &temporal::FrameKey::lighting_revision,
        &temporal::FrameKey::palette_revision,
        &temporal::FrameKey::environment_revision,
        &temporal::FrameKey::caller_epoch};
    for (size_t index = 0; index < revisions.size(); ++index) {
        temporal::FrameKey changedKey = key;
        ++(changedKey.*revisions[index]);
        std::vector<temporal::CurrentPixel> input{currentPixel(0.5f)};
        std::vector<temporal::ResolvedPixel> output;
        std::vector<temporal::HistoryPixel> next;
        temporal::Stats local{};
        if (!check(processFrame(input, changedKey, settings, previous, metadata,
                                output, next, local) &&
                       output[0].radiance_linear_rgb[0] == 0.5f &&
                       local.reused == 0 && local.frame_key_reset == 1,
                   "scene/material/light/palette/environment epoch resets history"))
            return false;
    }

    temporal::HistoryMetadata invalidated = metadata;
    invalidated.valid = 0;
    std::vector<temporal::CurrentPixel> input{currentPixel(0.5f)};
    std::vector<temporal::ResolvedPixel> resetOutput;
    std::vector<temporal::HistoryPixel> resetHistory;
    temporal::Stats resetStats{};
    if (!check(processFrame(input, key, settings, previous, invalidated,
                            resetOutput, resetHistory, resetStats) &&
                   resetOutput[0].radiance_linear_rgb[0] == 0.5f &&
                   resetStats.reused == 0,
               "explicit history reset discards prior samples"))
        return false;

    temporal::CurrentPixel invalid{};
    invalid.radiance_linear_rgb[0] = 0.25f;
    invalid.shadow_visibility = 1.0f;
    std::vector<temporal::CurrentPixel> invalidInput{invalid};
    std::vector<temporal::ResolvedPixel> invalidOutput;
    std::vector<temporal::HistoryPixel> invalidHistory;
    temporal::Stats invalidStats{};
    if (!check(processFrame(invalidInput, key, settings, previous, metadata,
                            invalidOutput, invalidHistory, invalidStats) &&
                   invalidOutput[0].radiance_linear_rgb[0] == 0.25f &&
                   invalidHistory[0].valid == 0 &&
                   invalidStats.invalid_current == 1,
               "background and invalid surfaces do not inherit history"))
        return false;
    return true;
}

struct CheckerRun {
    std::vector<temporal::ResolvedPixel> capture;
    uint64_t checksum = 1469598103934665603ull;
    bool valid = false;
};

CheckerRun runMovingChecker(bool capture) {
    constexpr uint32_t width = 64;
    constexpr uint32_t height = 32;
    constexpr uint32_t objectWidth = 40;
    constexpr uint32_t objectHeight = 20;
    constexpr uint32_t firstX = 5;
    constexpr uint32_t firstY = 6;
    constexpr uint32_t frameCount = 9;
    const temporal::Settings settings{};
    const temporal::FrameKey key = frameKey(width, height);
    std::vector<temporal::HistoryPixel> history;
    temporal::HistoryMetadata metadata{};
    std::vector<temporal::CurrentPixel> current(
        static_cast<size_t>(width) * height);
    std::vector<temporal::ResolvedPixel> resolved;
    std::vector<temporal::HistoryPixel> next;
    CheckerRun result{};

    for (uint32_t frame = 0; frame < frameCount; ++frame) {
        std::fill(current.begin(), current.end(), temporal::CurrentPixel{});
        const uint32_t left = firstX + frame;
        for (uint32_t y = firstY; y < firstY + objectHeight; ++y) {
            for (uint32_t x = left; x < left + objectWidth; ++x) {
                temporal::CurrentPixel pixel{};
                const uint32_t checkerX = (x - left) / 4u;
                const uint32_t checkerY = (y - firstY) / 4u;
                const bool lightCell = ((checkerX + checkerY) & 1u) != 0;
                const float signal = lightCell ? 0.9f : 0.06f;
                pixel.radiance_linear_rgb[0] = signal;
                pixel.radiance_linear_rgb[1] = lightCell ? 0.22f : 0.03f;
                pixel.radiance_linear_rgb[2] = lightCell ? 0.08f : 0.02f;
                pixel.shadow_visibility = lightCell ? 0.75f : 1.0f;
                pixel.view_depth_m = 6.0f;
                pixel.normal_world[2] = 1.0f;
                pixel.motion_to_previous_pixels[0] = frame == 0 ? 0.0f : -1.0f;
                pixel.instance_id = 0x1234;
                pixel.primitive_id = 0x5678;
                pixel.geometry_revision = 1;
                pixel.valid = 1;
                current[static_cast<size_t>(y) * width + x] = pixel;
            }
        }
        temporal::Stats stats{};
        if (!processFrame(current, key, settings, history, metadata, resolved,
                          next, stats))
            return result;
        for (size_t index = 0; index < resolved.size(); ++index) {
            const uint8_t values[4]{
                static_cast<uint8_t>(std::lround(
                    std::clamp(resolved[index].radiance_linear_rgb[0],
                               0.0f, 1.0f) * 255.0f)),
                static_cast<uint8_t>(std::lround(
                    std::clamp(resolved[index].radiance_linear_rgb[1],
                               0.0f, 1.0f) * 255.0f)),
                static_cast<uint8_t>(std::lround(
                    std::clamp(resolved[index].radiance_linear_rgb[2],
                               0.0f, 1.0f) * 255.0f)),
                static_cast<uint8_t>(std::lround(
                    resolved[index].shadow_visibility * 255.0f))};
            for (uint8_t value : values) {
                result.checksum ^= value;
                result.checksum *= 1099511628211ull;
            }
        }
        if (frame == frameCount - 1u && capture)
            result.capture = resolved;
        history.swap(next);
        metadata.key = key;
        metadata.valid = 1;
    }

    std::fill(current.begin(), current.end(), temporal::CurrentPixel{});
    temporal::Stats disappearStats{};
    std::vector<temporal::ResolvedPixel> disappeared;
    std::vector<temporal::HistoryPixel> disappearedHistory;
    if (!processFrame(current, key, settings, history, metadata, disappeared,
                      disappearedHistory, disappearStats))
        return result;
    bool noGhost = true;
    for (const temporal::ResolvedPixel& pixel : disappeared)
        noGhost = noGhost && pixel.radiance_linear_rgb[0] == 0.0f &&
                  pixel.radiance_linear_rgb[1] == 0.0f &&
                  pixel.radiance_linear_rgb[2] == 0.0f;
    result.valid = noGhost;
    return result;
}

bool testMovingCheckerAndDeterminism() {
    const CheckerRun first = runMovingChecker(true);
    const CheckerRun second = runMovingChecker(true);
    if (!check(first.valid && second.valid,
               "moving checker disocclusion clears departed object pixels"))
        return false;
    if (!check(first.checksum == second.checksum,
               "fixed checker sequence reproduces its checksum"))
        return false;
    const char* capturePath = std::getenv("VOODKA_TEMPORAL_L13_CAPTURE_PATH");
    if (capturePath && *capturePath &&
        !check(writeBmp(capturePath, 64, 32, first.capture),
               "moving checker visual capture writes successfully"))
        return false;
    std::printf("[temporal_lighting] moving checker checksum=%llu no-ghost=1\n",
                static_cast<unsigned long long>(first.checksum));
    return true;
}

bool testPartitionParity() {
    constexpr size_t count = 128;
    const temporal::Settings settings{};
    const temporal::FrameKey key = frameKey(16, 8);
    std::vector<temporal::CurrentPixel> current(count);
    std::vector<temporal::HistoryPixel> previous(count);
    temporal::HistoryMetadata metadata{key, 1, {}};
    for (size_t index = 0; index < count; ++index) {
        current[index] = currentPixel(static_cast<float>(index % 17u) / 17.0f,
                                     static_cast<float>(index % 11u) / 10.0f,
                                     index % 9u + 1u);
        previous[index] = {};
        previous[index].radiance_linear_rgb[0] = 0.25f;
        previous[index].radiance_linear_rgb[1] = 0.125f;
        previous[index].radiance_linear_rgb[2] = 0.0625f;
        previous[index].shadow_visibility = 0.5f;
        previous[index].view_depth_m = 4.0f;
        previous[index].normal_world[2] = 1.0f;
        previous[index].instance_id = current[index].instance_id;
        previous[index].primitive_id = current[index].primitive_id;
        previous[index].geometry_revision = current[index].geometry_revision;
        previous[index].age = 3;
        previous[index].valid = 1;
    }
    std::vector<temporal::ResolvedPixel> serial(count), parallel(count);
    std::vector<temporal::HistoryPixel> serialNext(count), parallelNext(count);
    temporal::Stats serialStats{};
    if (temporal::processRange(
            current.data(), count, previous.data(), count, &metadata, key,
            settings, 0, count, serial.data(), count, serialNext.data(), count,
            serialStats) != temporal::Result::Success)
        return check(false, "serial temporal range runs");
    temporal::Stats firstHalf{}, secondHalf{};
    const size_t split = count / 2u;
    if (temporal::processRange(
            current.data(), count, previous.data(), count, &metadata, key,
            settings, 0, split, parallel.data(), count, parallelNext.data(),
            count, firstHalf) != temporal::Result::Success ||
        temporal::processRange(
            current.data(), count, previous.data(), count, &metadata, key,
            settings, split, count, parallel.data(), count,
            parallelNext.data(), count, secondHalf) != temporal::Result::Success)
        return check(false, "disjoint temporal ranges run");
    temporal::Stats merged{};
    addStats(firstHalf, merged);
    addStats(secondHalf, merged);
    bool identical = serialStats.samples == merged.samples &&
                     serialStats.reused == merged.reused;
    for (size_t index = 0; index < count; ++index)
        identical = identical && equalResolved(serial[index], parallel[index]) &&
                    equalHistory(serialNext[index], parallelNext[index]);
    return check(identical,
                 "one/four-worker style disjoint ranges reproduce exactly");
}

} // namespace

int main() {
    if (!check(temporal::validateSettings(temporal::Settings{}),
               "default settings validate") ||
        !check(!temporal::validateSettings(
                   temporal::Settings{0, 0.875f, 0.01f, 0.01f, 0.85f, 64.0f}),
               "zero history length is rejected"))
        return 1;
    if (!testAccumulationAndReprojection() ||
        !testPreparedFramePixelProcessing() ||
        !testRejectionAndRevisionReset() ||
        !testMovingCheckerAndDeterminism() || !testPartitionParity())
        return 1;
    std::puts("[temporal_lighting] reprojection, revisions, rejection, reset, and deterministic ranges passed");
    return 0;
}
