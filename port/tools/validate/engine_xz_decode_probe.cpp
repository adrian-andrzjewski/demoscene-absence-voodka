// engine_xz_decode_probe.cpp - bounded stream contract for Engine.Assets XZ.

#include "xz_decode.h"

#include "xz_test_fixture.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <vector>

namespace {

int failures = 0;

void check(const char* name, VoodkaXzStatus got, VoodkaXzStatus expected) {
    if (got == expected) return;
    std::fprintf(stderr, "%s: status %d, expected %d\n",
                 name, static_cast<int>(got), static_cast<int>(expected));
    ++failures;
}

} // namespace

int main() {
    constexpr std::size_t decodedSize = sizeof(xz_test_fixture::kDecoded) - 1;
    std::array<std::uint8_t, decodedSize + 1> output{};

    check("null input", voodka_engine_xz_decode(nullptr, 1, output.data(),
                                                  decodedSize),
          VOODKA_XZ_INVALID_ARGUMENT);
    check("null output", voodka_engine_xz_decode(
              xz_test_fixture::kCompressed, sizeof(xz_test_fixture::kCompressed),
              nullptr, decodedSize),
          VOODKA_XZ_INVALID_ARGUMENT);
    check("empty input", voodka_engine_xz_decode(
              xz_test_fixture::kCompressed, 0, output.data(), decodedSize),
          VOODKA_XZ_INVALID_ARGUMENT);

    check("valid stream", voodka_engine_xz_decode(
              xz_test_fixture::kCompressed, sizeof(xz_test_fixture::kCompressed),
              output.data(), decodedSize),
          VOODKA_XZ_OK);
    if (std::array<std::uint8_t, decodedSize + 1>{} == output) {
        // A successful empty-looking buffer is almost certainly a bad fixture.
        std::fprintf(stderr, "valid stream produced an empty buffer\n");
        ++failures;
    }
    for (std::size_t i = 0; i < decodedSize; ++i) {
        if (output[i] != static_cast<std::uint8_t>(xz_test_fixture::kDecoded[i])) {
            std::fprintf(stderr, "valid stream byte mismatch at %zu\n", i);
            ++failures;
            break;
        }
    }

    check("decoded size mismatch", voodka_engine_xz_decode(
              xz_test_fixture::kCompressed, sizeof(xz_test_fixture::kCompressed),
              output.data(), output.size()),
          VOODKA_XZ_OUTPUT_SIZE_MISMATCH);
    check("output limit", voodka_engine_xz_decode(
              xz_test_fixture::kCompressed, sizeof(xz_test_fixture::kCompressed),
              output.data(), decodedSize - 1),
          VOODKA_XZ_OUTPUT_LIMIT_REACHED);

    std::vector<std::uint8_t> trailing(
        std::begin(xz_test_fixture::kCompressed),
        std::end(xz_test_fixture::kCompressed));
    trailing.push_back(0);
    check("trailing input", voodka_engine_xz_decode(
              trailing.data(), trailing.size(), output.data(), decodedSize),
          VOODKA_XZ_TRAILING_INPUT);

    auto invalid = std::vector<std::uint8_t>(
        std::begin(xz_test_fixture::kCompressed),
        std::end(xz_test_fixture::kCompressed));
    invalid[0] = 0;
    check("invalid stream", voodka_engine_xz_decode(
              invalid.data(), invalid.size(), output.data(), decodedSize),
          VOODKA_XZ_INVALID_STREAM);
    invalid.assign(std::begin(xz_test_fixture::kCompressed),
                   std::end(xz_test_fixture::kCompressed));
    invalid.pop_back();
    check("short stream", voodka_engine_xz_decode(
              invalid.data(), invalid.size(), output.data(), decodedSize),
          VOODKA_XZ_INVALID_STREAM);

    // Repeated calls prove the shared fixed workspace is reset after each run.
    check("workspace reuse", voodka_engine_xz_decode(
              xz_test_fixture::kCompressed, sizeof(xz_test_fixture::kCompressed),
              output.data(), decodedSize),
          VOODKA_XZ_OK);

    if (failures != 0) return 1;
    std::puts("engine.xz_decode: OK");
    return 0;
}
