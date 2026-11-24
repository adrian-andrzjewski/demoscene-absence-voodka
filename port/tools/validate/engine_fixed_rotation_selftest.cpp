#include "fixed_rotation_q15.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <vector>

namespace {

int failures = 0;

void check(const char* name, bool passed) {
    std::printf("%-42s %s\n", name, passed ? "PASS" : "FAIL");
    if (!passed) {
        ++failures;
    }
}

int32_t wrap_i32(int64_t value) {
    const uint32_t bits = static_cast<uint32_t>(static_cast<uint64_t>(value));
    int32_t result;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

int64_t signed_i32(int32_t value) {
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits <= static_cast<uint32_t>(INT32_MAX)
               ? static_cast<int64_t>(bits)
               : static_cast<int64_t>(bits) - (int64_t{1} << 32);
}

int32_t arithmetic_shift_15(int32_t value) {
    constexpr int64_t divisor = int64_t{1} << 15;
    const int64_t wide = signed_i32(value);
    const int64_t shifted = wide >= 0
                                ? wide / divisor
                                : -((-wide + divisor - 1) / divisor);
    return static_cast<int32_t>(shifted);
}

int16_t low_i16(int32_t value) {
    const uint16_t bits = static_cast<uint16_t>(static_cast<uint32_t>(value));
    int16_t result;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

struct Matrix {
    std::array<int32_t, 9> terms{};
};

std::array<int16_t, 1024> make_sine_table() {
    std::array<int16_t, 1024> table{};
    for (int i = 0; i < 1024; ++i) {
        const double angle = 2.0 * 3.14159265358979323846 * i / 1024.0;
        table[static_cast<size_t>(i)] = static_cast<int16_t>(
            std::lround(std::sin(angle) * 32767.0));
    }
    return table;
}

const auto sine = make_sine_table();

Matrix reference_matrix(const std::array<int16_t, 3>& angles) {
    const auto sample = [](int16_t angle) -> int32_t {
        return sine[static_cast<uint16_t>(angle) & 1023];
    };
    const auto cosine = [](int16_t angle) -> int32_t {
        return sine[(static_cast<uint16_t>(angle) + 256) & 1023];
    };
    const int32_t sx = sample(angles[0]);
    const int32_t cx = cosine(angles[0]);
    const int32_t sy = sample(angles[1]);
    const int32_t cy = cosine(angles[1]);
    const int32_t sz = sample(angles[2]);
    const int32_t cz = cosine(angles[2]);
    const auto mul = [](int32_t a, int32_t b) {
        return wrap_i32(static_cast<int64_t>(a) * b);
    };
    const auto add = [](int32_t a, int32_t b) {
        return wrap_i32(static_cast<int64_t>(a) + b);
    };
    const auto sub = [](int32_t a, int32_t b) {
        return wrap_i32(static_cast<int64_t>(a) - b);
    };

    Matrix matrix;
    int32_t eax = mul(cy, cz);
    matrix.terms[0] = arithmetic_shift_15(eax);

    eax = mul(cx, sz);
    int32_t ebx = arithmetic_shift_15(mul(sx, sy));
    ebx = mul(ebx, cz);
    matrix.terms[1] = arithmetic_shift_15(sub(ebx, eax));

    eax = mul(sx, sz);
    ebx = arithmetic_shift_15(mul(cx, sy));
    ebx = mul(ebx, cz);
    matrix.terms[2] = arithmetic_shift_15(add(ebx, eax));

    matrix.terms[3] = arithmetic_shift_15(mul(cy, sz));

    eax = mul(cx, cz);
    ebx = arithmetic_shift_15(mul(sx, sy));
    ebx = mul(ebx, sz);
    matrix.terms[4] = arithmetic_shift_15(add(ebx, eax));

    eax = mul(sx, cz);
    ebx = arithmetic_shift_15(mul(cx, sy));
    ebx = mul(ebx, sz);
    matrix.terms[5] = arithmetic_shift_15(sub(ebx, eax));

    matrix.terms[6] = wrap_i32(-static_cast<int64_t>(sy));
    matrix.terms[7] = arithmetic_shift_15(mul(sx, cy));
    matrix.terms[8] = arithmetic_shift_15(mul(cx, cy));
    return matrix;
}

int16_t rotate_component(const Matrix& matrix,
                         const std::array<int16_t, 3>& xyz,
                         size_t row) {
    int32_t sum = 0;
    for (size_t column = 0; column < 3; ++column) {
        const int32_t product = wrap_i32(
            static_cast<int64_t>(xyz[column]) * matrix.terms[row * 3 + column]);
        sum = wrap_i32(static_cast<int64_t>(sum) + arithmetic_shift_15(product));
    }
    return low_i16(sum);
}

VkEngineFixedRotationBuildViewV1 make_build_view(
    const std::array<int16_t, 3>& angles,
    std::array<int32_t, 9>& matrix) {
    VkEngineFixedRotationBuildViewV1 view{};
    view.struct_size = sizeof(view);
    view.version = VK_ENGINE_FIXED_ROTATION_ABI_VERSION;
    view.angles_xyz = angles.data();
    view.angles_byte_length = sizeof(angles);
    view.matrix_q15 = matrix.data();
    view.matrix_byte_length = sizeof(matrix);
    return view;
}

VkEngineFixedRotationApplyViewV1 make_apply_view(
    const std::vector<int16_t>& input,
    std::vector<int16_t>& output,
    const std::array<int32_t, 9>& matrix,
    uint32_t count) {
    VkEngineFixedRotationApplyViewV1 view{};
    view.struct_size = sizeof(view);
    view.version = VK_ENGINE_FIXED_ROTATION_ABI_VERSION;
    view.input_xyz = input.data();
    view.input_byte_length = input.size() * sizeof(int16_t);
    view.output_records = output.data();
    view.output_byte_length = output.size() * sizeof(int16_t);
    view.matrix_q15 = matrix.data();
    view.matrix_byte_length = sizeof(matrix);
    view.record_count = count;
    return view;
}

}  // namespace

int main() {
    std::printf("engine_fixed_rotation_selftest: independent fixed-point oracle\n");

    bool matrix_parity = true;
    std::vector<std::array<int16_t, 3>> angle_cases;
    angle_cases.reserve(1056);
    for (int32_t step = 0; step < 1024; ++step) {
        angle_cases.push_back({
            static_cast<int16_t>(step),
            static_cast<int16_t>((step * 37) & 1023),
            static_cast<int16_t>(-step)});
    }
    angle_cases.push_back({INT16_MIN, INT16_MAX, -1});
    angle_cases.push_back({INT16_MAX, INT16_MIN, 32767});
    angle_cases.push_back({-1025, -1024, -1023});
    angle_cases.push_back({0, 256, 512});

    std::array<int32_t, 9> actual_matrix{};
    for (const auto& angles : angle_cases) {
        auto build = make_build_view(angles, actual_matrix);
        const auto expected = reference_matrix(angles);
        const uint32_t status = vk_engine_fixed_rotation_matrix_q15_v1(&build);
        matrix_parity &= status == VK_ENGINE_FIXED_ROTATION_STATUS_OK &&
                         actual_matrix == expected.terms;
    }
    check("all matrix terms across 1024 angle steps", matrix_parity);

    bool vertex_parity = true;
    bool normal_parity = true;
    std::mt19937 random(0x564f4f44u);
    std::uniform_int_distribution<int32_t> word_distribution(INT16_MIN, INT16_MAX);
    const std::array<int16_t, 12> edge_values = {
        INT16_MIN, INT16_MAX, 0, -1, 1, INT16_MIN, INT16_MAX, -32767,
        32766, -16384, 16384, -7};
    constexpr uint32_t record_count = 257;
    for (size_t angle_index = 0; angle_index < angle_cases.size(); angle_index += 17) {
        const auto& angles = angle_cases[angle_index];
        const Matrix expected_matrix = reference_matrix(angles);
        auto build = make_build_view(angles, actual_matrix);
        vertex_parity &=
            vk_engine_fixed_rotation_matrix_q15_v1(&build) ==
                VK_ENGINE_FIXED_ROTATION_STATUS_OK &&
            actual_matrix == expected_matrix.terms;

        std::vector<int16_t> input(static_cast<size_t>(record_count) * 3);
        std::vector<int16_t> vertices(input.size(), static_cast<int16_t>(0x5555));
        std::vector<int16_t> normals(static_cast<size_t>(record_count) * 2,
                                     static_cast<int16_t>(0x5555));
        for (size_t i = 0; i < input.size(); ++i) {
            input[i] = i < edge_values.size()
                           ? edge_values[i]
                           : static_cast<int16_t>(word_distribution(random));
        }

        auto vertex_view = make_apply_view(input, vertices, actual_matrix,
                                           record_count);
        vertex_parity &= vk_engine_rotate_i16_xyz_q15_v1(&vertex_view) ==
                         VK_ENGINE_FIXED_ROTATION_STATUS_OK;
        auto normal_view = make_apply_view(input, normals, actual_matrix,
                                           record_count);
        normal_parity &=
            vk_engine_rotate_i16_normals_xy_q15_v1(&normal_view) ==
            VK_ENGINE_FIXED_ROTATION_STATUS_OK;

        for (size_t i = 0; i < record_count; ++i) {
            const std::array<int16_t, 3> xyz = {
                input[i * 3], input[i * 3 + 1], input[i * 3 + 2]};
            const int16_t x = rotate_component(expected_matrix, xyz, 0);
            const int16_t y = rotate_component(expected_matrix, xyz, 1);
            const int16_t z = rotate_component(expected_matrix, xyz, 2);
            vertex_parity &= vertices[i * 3] == x &&
                             vertices[i * 3 + 1] == y &&
                             vertices[i * 3 + 2] == z;
            normal_parity &= normals[i * 2] == x && normals[i * 2 + 1] == y;
        }
    }
    check("signed-word XYZ record parity and wrap", vertex_parity);
    check("XY-only normal record parity and wrap", normal_parity);

    std::array<int16_t, 3> angles = {17, -257, 903};
    std::array<int32_t, 9> matrix{};
    auto build = make_build_view(angles, matrix);
    const Matrix expected_matrix = reference_matrix(angles);
    bool invalid_build_rejected = false;
    build.angles_byte_length = 5;
    std::array<int32_t, 9> untouched{};
    untouched.fill(0x12345678);
    build.matrix_q15 = untouched.data();
    invalid_build_rejected =
        vk_engine_fixed_rotation_matrix_q15_v1(&build) ==
            VK_ENGINE_FIXED_ROTATION_STATUS_INVALID_VIEW &&
        std::all_of(untouched.begin(), untouched.end(),
                    [](int32_t value) { return value == 0x12345678; });
    check("short matrix input rejected before write", invalid_build_rejected);

    std::vector<int16_t> input = {-32768, 32767, 12345};
    std::vector<int16_t> output(3, static_cast<int16_t>(0x2222));
    auto invalid_apply = make_apply_view(input, output, matrix, 1);
    invalid_apply.output_byte_length = 5;
    const bool short_output_rejected =
        vk_engine_rotate_i16_xyz_q15_v1(&invalid_apply) ==
            VK_ENGINE_FIXED_ROTATION_STATUS_INVALID_VIEW &&
        output == std::vector<int16_t>(3, static_cast<int16_t>(0x2222));
    check("short output rejected before write", short_output_rejected);

    invalid_apply = make_apply_view(input, output, matrix, 1);
    invalid_apply.output_records = input.data();
    invalid_apply.output_byte_length = input.size() * sizeof(int16_t);
    check("overlapping input/output rejected",
          vk_engine_rotate_i16_xyz_q15_v1(&invalid_apply) ==
              VK_ENGINE_FIXED_ROTATION_STATUS_INVALID_VIEW);

    invalid_apply = make_apply_view(input, output, matrix, 1);
    invalid_apply.version++;
    check("unsupported apply view version rejected",
          vk_engine_rotate_i16_xyz_q15_v1(&invalid_apply) ==
              VK_ENGINE_FIXED_ROTATION_STATUS_INVALID_VIEW);

    invalid_apply = make_apply_view(input, output, matrix, 1);
    invalid_apply.input_xyz = reinterpret_cast<const int16_t*>(
        std::numeric_limits<uintptr_t>::max() - 5u);
    check("input pointer-end overflow rejected",
          vk_engine_rotate_i16_xyz_q15_v1(&invalid_apply) ==
              VK_ENGINE_FIXED_ROTATION_STATUS_INVALID_VIEW);

    invalid_apply = make_apply_view(input, output, matrix, 1);
    invalid_apply.matrix_q15 = reinterpret_cast<const int32_t*>(
        std::numeric_limits<uintptr_t>::max() - 31u);
    check("matrix pointer-end overflow rejected",
          vk_engine_rotate_i16_xyz_q15_v1(&invalid_apply) ==
              VK_ENGINE_FIXED_ROTATION_STATUS_INVALID_VIEW);

    auto empty = VkEngineFixedRotationApplyViewV1{};
    empty.struct_size = sizeof(empty);
    empty.version = VK_ENGINE_FIXED_ROTATION_ABI_VERSION;
    check("empty transform accepts null spans",
          vk_engine_rotate_i16_xyz_q15_v1(&empty) ==
                  VK_ENGINE_FIXED_ROTATION_STATUS_OK &&
              vk_engine_rotate_i16_normals_xy_q15_v1(&empty) ==
                  VK_ENGINE_FIXED_ROTATION_STATUS_OK);

    check("build view version rejection",
          (build.version = VK_ENGINE_FIXED_ROTATION_ABI_VERSION + 1,
           vk_engine_fixed_rotation_matrix_q15_v1(&build) ==
               VK_ENGINE_FIXED_ROTATION_STATUS_INVALID_VIEW));

    return failures == 0 ? 0 : 1;
}
