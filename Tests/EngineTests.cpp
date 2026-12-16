// Soliton - engine tests. Plain C++, no framework: every check prints a line when it fails and
// the program returns the number of failures.
//
//   SolitonEngineTests            run everything
//   SolitonEngineTests --quick    fewer random patches

#include "Engine/Engine.h"
#include "Engine/TextureFactory.h"
#include "Engine/WavetableFactory.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace sol;

namespace
{
int failures = 0, checks = 0;

void expect (bool ok, const char* what, const std::string& detail = {})
{
    ++checks;
    if (! ok)
    {
        ++failures;
        std::printf ("FAIL  %s%s%s\n", what, detail.empty() ? "" : ": ", detail.c_str());
    }
}

std::string num (double v) { char b[48]; std::snprintf (b, sizeof (b), "%.6g", v); return b; }

struct Audio
{
    std::vector<float> l, r;

    bool finite() const
    {
        for (size_t i = 0; i < l.size(); ++i)
            if (! std::isfinite (l[i]) || ! std::isfinite (r[i])) return false;
        return true;
    }
    float peak (size_t from = 0, size_t to = ~(size_t) 0) const
    {
        float p = 0.0f;
        for (size_t i = from; i < std::min (to, l.size()); ++i) p = std::max ({ p, std::abs (l[i]), std::abs (r[i]) });
        return p;
    }
    double rms (size_t from = 0, size_t to = ~(size_t) 0) const
    {
        double s = 0.0; to = std::min (to, l.size());
        for (size_t i = from; i < to; ++i) s += 0.5 * ((double) l[i] * l[i] + (double) r[i] * r[i]);
        return to > from ? std::sqrt (s / (double) (to - from)) : 0.0;
    }
};

Event on (int at, int note, float velocity = 0.8f)   { Event e; e.offset = at; e.type = Event::NoteOn; e.number = (uint8_t) note; e.value = velocity; return e; }
Event off (int at, int note)                          { Event e; e.offset = at; e.type = Event::NoteOff; e.number = (uint8_t) note; return e; }

Audio render (Engine& e, std::vector<Event> events, int total, int block = 256, Transport tr = {})
{
    Audio out;
    out.l.assign ((size_t) total, 0.0f);
    out.r.assign ((size_t) total, 0.0f);
    std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b) { return a.offset < b.offset; });
    size_t next = 0;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min (block, total - pos);
        std::vector<Event> local;
        while (next < events.size() && events[next].offset < pos + n) { Event ev = events[next++]; ev.offset -= pos; local.push_back (ev); }
        e.process (out.l.data() + pos, out.r.data() + pos, n, local.data(), (int) local.size(), tr);
        if (tr.playing) tr.ppq += n * tr.bpm / (60.0 * e.sampleRate());
    }
    return out;
}

std::shared_ptr<Resources> resources (const char* a = "Basic Shapes", const char* b = "Analog Saw", const char* c = "Vowels")
{
    auto res = std::make_shared<Resources>();
    res->table[0] = buildFactoryTable (findFactoryTable (a));
    res->table[1] = buildFactoryTable (findFactoryTable (b));
    res->table[2] = buildFactoryTable (findFactoryTable (c));
    res->sample[0] = buildFactorySample (findFactorySample ("Analog Strings"));
    res->sample[1] = buildFactorySample (findFactorySample ("Felt Piano"));
    res->sample[2] = buildFactorySample (findFactorySample ("Choir Aah"));
    return res;
}

// Frequency of a clean periodic signal, from its upward zero crossings.
double frequencyOf (const std::vector<float>& x, size_t from, size_t to, double sr)
{
    double first = -1.0, last = -1.0;
    int count = 0;
    for (size_t i = from + 1; i < to; ++i)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f)
        {
            const double t = (double) (i - 1) + (double) -x[i - 1] / ((double) x[i] - (double) x[i - 1]);
            if (first < 0.0) first = t;
            last = t;
            ++count;
        }
    return count > 1 ? (count - 1) * sr / (last - first) : 0.0;
}

struct Random
{
    uint32_t s = 0x1234567u;
    float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s >> 8) * (1.0f / 16777216.0f); }
    int below (int n) { return std::min (n - 1, (int) (uni() * (float) n)); }
};

