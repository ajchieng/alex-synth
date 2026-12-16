// Soliton engine - 2x oversampling filters.
// Polyphase IIR half-band filters (two parallel chains of first-order all-pass sections, after
// the well-known elliptic design). They add no look-ahead latency and cost a handful of
// multiplies per sample.
#pragma once

#include "Common.h"

namespace sol
{

struct HalfbandDesign
{
    static constexpr int kNumCoefs = 10;

    // transition: width of the transition band as a fraction of the (high) sample rate.
    static std::array<float, kNumCoefs> design (double transition = 0.045) noexcept
    {
        std::array<float, kNumCoefs> c {};
        double k = std::tan ((1.0 - transition * 2.0) * kPi / 4.0);
        k *= k;
        const double kksqrt = std::pow (1.0 - k * k, 0.25);
        const double e = 0.5 * (1.0 - kksqrt) / (1.0 + kksqrt);
        const double e4 = e * e * e * e;
        const double q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
        const int order = kNumCoefs * 2 + 1;

        for (int index = 0; index < kNumCoefs; ++index)
        {
            const int cc = index + 1;
            double num = 0.0, den = 0.0;

            for (int i = 0, j = 1; i < 16; ++i, j = -j)
            {
                const double term = std::pow (q, (double) (i * (i + 1))) * std::sin ((i * 2 + 1) * cc * kPi / order) * j;
                num += term;
                if (std::abs (term) < 1.0e-30) break;
            }
            for (int i = 1, j = -1; i < 16; ++i, j = -j)
            {
                const double term = std::pow (q, (double) (i * i)) * std::cos (i * 2 * cc * kPi / order) * j;
                den += term;
                if (std::abs (term) < 1.0e-30) break;
            }

            const double ww = num * std::pow (q, 0.25) / (den + 0.5);
            const double wwsq = ww * ww;
            const double x = std::sqrt ((1.0 - wwsq * k) * (1.0 - wwsq / k)) / (1.0 + wwsq);
            c[(size_t) index] = (float) ((1.0 - x) / (1.0 + x));
        }
        return c;
    }

    static const std::array<float, kNumCoefs>& coefs() noexcept
    {
        static const std::array<float, kNumCoefs> c = design();
        return c;
    }
};

// One channel, 2:1 decimator.
class HalfbandDown
{
public:
    HalfbandDown() noexcept : coef (HalfbandDesign::coefs()) {}
    void reset() noexcept { x.fill (0.0f); y.fill (0.0f); }

    // in: 2 * numOut samples, out: numOut samples. in and out may be the same buffer.
    void process (const float* in, float* out, int numOut) noexcept
    {
        constexpr int n = HalfbandDesign::kNumCoefs;
        for (int i = 0; i < numOut; ++i)
        {
            float s0 = in[2 * i + 1], s1 = in[2 * i];
            for (int c = 0; c < n; c += 2)
            {
                const float t0 = (s0 - y[(size_t) c]) * coef[(size_t) c] + x[(size_t) c];
                const float t1 = (s1 - y[(size_t) c + 1]) * coef[(size_t) c + 1] + x[(size_t) c + 1];
                x[(size_t) c] = s0; x[(size_t) c + 1] = s1;
                y[(size_t) c] = t0; y[(size_t) c + 1] = t1;
                s0 = t0; s1 = t1;
            }
            out[i] = 0.5f * (s0 + s1);
        }
    }

private:
    std::array<float, HalfbandDesign::kNumCoefs> coef;
    std::array<float, HalfbandDesign::kNumCoefs> x {}, y {};
};

// One channel, 1:2 interpolator.
class HalfbandUp
{
public:
    HalfbandUp() noexcept : coef (HalfbandDesign::coefs()) {}
    void reset() noexcept { x.fill (0.0f); y.fill (0.0f); }

    // in: numIn samples, out: 2 * numIn samples (must not overlap).
    void process (const float* in, float* out, int numIn) noexcept
    {
        constexpr int n = HalfbandDesign::kNumCoefs;
        for (int i = 0; i < numIn; ++i)
        {
            float s0 = in[i], s1 = in[i];
            for (int c = 0; c < n; c += 2)
            {
                const float t0 = (s0 - y[(size_t) c]) * coef[(size_t) c] + x[(size_t) c];
                const float t1 = (s1 - y[(size_t) c + 1]) * coef[(size_t) c + 1] + x[(size_t) c + 1];
                x[(size_t) c] = s0; x[(size_t) c + 1] = s1;
                y[(size_t) c] = t0; y[(size_t) c + 1] = t1;
                s0 = t0; s1 = t1;
            }
            out[2 * i] = s0;
            out[2 * i + 1] = s1;
        }
    }

private:
    std::array<float, HalfbandDesign::kNumCoefs> coef;
    std::array<float, HalfbandDesign::kNumCoefs> x {}, y {};
};

} // namespace sol
