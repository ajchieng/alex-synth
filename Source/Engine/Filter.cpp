#include "Filter.h"

#include <complex>

namespace sol
{
namespace
{
constexpr float kVowels[5][3] = {
    { 730.0f, 1090.0f, 2440.0f },   // A
    { 530.0f, 1840.0f, 2480.0f },   // E
    { 270.0f, 2290.0f, 3010.0f },   // I
    { 570.0f,  840.0f, 2410.0f },   // O
    { 300.0f,  870.0f, 2240.0f } }; // U
constexpr float kFormantGain[3] = { 1.0f, -0.6f, 0.35f };   // alternating sign: neighbouring bands add up between their peaks
constexpr float kFormantMakeup = 3.0f;
constexpr float kStage2K     = 1.41421356f;     // Butterworth second section for the 24 dB types
constexpr float kStage2Band  = 1.68179283f;     // sqrt (2 * kStage2K)

inline float resToK (float res) noexcept            { return 2.0f * std::exp (-clamp01 (res) * 4.6051702f); }   // Q 0.5 .. 50
inline float cutoffToG (float hz, float sr) noexcept { return std::tan (kPiF * clamp (hz, 16.0f, sr * 0.45f) / sr); }

inline float saturate (float x, float gain, float comp, float blend) noexcept
{
    return x + (fastTanh (x * gain) * comp - x) * blend;
}

struct LadderMix { float u, y1, y2, y3, y4; };
inline LadderMix ladderMix (int type) noexcept
{
    switch (type)
    {
        case FilterType::LadderLP12: return { 0.0f, 0.0f, 1.0f, 0.0f, 0.0f };
        case FilterType::LadderBP12: return { 0.0f, 2.0f, -2.0f, 0.0f, 0.0f };
        case FilterType::LadderHP24: return { 1.0f, -4.0f, 6.0f, -4.0f, 1.0f };
        default:                     return { 0.0f, 0.0f, 0.0f, 0.0f, 1.0f };
    }
}

inline void formantFreqs (float morph, float shift, float out[3]) noexcept
{
    const float pos = clamp01 (morph) * 4.0f;
    const int i = std::min ((int) pos, 3);
    const float f = pos - (float) i;
    for (int j = 0; j < 3; ++j)
        out[j] = (kVowels[i][j] + (kVowels[i + 1][j] - kVowels[i][j]) * f) * shift;
}
} // namespace

// ---------------------------------------------------------------------------------------------
void MultiFilter::prepare (float sampleRate, float* combL, float* combR, int combSize) noexcept
{
    sr = sampleRate;
    comb[0] = combL;
    comb[1] = combR;
    combMask = (combL != nullptr && combR != nullptr && combSize > 0) ? combSize - 1 : 0;
    combDirty = true;
    reset();
    lastType = -1;
}

void MultiFilter::reset() noexcept
{
    for (int c = 0; c < 2; ++c)
    {
        for (int s = 0; s < 3; ++s) { ic1[c][s] = 0.0f; ic2[c][s] = 0.0f; }
        for (int s = 0; s < 4; ++s) lad[c][s] = 0.0f;
        for (int s = 0; s < 6; ++s) apz[c][s] = 0.0f;
        apLast[c] = 0.0f;
        combLp[c] = 0.0f;
        if (combDirty && comb[c] != nullptr && combMask > 0)
            std::memset (comb[c], 0, sizeof (float) * (size_t) (combMask + 1));
    }
    combDirty = false;
    combPos = 0;
    fresh = true;
}

void MultiFilter::computeCoefs (const Settings& s, Coefs& c) const noexcept
{
    const float res = clamp01 (s.res), morph = clamp01 (s.morph), drive = clamp01 (s.drive);

    c.g = cutoffToG (s.cutoff, sr);
    c.k = resToK (res);
    c.driveGain  = 1.0f + drive * 15.0f;
    c.driveBlend = std::min (1.0f, drive * 8.0f);
    c.driveComp  = std::pow (c.driveGain, -0.3f);
    c.mixL = 1.0f; c.mixB = 0.0f; c.mixH = 0.0f;

    switch (s.type)
    {
        case FilterType::LP12: case FilterType::LP24: break;
        case FilterType::HP12: case FilterType::HP24: c.mixL = 0.0f; c.mixH = 1.0f; break;
        case FilterType::BP12: case FilterType::BP24: c.mixL = 0.0f; c.mixB = 1.0f; break;
        case FilterType::Notch: c.mixH = 1.0f; break;
        case FilterType::Peak:
            c.mixH = 1.0f;
            c.mixB = -(std::pow (10.0f, 18.0f * (1.0f - 2.0f * morph) / 20.0f));   // negative marks "bell" mixing
            break;
        case FilterType::Morph12: case FilterType::Morph24:
            c.mixL = std::max (0.0f, 1.0f - 2.0f * morph);
            c.mixH = std::max (0.0f, 2.0f * morph - 1.0f);
            c.mixB = 1.0f - std::abs (2.0f * morph - 1.0f);
            break;

        case FilterType::LadderLP12: case FilterType::LadderLP24: case FilterType::LadderBP12: case FilterType::LadderHP24:
            c.k = 4.1f * res;
            c.driveGain = 0.45f + drive * 2.5f;
            break;

        case FilterType::CombPlus: case FilterType::CombMinus:
            c.delay = clamp (sr / clamp (s.cutoff, 18.0f, sr * 0.45f), 4.0f, (float) std::max (8, combMask - 4));
            c.fb = res * 0.99f;
            c.damp = 1.0f - 0.92f * std::sqrt (morph);
            break;

        case FilterType::Formant:
        {
            float f[3];
            formantFreqs (morph, clamp (s.cutoff, 100.0f, 8000.0f) / 1000.0f, f);
            for (int j = 0; j < 3; ++j) c.fg[j] = cutoffToG (f[j], sr);
            c.k = 1.0f / (2.0f + res * 14.0f);
            break;
        }

        case FilterType::Phaser:
            for (int j = 0; j < 6; ++j)
            {
                const float gj = cutoffToG (s.cutoff * std::exp2 (((float) j - 2.5f) / 2.5f * morph * 1.5f), sr);
                c.ap[j] = (gj - 1.0f) / (gj + 1.0f);
            }
            c.fb = res * 0.92f;
            break;

        default: break;
    }
}

// ---------------------------------------------------------------------------------------------
void MultiFilter::process (float* l, float* r, int n, const Settings& s) noexcept
{
    if (n <= 0)
        return;

    if (s.type != lastType)
    {
        reset();
        lastType = s.type;
    }

    Coefs cur;
    computeCoefs (s, cur);
    if (fresh) { prev = cur; fresh = false; }

    switch (s.type)
    {
        case FilterType::LP12: case FilterType::HP12: case FilterType::BP12: case FilterType::Notch:
        case FilterType::Peak: case FilterType::Morph12:
            processSvf (l, r, n, prev, cur, false); break;
        case FilterType::LP24: case FilterType::HP24: case FilterType::BP24: case FilterType::Morph24:
            processSvf (l, r, n, prev, cur, true); break;
        case FilterType::LadderLP12: case FilterType::LadderLP24: case FilterType::LadderBP12: case FilterType::LadderHP24:
            processLadder (l, r, n, prev, cur, s.type); break;
        case FilterType::CombPlus:  processComb (l, r, n, prev, cur, 1.0f); break;
        case FilterType::CombMinus: processComb (l, r, n, prev, cur, -1.0f); break;
        case FilterType::Formant:   processFormant (l, r, n, prev, cur); break;
        case FilterType::Phaser:    processPhaser (l, r, n, prev, cur); break;
        default: break;
    }

    prev = cur;
}

void MultiFilter::processSvf (float* l, float* r, int n, const Coefs& a, const Coefs& b, bool twoStage) noexcept
{
    const float inv = 1.0f / (float) n;
    float g = a.g, k = a.k, mL = a.mixL, mB = a.mixB, mH = a.mixH, dgain = a.driveGain, dblend = a.driveBlend, dcomp = a.driveComp;
    const float dG = (b.g - a.g) * inv, dK = (b.k - a.k) * inv, dL = (b.mixL - a.mixL) * inv, dB = (b.mixB - a.mixB) * inv,
                dH = (b.mixH - a.mixH) * inv, dDg = (b.driveGain - a.driveGain) * inv, dDb = (b.driveBlend - a.driveBlend) * inv,
                dDc = (b.driveComp - a.driveComp) * inv;
    const bool driven = a.driveBlend > 0.0f || b.driveBlend > 0.0f;
    float* io[2] = { l, r };

    for (int i = 0; i < n; ++i)
    {
        g += dG; k += dK; mL += dL; mB += dB; mH += dH;
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        // Band weight: a positive value is a band-pass share (scaled so resonance lifts the peak
        // gently); a negative value is the bell gain of the peak type.
        const float band1 = mB >= 0.0f ? mB * std::sqrt (2.0f * k) : -mB * k;
        float b1 = 0.0f, b2 = 0.0f, b3 = 0.0f;
        if (twoStage) { b1 = 1.0f / (1.0f + g * (g + kStage2K)); b2 = g * b1; b3 = g * b2; }
        if (driven) { dgain += dDg; dblend += dDb; dcomp += dDc; }

        for (int c = 0; c < 2; ++c)
        {
            float x = io[c][i];
            if (driven) x = saturate (x, dgain, dcomp, dblend);

            float v3 = x - ic2[c][0];
            float v1 = a1 * ic1[c][0] + a2 * v3;
            float v2 = ic2[c][0] + a2 * ic1[c][0] + a3 * v3;
            ic1[c][0] = 2.0f * v1 - ic1[c][0];
            ic2[c][0] = 2.0f * v2 - ic2[c][0];
            float y = mL * v2 + band1 * v1 + mH * (x - k * v1 - v2);

            if (twoStage)
            {
                v3 = y - ic2[c][1];
                v1 = b1 * ic1[c][1] + b2 * v3;
                v2 = ic2[c][1] + b2 * ic1[c][1] + b3 * v3;
                ic1[c][1] = 2.0f * v1 - ic1[c][1];
                ic2[c][1] = 2.0f * v2 - ic2[c][1];
                y = mL * v2 + mB * kStage2Band * v1 + mH * (y - kStage2K * v1 - v2);
            }
            io[c][i] = y;
        }
    }
}

void MultiFilter::processLadder (float* l, float* r, int n, const Coefs& a, const Coefs& b, int type) noexcept
{
    const float inv = 1.0f / (float) n;
    float g = a.g, k = a.k, sat = a.driveGain;
    const float dG = (b.g - a.g) * inv, dK = (b.k - a.k) * inv, dS = (b.driveGain - a.driveGain) * inv;
    const LadderMix m = ladderMix (type);
    float* io[2] = { l, r };

    for (int i = 0; i < n; ++i)
    {
        g += dG; k += dK; sat += dS;
        const float G = g / (1.0f + g), G2 = G * G, G3 = G2 * G, G4 = G2 * G2;
        const float oneMinusG = 1.0f - G;
        const float den = 1.0f / (1.0f + k * G4);
        const float comp = 1.0f + 0.5f * k;
        const float invSat = 1.0f / sat;

        for (int c = 0; c < 2; ++c)
        {
            float* z = lad[c];
            const float x = io[c][i] * comp;
            const float S = oneMinusG * (G3 * z[0] + G2 * z[1] + G * z[2] + z[3]);
            float u = (x - k * S) * den;
            u = fastTanh (u * sat) * invSat;

            float v = (u - z[0]) * G;  const float y1 = v + z[0]; z[0] = y1 + v;
            v = (y1 - z[1]) * G;       const float y2 = v + z[1]; z[1] = y2 + v;
            v = (y2 - z[2]) * G;       const float y3 = v + z[2]; z[2] = y3 + v;
            v = (y3 - z[3]) * G;       const float y4 = v + z[3]; z[3] = y4 + v;

            io[c][i] = m.u * u + m.y1 * y1 + m.y2 * y2 + m.y3 * y3 + m.y4 * y4;
        }
    }
}

void MultiFilter::processComb (float* l, float* r, int n, const Coefs& a, const Coefs& b, float sign) noexcept
{
    if (comb[0] == nullptr || comb[1] == nullptr || combMask <= 0)
        return;

    combDirty = true;
    const float inv = 1.0f / (float) n;
    float d = a.delay, fb = a.fb, damp = a.damp;
    const float dD = (b.delay - a.delay) * inv, dF = (b.fb - a.fb) * inv, dP = (b.damp - a.damp) * inv;
    const int mask = combMask;
    const float size = (float) (mask + 1);
    int pos = combPos;
    float* io[2] = { l, r };

    for (int i = 0; i < n; ++i)
    {
        d += dD; fb += dF; damp += dP;
        const float rd = (float) pos - d + size;
        const int ri = (int) rd;
        const float fr = rd - (float) ri;
        const float norm = std::sqrt (std::max (0.0f, 1.0f - fb));

        for (int c = 0; c < 2; ++c)
        {
            float* buf = comb[c];
            const float taps[4] = { buf[(ri - 1) & mask], buf[ri & mask], buf[(ri + 1) & mask], buf[(ri + 2) & mask] };
            const float y = hermite (taps + 1, fr);
            combLp[c] += (y - combLp[c]) * damp;
            const float v = io[c][i] + sign * fb * combLp[c];
            buf[pos] = v;
            io[c][i] = v * norm;
        }
        pos = (pos + 1) & mask;
    }
    combPos = pos;
}

void MultiFilter::processFormant (float* l, float* r, int n, const Coefs& a, const Coefs& b) noexcept
{
    const float inv = 1.0f / (float) n;
    float k = a.k, dgain = a.driveGain, dblend = a.driveBlend, dcomp = a.driveComp;
    const float dK = (b.k - a.k) * inv, dDg = (b.driveGain - a.driveGain) * inv, dDb = (b.driveBlend - a.driveBlend) * inv,
                dDc = (b.driveComp - a.driveComp) * inv;
    float g[3], dG[3];
    for (int j = 0; j < 3; ++j) { g[j] = a.fg[j]; dG[j] = (b.fg[j] - a.fg[j]) * inv; }
    const bool driven = a.driveBlend > 0.0f || b.driveBlend > 0.0f;
    float* io[2] = { l, r };

    for (int i = 0; i < n; ++i)
    {
        k += dK;
        if (driven) { dgain += dDg; dblend += dDb; dcomp += dDc; }
        float a1[3], a2[3], a3[3];
        for (int j = 0; j < 3; ++j)
        {
            g[j] += dG[j];
            a1[j] = 1.0f / (1.0f + g[j] * (g[j] + k)); a2[j] = g[j] * a1[j]; a3[j] = g[j] * a2[j];
        }

        for (int c = 0; c < 2; ++c)
        {
            float x = io[c][i];
            if (driven) x = saturate (x, dgain, dcomp, dblend);
            float y = 0.0f;
            for (int j = 0; j < 3; ++j)
            {
                const float v3 = x - ic2[c][j];
                const float v1 = a1[j] * ic1[c][j] + a2[j] * v3;
                const float v2 = ic2[c][j] + a2[j] * ic1[c][j] + a3[j] * v3;
                ic1[c][j] = 2.0f * v1 - ic1[c][j];
                ic2[c][j] = 2.0f * v2 - ic2[c][j];
                y += kFormantGain[j] * k * v1;
            }
            io[c][i] = y * kFormantMakeup;
        }
    }
}

void MultiFilter::processPhaser (float* l, float* r, int n, const Coefs& a, const Coefs& b) noexcept
{
    const float inv = 1.0f / (float) n;
    float ap[6], dA[6];
    for (int j = 0; j < 6; ++j) { ap[j] = a.ap[j]; dA[j] = (b.ap[j] - a.ap[j]) * inv; }
    float fb = a.fb;
    const float dF = (b.fb - a.fb) * inv;
    float* io[2] = { l, r };

    for (int i = 0; i < n; ++i)
    {
        fb += dF;
        for (int j = 0; j < 6; ++j) ap[j] += dA[j];

        for (int c = 0; c < 2; ++c)
        {
            const float in = io[c][i];
            float y = in + fb * apLast[c];
            for (int j = 0; j < 6; ++j)
            {
                const float o = ap[j] * y + apz[c][j];
                apz[c][j] = y - ap[j] * o;
                y = o;
            }
            apLast[c] = y;
            io[c][i] = 0.5f * (1.0f - 0.4f * fb) * (in + (1.0f + fb) * y);
        }
    }
}

// ---------------------------------------------------------------------------------------------
float MultiFilter::magnitude (const Settings& s, float freqHz, float sampleRate) noexcept
{
    using C = std::complex<float>;
    const float res = clamp01 (s.res), morph = clamp01 (s.morph);
    const float f = clamp (freqHz, 1.0f, sampleRate * 0.499f);
    const float gc = cutoffToG (s.cutoff, sampleRate);
    const float wt = std::tan (kPiF * f / sampleRate);
    const C sj (0.0f, wt / gc);
    const float k = resToK (res);
    const float omega = kTwoPiF * f / sampleRate;
    const C zInv = std::polar (1.0f, -omega);

    auto svf = [] (C sv, float kk, float mL, float mB, float mH) { return (mL + mB * sv + mH * sv * sv) / (sv * sv + kk * sv + 1.0f); };
    const float bs = std::sqrt (2.0f * k);

    switch (s.type)
    {
        case FilterType::LP12:  return std::abs (svf (sj, k, 1, 0, 0));
        case FilterType::LP24:  return std::abs (svf (sj, k, 1, 0, 0) * svf (sj, kStage2K, 1, 0, 0));
        case FilterType::HP12:  return std::abs (svf (sj, k, 0, 0, 1));
        case FilterType::HP24:  return std::abs (svf (sj, k, 0, 0, 1) * svf (sj, kStage2K, 0, 0, 1));
        case FilterType::BP12:  return std::abs (svf (sj, k, 0, bs, 0));
        case FilterType::BP24:  return std::abs (svf (sj, k, 0, bs, 0) * svf (sj, kStage2K, 0, kStage2Band, 0));
        case FilterType::Notch: return std::abs (svf (sj, k, 1, 0, 1));
        case FilterType::Peak:
        {
            const float gain = std::pow (10.0f, 18.0f * (1.0f - 2.0f * morph) / 20.0f);
            return std::abs (svf (sj, k, 1, gain * k, 1));
        }
        case FilterType::Morph12: case FilterType::Morph24:
        {
            const float mL = std::max (0.0f, 1.0f - 2.0f * morph), mH = std::max (0.0f, 2.0f * morph - 1.0f);
            const float mB = 1.0f - std::abs (2.0f * morph - 1.0f);
            C h = svf (sj, k, mL, mB * bs, mH);
            if (s.type == FilterType::Morph24) h *= svf (sj, kStage2K, mL, mB * kStage2Band, mH);
            return std::abs (h);
        }

        case FilterType::LadderLP12: case FilterType::LadderLP24: case FilterType::LadderBP12: case FilterType::LadderHP24:
        {
            const float kk = 4.1f * res;
            const C L = 1.0f / (1.0f + sj);
            const C L2 = L * L, L4 = L2 * L2;
            const C u = (1.0f + 0.5f * kk) / (1.0f + kk * L4);
            const LadderMix m = ladderMix (s.type);
            return std::abs (u * (m.u + m.y1 * L + m.y2 * L2 + m.y3 * L2 * L + m.y4 * L4));
        }

        case FilterType::CombPlus: case FilterType::CombMinus:
        {
            const float delay = sampleRate / clamp (s.cutoff, 18.0f, sampleRate * 0.45f);
            const float fb = res * 0.99f, damp = 1.0f - 0.92f * std::sqrt (morph);
            const C lp = damp / (1.0f - (1.0f - damp) * zInv);
            const C zd = std::polar (1.0f, -omega * delay);
            const float sign = s.type == FilterType::CombPlus ? 1.0f : -1.0f;
            return std::abs (std::sqrt (std::max (0.0f, 1.0f - fb)) / (1.0f - sign * fb * lp * zd));
        }

        case FilterType::Formant:
        {
            float fr[3];
            formantFreqs (morph, clamp (s.cutoff, 100.0f, 8000.0f) / 1000.0f, fr);
            const float kk = 1.0f / (2.0f + res * 14.0f);
            C sum (0.0f, 0.0f);
            for (int j = 0; j < 3; ++j)
            {
                const C sv (0.0f, wt / cutoffToG (fr[j], sampleRate));
                sum += kFormantGain[j] * kk * sv / (sv * sv + kk * sv + 1.0f);
            }
            return std::abs (sum) * kFormantMakeup;
        }

        case FilterType::Phaser:
        {
            C apAll (1.0f, 0.0f);
            for (int j = 0; j < 6; ++j)
            {
                const float gj = cutoffToG (s.cutoff * std::exp2 (((float) j - 2.5f) / 2.5f * morph * 1.5f), sampleRate);
                const float aj = (gj - 1.0f) / (gj + 1.0f);
                apAll *= (aj + zInv) / (1.0f + aj * zInv);
            }
            const float fb = res * 0.92f;
            return std::abs (0.5f * (1.0f - 0.4f * fb) * (1.0f + (1.0f + fb) * apAll / (1.0f - fb * apAll * zInv)));
        }

        default: break;
    }
    return 1.0f;
}

} // namespace sol