// ---------------------------------------------------------------------------------------------
void parameterTable()
{
    const auto& table = paramTable();
    expect ((int) table.size() == kNumParams, "parameter table size");

    std::set<std::string> ids;
    for (int i = 0; i < kNumParams; ++i)
    {
        const ParamInfo& p = table[(size_t) i];
        expect (! p.id.empty() && ids.insert (p.id).second, "parameter id is unique", p.id);
        expect (findParam (p.id) == i, "findParam finds the parameter", p.id);
        expect (p.max > p.min, "parameter range", p.id);
        expect (p.def >= p.min && p.def <= p.max, "parameter default inside its range", p.id);
        expect (std::abs (p.toNorm (p.min)) < 1.0e-5f && std::abs (p.toNorm (p.max) - 1.0f) < 1.0e-5f, "ends of the range map to 0 and 1", p.id);

        float previous = p.toValue (0.0f);
        bool rising = true, roundTrip = true;
        for (int k = 1; k <= 20; ++k)
        {
            const float norm = (float) k / 20.0f, value = p.toValue (norm);
            if (value < previous) rising = false;
            previous = value;
            if (! p.isDiscrete() && std::abs (p.toNorm (value) - norm) > 1.0e-3f) roundTrip = false;
        }
        expect (rising, "value rises with the knob", p.id);
        expect (roundTrip, "value -> position -> value round trip", p.id);
        if (p.isDiscrete() && p.type != PType::Bool && ! p.choices.empty())
            expect ((int) p.choices.size() == p.numSteps() + 1, "one name per choice", p.id);

        float parsed = 0.0f;
        const std::string text = p.format (p.def);
        expect (! text.empty(), "default formats to text", p.id);
        if (p.parse (text, parsed))
            expect (std::abs (p.toNorm (parsed) - p.toNorm (p.def)) < 0.02f, "formatted default parses back", p.id + " '" + text + "'");
    }
}

void factoryContent()
{
    std::set<std::string> names;
    for (int i = 0; i < numFactoryTables(); ++i)
    {
        const std::string name = factoryTableInfo (i).name;
        expect (names.insert (name).second && findFactoryTable (name) == i, "wavetable name is unique", name);
        const std::shared_ptr<Wavetable> t = buildFactoryTable (i);
        bool ok = t != nullptr && t->numFrames() >= 1;
        float pk = 0.0f;
        if (ok)
            for (int f = 0; f < t->numFrames(); ++f)
            {
                const float* frame = t->sourceFrame (f);
                for (int k = 0; k < Wavetable::kFrameSize; ++k) { if (! std::isfinite (frame[k])) ok = false; pk = std::max (pk, std::abs (frame[k])); }
            }
        expect (ok && pk > 0.05f && pk < 4.0f, "wavetable builds, finite and audible", name + " peak " + num (pk));
    }

    names.clear();
    for (int i = 0; i < numFactorySamples(); ++i)
    {
        const std::string name = factorySampleInfo (i).name;
        expect (names.insert (name).second && findFactorySample (name) == i, "sample name is unique", name);
        const SamplePtr s = buildFactorySample (i);
        bool ok = s != nullptr && s->numFrames > 1000 && s->numChannels >= 1;
        double energy[2] = { 0.0, 0.0 };
        float pk = 0.0f;
        if (ok)
            for (int c = 0; c < s->numChannels; ++c)
                for (int k = 0; k < s->numFrames; ++k)
                {
                    const float v = s->ch[0][c][(size_t) (k + SampleData::kPad)];
                    if (! std::isfinite (v)) ok = false;
                    pk = std::max (pk, std::abs (v));
                    energy[c] += (double) v * v;
                }
        expect (ok && pk > 0.1f && pk <= 1.0f, "sample builds, finite, audible, not clipped", name + " peak " + num (pk));
        if (ok && s->numChannels == 2)
            expect (std::abs (10.0 * std::log10 (energy[0] / energy[1])) < 1.0, "sample is centred", name + " L-R " + num (10.0 * std::log10 (energy[0] / energy[1])) + " dB");
    }
}

