// Soliton engine - effects rack implementation.
#include "Effects.h"

namespace sol
{

namespace
{
    // sin (2 pi p) for p in [0, 1). Parabolic approximation, error below 0.1 %.
    inline float sin01 (float p) noexcept
    {
        const float t = 2.0f * p - 1.0f;
        const float y = 4.0f * t * (1.0f - std::abs (t));
        return -(0.225f * (y * std::abs (y) - y) + y);
    }

    inline float wrap01 (float p) noexcept { return p - std::floor (p); }

    // One-pole low-pass coefficient for a corner frequency.
    inline float onePoleCoef (float freq, float sr) noexcept
    {
        return 1.0f - std::exp (-kTwoPiF * clamp (freq, 1.0f, sr * 0.49f) / sr);
    }

    // Per-sample multiplier that decays by 1/e in `seconds`.
    inline float timeCoef (float seconds, float sr) noexcept
    {
        return std::exp (-1.0f / (std::max (seconds, 1.0e-5f) * sr));
    }

    inline void equalPowerMix (float mix, float& dry, float& wet) noexcept
    {
        const float a = clamp01 (mix) * (kPiF * 0.5f);
        dry = std::cos (a);
        wet = std::sin (a);
    }
}

// ---------------------------------------------------------------------------------------------
// Biquad (RBJ cookbook)
// ---------------------------------------------------------------------------------------------
void Biquad::setLowpass (float freq, float q, float sr) noexcept
{
    const float w = kTwoPiF * clamp (freq, 10.0f, sr * 0.49f) / sr;
    const float cs = std::cos (w), alpha = std::sin (w) / (2.0f * q);
    const float a0 = 1.0f / (1.0f + alpha);
    b0 = (1.0f - cs) * 0.5f * a0; b1 = (1.0f - cs) * a0; b2 = b0;
    a1 = -2.0f * cs * a0; a2 = (1.0f - alpha) * a0;
}

void Biquad::setHighpass (float freq, float q, float sr) noexcept
{
    const float w = kTwoPiF * clamp (freq, 10.0f, sr * 0.49f) / sr;
    const float cs = std::cos (w), alpha = std::sin (w) / (2.0f * q);
    const float a0 = 1.0f / (1.0f + alpha);
    b0 = (1.0f + cs) * 0.5f * a0; b1 = -(1.0f + cs) * a0; b2 = b0;
    a1 = -2.0f * cs * a0; a2 = (1.0f - alpha) * a0;
}

void Biquad::setPeak (float freq, float q, float gainDb, float sr) noexcept
{
    const float A = std::pow (10.0f, gainDb / 40.0f);
    const float w = kTwoPiF * clamp (freq, 10.0f, sr * 0.49f) / sr;
    const float cs = std::cos (w), alpha = std::sin (w) / (2.0f * std::max (q, 0.05f));
    const float a0 = 1.0f / (1.0f + alpha / A);
    b0 = (1.0f + alpha * A) * a0; b1 = -2.0f * cs * a0; b2 = (1.0f - alpha * A) * a0;
    a1 = b1; a2 = (1.0f - alpha / A) * a0;
}

void Biquad::setLowShelf (float freq, float gainDb, float sr) noexcept
{
    const float A = std::pow (10.0f, gainDb / 40.0f);
    const float w = kTwoPiF * clamp (freq, 10.0f, sr * 0.49f) / sr;
    const float cs = std::cos (w), sn = std::sin (w);
    const float beta = 2.0f * std::sqrt (A) * (sn * 0.70710678f);
    const float a0 = 1.0f / ((A + 1.0f) + (A - 1.0f) * cs + beta);
    b0 = A * ((A + 1.0f) - (A - 1.0f) * cs + beta) * a0;
    b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cs) * a0;
    b2 = A * ((A + 1.0f) - (A - 1.0f) * cs - beta) * a0;
    a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cs) * a0;
    a2 = ((A + 1.0f) + (A - 1.0f) * cs - beta) * a0;
}

void Biquad::setHighShelf (float freq, float gainDb, float sr) noexcept
{
    const float A = std::pow (10.0f, gainDb / 40.0f);
    const float w = kTwoPiF * clamp (freq, 10.0f, sr * 0.49f) / sr;
    const float cs = std::cos (w), sn = std::sin (w);
    const float beta = 2.0f * std::sqrt (A) * (sn * 0.70710678f);
    const float a0 = 1.0f / ((A + 1.0f) - (A - 1.0f) * cs + beta);
    b0 = A * ((A + 1.0f) + (A - 1.0f) * cs + beta) * a0;
    b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cs) * a0;
    b2 = A * ((A + 1.0f) + (A - 1.0f) * cs - beta) * a0;
    a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cs) * a0;
    a2 = ((A + 1.0f) - (A - 1.0f) * cs - beta) * a0;
}

// ---------------------------------------------------------------------------------------------
// Distortion - nine shapers. The analogue-style ones run 2x oversampled; the dry signal is mixed
// in at the oversampled rate so dry and wet stay phase-aligned at any mix setting.
// ---------------------------------------------------------------------------------------------
void DistortionFx::prepare (float sampleRate) noexcept { sr = sampleRate; reset(); }

void DistortionFx::reset() noexcept
{
    for (int c = 0; c < 2; ++c)
    {
        up[c].reset(); down[c].reset();
        tone[c] = dcX[c] = dcY[c] = hold[c] = 0.0f;
    }
    holdPhase = 1.0f;
    fresh = true;
}

