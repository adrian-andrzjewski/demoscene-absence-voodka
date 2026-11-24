// vpk1_decode_probe.cpp - Demo-owned VPK1 bounds and routing contract.

#include "vpk1_decode.h"

#include "xz_test_fixture.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

constexpr std::uint32_t kHeaderSize = 48;
constexpr std::uint32_t kDecodedSize = sizeof(xz_test_fixture::kDecoded) - 1;
constexpr std::uint32_t kStreamSize = sizeof(xz_test_fixture::kCompressed);

int failures = 0;

void write_u32(std::vector<std::uint8_t>& bytes, std::size_t offset,
               std::uint32_t value) {
    bytes[offset + 0] = static_cast<std::uint8_t>(value);
    bytes[offset + 1] = static_cast<std::uint8_t>(value >> 8);
    bytes[offset + 2] = static_cast<std::uint8_t>(value >> 16);
    bytes[offset + 3] = static_cast<std::uint8_t>(value >> 24);
}

std::vector<std::uint8_t> make_payload() {
    std::vector<std::uint8_t> bytes(kHeaderSize + 2 * kStreamSize, 0);
    bytes[0] = 'V'; bytes[1] = 'P'; bytes[2] = 'K'; bytes[3] = '1';
    bytes[4] = 1; // Version 1.
    bytes[6] = 1; // XZ/LZMA2 codec.
    write_u32(bytes, 8, 2);
    write_u32(bytes, 12, kHeaderSize);
    write_u32(bytes, 16, 1); write_u32(bytes, 20, kDecodedSize);
    write_u32(bytes, 24, kHeaderSize); write_u32(bytes, 28, kStreamSize);
    write_u32(bytes, 32, 2); write_u32(bytes, 36, kDecodedSize);
    write_u32(bytes, 40, kHeaderSize + kStreamSize);
    write_u32(bytes, 44, kStreamSize);
    std::memcpy(bytes.data() + kHeaderSize, xz_test_fixture::kCompressed,
                kStreamSize);
    std::memcpy(bytes.data() + kHeaderSize + kStreamSize,
                xz_test_fixture::kCompressed, kStreamSize);
    return bytes;
}

void check(const char* name, VoodkaVpk1Status got,
           VoodkaVpk1Status expected) {
    if (got == expected) return;
    std::fprintf(stderr, "%s: status %d, expected %d\n",
                 name, static_cast<int>(got), static_cast<int>(expected));
    ++failures;
}

VoodkaVpk1Status decode(const std::vector<std::uint8_t>& payload,
                        std::uint32_t id, std::uint32_t output_size = kDecodedSize) {
    std::vector<std::uint8_t> output(output_size, 0);
    return voodka_decode_embedded_asset(id, payload.data(), payload.size(),
                                        output.data(), output.size());
}

} // namespace

int main() {
    const auto original = make_payload();
    check("valid archive asset", decode(original, 1), VOODKA_VPK1_OK);
    check("valid module asset", decode(original, 2), VOODKA_VPK1_OK);
    check("unknown requested ID", decode(original, 3),
          VOODKA_VPK1_UNKNOWN_ASSET);

    std::vector<std::uint8_t> output(kDecodedSize);
    check("null payload", voodka_decode_embedded_asset(
              1, nullptr, original.size(), output.data(), output.size()),
          VOODKA_VPK1_INVALID_ARGUMENT);
    check("null output", voodka_decode_embedded_asset(
              1, original.data(), original.size(), nullptr, output.size()),
          VOODKA_VPK1_INVALID_ARGUMENT);

    auto bad = original;
    check("truncated header", voodka_decode_embedded_asset(
              1, bad.data(), kHeaderSize - 1, output.data(), output.size()),
          VOODKA_VPK1_TRUNCATED_HEADER);
    bad[0] = 'X';
    check("invalid magic", decode(bad, 1), VOODKA_VPK1_INVALID_MAGIC);
    bad = original; bad[4] = 2;
    check("unsupported version", decode(bad, 1),
          VOODKA_VPK1_UNSUPPORTED_VERSION);
    bad = original; bad[6] = 2;
    check("unsupported codec", decode(bad, 1),
          VOODKA_VPK1_UNSUPPORTED_CODEC);
    bad = original; write_u32(bad, 8, 3);
    check("invalid entry count", decode(bad, 1),
          VOODKA_VPK1_INVALID_DIRECTORY);
    bad = original; write_u32(bad, 12, kHeaderSize + 1);
    check("invalid header extent", decode(bad, 1),
          VOODKA_VPK1_INVALID_DIRECTORY);

    bad = original; write_u32(bad, 16, 99);
    check("invalid entry ID", decode(bad, 1), VOODKA_VPK1_INVALID_DIRECTORY);
    bad = original; write_u32(bad, 32, 1);
    check("duplicate entry ID", decode(bad, 1),
          VOODKA_VPK1_INVALID_DIRECTORY);
    bad = original; write_u32(bad, 24, kHeaderSize - 1);
    check("offset overlaps header", decode(bad, 1),
          VOODKA_VPK1_INVALID_RANGE);
    bad = original; write_u32(bad, 24,
                               static_cast<std::uint32_t>(bad.size() + 1));
    check("offset past payload", decode(bad, 1), VOODKA_VPK1_INVALID_RANGE);
    bad = original; write_u32(bad, 28, 0xffffffffu);
    check("compressed length past payload", decode(bad, 1),
          VOODKA_VPK1_INVALID_RANGE);
    bad = original; write_u32(bad, 28, 0);
    check("empty compressed stream", decode(bad, 1),
          VOODKA_VPK1_INVALID_RANGE);
    bad = original; write_u32(bad, 40, kHeaderSize);
    check("overlapping streams", decode(bad, 1), VOODKA_VPK1_INVALID_RANGE);
    check("output size mismatch", decode(original, 1, kDecodedSize + 1),
          VOODKA_VPK1_OUTPUT_SIZE_MISMATCH);
    bad = original; write_u32(bad, 28, kStreamSize - 1);
    check("short compressed stream", decode(bad, 1),
          VOODKA_VPK1_XZ_DECODE_FAILED);
    bad = original; bad[kHeaderSize] = 0;
    check("corrupt compressed stream", decode(bad, 1),
          VOODKA_VPK1_XZ_DECODE_FAILED);

    if (failures != 0) return 1;
    std::puts("demo.vpk1_decode: OK");
    return 0;
}
