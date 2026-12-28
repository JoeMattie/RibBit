#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

#if defined(__aarch64__)
#include <arm_neon.h>
#elif defined(_M_X64) || defined(__x86_64__)
#include <emmintrin.h>
#else
#define ICONSEQUENCE_FOUR_SINGLE_NUMBERS 1
#endif

namespace iconsequence {

// Four numbers that the processor works on together, for the few loops that take most of its time. Every result is the
// same to the last bit as with single numbers. Other processors than those of today's computers, phones and tablets do
// one number after the other.
//
// Values go from single numbers to four and back only through the functions here. Written to memory one by one and read
// again as four, they would hold the processor up for longer than all the rest takes.

/// a * b + c in one step, where the processor has that. Then it rounds only once, for one number as for four.
inline float sumWith(float a, float b, float c)
{
    return a * b + c;
}

/// Four floats.
struct Four {
#if defined(__aarch64__)
    float32x4_t all;

    Four() = default;
    explicit Four(float32x4_t values) : all(values) {}
    static Four of(float value) { return Four(vdupq_n_f32(value)); }
    static Four from(const float* first) { return Four(vld1q_f32(first)); }
    void to(float* first) const { vst1q_f32(first, all); }

    friend Four operator+(Four a, Four b) { return Four(vaddq_f32(a.all, b.all)); }
    friend Four operator-(Four a, Four b) { return Four(vsubq_f32(a.all, b.all)); }
    friend Four operator*(Four a, Four b) { return Four(vmulq_f32(a.all, b.all)); }
    friend Four operator/(Four a, Four b) { return Four(vdivq_f32(a.all, b.all)); }
    friend Four sumWith(Four a, Four b, Four c) { return Four(vfmaq_f32(c.all, a.all, b.all)); }
#elif !defined(ICONSEQUENCE_FOUR_SINGLE_NUMBERS)
    __m128 all;

    Four() = default;
    explicit Four(__m128 values) : all(values) {}
    static Four of(float value) { return Four(_mm_set1_ps(value)); }
    static Four from(const float* first) { return Four(_mm_loadu_ps(first)); }
    void to(float* first) const { _mm_storeu_ps(first, all); }

    friend Four operator+(Four a, Four b) { return Four(_mm_add_ps(a.all, b.all)); }
    friend Four operator-(Four a, Four b) { return Four(_mm_sub_ps(a.all, b.all)); }
    friend Four operator*(Four a, Four b) { return Four(_mm_mul_ps(a.all, b.all)); }
    friend Four operator/(Four a, Four b) { return Four(_mm_div_ps(a.all, b.all)); }
    friend Four sumWith(Four a, Four b, Four c) { return a * b + c; }
#else
    std::array<float, 4> all;

    Four() = default;
    explicit Four(std::array<float, 4> values) : all(values) {}
    static Four of(float value) { return Four(std::array{value, value, value, value}); }
    static Four from(const float* first) { return Four(std::array{first[0], first[1], first[2], first[3]}); }
    void to(float* first) const { std::copy(all.begin(), all.end(), first); }

    template <typename Work>
    static Four each(Work work)
    {
        return Four(std::array{work(0U), work(1U), work(2U), work(3U)});
    }
    friend Four operator+(Four a, Four b) { return each([&](std::size_t n) { return a.all[n] + b.all[n]; }); }
    friend Four operator-(Four a, Four b) { return each([&](std::size_t n) { return a.all[n] - b.all[n]; }); }
    friend Four operator*(Four a, Four b) { return each([&](std::size_t n) { return a.all[n] * b.all[n]; }); }
    friend Four operator/(Four a, Four b) { return each([&](std::size_t n) { return a.all[n] / b.all[n]; }); }
    friend Four sumWith(Four a, Four b, Four c)
    {
        return each([&](std::size_t n) { return sumWith(a.all[n], b.all[n], c.all[n]); });
    }
#endif

    friend Four operator*(Four a, float b) { return a * of(b); }
    friend Four operator/(Four a, float b) { return a / of(b); }
};

/// Four doubles, none of them below 0 or above two billion.
struct FourPlaces {
    /// Each in two parts: the whole number below it, and the rest.
    struct Parts {
        std::array<std::int32_t, 4> whole;
        Four rest;
    };

#if defined(__aarch64__)
    float64x2_t low, high;

    FourPlaces(float64x2_t first, float64x2_t second) : low(first), high(second) {}
    FourPlaces(double a, double b, double c, double d)
        : low(vcombine_f64(vdup_n_f64(a), vdup_n_f64(b))), high(vcombine_f64(vdup_n_f64(c), vdup_n_f64(d)))
    {
    }

    FourPlaces operator*(double by) const { return {vmulq_n_f64(low, by), vmulq_n_f64(high, by)}; }
    FourPlaces operator+(double more) const
    {
        return {vaddq_f64(low, vdupq_n_f64(more)), vaddq_f64(high, vdupq_n_f64(more))};
    }
    FourPlaces rest() const { return {vsubq_f64(low, vrndq_f64(low)), vsubq_f64(high, vrndq_f64(high))}; }
    Four asFloats() const { return Four(vcvt_high_f32_f64(vcvt_f32_f64(low), high)); }
    Parts parts() const
    {
        const int64x2_t lowWhole = vcvtq_s64_f64(low), highWhole = vcvtq_s64_f64(high);
        Parts result{{}, FourPlaces(vsubq_f64(low, vcvtq_f64_s64(lowWhole)), vsubq_f64(high, vcvtq_f64_s64(highWhole))).asFloats()};
        vst1q_s32(result.whole.data(), vmovn_high_s64(vmovn_s64(lowWhole), highWhole));
        return result;
    }
#elif !defined(ICONSEQUENCE_FOUR_SINGLE_NUMBERS)
    __m128d low, high;