void DistortionFx::process (float* l, float* r, int n, const float* v) noexcept
{
    const int   type  = clampi ((int) std::lround (v[pid::DistType]), 0, DistType::Count - 1);
    const float drive = clamp01 (v[pid::DistDrive]);
    const float mix   = clamp01 (v[pid::DistMix]);
    const float toneP = clamp01 (v[pid::DistTone]);
    const bool  oversampled = type != DistType::Bitcrush && type != DistType::Downsample;
    const float rate = oversampled ? sr * 2.0f : sr;
    const int   m = oversampled ? n * 2 : n;

    static const float compExp[DistType::Count] = { 0.45f, 0.45f, 0.45f, 0.45f, 0.25f, 0.25f, 0.1f, 0.0f, 0.0f };
    static const float trim[DistType::Count]    = { 1.0f, 1.0f, 1.0f, 1.0f, 0.7f, 0.7f, 1.0f, 1.0f, 1.0f };
    const float pre = dbToGain (drive * (type == DistType::Rectify ? 24.0f : 36.0f));
    const float outGain = dbToGain (v[pid::DistLevel]) * std::pow (pre, -compExp[type])
                            * lerp (1.0f, trim[type], std::min (1.0f, drive * 4.0f));
    const float toneCoef = toneP > 0.995f ? 1.0f : onePoleCoef (400.0f * std::pow (50.0f, toneP), rate);
    const float dcCoef = 1.0f - 25.0f / rate;

    if (fresh) { mixPrev = mix; gainPrev = outGain; prePrev = pre; fresh = false; }
    const float inv = 1.0f / (float) m;
    const float mixStep = (mix - mixPrev) * inv, gainStep = (outGain - gainPrev) * inv, preStep = (pre - prePrev) * inv;

    const float crushQ = std::exp2 (15.0f - 13.0f * drive);                 // 16 bit .. 3 bit
    const float holdInc = std::exp2 (-7.0f * drive);                        // sample-rate reduction
    const float rect = std::min (1.0f, drive * 2.0f);

    float* ch[2] = { l, r };
    float w[kMaxChunk * 2];
    float holdPhaseEnd = holdPhase;

    for (int c = 0; c < 2; ++c)
    {
        float* x = ch[c];
        if (oversampled) { up[c].process (ch[c], os[c], n); x = os[c]; }

        float g = prePrev;
        switch (type)
        {
            case DistType::SoftClip:
                for (int i = 0; i < m; ++i) { w[i] = fastTanh (x[i] * g); g += preStep; }
                break;
            case DistType::HardClip:
                for (int i = 0; i < m; ++i) { w[i] = clamp (x[i] * g, -1.0f, 1.0f); g += preStep; }
                break;
            case DistType::Tube:
                for (int i = 0; i < m; ++i)
                {
                    const float s = x[i] * g; g += preStep;
                    w[i] = s > 0.0f ? 1.0f - std::exp (-s) : fastTanh (s);
                }
                break;
            case DistType::Tape:
                for (int i = 0; i < m; ++i)
                {
                    const float s = x[i] * g; g += preStep;
                    w[i] = s / std::sqrt (1.0f + s * s);
                }
                break;
            case DistType::Fold:
                for (int i = 0; i < m; ++i)
                {
                    float t = x[i] * g * 0.25f + 0.75f; g += preStep;
                    t -= std::floor (t);
                    w[i] = 4.0f * std::abs (t - 0.5f) - 1.0f;
                }
                break;
            case DistType::SineFold:
                for (int i = 0; i < m; ++i) { w[i] = std::sin (x[i] * g); g += preStep; }
                break;
            case DistType::Rectify:
                for (int i = 0; i < m; ++i)
                {
                    const float s = x[i] + rect * (std::abs (x[i]) - x[i]);
                    w[i] = fastTanh (s * g); g += preStep;
                }
                break;
            case DistType::Bitcrush:
                for (int i = 0; i < m; ++i) w[i] = std::floor (x[i] * crushQ + 0.5f) / crushQ;
                break;
            default: // Downsample
            {
                float ph = holdPhase, h = hold[c];
                for (int i = 0; i < m; ++i)
                {
                    ph += holdInc;
                    if (ph >= 1.0f) { ph -= 1.0f; h = x[i]; }
                    w[i] = h;
                }
                hold[c] = h;
                holdPhaseEnd = ph;
                break;
            }
        }

        float mx = mixPrev, og = gainPrev, tn = tone[c], x1 = dcX[c], y1 = dcY[c];
        for (int i = 0; i < m; ++i)
        {
            tn += toneCoef * (w[i] - tn);
            const float d = tn - x1 + dcCoef * y1;
            x1 = tn; y1 = d;
            x[i] += mx * (d * og - x[i]);
            mx += mixStep; og += gainStep;
        }
        tone[c] = tn; dcX[c] = x1; dcY[c] = y1;

        if (oversampled) down[c].process (os[c], ch[c], n);
    }

    holdPhase = holdPhaseEnd;
    mixPrev = mix; gainPrev = outGain; prePrev = pre;
}

