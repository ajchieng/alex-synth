// Soliton engine - the effects rack. Eleven stereo effects that can be reordered freely,
// plus the master limiter. Everything here runs at the host sample rate.
#pragma once

#include "Filter.h"
#include "Halfband.h"
#include "Params.h"
#include <vector>

namespace sol
{

namespace Fx { enum : int { Distortion, Filter, Hyper, Chorus, Flanger, Phaser, Delay, Reverb, Eq, Compressor, Multiband, Count }; }

inline const char* fxName (int fx) noexcept
{
    static const char* const n[Fx::Count] = { "Distortion", "Filter", "Hyper", "Chorus", "Flanger", "Phaser",
                                              "Delay", "Reverb", "EQ", "Compressor", "Multiband" };
    return n[clampi (fx, 0, Fx::Count - 1)];
}

inline const char* fxId (int fx) noexcept
{
    static const char* const n[Fx::Count] = { "distortion", "filter", "hyper", "chorus", "flanger", "phaser",
                                              "delay", "reverb", "eq", "compressor", "multiband" };
    return n[clampi (fx, 0, Fx::Count - 1)];
}

// Parameter id of each effect's on/off switch.
inline int fxOnParam (int fx) noexcept
{
    static const int p[Fx::Count] = { pid::DistOn, pid::FxfOn, pid::HyperOn, pid::ChorusOn, pid::FlangerOn, pid::PhaserOn,
                                      pid::DelayOn, pid::ReverbOn, pid::EqOn, pid::CompOn, pid::MbOn };
    return p[clampi (fx, 0, Fx::Count - 1)];
}

// Processing order of the rack (plain data, travels through a Mailbox).
struct FxOrder
{
    uint8_t slot[Fx::Count];
    FxOrder() noexcept { for (int i = 0; i < Fx::Count; ++i) slot[i] = (uint8_t) i; }

    bool isValid() const noexcept
    {
        bool seen[Fx::Count] {};
        for (int i = 0; i < Fx::Count; ++i)
        {
            if (slot[i] >= Fx::Count || seen[slot[i]]) return false;
            seen[slot[i]] = true;
        }
        return true;
    }
};

// ---------------------------------------------------------------------------------------------
// Building blocks
// ---------------------------------------------------------------------------------------------
class DelayLine
{
public:
    void resize (int minSamples)
    {
        int n = 16;
        while (n < minSamples + 8) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1;
        pos = 0;
    }
    void clear() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); }
    int capacity() const noexcept { return mask - 4; }

    void write (float v) noexcept { pos = (pos + 1) & mask; buf[(size_t) pos] = v; }

    // delay in samples behind the most recent write (>= 0).
    float readInt (int delay) const noexcept { return buf[(size_t) ((pos - delay) & mask)]; }

    float readLinear (float delay) const noexcept
    {
        const int i = (int) delay;
        const float f = delay - (float) i;
        const float a = buf[(size_t) ((pos - i) & mask)], b = buf[(size_t) ((pos - i - 1) & mask)];
        return a + (b - a) * f;
    }

    float readCubic (float delay) const noexcept        // needs delay >= 1
    {
        const int i = (int) delay;
        const float f = delay - (float) i;
        const float t[4] = { buf[(size_t) ((pos - i + 1) & mask)], buf[(size_t) ((pos - i) & mask)],
                             buf[(size_t) ((pos - i - 1) & mask)], buf[(size_t) ((pos - i - 2) & mask)] };
        return hermite (t + 1, f);
    }

private:
    std::vector<float> buf;
    int mask = 0, pos = 0;
};

struct Biquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;

    void reset() noexcept { z1 = z2 = 0.0f; }
    float tick (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void copyCoefs (const Biquad& o) noexcept { b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2; }

    void setLowpass (float freq, float q, float sr) noexcept;
    void setHighpass (float freq, float q, float sr) noexcept;
    void setPeak (float freq, float q, float gainDb, float sr) noexcept;
    void setLowShelf (float freq, float gainDb, float sr) noexcept;
    void setHighShelf (float freq, float gainDb, float sr) noexcept;
};

// ---------------------------------------------------------------------------------------------
class DistortionFx
{
public:
    void prepare (float sampleRate) noexcept;
    void reset() noexcept;
    void process (float* l, float* r, int n, const float* v) noexcept;
private:
    float sr = 48000.0f;
    HalfbandUp up[2];
    HalfbandDown down[2];
    float os[2][kMaxChunk * 2];
    float tone[2] {}, dcX[2] {}, dcY[2] {}, hold[2] {};
    float holdPhase = 1.0f, mixPrev = 0.0f, gainPrev = 1.0f, prePrev = 1.0f;
    bool fresh = true;
};

