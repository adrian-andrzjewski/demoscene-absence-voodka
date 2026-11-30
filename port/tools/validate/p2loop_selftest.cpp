// p2loop_selftest.cpp - profile and compatibility checks for the shared P2/P5
// world traversal. It cross-checks real scene tables, custom record and table
// layouts, and the legacy ABI separately from pixel raster output.
//
// Returns 0 on success, non-zero on any mismatch.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#include "../../engine/core/render/render_state.h"
#include "../../demo/voodka/render/demo_render_contract.h"
#include "../../demo/voodka/render/demo_scene_ids.h"
#include "../../demo/voodka/scenes/shared_vr/vr_math_compat.h"

extern "C" int32_t vk_swiatynia_city_worldsobjects;
extern "C" int32_t vk_swiatynia_city_world[];
extern "C" int32_t torus_ustep_village_worldsobjects;
extern "C" int32_t torus_ustep_village_world[];

static VoodkaRenderFrameContext testFrame{};
alignas(64) static VoodkaRenderWorkerContext testWorker{};

static void init_worker() {
    testWorker.frame = &testFrame;
    testWorker.scratch_bytes = VK_RENDER_WORKER_SCRATCH_BYTES;
}

static int failures = 0;
static void ck(const char* w, int32_t got, int32_t want){
    if (got != want){ std::printf("FAIL %s: %d != %d\n", w, got, want); if(++failures>25) exit(1); }
}
static inline int32_t shrd15(int32_t a, int32_t b){ return (int32_t)(((uint64_t)((int64_t)a*b))>>15); }

// reference: camera-space z of a World record (X=+4,Y=+8,Z=+12)
static int32_t ref_z(const int32_t* rec){
    int32_t z = shrd15(rec[1]-cam_cameraX, cam_matrix[2]/*m13*/);
    z += shrd15(rec[2]-cam_cameraY, cam_matrix[6]/*m23*/);
    z += shrd15(rec[3]-cam_cameraZ, cam_matrix[10]/*m33*/);
    return z;
}

static uint16_t profile_sort_key(int32_t depth, uint32_t shift) {
    const int32_t signedDepth = static_cast<int16_t>(depth & 0xffff);
    return static_cast<uint16_t>(signedDepth >> shift);
}

static void run_profile_case(const char* label,
                             const VoodkaVrWorldProfileV1& profile,
                             const int32_t* sourceWorld, int count) {
    const size_t wordsPerRecord = profile.world_record_stride_bytes / sizeof(int32_t);
    std::vector<int32_t> world(sourceWorld,
                               sourceWorld + wordsPerRecord * static_cast<size_t>(count));
    srand(static_cast<unsigned>(0x51f00d + count));
    vk_make_camera_matrix(rand() & 1023, rand() & 1023, rand() & 1023);
    cam_cameraX = static_cast<int32_t>((rand() % 8001) - 4000);
    cam_cameraY = static_cast<int32_t>((rand() % 8001) - 4000);
    cam_cameraZ = static_cast<int32_t>((rand() % 8001) - 4000);

    std::vector<int32_t> depth(static_cast<size_t>(count));
    std::vector<int8_t> visible(static_cast<size_t>(count));
    std::vector<int32_t> order(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        const int32_t* record = world.data() + i * wordsPerRecord;
        depth[i] = shrd15(record[profile.position_offset_bytes[0] / 4] - cam_cameraX,
                          cam_matrix[2]);
        depth[i] += shrd15(record[profile.position_offset_bytes[1] / 4] - cam_cameraY,
                           cam_matrix[6]);
        depth[i] += shrd15(record[profile.position_offset_bytes[2] / 4] - cam_cameraZ,
                           cam_matrix[10]);
        visible[i] = depth[i] >= profile.minimum_visible_depth;
        order[i] = i;
    }
    std::stable_sort(order.begin(), order.end(), [&](int left, int right) {
        const uint16_t a = profile_sort_key(depth[left], profile.sort_depth_shift);
        const uint16_t b = profile_sort_key(depth[right], profile.sort_depth_shift);
        return profile.sort_direction == VK_VR_WORLD_SORT_FAR_TO_NEAR ? a > b : a < b;
    });

    const size_t objectOffset = profile.object_slot_offset_bytes / 4;
    const size_t textureOffset = profile.texture_slot_offset_bytes / 4;
    std::vector<int32_t> expected;
    expected.reserve(static_cast<size_t>(count) * 3);
    for (int index : order) {
        int32_t* record = world.data() + index * wordsPerRecord;
        record[profile.visible_offset_bytes / 4] = visible[index] ? 1 : 0;
        const int64_t objectSlot = static_cast<int64_t>(record[objectOffset]) +
                                   profile.object_slot_bias;
        const int64_t textureSlot = static_cast<int64_t>(record[textureOffset]) +
                                    profile.texture_slot_bias;
        const bool drawable = visible[index] && objectSlot >= 0 &&
            objectSlot < profile.object_slot_count && textureSlot >= 0 &&
            textureSlot < profile.texture_slot_count;
        expected.push_back(drawable ? 1 : 0);
        expected.push_back(index);
        expected.push_back(drawable ? record[objectOffset] : 0);
    }

    const size_t arenaBytes = 1u << 21;
    uint8_t* base = static_cast<uint8_t*>(std::calloc(1, arenaBytes));
    std::vector<int32_t> zet(static_cast<size_t>(count));
    std::vector<int32_t> kol(static_cast<size_t>(count));
    std::vector<int32_t> got(static_cast<size_t>(count) * 3, -1);
    std::vector<uint32_t> objects(profile.object_slot_count, 0x8000);
    std::vector<uint16_t> textures(profile.texture_slot_count, 1);
    const int32_t result = vk_vr_world_render_frame_profiled(
        base, world.data(), count, zet.data(), kol.data(), objects.data(),
        textures.data(), got.data(), &testFrame, &testWorker, &profile);
    ck(label, result, 1);
    for (size_t i = 0; i < got.size(); ++i)
        ck(label, got[i], expected[i]);
    std::free(base);
}

