// Soliton engine - wavetables.
// A wavetable is a stack of single-cycle frames. Each frame is stored at several band-limited
// resolutions ("mips") so that an oscillator can always pick a version whose harmonics stay
// below the point where they would alias audibly. Tables are immutable once built, so they can
// be shared between voices and threads without locking.
#pragma once

#include "Common.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace sol
{

class Wavetable
{
public:
    static constexpr int kFrameSize = 2048;     // resolution of the source frames
    static constexpr int kMaxFrames = 256;
    static constexpr int kNumMips   = 11;       // max harmonic 1024, 512 ... 1
    static constexpr int kGuard     = 4;        // 1 sample before + 3 after each frame for interpolation

    // PerFrame / PerTable scale to a peak of 1. Loudness also holds every frame to a common RMS
    // ceiling, so morphing through a table does not jump in level.
    enum class Normalize { None, PerFrame, PerTable, Loudness };

    struct Mip
    {
        int size = 0;                // samples per cycle (power of two)
        int bits = 0;                // log2 (size)
        int maxHarmonic = 0;
        std::vector<float> data;     // numFrames * (size + kGuard)

        const float* frame (int f) const noexcept { return data.data() + (size_t) f * (size_t) (size + kGuard) + 1; }
    };

    // Builds a table from numFrames * kFrameSize samples.
    static std::shared_ptr<Wavetable> fromFrames (std::string name, const float* frames, int numFrames,
                                                  Normalize normalize = Normalize::PerFrame);

    // Builds a table from audio of arbitrary length. frameLength <= 0 guesses: one cycle if the
    // audio is short, otherwise consecutive 2048-sample frames.
    static std::shared_ptr<Wavetable> fromAudio (std::string name, const float* audio, int numSamples, int frameLength);

    const std::string& name() const noexcept      { return tableName; }
    int numFrames() const noexcept                { return frames; }
    const Mip& mip (int level) const noexcept     { return mips[(size_t) level]; }
    const float* sourceFrame (int f) const noexcept { return source.data() + (size_t) f * kFrameSize; }
    const std::vector<float>& sourceData() const noexcept { return source; }

    // Smallest mip index whose harmonics all fit below maxHarmonics.
    static int mipForHarmonics (float maxHarmonics) noexcept
    {
        if (maxHarmonics >= 1024.0f) return 0;
        if (maxHarmonics <= 1.0f)    return kNumMips - 1;
        const float x = 1024.0f / maxHarmonics;            // > 1
        int e = std::ilogb (x);                             // floor (log2 (x))
        if (std::ldexp (1.0f, e) < x) ++e;                  // ceil
        return clampi (e, 0, kNumMips - 1);
    }

    // Interpolated single sample, for displays (not for audio).
    float lookup (float framePos01, float phase01) const noexcept;

private:
    std::string tableName;
    int frames = 0;
    std::array<Mip, kNumMips> mips;
    std::vector<float> source;
};

using WavetablePtr = std::shared_ptr<const Wavetable>;

// --------------------------------------------------------------------------------------------
// Additive description of one cycle: x (p) = sum_h  s[h] * sin (2 pi h p) + c[h] * cos (2 pi h p)
struct Spectrum
{
    static constexpr int kMaxH = 1023;
    std::array<double, kMaxH + 1> s {}, c {};

    void clear() noexcept { s.fill (0.0); c.fill (0.0); }
    void sine (int h, double amp) noexcept   { if (h >= 1 && h <= kMaxH) s[(size_t) h] += amp; }
    void cosine (int h, double amp) noexcept { if (h >= 1 && h <= kMaxH) c[(size_t) h] += amp; }
    void polar (int h, double amp, double phaseRadians) noexcept
    {
        if (h >= 1 && h <= kMaxH) { s[(size_t) h] += amp * std::cos (phaseRadians); c[(size_t) h] += amp * std::sin (phaseRadians); }
    }
    double magnitude (int h) const noexcept { return std::sqrt (s[(size_t) h] * s[(size_t) h] + c[(size_t) h] * c[(size_t) h]); }

    // Scales harmonic h by gain (h).
    template <typename Fn> void shape (Fn&& gain) noexcept
    {
        for (int h = 1; h <= kMaxH; ++h) { const double g = gain (h); s[(size_t) h] *= g; c[(size_t) h] *= g; }
    }

    // Analyses an arbitrary periodic function (sampled with heavy oversampling, so the result is
    // band-limited even if the function has corners or jumps).
    template <typename Fn> void fromFunction (Fn&& fn) { analyse ([&] (double p) { return (double) fn (p); }); }

    void render (float* out2048) const;                    // kFrameSize samples

private:
    void analyse (const std::function<double (double)>& fn);
};

// --------------------------------------------------------------------------------------------
// Editing single cycles of Wavetable::kFrameSize samples, for the wavetable editor. These use
// the FFT and allocate, so they are not for the audio thread.
namespace wave
{
    enum class Shape { Sine, Triangle, Saw, Square, Pulse, Silence };

    void makeShape (Shape shape, float* frame);                              // band-limited, peak of 1
    void harmonics (const float* frame, float* magnitudes, int count);       // amplitude of harmonics 1..count
    void setHarmonic (float* frame, int harmonic, float magnitude);          // keeps its phase; a new one comes in as a sine
    void normalise (float* frame);                                           // no offset, peak of 1 (silence stays silent)
    void smooth (float* frame);                                              // rolls off the upper harmonics a little
    void invert (float* frame);
    void reverse (float* frame);

    // numIn frames spread evenly over numOut. Crossfade blends neighbouring frames sample by
    // sample; spectral blends the level and the phase of every harmonic, which keeps the level
    // up where the phases of two frames disagree.
    std::vector<float> morph (const float* frames, int numIn, int numOut, bool spectral);
}

} // namespace sol
