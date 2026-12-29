#pragma once

#if defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>
#endif

namespace WeatherTextureUpload
{
inline uint64_t ScalarTexel(const WeatherFieldSample& previous, const WeatherFieldSample& current, float blend)
{
    const auto sample = LerpWeatherFieldSample(previous, current, blend);
    const uint16_t words[]{WeatherFloatToHalf(sample.coverage), WeatherFloatToHalf(sample.moisture),
        WeatherFloatToHalf(sample.convection), WeatherFloatToHalf(sample.instability)};
    uint64_t packed;
    std::memcpy(&packed, words, sizeof(packed));
    return packed;
}

inline uint64_t Pack(const WeatherFieldSample& previous, const WeatherFieldSample& current, float blend)
{
#if defined(_M_X64) || defined(__SSE2__)
    static_assert(offsetof(WeatherFieldSample, coverage) == 0 && offsetof(WeatherFieldSample, moisture) == 4 &&
        offsetof(WeatherFieldSample, convection) == 8 && offsetof(WeatherFieldSample, instability) == 12);
    __m128 a, b;
    std::memcpy(&a, &previous, sizeof(a));
    std::memcpy(&b, &current, sizeof(b));
    const __m128 value = _mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(b, a), _mm_set1_ps(blend)));
    if (_mm_movemask_ps(_mm_cmpunord_ps(value, value)))
        return ScalarTexel(previous, current, blend);
    // WeatherFloatToHalf uses round-half-up and flushes values below the first
    // normal half. Hardware float-to-half conversion uses different tie rules.
    const __m128 clamped = _mm_min_ps(_mm_max_ps(value, _mm_setzero_ps()), _mm_set1_ps(1.f));
    const __m128i rounded = _mm_add_epi32(_mm_castps_si128(clamped), _mm_set1_epi32(0x1000));
    const __m128i half = _mm_srli_epi32(_mm_sub_epi32(rounded, _mm_set1_epi32(0x38000000)), 13);
    const __m128 normal = _mm_cmpge_ps(clamped, _mm_set1_ps(0.00006103515625f));
    const __m128i words = _mm_and_si128(half, _mm_castps_si128(normal));
    const __m128i packed = _mm_packs_epi32(words, words);
    uint64_t result;
    std::memcpy(&result, &packed, sizeof(result));
    return result;
#else
    return ScalarTexel(previous, current, blend);
#endif
}
}
