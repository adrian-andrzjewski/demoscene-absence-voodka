#include "software_sprite_compositor.h"

#include <immintrin.h>

namespace voodka::render {
namespace {

__m256i replicateAlpha(__m256i rgba) noexcept {
    const __m256i shuffle = _mm256_setr_epi8(
        6, 7, 6, 7, 6, 7, 6, 7, 14, 15, 14, 15, 14, 15, 14, 15,
        6, 7, 6, 7, 6, 7, 6, 7, 14, 15, 14, 15, 14, 15, 14, 15);
    return _mm256_shuffle_epi8(rgba, shuffle);
}

__m256i clampPremultiplied(__m256i rgba, __m256i alpha) noexcept {
    const __m256i sign = _mm256_set1_epi16(static_cast<short>(-32768));
    const __m256i greater = _mm256_cmpgt_epi16(_mm256_xor_si256(rgba, sign),
                                               _mm256_xor_si256(alpha, sign));
    return _mm256_or_si256(_mm256_and_si256(greater, alpha),
                           _mm256_andnot_si256(greater, rgba));
}

__m256i multiplyUnorm16(__m256i a, __m256i b) noexcept {
    const __m256i lowProduct = _mm256_mullo_epi16(a, b);
    const __m256i highProduct = _mm256_mulhi_epu16(a, b);
    const __m256i rounding = _mm256_set1_epi32(32767);
    const __m256i one = _mm256_set1_epi32(1);
    const __m256i shift = _mm256_set1_epi32(32768);

    const __m128i lowProductLow = _mm256_castsi256_si128(lowProduct);
    const __m128i lowProductHigh = _mm256_extracti128_si256(lowProduct, 1);
    const __m128i highProductLow = _mm256_castsi256_si128(highProduct);
    const __m128i highProductHigh = _mm256_extracti128_si256(highProduct, 1);

    const __m256i lowLow = _mm256_cvtepu16_epi32(lowProductLow);
    const __m256i lowHigh = _mm256_cvtepu16_epi32(lowProductHigh);
    const __m256i highLow = _mm256_cvtepu16_epi32(highProductLow);
    const __m256i highHigh = _mm256_cvtepu16_epi32(highProductHigh);
    const __m256i sumLow = _mm256_add_epi32(
        _mm256_add_epi32(lowLow, highLow), rounding);
    const __m256i sumHigh = _mm256_add_epi32(
        _mm256_add_epi32(lowHigh, highHigh), rounding);
    const __m256i correctionLow = _mm256_srli_epi32(
        _mm256_add_epi32(_mm256_add_epi32(sumLow, one),
                         _mm256_srli_epi32(sumLow, 16)), 16);
    const __m256i correctionHigh = _mm256_srli_epi32(
        _mm256_add_epi32(_mm256_add_epi32(sumHigh, one),
                         _mm256_srli_epi32(sumHigh, 16)), 16);
    const __m256i quotientLow = _mm256_add_epi32(highLow, correctionLow);
    const __m256i quotientHigh = _mm256_add_epi32(highHigh, correctionHigh);

    const __m256i packed = _mm256_xor_si256(
        _mm256_packs_epi32(_mm256_sub_epi32(quotientLow, shift),
                           _mm256_sub_epi32(quotientHigh, shift)),
        _mm256_set1_epi16(static_cast<short>(-32768)));
    return _mm256_permute4x64_epi64(packed, _MM_SHUFFLE(3, 1, 2, 0));
}

void compositeFourPixels(const uint8_t* source,
                         uint8_t* destination) noexcept {
    auto* sourceWords = reinterpret_cast<const __m256i*>(source);
    auto* destinationWords = reinterpret_cast<__m256i*>(destination);
    __m256i sourceRgba = _mm256_loadu_si256(sourceWords);
    __m256i destinationRgba = _mm256_loadu_si256(destinationWords);
    const __m256i sourceAlpha = replicateAlpha(sourceRgba);
    const __m256i destinationAlpha = replicateAlpha(destinationRgba);
    sourceRgba = clampPremultiplied(sourceRgba, sourceAlpha);
    destinationRgba = clampPremultiplied(destinationRgba, destinationAlpha);
    const __m256i inverseSourceAlpha = _mm256_sub_epi16(
        _mm256_set1_epi16(static_cast<short>(-1)), sourceAlpha);
    const __m256i contribution =
        multiplyUnorm16(destinationRgba, inverseSourceAlpha);
    __m256i output = _mm256_adds_epu16(sourceRgba, contribution);
    output = clampPremultiplied(output, replicateAlpha(output));
    _mm256_storeu_si256(destinationWords, output);
}

}  // namespace

void sourceOverPremultipliedSpanAvx2V1(
    const uint8_t* source,
    uint8_t* destination,
    uint32_t pixelCount) noexcept {
    if (!source || !destination) return;
    uint32_t pixel = 0;
    for (; pixel + 4u <= pixelCount; pixel += 4u)
        compositeFourPixels(
            source + static_cast<size_t>(pixel) * sizeof(VoodkaRgba16LinearPremultiplied),
            destination + static_cast<size_t>(pixel) * sizeof(VoodkaRgba16LinearPremultiplied));
    if (pixel < pixelCount)
        sourceOverPremultipliedSpanScalarV1(
            source + static_cast<size_t>(pixel) * sizeof(VoodkaRgba16LinearPremultiplied),
            destination + static_cast<size_t>(pixel) * sizeof(VoodkaRgba16LinearPremultiplied),
            pixelCount - pixel);
}

}  // namespace voodka::render
