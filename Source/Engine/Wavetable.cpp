#include "Wavetable.h"
#include "Fft.h"

namespace sol
{

static constexpr float kLoudnessRms = 0.5f;

std::shared_ptr<Wavetable> Wavetable::fromFrames (std::string name, const float* in, int numFrames, Normalize normalize)
{
    numFrames = clampi (numFrames, 1, kMaxFrames);

    auto wt = std::make_shared<Wavetable>();
    wt->tableName = std::move (name);
    wt->frames = numFrames;
    wt->source.assign (in, in + (size_t) numFrames * kFrameSize);

    // Remove DC and normalise
    std::vector<float> peaks ((size_t) numFrames, 0.0f), rmss ((size_t) numFrames, 0.0f);
    float tablePeak = 0.0f;
    for (int f = 0; f < numFrames; ++f)
    {
        float* x = wt->source.data() + (size_t) f * kFrameSize;
        double mean = 0.0;
        for (int n = 0; n < kFrameSize; ++n) mean += x[n];
        mean /= kFrameSize;
        float peak = 0.0f;
        double energy = 0.0;
        for (int n = 0; n < kFrameSize; ++n)
        {
            x[n] = (float) (x[n] - mean);
            if (! std::isfinite (x[n])) x[n] = 0.0f;
            peak = std::max (peak, std::abs (x[n]));
            energy += (double) x[n] * x[n];
        }
        peaks[(size_t) f] = peak;
        rmss[(size_t) f] = (float) std::sqrt (energy / kFrameSize);
        tablePeak = std::max (tablePeak, peak);
    }

    for (int f = 0; f < numFrames; ++f)
    {
        float g = 1.0f;
        if (normalize == Normalize::PerFrame && peaks[(size_t) f] > 1.0e-6f) g = 1.0f / peaks[(size_t) f];
        if (normalize == Normalize::PerTable && tablePeak > 1.0e-6f)         g = 1.0f / tablePeak;
        if (normalize == Normalize::Loudness && peaks[(size_t) f] > 1.0e-6f)
            g = std::min (1.0f / peaks[(size_t) f], kLoudnessRms / std::max (rmss[(size_t) f], 1.0e-6f));
        if (g != 1.0f)
        {
            float* x = wt->source.data() + (size_t) f * kFrameSize;
            for (int n = 0; n < kFrameSize; ++n) x[n] *= g;
        }
    }

    // Mip layout: level k keeps harmonics up to 1024 >> k. Above the lowest two levels every
    // cycle of the highest harmonic is stored with at least 16 samples, which pushes the images
    // left by cubic interpolation below -90 dB.
    for (int k = 0; k < kNumMips; ++k)
    {
        auto& m = wt->mips[(size_t) k];
        m.maxHarmonic = 1024 >> k;
        m.size = clampi (16 * m.maxHarmonic, 256, 4096);
        m.bits = 0;
        while ((1 << m.bits) < m.size) ++m.bits;
        m.data.assign ((size_t) numFrames * (size_t) (m.size + kGuard), 0.0f);
    }

    std::vector<std::complex<double>> spec ((size_t) kFrameSize), buf (4096);
    const double scale = 1.0 / kFrameSize;

    for (int f = 0; f < numFrames; ++f)
    {
        const float* x = wt->source.data() + (size_t) f * kFrameSize;
        for (int n = 0; n < kFrameSize; ++n) spec[(size_t) n] = { (double) x[n], 0.0 };
        fft (spec.data(), kFrameSize, false);

        for (int k = 0; k < kNumMips; ++k)
        {
            auto& m = wt->mips[(size_t) k];
            const int N = m.size;
            const int H = std::min (m.maxHarmonic, kFrameSize / 2 - 1);

            std::fill (buf.begin(), buf.begin() + N, std::complex<double> (0.0, 0.0));
            for (int h = 1; h <= H; ++h)
            {
                buf[(size_t) h]       = spec[(size_t) h] * scale;
                buf[(size_t) (N - h)] = std::conj (spec[(size_t) h]) * scale;
            }
            fft (buf.data(), N, true);

            float* dst = m.data.data() + (size_t) f * (size_t) (N + kGuard) + 1;
            for (int n = 0; n < N; ++n) dst[n] = (float) buf[(size_t) n].real();
            dst[-1]    = dst[N - 1];
            dst[N]     = dst[0];
            dst[N + 1] = dst[1];
            dst[N + 2] = dst[2];
        }
    }

    return wt;
}

std::shared_ptr<Wavetable> Wavetable::fromAudio (std::string name, const float* audio, int numSamples, int frameLength)
{
    if (audio == nullptr || numSamples < 2)
    {
        std::vector<float> silent ((size_t) kFrameSize, 0.0f);
        return fromFrames (std::move (name), silent.data(), 1, Normalize::None);
    }

    if (frameLength <= 0)
        frameLength = (numSamples < 2 * kFrameSize) ? numSamples : kFrameSize;
    frameLength = std::min (frameLength, numSamples);

    const int numFrames = clampi (numSamples / frameLength, 1, kMaxFrames);
    std::vector<float> frames ((size_t) numFrames * kFrameSize);

    for (int f = 0; f < numFrames; ++f)
    {
        const float* src = audio + (size_t) f * (size_t) frameLength;
        float* dst = frames.data() + (size_t) f * kFrameSize;

        if (frameLength == kFrameSize)
        {
            std::copy (src, src + kFrameSize, dst);
            continue;
        }

        // Periodic cubic resampling of one cycle to kFrameSize samples
        auto at = [&] (int i) { i %= frameLength; if (i < 0) i += frameLength; return src[i]; };
        for (int n = 0; n < kFrameSize; ++n)
        {
            const double pos = (double) n * frameLength / kFrameSize;
            const int i = (int) pos;
            const float t = (float) (pos - i);
            const float p[4] = { at (i - 1), at (i), at (i + 1), at (i + 2) };
            dst[n] = hermite (p + 1, t);
        }
    }

    return fromFrames (std::move (name), frames.data(), numFrames, Normalize::PerTable);
}

float Wavetable::lookup (float framePos01, float phase01) const noexcept
{
    const float fp = clamp01 (framePos01) * (float) (frames - 1);
    const int f0 = std::min ((int) fp, frames - 1);
    const int f1 = std::min (f0 + 1, frames - 1);
    const float ft = fp - (float) f0;

    phase01 -= std::floor (phase01);
    const float sp = phase01 * kFrameSize;
    const int i0 = (int) sp & (kFrameSize - 1);
    const int i1 = (i0 + 1) & (kFrameSize - 1);
    const float st = sp - std::floor (sp);

    const float* a = sourceFrame (f0);
    const float* b = sourceFrame (f1);
    const float va = a[i0] + (a[i1] - a[i0]) * st;
    const float vb = b[i0] + (b[i1] - b[i0]) * st;
    return va + (vb - va) * ft;
}

// ---------------------------------------------------------------------------------------------
void Spectrum::render (float* out) const
{
    const int N = Wavetable::kFrameSize;
    std::vector<std::complex<double>> buf ((size_t) N, std::complex<double> (0.0, 0.0));
    for (int h = 1; h <= kMaxH; ++h)
    {
        const std::complex<double> y (c[(size_t) h] * 0.5, -s[(size_t) h] * 0.5);
        buf[(size_t) h] = y;
        buf[(size_t) (N - h)] = std::conj (y);
    }
    fft (buf.data(), N, true);
    for (int n = 0; n < N; ++n) out[n] = (float) buf[(size_t) n].real();
}

void Spectrum::analyse (const std::function<double (double)>& fn)
{
    const int M = 16384;
    std::vector<std::complex<double>> buf ((size_t) M);
    for (int n = 0; n < M; ++n)
    {
        double v = fn ((double) n / M);
        if (! std::isfinite (v)) v = 0.0;
        buf[(size_t) n] = { v, 0.0 };
    }
    fft (buf.data(), M, false);
    clear();
    for (int h = 1; h <= kMaxH; ++h)
    {
        c[(size_t) h] =  2.0 * buf[(size_t) h].real() / M;
        s[(size_t) h] = -2.0 * buf[(size_t) h].imag() / M;
    }
}

// ---------------------------------------------------------------------------------------------
namespace wave
{

namespace
{
    constexpr int kN = Wavetable::kFrameSize;
    using Bins = std::vector<std::complex<double>>;

