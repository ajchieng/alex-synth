#include "Oscillator.h"

namespace sol
{

// =============================================================================================
std::shared_ptr<SampleData> SampleData::create (std::string name, std::string source, double sampleRate,
                                                const float* left, const float* right, int numFrames)
{
    auto s = std::make_shared<SampleData>();
    s->name = std::move (name);
    s->source = std::move (source);
    s->sampleRate = sampleRate > 1000.0 ? sampleRate : 48000.0;
    s->numFrames = std::max (0, numFrames);
    s->numChannels = right != nullptr ? 2 : 1;

    for (int c = 0; c < s->numChannels; ++c)
    {
        const float* src = c == 0 ? left : right;
        s->ch[0][c].assign ((size_t) s->numFrames + 2 * kPad, 0.0f);
        if (src != nullptr)
            for (int i = 0; i < s->numFrames; ++i)
                s->ch[0][c][(size_t) (i + kPad)] = std::isfinite (src[i]) ? src[i] : 0.0f;
    }

    // Octave-reduced copies: a linear-phase low-pass (Kaiser-windowed sinc, pass band to 0.19 fs,
    // stop band from 0.25 fs) followed by dropping every other frame.
    constexpr int M = 47, taps = 2 * M + 1;
    static const std::array<float, taps> fir = []
    {
        auto bessel = [] (double x)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 40; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
            return sum;
        };
        std::array<float, taps> h {};
        const double fc = 0.22, beta = 8.5, norm = bessel (beta);
        double total = 0.0;
        for (int n = 0; n < taps; ++n)
        {
            const double x = (double) (n - M);
            const double sinc = x == 0.0 ? 2.0 * fc : std::sin (kTwoPi * fc * x) / (kPi * x);
            const double r = x / (double) M;
            const double w = bessel (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / norm;
            h[(size_t) n] = (float) (sinc * w);
            total += sinc * w;
        }
        for (auto& v : h) v = (float) (v / total);
        return h;
    }();

    int length = s->numFrames;
    while (s->numMips < kMaxMips && length >= 64)
    {
        const int k = s->numMips;
        const int half = (length + 1) / 2;
        for (int c = 0; c < s->numChannels; ++c)
        {
            const auto& in = s->ch[k - 1][c];
            auto& out = s->ch[k][c];
            out.assign ((size_t) half + 2 * kPad, 0.0f);
            const int inSize = (int) in.size();
            for (int i = 0; i < half; ++i)
            {
                const int centre = 2 * i + kPad;
                const int lo = std::max (0, centre - M), hi = std::min (inSize - 1, centre + M);
                float acc = 0.0f;
                for (int j = lo; j <= hi; ++j) acc += in[(size_t) j] * fir[(size_t) (j - centre + M)];
                out[(size_t) (i + kPad)] = acc;
            }
        }
        length = half;
        ++s->numMips;
    }
    return s;
}

// =============================================================================================
void UnisonLayout::compute (int voices, float detune, float blend) noexcept
{
    count = clampi (voices, 1, kMaxUnison);
    if (count == 1)
    {
        ratio[0] = 1.0f; gain[0] = 1.0f; panPos[0] = 0.0f;
        return;
    }

    const float maxCents = 100.0f * std::pow (clamp01 (detune), 1.5f);
    const bool odd = (count & 1) != 0;
    const int numCentre = odd ? 1 : 2;
    const int numSide = count - numCentre;
    const float a = clamp01 (blend) * (kPiF * 0.5f);
    const float centreGain = (numSide == 0 ? 1.0f : std::cos (a)) / std::sqrt ((float) numCentre);
    const float sideGain   = numSide == 0 ? 0.0f : std::sin (a) / std::sqrt ((float) numSide);
    const int half = count / 2;

    for (int u = 0; u < count; ++u)
    {
        const float d = -1.0f + 2.0f * (float) u / (float) (count - 1);
        // Slightly uneven spacing avoids the regular beating of an evenly spread stack.
        const float shaped = (d < 0.0f ? -0.97f : 1.0f) * std::pow (std::abs (d), 1.3f);
        ratio[u] = std::exp2 (shaped * maxCents / 1200.0f);

        int ring;
        bool centre;
        if (odd) { ring = std::abs (u - half); centre = (u == half); }
        else     { ring = u < half ? half - 1 - u : u - half; centre = (u == half - 1 || u == half); }
        gain[u] = centre ? centreGain : sideGain;

        const float mag = odd ? (float) ring / (float) half : ((float) ring + 0.5f) / (float) half;
        const float side = ((d > 0.0f) == ((ring & 1) == 1)) ? 1.0f : -1.0f;
        panPos[u] = (odd && centre) ? 0.0f : side * mag;
    }
}

// =============================================================================================
namespace
{
inline float warpSlope (int mode, float a) noexcept
{
    switch (mode)
    {
        case WarpMode::Sync: case WarpMode::SyncSmooth: return 1.0f + 15.0f * a;
        case WarpMode::BendPlus: case WarpMode::BendMinus: return 1.0f + a * (2.0f + 8.0f * a);
        case WarpMode::BendBoth: { const float c = std::abs (2.0f * a - 1.0f); return 1.0f + c * (2.0f + 8.0f * c); }
        case WarpMode::Pwm:    return 1.0f / (1.0f - 0.95f * a);
        case WarpMode::Asym:   return 1.0f / (1.0f - 0.9f * a);
        case WarpMode::Mirror: return 2.0f * (1.0f + a * (2.0f + 8.0f * a));
        default: return 1.0f;
    }
}

// Reshapes the phase (0..1). gain receives a multiplier for the modes that also change level.
inline float applyWarp (int mode, float p, float a, float steps, float& gain) noexcept
{
    switch (mode)
    {
        case WarpMode::Sync:
            p *= 1.0f + 15.0f * a;
            return p - (float) (int) p;

        case WarpMode::SyncSmooth:
        {
            float w = 2.0f * p - 1.0f;
            w *= w; w *= w; w *= w;
            gain = 1.0f - w;
            p *= 1.0f + 15.0f * a;
            return p - (float) (int) p;
        }

        case WarpMode::BendPlus:
            return p / (1.0f + a * (2.0f + 8.0f * a) * (1.0f - p));

        case WarpMode::BendMinus:
            return 1.0f - (1.0f - p) / (1.0f + a * (2.0f + 8.0f * a) * p);

        case WarpMode::BendBoth:
        {
            const float c = 2.0f * a - 1.0f;
            const float ca = std::abs (c);
            const float s = ca * (2.0f + 8.0f * ca);
            const bool lower = p < 0.5f;
            const float q = lower ? 2.0f * p : 2.0f * (1.0f - p);
            const float b = c >= 0.0f ? q / (1.0f + s * (1.0f - q)) : 1.0f - (1.0f - q) / (1.0f + s * q);
            return lower ? 0.5f * b : 1.0f - 0.5f * b;
        }

        case WarpMode::Pwm:
        {
            const float w = 1.0f - 0.95f * a;
            return p < w ? p / w : 1.0f;
        }

        case WarpMode::Asym:
        {
            const float m = 0.5f - 0.45f * a;
            return p < m ? 0.5f * p / m : 0.5f + 0.5f * (p - m) / (1.0f - m);
        }

        case WarpMode::Mirror:
        {
            const float q = p < 0.5f ? 2.0f * p : 2.0f * (1.0f - p);
            return q / (1.0f + a * (2.0f + 8.0f * a) * (1.0f - q));
        }

        case WarpMode::Flip:
            if (p > 1.0f - a) gain = -1.0f;
            return p;

        case WarpMode::Quantize:
            return std::floor (p * steps) / steps;

        default: break;
    }
    return p;
}

inline float polyBlep (float t, float dt) noexcept
{
    if (t < dt)        { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

struct HannTable
{
    static constexpr int kSize = 1024;
    float v[kSize + 2];
    HannTable() noexcept
    {
        for (int i = 0; i <= kSize + 1; ++i)
            v[i] = 0.5f - 0.5f * std::cos (kPiF * (float) std::min (i, kSize) / (float) kSize);
    }
    float at (float x01) const noexcept
    {
        const float x = clamp01 (x01) * (float) kSize;
        const int i = (int) x;
        return v[i] + (v[i + 1] - v[i]) * (x - (float) i);
    }
};

const HannTable& hannTable() noexcept
{
    static const HannTable t;
    return t;
}
} // namespace

// =============================================================================================
float WavetableOsc::preview (const Wavetable& table, float pos, int warpMode, float warp, float phase01) noexcept
{
    float gain = 1.0f;
    const float a = clamp01 (warp);
    float p = clamp (phase01, 0.0f, 0.999999f);
    if (warpMode != WarpMode::None)
        p = clamp (applyWarp (warpMode, p, a, std::exp2 (8.0f - 7.0f * a), gain), 0.0f, 0.999999f);
    return table.lookup (clamp01 (pos), p) * gain;
}

void WavetableOsc::prepare (float engineRate) noexcept
{
    sr = engineRate;
    invSr = 1.0f / engineRate;
    // Harmonics may run up to the point where their alias would land back below ~21 kHz.
    limit = std::max (0.5f, 1.0f - 21000.0f / engineRate);
    fresh = true;
    layoutVoices = -1;
}

void WavetableOsc::noteOn (float startPhase, float randomAmount, uint32_t seed) noexcept
{
    rng.seed (seed);
    for (int u = 0; u < kMaxUnison; ++u)
    {
        float p = startPhase + rng.uni() * randomAmount;
        p -= std::floor (p);
        phase[u] = (uint32_t) ((double) p * 4294967295.0);
        fb1[u] = fb2[u] = 0.0f;
        inc[u] = 0;
    }
    fresh = true;
}

void WavetableOsc::render (float* outL, float* outR, float* raw, int n, const Settings& s) noexcept
{
    std::fill (outL, outL + n, 0.0f);
    std::fill (outR, outR + n, 0.0f);
    std::fill (raw, raw + n, 0.0f);
    if (s.table == nullptr || n <= 0)
        return;

    const int voices = clampi (s.voices, 1, kMaxUnison);
    if (voices != layoutVoices || std::abs (s.detune - layoutDetune) > 1.0e-5f || std::abs (s.blend - layoutBlend) > 1.0e-5f)
    {
        const int old = layoutVoices;
        layout.compute (voices, s.detune, s.blend);
        if (! fresh && old >= 1 && voices > old)        // voices added while the note sounds; a new note set its own phases
            for (int u = old; u < voices; ++u) { phase[u] = rng.nextU32(); inc[u] = 0; gL[u] = gR[u] = 0.0f; }
        layoutVoices = voices; layoutDetune = s.detune; layoutBlend = s.blend;
    }

    const Wavetable& wt = *s.table;
    const int numFrames = wt.numFrames();
    const float posAbs = clamp01 (s.pos) * (float) (numFrames - 1);
    const int fA = std::min ((int) posAbs, numFrames - 1);
    const int fB = std::min (fA + 1, numFrames - 1);
    const float fracEnd = posAbs - (float) fA;
    const float fracStart = fresh ? fracEnd : clamp (posPrev - (float) fA, 0.0f, 1.0f);
    const bool single = (fA == fB) || (fracEnd == 0.0f && fracStart == 0.0f);
    const float inv = 1.0f / (float) n;
    const float dFrac = (fracEnd - fracStart) * inv;

    const bool warped = s.warpMode != WarpMode::None;
    const float warpEnd = clamp01 (s.warp);
    const float warpStart = fresh ? warpEnd : warpPrev;
    const float steps = std::exp2 (8.0f - 7.0f * warpEnd);

    const float xm = clamp01 (s.xmod);
    const bool fmWanted = s.xmodMode == XmodMode::FM && (s.xmodSignal != nullptr || s.selfMod);
    const float fmEnd = fmWanted ? xm * xm * (s.selfMod ? 1.0f : 4.0f) : 0.0f;       // peak deviation in cycles
    const float fmStart = fresh ? fmEnd : xmodPrev;
    const bool fmOn = fmWanted && (fmEnd > 0.0f || fmStart > 0.0f);

    const float slope = (warped ? warpSlope (s.warpMode, std::max (warpStart, warpEnd)) : 1.0f) * (fmOn ? 1.0f + 4.0f * xm : 1.0f);
    const float baseInc = clamp (s.freq * invSr, 0.0f, 0.49f);

    for (int u = 0; u < voices; ++u)
    {
        const float incF = std::min (baseInc * layout.ratio[u], 0.49f);
        const uint32_t incT = (uint32_t) ((double) incF * 4294967296.0);
        const uint32_t incS = (fresh || inc[u] == 0) ? incT : inc[u];
        const int32_t dInc = (int32_t) (((int64_t) incT - (int64_t) incS) / n);

        const auto& mip = wt.mip (Wavetable::mipForHarmonics (limit / std::max (incF * slope, 1.0e-9f)));
        const float* a = mip.frame (fA);
        const float* b = mip.frame (fB);

        float pl, pr;
        panGains (s.pan + layout.panPos[u] * s.width, pl, pr);
        const float tL = s.level * layout.gain[u] * pl, tR = s.level * layout.gain[u] * pr;
        const float gm = layout.gain[u];
        float gl = fresh ? tL : gL[u], gr = fresh ? tR : gR[u];
        const float dgl = (tL - gl) * inv, dgr = (tR - gr) * inv;

        uint32_t ph = phase[u], ic = incS;
        float fr = fracStart;

        if (! warped && ! fmOn)
        {
            const int shift = 32 - mip.bits;
            const uint32_t mask = (1u << shift) - 1u;
            const float scale = 1.0f / (float) (1u << shift);

            if (single)
            {
                for (int i = 0; i < n; ++i)
                {
                    ph += ic; ic += (uint32_t) dInc;
                    const float v = hermite (a + (ph >> shift), (float) (ph & mask) * scale);
                    gl += dgl; gr += dgr;
                    outL[i] += v * gl; outR[i] += v * gr; raw[i] += v * gm;
                }
            }
            else
            {
                for (int i = 0; i < n; ++i)
                {
                    ph += ic; ic += (uint32_t) dInc;
                    const uint32_t idx = ph >> shift;
                    const float t = (float) (ph & mask) * scale;
                    const float va = hermite (a + idx, t);
                    fr += dFrac;
                    const float v = va + (hermite (b + idx, t) - va) * fr;
                    gl += dgl; gr += dgr;
                    outL[i] += v * gl; outR[i] += v * gr; raw[i] += v * gm;
                }
            }
        }
        else
        {
            const int size = mip.size;
            const float sizeF = (float) size;
            float wa = warpStart, fd = fmStart;
            const float dwa = (warpEnd - warpStart) * inv, dfd = (fmEnd - fmStart) * inv;
            float f1 = fb1[u], f2 = fb2[u];

            for (int i = 0; i < n; ++i)
            {
                ph += ic; ic += (uint32_t) dInc;
                float p = (float) ph * (1.0f / 4294967296.0f);
                float g = 1.0f;
                wa += dwa;
                if (warped) p = applyWarp (s.warpMode, p, wa, steps, g);
                if (fmOn)
                {
                    fd += dfd;
                    p += (s.selfMod ? 0.5f * (f1 + f2) : s.xmodSignal[i]) * fd;
                    p -= std::floor (p);
                }
                const float x = p * sizeF;
                const int idx = std::min ((int) x, size);
                const float t = x - (float) idx;
                float v = hermite (a + idx, t);
                fr += dFrac;
                if (! single) v += (hermite (b + idx, t) - v) * fr;
                v *= g;
                f2 = f1; f1 = v;
                gl += dgl; gr += dgr;
                outL[i] += v * gl; outR[i] += v * gr; raw[i] += v * gm;
            }
            fb1[u] = f1; fb2[u] = f2;
        }

        phase[u] = ph; inc[u] = incT; gL[u] = tL; gR[u] = tR;
    }

    if ((s.xmodMode == XmodMode::AM || s.xmodMode == XmodMode::RM) && s.xmodSignal != nullptr && ! s.selfMod && xm > 0.0f)
    {
        const bool am = s.xmodMode == XmodMode::AM;
        for (int i = 0; i < n; ++i)
        {
            const float x = s.xmodSignal[i];
            const float m = am ? 1.0f - xm * (0.5f - 0.5f * x) : 1.0f - xm * (1.0f - x);
            outL[i] *= m; outR[i] *= m; raw[i] *= m;
        }
    }

    posPrev = posAbs; warpPrev = warpEnd; xmodPrev = fmEnd;
    fresh = false;
}

// =============================================================================================
void SampleOsc::noteOn (uint32_t seed) noexcept
{
    rng.seed (seed);
    fresh = true;
}

void SampleOsc::render (float* outL, float* outR, float* raw, int n, const Settings& s) noexcept
{
    std::fill (outL, outL + n, 0.0f);
    std::fill (outR, outR + n, 0.0f);
    std::fill (raw, raw + n, 0.0f);
    if (s.sample == nullptr || s.sample->numFrames < 16 || n <= 0)
        return;

    const SampleData& smp = *s.sample;
    const int N = smp.numFrames;
    const double last = (double) (N - 1);

    const int voices = clampi (s.voices, 1, kMaxUnison);
    const bool layoutChanged = voices != layoutVoices || std::abs (s.detune - layoutDetune) > 1.0e-5f
                            || std::abs (s.blend - layoutBlend) > 1.0e-5f;
    if (layoutChanged)
    {
        const int old = layoutVoices;
        layout.compute (voices, s.detune, s.blend);
        if (! fresh && old >= 1 && voices > old)
            for (int u = old; u < voices; ++u) { pos[u] = pos[0]; dir[u] = dir[0]; done[u] = done[0]; gL[u] = gR[u] = 0.0f; }
        layoutVoices = voices; layoutDetune = s.detune; layoutBlend = s.blend;
    }

    if (fresh)
    {
        const double startFrame = (double) clamp01 (s.start) * last;
        for (int u = 0; u < kMaxUnison; ++u)
        {
            pos[u] = s.reverse ? last - startFrame : startFrame;
            dir[u] = s.reverse ? -1.0f : 1.0f;
            done[u] = false;
        }
    }

    // Loop region, in frames
    double ls = (double) clamp01 (s.loopStart) * last;
    double le = (double) clamp01 (s.loopEnd) * last;
    if (le < ls + 16.0) { le = std::min (last, ls + 16.0); ls = std::max (0.0, le - 16.0); }
    const double loopLen = le - ls;
    double xf = (double) clamp01 (s.xfade) * 0.5 * loopLen;
    xf = std::min (xf, ls);                         // the fade borrows audio from before the loop start
    const bool useXfade = s.loopMode == LoopMode::Forward && ! s.reverse && xf >= 2.0;
    const double xfStart = le - xf;
    const float xfInv = useXfade ? (float) (1.0 / xf) : 0.0f;

    const double baseRate = (double) s.ratio * smp.sampleRate / (double) sr;
    const bool stereo = smp.numChannels > 1;
    const float inv = 1.0f / (float) n;

    for (int u = 0; u < voices; ++u)
    {
        float pl, pr;
        panGains (s.pan + layout.panPos[u] * s.width, pl, pr);
        const float tL = s.level * layout.gain[u] * pl, tR = s.level * layout.gain[u] * pr;
        const float gm = layout.gain[u];
        float gl = fresh ? tL : gL[u], gr = fresh ? tR : gR[u];
        const float dgl = (tL - gl) * inv, dgr = (tR - gr) * inv;
        gL[u] = tL; gR[u] = tR;

        if (done[u])
            continue;

        const double rate = std::min (baseRate * (double) layout.ratio[u], 64.0);
        const int mip = smp.mipForRate (rate);
        const double scale = 1.0 / (double) (1 << mip);
        const float* dL = smp.data (0, mip);
        const float* dR = smp.data (1, mip);
        double p = pos[u];
        float d = dir[u];
        if (p > last) p = last; else if (p < 0.0) p = 0.0;       // the sample may have been swapped for a shorter one

        for (int i = 0; i < n; ++i)
        {
            const double pm = p * scale;
            const int ip = (int) pm;
            const float t = (float) (pm - (double) ip);
            float vl = hermite (dL + ip, t);
            float vr = stereo ? hermite (dR + ip, t) : vl;

            if (useXfade && p >= xfStart)
            {
                const float w = (float) (p - xfStart) * xfInv;
                const double q = (p - loopLen) * scale;
                const int iq = (int) q;
                const float tq = (float) (q - (double) iq);
                const float wl = hermite (dL + iq, tq);
                vl += (wl - vl) * w;
                vr += ((stereo ? hermite (dR + iq, tq) : wl) - vr) * w;
            }

            gl += dgl; gr += dgr;
            outL[i] += vl * gl; outR[i] += vr * gr; raw[i] += 0.5f * (vl + vr) * gm;

            p += rate * (double) d;

            if (s.loopMode == LoopMode::OneShot)
            {
                if (p >= last || p < 0.0) { done[u] = true; p = clamp ((float) p, 0.0f, (float) last); break; }
            }
            else if (s.loopMode == LoopMode::Forward)
            {
                if (d > 0.0f) { if (p >= le) p -= loopLen; }
                else          { if (p < ls)  p += loopLen; }
            }
            else
            {
                if (d > 0.0f && p >= le)      { p = 2.0 * le - p; d = -1.0f; }
                else if (d < 0.0f && p < ls)  { p = 2.0 * ls - p; d = 1.0f; }
            }

            if (p < 0.0) p = 0.0; else if (p > last) p = last;
        }

        pos[u] = p; dir[u] = d;
    }

    shownPos = (float) (pos[0] / last);
    fresh = false;
}

// =============================================================================================
void GranularOsc::noteOn (uint32_t seed) noexcept
{
    rng.seed (seed);
    for (auto& g : grains) g.active = false;
    untilNext = 0.0f;
    scan = 0.0f;
    fresh = true;
}

void GranularOsc::render (float* outL, float* outR, float* raw, int n, const Settings& s) noexcept
{
    std::fill (outL, outL + n, 0.0f);
    std::fill (outR, outR + n, 0.0f);
    std::fill (raw, raw + n, 0.0f);
    if (s.sample == nullptr || s.sample->numFrames < 64 || n <= 0)
        return;

    const SampleData& smp = *s.sample;
    const int N = smp.numFrames;
    const double last = (double) (N - 2);
    const bool stereo = smp.numChannels > 1;
    const double srRatio = smp.sampleRate / (double) sr;
    const auto& hann = hannTable();

    const float density = clamp (s.density, 0.5f, 400.0f);
    const float sizeSec = clamp (s.size, 0.002f, 2.0f);
    const float norm = 1.3f / std::sqrt (std::max (1.0f, density * sizeSec));
    const float interval = sr / density;

    for (auto& g : grains)                                       // the sample may have been swapped for a shorter one
        if (g.active && g.mip >= smp.numMips) g.active = false;

    int i = 0;
    while (i < n)
    {
        if (untilNext <= 0.0f)
        {
            Grain* slot = nullptr;
            for (auto& g : grains) if (! g.active) { slot = &g; break; }

            if (slot != nullptr)
            {
                Grain& g = *slot;
                const float sp = clamp01 (s.spray);
                float p01 = s.position + scan + sp * sp * 0.5f * rng.bi();
                p01 -= std::floor (p01);

                const float pr = clamp01 (s.pitchRand);
                const float semis = pr * pr * 12.0f * rng.bi() + s.detune * 0.5f * rng.bi();
                const bool rev = rng.uni() < s.reverse;
                const double rate = std::min ((double) s.ratio * std::exp2 ((double) semis / 12.0) * srRatio, 64.0);

                g.length = std::max (32, (int) (sizeSec * sr));
                g.mip = smp.mipForRate (rate);
                g.scale = 1.0 / (double) (1 << g.mip);
                g.rate = rev ? -rate : rate;
                g.pos = (double) p01 * last;
                if (rev) g.pos = std::min (last, g.pos + rate * (double) g.length);
                g.age = 0;
                g.peak = 0.05f + 0.9f * clamp01 (s.shape);

                float pl, prr;
                panGains (s.pan + rng.bi() * clamp01 (s.width), pl, prr);
                g.gL = pl * norm; g.gR = prr * norm; g.gM = norm;
                g.active = true;
            }
            untilNext += interval * (0.5f + rng.uni());
        }

        const int run = std::min (n - i, std::max (1, (int) std::ceil (untilNext)));

        for (auto& g : grains)
        {
            if (! g.active) continue;
            const int count = std::min (run, g.length - g.age);
            const float invLen = 1.0f / (float) g.length;
            const float invRise = 1.0f / g.peak, invFall = 1.0f / (1.0f - g.peak);
            const float* dL = smp.data (0, g.mip);
            const float* dR = smp.data (1, g.mip);
            double p = g.pos;
            int age = g.age;
            bool alive = true;

            for (int j = 0; j < count; ++j)
            {
                if (p < 0.0 || p >= last) { alive = false; break; }
                const double pm = p * g.scale;
                const int ip = (int) pm;
                const float t = (float) (pm - (double) ip);
                const float vl = hermite (dL + ip, t);
                const float vr = stereo ? hermite (dR + ip, t) : vl;
                const float x = (float) age * invLen;
                const float w = hann.at (x < g.peak ? x * invRise : (1.0f - x) * invFall);
                outL[i + j] += vl * w * g.gL;
                outR[i + j] += vr * w * g.gR;
                raw[i + j] += 0.5f * (vl + vr) * w * g.gM;
                p += g.rate;
                ++age;
            }

            g.pos = p; g.age = age;
            if (! alive || age >= g.length) g.active = false;
        }

        untilNext -= (float) run;
        i += run;
    }

    // Scan through the sample: a speed of 1 moves at the sample's natural rate.
    scan += s.speed * ((float) n / sr) * (float) (smp.sampleRate / (double) N);
    scan -= std::floor (scan);
    float shown = s.position + scan;
    shownPos = shown - std::floor (shown);

    const float lv0 = fresh ? s.level : levelPrev;
    const float dlv = (s.level - lv0) / (float) n;
    float lv = lv0;
    for (int k = 0; k < n; ++k)
    {
        lv += dlv;
        outL[k] *= lv; outR[k] *= lv;
    }
    levelPrev = s.level;
    fresh = false;
}

// =============================================================================================
void SubOsc::render (float* outL, float* outR, float* raw, int n, int shape, float freq, float level, float pan) noexcept
{
    const float incT = clamp (freq * invSr, 0.0f, 0.45f);
    float pl, pr;
    panGains (pan, pl, pr);
    const float tL = level * pl, tR = level * pr;
    float inc = fresh ? incT : incPrev, gl = fresh ? tL : gLPrev, gr = fresh ? tR : gRPrev;
    const float inv = 1.0f / (float) n;
    const float dInc = (incT - inc) * inv, dgl = (tL - gl) * inv, dgr = (tR - gr) * inv;
    float p = phase;

    for (int i = 0; i < n; ++i)
    {
        inc += dInc;
        p += inc;
        if (p >= 1.0f) p -= 1.0f;

        float v;
        switch (shape)
        {
            case SubShape::Triangle: v = p < 0.25f ? 4.0f * p : (p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f); break;
            case SubShape::Saw:
            {
                float q = p + 0.5f; if (q >= 1.0f) q -= 1.0f;          // zero crossing at phase 0
                v = 2.0f * q - 1.0f - polyBlep (q, inc);
                break;
            }
            case SubShape::Square:
            {
                float q = p + 0.5f; if (q >= 1.0f) q -= 1.0f;
                v = (p < 0.5f ? 1.0f : -1.0f) + polyBlep (p, inc) - polyBlep (q, inc);
                break;
            }
            case SubShape::Pulse:
            {
                float q = p + 0.75f; if (q >= 1.0f) q -= 1.0f;
                v = (p < 0.25f ? 1.0f : -1.0f) + polyBlep (p, inc) - polyBlep (q, inc) + 0.5f;
                break;
            }
            default: v = std::sin (kTwoPiF * p); break;
        }

        gl += dgl; gr += dgr;
        outL[i] = v * gl; outR[i] = v * gr; raw[i] = v;
    }

    phase = p; incPrev = incT; gLPrev = tL; gRPrev = tR;
    fresh = false;
}

// =============================================================================================
void NoiseOsc::noteOn (uint32_t seed) noexcept
{
    chan[0] = Channel();                                 // the colouring filters start from rest
    chan[1] = Channel();
    chan[0].rng.seed (seed * 2654435761u + 1u);
    chan[1].rng.seed (seed * 40503u + 977u);
    fresh = true;
}

float NoiseOsc::Channel::next (int type, float sampleRate, float color) noexcept
{
    const float w = rng.bi();
    auto pinkStep = [this] (float white)
    {
        pink[0] = 0.99886f * pink[0] + white * 0.0555179f;
        pink[1] = 0.99332f * pink[1] + white * 0.0750759f;
        pink[2] = 0.96900f * pink[2] + white * 0.1538520f;
        pink[3] = 0.86650f * pink[3] + white * 0.3104856f;
        pink[4] = 0.55000f * pink[4] + white * 0.5329522f;
        pink[5] = -0.7616f * pink[5] - white * 0.0168980f;
        const float out = (pink[0] + pink[1] + pink[2] + pink[3] + pink[4] + pink[5] + pink[6] + white * 0.5362f) * 0.11f;
        pink[6] = white * 0.115926f;
        return out;
    };

    switch (type)
    {
        case NoiseType::Pink:  return pinkStep (w) * 1.8f;
        case NoiseType::Brown: brown = (brown + 0.02f * w) / 1.02f; return brown * 5.0f;
        case NoiseType::Blue:
        {
            const float pnk = pinkStep (w);
            const float v = (pnk - last) * 3.2f;
            last = pnk;
            return v;
        }
        case NoiseType::Crackle:
            if (rng.uni() < 45.0f / sampleRate) crackle = (rng.uni() < 0.5f ? -1.0f : 1.0f) * (0.4f + 0.6f * rng.uni());
            else crackle *= 0.93f;
            return crackle;
        case NoiseType::Digital:
            if (--holdCount <= 0)
            {
                hold = w;
                holdCount = std::max (1, (int) (sampleRate / (2000.0f * std::exp2 (3.0f * color))));
            }
            return hold;
        default: break;
    }
    return w;
}

void NoiseOsc::render (float* outL, float* outR, float* raw, int n, int type, float level, float pan,
                       float color, float width) noexcept
{
    float pl, pr;
    panGains (pan, pl, pr);
    const float tL = level * pl, tR = level * pr;
    float gl = fresh ? tL : gLPrev, gr = fresh ? tR : gRPrev;
    const float inv = 1.0f / (float) n;
    const float dgl = (tL - gl) * inv, dgr = (tR - gr) * inv;
    width = clamp01 (width);
    color = clamp (color, -1.0f, 1.0f);

    // Colour: a one-pole low-pass (dark) or high-pass (bright) tilt
    const bool tilt = type != NoiseType::Digital && std::abs (color) > 0.01f;
    float coef = 1.0f, makeup = 1.0f;
    if (tilt)
    {
        const float fc = color < 0.0f ? 20000.0f * std::pow (150.0f / 20000.0f, -color) : 20.0f * std::pow (400.0f, color);
        coef = 1.0f - std::exp (-kTwoPiF * std::min (fc, sr * 0.45f) / sr);
        makeup = color < 0.0f ? 1.0f + 2.5f * -color : 1.0f + color;
    }

    for (int i = 0; i < n; ++i)
    {
        float v[2];
        for (int c = 0; c < 2; ++c)
        {
            float x = chan[c].next (type, sr, color);
            if (tilt)
            {
                chan[c].lp += (x - chan[c].lp) * coef;
                x = (color < 0.0f ? chan[c].lp : x - chan[c].lp) * makeup;
            }
            v[c] = x;
        }
        const float right = v[0] + (v[1] - v[0]) * width;
        gl += dgl; gr += dgr;
        outL[i] = v[0] * gl; outR[i] = right * gr; raw[i] = v[0];
    }

    gLPrev = tL; gRPrev = tR;
    fresh = false;
}

} // namespace sol
