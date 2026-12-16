#include "WavetableFactory.h"

#include <complex>

namespace sol
{
namespace
{
using Normalize = Wavetable::Normalize;
using cplx = std::complex<double>;
constexpr int H = Spectrum::kMaxH;

inline double alt (int h) noexcept      { return (h & 1) ? 1.0 : -1.0; }                     // (-1)^(h+1)
inline double frac (double x) noexcept  { return x - std::floor (x); }
inline double lorentz (double x) noexcept { return 1.0 / std::sqrt (1.0 + x * x); }
inline double gauss (double x) noexcept { return std::exp (-0.5 * x * x); }
inline double mix (double a, double b, double t) noexcept { return a + (b - a) * t; }
inline double smooth01 (double x) noexcept { x = x < 0.0 ? 0.0 : (x > 1.0 ? 1.0 : x); return x * x * (3.0 - 2.0 * x); }

// ---- classic shapes, as exact Fourier series (zero-crossing at phase 0) -----------------------
void addSaw (Spectrum& sp, double amp)
{
    for (int h = 1; h <= H; ++h) sp.sine (h, amp * (2.0 / kPi) * alt (h) / h);
}

void addSquare (Spectrum& sp, double amp)
{
    for (int h = 1; h <= H; h += 2) sp.sine (h, amp * (4.0 / kPi) / h);
}

void addTriangle (Spectrum& sp, double amp)
{
    for (int h = 1; h <= H; h += 2)
        sp.sine (h, amp * (8.0 / (kPi * kPi)) / ((double) h * h) * ((((h - 1) / 2) % 2 == 0) ? 1.0 : -1.0));
}

void addPulse (Spectrum& sp, double duty, double amp)
{
    for (int h = 1; h <= H; ++h)
    {
        const double k = amp * 2.0 / (kPi * h);
        sp.cosine (h, k * std::sin (kTwoPi * h * duty));
        sp.sine (h, k * (1.0 - std::cos (kTwoPi * h * duty)));
    }
}

// Multiplies every harmonic by a complex response (magnitude and phase).
template <typename Fn> void applyResponse (Spectrum& sp, Fn&& response)
{
    for (int h = 1; h <= H; ++h)
    {
        cplx p (sp.c[(size_t) h], -sp.s[(size_t) h]);
        p *= response (h);
        sp.c[(size_t) h] = p.real();
        sp.s[(size_t) h] = -p.imag();
    }
}

inline cplx lowpass2 (double x, double q) noexcept  { return 1.0 / cplx (1.0 - x * x, x / q); }
inline cplx highpass2 (double x, double q) noexcept { return (-x * x) / cplx (1.0 - x * x, x / q); }
inline cplx bandpass2 (double x, double q) noexcept { return cplx (0.0, x / q) / cplx (1.0 - x * x, x / q); }

// ---- vowels -----------------------------------------------------------------------------------
struct Formant { double f, db, bw; };
using Vowel = std::array<Formant, 5>;

const Vowel vowelA {{ { 600, 0, 60 },  { 1040, -7, 70 },  { 2250, -9, 110 },  { 2450, -9, 120 },  { 2750, -20, 130 } }};
const Vowel vowelE {{ { 400, 0, 40 },  { 1620, -12, 80 }, { 2400, -9, 100 },  { 2800, -12, 120 }, { 3100, -18, 120 } }};
const Vowel vowelI {{ { 250, 0, 60 },  { 1750, -30, 90 }, { 2600, -16, 100 }, { 3050, -22, 120 }, { 3340, -28, 120 } }};
const Vowel vowelO {{ { 400, 0, 40 },  { 750, -11, 80 },  { 2400, -21, 100 }, { 2600, -20, 120 }, { 2900, -40, 120 } }};
const Vowel vowelU {{ { 350, 0, 40 },  { 600, -20, 80 },  { 2400, -32, 100 }, { 2675, -28, 120 }, { 2950, -36, 120 } }};

Vowel blendVowel (const Vowel& a, const Vowel& b, double t)
{
    Vowel v;
    for (size_t i = 0; i < 5; ++i)
    {
        v[i].f  = a[i].f * std::pow (b[i].f / a[i].f, t);
        v[i].db = mix (a[i].db, b[i].db, t);
        v[i].bw = mix (a[i].bw, b[i].bw, t);
    }
    return v;
}

Vowel vowelSequence (const Vowel* const* seq, int count, double t)
{
    const double x = t * (count - 1);
    const int i = std::min ((int) x, count - 2);
    return blendVowel (*seq[i], *seq[i + 1], smooth01 (x - i));
}

double vowelGain (const Vowel& v, double freq, double bwScale, double freqScale = 1.0)
{
    double g = 0.0;
    for (const auto& f : v)
        g += std::pow (10.0, f.db / 20.0) * lorentz ((freq - f.f * freqScale) / (f.bw * bwScale));
    return g;
}

// ---- table definitions ------------------------------------------------------------------------
struct Def
{
    const char* name;
    const char* category;
    int frames;
    Normalize norm;
    void (*gen) (Spectrum&, double t, int frame);
    bool align = false;     // keep only the magnitudes and give every frame the same phases, so
                            // that morphing between frames never cancels harmonics
};

const Def defs[] =
{
    // =========================================== Basic ===========================================
    { "Basic Shapes", "Basic", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double seg = t * 4.0;
        if (seg < 1.0)       { sp.sine (1, 1.0 - seg); addTriangle (sp, seg); }
        else if (seg < 2.0)  { addTriangle (sp, 2.0 - seg); addSaw (sp, seg - 1.0); }
        else if (seg < 3.0)  { addSaw (sp, 3.0 - seg); addSquare (sp, seg - 2.0); }
        else                 { addPulse (sp, 0.5 - 0.4 * (seg - 3.0), 1.0); }
    } },