class CompressorFx
{
public:
    void prepare (float sampleRate) noexcept { sr = sampleRate; reset(); }
    void reset() noexcept { gr = 0.0f; }
    void process (float* l, float* r, int n, const float* v) noexcept;
    float gainReductionDb() const noexcept { return gr; }
private:
    float sr = 48000.0f, gr = 0.0f;
};

class MultibandFx
{
public:
    void prepare (float sampleRate) noexcept;
    void reset() noexcept;
    void process (float* l, float* r, int n, const float* v) noexcept;
private:
    float sr = 48000.0f;
    Biquad lp1[2][2], hp1[2][2], lp2[2][2], hp2[2][2], apLp[2][2], apHp[2][2];
    float env[3] {}, gain[3] { 1.0f, 1.0f, 1.0f };
};

class ChorusFx
{
public:
    void prepare (float sampleRate);
    void reset() noexcept;
    void process (float* l, float* r, int n, const float* v) noexcept;
private:
    float sr = 48000.0f, phase = 0.0f, delayPrev = 0.0f, depthPrev = 0.0f;
    DelayLine line[2];
    bool fresh = true;
};

class FlangerFx
{
public:
    void prepare (float sampleRate);
    void reset() noexcept;
    void process (float* l, float* r, int n, const float* v) noexcept;
private:
    float sr = 48000.0f, phase = 0.0f;
    DelayLine line[2];
};

class PhaserFx
{
public:
    void prepare (float sampleRate) noexcept { sr = sampleRate; reset(); }
    void reset() noexcept;
    void process (float* l, float* r, int n, const float* v) noexcept;
private:
    float sr = 48000.0f, phase = 0.0f;
    float z[2][6] {}, last[2] {}, coef[2] {};
};

class DelayFx
{
public:
    static constexpr float kMaxSeconds = 4.0f;
    static double timeSeconds (const float* v, double bpm) noexcept;   // the delay time the settings ask for
    void prepare (float sampleRate);
    void reset() noexcept;
    void process (float* l, float* r, int n, const float* v, double bpm) noexcept;
private:
    float sr = 48000.0f;
    DelayLine line[2];
    float time[2] {}, lpState[2] {}, hpState[2] {};
    bool fresh = true;
};

class ReverbFx
{
public:
    void prepare (float sampleRate);
    void reset() noexcept;
    void process (float* l, float* r, int n, const float* v) noexcept;
private:
    static constexpr int kLines = 8;
    float sr = 48000.0f;
    DelayLine pre[2], diff[2][4], line[kLines];
    float damp[kLines] {}, lfoPhase[kLines] {}, sizeSmooth = 1.0f, preSmooth = 0.0f;
    float lowState[2] {}, highState[2] {};
    bool fresh = true;
};

class EqFx
{
public:
    void prepare (float sampleRate) noexcept { sr = sampleRate; reset(); }
    void reset() noexcept;
    void process (float* l, float* r, int n, const float* v) noexcept;
private:
    float sr = 48000.0f;
    Biquad band[2][3];
};

class FilterFx
{
public:
    void prepare (float sampleRate);
    void reset() noexcept { filter.reset(); }
    void process (float* l, float* r, int n, const float* v) noexcept;
private:
    MultiFilter filter;
    std::vector<float> comb[2];
    float dry[2][kMaxChunk];
};

class HyperFx
{
public:
    void prepare (float sampleRate);
    void reset() noexcept;
    void process (float* l, float* r, int n, const float* v) noexcept;
private:
    float sr = 48000.0f;
    DelayLine line[2];
    float phase[7] {}, dimPhase = 0.0f;
};

class LimiterFx
{
public:
    void prepare (float sampleRate) noexcept { sr = sampleRate; gain = 1.0f; }
    void process (float* l, float* r, int n) noexcept;
    float currentGain() const noexcept { return gain; }
private:
    float sr = 48000.0f, gain = 1.0f;
};

// ---------------------------------------------------------------------------------------------
class FxChain
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;

    // values: the full parameter array (real values, already modulated). n <= kMaxChunk.
    void process (float* l, float* r, int n, const float* values, const FxOrder& order, double bpm) noexcept;

    // Longest tail the current settings can produce, in seconds.
    static double tailSeconds (const float* values, double bpm) noexcept;

    float compressorReductionDb() const noexcept { return compressor.gainReductionDb(); }

private:
    void run (int fx, float* l, float* r, int n, const float* v, double bpm) noexcept;
    void resetOne (int fx) noexcept;

    float sr = 48000.0f;
    DistortionFx distortion;
    FilterFx     filter;
    HyperFx      hyper;
    ChorusFx     chorus;
    FlangerFx    flanger;
    PhaserFx     phaser;
    DelayFx      delay;
    ReverbFx     reverb;
    EqFx         eq;
    CompressorFx compressor;
    MultibandFx  multiband;

    float active[Fx::Count] {};          // 0..1 fade used when an effect is switched on or off
    float dryL[kMaxChunk], dryR[kMaxChunk];
};

} // namespace sol
