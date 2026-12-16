// Soliton engine - sound sources: wavetable, sample and granular oscillators, sub and noise.
#pragma once

#include "Params.h"
#include "Wavetable.h"

namespace sol
{

// =============================================================================================
// Audio for the sample and granular oscillators. Immutable once built.
// =============================================================================================
struct SampleData
{
    static constexpr int kPad = 8;      // silent samples before and after, so interpolation never reads out of range
    static constexpr int kMaxMips = 6;  // full rate plus five octave-reduced, band-limited copies

    std::string name;                   // display name
    std::string source;                 // "factory:<name>" or a file path, used to restore sessions
    double sampleRate = 48000.0;
    float  rootNote = 60.0f;            // MIDI note the audio sounds at when played at its own rate
    bool   loopable = true;             // a hint for the default loop mode
    int    numFrames = 0;
    int    numChannels = 1;
    int    numMips = 1;
    std::vector<float> ch[kMaxMips][2];

    // Mip k holds every 2^k-th frame; frame p of the original is at p / 2^k.
    const float* data (int c, int mip = 0) const noexcept { return ch[mip][numChannels > 1 ? c : 0].data() + kPad; }

    // The copy to read when stepping `rate` source frames per output sample, so that upward
    // transposition does not alias.
    int mipForRate (double rate) const noexcept
    {
        int k = 0;
        while (k < numMips - 1 && rate > 1.1) { rate *= 0.5; ++k; }
        return k;
    }

    static std::shared_ptr<SampleData> create (std::string name, std::string source, double sampleRate,
                                               const float* left, const float* right, int numFrames);
};

using SamplePtr = std::shared_ptr<const SampleData>;

// =============================================================================================
// How a stack of unison voices is spread: pitch ratio, gain and pan position per voice.
// =============================================================================================
struct UnisonLayout
{
    int   count = 1;
    float ratio[kMaxUnison], gain[kMaxUnison], panPos[kMaxUnison];

    UnisonLayout() noexcept { compute (1, 0.0f, 0.0f); }
    void compute (int voices, float detune, float blend) noexcept;
};

// =============================================================================================
class WavetableOsc
{
public:
    struct Settings
    {
        const Wavetable* table = nullptr;
        float freq = 440.0f;                // Hz
        float pos = 0.0f;                   // table position 0..1
        int   warpMode = WarpMode::None;
        float warp = 0.0f;
        int   xmodMode = XmodMode::Off;
        float xmod = 0.0f;
        const float* xmodSignal = nullptr;  // modulator, numSamples long
        bool  selfMod = false;              // modulator is this oscillator (feedback)
        int   voices = 1;
        float detune = 0.0f, blend = 0.7f, width = 1.0f;
        float level = 1.0f, pan = 0.0f;
    };

    void prepare (float engineRate) noexcept;
    void noteOn (float startPhase, float randomAmount, uint32_t seed) noexcept;

    // Overwrites outL / outR (level and pan applied) and raw (mono, before level and pan).
    void render (float* outL, float* outR, float* raw, int numSamples, const Settings& s) noexcept;

    float displayPhase() const noexcept { return (float) phase[0] * (1.0f / 4294967296.0f); }

    // One point of the waveform as the oscillator would play it, warp included. For displays.
    static float preview (const Wavetable& table, float pos, int warpMode, float warp, float phase01) noexcept;

private:
    float sr = 48000.0f, invSr = 1.0f / 48000.0f, limit = 0.5f;
    bool  fresh = true;
    uint32_t phase[kMaxUnison] {}, inc[kMaxUnison] {};
    float gL[kMaxUnison] {}, gR[kMaxUnison] {};
    float fb1[kMaxUnison] {}, fb2[kMaxUnison] {};
    float posPrev = 0.0f, warpPrev = 0.0f, xmodPrev = 0.0f;
    UnisonLayout layout;
    int   layoutVoices = -1;
    float layoutDetune = -1.0f, layoutBlend = -1.0f;
    Rng   rng;
};

// =============================================================================================
class SampleOsc
{
public:
    struct Settings
    {
        const SampleData* sample = nullptr;
        float ratio = 1.0f;                 // playback pitch ratio (1 = original pitch)
        float start = 0.0f;                 // 0..1, used at note-on
        int   loopMode = LoopMode::Forward;
        float loopStart = 0.0f, loopEnd = 1.0f, xfade = 0.0f;
        bool  reverse = false;
        int   voices = 1;
        float detune = 0.0f, blend = 0.7f, width = 1.0f;
        float level = 1.0f, pan = 0.0f;
    };

