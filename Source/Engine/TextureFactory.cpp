#include "TextureFactory.h"
#include "Fft.h"

#include <complex>
#include <mutex>

namespace sol
{
namespace
{
constexpr double kRate = 48000.0;

struct Stereo
{
    std::vector<float> l, r;
    explicit Stereo (int n = 0) : l ((size_t) n, 0.0f), r ((size_t) n, 0.0f) {}
    int size() const noexcept { return (int) l.size(); }
};

void normalise (Stereo& s, float targetRms, float maxPeak)
{
    double sum = 0.0; float peak = 0.0f;
    for (int i = 0; i < s.size(); ++i)
    {
        sum += (double) s.l[(size_t) i] * s.l[(size_t) i] + (double) s.r[(size_t) i] * s.r[(size_t) i];
        peak = std::max ({ peak, std::abs (s.l[(size_t) i]), std::abs (s.r[(size_t) i]) });
    }
    if (peak <= 0.0f) return;
    const float rms = (float) std::sqrt (sum / (2.0 * std::max (1, s.size())));
    const float g = std::min (targetRms / std::max (rms, 1.0e-9f), maxPeak / peak);
    for (auto& v : s.l) v *= g;
    for (auto& v : s.r) v *= g;
}

// Gives both channels the same energy, so no sample leans to one side.
void centre (Stereo& s)
{
    double el = 0.0, er = 0.0;
    for (int i = 0; i < s.size(); ++i)
    {
        el += (double) s.l[(size_t) i] * s.l[(size_t) i];
        er += (double) s.r[(size_t) i] * s.r[(size_t) i];
    }
    if (el <= 0.0 || er <= 0.0) return;
    const double mean = std::sqrt (0.5 * (el + er));
    const float gl = (float) (mean / std::sqrt (el)), gr = (float) (mean / std::sqrt (er));
    for (auto& v : s.l) v *= gl;
    for (auto& v : s.r) v *= gr;
}

// One-shots are scaled to a peak instead: their loudness lives in the attack.
void normalisePeak (Stereo& s, float peakTarget)
{
    float peak = 0.0f;
    for (int i = 0; i < s.size(); ++i) peak = std::max ({ peak, std::abs (s.l[(size_t) i]), std::abs (s.r[(size_t) i]) });
    if (peak <= 0.0f) return;
    const float g = peakTarget / peak;
    for (auto& v : s.l) v *= g;
    for (auto& v : s.r) v *= g;
}

void fadeIn (Stereo& s, int samples)
{
    for (int i = 0; i < samples && i < s.size(); ++i)
    {
        const float g = (float) i / (float) samples;
        s.l[(size_t) i] *= g;
        s.r[(size_t) i] *= g;
    }
}

void fadeOut (Stereo& s, int samples)
{
    const int n = s.size();
    for (int i = 0; i < samples && i < n; ++i)
    {
        const float g = (float) i / (float) samples;
        s.l[(size_t) (n - 1 - i)] *= g;
        s.r[(size_t) (n - 1 - i)] *= g;
    }
}

// -------------------------------------------------------------------------------------------
// Spectral pad synthesis: every partial is smeared into a narrow band of sine components with
// random phases, and one inverse FFT turns the whole spectrum into a seamless loop. The band
// width is what makes it sound like an ensemble rather than one static waveform.
// -------------------------------------------------------------------------------------------
struct Partial { double freq, amp, bwHz; };

struct Formant { double freq, bw, gain; };

double formantGain (double f, const Formant* fm, int count, double floorLevel = 0.03)
{
    double g = floorLevel;
    for (int i = 0; i < count; ++i)
    {
        const double d = (f - fm[i].freq) / fm[i].bw;
        g += fm[i].gain * std::exp (-d * d);
    }
    return g;
}

template <typename NoiseFn>
Stereo padSynth (int order, const std::vector<Partial>& partials, NoiseFn&& noise, uint32_t seed, double spread)
{
    const int n = 1 << order;
    const int half = n / 2;
    const double binHz = kRate / (double) n;
    std::vector<float> mag ((size_t) half, 0.0f);

    for (const auto& p : partials)
    {
        if (p.amp <= 0.0 || p.freq <= 0.0 || p.freq >= kRate * 0.45) continue;
        const double centre = p.freq / binHz;
        const double bw = std::max (p.bwHz / binHz, 0.6);
        const int lo = std::max (1, (int) (centre - 4.0 * bw)), hi = std::min (half - 1, (int) (centre + 4.0 * bw) + 1);
        const double scale = p.amp / std::sqrt (bw);        // equal energy whatever the band width
        for (int b = lo; b <= hi; ++b)
        {
            const double d = ((double) b - centre) / bw;
            mag[(size_t) b] += (float) (scale * std::exp (-d * d));
        }
    }

    for (int b = 1; b < half; ++b)
    {
        const double a = noise ((double) b * binHz);
        if (a > 0.0) mag[(size_t) b] += (float) a;
    }

    Stereo out (n);
    std::vector<std::complex<float>> buf ((size_t) n);
    std::vector<float> phase ((size_t) half);
    Rng rng (seed);
    for (auto& ph : phase) ph = rng.uni() * kTwoPiF;

    for (int c = 0; c < 2; ++c)
    {
        buf[0] = 0.0f;
        buf[(size_t) half] = 0.0f;
        for (int b = 1; b < half; ++b)
        {
            const float ph = phase[(size_t) b] + (c == 1 ? (float) spread * rng.bi() * kPiF : 0.0f);
            const std::complex<float> v (mag[(size_t) b] * std::cos (ph), mag[(size_t) b] * std::sin (ph));
            buf[(size_t) b] = v;
            buf[(size_t) (n - b)] = std::conj (v);
        }
        fft (buf.data(), n, true);
        auto& dst = c == 0 ? out.l : out.r;
        for (int i = 0; i < n; ++i) dst[(size_t) i] = buf[(size_t) i].real();
    }
    return out;
}

auto noNoise = [] (double) { return 0.0; };

double cents (double c) { return std::exp2 (c / 1200.0) - 1.0; }

// Harmonic series with a per-harmonic amplitude function.
template <typename AmpFn>
std::vector<Partial> harmonics (double f0, double bwCents, double bwGrowth, AmpFn&& amp, int maxHarmonic = 160)
{
    std::vector<Partial> p;
    for (int h = 1; h <= maxHarmonic; ++h)
    {
        const double f = f0 * h;
        if (f > 18000.0) break;
        const double a = amp (h, f);
        if (a > 1.0e-5) p.push_back ({ f, a, cents (bwCents) * f0 * std::pow ((double) h, bwGrowth) });
    }
    return p;
}

// -------------------------------------------------------------------------------------------
// Modal synthesis for struck and plucked one-shots: a sum of decaying sine partials.
// -------------------------------------------------------------------------------------------
struct Mode { double freq, amp, decay, pan; };   // decay: seconds to fall by 60 dB

void addModes (Stereo& s, const std::vector<Mode>& modes, uint32_t seed)
{
    Rng rng (seed);
    const int n = s.size();
    for (const auto& m : modes)
    {
        if (m.freq >= kRate * 0.45 || m.amp == 0.0) continue;
        const double w = kTwoPi * m.freq / kRate;
        const double r = std::pow (10.0, -3.0 / (std::max (m.decay, 0.01) * kRate));
        const double cr = r * std::cos (w), sr = r * std::sin (w);
        const double ph = (double) rng.uni() * 0.6;
        double re = m.amp * std::sin (ph), im = m.amp * std::cos (ph);       // output = re; starts near zero
        const float gl = (float) std::sqrt (0.5 * (1.0 - m.pan)), gr = (float) std::sqrt (0.5 * (1.0 + m.pan));
        for (int i = 0; i < n; ++i)
        {
            s.l[(size_t) i] += (float) re * gl;
            s.r[(size_t) i] += (float) re * gr;
            const double t = re * cr + im * sr;
            im = im * cr - re * sr;
            re = t;
        }
    }
}

// A short filtered noise burst: the sound of the mallet, hammer or pick.
void addStrike (Stereo& s, double lengthSeconds, double brightnessHz, double amp, uint32_t seed)
{
    Rng rng (seed);
    const int n = std::min (s.size(), (int) (lengthSeconds * kRate));
    const double a = 1.0 - std::exp (-kTwoPi * brightnessHz / kRate);
    double lpL = 0.0, lpR = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double env = std::pow (1.0 - (double) i / (double) n, 3.0);
        lpL += a * ((double) rng.bi() - lpL);
        lpR += a * ((double) rng.bi() - lpR);
        s.l[(size_t) i] += (float) (lpL * env * amp);
        s.r[(size_t) i] += (float) (lpR * env * amp);
    }
}

// -------------------------------------------------------------------------------------------
// The library
// -------------------------------------------------------------------------------------------
const double kC2 = 65.406391, kC3 = 130.812783, kC4 = 261.625565;
constexpr int kPadOrder = 18;        // 262144 frames, 5.46 s

Stereo analogStrings()
{
    const Formant body[] = { { 500.0, 400.0, 0.6 }, { 2600.0, 1400.0, 0.5 } };
    return padSynth (kPadOrder, harmonics (kC3, 22.0, 1.0, [&] (int h, double f) { return formantGain (f, body, 2, 0.35) / h; }), noNoise, 11, 0.9);
}

Stereo choir (const Formant* fm, int count, uint32_t seed, double breath)
{
    auto partials = harmonics (kC3, 38.0, 0.9, [&] (int h, double f) { return formantGain (f, fm, count, 0.012) / std::pow ((double) h, 0.75); });
    return padSynth (kPadOrder, partials, [&] (double f) { return breath * formantGain (f, fm, count, 0.01) * std::exp (-f / 9000.0); }, seed, 1.0);
}

Stereo choirAah()
{
    const Formant fm[] = { { 800.0, 110.0, 1.0 }, { 1150.0, 130.0, 0.63 }, { 2900.0, 200.0, 0.14 }, { 3900.0, 260.0, 0.07 }, { 4950.0, 300.0, 0.02 } };
    return choir (fm, 5, 21, 0.0015);
}

Stereo choirOoh()
{
    const Formant fm[] = { { 350.0, 90.0, 1.0 }, { 700.0, 110.0, 0.3 }, { 2700.0, 200.0, 0.06 }, { 3800.0, 260.0, 0.03 }, { 4950.0, 300.0, 0.01 } };
    return choir (fm, 5, 22, 0.0012);
}

Stereo vocalMist()
{
    const Formant fm[] = { { 600.0, 160.0, 1.0 }, { 1700.0, 260.0, 0.4 }, { 2800.0, 320.0, 0.2 }, { 3900.0, 400.0, 0.1 } };
    return choir (fm, 4, 23, 0.012);
}

Stereo warmPad()
{
    return padSynth (kPadOrder, harmonics (kC3, 34.0, 1.0, [] (int h, double) { return 1.0 / std::pow ((double) h, 1.55); }), noNoise, 31, 1.0);
}

Stereo glassPad()
{
    std::vector<Partial> p;
    const double ratios[] = { 1.0, 2.0, 2.76, 4.0, 5.404, 6.0, 8.933, 11.34, 13.0, 16.0, 18.64, 24.0 };
    const double amps[]   = { 1.0, 0.45, 0.5, 0.2, 0.34, 0.12, 0.22, 0.12, 0.08, 0.06, 0.05, 0.03 };
    for (int i = 0; i < 12; ++i)
        p.push_back ({ kC3 * 2.0 * ratios[i], amps[i], cents (7.0) * kC3 * 2.0 * std::sqrt (ratios[i]) });
    return padSynth (kPadOrder, p, noNoise, 41, 1.0);
}

Stereo bowedMetal()
{
    std::vector<Partial> p;
    for (int k = 1; k <= 28; ++k)
    {
        const double ratio = std::pow ((double) k, 1.43) * (1.0 + 0.012 * std::sin (k * 2.7));
        p.push_back ({ kC3 * ratio, 1.0 / std::pow ((double) k, 0.85), cents (4.0 + 0.5 * k) * kC3 * ratio });
    }
    return padSynth (kPadOrder, p, [] (double f) { return 0.0006 * std::exp (-f / 5000.0); }, 51, 1.0);
}

Stereo organHall()
{
    const double draw[] = { 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 5.0, 6.0, 8.0 };
    const double amps[] = { 0.7, 1.0, 0.55, 0.8, 0.35, 0.5, 0.15, 0.2, 0.3 };
    std::vector<Partial> p;
    for (int i = 0; i < 9; ++i) p.push_back ({ kC3 * draw[i], amps[i], cents (5.0) * kC3 * draw[i] });
    return padSynth (kPadOrder, p, noNoise, 61, 0.8);
}

Stereo deepDrone()
{
    auto p = harmonics (kC2, 14.0, 1.25, [] (int h, double) { return ((h & 1) ? 1.0 : 0.45) / std::pow ((double) h, 1.2); }, 120);
    return padSynth (kPadOrder, p, [] (double f) { return 0.0012 * std::exp (-std::abs (std::log2 (std::max (f, 20.0) / 420.0)) * 1.6); }, 71, 1.0);
}

Stereo shimmer()
{
    std::vector<Partial> p;
    for (int oct = 0; oct < 7; ++oct)
    {
        const double f = kC3 * std::exp2 ((double) oct);
        const double a = std::exp (-std::abs (oct - 3.5) * 0.45);
        p.push_back ({ f, a, cents (18.0) * f });
        p.push_back ({ f * 1.4983, a * 0.42, cents (18.0) * f * 1.4983 });        // fifths
        p.push_back ({ f * 1.2599, a * 0.12, cents (18.0) * f * 1.2599 });        // a hint of thirds
    }
    return padSynth (kPadOrder, p, [] (double f) { return f > 5000.0 ? 0.0005 * std::exp (-(f - 5000.0) / 6000.0) : 0.0; }, 81, 1.0);
}

Stereo brassEnsemble()
{
    const Formant body[] = { { 950.0, 650.0, 1.0 }, { 2400.0, 900.0, 0.35 } };
    return padSynth (kPadOrder, harmonics (kC3, 16.0, 1.0, [&] (int h, double f) { return formantGain (f, body, 2, 0.05) / std::pow ((double) h, 0.6); }), noNoise, 91, 0.8);
}

Stereo hollowReed()
{
    const Formant body[] = { { 1300.0, 700.0, 1.0 } };
    return padSynth (kPadOrder, harmonics (kC3, 18.0, 1.0, [&] (int h, double f) { return (h & 1) ? formantGain (f, body, 1, 0.25) / h : 0.02 / h; }), noNoise, 101, 0.7);
}

// ---- atmospheres ----
template <typename EnvFn>
void modulate (Stereo& s, EnvFn&& env)
{
    const int n = s.size();
    for (int i = 0; i < n; ++i)
    {
        const double t = (double) i / (double) n;        // 0..1 over the loop
        s.l[(size_t) i] *= (float) env (t, 0);
        s.r[(size_t) i] *= (float) env (t, 1);
    }
}

Stereo air()
{
    return padSynth (kPadOrder, {}, [] (double f) { return std::exp (-std::abs (std::log2 (std::max (f, 20.0) / 6500.0)) * 1.1); }, 111, 1.0);
}

Stereo wind()
{
    auto s = padSynth (kPadOrder, {}, [] (double f) { return std::exp (-std::abs (std::log2 (std::max (f, 20.0) / 700.0)) * 1.5); }, 121, 1.0);
    auto whistle = padSynth (kPadOrder, {}, [] (double f) { const double d = std::log2 (std::max (f, 20.0) / 1900.0) * 9.0; return std::exp (-d * d); }, 122, 1.0);
    modulate (s, [] (double t, int c) { return 0.55 + 0.3 * std::sin (kTwoPi * (2.0 * t + 0.13 * c)) + 0.15 * std::sin (kTwoPi * (5.0 * t + 0.4 + 0.2 * c)); });
    modulate (whistle, [] (double t, int c) { const double m = 0.5 + 0.5 * std::sin (kTwoPi * (3.0 * t + 0.25 * c)); return 0.5 * m * m * m; });
    for (int i = 0; i < s.size(); ++i) { s.l[(size_t) i] += whistle.l[(size_t) i]; s.r[(size_t) i] += whistle.r[(size_t) i]; }
    return s;
}

Stereo ocean()
{
    auto s = padSynth (kPadOrder, {}, [] (double f) { return std::pow (std::max (f, 30.0) / 200.0, -0.55) * (f < 9000.0 ? 1.0 : std::exp (-(f - 9000.0) / 3000.0)); }, 131, 1.0);
    modulate (s, [] (double t, int c)
    {
        const double ph = t + 0.04 * c;
        const double wave = 0.5 - 0.5 * std::cos (kTwoPi * ph);                  // one long swell per loop
        return 0.2 + 0.8 * std::pow (wave, 2.2);
    });
    return s;
}

Stereo rain()
{
    const int n = 1 << kPadOrder;
    auto s = padSynth (kPadOrder, {}, [] (double f) { return 0.5 * std::exp (-std::abs (std::log2 (std::max (f, 20.0) / 5000.0)) * 0.9); }, 141, 1.0);
    normalise (s, 0.035f, 0.5f);
    Rng rng (142);
    for (int d = 0; d < 900; ++d)                                               // individual drops, wrapped around the loop
    {
        const int at = (int) (rng.uni() * (float) n);
        const double f = 1500.0 + 6000.0 * rng.uni() * rng.uni();
        const double amp = 0.05 + 0.3 * std::pow ((double) rng.uni(), 3.0);
        const double pan = rng.bi();
        const int len = 300 + (int) (rng.uni() * 900.0f);
        const double w = kTwoPi * f / kRate;
        for (int i = 0; i < len; ++i)
        {
            const double env = std::exp (-6.0 * (double) i / (double) len);
            const float v = (float) (amp * env * std::sin (w * i));
            const size_t idx = (size_t) ((at + i) & (n - 1));
            s.l[idx] += v * (float) std::sqrt (0.5 * (1.0 - pan));
            s.r[idx] += v * (float) std::sqrt (0.5 * (1.0 + pan));
        }
    }
    return s;
}

Stereo vinyl()
{
    const int n = 1 << kPadOrder;
    auto s = padSynth (kPadOrder, { { 50.0, 0.004, 0.6 }, { 100.0, 0.002, 0.6 }, { 150.0, 0.001, 0.6 } },
                       [] (double f) { return 0.00002 * std::pow (std::max (f, 30.0) / 1000.0, -0.4); }, 151, 0.6);
    normalise (s, 0.02f, 0.5f);
    Rng rng (152);
    for (int c = 0; c < 420; ++c)                                               // crackles and pops
    {
        const int at = (int) (rng.uni() * (float) n);
        const bool pop = rng.uni() < 0.06f;
        const double amp = pop ? 0.5 + 0.4 * rng.uni() : 0.04 + 0.25 * std::pow ((double) rng.uni(), 2.5);
        const int len = pop ? 90 : 12 + (int) (rng.uni() * 20.0f);
        const double pan = rng.bi() * 0.7;
        const double sign = rng.uni() < 0.5f ? -1.0 : 1.0;
        for (int i = 0; i < len; ++i)
        {
            const double x = (double) i / (double) len;
            const float v = (float) (sign * amp * std::exp (-7.0 * x) * std::cos (kPi * x * (pop ? 3.0 : 1.0)));
            const size_t idx = (size_t) ((at + i) & (n - 1));
            s.l[idx] += v * (float) std::sqrt (0.5 * (1.0 - pan));
            s.r[idx] += v * (float) std::sqrt (0.5 * (1.0 + pan));
        }
    }
    return s;
}

// ---- one-shots ----
Stereo bell()
{
    Stereo s ((int) (kRate * 5.0));
    const double ratios[] = { 0.5, 1.0, 1.183, 1.506, 2.0, 2.514, 2.662, 3.011, 4.166, 5.433, 6.796, 8.215 };
    const double amps[]   = { 0.35, 1.0, 0.55, 0.45, 0.7, 0.3, 0.28, 0.22, 0.2, 0.13, 0.09, 0.06 };
    std::vector<Mode> m;
    for (int i = 0; i < 12; ++i)
        for (int k = 0; k < 2; ++k)                                             // doubled, slightly detuned: slow beating
            m.push_back ({ kC4 * ratios[i] * (1.0 + (k ? 0.0011 : -0.0007) * (1 + i % 3)), amps[i] * 0.5,
                           5.5 / (1.0 + 0.45 * ratios[i]), (k ? 0.5 : -0.5) * (0.3 + 0.05 * i) });
    addModes (s, m, 201);
    addStrike (s, 0.012, 7000.0, 0.5, 202);
    fadeOut (s, 2400);
    return s;
}

Stereo kalimba()
{
    Stereo s ((int) (kRate * 2.5));
    addModes (s, { { kC4, 1.0, 2.2, 0.0 }, { kC4 * 2.0, 0.06, 1.0, -0.2 }, { kC4 * 5.37, 0.22, 0.25, 0.25 }, { kC4 * 6.27, 0.12, 0.18, -0.3 },
                   { kC4 * 9.9, 0.06, 0.09, 0.1 }, { kC4 * 0.5, 0.05, 0.6, 0.0 } }, 211);
    addStrike (s, 0.006, 5000.0, 0.35, 212);
    fadeOut (s, 2400);
    return s;
}

Stereo marimba()
{
    Stereo s ((int) (kRate * 2.0));
    addModes (s, { { kC4, 1.0, 1.3, 0.0 }, { kC4 * 3.93, 0.28, 0.3, -0.2 }, { kC4 * 9.6, 0.09, 0.1, 0.2 }, { kC4 * 0.995, 0.3, 1.1, 0.3 },
                   { kC4 * 2.0, 0.04, 0.5, -0.1 } }, 221);
    addStrike (s, 0.008, 2500.0, 0.3, 222);
    fadeOut (s, 2400);
    return s;
}

Stereo musicBox()
{
    Stereo s ((int) (kRate * 3.5));
    const double f = kC4 * 2.0;
    addModes (s, { { f, 1.0, 3.0, -0.1 }, { f * 1.002, 0.5, 2.6, 0.2 }, { f * 3.02, 0.3, 1.2, 0.3 }, { f * 5.94, 0.2, 0.6, -0.3 },
                   { f * 9.8, 0.1, 0.3, 0.1 }, { f * 14.7, 0.05, 0.18, -0.15 } }, 231);
    addStrike (s, 0.004, 9000.0, 0.3, 232);
    fadeOut (s, 2400);
    return s;
}

Stereo glassHit()
{
    Stereo s ((int) (kRate * 4.0));
    std::vector<Mode> m;
    Rng rng (241);
    for (int k = 1; k <= 22; ++k)
    {
        const double ratio = 1.0 + 0.71 * (k - 1) + 0.045 * (k - 1) * (k - 1) + 0.03 * rng.bi();
        m.push_back ({ kC4 * 2.0 * ratio, 1.0 / (1.0 + 0.35 * k), 3.8 / (1.0 + 0.3 * k), (double) rng.bi() * 0.6 });
    }
    addModes (s, m, 242);
    addStrike (s, 0.003, 12000.0, 0.5, 243);
    fadeOut (s, 2400);
    return s;
}

Stereo feltPiano()
{
    Stereo s ((int) (kRate * 5.0));
    std::vector<Mode> m;
    constexpr double B = 0.00035;                                               // string stiffness
    for (int h = 1; h <= 44; ++h)
    {
        const double f = kC4 * h * std::sqrt (1.0 + B * h * h);
        const double amp = std::exp (-(double) h / 7.5) / std::pow ((double) h, 0.35) * (1.0 - 0.6 * std::exp (-std::pow ((h - 8.0) / 1.2, 2.0)));
        const double decay = 6.5 / (1.0 + 0.22 * h);
        m.push_back ({ f * 0.99965, amp * 0.5, decay, -0.25 });                  // two strings a fraction of a cent apart
        m.push_back ({ f * 1.00035, amp * 0.5, decay * 0.92, 0.25 });
    }
    addModes (s, m, 251);
    addStrike (s, 0.02, 900.0, 0.22, 252);
    fadeOut (s, 4800);
    return s;
}

// Karplus-Strong string with a two-point average loop filter and a pick-position comb.
Stereo pluckedString()
{
    Stereo s ((int) (kRate * 4.0));
    for (int c = 0; c < 2; ++c)
    {
        Rng rng (261);                                                           // the same pluck in both channels
        const double period = kRate / (kC4 * (c ? 1.0006 : 0.9994));
        const int len = (int) (period - 0.6);                                    // the averaging filter adds half a sample
        const double frac = period - 0.5 - (double) len;                         // 0.1 .. 1.1, made up by an all-pass
        const double ap = (1.0 - frac) / (1.0 + frac);
        std::vector<double> line ((size_t) len);
        double lp = 0.0;
        for (auto& v : line) { lp += 0.45 * ((double) rng.bi() - lp); v = lp; }
        const int pick = std::max (1, len / 5);
        for (int i = len - 1; i >= pick; --i) line[(size_t) i] -= line[(size_t) (i - pick)];

        auto& out = c == 0 ? s.l : s.r;
        double prev = 0.0, apX = 0.0, apY = 0.0;
        int idx = 0;
        for (int i = 0; i < s.size(); ++i)
        {
            const double x = line[(size_t) idx];
            out[(size_t) i] = (float) x;
            const double avg = 0.5 * (x + prev) * 0.9985;
            prev = x;
            const double y = ap * avg + apX - ap * apY;
            apX = avg; apY = y;
            line[(size_t) idx] = y;
            if (++idx >= len) idx = 0;
        }
    }
    fadeOut (s, 4800);
    return s;
}

struct Def
{
    FactorySampleInfo info;
    Stereo (*build)();
    bool oneShot;
};

const Def kDefs[] = {
    { { "Analog Strings", "Pads",        48.0f, true }, analogStrings, false },
    { { "Warm Pad",       "Pads",        48.0f, true }, warmPad,       false },
    { { "Glass Pad",      "Pads",        60.0f, true }, glassPad,      false },
    { { "Shimmer",        "Pads",        48.0f, true }, shimmer,       false },
    { { "Organ Hall",     "Pads",        48.0f, true }, organHall,     false },
    { { "Brass Ensemble", "Pads",        48.0f, true }, brassEnsemble, false },
    { { "Hollow Reed",    "Pads",        48.0f, true }, hollowReed,    false },
    { { "Bowed Metal",    "Pads",        48.0f, true }, bowedMetal,    false },
    { { "Deep Drone",     "Pads",        36.0f, true }, deepDrone,     false },
    { { "Choir Aah",      "Voices",      48.0f, true }, choirAah,      false },
    { { "Choir Ooh",      "Voices",      48.0f, true }, choirOoh,      false },
    { { "Vocal Mist",     "Voices",      48.0f, true }, vocalMist,     false },
    { { "Air",            "Atmospheres", 60.0f, true }, air,           false },
    { { "Wind",           "Atmospheres", 60.0f, true }, wind,          false },
    { { "Ocean",          "Atmospheres", 60.0f, true }, ocean,         false },
    { { "Rain",           "Atmospheres", 60.0f, true }, rain,          false },
    { { "Vinyl",          "Atmospheres", 60.0f, true }, vinyl,         false },
    { { "Felt Piano",     "Keys",        60.0f, false }, feltPiano,    true },
    { { "Bell",           "Keys",        60.0f, false }, bell,         true },
    { { "Music Box",      "Keys",        72.0f, false }, musicBox,     true },
    { { "Kalimba",        "Keys",        60.0f, false }, kalimba,      true },
    { { "Marimba",        "Keys",        60.0f, false }, marimba,      true },
    { { "Glass Hit",      "Keys",        72.0f, false }, glassHit,     true },
    { { "Plucked String", "Keys",        60.0f, false }, pluckedString, true },
};

constexpr int kNumDefs = (int) (sizeof (kDefs) / sizeof (kDefs[0]));
} // namespace

