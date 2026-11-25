#include "stable_radix_sort_u32.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <random>
#include <vector>

namespace {

int failures = 0;

void check(const char* name, bool passed) {
    std::printf("%-48s %s\n", name, passed ? "PASS" : "FAIL");
    if (!passed) {
        ++failures;
    }
}

VkEngineStableRadixSortU32ViewV1 make_view(
    const uint32_t* input,
    uint64_t input_bytes,
    uint32_t* output,
    uint64_t output_bytes,
    uint32_t* scratch,
    uint64_t scratch_bytes,
    uint32_t count) {
    VkEngineStableRadixSortU32ViewV1 view{};
    view.struct_size = sizeof(view);
    view.version = VK_ENGINE_STABLE_RADIX_SORT_U32_ABI_VERSION;
    view.input_values = input;
    view.input_byte_length = input_bytes;
    view.output_values = output;
    view.output_byte_length = output_bytes;
    view.scratch_values = scratch;
    view.scratch_byte_length = scratch_bytes;
    view.element_count = count;
    return view;
}

bool run_separate_case(const char* name, const std::vector<uint32_t>& input,
                       bool report = true) {
    std::vector<uint32_t> output(input.size(), 0xA5A5A5A5u);
    std::vector<uint32_t> scratch(input.size(), 0x5A5A5A5Au);
    const std::vector<uint32_t> input_before = input;
    std::vector<uint32_t> expected = input;
    std::stable_sort(expected.begin(), expected.end());

    auto view = make_view(input.data(), input.size() * sizeof(uint32_t),
                          output.data(), output.size() * sizeof(uint32_t),
                          scratch.data(), scratch.size() * sizeof(uint32_t),
                          static_cast<uint32_t>(input.size()));
    const uint32_t status = vk_engine_stable_radix_sort_u32_v1(&view);
    const bool passed = status == VK_ENGINE_STABLE_RADIX_SORT_U32_STATUS_OK &&
                        output == expected && input == input_before;
    if (report) {
        check(name, passed);
    }
    return passed;
}

bool run_in_place_case(const char* name, const std::vector<uint32_t>& input) {
    std::vector<uint32_t> values = input;
    std::vector<uint32_t> scratch(input.size(), 0xC3C3C3C3u);
    std::vector<uint32_t> expected = input;
    std::stable_sort(expected.begin(), expected.end());
    auto view = make_view(values.data(), values.size() * sizeof(uint32_t),
                          values.data(), values.size() * sizeof(uint32_t),
                          scratch.data(), scratch.size() * sizeof(uint32_t),
                          static_cast<uint32_t>(values.size()));
    const uint32_t status = vk_engine_stable_radix_sort_u32_v1(&view);
    const bool passed = status == VK_ENGINE_STABLE_RADIX_SORT_U32_STATUS_OK &&
                        values == expected;
    check(name, passed);
    return passed;
}

bool reject_without_writes(const char* name,
                           VkEngineStableRadixSortU32ViewV1 view,
                           const std::vector<uint32_t>& input,
                           const std::vector<uint32_t>& output,
                           const std::vector<uint32_t>& scratch) {
    const auto input_before = input;
    const auto output_before = output;
    const auto scratch_before = scratch;
    const uint32_t status = vk_engine_stable_radix_sort_u32_v1(&view);
    const bool passed =
        status == VK_ENGINE_STABLE_RADIX_SORT_U32_STATUS_INVALID_VIEW &&
        input == input_before && output == output_before &&
        scratch == scratch_before;
    check(name, passed);
    return passed;
}

}  // namespace