// ---------------------------------------------------------------------------------------------
// Compressor - feed-forward, stereo-linked, soft knee, log-domain ballistics.
// ---------------------------------------------------------------------------------------------
void CompressorFx::process (float* l, float* r, int n, const float* v) noexcept
{
    const float thresh = v[pid::CompThresh];
    const float slope = 1.0f / std::max (1.0f, v[pid::CompRatio]) - 1.0f;
    const float atk = timeCoef (v[pid::CompAttack] * 0.001f, sr);
    const float rel = timeCoef (v[pid::CompRelease] * 0.001f, sr);
    const float makeup = v[pid::CompMakeup], mix = clamp01 (v[pid::CompMix]);
    constexpr float knee = 6.0f;

    float g = gr;
    for (int i = 0; i < n; ++i)
    {
        const float pk = std::max (std::abs (l[i]), std::abs (r[i]));
        const float over = gainToDb (pk) - thresh;
        float target = 0.0f;
        if (over > knee * 0.5f)        target = slope * over;
        else if (over > -knee * 0.5f)  { const float t = over + knee * 0.5f; target = slope * t * t / (2.0f * knee); }

        g = target + (g - target) * (target < g ? atk : rel);
        const float gain = 1.0f + mix * (std::exp ((g + makeup) * 0.115129255f) - 1.0f);
        l[i] *= gain; r[i] *= gain;
    }
    gr = g;
}

// ---------------------------------------------------------------------------------------------
// Multiband - three-band upward / downward compressor (the "OTT" sound).
// Linkwitz-Riley crossovers at 120 Hz and 2.5 kHz; the low band is phase-compensated so the
// bands sum back to an all-pass when no gain is applied.
// ---------------------------------------------------------------------------------------------
void MultibandFx::prepare (float sampleRate) noexcept
{
    sr = sampleRate;
    constexpr float f1 = 120.0f, f2 = 2500.0f, q = 0.70710678f;
    for (int c = 0; c < 2; ++c)
        for (int s = 0; s < 2; ++s)
        {
            lp1[c][s].setLowpass (f1, q, sr);  hp1[c][s].setHighpass (f1, q, sr);
            lp2[c][s].setLowpass (f2, q, sr);  hp2[c][s].setHighpass (f2, q, sr);
            apLp[c][s].setLowpass (f2, q, sr); apHp[c][s].setHighpass (f2, q, sr);
        }
    reset();
}

void MultibandFx::reset() noexcept
{
    for (int c = 0; c < 2; ++c)
        for (int s = 0; s < 2; ++s)
        {
            lp1[c][s].reset(); hp1[c][s].reset(); lp2[c][s].reset(); hp2[c][s].reset();
            apLp[c][s].reset(); apHp[c][s].reset();
        }
    for (int b = 0; b < 3; ++b) { env[b] = 0.0f; gain[b] = 1.0f; }
}

