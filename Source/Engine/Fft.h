// Soliton engine - a small radix-2 FFT. Used off the audio thread for building band-limited
// wavetables and by the UI for the spectrum display. Not scaled in either direction.
#pragma once

#include "Common.h"
#include <complex>
#include <vector>

namespace sol
{

template <typename T>
void fft (std::complex<T>* a, int n, bool inverse) noexcept
{
    for (int i = 1, j = 0; i < n; ++i)
    {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }

    for (int len = 2; len <= n; len <<= 1)
    {
        const T ang = (T) (kTwoPi / (double) len) * (inverse ? (T) 1 : (T) -1);
        const std::complex<T> wlen (std::cos (ang), std::sin (ang));
        const int half = len >> 1;
        for (int i = 0; i < n; i += len)
        {
            std::complex<T> w ((T) 1, (T) 0);
            for (int j = 0; j < half; ++j)
            {
                const std::complex<T> u = a[i + j];
                const std::complex<T> v = a[i + j + half] * w;
                a[i + j] = u + v;
                a[i + j + half] = u - v;
                w *= wlen;
            }
        }
    }
}

inline bool isPowerOfTwo (int n) noexcept { return n > 0 && (n & (n - 1)) == 0; }

} // namespace sol