// The single-cycle tools behind the wavetable editor.
void waveTools()
{
    const int N = Wavetable::kFrameSize;
    std::vector<float> f ((size_t) N), g ((size_t) N), mags (64);
    const auto peakOf = [N] (const std::vector<float>& x) { float p = 0.0f; for (int n = 0; n < N; ++n) p = std::max (p, std::abs (x[(size_t) n])); return p; };
    const auto meanOf = [N] (const std::vector<float>& x) { double m = 0.0; for (int n = 0; n < N; ++n) m += x[(size_t) n]; return m / N; };

    wave::makeShape (wave::Shape::Sine, f.data());
    wave::harmonics (f.data(), mags.data(), 64);
    float others = 0.0f;
    for (int h = 2; h <= 64; ++h) others = std::max (others, mags[(size_t) (h - 1)]);
    expect (std::abs (mags[0] - 1.0f) < 1.0e-4f && others < 1.0e-5f, "a sine is one harmonic", "h1 " + num (mags[0]) + " rest " + num (others));
    expect (std::abs (f[(size_t) (N / 4)] - 1.0f) < 1.0e-4f && std::abs (f[0]) < 1.0e-4f, "and starts at zero, rising");

    const wave::Shape shapes[] = { wave::Shape::Triangle, wave::Shape::Saw, wave::Shape::Square, wave::Shape::Pulse };
    for (const auto shape : shapes)
    {
        wave::makeShape (shape, f.data());
        expect (std::abs (peakOf (f) - 1.0f) < 1.0e-4f && std::abs (meanOf (f)) < 1.0e-4, "a basic shape has a peak of 1 and no offset",
                "shape " + num ((int) shape) + " peak " + num (peakOf (f)) + " mean " + num (meanOf (f)));
    }

    wave::makeShape (wave::Shape::Square, f.data());
    wave::harmonics (f.data(), mags.data(), 64);
    expect (mags[1] < 1.0e-4f && mags[3] < 1.0e-4f && std::abs (mags[2] / mags[0] - 1.0f / 3.0f) < 1.0e-3f, "a square has only odd harmonics, falling as 1/h",
            "h2 " + num (mags[1]) + " h3/h1 " + num (mags[2] / mags[0]));
    wave::makeShape (wave::Shape::Saw, f.data());
    wave::harmonics (f.data(), mags.data(), 64);
    expect (std::abs (mags[1] / mags[0] - 0.5f) < 1.0e-3f && f[(size_t) (N / 4)] < 0.0f && f[(size_t) (3 * N / 4)] > 0.0f, "a saw has every harmonic and rises across the cycle");
    wave::makeShape (wave::Shape::Silence, f.data());
    expect (peakOf (f) == 0.0f, "silence is silent");

    // changing one harmonic leaves the others alone and keeps its phase
    wave::makeShape (wave::Shape::Saw, f.data());
    wave::harmonics (f.data(), mags.data(), 64);
    const float h2 = mags[1], h5 = mags[4];
    wave::setHarmonic (f.data(), 3, 0.0f);
    wave::setHarmonic (f.data(), 5, 0.25f);
    wave::harmonics (f.data(), mags.data(), 64);
    expect (mags[2] < 1.0e-5f && std::abs (mags[4] - 0.25f) < 1.0e-4f && std::abs (mags[1] - h2) < 1.0e-4f && h5 > 0.0f, "one harmonic can be set without touching the rest",
            "h3 " + num (mags[2]) + " h5 " + num (mags[4]) + " h2 " + num (mags[1]));
    wave::makeShape (wave::Shape::Silence, f.data());
    wave::setHarmonic (f.data(), 4, 0.5f);
    expect (std::abs (f[0]) < 1.0e-4f && std::abs (f[(size_t) (N / 16)] - 0.5f) < 1.0e-4f, "a harmonic added to silence comes in as a sine");

    // normalise, invert, reverse, smooth
    for (int n = 0; n < N; ++n) f[(size_t) n] = 0.3f + 0.2f * std::sin (6.283185307f * (float) n / (float) N);
    wave::normalise (f.data());
    expect (std::abs (peakOf (f) - 1.0f) < 1.0e-4f && std::abs (meanOf (f)) < 1.0e-4, "normalise removes the offset and brings the peak to 1");
    wave::makeShape (wave::Shape::Silence, f.data());
    wave::normalise (f.data());
    expect (peakOf (f) == 0.0f, "normalising silence leaves silence");

    wave::makeShape (wave::Shape::Saw, f.data());
    g = f;
    wave::invert (g.data());
    bool flipped = true;
    for (int n = 0; n < N; ++n) flipped = flipped && g[(size_t) n] == -f[(size_t) n];
    expect (flipped, "invert turns the wave upside down");
    g = f;
    wave::reverse (g.data());
    bool backwards = g[0] == f[0];
    for (int n = 1; n < N; ++n) backwards = backwards && g[(size_t) n] == f[(size_t) (N - n)];
    wave::reverse (g.data());
    expect (backwards && g == f, "reverse runs the cycle backwards, and twice puts it back");

    wave::harmonics (f.data(), mags.data(), 64);
    const float low = mags[0], high = mags[63];
    wave::smooth (f.data());
    wave::harmonics (f.data(), mags.data(), 64);
    expect (mags[0] > 0.99f * low && mags[63] < 0.95f * high && mags[63] > 0.5f * high, "smooth leaves the bottom alone and takes a little off higher up",
            "h1 " + num (mags[0] / low) + " h64 " + num (mags[63] / high));

    // morphing: the ends stay what they were, and the level holds up in the middle of a spectral morph
    std::vector<float> two ((size_t) (2 * N));
    wave::makeShape (wave::Shape::Sine, two.data());
    for (int n = 0; n < N; ++n) two[(size_t) (N + n)] = -two[(size_t) n];              // the same sine, upside down
    for (const bool spectral : { false, true })
    {
        const std::vector<float> out = wave::morph (two.data(), 2, 9, spectral);
        bool ends = (int) out.size() == 9 * N;
        for (int n = 0; ends && n < N; ++n)
            ends = std::abs (out[(size_t) n] - two[(size_t) n]) < 1.0e-5f && std::abs (out[(size_t) (8 * N + n)] - two[(size_t) (N + n)]) < 1.0e-5f;
        expect (ends, "a morph keeps its first and last frame", spectral ? "spectral" : "crossfade");

        float middle = 0.0f;
        for (int n = 0; ends && n < N; ++n) middle = std::max (middle, std::abs (out[(size_t) (4 * N + n)]));
        if (spectral) expect (middle > 0.99f, "a spectral morph between opposite phases keeps its level", num (middle));
        else          expect (middle < 1.0e-4f, "where a crossfade between them cancels", num (middle));
    }
    const std::vector<float> one = wave::morph (two.data(), 1, 4, true);
    expect ((int) one.size() == 4 * N && std::equal (one.begin() + 3 * N, one.end(), two.begin()), "one frame morphs into copies of itself");

    // a table built from edited frames keeps what was drawn
    wave::makeShape (wave::Shape::Triangle, f.data());
    const auto table = Wavetable::fromFrames ("edited", f.data(), 1, Wavetable::Normalize::None);
    float worst = 0.0f;
    for (int n = 0; n < N; ++n) worst = std::max (worst, std::abs (table->sourceFrame (0)[n] - f[(size_t) n]));
    expect (table->numFrames() == 1 && worst < 1.0e-5f, "a table built from an edited frame keeps its shape", num (worst));
}

