#include "TableDraft.h"

#include <cmath>
#include <cstring>

namespace soliton
{

namespace
{
    // Nothing in a draft goes over full level: what was too tall is scaled back, shape intact.
    void fit (float* frame)
    {
        float peak = 0.0f;
        for (int n = 0; n < TableDraft::kFrameSize; ++n)
        {
            if (! std::isfinite (frame[n])) frame[n] = 0.0f;
            peak = juce::jmax (peak, std::abs (frame[n]));
        }
        if (peak > 1.0f)
            for (int n = 0; n < TableDraft::kFrameSize; ++n)
                frame[n] /= peak;
    }
}

TableDraft::TableDraft()
{
    data.assign ((size_t) kFrameSize, 0.0f);
    sol::wave::makeShape (sol::wave::Shape::Sine, data.data());
}

TableDraft::TableDraft (const sol::Wavetable& table)
{
    frames = juce::jlimit (1, kMaxFrames, table.numFrames());
    data.assign (table.sourceData().begin(), table.sourceData().begin() + (std::ptrdiff_t) ((size_t) frames * kFrameSize));
    for (int f = 0; f < frames; ++f)
        fit (edit (f));
}

// ---------------------------------------------------------------------------------------------
void TableDraft::setShape (int f, sol::wave::Shape shape)
{
    sol::wave::makeShape (shape, edit (f));
}

void TableDraft::draw (int f, float x0, float y0, float x1, float y1)
{
    if (x1 < x0)
    {
        std::swap (x0, x1);
        std::swap (y0, y1);
    }

    float* x = edit (f);
    const float a = juce::jlimit (0.0f, 1.0f, x0) * (float) kFrameSize, b = juce::jlimit (0.0f, 1.0f, x1) * (float) kFrameSize;
    const int first = juce::jlimit (0, kFrameSize - 1, (int) std::floor (a));
    const int last  = juce::jlimit (0, kFrameSize - 1, (int) std::floor (b));

    for (int n = first; n <= last; ++n)
    {
        const float t = b - a > 1.0e-6f ? juce::jlimit (0.0f, 1.0f, ((float) n - a) / (b - a)) : 1.0f;
        x[n] = juce::jlimit (-1.0f, 1.0f, y0 + (y1 - y0) * t);
    }
}

void TableDraft::drawStep (int f, float x, float y, int steps)
{
    steps = juce::jlimit (2, kFrameSize, steps);
    const int step = juce::jlimit (0, steps - 1, (int) std::floor (juce::jlimit (0.0f, 1.0f, x) * (float) steps));
    const int first = step * kFrameSize / steps, end = (step + 1) * kFrameSize / steps;

    float* out = edit (f);
    for (int n = first; n < end; ++n)
        out[n] = juce::jlimit (-1.0f, 1.0f, y);
}

void TableDraft::harmonics (int f, float* levels) const
{
    sol::wave::harmonics (frame (f), levels, kNumBars);
}

void TableDraft::setHarmonic (int f, int harmonic, float level)
{
    if (harmonic < 1 || harmonic > kFrameSize / 2 - 1)
        return;
    sol::wave::setHarmonic (edit (f), harmonic, juce::jlimit (0.0f, 2.0f, level));
    fit (edit (f));
}

void TableDraft::normalise (int f)   { sol::wave::normalise (edit (f)); }
void TableDraft::smooth (int f)      { sol::wave::smooth (edit (f)); fit (edit (f)); }
void TableDraft::invert (int f)      { sol::wave::invert (edit (f)); }
void TableDraft::reverse (int f)     { sol::wave::reverse (edit (f)); }

// ---------------------------------------------------------------------------------------------
bool TableDraft::duplicateFrame (int f)
{
    if (frames >= kMaxFrames)
        return false;
    f = limited (f);
    const std::vector<float> copy (frame (f), frame (f) + kFrameSize);
    data.insert (data.begin() + (std::ptrdiff_t) ((size_t) (f + 1) * kFrameSize), copy.begin(), copy.end());
    ++frames;
    return true;
}

bool TableDraft::removeFrame (int f)
{
    if (frames <= 1)
        return false;
    f = limited (f);
    const auto at = data.begin() + (std::ptrdiff_t) ((size_t) f * kFrameSize);
    data.erase (at, at + kFrameSize);
    --frames;
    return true;
}

bool TableDraft::moveFrame (int from, int to)
{
    from = limited (from);
    to = limited (to);
    if (from == to)
        return false;

    const std::vector<float> moving (frame (from), frame (from) + kFrameSize);
    const auto at = data.begin() + (std::ptrdiff_t) ((size_t) from * kFrameSize);
    data.erase (at, at + kFrameSize);
    data.insert (data.begin() + (std::ptrdiff_t) ((size_t) to * kFrameSize), moving.begin(), moving.end());
    return true;
}

bool TableDraft::morph (int count, bool spectral)
{
    count = juce::jlimit (1, kMaxFrames, count);
    if (count == frames)
        return false;
    data = sol::wave::morph (data.data(), frames, count, spectral);
    frames = count;
    for (int f = 0; f < frames; ++f)
        fit (edit (f));
    return true;
}

// ---------------------------------------------------------------------------------------------
sol::WavetablePtr TableDraft::build (const juce::String& name) const
{
    return sol::Wavetable::fromFrames (name.toStdString(), data.data(), frames, sol::Wavetable::Normalize::PerTable);
}

sol::WavetablePtr TableDraft::buildFrame (int f, const juce::String& name) const
{
    return sol::Wavetable::fromFrames (name.toStdString(), frame (f), 1, sol::Wavetable::Normalize::PerTable);
}

juce::String TableDraft::writeWav (const juce::File& file) const
{
    // Written by hand rather than with the audio-format classes, for the "clm " chunk: it tells
    // other wavetable synths that a frame is 2048 samples long.
    juce::MemoryOutputStream out;
    const juce::uint32 dataBytes = (juce::uint32) (data.size() * sizeof (float));
    const char clm[] = "<!>2048 00000000 wavetable (Soliton)";          // 36 characters
    const juce::uint32 clmBytes = (juce::uint32) std::strlen (clm);
    const int sampleRate = 48000;

    out.write ("RIFF", 4);
    out.writeInt ((int) (4 + (8 + 16) + (8 + clmBytes) + (8 + dataBytes)));
    out.write ("WAVE", 4);

    out.write ("fmt ", 4);
    out.writeInt (16);
    out.writeShort (3);                                 // IEEE float
    out.writeShort (1);                                 // mono
    out.writeInt (sampleRate);
    out.writeInt (sampleRate * 4);
    out.writeShort (4);
    out.writeShort (32);

    out.write ("clm ", 4);
    out.writeInt ((int) clmBytes);
    out.write (clm, clmBytes);

    out.write ("data", 4);
    out.writeInt ((int) dataBytes);
    for (const float v : data)
        out.writeFloat (juce::jlimit (-1.0f, 1.0f, v));

    if (! file.getParentDirectory().createDirectory().wasOk())
        return "Could not create the folder " + file.getParentDirectory().getFullPathName();
    if (! file.replaceWithData (out.getData(), out.getDataSize()))
        return "Could not write " + file.getFileName();
    return {};
}

} // namespace soliton
