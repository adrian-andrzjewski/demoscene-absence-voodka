#include "software_sprite_compositor.h"

#include <emmintrin.h>

namespace voodka::render {
namespace {

__m128i replicateAlpha(__m128i rgba) noexcept {
    rgba = _mm_shufflelo_epi16(rgba, _MM_SHUFFLE(3, 3, 3, 3));
    return _mm_shufflehi_epi16(rgba, _MM_SHUFFLE(3, 3, 3, 3));
}

__m128i clampPremultiplied(__m128i rgba, __m128i alpha) noexcept {
    const __m128i sign = _mm_set1_epi16(static_cast<short>(-32768));
    const __m128i greater = _mm_cmpgt_epi16(_mm_xor_si128(rgba, sign),
                                            _mm_xor_si128(alpha, sign));
    return _mm_or_si128(_mm_and_si128(greater, alpha),
                        _mm_andnot_si128(greater, rgba));
}

__m128i multiplyUnorm16(__m128i a, __m128i b) noexcept {
    const __m128i lowProduct = _mm_mullo_epi16(a, b);
    const __m128i highProduct = _mm_mulhi_epu16(a, b);
    const __m128i zero = _mm_setzero_si128();
    const __m128i rounding = _mm_set1_epi32(32767);
    const __m128i one = _mm_set1_epi32(1);
    const __m128i shift = _mm_set1_epi32(32768);

    const __m128i sumLow = _mm_add_epi32(
        _mm_add_epi32(_mm_unpacklo_epi16(lowProduct, zero),
                      _mm_unpacklo_epi16(highProduct, zero)),
        rounding);
    const __m128i sumHigh = _mm_add_epi32(
        _mm_add_epi32(_mm_unpackhi_epi16(lowProduct, zero),
                      _mm_unpackhi_epi16(highProduct, zero)),
        rounding);
    const __m128i correctionLow = _mm_srli_epi32(
        _mm_add_epi32(_mm_add_epi32(sumLow, one),
                      _mm_srli_epi32(sumLow, 16)), 16);
    const __m128i correctionHigh = _mm_srli_epi32(
        _mm_add_epi32(_mm_add_epi32(sumHigh, one),
                      _mm_srli_epi32(sumHigh, 16)), 16);
    const __m128i quotientLow = _mm_add_epi32(
        _mm_unpacklo_epi16(highProduct, zero), correctionLow);
    const __m128i quotientHigh = _mm_add_epi32(
        _mm_unpackhi_epi16(highProduct, zero), correctionHigh);

    // Shift the unsigned [0,65535] results into signed pack range, then undo
    // the bias. This keeps the kernel SSE2-only while preserving every bit.
    return _mm_xor_si128(
        _mm_packs_epi32(_mm_sub_epi32(quotientLow, shift),
                        _mm_sub_epi32(quotientHigh, shift)),
        _mm_set1_epi16(static_cast<short>(-32768)));
}

void compositeTwoPixels(const uint8_t* source,
                        uint8_t* destination) noexcept {
    auto* sourceWords = reinterpret_cast<const __m128i*>(source);
    auto* destinationWords = reinterpret_cast<__m128i*>(destination);
    __m128i sourceRgba = _mm_loadu_si128(sourceWords);
    __m128i destinationRgba = _mm_loadu_si128(destinationWords);
    const __m128i sourceAlpha = replicateAlpha(sourceRgba);
    const __m128i destinationAlpha = replicateAlpha(destinationRgba);
    sourceRgba = clampPremultiplied(sourceRgba, sourceAlpha);
    destinationRgba = clampPremultiplied(destinationRgba, destinationAlpha);
    const __m128i inverseSourceAlpha = _mm_sub_epi16(
        _mm_set1_epi16(static_cast<short>(-1)), sourceAlpha);
    const __m128i contribution =
        multiplyUnorm16(destinationRgba, inverseSourceAlpha);
    __m128i output = _mm_adds_epu16(sourceRgba, contribution);
    output = clampPremultiplied(output, replicateAlpha(output));
    _mm_storeu_si128(destinationWords, output);
}

}  // namespace

void sourceOverPremultipliedSpanSse2V1(
    const uint8_t* source,
    uint8_t* destination,
    uint32_t pixelCount) noexcept {
    if (!source || !destination) return;
    uint32_t pixel = 0;
    for (; pixel + 2u <= pixelCount; pixel += 2u)
        compositeTwoPixels(
            source + static_cast<size_t>(pixel) * sizeof(VoodkaRgba16LinearPremultiplied),
            destination + static_cast<size_t>(pixel) * sizeof(VoodkaRgba16LinearPremultiplied));
    if (pixel < pixelCount)
        sourceOverPremultipliedSpanScalarV1(
            source + static_cast<size_t>(pixel) * sizeof(VoodkaRgba16LinearPremultiplied),
            destination + static_cast<size_t>(pixel) * sizeof(VoodkaRgba16LinearPremultiplied),
            pixelCount - pixel);
}

}  // namespace voodka::render