void tuning()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        auto engine = std::make_unique<Engine>();
        engine->prepare (sr);
        engine->setResources (resources ("Sine"));
        ParamValues p;
        p[oscParam (0, OscP::UniVoices)] = 1.0f;
        p[oscParam (0, OscP::PhaseRand)] = 0.0f;
        engine->params() = p;
        engine->reset();

        for (int note : { 33, 69, 93 })
        {
            const int n = (int) sr;
            const Audio a = render (*engine, { on (0, note), off (n - 2000, note) }, n + (int) (0.5 * sr));
            const double want = 440.0 * std::exp2 ((note - 69) / 12.0);
            const double got = frequencyOf (a.l, (size_t) (0.1 * sr), (size_t) (0.9 * sr), sr);
            expect (std::abs (1200.0 * std::log2 (got / want)) < 0.5, "note is in tune",
                    "note " + num (note) + " at " + num (sr) + " Hz: " + num (got) + " Hz instead of " + num (want));
            engine->reset();
        }
    }
}

void silenceAndRelease()
{
    auto engine = std::make_unique<Engine>();
    engine->prepare (48000.0);
    engine->setResources (resources());
    ParamValues p;
    engine->params() = p;
    engine->reset();

    const Audio idle = render (*engine, {}, 48000);
    expect (idle.peak() == 0.0f, "nothing played, nothing heard", "peak " + num (idle.peak()));

    const Audio note = render (*engine, { on (0, 60), off (24000, 60) }, 96000);
    expect (note.finite() && note.rms (4800, 24000) > 0.01, "a held note is heard", "rms " + num (note.rms (4800, 24000)));
    expect (note.peak (72000) < 1.0e-5f, "a released note falls silent", "peak " + num (note.peak (72000)));

    // every effect on: the tail has to die away too, and the engine reports how long that takes
    for (int fx = 0; fx < Fx::Count; ++fx) p[fxOnParam (fx)] = 1.0f;
    p[pid::DistDrive] = 0.2f;
    engine->params() = p;
    engine->reset();
    const int tail = (int) (48000.0 * 30.0);
    const Audio wet = render (*engine, { on (0, 60), off (24000, 60) }, tail);
    expect (wet.finite() && wet.peak() <= 1.0f, "all effects on: finite and inside full scale", "peak " + num (wet.peak()));
    expect (wet.peak ((size_t) tail - 48000) < 1.0e-4f, "all effects on: the tail dies away", "peak " + num (wet.peak ((size_t) tail - 48000)));
}