    { "Sine", "Basic", 1, Normalize::Loudness, [] (Spectrum& sp, double, int) { sp.sine (1, 1.0); } },
    { "Triangle", "Basic", 1, Normalize::Loudness, [] (Spectrum& sp, double, int) { addTriangle (sp, 1.0); } },
    { "Saw", "Basic", 1, Normalize::Loudness, [] (Spectrum& sp, double, int) { addSaw (sp, 1.0); } },
    { "Square", "Basic", 1, Normalize::Loudness, [] (Spectrum& sp, double, int) { addSquare (sp, 1.0); } },

    { "Pulse Width", "Basic", 128, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        addPulse (sp, 0.5 - 0.47 * t, 1.0);
    } },

    { "Saw Build", "Basic", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double n = std::pow (2.0, 10.0 * t);
        addSaw (sp, 1.0);
        sp.shape ([n] (int h) { return std::clamp (n + 1.0 - h, 0.0, 1.0); });
    } },

    { "Square Build", "Basic", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double n = std::pow (2.0, 10.0 * t);
        addSquare (sp, 1.0);
        sp.shape ([n] (int h) { return std::clamp (n + 1.0 - h, 0.0, 1.0); });
    } },

    { "Tri to Saw", "Basic", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double peak = 0.5 - 0.48 * t;
        sp.fromFunction ([peak] (double p)
        {
            p = frac (p + peak * 0.5);
            return p < peak ? -1.0 + 2.0 * p / peak : 1.0 - 2.0 * (p - peak) / (1.0 - peak);
        });
    } },

    { "Sine Octaves", "Basic", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        for (int k = 0; k <= 7; ++k)
            sp.sine (1 << k, gauss ((k - 7.0 * t) / 0.9) + (k == 0 ? 0.35 : 0.0));
    } },

    { "Dual Saw", "Basic", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double d = 0.5 * t;
        for (int h = 1; h <= H; ++h)
        {
            const double a = (2.0 / kPi) * alt (h) / h;
            sp.sine (h, a);
            sp.polar (h, a, kTwoPi * h * d);
        }
    }, true },

    // =========================================== Analog ==========================================
    { "Analog Saw", "Analog", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double hc = 2.0 * std::pow (2.0, 9.0 * t);
        addSaw (sp, 1.0);
        applyResponse (sp, [hc] (int h) { return 1.0 / cplx (1.0, h / hc); });
    } },

    { "Analog Square", "Analog", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double hc = 2.0 * std::pow (2.0, 9.0 * t);
        addPulse (sp, 0.48, 1.0);
        applyResponse (sp, [hc] (int h) { return 1.0 / cplx (1.0, h / hc); });
    } },

    { "Resonant Saw", "Analog", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double hc = 1.2 * std::pow (2.0, 6.8 * t);
        addSaw (sp, 1.0);
        applyResponse (sp, [hc] (int h) { return lowpass2 (h / hc, 4.5); });
    }, true },

    { "Resonant Square", "Analog", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double hc = 1.2 * std::pow (2.0, 6.8 * t);
        addSquare (sp, 1.0);
        applyResponse (sp, [hc] (int h) { return lowpass2 (h / hc, 5.0); });
    }, true },

    { "Acid", "Analog", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double hc = 1.0 * std::pow (2.0, 6.5 * t);
        addSaw (sp, 1.0);
        applyResponse (sp, [hc] (int h)
        {
            const cplx one (1.0, h / hc);
            return 4.4 / (one * one * one * one + 3.4);
        });
    }, true },

    { "Band Sweep", "Analog", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double hc = std::pow (2.0, 7.0 * t);
        addSaw (sp, 1.0);
        applyResponse (sp, [hc] (int h) { return bandpass2 (h / hc, 3.0); });
        sp.sine (1, 0.12);
    }, true },

    { "High Pass Sweep", "Analog", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double hc = 0.4 * std::pow (2.0, 7.0 * t);
        addSaw (sp, 1.0);
        applyResponse (sp, [hc] (int h) { return highpass2 (h / hc, 1.6); });
    }, true },

    { "Sync Saw", "Analog", 128, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double r = 1.0 + 7.0 * t;
        sp.fromFunction ([r] (double p) { return 2.0 * frac (p * r + 0.5) - 1.0; });
    }, true },

    { "Sync Square", "Analog", 128, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double r = 1.0 + 7.0 * t;
        sp.fromFunction ([r] (double p) { return frac (p * r) < 0.5 ? 1.0 : -1.0; });
    }, true },

    { "Sync Sine", "Analog", 128, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double r = 1.0 + 15.0 * t;
        sp.fromFunction ([r] (double p) { return std::sin (kTwoPi * r * p) * (1.0 - p); });
    }, true },

    // =========================================== Digital =========================================
    { "FM 1-1", "Digital", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double i = 8.0 * t;
        sp.fromFunction ([i] (double p) { return std::sin (kTwoPi * p + i * std::sin (kTwoPi * p)); });
    } },

    { "FM 2-1", "Digital", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double i = 6.0 * t;
        sp.fromFunction ([i] (double p) { return std::sin (kTwoPi * p + i * std::sin (2.0 * kTwoPi * p)); });
    } },

    { "FM 3-1", "Digital", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double i = 6.0 * t;
        sp.fromFunction ([i] (double p) { return std::sin (kTwoPi * p + i * std::sin (3.0 * kTwoPi * p)); });
    } },

    { "FM 7-1", "Digital", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double i = 4.0 * t;
        sp.fromFunction ([i] (double p) { return std::sin (kTwoPi * p + i * std::sin (7.0 * kTwoPi * p)); });
    } },

    { "FM Octave", "Digital", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double i = 5.0 * t;
        sp.fromFunction ([i] (double p) { return std::sin (2.0 * kTwoPi * p + i * std::sin (kTwoPi * p)); });
    } },

    { "FM Feedback", "Digital", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double beta = 1.1 * t;
        const int M = 16384;
        std::vector<double> y ((size_t) M, 0.0);
        double y1 = 0.0, y2 = 0.0;
        for (int pass = 0; pass < 3; ++pass)
            for (int n = 0; n < M; ++n)
            {
                const double v = std::sin (kTwoPi * n / M + beta * 0.5 * (y1 + y2) * kPi);
                y2 = y1; y1 = v;
                y[(size_t) n] = v;
            }
        sp.fromFunction ([&y] (double p) { return y[(size_t) std::min ((int) y.size() - 1, (int) (p * (double) y.size() + 0.5))]; });
    } },

    { "Phase Distortion", "Digital", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double d = 0.5 - 0.48 * t;
        sp.fromFunction ([d] (double p)
        {
            const double q = p < d ? 0.5 * p / d : 0.5 + 0.5 * (p - d) / (1.0 - d);
            return -std::cos (kTwoPi * q);
        });
    } },

    { "Wavefolder", "Digital", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double g = 1.0 + 8.0 * t;
        sp.fromFunction ([g] (double p) { return std::sin (g * (kPi * 0.5) * std::sin (kTwoPi * p)); });
    } },

    { "Triangle Fold", "Digital", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double g = 1.0 + 7.0 * t;
        sp.fromFunction ([g] (double p) { return (2.0 / kPi) * std::asin (std::sin (g * std::sin (kTwoPi * p) * kPi * 0.5)); });
    } },

    { "Overtones", "Digital", 128, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double c = 1.0 + 31.0 * t;
        for (int h = 1; h <= 40; ++h) sp.sine (h, gauss ((h - c) / 0.45));
    } },

    { "Bit Crush", "Digital", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double levels = std::pow (2.0, 7.0 - 6.5 * t);
        sp.fromFunction ([levels] (double p) { return std::round (std::sin (kTwoPi * p) * levels) / levels; });
    } },

    { "Sample Hold", "Digital", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double steps = 64.0 * std::pow (2.0, -4.4 * t);
        sp.fromFunction ([steps] (double p) { return std::sin (kTwoPi * (std::floor (p * steps) + 0.5) / steps); });
    } },

    { "Odd Even", "Digital", 32, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        addSaw (sp, 1.0);
        sp.shape ([t] (int h) { return (h & 1) ? 1.0 : 1.0 - t; });
    } },

    { "Harmonic Comb", "Digital", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double n = 1.0 + 7.0 * t;
        addSaw (sp, 1.0);
        if (n > 1.001)
            sp.shape ([n] (int h) { return std::pow (0.5 + 0.5 * std::cos (kTwoPi * (h - 1) / n), 3.0); });
    } },

    { "Ring Metal", "Digital", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double n = 2.0 + 14.0 * t;
        sp.fromFunction ([n] (double p) { return std::sin (kTwoPi * p) * std::sin (kTwoPi * n * p); });
        sp.sine (1, 0.25);
    }, true },

    { "Fractal", "Digital", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double a = 0.35 + 0.6 * t;
        for (int k = 0; k <= 9; ++k) sp.polar (1 << k, std::pow (a, k), 0.7 * k);
    } },

    { "Impulse", "Digital", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double n = std::pow (2.0, 1.0 + 8.0 * t);
        for (int h = 1; h <= H; ++h) sp.cosine (h, std::clamp (n + 1.0 - h, 0.0, 1.0));
    } },

    { "Gauss Pulse", "Digital", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double sigma = 0.15 * std::pow (2.0, -5.5 * t);
        for (int h = 1; h <= H; ++h) sp.cosine (h, std::exp (-2.0 * kPi * kPi * sigma * sigma * h * h));
    } },

    { "Digital Chaos", "Digital", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        constexpr int keys = 9, harmonics = 96;
        static const auto table = []
        {
            std::vector<double> v ((size_t) keys * (harmonics + 1) + (harmonics + 1), 0.0);
            Rng rng (0xC0FFEEu);
            for (int k = 0; k < keys; ++k)
                for (int h = 1; h <= harmonics; ++h)
                {
                    const double r = rng.uni();
                    v[(size_t) k * (harmonics + 1) + (size_t) h] = (h == 1 ? 0.8 : r * r * r) * std::pow ((double) h, -0.6);
                }
            for (int h = 1; h <= harmonics; ++h)
                v[(size_t) keys * (harmonics + 1) + (size_t) h] = rng.uni() * kTwoPi;
            return v;
        }();

        const double x = t * (keys - 1);
        const int k0 = std::min ((int) x, keys - 2);
        const double f = smooth01 (x - k0);
        for (int h = 1; h <= harmonics; ++h)
        {
            const double a = mix (table[(size_t) k0 * (harmonics + 1) + (size_t) h],
                                  table[(size_t) (k0 + 1) * (harmonics + 1) + (size_t) h], f);
            sp.polar (h, a, table[(size_t) keys * (harmonics + 1) + (size_t) h]);
        }
    } },

    // =========================================== Spectral ========================================
    { "Spectral Tilt", "Spectral", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double alpha = 3.0 - 2.75 * t;
        for (int h = 1; h <= 512; ++h)
            sp.sine (h, alt (h) * std::pow ((double) h, -alpha) * std::clamp ((512.0 - h) / 256.0, 0.0, 1.0));
    } },

    { "Harmonic Sweep", "Spectral", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double c = std::pow (2.0, 5.6 * t);
        for (int h = 1; h <= 200; ++h)
            sp.sine (h, alt (h) * (gauss ((h - c) / (0.8 + c / 6.0)) * std::pow ((double) h, -0.25) + (h == 1 ? 0.4 : 0.0)));
    } },

    { "Dual Formant", "Spectral", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double c1 = 2.0 * std::pow (2.0, 4.3 * t);
        const double c2 = 40.0 * std::pow (2.0, -4.3 * t);
        for (int h = 1; h <= 200; ++h)
            sp.sine (h, alt (h) * ((gauss ((h - c1) / (0.7 + c1 / 5.0)) + gauss ((h - c2) / (0.7 + c2 / 5.0))) * std::pow ((double) h, -0.3)
                                   + (h == 1 ? 0.3 : 0.0)));
    } },

    { "Comb Sweep", "Spectral", 128, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double delta = 3.0 + 37.0 * t;
        addSaw (sp, 1.0);
        sp.shape ([delta] (int h) { const double g = 0.5 + 0.5 * std::cos (kTwoPi * h / delta); return 0.03 + g * g; });
    } },

    { "Phaser Sweep", "Spectral", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double hc = 1.6 * std::pow (2.0, 4.5 * t);
        addSaw (sp, 1.0);
        sp.shape ([hc] (int h)
        {
            double g = 1.0;
            for (double k : { 1.0, 2.6, 6.3 })
            {
                const double l = std::log2 (h / (hc * k));
                g *= 1.0 - std::exp (-l * l / 0.03);
            }
            return g;
        });
    } },

    { "Vocoder Bands", "Spectral", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        for (int h = 1; h <= 300; ++h)
        {
            const double pos = std::log ((double) h) / std::log (1.6);         // band position
            const int k0 = (int) pos;
            const double f = pos - k0;
            auto bandGain = [t] (int k)
            {
                const double s = std::sin (kTwoPi * (t * (1.0 + (k % 3)) + k * 0.37));
                return 0.08 + 0.92 * (0.5 + 0.5 * s) * (0.5 + 0.5 * s);
            };
            sp.sine (h, alt (h) * std::pow ((double) h, -0.6) * mix (bandGain (k0), bandGain (k0 + 1), f));
        }
    } },

    { "Shimmer", "Spectral", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        static const auto rnd = []
        {
            std::vector<double> v (2 * 257);
            Rng rng (0xBADA55u);
            for (auto& x : v) x = rng.uni();
            return v;
        }();
        sp.sine (1, 1.0);
        sp.sine (2, 0.3);
        sp.sine (3, 0.1);
        for (int h = 12; h <= 256; ++h)
        {
            const double r = rnd[(size_t) h];
            const double l = std::log2 ((double) h) - (4.4 + 2.2 * t);
            sp.polar (h, t * r * r * r * std::exp (-l * l / 1.2) * 0.6, rnd[(size_t) (257 + h)] * kTwoPi);
        }
    } },

    { "Noise Wave", "Spectral", 24, Normalize::Loudness, [] (Spectrum& sp, double, int frame)
    {
        Rng phases (0x51DEu), amps (0x1234u + (uint32_t) frame * 7919u);
        for (int h = 1; h <= 240; ++h)
            sp.polar (h, std::pow ((double) h, -0.55) * (0.15 + 0.85 * amps.uni()), phases.uni() * kTwoPi);
    } },

    // =========================================== Vocal ===========================================
    { "Vowels", "Vocal", 80, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        static const Vowel* const seq[] = { &vowelA, &vowelE, &vowelI, &vowelO, &vowelU };
        const Vowel v = vowelSequence (seq, 5, t);
        for (int h = 1; h <= 380; ++h)
            sp.sine (h, alt (h) / h * (0.2 + vowelGain (v, h * 110.0, 1.6)));
    } },

    { "Choir", "Vocal", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        static const Vowel* const seq[] = { &vowelU, &vowelO, &vowelA };
        const Vowel v = vowelSequence (seq, 3, t);
        for (int h = 1; h <= 240; ++h)
            sp.sine (h, alt (h) * std::pow ((double) h, -1.5) * (0.35 + vowelGain (v, h * 174.0, 2.2, 1.12)));
    } },

    { "Talk Box", "Vocal", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        static const Vowel* const seq[] = { &vowelI, &vowelA, &vowelO, &vowelU };
        const Vowel v = vowelSequence (seq, 4, t);
        for (int h = 1; h <= 380; ++h)
            sp.sine (h, alt (h) * std::pow ((double) h, -0.8) * (0.1 + vowelGain (v, h * 110.0, 1.0)));
    } },

    { "Formant Sweep", "Vocal", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double f0 = 250.0 * std::pow (14.0, t);
        for (int h = 1; h <= 380; ++h)
            sp.sine (h, alt (h) / h * (0.15 + 3.0 * lorentz ((h * 110.0 - f0) / (f0 / 12.0))));
    } },

    // =========================================== Instrument ======================================
    { "Organ", "Instrument", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        static const int harmonic[10] = { 1, 2, 3, 4, 5, 6, 8, 10, 12, 16 };
        static const double reg[6][10] = {
            { 8, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
            { 8, 4, 0, 2, 0, 0, 0, 0, 0, 0 },
            { 8, 8, 6, 0, 0, 0, 0, 0, 0, 0 },
            { 8, 6, 8, 6, 0, 4, 0, 0, 0, 0 },
            { 8, 8, 8, 8, 4, 6, 6, 2, 2, 4 },
            { 6, 0, 8, 0, 6, 0, 8, 4, 0, 6 } };
        const double x = t * 5.0;
        const int i = std::min ((int) x, 4);
        const double f = smooth01 (x - i);
        for (int k = 0; k < 10; ++k)
            sp.sine (harmonic[k], mix (reg[i][k], reg[i + 1][k], f) / 8.0);
    } },

    { "Electric Piano", "Instrument", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double i1 = 0.15 + 1.3 * t, i2 = 0.08 + 0.9 * t;
        sp.fromFunction ([i1, i2] (double p)
        {
            return 0.9 * std::sin (kTwoPi * p + i1 * std::sin (kTwoPi * p))
                 + 0.3 * i2 * std::sin (kTwoPi * 14.0 * p + 1.5 * std::sin (kTwoPi * p));
        });
    } },

    { "Strings", "Instrument", 32, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double alpha = 1.5 - 0.6 * t;
        for (int h = 1; h <= 220; ++h)
        {
            const double f = h * 196.0;
            const double body = 1.2 * lorentz ((f - 280.0) / 80.0) + 1.0 * lorentz ((f - 450.0) / 100.0)
                              + 0.7 * lorentz ((f - 1100.0) / 300.0) + 0.9 * lorentz ((f - 2400.0) / 500.0)
                              + 0.5 * lorentz ((f - 3500.0) / 600.0);
            sp.sine (h, alt (h) * std::pow ((double) h, -alpha) * (0.5 + body));
        }
    } },

    { "Brass", "Instrument", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double hc = 1.5 + 14.0 * t * t;
        addSaw (sp, 1.0);
        applyResponse (sp, [hc] (int h) { return lowpass2 (h / hc, 1.3) * (1.0 + 1.5 * lorentz ((h * 233.0 - 1300.0) / 400.0)); });
    }, true },

    { "Flute", "Instrument", 32, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        sp.sine (1, 1.0);
        sp.sine (2, 0.12 + 0.45 * t);
        sp.sine (3, -(0.04 + 0.30 * t));
        sp.sine (4, 0.02 + 0.12 * t);
        sp.sine (5, -(0.01 + 0.08 * t));
        for (int h = 6; h <= 24; ++h) sp.sine (h, alt (h) * 0.05 * t / (h - 4.0));
    } },

    { "Reed", "Instrument", 32, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        for (int h = 1; h <= 120; ++h)
        {
            const double formant = 1.0 + 1.2 * lorentz ((h * 147.0 - 1500.0) / 350.0);
            const double odd  = std::pow ((double) h, -1.1);
            const double even = (0.05 + 0.5 * t) * std::pow ((double) h, -1.3);
            sp.sine (h, alt (h) * ((h & 1) ? odd : even) * formant * std::exp (-h / (10.0 + 40.0 * t)));
        }
    } },

    { "Pluck Decay", "Instrument", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double k = 1.6 * std::pow (t, 1.3);
        addSaw (sp, 1.0);
        sp.shape ([k] (int h) { return std::exp (-k * std::pow ((double) h - 1.0, 0.9)); });
    } },

    { "Glass", "Instrument", 32, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        static const int    ha[5] = { 1, 4, 9, 16, 25 };
        static const int    hb[5] = { 1, 3, 7, 13, 21 };
        static const double w[5]  = { 1.0, 0.5, 0.35, 0.2, 0.1 };
        for (int i = 0; i < 5; ++i)
        {
            sp.sine (ha[i], w[i] * (1.0 - t) * ((i & 1) ? -1.0 : 1.0));
            sp.sine (hb[i], w[i] * t);
        }
    } },

    { "Bell Tones", "Instrument", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        static const int    hs[8]   = { 1, 3, 5, 9, 13, 19, 27, 38 };
        static const double sign[8] = { 1, -1, 1, 1, -1, 1, -1, 1 };
        for (int i = 0; i < 8; ++i)
            sp.sine (hs[i], sign[i] * std::exp (-i * (1.3 - 1.15 * t)));
    } },

    // =========================================== Bass ============================================
    { "Sub Bass", "Bass", 32, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double g = 0.5 + 11.5 * t * t;
        sp.fromFunction ([g] (double p) { return std::tanh (g * std::sin (kTwoPi * p)) / std::tanh (g); });
    } },

    { "Hollow Saw", "Bass", 48, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double d = 0.05 + 0.4 * t;
        for (int h = 1; h <= H; ++h)
        {
            const double a = (2.0 / kPi) * alt (h) / h;
            sp.sine (h, a);
            sp.polar (h, -0.6 * a, kTwoPi * h * d);
        }
    }, true },

    { "Neuro", "Bass", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double r = 1.0 + 6.0 * t, idx = 3.0 * t;
        sp.fromFunction ([r, idx] (double p)
        {
            const double w = std::sin (kPi * p);
            return std::tanh (2.2 * (std::sin (kTwoPi * p)
                                     + w * w * 1.4 * std::sin (kTwoPi * r * p + idx * std::sin (kTwoPi * 3.0 * p))));
        });
    }, true },

    { "Growl", "Bass", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double s = std::sin (kPi * t);
        const double f1 = 300.0 + 500.0 * s * s;
        const double f2 = 900.0 + 1400.0 * t;
        const double f3 = 2800.0 - 800.0 * t;
        for (int h = 1; h <= 400; ++h)
        {
            const double f = h * 55.0;
            const double g = lorentz ((f - f1) / (f1 / 8.0)) + 0.7 * lorentz ((f - f2) / (f2 / 8.0)) + 0.4 * lorentz ((f - f3) / (f3 / 8.0));
            sp.sine (h, alt (h) * std::pow ((double) h, -0.9) * (0.1 + 2.0 * g));
        }
    } },

    { "Wobble", "Bass", 64, Normalize::Loudness, [] (Spectrum& sp, double t, int)
    {
        const double hc = std::pow (2.0, 5.5 * t);
        addSaw (sp, 0.6);
        addSquare (sp, 0.4);
        applyResponse (sp, [hc] (int h) { return lowpass2 (h / hc, 8.0); });
    }, true },
};

