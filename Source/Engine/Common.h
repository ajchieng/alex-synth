// Soliton engine - shared constants and small math helpers.
// The engine is plain C++20 with no framework dependency so it can be unit-tested and
// rendered offline without a plug-in host.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>

#if defined(__SSE2__) || defined(_M_X64) || defined(__x86_64__)
 #include <xmmintrin.h>
 #include <pmmintrin.h>
 #define SOL_X86 1
#endif

namespace sol
{

constexpr double kPi    = 3.14159265358979323846;
constexpr double kTwoPi = 6.28318530717958647692;
constexpr float  kPiF    = 3.14159265358979323846f;
constexpr float  kTwoPiF = 6.28318530717958647692f;

constexpr int kMaxVoices       = 32;
constexpr int kMaxUnison       = 16;
constexpr int kNumOscs         = 3;
constexpr int kNumFilters      = 2;
constexpr int kNumEnvs         = 4;
constexpr int kNumLfos         = 4;
constexpr int kNumMacros       = 4;
constexpr int kMaxOversample   = 4;
constexpr int kControlBlock    = 16;                              // host samples per control tick
constexpr int kMaxEngineBlock  = kControlBlock * kMaxOversample;  // engine samples per control tick
constexpr int kMaxChunk        = 256;                             // host samples per internal chunk

// --------------------------------------------------------------------------------------------
inline float clamp (float v, float lo, float hi) noexcept { return v < lo ? lo : (v > hi ? hi : v); }
inline float clamp01 (float v) noexcept                   { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
inline float lerp (float a, float b, float t) noexcept    { return a + (b - a) * t; }
inline int   clampi (int v, int lo, int hi) noexcept      { return v < lo ? lo : (v > hi ? hi : v); }

inline float dbToGain (float db) noexcept    { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept     { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline float semisToRatio (float st) noexcept { return std::exp2 (st * (1.0f / 12.0f)); }
inline float midiToHz (float note) noexcept  { return 440.0f * std::exp2 ((note - 69.0f) * (1.0f / 12.0f)); }
inline float hzToMidi (float hz) noexcept    { return 69.0f + 12.0f * std::log2 (std::max (hz, 1.0e-6f) / 440.0f); }

// tanh-like saturator. Pade approximation, exact slope 1 at the origin, saturates at +-1.
inline float fastTanh (float x) noexcept
{
    x = clamp (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// tan(x) for x in [0, pi/2). Used for filter pre-warping; accurate to ~1e-6 over the audio range.
inline float fastTan (float x) noexcept { return std::tan (x); }

// Equal-power pan. pan in [-1, 1]; unity (0.7071) on both sides in the centre, scaled so centre = 1.
inline void panGains (float pan, float& l, float& r) noexcept
{
    const float a = (clamp (pan, -1.0f, 1.0f) + 1.0f) * (kPiF * 0.25f);
    l = std::cos (a) * 1.41421356f;
    r = std::sin (a) * 1.41421356f;
}

// 4-point, 3rd-order Hermite (Catmull-Rom) interpolation. p points at y[0]; needs y[-1..2].
inline float hermite (const float* p, float t) noexcept
{
    const float ym1 = p[-1], y0 = p[0], y1 = p[1], y2 = p[2];
    const float c0 = y0;
    const float c1 = 0.5f * (y1 - ym1);
    const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
    const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
    return ((c3 * t + c2) * t + c1) * t + c0;
}

// --------------------------------------------------------------------------------------------
// Small, fast, deterministic random generator (xorshift32).
class Rng
{
public:
    explicit Rng (uint32_t seed = 0x9E3779B9u) noexcept : s (seed ? seed : 1u) {}
    void seed (uint32_t v) noexcept { s = v ? v : 1u; }
    uint32_t nextU32() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() noexcept  { return (float) (nextU32() >> 8) * (1.0f / 16777216.0f); }          // [0, 1)
    float bi() noexcept   { return uni() * 2.0f - 1.0f; }                                       // [-1, 1)
private:
    uint32_t s;
};

// --------------------------------------------------------------------------------------------
// Flush-to-zero / denormals-are-zero for the lifetime of the object.
class ScopedNoDenormals
{
public:
    ScopedNoDenormals() noexcept
    {
       #if defined(SOL_X86)
        saved = _mm_getcsr();
        _mm_setcsr ((unsigned int) saved | 0x8040u);
       #elif defined(__aarch64__)
        uint64_t v; __asm__ __volatile__ ("mrs %0, fpcr" : "=r" (v));
        saved = v;
        v |= (1ull << 24);
        __asm__ __volatile__ ("msr fpcr, %0" : : "r" (v));
       #endif
    }
    ~ScopedNoDenormals() noexcept
    {
       #if defined(SOL_X86)
        _mm_setcsr ((unsigned int) saved);
       #elif defined(__aarch64__)
        uint64_t v = saved;
        __asm__ __volatile__ ("msr fpcr, %0" : : "r" (v));
       #endif
    }
private:
    uint64_t saved = 0;
};

// --------------------------------------------------------------------------------------------
// Realtime-safe single-slot mailbox for plain-old-data state. The writer (UI thread) may
// briefly spin; the reader (audio thread) never blocks: if the writer holds the slot the
// reader simply picks the value up on the next block.
template <typename T>
class Mailbox
{
public:
    void post (const T& v) noexcept
    {
        while (busy.test_and_set (std::memory_order_acquire)) {}
        pending = v;
        dirty.store (true, std::memory_order_release);
        busy.clear (std::memory_order_release);
    }

    // Returns true (and fills out) if a new value was waiting.
    bool fetch (T& out) noexcept
    {
        if (! dirty.load (std::memory_order_acquire))
            return false;
        if (busy.test_and_set (std::memory_order_acquire))
            return false;
        out = pending;
        dirty.store (false, std::memory_order_release);
        busy.clear (std::memory_order_release);
        return true;
    }

private:
    T pending {};
    std::atomic<bool> dirty { false };
    std::atomic_flag busy = ATOMIC_FLAG_INIT;
};

// Musical time divisions shared by the LFOs, the arpeggiator and the delay.
constexpr int kNumDivisions = 20;
inline const char* const* divisionNames() noexcept
{
    static const char* const n[kNumDivisions] = {
        "8 bars", "4 bars", "2 bars", "1 bar", "1/2 D", "1/2", "1/2 T", "1/4 D", "1/4", "1/4 T",
        "1/8 D", "1/8", "1/8 T", "1/16 D", "1/16", "1/16 T", "1/32 D", "1/32", "1/32 T", "1/64" };
    return n;
}
// Length of a division in quarter notes.
inline double divisionBeats (int index) noexcept
{
    static const double b[kNumDivisions] = {
        32.0, 16.0, 8.0, 4.0, 3.0, 2.0, 4.0 / 3.0, 1.5, 1.0, 2.0 / 3.0,
        0.75, 0.5, 1.0 / 3.0, 0.375, 0.25, 1.0 / 6.0, 0.1875, 0.125, 1.0 / 12.0, 0.0625 };
    return b[clampi (index, 0, kNumDivisions - 1)];
}

} // namespace sol
