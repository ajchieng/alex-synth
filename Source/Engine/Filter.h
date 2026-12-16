// Soliton engine - the multi-mode stereo filter used per voice and in the effects rack.
//   - zero-delay-feedback state-variable filters (12 / 24 dB, morphing)
//   - a non-linear transistor-ladder model with pole mixing
//   - comb, vowel-formant and phaser types
// All coefficients are interpolated per sample, so fast cutoff modulation stays smooth.
#pragma once

#include "Params.h"

namespace sol
{

class MultiFilter
{
public:
    struct Settings
    {
        int   type   = FilterType::LP24;
        float cutoff = 2000.0f;     // Hz
        float res    = 0.0f;        // 0..1
        float drive  = 0.0f;        // 0..1
        float morph  = 0.0f;        // 0..1, meaning depends on the type
    };

    // Number of samples of delay memory each channel needs for the comb types.
    static int combBufferSize (float sampleRate) noexcept
    {
        int n = 64;
        while ((float) n < sampleRate / 18.0f + 8.0f) n <<= 1;
        return n;
    }

    // combL / combR must point at combBufferSize() floats each and outlive the filter.
    void prepare (float sampleRate, float* combL, float* combR, int combSize) noexcept;
    void reset() noexcept;
    void process (float* left, float* right, int numSamples, const Settings& settings) noexcept;

    // Linear magnitude response at freqHz, for the filter display.
    static float magnitude (const Settings& settings, float freqHz, float sampleRate) noexcept;

    static bool usesMorph (int type) noexcept
    {
        return type == FilterType::Morph12 || type == FilterType::Morph24 || type == FilterType::CombPlus
            || type == FilterType::CombMinus || type == FilterType::Formant || type == FilterType::Phaser
            || type == FilterType::Peak;
    }

private:
    struct Coefs
    {
        float g = 0.1f, k = 1.0f, driveGain = 1.0f, driveBlend = 0.0f, driveComp = 1.0f;
        float mixL = 1.0f, mixB = 0.0f, mixH = 0.0f;
        float delay = 100.0f, fb = 0.0f, damp = 1.0f;
        float fg[3] = { 0.1f, 0.2f, 0.3f };       // formant section g
        float ap[6] = {};                         // phaser all-pass coefficients
    };

    void computeCoefs (const Settings& s, Coefs& c) const noexcept;
    void processSvf (float* l, float* r, int n, const Coefs& a, const Coefs& b, bool twoStage) noexcept;
    void processLadder (float* l, float* r, int n, const Coefs& a, const Coefs& b, int type) noexcept;
    void processComb (float* l, float* r, int n, const Coefs& a, const Coefs& b, float sign) noexcept;
    void processFormant (float* l, float* r, int n, const Coefs& a, const Coefs& b) noexcept;
    void processPhaser (float* l, float* r, int n, const Coefs& a, const Coefs& b) noexcept;

    float sr = 48000.0f;
    int   lastType = -1;
    bool  fresh = true;
    Coefs prev;

    float ic1[2][3] {}, ic2[2][3] {};     // state-variable integrators: [channel][section]
    float lad[2][4] {};                   // ladder stages
    float apz[2][6] {}, apLast[2] {};     // phaser
    float* comb[2] = { nullptr, nullptr };
    int   combMask = 0, combPos = 0;
    float combLp[2] {};
    bool  combDirty = true;               // the comb memory holds audio and must be cleared on reset
};

} // namespace sol