constexpr int kNumDefs = (int) (sizeof (defs) / sizeof (defs[0]));

const std::vector<FactoryTableInfo>& infoList()
{
    static const std::vector<FactoryTableInfo> list = []
    {
        std::vector<FactoryTableInfo> v;
        for (const auto& d : defs) v.push_back ({ d.name, d.category, d.frames });
        return v;
    }();
    return list;
}
} // namespace

// ---------------------------------------------------------------------------------------------
int numFactoryTables() noexcept { return kNumDefs; }

const FactoryTableInfo& factoryTableInfo (int index) noexcept
{
    return infoList()[(size_t) clampi (index, 0, kNumDefs - 1)];
}

int findFactoryTable (const std::string& name) noexcept
{
    for (int i = 0; i < kNumDefs; ++i)
        if (name == defs[i].name)
            return i;
    return -1;
}

std::shared_ptr<Wavetable> buildFactoryTable (int index)
{
    const auto& d = defs[clampi (index, 0, kNumDefs - 1)];
    std::vector<float> frames ((size_t) d.frames * Wavetable::kFrameSize);
    auto sp = std::make_unique<Spectrum>();

    for (int f = 0; f < d.frames; ++f)
    {
        sp->clear();
        const double t = d.frames > 1 ? (double) f / (d.frames - 1) : 0.0;
        d.gen (*sp, t, f);
        if (d.align)
            for (int h = 1; h <= H; ++h)
            {
                sp->s[(size_t) h] = alt (h) * sp->magnitude (h);
                sp->c[(size_t) h] = 0.0;
            }
        sp->render (frames.data() + (size_t) f * Wavetable::kFrameSize);
    }

    return Wavetable::fromFrames (d.name, frames.data(), d.frames, d.norm);
}

} // namespace sol