int main() {
    std::printf("engine_radix_sort_selftest: bounded unsigned radix sort\n");

    const std::vector<uint32_t> edge_values = {
        UINT32_MAX, 0u, 0x80000000u, 0x7fffffffu, 1u, 0u,
        UINT32_MAX, 0xff000000u, 0x00ffffffu, 0x01000000u,
        0x00000100u, 0x00010000u, 0x000000ffu, 0x0000ffffu,
        0x7fffffffu, 0x80000000u, 42u, 42u, 42u};
    run_separate_case("unsigned boundaries and duplicate values", edge_values);
    run_in_place_case("exact input/output alias", edge_values);

    bool sizes_passed = true;
    for (const size_t count : {size_t{1}, size_t{2}, size_t{15}, size_t{16},
                               size_t{255}, size_t{256}, size_t{257},
                               size_t{4097}}) {
        std::vector<uint32_t> values(count);
        for (size_t i = 0; i < count; ++i) {
            const uint32_t lane = static_cast<uint32_t>((i * 73u) & 0xffu);
            values[i] = (static_cast<uint32_t>(count - i) << 16) |
                        (lane << 8) | (static_cast<uint32_t>(i) & 0xffu);
        }
        sizes_passed &= run_separate_case("count boundary / repeated radix lanes",
                                          values, false);
    }
    check("all count-size cases", sizes_passed);

    std::mt19937 random(0x564F4F44u);
    std::uniform_int_distribution<uint32_t> full_values(0, UINT32_MAX);
    std::uniform_int_distribution<uint32_t> duplicate_values(0, 31);
    bool random_passed = true;
    for (uint32_t trial = 0; trial < 64; ++trial) {
        const size_t count = 1 + (trial * 67u) % 2049u;
        std::vector<uint32_t> values(count);
        for (uint32_t& value : values) {
            value = trial & 1u ? full_values(random) : duplicate_values(random);
        }
        random_passed &= run_separate_case("deterministic randomized oracle case",
                                            values, false);
    }
    check("randomized cases", random_passed);

    {
        const std::vector<uint32_t> input = {9u, 1u, 7u, 1u, 0u, UINT32_MAX};
        std::vector<uint32_t> storage(input.size() + 1, 0xDEADBEEFu);
        std::copy(input.begin(), input.end(), storage.begin());
        std::vector<uint32_t> scratch(input.size());
        auto view = make_view(storage.data(), input.size() * sizeof(uint32_t),
                              storage.data() + 1,
                              input.size() * sizeof(uint32_t),
                              scratch.data(), scratch.size() * sizeof(uint32_t),
                              static_cast<uint32_t>(input.size()));
        const uint32_t status = vk_engine_stable_radix_sort_u32_v1(&view);
        std::vector<uint32_t> expected = input;
        std::stable_sort(expected.begin(), expected.end());
        check("partial input/output overlap", status == VK_ENGINE_STABLE_RADIX_SORT_U32_STATUS_OK &&
              std::equal(expected.begin(), expected.end(), storage.begin() + 1));
    }

    {
        auto empty = make_view(nullptr, 0, nullptr, 0, nullptr, 0, 0);
        check("empty null spans", vk_engine_stable_radix_sort_u32_v1(&empty) ==
              VK_ENGINE_STABLE_RADIX_SORT_U32_STATUS_OK);
        check("null view", vk_engine_stable_radix_sort_u32_v1(nullptr) ==
              VK_ENGINE_STABLE_RADIX_SORT_U32_STATUS_INVALID_VIEW);
    }

    std::vector<uint32_t> input = {7u, 4u, 7u, 0u, UINT32_MAX, 1u, 2u, 3u};
    std::vector<uint32_t> output(input.size(), 0x11111111u);
    std::vector<uint32_t> scratch(input.size(), 0x22222222u);
    const uint64_t bytes = input.size() * sizeof(uint32_t);
    const auto valid = make_view(input.data(), bytes, output.data(), bytes,
                                 scratch.data(), bytes,
                                 static_cast<uint32_t>(input.size()));
    auto invalid = valid;
    invalid.struct_size--;
    reject_without_writes("undersized versioned header", invalid, input, output, scratch);
    invalid = valid;
    invalid.version++;
    reject_without_writes("unsupported ABI version", invalid, input, output, scratch);
    invalid = valid;
    invalid.reserved = 1;
    reject_without_writes("nonzero reserved field", invalid, input, output, scratch);
    invalid = valid;
    invalid.input_byte_length = bytes - sizeof(uint32_t);
    reject_without_writes("short input span", invalid, input, output, scratch);
    invalid = valid;
    invalid.output_byte_length = bytes - sizeof(uint32_t);
    reject_without_writes("short output span", invalid, input, output, scratch);
    invalid = valid;
    invalid.scratch_byte_length = bytes - sizeof(uint32_t);
    reject_without_writes("short scratch span", invalid, input, output, scratch);
    invalid = valid;
    invalid.input_values = nullptr;
    reject_without_writes("null nonempty input", invalid, input, output, scratch);
    invalid = valid;
    invalid.output_values = nullptr;
    reject_without_writes("null nonempty output", invalid, input, output, scratch);
    invalid = valid;
    invalid.scratch_values = nullptr;
    reject_without_writes("null nonempty scratch", invalid, input, output, scratch);
    invalid = valid;
    invalid.input_values = reinterpret_cast<const uint32_t*>(
        reinterpret_cast<std::uintptr_t>(input.data()) + 1u);
    reject_without_writes("unaligned input span", invalid, input, output, scratch);
    invalid = valid;
    invalid.output_values = reinterpret_cast<uint32_t*>(
        reinterpret_cast<std::uintptr_t>(output.data()) + 1u);
    reject_without_writes("unaligned output span", invalid, input, output, scratch);
    invalid = valid;
    invalid.scratch_values = reinterpret_cast<uint32_t*>(
        reinterpret_cast<std::uintptr_t>(scratch.data()) + 1u);
    reject_without_writes("unaligned scratch span", invalid, input, output, scratch);

    invalid = valid;
    invalid.scratch_values = const_cast<uint32_t*>(valid.input_values);
    reject_without_writes("scratch overlaps input", invalid, input, output, scratch);
    invalid = valid;
    invalid.scratch_values = valid.output_values;
    reject_without_writes("scratch overlaps output", invalid, input, output, scratch);

    const std::uintptr_t high_aligned =
        std::numeric_limits<std::uintptr_t>::max() - 3u;
    invalid = valid;
    invalid.input_values = reinterpret_cast<const uint32_t*>(high_aligned);
    reject_without_writes("input pointer-end overflow", invalid, input, output, scratch);
    invalid = valid;
    invalid.output_values = reinterpret_cast<uint32_t*>(high_aligned);
    reject_without_writes("output pointer-end overflow", invalid, input, output, scratch);
    invalid = valid;
    invalid.scratch_values = reinterpret_cast<uint32_t*>(high_aligned);
    reject_without_writes("scratch pointer-end overflow", invalid, input, output, scratch);

    return failures == 0 ? 0 : 1;
}
