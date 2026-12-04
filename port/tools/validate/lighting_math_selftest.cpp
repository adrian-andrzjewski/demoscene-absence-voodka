#include "lighting_math.h"
#include "sprite_color_q16.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <utility>

namespace {

using voodka::render::color::expandDac6;
using voodka::render::color::linearQ16ToSrgb8V1;
using voodka::render::color::srgbToLinearQ16V1;
using namespace voodka::render::lighting;

int failures = 0;
constexpr double kPreparedGgxMaximumAbsoluteError = 1.0e-6;
constexpr double kPreparedGgxMaximumScaledError = 1.0e-6;

#define CHECK(expression)                                                     \
    do {                                                                      \
        if (!(expression)) {                                                  \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__,    \
                         #expression);                                        \
            ++failures;                                                       \
        }                                                                     \
    } while (0)

bool close(double a, double b, double absoluteTolerance,
           double relativeTolerance = 0.0) {
    return std::abs(a - b) <=
           absoluteTolerance + relativeTolerance * std::max(std::abs(a),
                                                             std::abs(b));
}

bool zero(const Rgbd& value) {
    return value.r == 0.0 && value.g == 0.0 && value.b == 0.0;
}

BrdfMaterial material(double metallic, double roughness, double ior,
                      Rgbd color = {0.8, 0.6, 0.4}) {
    return {color, metallic, roughness, ior};
}

void testLambertAndInputs() {
    Rgbd result{};
    const Rgbd albedo{0.25, 0.5, 1.0};
    CHECK(evaluateLambertBrdf(albedo, {0, 0, 1}, {0, 0, 2}, {0, 0, 3},
                              result) == MathResult::Success);
    CHECK(close(result.r, 0.25 / kPi, 1.0e-15));
    CHECK(close(result.g, 0.5 / kPi, 1.0e-15));
    CHECK(close(result.b, 1.0 / kPi, 1.0e-15));

    CHECK(evaluateLambertBrdf(albedo, {0, 0, 1}, {0, 0, -1}, {0, 0, 1},
                              result) == MathResult::Success);
    CHECK(zero(result));
    CHECK(evaluateLambertBrdf(albedo, {0, 0, 0}, {0, 0, 1}, {0, 0, 1},
                              result) == MathResult::DegenerateDirection);
    CHECK(zero(result));
    CHECK(evaluateLambertBrdf({-0.1, 0.5, 0.5}, {0, 0, 1}, {0, 0, 1},
                              {0, 0, 1}, result) == MathResult::OutOfRange);
    CHECK(zero(result));
    CHECK(evaluateLambertBrdf(
              {std::numeric_limits<double>::quiet_NaN(), 0.5, 0.5},
              {0, 0, 1}, {0, 0, 1}, {0, 0, 1}, result) ==
          MathResult::NonFinite);
}

void testGgxReciprocity() {
    const Vec3d normal{0.0, 0.0, 1.0};
    const std::array<Vec3d, 4> directions = {{
        {0.0, 0.0, 1.0},
        {0.6, 0.1, 0.8},
        {-0.3, 0.4, 0.7},
        {0.9, -0.05, 0.43},
    }};
    for (double metallic : {0.0, 0.35, 1.0}) {
        for (double roughness : {0.0, 0.08, 0.25, 0.5, 0.9, 1.0}) {
            const BrdfMaterial pbr = material(metallic, roughness, 1.5);
            for (const Vec3d& light : directions) {
                for (const Vec3d& view : directions) {
                    Rgbd forward{}, reverse{};
                    CHECK(evaluateCookTorranceGgx(
                              pbr, normal, light, view, forward) ==
                          MathResult::Success);
                    CHECK(evaluateCookTorranceGgx(
                              pbr, normal, view, light, reverse) ==
                          MathResult::Success);
                    CHECK(close(forward.r, reverse.r, 1.0e-12, 1.0e-11));
                    CHECK(close(forward.g, reverse.g, 1.0e-12, 1.0e-11));
                    CHECK(close(forward.b, reverse.b, 1.0e-12, 1.0e-11));
                    CHECK(forward.r >= 0.0 && forward.g >= 0.0 &&
                          forward.b >= 0.0);
                }
            }
        }
    }

    Rgbd result{};
    CHECK(evaluateCookTorranceGgx(material(0.0, 0.5, 1.5), normal,
                                  {0, 0, 1}, {0, 0, 1}, result) ==
          MathResult::Success);
    const double dielectricF0 = std::pow((1.5 - 1.0) / (1.5 + 1.0), 2.0);
    CHECK(close(dielectricF0, 0.04, 1.0e-15));
    CHECK(evaluateCookTorranceGgx(material(0.0, 0.5, 0.9), normal,
                                  {0, 0, 1}, {0, 0, 1}, result) ==
          MathResult::OutOfRange);
    CHECK(zero(result));
    CHECK(evaluateCookTorranceGgx(
              material(0, 0.5, 1.5,
                       {std::numeric_limits<double>::infinity(), 0, 0}),
              normal, {0, 0, 1}, {0, 0, 1}, result) ==
          MathResult::NonFinite);
    CHECK(zero(result));
}

void testPreparedGgxAgainstReference() {
    const auto normalized = [](Vec3d value) {
        UnitVec3d result{};
        CHECK(makeUnitDirection(value, result) == MathResult::Success);
        return result;
    };
    const std::array<Vec3d, 4> directions = {{
        {0.0, 0.0, 1.0},
        {0.6, 0.1, 0.8},
        {-0.3, 0.4, 0.7},
        {0.99995, 0.0, 0.0099995},
    }};
    const std::array<Vec3d, 3> normals = {{
        {0.0, 0.0, 1.0}, {0.2, -0.4, 0.89}, {-0.35, 0.22, 0.91},
    }};
    uint32_t comparisons = 0;
    double maximumAbsoluteError = 0.0;
    double maximumScaledError = 0.0;
    for (double metallic : {0.0, 0.35, 1.0}) {
        for (double roughness : {0.0, 0.08, 0.25, 0.5, 0.9, 1.0}) {
            for (double ior : {1.0, 1.5, 3.0}) {
                const BrdfMaterial templateMaterial =
                    material(metallic, roughness, ior);
                PreparedGgxMaterial prepared{};
                CHECK(prepareCookTorranceGgx(templateMaterial, prepared) ==
                      MathResult::Success);
                for (const Vec3d& normalInput : normals) {
                    for (const Vec3d& lightInput : directions) {
                        for (const Vec3d& viewInput : directions) {
                            const Rgbd baseColor{
                                0.15 + (comparisons % 5u) * 0.16,
                                0.9 - (comparisons % 7u) * 0.11,
                                0.35 + (comparisons % 3u) * 0.2};
                            const BrdfMaterial current{
                                baseColor, metallic, roughness, ior};
                            Rgbd reference{}, optimized{};
                            CHECK(evaluateCookTorranceGgx(
                                      current, normalInput, lightInput,
                                      viewInput, reference) ==
                                  MathResult::Success);
                            CHECK(evaluateCookTorranceGgxPrepared(
                                      prepared, baseColor, normalInput,
                                      normalized(lightInput), viewInput,
                                      optimized) == MathResult::Success);
                            for (const auto& channel : {
                                     std::pair{optimized.r, reference.r},
                                     std::pair{optimized.g, reference.g},
                                     std::pair{optimized.b, reference.b}}) {
                                const double error =
                                    std::abs(channel.first - channel.second);
                                maximumAbsoluteError = std::max(
                                    maximumAbsoluteError, error);
                                maximumScaledError = std::max(
                                    maximumScaledError,
                                    error / std::max(1.0,
                                        std::abs(channel.second)));
                            }
                            ++comparisons;
                        }
                    }
                }
            }
        }
    }
    CHECK(comparisons == 2592);
    std::printf("[lighting_math] prepared GGX grid: %u cases, max absolute error=%.9g, max scaled error=%.9g\n",
                comparisons, maximumAbsoluteError, maximumScaledError);
    CHECK(maximumAbsoluteError <= kPreparedGgxMaximumAbsoluteError &&
          maximumScaledError <= kPreparedGgxMaximumScaledError);

    PreparedGgxMaterial prepared{};
    CHECK(prepareCookTorranceGgx(material(0.2, 0.4, 1.5), prepared) ==
          MathResult::Success);
    UnitVec3d invalidDirection{};
    CHECK(makeUnitDirection({0, 0, 0}, invalidDirection) ==
          MathResult::DegenerateDirection);

    UnitVec3d directionWithLength{};
    double measuredLength = 0.0;
    CHECK(makeUnitDirectionWithLength({3.0, 4.0, 0.0},
                                      directionWithLength,
                                      measuredLength) == MathResult::Success);
    CHECK(std::abs(measuredLength - 5.0) <= 1.0e-14);
    CHECK(std::abs(directionWithLength.value.x - 0.6) <= 1.0e-14 &&
          std::abs(directionWithLength.value.y - 0.8) <= 1.0e-14 &&
          directionWithLength.value.z == 0.0);
}

void testPreparedGgxCoAlignedAgainstReference() {
    const std::array<Vec3d, 4> directions = {{
        {0.0, 0.0, 1.0},
        {0.6, 0.1, 0.8},
        {-0.3, 0.4, 0.7},
        {0.99995, 0.0, 0.0099995},
    }};
    const std::array<Vec3d, 3> normals = {{
        {0.0, 0.0, 1.0},
        {0.2, -0.4, 0.89},
        {-0.35, 0.22, 0.91},
    }};
    uint32_t comparisons = 0;
    double maximumAbsoluteError = 0.0;
    for (double metallic : {0.0, 0.35, 1.0}) {
        for (double roughness : {0.0, 0.08, 0.25, 0.5, 0.9, 1.0}) {
            for (double ior : {1.0, 1.5, 3.0}) {
                PreparedGgxMaterial prepared{};
                CHECK(prepareCookTorranceGgx(
                          material(metallic, roughness, ior), prepared) ==
                      MathResult::Success);
                for (const Vec3d& normal : normals) {
                    for (const Vec3d& inputDirection : directions) {
                        UnitVec3d direction{};
                        CHECK(makeUnitDirection(inputDirection, direction) ==
                              MathResult::Success);
                        const Rgbd baseColor{
                            0.15 + (comparisons % 5u) * 0.16,
                            0.9 - (comparisons % 7u) * 0.11,
                            0.35 + (comparisons % 3u) * 0.2};
                        Rgbd reference{};
                        Rgbd coAligned{};
                        double coAlignedNoL = 0.0;
                        CHECK(evaluateCookTorranceGgx(
                                  material(metallic, roughness, ior, baseColor),
                                  normal, direction.value, direction.value,
                                  reference) == MathResult::Success);
                        CHECK(evaluateCookTorranceGgxPreparedCoAligned(
                                  prepared, baseColor, normal, direction,
                                  coAligned, &coAlignedNoL) ==
                              MathResult::Success);
                        for (const auto& channel : {
                                 std::pair{coAligned.r, reference.r},
                                 std::pair{coAligned.g, reference.g},
                                 std::pair{coAligned.b, reference.b}}) {
                            maximumAbsoluteError = std::max(
                                maximumAbsoluteError,
                                std::abs(channel.first - channel.second));
                        }
                        const double expectedNoL = std::max(
                            0.0, (normal.x * direction.value.x +
                                  normal.y * direction.value.y +
                                  normal.z * direction.value.z) /
                                     std::sqrt(normal.x * normal.x +
                                               normal.y * normal.y +
                                               normal.z * normal.z));
                        CHECK(std::abs(coAlignedNoL - expectedNoL) <=
                              kPreparedGgxMaximumAbsoluteError);
                        ++comparisons;
                    }
                }
            }
        }
    }
    std::printf("[lighting_math] co-aligned prepared GGX grid: %u cases, max absolute error=%.9g\n",
                comparisons, maximumAbsoluteError);
    CHECK(comparisons == 648);
    CHECK(maximumAbsoluteError <= kPreparedGgxMaximumAbsoluteError);
}

void testPreparedGgxCoAlignedPair() {
    uint32_t comparisons = 0;
    double maximumAbsoluteError = 0.0;
    for (double metallic : {0.0, 0.35, 1.0}) {
        for (double roughness : {0.0, 0.08, 0.25, 0.5, 0.9, 1.0}) {
            PreparedGgxMaterial prepared{};
            CHECK(prepareCookTorranceGgx(
                      material(metallic, roughness, 1.5), prepared) ==
                  MathResult::Success);
            for (uint32_t iteration = 0; iteration < 4096; iteration += 2) {
                CoAlignedGgxSample samples[2]{};
                for (uint32_t lane = 0; lane < 2; ++lane) {
                    const uint32_t seed = iteration + lane;
                    const Vec3d directionInput{
                        static_cast<double>(static_cast<int>(seed % 43u) - 21) / 23.0,
                        static_cast<double>(static_cast<int>((seed * 7u) % 47u) - 23) / 25.0,
                        0.15 + static_cast<double>((seed * 11u) % 83u) / 37.0};
                    CHECK(makeUnitDirection(
                              directionInput,
                              samples[lane].unit_light_and_view_direction) ==
                          MathResult::Success);
                    samples[lane].normal = {
                        static_cast<double>(static_cast<int>((seed * 13u) % 61u) - 30) / 19.0,
                        static_cast<double>(static_cast<int>((seed * 17u) % 67u) - 33) / 21.0,
                        static_cast<double>(static_cast<int>((seed * 19u) % 71u) - 35) / 18.0};
                    samples[lane].base_color_linear = {
                        static_cast<double>((seed * 23u) % 101u) / 100.0,
                        static_cast<double>((seed * 29u) % 97u) / 96.0,
                        static_cast<double>((seed * 31u) % 89u) / 88.0};
                }
                Rgbd pairOutput[2]{};
                double pairNoL[2]{};
                MathResult pairResults[2]{};
                evaluateCookTorranceGgxPreparedCoAlignedPair(
                    prepared, samples, pairOutput, pairNoL, pairResults);
                for (uint32_t lane = 0; lane < 2; ++lane) {
                    Rgbd scalarOutput{};
                    double scalarNoL = 0.0;
                    const MathResult scalarResult =
                        evaluateCookTorranceGgxPreparedCoAligned(
                            prepared, samples[lane].base_color_linear,
                            samples[lane].normal,
                            samples[lane].unit_light_and_view_direction,
                            scalarOutput, &scalarNoL);
                    CHECK(pairResults[lane] == scalarResult);
                    CHECK(std::abs(pairNoL[lane] - scalarNoL) <= 1.0e-12);
                    for (const auto& channel : {
                             std::pair{pairOutput[lane].r, scalarOutput.r},
                             std::pair{pairOutput[lane].g, scalarOutput.g},
                             std::pair{pairOutput[lane].b, scalarOutput.b}}) {
                        maximumAbsoluteError = std::max(
                            maximumAbsoluteError,
                            std::abs(channel.first - channel.second));
                    }
                    ++comparisons;
                }
            }
        }
    }
    CHECK(comparisons == 3u * 6u * 4096u);
    CHECK(maximumAbsoluteError <= kPreparedGgxMaximumAbsoluteError);

    PreparedGgxMaterial prepared{};
    CHECK(prepareCookTorranceGgx(material(0.0, 0.5, 1.5), prepared) ==
          MathResult::Success);
    UnitVec3d direction{};
    CHECK(makeUnitDirection({0.0, 0.0, 1.0}, direction) ==
          MathResult::Success);
    CoAlignedGgxSample invalidSamples[2]{};
    invalidSamples[0] = {{0.5, 0.5, 0.5}, {0.0, 0.0, 1.0}, direction};
    invalidSamples[1] = {{0.5, 0.5, 0.5},
                         {std::numeric_limits<double>::quiet_NaN(),
                          0.0, 1.0}, direction};
    Rgbd invalidOutput[2]{};
    double invalidNoL[2]{};
    MathResult invalidResults[2]{};
    evaluateCookTorranceGgxPreparedCoAlignedPair(
        prepared, invalidSamples, invalidOutput, invalidNoL, invalidResults);
    CHECK(invalidResults[0] == MathResult::Success);
    CHECK(invalidResults[1] == MathResult::NonFinite);
    std::printf("[lighting_math] paired co-aligned GGX: %u cases, max absolute error=%.9g\n",
                comparisons, maximumAbsoluteError);
}

void testPreparedDielectricGgxResponse() {
    const std::array<Vec3d, 3> normals = {{
        {0.0, 0.0, 1.0}, {0.2, -0.4, 0.89}, {-0.35, 0.22, 0.91},
    }};
    const std::array<Vec3d, 4> directions = {{
        {0.0, 0.0, 1.0}, {0.6, 0.1, 0.8},
        {-0.3, 0.4, 0.7}, {0.99995, 0.0, 0.0099995},
    }};
    const std::array<Rgbd, 4> paletteAlbedos = {{
        {0.0, 0.0, 0.0}, {0.12, 0.43, 0.88},
        {0.5, 0.25, 0.75}, {1.0, 1.0, 1.0},
    }};
    uint32_t comparisons = 0;
    double maximumAbsoluteError = 0.0;
    for (double roughness : {0.0, 0.08, 0.25, 0.5, 0.9, 1.0}) {
        for (double ior : {1.0, 1.5, 3.0}) {
            PreparedGgxMaterial prepared{};
            CHECK(prepareCookTorranceGgx(
                      material(0.0, roughness, ior), prepared) ==
                  MathResult::Success);
            for (const Vec3d& normal : normals) {
                for (const Vec3d& lightInput : directions) {
                    UnitVec3d light{};
                    CHECK(makeUnitDirection(lightInput, light) ==
                          MathResult::Success);
                    for (const Vec3d& view : directions) {
                        DielectricGgxResponse response{};
                        CHECK(evaluateCookTorranceGgxPreparedDielectricResponse(
                                  prepared, normal, light, view, response) ==
                              MathResult::Success);
                        for (const Rgbd& albedo : paletteAlbedos) {
                            Rgbd direct{};
                            CHECK(evaluateCookTorranceGgxPrepared(
                                      prepared, albedo, normal, light, view,
                                      direct) == MathResult::Success);
                            Rgbd fused{};
                            DielectricGgxResponse fusedResponse{};
                            CHECK(evaluateCookTorranceGgxPreparedDielectricResponseWithAlbedo(
                                      prepared, albedo, normal, light, view,
                                      fused, fusedResponse) ==
                                  MathResult::Success);
                            const Rgbd recomposed{
                                response.base_independent.r +
                                    response.diffuse_per_unit_albedo.r *
                                        albedo.r,
                                response.base_independent.g +
                                    response.diffuse_per_unit_albedo.g *
                                        albedo.g,
                                response.base_independent.b +
                                    response.diffuse_per_unit_albedo.b *
                                        albedo.b};
                            for (const auto& channel : {
                                     std::pair{recomposed.r, direct.r},
                                     std::pair{recomposed.g, direct.g},
                                     std::pair{recomposed.b, direct.b},
                                     std::pair{fused.r, direct.r},
                                     std::pair{fused.g, direct.g},
                                     std::pair{fused.b, direct.b},
                                     std::pair{fusedResponse.base_independent.r,
                                               response.base_independent.r},
                                     std::pair{fusedResponse.base_independent.g,
                                               response.base_independent.g},
                                     std::pair{fusedResponse.base_independent.b,
                                               response.base_independent.b},
                                     std::pair{fusedResponse.diffuse_per_unit_albedo.r,
                                               response.diffuse_per_unit_albedo.r},
                                     std::pair{fusedResponse.diffuse_per_unit_albedo.g,
                                               response.diffuse_per_unit_albedo.g},
                                     std::pair{fusedResponse.diffuse_per_unit_albedo.b,
                                               response.diffuse_per_unit_albedo.b}}) {
                                maximumAbsoluteError = std::max(
                                    maximumAbsoluteError,
                                    std::abs(channel.first - channel.second));
                            }
                            ++comparisons;
                        }
                    }
                }
                for (const Vec3d& directionInput : directions) {
                    UnitVec3d direction{};
                    CHECK(makeUnitDirection(directionInput, direction) ==
                          MathResult::Success);
                    DielectricGgxResponse response{};
                    CHECK(evaluateCookTorranceGgxPreparedDielectricResponseCoAligned(
                              prepared, normal, direction, response) ==
                          MathResult::Success);
                    for (const Rgbd& albedo : paletteAlbedos) {
                        Rgbd direct{};
                        CHECK(evaluateCookTorranceGgxPreparedCoAligned(
                                  prepared, albedo, normal, direction,
                                  direct) == MathResult::Success);
                        Rgbd fused{};
                        DielectricGgxResponse fusedResponse{};
                        CHECK(evaluateCookTorranceGgxPreparedDielectricResponseWithAlbedoCoAligned(
                                  prepared, albedo, normal, direction, fused,
                                  fusedResponse) == MathResult::Success);
                        const Rgbd recomposed{
                            response.base_independent.r +
                                response.diffuse_per_unit_albedo.r * albedo.r,
                            response.base_independent.g +
                                response.diffuse_per_unit_albedo.g * albedo.g,
                            response.base_independent.b +
                                response.diffuse_per_unit_albedo.b * albedo.b};
                        for (const auto& channel : {
                                 std::pair{recomposed.r, direct.r},
                                 std::pair{recomposed.g, direct.g},
                                 std::pair{recomposed.b, direct.b},
                                 std::pair{fused.r, direct.r},
                                 std::pair{fused.g, direct.g},
                                 std::pair{fused.b, direct.b},
                                 std::pair{fusedResponse.base_independent.r,
                                           response.base_independent.r},
                                 std::pair{fusedResponse.base_independent.g,
                                           response.base_independent.g},
                                 std::pair{fusedResponse.base_independent.b,
                                           response.base_independent.b},
                                 std::pair{fusedResponse.diffuse_per_unit_albedo.r,
                                           response.diffuse_per_unit_albedo.r},
                                 std::pair{fusedResponse.diffuse_per_unit_albedo.g,
                                           response.diffuse_per_unit_albedo.g},
                                 std::pair{fusedResponse.diffuse_per_unit_albedo.b,
                                           response.diffuse_per_unit_albedo.b}}) {
                            maximumAbsoluteError = std::max(
                                maximumAbsoluteError,
                                std::abs(channel.first - channel.second));
                        }
                        ++comparisons;
                    }
                }
            }
        }
    }
    CHECK(comparisons == 4320);
    CHECK(maximumAbsoluteError <= 1.0e-12);
    std::printf("[lighting_math] dielectric GGX palette response: %u cases, max absolute error=%.9g\n",
                comparisons, maximumAbsoluteError);

    PreparedGgxMaterial metallic{};
    CHECK(prepareCookTorranceGgx(material(0.25, 0.5, 1.5), metallic) ==
          MathResult::Success);
    DielectricGgxResponse response{{1, 1, 1}, {1, 1, 1}};
    UnitVec3d direction{};
    CHECK(makeUnitDirection({0, 0, 1}, direction) == MathResult::Success);
    CHECK(evaluateCookTorranceGgxPreparedDielectricResponse(
              metallic, {0, 0, 1}, direction, {0, 0, 1}, response) ==
          MathResult::OutOfRange);
    CHECK(zero(response.base_independent) &&
          zero(response.diffuse_per_unit_albedo));
    Rgbd shaded{1, 1, 1};
    response = {{1, 1, 1}, {1, 1, 1}};
    CHECK(evaluateCookTorranceGgxPreparedDielectricResponseWithAlbedoCoAligned(
              metallic, {0.5, 0.25, 0.75}, {0, 0, 1}, direction,
              shaded, response) == MathResult::OutOfRange);
    CHECK(zero(shaded) && zero(response.base_independent) &&
          zero(response.diffuse_per_unit_albedo));
}

void gaussLegendreUnitInterval(std::array<double, 64>& nodes,
                               std::array<double, 64>& weights) {
    constexpr uint32_t kCount = 64;
    for (uint32_t i = 0; i < kCount / 2; ++i) {
        double root = std::cos(kPi * (static_cast<double>(i) + 0.75) /
                              (static_cast<double>(kCount) + 0.5));
        double derivative = 0.0;
        for (uint32_t iteration = 0; iteration < 32; ++iteration) {
            double previous = 1.0;
            double current = root;
            for (uint32_t degree = 2; degree <= kCount; ++degree) {
                const double next =
                    ((2.0 * degree - 1.0) * root * current -
                     (degree - 1.0) * previous) /
                    degree;
                previous = current;
                current = next;
            }
            derivative = kCount * (root * current - previous) /
                         (root * root - 1.0);
            const double nextRoot = root - current / derivative;
            if (std::abs(nextRoot - root) < 1.0e-15) {
                root = nextRoot;
                break;
            }
            root = nextRoot;
        }
        double previous = 1.0;
        double current = root;
        for (uint32_t degree = 2; degree <= kCount; ++degree) {
            const double next =
                ((2.0 * degree - 1.0) * root * current -
                 (degree - 1.0) * previous) /
                degree;
            previous = current;
            current = next;
        }
        derivative = kCount * (root * current - previous) /
                     (root * root - 1.0);
        const double weight = 1.0 /
            ((1.0 - root * root) * derivative * derivative);
        nodes[i] = (1.0 - root) * 0.5;
        nodes[kCount - 1 - i] = (1.0 + root) * 0.5;
        weights[i] = weight;
        weights[kCount - 1 - i] = weight;
    }
}

Rgbd integrateWhiteFurnace(const BrdfMaterial& pbr, double viewCosine) {
    constexpr uint32_t kPhiCount = 128;
    std::array<double, 64> nodes{};
    std::array<double, 64> weights{};
    gaussLegendreUnitInterval(nodes, weights);
    const Vec3d n{0, 0, 1};
    const Vec3d v{std::sqrt(1.0 - viewCosine * viewCosine), 0,
                  viewCosine};
    Rgbd integral{};
    const double dPhi = 2.0 * kPi / kPhiCount;
    for (uint32_t i = 0; i < nodes.size(); ++i) {
        const double noL = nodes[i];
        const double sinTheta = std::sqrt(1.0 - noL * noL);
        for (uint32_t j = 0; j < kPhiCount; ++j) {
            const double phi = (static_cast<double>(j) + 0.5) * dPhi;
            const Vec3d l{sinTheta * std::cos(phi),
                          sinTheta * std::sin(phi), noL};
            Rgbd brdf{};
            const MathResult result =
                evaluateCookTorranceGgx(pbr, n, l, v, brdf);
            if (result != MathResult::Success) {
                ++failures;
                continue;
            }
            const double weight = noL * weights[i] * dPhi;
            integral.r += brdf.r * weight;
            integral.g += brdf.g * weight;
            integral.b += brdf.b * weight;
        }
    }
    return integral;
}

void testBrdfEnergy() {
    const Rgbd white{1, 1, 1};
    for (double ior : {1.0, 1.5, 3.0}) {
        for (double metallic : {0.0, 1.0}) {
            for (double roughness : {0.25, 0.5, 1.0}) {
                for (double viewCosine : {1.0, 0.5, 0.2}) {
                    const Rgbd reflected = integrateWhiteFurnace(
                        material(metallic, roughness, ior, white), viewCosine);
                    if (reflected.r > 1.002 || reflected.g > 1.002 ||
                        reflected.b > 1.002) {
                        std::fprintf(stderr,
                                     "white furnace ior=%0.2f m=%0.2f "
                                     "r=%0.2f nv=%0.2f E=(%.9f, %.9f, "
                                     "%.9f)\n",
                                     ior, metallic, roughness, viewCosine,
                                     reflected.r, reflected.g, reflected.b);
                    }
                    CHECK(reflected.r >= 0.0 && reflected.r <= 1.002);
                    CHECK(reflected.g >= 0.0 && reflected.g <= 1.002);
                    CHECK(reflected.b >= 0.0 && reflected.b <= 1.002);
                }
            }
        }
    }
    const Rgbd lambert{0.2, 0.6, 0.9};
    std::array<double, 64> nodes{};
    std::array<double, 64> weights{};
    gaussLegendreUnitInterval(nodes, weights);
    for (double channel : {lambert.r, lambert.g, lambert.b}) {
        double integrated = 0.0;
        for (uint32_t i = 0; i < nodes.size(); ++i)
            integrated += (channel / kPi) * nodes[i] * weights[i] *
                          (2.0 * kPi);
        CHECK(close(integrated, channel, 1.0e-13));
    }
}

void testLocalLightMath() {
    double attenuation = 0.0;
    CHECK(pointSpotAttenuation(4.0, 0.1, 0.0, attenuation) ==
          MathResult::Success);
    const double first = attenuation;
    CHECK(pointSpotAttenuation(8.0, 0.1, 0.0, attenuation) ==
          MathResult::Success);
    CHECK(close(attenuation, first * 0.25, 1.0e-15));
    CHECK(pointSpotAttenuation(0.0, 2.0, 0.0, attenuation) ==
          MathResult::Success);
    CHECK(close(attenuation, 0.25, 1.0e-15));
    CHECK(pointSpotAttenuation(2.0, 2.0, 0.0, attenuation) ==
          MathResult::Success);
    CHECK(close(attenuation, 0.25, 1.0e-15));
    CHECK(pointSpotAttenuation(10.0, 0.1, 10.0, attenuation) ==
          MathResult::Success);
    CHECK(attenuation == 0.0);
    CHECK(pointSpotAttenuation(-1.0, 0.1, 0.0, attenuation) ==
          MathResult::OutOfRange);
    CHECK(attenuation == 0.0);
    CHECK(pointSpotAttenuation(
              0.0, std::numeric_limits<double>::denorm_min(), 0.0,
              attenuation) == MathResult::OutOfRange);

    constexpr std::array<double, 13> distances = {
        0.0, 0.01, 0.12, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 40.0,
        79.0, 79.999, 80.0};
    constexpr std::array<double, 4> radii = {0.01, 0.12, 1.0, 4.0};
    constexpr std::array<double, 4> ranges = {0.0, 2.0, 40.0, 80.0};
    uint32_t comparisons = 0;
    for (double distance : distances) {
        const Vec3d delta{
            distance * 0.36, distance * 0.48, distance * 0.8};
        for (double radius : radii) {
            for (double range : ranges) {
                UnitVec3d referenceDirection{};
                double referenceDistance = 0.0;
                double referenceAttenuation = 0.0;
                const MathResult referenceDirectionResult =
                    makeUnitDirectionWithLength(
                        delta, referenceDirection, referenceDistance);
                MathResult referenceResult = referenceDirectionResult;
                if (referenceResult == MathResult::Success)
                    referenceResult = pointSpotAttenuation(
                        referenceDistance, radius, range,
                        referenceAttenuation);

                UnitVec3d runtimeDirection{};
                double runtimeDistance = 0.0;
                double runtimeAttenuation = 0.0;
                const MathResult runtimeResult =
                    evaluatePointSpotLightSample(
                        delta, radius, range,
                        runtimeDirection, runtimeDistance,
                        runtimeAttenuation);
                CHECK(runtimeResult == referenceResult);
                CHECK(close(runtimeDistance, referenceDistance, 1.0e-15,
                            2.0e-14));
                CHECK(close(runtimeAttenuation, referenceAttenuation,
                            1.0e-15, 2.0e-14));
                CHECK(close(runtimeDirection.value.x,
                            referenceDirection.value.x, 1.0e-15, 2.0e-14));
                CHECK(close(runtimeDirection.value.y,
                            referenceDirection.value.y, 1.0e-15, 2.0e-14));
                CHECK(close(runtimeDirection.value.z,
                            referenceDirection.value.z, 1.0e-15, 2.0e-14));
                ++comparisons;
            }
        }
    }
    CHECK(comparisons == distances.size() * radii.size() * ranges.size());

    uint32_t pairComparisons = 0;
    for (double radius : radii) {
        for (double range : ranges) {
            for (size_t index = 0; index < distances.size(); ++index) {
                const double pairDistance[2]{
                    distances[index],
                    distances[(index + distances.size() / 2u) %
                              distances.size()]};
                const Vec3d pairDelta[2]{
                    {pairDistance[0] * 0.36, pairDistance[0] * 0.48,
                     pairDistance[0] * 0.8},
                    {pairDistance[1] * -0.48, pairDistance[1] * 0.36,
                     pairDistance[1] * 0.8}};
                UnitVec3d pairDirections[2]{};
                double pairDistances[2]{};
                double pairAttenuations[2]{};
                MathResult pairResults[2]{};
                evaluatePointSpotLightSamplePair(
                    pairDelta, radius, range, pairDirections, pairDistances,
                    pairAttenuations, pairResults);
                for (size_t lane = 0; lane < 2; ++lane) {
                    UnitVec3d scalarDirection{};
                    double scalarDistance = 0.0;
                    double scalarAttenuation = 0.0;
                    const MathResult scalarResult =
                        evaluatePointSpotLightSample(
                            pairDelta[lane], radius, range, scalarDirection,
                            scalarDistance, scalarAttenuation);
                    CHECK(pairResults[lane] == scalarResult);
                    CHECK(close(pairDistances[lane], scalarDistance,
                                1.0e-15, 2.0e-14));
                    CHECK(close(pairAttenuations[lane], scalarAttenuation,
                                1.0e-15, 2.0e-14));
                    CHECK(close(pairDirections[lane].value.x,
                                scalarDirection.value.x, 1.0e-15, 2.0e-14));
                    CHECK(close(pairDirections[lane].value.y,
                                scalarDirection.value.y, 1.0e-15, 2.0e-14));
                    CHECK(close(pairDirections[lane].value.z,
                                scalarDirection.value.z, 1.0e-15, 2.0e-14));
                    ++pairComparisons;
                }
            }
        }
    }
    CHECK(pairComparisons == distances.size() * radii.size() * ranges.size() *
                                 2u);

    const Vec3d exceptionalPair[2]{
        {std::numeric_limits<double>::quiet_NaN(), 1.0, 0.0},
        {3.0, 4.0, 12.0}};
    UnitVec3d exceptionalDirections[2]{};
    double exceptionalDistances[2]{};
    double exceptionalAttenuations[2]{};
    MathResult exceptionalResults[2]{};
    evaluatePointSpotLightSamplePair(
        exceptionalPair, 0.1, 0.0, exceptionalDirections,
        exceptionalDistances, exceptionalAttenuations, exceptionalResults);
    CHECK(exceptionalResults[0] == MathResult::NonFinite);
    CHECK(exceptionalResults[1] == MathResult::Success);
    CHECK(exceptionalDistances[1] == 13.0);
    CHECK(close(exceptionalAttenuations[1], 1.0 / 169.0, 1.0e-15));

    UnitVec3d sampleDirection{};
    double sampleDistance = -1.0;
    double sampleAttenuation = -1.0;
    CHECK(evaluatePointSpotLightSample(
              {std::numeric_limits<double>::infinity(), 0.0, 0.0},
              0.1, 0.0, sampleDirection, sampleDistance,
              sampleAttenuation) == MathResult::NonFinite);
    CHECK(sampleDirection.value.x == 0.0 && sampleDistance == 0.0 &&
          sampleAttenuation == 0.0);
    CHECK(evaluatePointSpotLightSample(
              {0.0, 0.0, 0.0}, 0.1, 0.0, sampleDirection,
              sampleDistance, sampleAttenuation) ==
          MathResult::DegenerateDirection);
    CHECK(evaluatePointSpotLightSample(
              {0.0, 0.0, 0.0}, 0.0, 0.0, sampleDirection,
              sampleDistance, sampleAttenuation) == MathResult::OutOfRange);
    CHECK(sampleDirection.value.x == 0.0 && sampleDistance == 0.0 &&
          sampleAttenuation == 0.0);
    CHECK(evaluatePointSpotLightSample(
              {std::numeric_limits<double>::denorm_min(), 0.0, 0.0},
              0.1, 0.0, sampleDirection, sampleDistance,
              sampleAttenuation) == MathResult::Success);
    CHECK(sampleDirection.value.x == 1.0 && sampleDistance > 0.0 &&
          close(sampleAttenuation, 100.0, 1.0e-12));
    const double subnormalSquaredComponent =
        std::sqrt(std::numeric_limits<double>::min()) / 128.0;
    const Vec3d subnormalSquaredDelta{
        subnormalSquaredComponent,
        subnormalSquaredComponent * 2.0,
        subnormalSquaredComponent * 2.0};
    UnitVec3d subnormalReferenceDirection{};
    double subnormalReferenceDistance = 0.0;
    double subnormalReferenceAttenuation = 0.0;
    CHECK(makeUnitDirectionWithLength(
              subnormalSquaredDelta, subnormalReferenceDirection,
              subnormalReferenceDistance) == MathResult::Success);
    CHECK(pointSpotAttenuation(
              subnormalReferenceDistance, 1.0e-150, 0.0,
              subnormalReferenceAttenuation) == MathResult::Success);
    CHECK(evaluatePointSpotLightSample(
              subnormalSquaredDelta, 1.0e-150, 0.0, sampleDirection,
              sampleDistance, sampleAttenuation) == MathResult::Success);
    CHECK(close(sampleDistance, subnormalReferenceDistance, 0.0, 2.0e-14));
    CHECK(close(sampleDirection.value.x,
                subnormalReferenceDirection.value.x, 0.0, 2.0e-14));
    CHECK(close(sampleDirection.value.y,
                subnormalReferenceDirection.value.y, 0.0, 2.0e-14));
    CHECK(close(sampleDirection.value.z,
                subnormalReferenceDirection.value.z, 0.0, 2.0e-14));
    CHECK(close(sampleAttenuation, subnormalReferenceAttenuation, 0.0,
                2.0e-14));
    CHECK(evaluatePointSpotLightSample(
              {std::numeric_limits<double>::max(), 0.0, 0.0}, 0.1, 0.0,
              sampleDirection, sampleDistance,
              sampleAttenuation) == MathResult::Success);
    CHECK(close(sampleDirection.value.x, 1.0, 1.0e-15) &&
          sampleDistance == std::numeric_limits<double>::max() &&
          sampleAttenuation == 0.0);

    double cone = 0.0;
    CHECK(spotConeResponse(0.7, 0.9, 0.7, cone) == MathResult::Success);
    CHECK(cone == 0.0);
    CHECK(spotConeResponse(0.9, 0.9, 0.7, cone) == MathResult::Success);
    CHECK(cone == 1.0);
    CHECK(spotConeResponse(0.8, 0.9, 0.7, cone) == MathResult::Success);
    CHECK(close(cone, 0.5, 1.0e-15));
    CHECK(spotConeResponse(0.8, 0.8, 0.8, cone) ==
          MathResult::OutOfRange);
}

void testSphericalHarmonics() {
    std::array<double, 9> basis{};
    CHECK(evaluateShBasis9({0, 0, 2}, basis) == MathResult::Success);
    CHECK(close(basis[0], 0.28209479177387814347, 1.0e-15));
    CHECK(close(basis[2], 0.48860251190291992159, 1.0e-15));
    CHECK(close(basis[6], 0.63078313050504001206, 1.0e-15));

    Sh9Rgbd coefficients{};
    const double constantRadiance = 2.0;
    const double linearZRadiance = 0.5;
    const double sqrtFourPi = std::sqrt(4.0 * kPi);
    coefficients[0] = {constantRadiance * sqrtFourPi,
                       constantRadiance * sqrtFourPi,
                       constantRadiance * sqrtFourPi};
    const double firstOrderCoefficient =
        linearZRadiance * std::sqrt(4.0 * kPi / 3.0);
    coefficients[2] = {firstOrderCoefficient, firstOrderCoefficient,
                       firstOrderCoefficient};
    Rgbd irradiance{};
    CHECK(evaluateDiffuseIrradianceSh9(coefficients, {0, 0, 1},
                                       irradiance) == MathResult::Success);
    const double expectedTop = kPi * constantRadiance +
                               2.0 * kPi / 3.0 * linearZRadiance;
    CHECK(close(irradiance.r, expectedTop, 1.0e-13));
    CHECK(close(irradiance.g, expectedTop, 1.0e-13));
    CHECK(close(irradiance.b, expectedTop, 1.0e-13));
    CHECK(evaluateDiffuseIrradianceSh9(coefficients, {0, 0, -1},
                                       irradiance) == MathResult::Success);
    const double expectedBottom = kPi * constantRadiance -
                                  2.0 * kPi / 3.0 * linearZRadiance;
    CHECK(close(irradiance.r, expectedBottom, 1.0e-13));
    CHECK(evaluateDiffuseIrradianceSh9(coefficients, {0, 0, 0},
                                       irradiance) ==
          MathResult::DegenerateDirection);
    CHECK(zero(irradiance));
    coefficients[8].r = std::numeric_limits<double>::infinity();
    CHECK(evaluateDiffuseIrradianceSh9(coefficients, {0, 0, 1},
                                       irradiance) == MathResult::NonFinite);
    CHECK(zero(irradiance));
}

void testShadowCompare() {
    bool visible = false;
    CHECK(compareShadowDepth(5.0, 4.999, true, 0.002, visible) ==
          MathResult::Success);
    CHECK(visible);
    CHECK(compareShadowDepth(5.0, 4.999, true, 0.0, visible) ==
          MathResult::Success);
    CHECK(!visible);
    CHECK(compareShadowDepth(5.0, 5.0, true, 0.0, visible) ==
          MathResult::Success);
    CHECK(visible);
    CHECK(compareShadowDepth(5.0,
                             std::numeric_limits<double>::infinity(), false,
                             0.0, visible) == MathResult::Success);
    CHECK(visible);
    CHECK(compareShadowDepth(std::numeric_limits<double>::quiet_NaN(), 1.0,
                             true, 0.0, visible) == MathResult::NonFinite);
    CHECK(visible);
}

void testColorReferences() {
    const auto& decodedQ16 = srgbToLinearQ16V1();
    const auto& encodedQ16 = linearQ16ToSrgb8V1();
    constexpr double kQ16HalfStep = 0.5 / 65535.0;
    for (uint32_t value = 0; value <= 255; ++value) {
        double linear = -1.0;
        CHECK(decodeSrgb8Reference(static_cast<uint8_t>(value), linear) ==
              MathResult::Success);
        CHECK(close(linear, decodedQ16[value] / 65535.0,
                    kQ16HalfStep + 1.0e-14));
        uint8_t roundTrip = 0;
        CHECK(encodeSrgb8Reference(linear, roundTrip) ==
              MathResult::Success);
        CHECK(roundTrip == value);
    }

    for (uint32_t value = 0; value < 65536; ++value) {
        uint32_t high = 0;
        uint32_t lowDistance = value >= decodedQ16[0]
                                   ? value - decodedQ16[0]
                                   : decodedQ16[0] - value;
        uint32_t expected = 0;
        for (uint32_t candidate = 1; candidate < 256; ++candidate) {
            const uint32_t candidateDistance =
                value >= decodedQ16[candidate]
                    ? value - decodedQ16[candidate]
                    : decodedQ16[candidate] - value;
            if (candidateDistance < lowDistance) {
                lowDistance = candidateDistance;
                expected = candidate;
            }
        }
        high = expected;
        CHECK(encodedQ16[value] == high);
    }

    for (uint32_t value = 0; value < 64; ++value) {
        const uint8_t expectedEncoded = static_cast<uint8_t>(
            (value * 255u + 31u) / 63u);
        CHECK(expandDac6(static_cast<uint8_t>(value)) == expectedEncoded);
        double preciseLinear = 0.0;
        CHECK(decodeSrgb8Reference(expectedEncoded, preciseLinear) ==
              MathResult::Success);
        CHECK(close(preciseLinear,
                    decodedQ16[expectedEncoded] / 65535.0,
                    kQ16HalfStep + 1.0e-14));
    }

    uint8_t encoded = 0;
    CHECK(encodeSrgb8Reference(-0.01, encoded) == MathResult::OutOfRange);
    CHECK(encodeSrgb8Reference(
              std::numeric_limits<double>::infinity(), encoded) ==
          MathResult::NonFinite);
    CHECK(encodeSrgb8Reference(0.0, encoded) == MathResult::Success);
    CHECK(encoded == 0);
    CHECK(encodeSrgb8Reference(1.0, encoded) == MathResult::Success);
    CHECK(encoded == 255);
}

}  // namespace

int main() {
    testLambertAndInputs();
    testGgxReciprocity();
    testPreparedGgxAgainstReference();
    testPreparedGgxCoAlignedAgainstReference();
    testPreparedGgxCoAlignedPair();
    testPreparedDielectricGgxResponse();
    testBrdfEnergy();
    testLocalLightMath();
    testSphericalHarmonics();
    testShadowCompare();
    testColorReferences();
    if (failures != 0)
        return 1;
    std::puts("lighting math: scalar, energy, SH, shadow and color checks passed");
    return 0;
}