    FourPlaces(__m128d first, __m128d second) : low(first), high(second) {}
    FourPlaces(double a, double b, double c, double d) : low(_mm_set_pd(b, a)), high(_mm_set_pd(d, c)) {}

    FourPlaces operator*(double by) const { return {_mm_mul_pd(low, _mm_set1_pd(by)), _mm_mul_pd(high, _mm_set1_pd(by))}; }
    FourPlaces operator+(double more) const
    {
        return {_mm_add_pd(low, _mm_set1_pd(more)), _mm_add_pd(high, _mm_set1_pd(more))};
    }
    FourPlaces rest() const { return without(_mm_cvttpd_epi32(low), _mm_cvttpd_epi32(high)); }
    Four asFloats() const { return Four(_mm_movelh_ps(_mm_cvtpd_ps(low), _mm_cvtpd_ps(high))); }
    Parts parts() const
    {
        const __m128i lowWhole = _mm_cvttpd_epi32(low), highWhole = _mm_cvttpd_epi32(high);
        Parts result{{}, without(lowWhole, highWhole).asFloats()};
        void* const start = result.whole.data();
        _mm_storeu_si128(static_cast<__m128i*>(start), _mm_unpacklo_epi64(lowWhole, highWhole));
        return result;
    }

private:
    FourPlaces without(__m128i lowWhole, __m128i highWhole) const
    {
        return {_mm_sub_pd(low, _mm_cvtepi32_pd(lowWhole)), _mm_sub_pd(high, _mm_cvtepi32_pd(highWhole))};
    }
#else
    std::array<double, 4> all;

    FourPlaces(double a, double b, double c, double d) : all{a, b, c, d} {}

    static double restOf(double value) { return value - static_cast<double>(static_cast<std::int32_t>(value)); }
    FourPlaces operator*(double by) const { return {all[0] * by, all[1] * by, all[2] * by, all[3] * by}; }
    FourPlaces operator+(double more) const { return {all[0] + more, all[1] + more, all[2] + more, all[3] + more}; }
    FourPlaces rest() const { return {restOf(all[0]), restOf(all[1]), restOf(all[2]), restOf(all[3])}; }
    Four asFloats() const
    {
        return Four::each([&](std::size_t n) { return static_cast<float>(all[n]); });
    }
    Parts parts() const
    {
        Parts result{{}, rest().asFloats()};
        for (std::size_t place = 0; place < all.size(); ++place)
            result.whole[place] = static_cast<std::int32_t>(all[place]);
        return result;
    }
#endif
};

/// Four neighbours in memory, from each of four places: first the four first ones, and so on.
struct FourNeighbours {
    Four first, second, third, fourth;

    static FourNeighbours from(const float* start, const std::array<std::int32_t, 4>& places)
    {
#if defined(__aarch64__)
        const float32x4_t a = vld1q_f32(start + places[0]), b = vld1q_f32(start + places[1]);
        const float32x4_t c = vld1q_f32(start + places[2]), d = vld1q_f32(start + places[3]);
        const float64x2_t oddAB = vreinterpretq_f64_f32(vtrn1q_f32(a, b)), evenAB = vreinterpretq_f64_f32(vtrn2q_f32(a, b));
        const float64x2_t oddCD = vreinterpretq_f64_f32(vtrn1q_f32(c, d)), evenCD = vreinterpretq_f64_f32(vtrn2q_f32(c, d));
        return {Four(vreinterpretq_f32_f64(vtrn1q_f64(oddAB, oddCD))), Four(vreinterpretq_f32_f64(vtrn1q_f64(evenAB, evenCD))),
                Four(vreinterpretq_f32_f64(vtrn2q_f64(oddAB, oddCD))), Four(vreinterpretq_f32_f64(vtrn2q_f64(evenAB, evenCD)))};
#elif !defined(ICONSEQUENCE_FOUR_SINGLE_NUMBERS)
        const __m128 a = _mm_loadu_ps(start + places[0]), b = _mm_loadu_ps(start + places[1]);
        const __m128 c = _mm_loadu_ps(start + places[2]), d = _mm_loadu_ps(start + places[3]);
        const __m128 lowAB = _mm_unpacklo_ps(a, b), highAB = _mm_unpackhi_ps(a, b);
        const __m128 lowCD = _mm_unpacklo_ps(c, d), highCD = _mm_unpackhi_ps(c, d);
        return {Four(_mm_movelh_ps(lowAB, lowCD)), Four(_mm_movehl_ps(lowCD, lowAB)),
                Four(_mm_movelh_ps(highAB, highCD)), Four(_mm_movehl_ps(highCD, highAB))};
#else
        const auto each = [&](std::size_t neighbour) {
            return Four(std::array{start[places[0] + static_cast<std::int32_t>(neighbour)],
                                   start[places[1] + static_cast<std::int32_t>(neighbour)],
                                   start[places[2] + static_cast<std::int32_t>(neighbour)],
                                   start[places[3] + static_cast<std::int32_t>(neighbour)]});
        };
        return {each(0), each(1), each(2), each(3)};
#endif
    }
};

} // namespace iconsequence