// ---------------------------------------------------------------------------------------------
int numFactorySamples() noexcept { return kNumDefs; }

const FactorySampleInfo& factorySampleInfo (int index) noexcept
{
    return kDefs[clampi (index, 0, kNumDefs - 1)].info;
}

int findFactorySample (const std::string& name) noexcept
{
    for (int i = 0; i < kNumDefs; ++i)
        if (name == kDefs[i].info.name) return i;
    return -1;
}

SamplePtr buildFactorySample (int index)
{
    static std::mutex mutex;
    static std::weak_ptr<const SampleData> cache[kNumDefs];

    if (index < 0 || index >= kNumDefs)
        return {};

    std::lock_guard<std::mutex> lock (mutex);
    if (auto existing = cache[index].lock())
        return existing;

    const Def& d = kDefs[index];
    Stereo s = d.build();
    centre (s);
    if (d.oneShot) { fadeIn (s, 24); normalisePeak (s, 0.9f); }
    else           normalise (s, 0.16f, 0.95f);

    auto sample = SampleData::create (d.info.name, std::string ("factory:") + d.info.name, kRate, s.l.data(), s.r.data(), s.size());
    sample->rootNote = d.info.rootNote;
    sample->loopable = d.info.loopable;
    cache[index] = sample;
    return sample;
}

} // namespace sol