void MultibandFx::process (float* l, float* r, int n, const float* v) noexcept
{
    const float depth = clamp01 (v[pid::MbDepth]);
    const float upAmt = clamp01 (v[pid::MbUp]), downAmt = clamp01 (v[pid::MbDown]);
    const float timeScale = 0.1f * std::pow (100.0f, clamp01 (v[pid::MbTime]));
    const float bandDb[3] = { v[pid::MbLow], v[pid::MbMid], v[pid::MbHigh] };
    const float outGain = dbToGain (v[pid::MbOut]);

    static const float atkMs[3] = { 12.0f, 16.0f, 6.0f }, relMs[3] = { 140.0f, 200.0f, 100.0f };
    float atk[3], rel[3];
    for (int b = 0; b < 3; ++b)
    {
        atk[b] = timeCoef (atkMs[b] * 0.001f * timeScale, sr);
        rel[b] = timeCoef (relMs[b] * 0.001f * timeScale, sr);
    }

    constexpr float downThresh = -14.0f, downSlope = 1.0f / 6.0f - 1.0f;
    constexpr float upThresh = -32.0f, upSlope = 1.0f - 1.0f / 2.5f;
    constexpr int kSub = 16;

    float* ch[2] = { l, r };
    float band[3][2][kSub];

    for (int start = 0; start < n; start += kSub)
    {
        const int len = std::min (kSub, n - start);

        for (int c = 0; c < 2; ++c)
        {
            const float* x = ch[c] + start;
            for (int i = 0; i < len; ++i)
            {
                const float in = x[i];
                const float lo = lp1[c][1].tick (lp1[c][0].tick (in));
                const float hi = hp1[c][1].tick (hp1[c][0].tick (in));
                band[0][c][i] = apLp[c][1].tick (apLp[c][0].tick (lo)) + apHp[c][1].tick (apHp[c][0].tick (lo));
                band[1][c][i] = lp2[c][1].tick (lp2[c][0].tick (hi));
                band[2][c][i] = hp2[c][1].tick (hp2[c][0].tick (hi));
            }
        }

        float g0[3], gStep[3];
        for (int b = 0; b < 3; ++b)
        {
            float e = env[b];
            for (int i = 0; i < len; ++i)
            {
                const float p = std::max (std::abs (band[b][0][i]), std::abs (band[b][1][i]));
                e = p + (e - p) * (p > e ? atk[b] : rel[b]);
            }
            env[b] = e;

            const float level = gainToDb (e);
            float db = 0.0f;
            if (level > downThresh) db += (level - downThresh) * downSlope * downAmt;
            if (level < upThresh)
                db += std::min (30.0f, (upThresh - level) * upSlope) * upAmt * clamp01 ((level + 84.0f) / 24.0f);

            const float target = dbToGain (depth * db + bandDb[b]);
            g0[b] = gain[b];
            gStep[b] = (target - gain[b]) / (float) len;
            gain[b] = target;
        }

        for (int c = 0; c < 2; ++c)
        {
            float* x = ch[c] + start;
            float ga = g0[0], gb = g0[1], gc = g0[2];
            for (int i = 0; i < len; ++i)
            {
                ga += gStep[0]; gb += gStep[1]; gc += gStep[2];
                x[i] = (band[0][c][i] * ga + band[1][c][i] * gb + band[2][c][i] * gc) * outGain;
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Chorus - three modulated taps per channel.
// ---------------------------------------------------------------------------------------------
void ChorusFx::prepare (float sampleRate)
{
    sr = sampleRate;
    for (auto& d : line) d.resize ((int) (sr * 0.045f));
    reset();
}

void ChorusFx::reset() noexcept
{
    for (auto& d : line) d.clear();
    phase = 0.0f;
    fresh = true;
}

void ChorusFx::process (float* l, float* r, int n, const float* v) noexcept
{
    const float inc = v[pid::ChorusRate] / sr;
    float dryG, wetG;
    equalPowerMix (v[pid::ChorusMix], dryG, wetG);
    wetG *= 0.5f;
    const float fb = clamp (v[pid::ChorusFb], 0.0f, 0.9f);
    const float delayMs = clamp (v[pid::ChorusDelay], 1.0f, 30.0f);
    const float delay = delayMs * 0.001f * sr;
    const float depth = clamp01 (v[pid::ChorusDepth]) * std::min (delayMs * 0.9f, 6.0f) * 0.001f * sr;

    if (fresh) { delayPrev = delay; depthPrev = depth; fresh = false; }
    const float delayStep = (delay - delayPrev) / (float) n, depthStep = (depth - depthPrev) / (float) n;

    float* ch[2] = { l, r };
    float d = delayPrev, dep = depthPrev, ph = phase;

    for (int i = 0; i < n; ++i)
    {
        d += delayStep; dep += depthStep;
        for (int c = 0; c < 2; ++c)
        {
            const float in = ch[c][i];
            const float base = ph + 0.25f * (float) c;
            const float t0 = line[c].readCubic (d + dep * sin01 (wrap01 (base)));
            const float t1 = line[c].readCubic (d + dep * sin01 (wrap01 (base + 0.3333333f)));
            const float t2 = line[c].readCubic (d + dep * sin01 (wrap01 (base + 0.6666667f)));
            line[c].write (in + fb * t0);
            ch[c][i] = in * dryG + (t0 + t1 + t2) * wetG;
        }
        ph += inc;
        if (ph >= 1.0f) ph -= 1.0f;
    }

    phase = ph; delayPrev = delay; depthPrev = depth;
}

// ---------------------------------------------------------------------------------------------
// Flanger - one short swept delay per channel with bipolar feedback.
// ---------------------------------------------------------------------------------------------
void FlangerFx::prepare (float sampleRate)
{
    sr = sampleRate;
    for (auto& d : line) d.resize ((int) (sr * 0.012f));
    reset();
}

void FlangerFx::reset() noexcept
{
    for (auto& d : line) d.clear();
    phase = 0.0f;
}

void FlangerFx::process (float* l, float* r, int n, const float* v) noexcept
{
    const float inc = v[pid::FlangerRate] / sr;
    const float depth = clamp01 (v[pid::FlangerDepth]) * 2.5f;
    const float fb = clamp (v[pid::FlangerFb], -0.95f, 0.95f);
    const float offset = clamp01 (v[pid::FlangerStereo]) * 0.5f;
    float dryG, wetG;
    equalPowerMix (v[pid::FlangerMix], dryG, wetG);
    const float base = 0.0015f * sr;
    const float inGain = 1.0f - 0.4f * std::abs (fb);
    const float maxDelay = (float) line[0].capacity() - 4.0f;

    float* ch[2] = { l, r };
    float ph = phase;

    for (int i = 0; i < n; ++i)
    {
        for (int c = 0; c < 2; ++c)
        {
            const float lfo = sin01 (wrap01 (ph + offset * (float) c));
            const float d = clamp (base * std::exp2 (depth * lfo), 2.0f, maxDelay);
            const float tap = line[c].readCubic (d);
            const float in = ch[c][i];
            line[c].write (in * inGain + fb * tap);
            ch[c][i] = in * dryG + tap * wetG;
        }
        ph += inc;
        if (ph >= 1.0f) ph -= 1.0f;
    }
    phase = ph;
}

// ---------------------------------------------------------------------------------------------
// Phaser - six all-pass stages per channel.
// ---------------------------------------------------------------------------------------------
void PhaserFx::reset() noexcept
{
    for (int c = 0; c < 2; ++c)
    {
        for (auto& s : z[c]) s = 0.0f;
        last[c] = 0.0f; coef[c] = 0.0f;
    }
    phase = 0.0f;
}

void PhaserFx::process (float* l, float* r, int n, const float* v) noexcept
{
    const float rate = v[pid::PhaserRate];
    const float depth = clamp01 (v[pid::PhaserDepth]) * 2.0f;
    const float freq = v[pid::PhaserFreq];
    const float fb = clamp (v[pid::PhaserFb], -0.95f, 0.95f);
    const float offset = clamp01 (v[pid::PhaserStereo]) * 0.5f;
    float dryG, wetG;
    equalPowerMix (v[pid::PhaserMix], dryG, wetG);
    const float inGain = 1.0f - 0.4f * std::abs (fb);
    constexpr int kSub = 16;

    float* ch[2] = { l, r };

    for (int start = 0; start < n; start += kSub)
    {
        const int len = std::min (kSub, n - start);
        const float phEnd = phase + rate * (float) len / sr;

        for (int c = 0; c < 2; ++c)
        {
            const float lfo = sin01 (wrap01 (phEnd + offset * (float) c));
            const float f = clamp (freq * std::exp2 (depth * lfo), 20.0f, sr * 0.45f);
            const float t = std::tan (kPiF * f / sr);
            const float target = (t - 1.0f) / (t + 1.0f);
            float a = coef[c];
            const float step = (target - a) / (float) len;
            float* x = ch[c] + start;
            float* zc = z[c];
            float fbState = last[c];

            for (int i = 0; i < len; ++i)
            {
                a += step;
                const float in = x[i];
                float s = in * inGain + fb * fbState;
                for (int k = 0; k < 6; ++k)
                {
                    const float y = a * s + zc[k];
                    zc[k] = s - a * y;
                    s = y;
                }
                fbState = s;
                x[i] = in * dryG + s * wetG;
            }
            last[c] = fbState;
            coef[c] = target;
        }
        phase = wrap01 (phEnd);
    }
}

// ---------------------------------------------------------------------------------------------
// Delay - tempo-synced stereo / ping-pong / wide delay with filtered, softly saturated feedback.
// ---------------------------------------------------------------------------------------------
double DelayFx::timeSeconds (const float* v, double bpm) noexcept
{
    double seconds = v[pid::DelaySync] > 0.5f
                       ? divisionBeats ((int) std::lround (v[pid::DelayDiv])) * 60.0 / std::max (bpm, 20.0)
                       : (double) v[pid::DelayTime] * 0.001;
    while (seconds > (double) kMaxSeconds) seconds *= 0.5;      // stay in time with the tempo
    return std::max (seconds, 0.001);
}

void DelayFx::prepare (float sampleRate)
{
    sr = sampleRate;
    for (auto& d : line) d.resize ((int) (sr * kMaxSeconds) + 16);
    reset();
}

void DelayFx::reset() noexcept
{
    for (int c = 0; c < 2; ++c) { line[c].clear(); lpState[c] = hpState[c] = 0.0f; }
    fresh = true;
}

void DelayFx::process (float* l, float* r, int n, const float* v, double bpm) noexcept
{
    const int mode = clampi ((int) std::lround (v[pid::DelayMode]), 0, DelayMode::Count - 1);
    const float samples = (float) (timeSeconds (v, bpm) * (double) sr);
    const float maxDelay = (float) line[0].capacity() - 2.0f;
    const float target[2] = { clamp (std::round (samples), 1.0f, maxDelay),
                              clamp (std::round (samples * (mode == DelayMode::Wide ? 0.75f : 1.0f)), 1.0f, maxDelay) };
    if (fresh) { time[0] = target[0]; time[1] = target[1]; fresh = false; }

    const float glide = 1.0f - timeCoef (0.08f, sr);
    const float fb = clamp01 (v[pid::DelayFb]);
    const float lpC = onePoleCoef (v[pid::DelayHighCut], sr), hpC = onePoleCoef (v[pid::DelayLowCut], sr);
    float dryG, wetG;
    equalPowerMix (v[pid::DelayMix], dryG, wetG);

    auto sat = [] (float x) noexcept { return 2.0f * fastTanh (0.5f * x); };

    for (int i = 0; i < n; ++i)
    {
        float y[2];
        for (int c = 0; c < 2; ++c)
        {
            const float diff = target[c] - time[c];
            time[c] = std::abs (diff) < 0.002f ? target[c] : time[c] + diff * glide;

            float t = line[c].readLinear (time[c] - 1.0f);
            lpState[c] += lpC * (t - lpState[c]); t = lpState[c];
            hpState[c] += hpC * (t - hpState[c]); t -= hpState[c];
            y[c] = t;
        }

        const float inL = l[i], inR = r[i];
        if (mode == DelayMode::PingPong)
        {
            line[0].write (0.6f * (inL + inR) + fb * sat (y[1]));
            line[1].write (fb * sat (y[0]));
        }
        else
        {
            line[0].write (inL + fb * sat (y[0]));
            line[1].write (inR + fb * sat (y[1]));
        }

        l[i] = inL * dryG + y[0] * wetG;
        r[i] = inR * dryG + y[1] * wetG;
    }
}

// ---------------------------------------------------------------------------------------------
// Reverb - pre-delay, all-pass input diffusion and an eight-line feedback delay network with a
// Hadamard mixing matrix, per-line damping and slow delay modulation.
// ---------------------------------------------------------------------------------------------
namespace
{
    constexpr float kRevLineMs[8]    = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 61.7f, 71.3f, 79.9f };
    constexpr float kRevDiffMs[2][4] = { { 4.77f, 3.59f, 12.73f, 9.31f }, { 4.91f, 3.47f, 13.19f, 8.93f } };
    constexpr float kRevDiffG[4]     = { 0.7f, 0.7f, 0.6f, 0.6f };
    constexpr float kRevMaxScale     = 1.5f;
    constexpr float kRevWet          = 0.6f;
}

void ReverbFx::prepare (float sampleRate)
{
    sr = sampleRate;
    for (auto& p : pre) p.resize ((int) (sr * 0.26f));
    for (int c = 0; c < 2; ++c)
        for (int k = 0; k < 4; ++k)
            diff[c][k].resize ((int) (sr * kRevDiffMs[c][k] * 0.001f) + 4);
    for (int k = 0; k < kLines; ++k)
        line[k].resize ((int) (sr * kRevLineMs[k] * 0.001f * kRevMaxScale) + 64);
    reset();
}

void ReverbFx::reset() noexcept
{
    for (auto& p : pre) p.clear();
    for (int c = 0; c < 2; ++c)
    {
        for (auto& d : diff[c]) d.clear();
        lowState[c] = highState[c] = 0.0f;
    }
    for (int k = 0; k < kLines; ++k)
    {
        line[k].clear();
        damp[k] = 0.0f;
        lfoPhase[k] = (float) k / (float) kLines;
    }
    fresh = true;
}

void ReverbFx::process (float* l, float* r, int n, const float* v) noexcept
{
    const float targetScale = 0.35f + (kRevMaxScale - 0.35f) * clamp01 (v[pid::ReverbSize]);
    const float decay = clamp (v[pid::ReverbDecay], 0.1f, 60.0f);
    const float preTarget = clamp (v[pid::ReverbPredelay] * 0.001f * sr, 0.0f, (float) pre[0].capacity() - 2.0f);
    const float dampCoef = onePoleCoef (20000.0f * std::pow (0.06f, clamp01 (v[pid::ReverbDamp])), sr);
    const float lowCoef = onePoleCoef (v[pid::ReverbLowCut], sr);
    const float highCoef = onePoleCoef (v[pid::ReverbHighCut], sr);
    const float modDepth = clamp01 (v[pid::ReverbMod]) * 0.0007f * sr;
    float dryG, wetG;
    equalPowerMix (v[pid::ReverbMix], dryG, wetG);
    wetG *= kRevWet;

    if (fresh) { sizeSmooth = targetScale; preSmooth = preTarget; fresh = false; }
    const float smooth = 1.0f - timeCoef (0.12f, sr);

    float baseLen[kLines], gain[kLines], lfoInc[kLines];
    for (int k = 0; k < kLines; ++k)
    {
        baseLen[k] = kRevLineMs[k] * 0.001f * sr;
        gain[k] = std::pow (10.0f, -3.0f * kRevLineMs[k] * 0.001f * targetScale / decay);
        lfoInc[k] = (0.27f + 0.19f * (float) k) / sr;
    }
    int diffLen[2][4];
    for (int c = 0; c < 2; ++c)
        for (int k = 0; k < 4; ++k)
            diffLen[c][k] = std::max (1, (int) (kRevDiffMs[c][k] * 0.001f * sr));

    for (int i = 0; i < n; ++i)
    {
        sizeSmooth += (targetScale - sizeSmooth) * smooth;
        preSmooth += (preTarget - preSmooth) * smooth;

        const float in[2] = { l[i], r[i] };
        float x[2];
        for (int c = 0; c < 2; ++c)
        {
            pre[c].write (in[c]);
            float s = pre[c].readLinear (preSmooth);
            for (int k = 0; k < 4; ++k)
            {
                const float d = diff[c][k].readInt (diffLen[c][k] - 1);
                const float w = s - kRevDiffG[k] * d;
                diff[c][k].write (w);
                s = kRevDiffG[k] * w + d;
            }
            x[c] = s;
        }

        float h[kLines];
        for (int k = 0; k < kLines; ++k)
        {
            lfoPhase[k] += lfoInc[k];
            if (lfoPhase[k] >= 1.0f) lfoPhase[k] -= 1.0f;
            const float d = std::max (2.0f, baseLen[k] * sizeSmooth + modDepth * sin01 (lfoPhase[k]));
            const float t = line[k].readCubic (d);
            damp[k] += dampCoef * (t - damp[k]);
            h[k] = damp[k] * gain[k];
        }

        float wl = h[0] - h[2] + h[4] - h[6];
        float wr = h[1] - h[3] + h[5] - h[7];

        for (int step = 1; step < kLines; step <<= 1)
            for (int a = 0; a < kLines; a += step << 1)
                for (int b = a; b < a + step; ++b)
                {
                    const float p = h[b], q = h[b + step];
                    h[b] = p + q; h[b + step] = p - q;
                }

        for (int k = 0; k < kLines; ++k)
            line[k].write (h[k] * 0.35355339f + ((k & 1) ? x[1] : x[0]) * ((k & 2) ? -0.5f : 0.5f));

        lowState[0] += lowCoef * (wl - lowState[0]);   wl -= lowState[0];
        lowState[1] += lowCoef * (wr - lowState[1]);   wr -= lowState[1];
        highState[0] += highCoef * (wl - highState[0]); wl = highState[0];
        highState[1] += highCoef * (wr - highState[1]); wr = highState[1];

        l[i] = in[0] * dryG + wl * wetG;
        r[i] = in[1] * dryG + wr * wetG;
    }
}

// ---------------------------------------------------------------------------------------------
// EQ - low shelf, parametric mid, high shelf.
// ---------------------------------------------------------------------------------------------
void EqFx::reset() noexcept
{
    for (auto& c : band)
        for (auto& b : c) b.reset();
}

void EqFx::process (float* l, float* r, int n, const float* v) noexcept
{
    band[0][0].setLowShelf (v[pid::EqLowFreq], v[pid::EqLowGain], sr);
    band[0][1].setPeak (v[pid::EqMidFreq], v[pid::EqMidQ], v[pid::EqMidGain], sr);
    band[0][2].setHighShelf (std::min (v[pid::EqHighFreq], sr * 0.45f), v[pid::EqHighGain], sr);
    for (int b = 0; b < 3; ++b) band[1][b].copyCoefs (band[0][b]);

    for (int i = 0; i < n; ++i)
    {
        l[i] = band[0][2].tick (band[0][1].tick (band[0][0].tick (l[i])));
        r[i] = band[1][2].tick (band[1][1].tick (band[1][0].tick (r[i])));
    }
}

// ---------------------------------------------------------------------------------------------
// FX filter - the voice filter, on the whole mix.
// ---------------------------------------------------------------------------------------------
void FilterFx::prepare (float sampleRate)
{
    const int size = MultiFilter::combBufferSize (sampleRate);
    comb[0].assign ((size_t) size, 0.0f);
    comb[1].assign ((size_t) size, 0.0f);
    filter.prepare (sampleRate, comb[0].data(), comb[1].data(), size);
}

void FilterFx::process (float* l, float* r, int n, const float* v) noexcept
{
    MultiFilter::Settings s;
    s.type = clampi ((int) std::lround (v[pid::FxfType]), 0, FilterType::Count - 1);
    s.cutoff = v[pid::FxfCutoff];
    s.res = v[pid::FxfRes];
    s.drive = v[pid::FxfDrive];
    s.morph = v[pid::FxfMorph];
    const float mix = clamp01 (v[pid::FxfMix]);

    if (mix >= 0.999f) { filter.process (l, r, n, s); return; }

    std::copy (l, l + n, dry[0]);
    std::copy (r, r + n, dry[1]);
    filter.process (l, r, n, s);
    for (int i = 0; i < n; ++i)
    {
        l[i] = dry[0][i] + mix * (l[i] - dry[0][i]);
        r[i] = dry[1][i] + mix * (r[i] - dry[1][i]);
    }
}

// ---------------------------------------------------------------------------------------------
// Hyper / Dimension - a unison simulator (up to seven slowly sweeping micro-delays, each one a
// small constant pitch shift) followed by a dual-delay stereo widener.
// ---------------------------------------------------------------------------------------------
void HyperFx::prepare (float sampleRate)
{
    sr = sampleRate;
    for (auto& d : line) d.resize ((int) (sr * 0.07f));
    reset();
}

void HyperFx::reset() noexcept
{
    for (auto& d : line) d.clear();
    for (int k = 0; k < 7; ++k) phase[k] = wrap01 (0.137f + 0.381966f * (float) k);
    dimPhase = 0.0f;
}

void HyperFx::process (float* l, float* r, int n, const float* v) noexcept
{
    const int voices = clampi ((int) std::lround (v[pid::HyperVoices]), 1, 7);
    const float rateHz = 0.1f * std::pow (40.0f, clamp01 (v[pid::HyperRate]));
    const float slope = std::exp2 (clamp01 (v[pid::HyperDetune]) * 40.0f / 1200.0f) - 1.0f;
    const float swing = std::min (slope / (2.0f * rateHz), 0.040f) * sr;       // peak-to-peak, samples
    const float base = 0.003f * sr;
    const float mix = clamp01 (v[pid::HyperMix]);
    const float dim = clamp01 (v[pid::HyperDimension]);
    const float dryG = 1.0f - 0.4f * mix;

    float gl[7], gr[7], inc[7], scale[7], sumSq = 0.0f;
    for (int k = 0; k < voices; ++k)
    {
        const float pan = voices == 1 ? 0.0f : 2.0f * (float) k / (float) (voices - 1) - 1.0f;
        gl[k] = std::min (1.0f, 1.0f - pan);
        gr[k] = std::min (1.0f, 1.0f + pan);
        sumSq += gl[k] * gl[k];
        inc[k] = rateHz * (1.0f + 0.13f * (float) k) / sr;
        scale[k] = swing / (1.0f + 0.13f * (float) k) * (0.55f + 0.45f * (float) (k + 1) / (float) voices);
    }
    const float wetG = mix / std::sqrt (std::max (sumSq, 1.0f));
    const float dimInc = 0.35f / sr;
    const float dimBase = 0.008f * sr, dimSwing = 0.0025f * sr, dimG = dim * 0.7f;

    for (int i = 0; i < n; ++i)
    {
        const float inL = l[i], inR = r[i];
        line[0].write (inL);
        line[1].write (inR);

        float wl = 0.0f, wr = 0.0f;
        if (mix > 0.0f)
        {
            for (int k = 0; k < voices; ++k)
            {
                phase[k] += inc[k];
                if (phase[k] >= 1.0f) phase[k] -= 1.0f;
                const float d = base + scale[k] * 2.0f * std::abs (phase[k] - 0.5f);
                wl += line[0].readLinear (d) * gl[k];
                wr += line[1].readLinear (d) * gr[k];
            }
        }

        float outL = inL * dryG + wl * wetG;
        float outR = inR * dryG + wr * wetG;

        if (dim > 0.0f)
        {
            dimPhase += dimInc;
            if (dimPhase >= 1.0f) dimPhase -= 1.0f;
            const float tri = 4.0f * std::abs (dimPhase - 0.5f) - 1.0f;
            const float da = dimBase + dimSwing * tri, db = dimBase - dimSwing * tri;
            const float a = 0.5f * (line[0].readLinear (da) + line[1].readLinear (da));
            const float b = 0.5f * (line[0].readLinear (db) + line[1].readLinear (db));
            outL += dimG * (a - 0.5f * b);
            outR += dimG * (b - 0.5f * a);
        }

        l[i] = outL;
        r[i] = outR;
    }
}

// ---------------------------------------------------------------------------------------------
// Master limiter - zero latency: instant attack, smooth release. A safety net, not an effect.
// ---------------------------------------------------------------------------------------------
void LimiterFx::process (float* l, float* r, int n) noexcept
{
    constexpr float thresh = 0.966f;                 // -0.3 dBFS
    const float rel = 1.0f - timeCoef (0.1f, sr);
    float g = gain;
    for (int i = 0; i < n; ++i)
    {
        const float pk = std::max (std::abs (l[i]), std::abs (r[i]));
        const float target = pk > thresh ? thresh / pk : 1.0f;
        g = target < g ? target : g + (target - g) * rel;
        l[i] *= g; r[i] *= g;
    }
    gain = g;
}

// ---------------------------------------------------------------------------------------------
// The rack
// ---------------------------------------------------------------------------------------------
void FxChain::prepare (double sampleRate)
{
    sr = (float) sampleRate;
    distortion.prepare (sr); filter.prepare (sr); hyper.prepare (sr); chorus.prepare (sr);
    flanger.prepare (sr); phaser.prepare (sr); delay.prepare (sr); reverb.prepare (sr);
    eq.prepare (sr); compressor.prepare (sr); multiband.prepare (sr);
    for (auto& a : active) a = 0.0f;
}

void FxChain::reset() noexcept
{
    for (int fx = 0; fx < Fx::Count; ++fx) resetOne (fx);
    for (auto& a : active) a = 0.0f;
}

void FxChain::resetOne (int fx) noexcept
{
    switch (fx)
    {
        case Fx::Distortion: distortion.reset(); break;
        case Fx::Filter:     filter.reset(); break;
        case Fx::Hyper:      hyper.reset(); break;
        case Fx::Chorus:     chorus.reset(); break;
        case Fx::Flanger:    flanger.reset(); break;
        case Fx::Phaser:     phaser.reset(); break;
        case Fx::Delay:      delay.reset(); break;
        case Fx::Reverb:     reverb.reset(); break;
        case Fx::Eq:         eq.reset(); break;
        case Fx::Compressor: compressor.reset(); break;
        case Fx::Multiband:  multiband.reset(); break;
        default: break;
    }
}

void FxChain::run (int fx, float* l, float* r, int n, const float* v, double bpm) noexcept
{
    switch (fx)
    {
        case Fx::Distortion: distortion.process (l, r, n, v); break;
        case Fx::Filter:     filter.process (l, r, n, v); break;
        case Fx::Hyper:      hyper.process (l, r, n, v); break;
        case Fx::Chorus:     chorus.process (l, r, n, v); break;
        case Fx::Flanger:    flanger.process (l, r, n, v); break;
        case Fx::Phaser:     phaser.process (l, r, n, v); break;
        case Fx::Delay:      delay.process (l, r, n, v, bpm); break;
        case Fx::Reverb:     reverb.process (l, r, n, v); break;
        case Fx::Eq:         eq.process (l, r, n, v); break;
        case Fx::Compressor: compressor.process (l, r, n, v); break;
        case Fx::Multiband:  multiband.process (l, r, n, v); break;
        default: break;
    }
}

void FxChain::process (float* l, float* r, int n, const float* v, const FxOrder& order, double bpm) noexcept
{
    const float step = 1.0f / (0.015f * sr);

    for (int s = 0; s < Fx::Count; ++s)
    {
        const int fx = order.slot[s];
        const bool on = v[fxOnParam (fx)] > 0.5f;
        float a = active[fx];

        if (! on && a <= 0.0f) continue;
        if (on && a >= 1.0f) { run (fx, l, r, n, v, bpm); continue; }

        // switching on or off: cross-fade against the unprocessed signal
        std::copy (l, l + n, dryL);
        std::copy (r, r + n, dryR);
        run (fx, l, r, n, v, bpm);

        const float dir = on ? step : -step;
        for (int i = 0; i < n; ++i)
        {
            a = clamp01 (a + dir);
            l[i] = dryL[i] + a * (l[i] - dryL[i]);
            r[i] = dryR[i] + a * (r[i] - dryR[i]);
        }
        active[fx] = a;
        if (! on && a <= 0.0f) resetOne (fx);
    }
}

double FxChain::tailSeconds (const float* v, double bpm) noexcept
{
    double t = 0.1;
    if (v[pid::DelayOn] > 0.5f)
    {
        const double fb = clamp (v[pid::DelayFb], 0.0f, 0.99f);
        const double repeats = fb > 0.001 ? std::log (0.001) / std::log (fb) : 1.0;
        t += std::min (DelayFx::timeSeconds (v, bpm) * (repeats + 1.0), 60.0);
    }
    if (v[pid::ReverbOn] > 0.5f)
        t += (double) v[pid::ReverbDecay] * 1.2 + (double) v[pid::ReverbPredelay] * 0.001;
    return std::min (t, 90.0);
}

} // namespace sol