static void check_scene_camera_context() {
    const auto run_scene = [](const char* label,
                              const VoodkaVrWorldProfileV1& profile,
                              uint32_t sceneId) {
        init_worker();
        vk_make_camera_matrix(0, 0, 0);
        cam_cameraX = -1234;
        cam_cameraY = 271;
        cam_cameraZ = 9876;
        testFrame.camera_position[0] = 17;
        testFrame.camera_position[1] = 18;
        testFrame.camera_position[2] = 19;
        int32_t world[12]{};
        world[0] = 1;
        world[3] = 1000;
        int32_t zet[1]{};
        int32_t order[1]{};
        int32_t trace[3]{};
        uint32_t objects[4]{};
        uint16_t textures[10]{};
        const int32_t result = vk_vr_world_render_frame_scene_v1(
            nullptr, world, 1, zet, order, objects, textures, trace,
            &testFrame, &testWorker, &profile, sceneId, 0x0400, 1);
        ck(label, result, 1);
        ck(label, testFrame.camera_position[0], cam_cameraX);
        ck(label, testFrame.camera_position[1], cam_cameraY);
        ck(label, testFrame.camera_position[2], cam_cameraZ);
    };
    run_scene("scene.camera.p2", vk_vr_world_profile_p2,
              VK_RENDER_SCENE_P2);
    run_scene("scene.camera.p5", vk_vr_world_profile_p5,
              VK_RENDER_SCENE_P5);
}

static void check_profile_rejections() {
    const int32_t source[] = {0, 0, 0, 100, 0, 0, 0, 0, 0, 0, 0, 1};
    VoodkaVrWorldProfileV1 profile = vk_vr_world_profile_p2;
    uint8_t* base = static_cast<uint8_t*>(std::calloc(1, 1u << 20));
    int32_t zet[1] = {-7};
    int32_t kol[1] = {-8};
    int32_t trace[3] = {-9, -9, -9};
    uint32_t objects[4]{};
    uint16_t textures[10]{};
    const auto reject = [&](const char* name) {
        const int32_t result = vk_vr_world_render_frame_profiled(
            base, const_cast<int32_t*>(source), 1, zet, kol, objects, textures,
            trace, &testFrame, &testWorker, &profile);
        ck(name, result, 0);
        ck(name, kol[0], -8);
        ck(name, trace[0], -9);
    };
    profile.size = VK_VR_WORLD_PROFILE_V1_SIZE - 1;
    reject("reject.size");
    profile = vk_vr_world_profile_p2;
    profile.version++;
    reject("reject.version");
    profile = vk_vr_world_profile_p2;
    profile.world_record_stride_bytes = 10;
    reject("reject.stride");
    profile = vk_vr_world_profile_p2;
    profile.position_offset_bytes[2] = profile.world_record_stride_bytes;
    reject("reject.field_range");
    profile = vk_vr_world_profile_p2;
    profile.sort_depth_shift = 32;
    reject("reject.shift");
    profile = vk_vr_world_profile_p2;
    profile.sort_direction = 0;
    reject("reject.direction");
    profile = vk_vr_world_profile_p2;
    profile.max_world_records = 257;
    reject("reject.capacity");
    profile = vk_vr_world_profile_p2;
    ck("reject.base",
       vk_vr_world_render_frame_profiled(
           nullptr, const_cast<int32_t*>(source), 1, zet, kol, objects, textures,
           nullptr, &testFrame, &testWorker, &profile),
       0);
    std::free(base);
}