void blockSizes()
{
    auto engine = std::make_unique<Engine>();
    engine->prepare (48000.0);
    engine->setResources (resources());

    ParamValues p;
    p[oscParam (0, OscP::PhaseRand)] = 0.0f;
    p[oscParam (1, OscP::On)] = 1.0f; p[oscParam (1, OscP::PhaseRand)] = 0.0f; p[oscParam (1, OscP::Octave)] = 1.0f;
    p[filterParam (0, FltP::On)] = 1.0f; p[filterParam (0, FltP::Cutoff)] = 900.0f; p[filterParam (0, FltP::Res)] = 0.5f;
    p[fxOnParam (Fx::Delay)] = 1.0f; p[fxOnParam (Fx::Reverb)] = 1.0f; p[fxOnParam (Fx::Chorus)] = 1.0f;
    ModMatrix m;
    m.add (ModSrc::Env2, filterParam (0, FltP::Cutoff), 0.4f, false);
    m.add (ModSrc::Lfo1, oscParam (0, OscP::Pos), 0.3f, true);
    engine->setModMatrix (m);
    engine->params() = p;

    const std::vector<Event> events = { on (0, 48), on (777, 55), on (5000, 60), off (20011, 48), off (24000, 55), off (30000, 60), on (30001, 62), off (40000, 62) };
    const int total = 60000;

    engine->reset();
    const Audio reference = render (*engine, events, total, 256);
    expect (reference.finite() && reference.rms() > 0.005, "reference render is audible");

    auto compare = [&] (const Audio& ref, float tolerance, const char* what)
    {
        for (int block : { 1, 17, 64, 100, 441, 512, 4096 })
        {
            engine->reset();
            const Audio other = render (*engine, events, total, block);
            float worst = 0.0f;
            for (int i = 0; i < total; ++i)
                worst = std::max ({ worst, std::abs (other.l[(size_t) i] - ref.l[(size_t) i]), std::abs (other.r[(size_t) i] - ref.r[(size_t) i]) });
            expect (worst <= tolerance * ref.peak(), what,
                    "block " + num (block) + ": differs by " + num (20.0 * std::log10 (worst / ref.peak() + 1.0e-12)) + " dB of the peak");
        }
    };

    // voices, modulation and most effects come out the same to the last bit or two
    compare (reference, 1.0e-6f, "the sound does not depend on the host's block size");

    engine->reset();
    const Audio again = render (*engine, events, total, 256);
    expect (std::memcmp (again.l.data(), reference.l.data(), sizeof (float) * (size_t) total) == 0
         && std::memcmp (again.r.data(), reference.r.data(), sizeof (float) * (size_t) total) == 0, "a render after a reset repeats exactly");

    // the phaser and the multiband compressor work in 16-sample steps counted from the start of
    // each host block, so they may differ a little (far below audibility) when a block is cut oddly
    for (int fx = 0; fx < Fx::Count; ++fx) p[fxOnParam (fx)] = 1.0f;
    engine->params() = p;
    engine->reset();
    const Audio everything = render (*engine, events, total, 256);
    compare (everything, 5.0e-3f, "all effects on: the host's block size changes next to nothing");
    engine->setModMatrix (ModMatrix());
}