    Bins analyse (const float* frame)
    {
        Bins bins ((size_t) kN);
        for (int n = 0; n < kN; ++n)
            bins[(size_t) n] = { std::isfinite (frame[n]) ? (double) frame[n] : 0.0, 0.0 };
        fft (bins.data(), kN, false);
        return bins;
    }

    void synthesise (Bins& bins, float* frame)
    {
        bins[0] = 0.0;                                           // no offset
        bins[(size_t) (kN / 2)] = 0.0;
        for (int h = 1; h < kN / 2; ++h)
            bins[(size_t) (kN - h)] = std::conj (bins[(size_t) h]);
        fft (bins.data(), kN, true);
        for (int n = 0; n < kN; ++n)
            frame[n] = (float) (bins[(size_t) n].real() / kN);
    }

    void scaleToPeak (float* frame)
    {
        float peak = 0.0f;
        for (int n = 0; n < kN; ++n) peak = std::max (peak, std::abs (frame[n]));
        if (peak > 1.0e-6f)
            for (int n = 0; n < kN; ++n) frame[n] /= peak;
    }
}

void makeShape (Shape shape, float* frame)
{
    Spectrum sp;
    switch (shape)
    {
        case Shape::Sine:
            sp.sine (1, 1.0);
            break;
        case Shape::Triangle:
            for (int h = 1; h <= Spectrum::kMaxH; h += 2)
                sp.sine (h, (((h - 1) / 2) % 2 == 0 ? 1.0 : -1.0) / ((double) h * h));
            break;
        case Shape::Saw:                                         // rises across the cycle, falls back at its end
            for (int h = 1; h <= Spectrum::kMaxH; ++h)
                sp.sine (h, -1.0 / h);
            break;
        case Shape::Square:
            for (int h = 1; h <= Spectrum::kMaxH; h += 2)
                sp.sine (h, 1.0 / h);
            break;
        case Shape::Pulse:
            sp.fromFunction ([] (double p) { return p < 0.25 ? 1.0 : -1.0; });
            break;
        case Shape::Silence:
            break;
    }

    if (shape == Shape::Silence)
    {
        std::fill (frame, frame + kN, 0.0f);
        return;
    }
    sp.render (frame);
    scaleToPeak (frame);
}

void harmonics (const float* frame, float* magnitudes, int count)
{
    const Bins bins = analyse (frame);
    for (int h = 1; h <= count; ++h)
        magnitudes[h - 1] = h < kN / 2 ? (float) (2.0 * std::abs (bins[(size_t) h]) / kN) : 0.0f;
}

void setHarmonic (float* frame, int harmonic, float magnitude)
{
    if (harmonic < 1 || harmonic >= kN / 2)
        return;
    Bins bins = analyse (frame);
    const double now = 2.0 * std::abs (bins[(size_t) harmonic]) / kN;
    const double phase = now > 1.0e-5 ? std::arg (bins[(size_t) harmonic]) : -kPi * 0.5;       // -90 degrees: a sine
    bins[(size_t) harmonic] = std::polar (std::max (0.0, (double) magnitude) * kN * 0.5, phase);
    synthesise (bins, frame);
}

void normalise (float* frame)
{
    double mean = 0.0;
    for (int n = 0; n < kN; ++n) mean += std::isfinite (frame[n]) ? frame[n] : 0.0f;
    mean /= kN;
    for (int n = 0; n < kN; ++n) frame[n] = std::isfinite (frame[n]) ? (float) (frame[n] - mean) : 0.0f;
    scaleToPeak (frame);
}

void smooth (float* frame)
{
    // the response of a short three-point average run eight times: gentle at the bottom, firm at the top
    Bins bins = analyse (frame);
    for (int h = 1; h < kN / 2; ++h)
        bins[(size_t) h] *= std::pow (std::cos (kPi * h / kN), 16.0);
    synthesise (bins, frame);
}

void invert (float* frame)
{
    for (int n = 0; n < kN; ++n) frame[n] = -frame[n];
}

void reverse (float* frame)
{
    std::reverse (frame + 1, frame + kN);                        // sample 0 stays where it is: the cycle runs backwards
}

std::vector<float> morph (const float* frames, int numIn, int numOut, bool spectral)
{
    numIn = std::max (1, numIn);
    numOut = clampi (numOut, 1, Wavetable::kMaxFrames);
    std::vector<float> out ((size_t) numOut * kN, 0.0f);

    std::vector<Bins> spectra;
    if (spectral && numIn > 1)
        for (int f = 0; f < numIn; ++f)
            spectra.push_back (analyse (frames + (size_t) f * kN));

    for (int j = 0; j < numOut; ++j)
    {
        const double pos = numOut > 1 ? (double) j * (numIn - 1) / (numOut - 1) : 0.0;
        const int a = std::min ((int) pos, numIn - 1), b = std::min (a + 1, numIn - 1);
        const double t = pos - a;
        float* dst = out.data() + (size_t) j * kN;
        const float* fa = frames + (size_t) a * kN;
        const float* fb = frames + (size_t) b * kN;

        if (a == b || t < 1.0e-9)
        {
            std::copy (fa, fa + kN, dst);
        }
        else if (! spectral)
        {
            for (int n = 0; n < kN; ++n)
                dst[n] = (float) ((1.0 - t) * fa[n] + t * fb[n]);
        }
        else
        {
            Bins bins ((size_t) kN);
            for (int h = 1; h < kN / 2; ++h)
            {
                const auto& x = spectra[(size_t) a][(size_t) h];
                const auto& y = spectra[(size_t) b][(size_t) h];
                const double mx = std::abs (x), my = std::abs (y);
                const double silent = 1.0e-7 * kN;
                double phase;
                if (mx <= silent)       phase = std::arg (y);
                else if (my <= silent)  phase = std::arg (x);
                else
                {
                    double d = std::arg (y) - std::arg (x);        // the short way round
                    while (d > kPi)  d -= kTwoPi;
                    while (d < -kPi) d += kTwoPi;
                    phase = std::arg (x) + d * t;
                }
                bins[(size_t) h] = std::polar ((1.0 - t) * mx + t * my, phase);
            }
            synthesise (bins, dst);
        }
    }
    return out;
}

} // namespace wave

} // namespace sol