static void run_case();

static int benchmark_profile(const char* label,
                            const VoodkaVrWorldProfileV1& profile,
                            const int32_t* sourceWorld, int count) {
    constexpr int kSamples = 7;
    constexpr int kWarmupIterations = 64;
    const int iterations = count >= 128 ? 512 : 4096;
    const size_t wordsPerRecord = profile.world_record_stride_bytes / sizeof(int32_t);
    std::vector<int32_t> world(sourceWorld,
                               sourceWorld + wordsPerRecord * static_cast<size_t>(count));
    std::vector<int32_t> zet(static_cast<size_t>(count));
    std::vector<int32_t> order(static_cast<size_t>(count));
    std::vector<int32_t> trace(static_cast<size_t>(count) * 3);
    std::vector<uint32_t> objects(profile.object_slot_count);
    std::vector<uint16_t> textures(profile.texture_slot_count);
    auto* base = static_cast<uint8_t*>(std::calloc(1, 1u << 20));
    if (!base) {
        std::fprintf(stderr, "%s: arena allocation failed\n", label);
        return 1;
    }

    vk_make_camera_matrix(0, 0, 0);
    cam_cameraX = 0;
    cam_cameraY = 0;
    cam_cameraZ = 0;
    const auto render = [&]() {
        return vk_vr_world_render_frame_profiled(
            base, world.data(), count, zet.data(), order.data(), objects.data(),
            textures.data(), trace.data(), &testFrame, &testWorker, &profile);
    };
    for (int i = 0; i < kWarmupIterations; ++i) {
        if (!render()) {
            std::fprintf(stderr, "%s: profiled render rejected benchmark inputs\n", label);
            std::free(base);
            return 1;
        }
    }

    const std::vector<int32_t> expectedTrace = trace;
    std::vector<double> nanosecondsPerFrame;
    nanosecondsPerFrame.reserve(kSamples);
    for (int sample = 0; sample < kSamples; ++sample) {
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < iterations; ++i) {
            if (!render()) {
                std::fprintf(stderr, "%s: profiled render rejected benchmark inputs\n", label);
                std::free(base);
                return 1;
            }
        }
        const auto elapsed = std::chrono::steady_clock::now() - start;
        nanosecondsPerFrame.push_back(
            std::chrono::duration<double, std::nano>(elapsed).count() / iterations);
        if (trace != expectedTrace) {
            std::fprintf(stderr, "%s: benchmark output changed after sample %d\n", label, sample + 1);
            std::free(base);
            return 1;
        }
    }

    std::sort(nanosecondsPerFrame.begin(), nanosecondsPerFrame.end());
    const double medianNs = nanosecondsPerFrame[kSamples / 2];
    std::vector<double> deviations;
    deviations.reserve(kSamples);
    for (const double sample : nanosecondsPerFrame)
        deviations.push_back(std::abs(sample - medianNs));
    std::sort(deviations.begin(), deviations.end());
    uint64_t checksum = 1469598103934665603ull;
    for (int32_t value : trace) {
        checksum = (checksum ^ static_cast<uint32_t>(value)) * 1099511628211ull;
    }
    std::printf("world_profile_bench: %s records=%d warmup_iterations=%d samples=%d "
                "frames_per_sample=%d strategy=repeated-unpaired "
                "median_ns/frame=%.1f mad_ns/frame=%.1f frames/s=%.1f "
                "output_repeatability=pass trace=%016llx\n",
                label, count, kWarmupIterations, kSamples, iterations,
                medianNs, deviations[kSamples / 2], 1.0e9 / medianNs,
                static_cast<unsigned long long>(checksum));
    std::free(base);
    return 0;
}