void voiceLimit()
{
    auto engine = std::make_unique<Engine>();
    engine->prepare (48000.0);
    engine->setResources (resources());
    ParamValues p;
    p[pid::PolyVoices] = 4.0f;
    p[envParam (0, EnvP::Release)] = 0.01f;
    engine->params() = p;
    engine->reset();

    std::vector<Event> events;
    for (int i = 0; i < 24; ++i) events.push_back (on (i * 200, 40 + i));
    const Audio a = render (*engine, events, 48000);
    expect (a.finite(), "voice stealing: finite");
    expect (engine->display().activeVoices.load() <= 4, "no more voices than the limit", num (engine->display().activeVoices.load()));

    Event all; all.type = Event::AllNotesOff; all.offset = 0;
    const Audio b = render (*engine, { all }, 48000);
    expect (b.peak (24000) < 1.0e-5f, "all-notes-off silences the held notes", "peak " + num (b.peak (24000)));
    expect (engine->display().activeVoices.load() == 0, "no voices left after all-notes-off");
}

// Random settings for every parameter, random routes, random notes. Whatever the patch, the
// output has to stay finite and (with the limiter on) inside full scale.
void randomPatches (int patches)
{
    Random rnd;
    const auto& table = paramTable();

    for (double sr : { 44100.0, 96000.0 })
    {
        auto engine = std::make_unique<Engine>();
        engine->prepare (sr);
        engine->setResources (resources());

        for (int n = 0; n < patches; ++n)
        {
            ParamValues p;
            for (int i = 0; i < kNumParams; ++i)
            {
                const ParamInfo& info = table[(size_t) i];
                const float norm = rnd.uni() < 0.15f ? (rnd.uni() < 0.5f ? 0.0f : 1.0f) : rnd.uni();
                p[i] = info.isDiscrete() ? std::round (info.toValue (norm)) : info.toValue (norm);
            }
            p[pid::LimiterOn] = 1.0f;
            p[pid::Oversample] = (float) rnd.below (2);
            p[pid::MasterVolume] = 0.0f;
            p[pid::AmpLevel] = 0.5f + 0.5f * rnd.uni();
            p[envParam (0, EnvP::Sustain)] = 0.3f + 0.7f * rnd.uni();
            p[oscParam (0, OscP::On)] = 1.0f;

            ModMatrix m;
            for (int k = 0; k < 12; ++k)
            {
                const int dest = rnd.below (kNumParams);
                if (table[(size_t) dest].isModulatable())
                    m.add (1 + rnd.below (ModSrc::Count - 1), dest, rnd.uni() * 2.0f - 1.0f, rnd.uni() < 0.5f, rnd.uni() < 0.3f ? 1 + rnd.below (ModSrc::Count - 1) : (int) ModSrc::None);
            }
            engine->setModMatrix (m);
            engine->params() = p;
            engine->reset();

            std::vector<Event> events;
            const int length = (int) (0.35 * sr);
            for (int k = 0; k < 5; ++k)
            {
                const int note = 24 + rnd.below (72), at = rnd.below (length / 2);
                events.push_back (on (at, note, 0.1f + 0.9f * rnd.uni()));
                events.push_back (off (at + 200 + rnd.below (length / 2), note));
            }
            Event bend; bend.type = Event::PitchBend; bend.offset = rnd.below (length); bend.value = rnd.uni() * 2.0f - 1.0f; events.push_back (bend);
            Event wheel; wheel.type = Event::Controller; wheel.number = 1; wheel.offset = rnd.below (length); wheel.value = rnd.uni(); events.push_back (wheel);

            Transport tr; tr.playing = rnd.uni() < 0.5f; tr.bpm = 60.0 + 140.0 * rnd.uni();
            const Audio a = render (*engine, events, length + (int) (0.15 * sr), 64 + rnd.below (512), tr);
            const bool ok = a.finite() && a.peak() <= 1.0f;
            expect (ok, "random patch stays finite and inside full scale", "patch " + num (n) + " at " + num (sr) + " Hz, peak " + num (a.peak()));
            if (! ok) break;
        }
    }
}
} // namespace

int main (int argc, char** argv)
{
    const bool quick = argc > 1 && std::strcmp (argv[1], "--quick") == 0;

    parameterTable();
    factoryContent();
    waveTools();
    tuning();
    silenceAndRelease();
    blockSizes();
    voiceLimit();
    randomPatches (quick ? 40 : 250);

    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