    void prepare (float engineRate) noexcept { sr = engineRate; }
    void noteOn (uint32_t seed) noexcept;
    void render (float* outL, float* outR, float* raw, int numSamples, const Settings& s) noexcept;
    float displayPosition() const noexcept { return shownPos; }

private:
    float sr = 48000.0f;
    bool  fresh = true;
    double pos[kMaxUnison] {};
    float  dir[kMaxUnison] {};
    bool   done[kMaxUnison] {};
    float gL[kMaxUnison] {}, gR[kMaxUnison] {};
    float shownPos = 0.0f;
    UnisonLayout layout;
    int   layoutVoices = -1;
    float layoutDetune = -1.0f, layoutBlend = -1.0f;
    Rng   rng;
};

// =============================================================================================
class GranularOsc
{
public:
    static constexpr int kMaxGrains = 48;

    struct Settings
    {
        const SampleData* sample = nullptr;
        float ratio = 1.0f;                 // pitch ratio
        float position = 0.0f;              // 0..1
        float size = 0.12f;                 // seconds
        float density = 25.0f;              // grains per second
        float spray = 0.1f, pitchRand = 0.0f, speed = 0.0f, shape = 0.5f, width = 0.5f, reverse = 0.0f;
        float detune = 0.0f;
        float level = 1.0f, pan = 0.0f;
    };

    void prepare (float engineRate) noexcept { sr = engineRate; }
    void noteOn (uint32_t seed) noexcept;
    void render (float* outL, float* outR, float* raw, int numSamples, const Settings& s) noexcept;
    float displayPosition() const noexcept { return shownPos; }

private:
    struct Grain
    {
        bool   active = false;
        double pos = 0.0, rate = 1.0, scale = 1.0;
        int    age = 0, length = 1, mip = 0;
        float  peak = 0.5f, gL = 0.0f, gR = 0.0f, gM = 0.0f;
    };

    float sr = 48000.0f;
    Grain grains[kMaxGrains];
    float untilNext = 0.0f;
    float scan = 0.0f;
    float levelPrev = 0.0f;
    float shownPos = 0.0f;
    bool  fresh = true;
    Rng   rng;
};

// =============================================================================================
class SubOsc
{
public:
    void prepare (float engineRate) noexcept { invSr = 1.0f / engineRate; }
    void noteOn() noexcept { phase = 0.0f; fresh = true; tri = 0.0f; }
    void render (float* outL, float* outR, float* raw, int numSamples, int shape, float freq, float level, float pan) noexcept;

private:
    float invSr = 1.0f / 48000.0f, phase = 0.0f, incPrev = 0.0f, gLPrev = 0.0f, gRPrev = 0.0f, tri = 0.0f;
    bool fresh = true;
};

// =============================================================================================
class NoiseOsc
{
public:
    void prepare (float engineRate) noexcept { sr = engineRate; }
    void noteOn (uint32_t seed) noexcept;
    void render (float* outL, float* outR, float* raw, int numSamples, int type, float level, float pan,
                 float color, float width) noexcept;

private:
    struct Channel
    {
        Rng rng;
        float pink[7] {}, brown = 0.0f, last = 0.0f, hold = 0.0f, crackle = 0.0f, lp = 0.0f, hpState = 0.0f;
        int holdCount = 0;
        float next (int type, float sr, float color) noexcept;
    };

    float sr = 48000.0f;
    Channel chan[2];
    float gLPrev = 0.0f, gRPrev = 0.0f;
    bool fresh = true;
};

} // namespace sol