static int run_benchmarks() {
    failures = 0;
    virsort_shift = 0;
    run_case();
    virsort_shift = 4;
    run_case();
    virsort_shift = 0;
    run_profile_case("benchmark.preflight.p2",
                     vk_vr_world_profile_p2,
                     vk_swiatynia_city_world,
                     vk_swiatynia_city_worldsobjects);
    run_profile_case("benchmark.preflight.p5",
                     vk_vr_world_profile_p5,
                     torus_ustep_village_world,
                     torus_ustep_village_worldsobjects);
    check_profile_rejections();
    if (failures != 0) {
        std::fprintf(stderr, "world_profile_bench: correctness preflight failed (%d failures)\n", failures);
        return 1;
    }

    char host[MAX_COMPUTERNAME_LENGTH + 1]{};
    DWORD hostLength = static_cast<DWORD>(sizeof(host));
    if (!GetComputerNameA(host, &hostLength)) std::snprintf(host, sizeof(host), "unknown");
#if defined(NDEBUG)
    constexpr const char* kBuild = "Release";
#elif defined(_DEBUG)
    constexpr const char* kBuild = "Debug";
#else
    constexpr const char* kBuild = "non-Release";
#endif
    std::printf("world_profile_bench: host=%s build=%s renderer=shared-vr-world-traversal "
                "audio=not-applicable correctness_preflight=legacy+P2+P5 output=trace "
                "paired_comparison=unavailable-single-implementation uncertainty=median+MAD\n",
                host, kBuild);
    vk_make_camera_matrix(0, 0, 0);
    cam_cameraX = 0;
    cam_cameraY = 0;
    cam_cameraZ = 0;
    if (benchmark_profile("P2", vk_vr_world_profile_p2,
                          vk_swiatynia_city_world,
                          vk_swiatynia_city_worldsobjects) != 0)
        return 1;
    if (benchmark_profile("P5", vk_vr_world_profile_p5,
                          torus_ustep_village_world,
                          torus_ustep_village_worldsobjects) != 0)
        return 1;
    return 0;
}

static void run_case(){
    srand(9981);
    for (int trial=0; trial<300 && failures<25; trial++){
        int n = 4 + (rand()%40);
        int NV = 8 + (rand()%20);
        const uint32_t REC = 0x300;
        const uint32_t OBJ = 0x4000;

        vk_make_camera_matrix(rand()&1023, rand()&1023, rand()&1023);
        cam_cameraX=(int32_t)((rand()%8001)-4000);
        cam_cameraY=(int32_t)((rand()%8001)-4000);
        cam_cameraZ=(int32_t)((rand()%8001)-4000);

        uint8_t* base=(uint8_t*)malloc(1<<21); memset(base,0,1<<21);
        int32_t* world =(int32_t*)(base+REC);
        int32_t* worldZet = (int32_t*)(base+0x2000);
        int32_t* worldKol = (int32_t*)(base+0x3000);
        // object offset table (1 per loaded obj; obj# indexes it)
        uint32_t* objects = (uint32_t*)(base+OBJ);
        uint16_t* textury = (uint16_t*)(base+OBJ+0x400);
        uint32_t* zet      = (uint32_t*)(base+REC + n*12);

        // build world records (visible field initially arbitrary; we compute
        // the real gate in the reference)
        for (int i=0;i<n;i++){
            int32_t* rec = world + i*12;
            rec[0]= (rand()&1);      // "visible" (overwritten by the loop)
            rec[1]=(int32_t)((rand()%20001)-10000);  // X
            rec[2]=(int32_t)((rand()%20001)-10000);  // Y
            rec[3]=(int32_t)((rand()%20001)-10000);  // Z
            rec[4]= i % NV;          // obj#
            rec[11]=(int32_t)(rand()%8) - 0;         // type >=0
        }
        // textury: type -> selector (word)
        for (int i=0;i<16;i++) textury[i]=(uint16_t)(1+i);
        // objects table: distinct offsets
        for (int i=0;i<NV;i++) objects[i]=0x8000 + (uint32_t)(i*200);

        // ---- reference: compute z, gate, painter order ----
        std::vector<int32_t> zr(n);
        std::vector<int8_t> visr(n);
        for (int i=0;i<n;i++){
            zr[i]=ref_z(world+i*12);
            visr[i]=(zr[i]>=1)?1:0;
        }
        // write visible gate back into world records (matches loop)
        for (int i=0;i<n;i++) world[i*12+0]=visr[i];
        // stable insertion sort of indices by low16 key, DESCENDING (far->near);
        // key=(uint16)((int16)low16(z)>>virsort_shift), matching VirSort
        std::vector<int> order(n); for(int i=0;i<n;i++) order[i]=i;
        for (int i=1;i<n;i++){
            int key=order[i];
            uint16_t kz=(uint16_t)((int16_t)(zr[key]&0xffff)>>virsort_shift); int j=i-1;
            while(j>=0 && (uint16_t)((int16_t)(zr[order[j]]&0xffff)>>virsort_shift) < kz){ order[j+1]=order[j]; j--; }
            order[j+1]=key;
        }
        // ---- expected trace stream ----
        std::vector<int32_t> eref;
        for (int k=0;k<n;k++){
            int idx=order[k];
            bool vis = world[idx*12+0]!=0;
            eref.push_back(vis?1:0);
            eref.push_back(idx);
            eref.push_back(vis? world[idx*12+4] : 0);
        }

        // ---- run port ----
        std::vector<int32_t> got(n*3);
        vk_vr_world_render_frame(base, world, n, worldZet, worldKol, objects, textury,
                                 got.data(), &testFrame, &testWorker);

        for (int i=0;i<n*3;i++) ck("loop", got[i], eref[i]);
        free(base);
    }
}

int main(int argc, char** argv){
    init_worker();
    if (argc == 2 && std::strcmp(argv[1], "--benchmark") == 0)
        return run_benchmarks();
    if (argc != 1) {
        std::fprintf(stderr, "usage: vr_world_loop_selftest [--benchmark]\n");
        return 2;
    }
    virsort_shift = 0;   // swiatynia city (P2) mode (torus ustep village (P5) would be 4)
    // also exercise the zero-count / all-invisible edge: n=1 behind camera
    {
        srand(7);
        const uint32_t REC=0x300;
        uint8_t* base=(uint8_t*)malloc(1<<21); memset(base,0,1<<21);
        int32_t* world=(int32_t*)(base+REC);
        int32_t* zet=(int32_t*)(base+0x2000);
        int32_t* kol=(int32_t*)(base+0x3000);
        uint32_t objects[2]={0x8000,0x8200};
        uint16_t textury[4]={1,2,3,4};
        int32_t got[3]={-1,-1,-1};
        world[0]=0; world[1]=0;world[2]=0;world[3]=-100;world[4]=1; world[11]=3;
        vk_vr_world_render_frame(base, world, 1, zet, kol, objects, textury,
                                 got, &testFrame, &testWorker);
        ck("edge.drawn", got[0], 0);
        ck("edge.idx", got[1], 0);
        ck("edge.obj", got[2], 0);
        free(base);
    }
    run_case();

    // P5's distinct original radix key and the legacy public entry point must
    // remain compatible while scene callers move to explicit profiles.
    virsort_shift = 4;
    run_case();
    virsort_shift = 0;

    run_profile_case("profile.p2.world",
                     vk_vr_world_profile_p2,
                     vk_swiatynia_city_world,
                     vk_swiatynia_city_worldsobjects);
    run_profile_case("profile.p5.world",
                     vk_vr_world_profile_p5,
                     torus_ustep_village_world,
                     torus_ustep_village_worldsobjects);
    check_scene_camera_context();

    // Exercise non-default record offsets/stride, a non-default visibility
    // threshold, ascending order, shifted keys, and bounded slot remapping.
    VoodkaVrWorldProfileV1 custom = vk_vr_world_profile_p2;
    custom.world_record_stride_bytes = 64;
    custom.visible_offset_bytes = 4;
    custom.position_offset_bytes[0] = 12;
    custom.position_offset_bytes[1] = 20;
    custom.position_offset_bytes[2] = 28;
    custom.object_slot_offset_bytes = 36;
    custom.texture_slot_offset_bytes = 40;
    custom.angles_offset_bytes = 44;
    custom.minimum_visible_depth = 120;
    custom.sort_depth_shift = 4;
    custom.sort_direction = VK_VR_WORLD_SORT_NEAR_TO_FAR;
    custom.object_table_stride_bytes = 8;
    custom.object_slot_bias = 1;
    custom.object_slot_count = 4;
    custom.texture_table_stride_bytes = 4;
    custom.texture_slot_bias = 2;
    custom.texture_slot_count = 6;
    int32_t customWorld[8 * 16]{};
    const int32_t zValues[8] = {-700, -50, 0, 80, 120, 121, 600, 2400};
    for (int i = 0; i < 8; ++i) {
        int32_t* record = customWorld + i * 16;
        record[3] = (i - 4) * 200;
        record[5] = (i % 3) * 80;
        record[7] = zValues[i];
        record[9] = i % 4;
        record[10] = i % 5;
    }
    run_profile_case("profile.custom.layout", custom, customWorld, 8);
    check_profile_rejections();
    if (failures==0){ std::printf("vr_world_loop.crosscheck: OK\n"); return 0; }
    std::printf("vr_world_loop.crosscheck: %d failure(s)\n", failures);
    return 1;
}
