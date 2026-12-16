#include "Pages.h"

#include "Plugin/Settings.h"

#include <complex>

namespace soliton
{

namespace
{
    constexpr float kTwoPi = juce::MathConstants<float>::twoPi;

    struct ParamRange { int first, last; };

    ParamRange fxParams (int fx)
    {
        using namespace sol;
        switch (fx)
        {
            case Fx::Distortion: return { pid::DistOn, pid::DistLevel };
            case Fx::Filter:     return { pid::FxfOn, pid::FxfMix };
            case Fx::Hyper:      return { pid::HyperOn, pid::HyperMix };
            case Fx::Chorus:     return { pid::ChorusOn, pid::ChorusMix };
            case Fx::Flanger:    return { pid::FlangerOn, pid::FlangerMix };
            case Fx::Phaser:     return { pid::PhaserOn, pid::PhaserMix };
            case Fx::Delay:      return { pid::DelayOn, pid::DelayMix };
            case Fx::Reverb:     return { pid::ReverbOn, pid::ReverbMix };
            case Fx::Eq:         return { pid::EqOn, pid::EqHighGain };
            case Fx::Compressor: return { pid::CompOn, pid::CompMix };
            default:             return { pid::MbOn, pid::MbOut };
        }
    }

    float biquadDb (const sol::Biquad& b, float freq, float sampleRate)
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * (double) freq / (double) sampleRate;
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
        const auto num = (double) b.b0 + (double) b.b1 * z1 + (double) b.b2 * z2;
        const auto den = 1.0 + (double) b.a1 * z1 + (double) b.a2 * z2;
        return (float) (20.0 * std::log10 (juce::jmax (1.0e-6, std::abs (num / den))));
    }

    juce::Path stroked (const juce::Path& p, float thickness)
    {
        juce::Path out;
        juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (out, p);
        return out;
    }

    constexpr int kStripTop = 34, kStripPitch = 59, kStripHeight = 55;
    constexpr int kSlotLeft = 176, kSlotWidth = 68, kVizWidth = 232;
    constexpr int kRowHeight = 30;

    // column positions of the matrix table, inside a row
    constexpr int kColSource = 6, kColVia = 188, kColDest = 354, kColAmount = 610, kColBipolar = 808, kColRemove = 884;

    juce::String shortParamName (const sol::ParamInfo& info)
    {
        const juce::String name = toJuce (info.name), group = toJuce (info.group);
        return name.startsWith (group + " ") ? name.substring (group.length() + 1) : name;
    }
}

// =============================================================================================
FxViz::FxViz (UiContext& c, int effect) : ctx (c), fx (effect)
{
    const auto range = fxParams (fx);
    firstParam = range.first;
    lastParam = range.last;
    shown.assign ((size_t) (lastParam - firstParam + 1), -1.0e9f);
    setInterceptsMouseClicks (false, false);
    ctx.addListener (this);
}

FxViz::~FxViz()
{
    ctx.removeListener (this);
}

float FxViz::live (int id) const
{
    const float n = ctx.display().modNorm[id].load (std::memory_order_relaxed);
    return n >= 0.0f ? sol::paramInfo (id).toValue (n) : ctx.value (id);
}

void FxViz::tick()
{
    if (! isShowing())
        return;

    bool changed = false;
    for (int id = firstParam; id <= lastParam; ++id)
    {
        const auto& info = sol::paramInfo (id);
        const float v = live (id);
        float& s = shown[(size_t) (id - firstParam)];
        if (std::abs (v - s) > 2.0e-4f * juce::jmax (1.0e-3f, info.max - info.min))
        {
            s = v;
            changed = true;
        }
    }

    float m = meter;
    if (fx == sol::Fx::Compressor)  m = std::round (ctx.display().compressorDb.load (std::memory_order_relaxed) * 4.0f) / 4.0f;
    else if (fx == sol::Fx::Delay)  m = std::round (ctx.display().bpm.load (std::memory_order_relaxed) * 10.0f) / 10.0f;
    if (! juce::exactlyEqual (m, meter))
    {
        meter = m;
        changed = true;
    }

    if (changed)
    {
        if (fx == sol::Fx::Distortion)
            computeWave();
        repaint();
    }
}

void FxViz::computeWave()
{
    // run a sine through the real effect and show what comes out
    if (shaper == nullptr)
        shaper = std::make_unique<sol::DistortionFx>();

    float values[sol::kNumParams] {};
    for (int id = firstParam; id <= lastParam; ++id)
        values[id] = live (id);
    values[sol::pid::DistLevel] = 0.0f;

    constexpr int cycle = 256;
    shaper->prepare (48000.0f);
    shaper->reset();
    wave.assign ((size_t) cycle * 2, 0.0f);
    float l[cycle], r[cycle];
    for (int block = 0; block < 4; ++block)
    {
        for (int i = 0; i < cycle; ++i)
            l[i] = r[i] = 0.7f * std::sin (kTwoPi * (float) i / (float) cycle);
        shaper->process (l, r, cycle, values);
        if (block >= 2)
            std::copy (l, l + cycle, wave.begin() + (block - 2) * cycle);
    }
}

void FxViz::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (col::display);
    g.fillRoundedRectangle (b, 4.0f);

    const bool on = ctx.value (sol::fxOnParam (fx)) > 0.5f;
    const juce::Colour c = on ? col::accent : col::textDim;
    const auto a = b.reduced (8.0f, 6.0f);

    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (b.reduced (1.0f).toNearestInt());

    switch (fx)
    {
        case sol::Fx::Distortion: paintDistortion (g, a, c); break;
        case sol::Fx::Hyper:      paintHyper (g, a, c); break;
        case sol::Fx::Chorus:
        case sol::Fx::Flanger:
        case sol::Fx::Phaser:     paintSweep (g, a, c); break;
        case sol::Fx::Delay:      paintDelay (g, a, c); break;
        case sol::Fx::Reverb:     paintReverb (g, a, c); break;
        case sol::Fx::Eq:         paintEq (g, a, c); break;
        case sol::Fx::Compressor: paintCompressor (g, a, c); break;
        case sol::Fx::Multiband:  paintMultiband (g, a, c); break;
        default: break;
    }
}

void FxViz::paintDistortion (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c)
{
    if (wave.empty())
        computeWave();

    const float mid = a.getCentreY(), half = a.getHeight() * 0.5f;
    g.setColour (col::grid);
    g.fillRect (a.getX(), mid - 0.5f, a.getWidth(), 1.0f);

    juce::Path p;
    const int n = (int) wave.size();
    for (int i = 0; i < n; ++i)
    {
        const float x = a.getX() + a.getWidth() * (float) i / (float) (n - 1);
        const float y = mid - juce::jlimit (-1.0f, 1.0f, wave[(size_t) i]) * half;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (c);
    g.fillPath (stroked (p, 1.5f));
}

void FxViz::paintHyper (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c)
{
    using namespace sol;
    const int voices = juce::jlimit (1, 7, juce::roundToInt (live (pid::HyperVoices)));
    const float detune = live (pid::HyperDetune), mix = live (pid::HyperMix), dimension = live (pid::HyperDimension);
    const float cx = a.getCentreX();

    if (dimension > 0.01f)
    {
        const float w = a.getWidth() * (0.45f + 0.55f * dimension);
        g.setColour (c.withAlpha (0.06f + 0.16f * dimension));
        g.fillRoundedRectangle (cx - w * 0.5f, a.getY() + 2.0f, w, a.getHeight() - 4.0f, 4.0f);
    }

    g.setColour (col::textDim);
    g.fillRoundedRectangle (cx - 1.0f, a.getY(), 2.0f, a.getHeight(), 1.0f);

    for (int k = 0; k < voices; ++k)
    {
        const float pan = voices == 1 ? 0.35f : 2.0f * (float) k / (float) (voices - 1) - 1.0f;
        const float x = cx + pan * (a.getWidth() * 0.5f - 3.0f) * (0.12f + 0.88f * detune);
        const float h = a.getHeight() * (0.3f + 0.6f * mix) * (1.0f - 0.3f * std::abs (pan));
        g.setColour (c.withAlpha (0.35f + 0.65f * mix));
        g.fillRoundedRectangle (x - 1.0f, a.getBottom() - h, 2.0f, h, 1.0f);
    }
}

void FxViz::paintSweep (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c)
{
    using namespace sol;
    const int rateId  = fx == Fx::Chorus ? pid::ChorusRate : (fx == Fx::Flanger ? pid::FlangerRate : pid::PhaserRate);
    const int depthId = fx == Fx::Chorus ? pid::ChorusDepth : (fx == Fx::Flanger ? pid::FlangerDepth : pid::PhaserDepth);
    const int mixId   = fx == Fx::Chorus ? pid::ChorusMix : (fx == Fx::Flanger ? pid::FlangerMix : pid::PhaserMix);
    const float offset = fx == Fx::Chorus ? 0.25f : 0.5f * live (fx == Fx::Flanger ? pid::FlangerStereo : pid::PhaserStereo);

    const float cycles = 1.0f + 5.0f * paramInfo (rateId).toNorm (live (rateId));
    const float depth = juce::jmax (0.02f, live (depthId)), mix = live (mixId);
    const float mid = a.getCentreY(), half = a.getHeight() * 0.5f - 1.0f;

    g.setColour (col::grid);
    g.fillRect (a.getX(), mid - 0.5f, a.getWidth(), 1.0f);

    for (int side = 1; side >= 0; --side)
    {
        juce::Path p;
        const int steps = 96;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = (float) i / (float) steps;
            const float y = mid - std::sin (kTwoPi * (cycles * t + (side == 1 ? offset : 0.0f))) * depth * half;
            const float x = a.getX() + a.getWidth() * t;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (c.withAlpha ((side == 1 ? 0.4f : 1.0f) * (0.4f + 0.6f * mix)));
        g.fillPath (stroked (p, 1.5f));
    }
}

void FxViz::paintDelay (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c)
{
    using namespace sol;
    float values[kNumParams] {};
    for (int id = firstParam; id <= lastParam; ++id)
        values[id] = live (id);

    const float time = (float) DelayFx::timeSeconds (values, (double) ctx.display().bpm.load (std::memory_order_relaxed));
    const float feedback = juce::jlimit (0.0f, 0.98f, values[pid::DelayFb]), mix = values[pid::DelayMix];
    const int mode = juce::roundToInt (values[pid::DelayMode]);
    const float window = 2.5f, mid = a.getCentreY(), half = a.getHeight() * 0.5f;

    g.setColour (col::grid);
    g.fillRect (a.getX(), mid - 0.5f, a.getWidth(), 1.0f);
    g.setColour (col::textDim);
    g.fillRoundedRectangle (a.getX(), a.getY(), 2.0f, a.getHeight(), 1.0f);            // the dry sound

    float level = 1.0f;
    for (int tap = 1; tap <= 48; ++tap)
    {
        const float t = time * (float) tap;
        if (t > window || level < 0.03f)
            break;
        const float x = a.getX() + a.getWidth() * t / window;
        const float h = level * half * (0.35f + 0.65f * mix);
        g.setColour (c.withAlpha (0.45f + 0.55f * level));
        const bool up = mode != DelayMode::PingPong || (tap % 2) == 1;
        const bool down = mode != DelayMode::PingPong || (tap % 2) == 0;
        const float shift = mode == DelayMode::Wide ? 2.5f : 0.0f;
        if (up)   g.fillRoundedRectangle (x - 1.0f, mid - h, 2.0f, h, 1.0f);
        if (down) g.fillRoundedRectangle (x - 1.0f + shift, mid, 2.0f, h, 1.0f);
        level *= feedback;
    }
}

void FxViz::paintReverb (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c)
{
    using namespace sol;
    const float decay = live (pid::ReverbDecay), pre = live (pid::ReverbPredelay) * 0.001f;
    const float damp = live (pid::ReverbDamp), mix = live (pid::ReverbMix);
    const auto xAt = [a] (float seconds) { return a.getX() + a.getWidth() * std::sqrt (juce::jlimit (0.0f, 1.0f, seconds / 30.0f)); };

    const auto curve = [&] (float length)
    {
        juce::Path p;
        p.startNewSubPath (xAt (pre), a.getBottom());
        const int steps = 40;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = (float) i / (float) steps;
            p.lineTo (xAt (pre + t * length), a.getBottom() - (1.0f - t) * a.getHeight());
        }
        p.closeSubPath();
        return p;
    };

    const float strength = 0.35f + 0.65f * mix;
    const juce::Path low = curve (decay), high = curve (decay * (1.0f - 0.75f * damp));
    g.setColour (c.withAlpha (0.14f * strength));
    g.fillPath (low);
    g.setColour (c.withAlpha (0.3f * strength));
    g.fillPath (high);
    g.setColour (c.withAlpha (strength));
    g.strokePath (low, juce::PathStrokeType (1.3f));
}

void FxViz::paintEq (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c)
{
    using namespace sol;
    const float sr = 48000.0f;
    Biquad low, mid, high;
    low.setLowShelf (live (pid::EqLowFreq), live (pid::EqLowGain), sr);
    mid.setPeak (live (pid::EqMidFreq), live (pid::EqMidQ), live (pid::EqMidGain), sr);
    high.setHighShelf (live (pid::EqHighFreq), live (pid::EqHighGain), sr);

    const float centre = a.getCentreY(), half = a.getHeight() * 0.5f;
    g.setColour (col::grid);
    g.fillRect (a.getX(), centre - 0.5f, a.getWidth(), 1.0f);

    juce::Path line;
    const int steps = 100;
    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i / (float) steps;
        const float freq = 20.0f * std::pow (1000.0f, t);
        const float db = biquadDb (low, freq, sr) + biquadDb (mid, freq, sr) + biquadDb (high, freq, sr);
        const float x = a.getX() + a.getWidth() * t;
        const float y = centre - juce::jlimit (-1.0f, 1.0f, db / 20.0f) * half;
        if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
    }

    juce::Path fill (line);
    fill.lineTo (a.getRight(), centre);
    fill.lineTo (a.getX(), centre);
    fill.closeSubPath();
    g.setColour (c.withAlpha (0.16f));
    g.fillPath (fill);
    g.setColour (c);
    g.fillPath (stroked (line, 1.5f));
}

void FxViz::paintCompressor (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c)
{
    using namespace sol;
    const float threshold = live (pid::CompThresh), ratio = juce::jmax (1.0f, live (pid::CompRatio));
    const float makeup = live (pid::CompMakeup), mix = live (pid::CompMix);
    const float slope = 1.0f / ratio - 1.0f, knee = 6.0f, floorDb = -60.0f;

    const auto plot = a.withTrimmedRight (10.0f);
    const auto xAt = [plot, floorDb] (float db) { return plot.getX() + plot.getWidth() * (db - floorDb) / -floorDb; };
    const auto yAt = [plot, floorDb] (float db) { return plot.getBottom() - plot.getHeight() * juce::jlimit (0.0f, 1.0f, (db - floorDb) / -floorDb); };

    g.setColour (col::grid);
    g.drawLine (plot.getX(), plot.getBottom(), plot.getRight(), plot.getY(), 1.0f);
    g.fillRect (xAt (threshold) - 0.5f, plot.getY(), 1.0f, plot.getHeight());

    juce::Path line;
    const int steps = 60;
    for (int i = 0; i <= steps; ++i)
    {
        const float in = floorDb + -floorDb * (float) i / (float) steps;
        const float over = in - threshold;
        float change = 0.0f;
        if (over > knee * 0.5f)        change = slope * over;
        else if (over > -knee * 0.5f)  { const float t = over + knee * 0.5f; change = slope * t * t / (2.0f * knee); }
        const float out = in + mix * (change + makeup);
        if (i == 0) line.startNewSubPath (xAt (in), yAt (out)); else line.lineTo (xAt (in), yAt (out));
    }
    g.setColour (c);
    g.fillPath (stroked (line, 1.5f));

    // gain reduction, live
    const juce::Rectangle<float> bar (a.getRight() - 4.0f, a.getY(), 4.0f, a.getHeight());
    g.setColour (col::control);
    g.fillRoundedRectangle (bar, 2.0f);
    const float amount = juce::jlimit (0.0f, 1.0f, -meter / 24.0f);
    if (amount > 0.01f)
    {
        g.setColour (juce::Colour (0xffffb020));
        g.fillRoundedRectangle (bar.withHeight (bar.getHeight() * amount), 2.0f);
    }
}

void FxViz::paintMultiband (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c)
{
    using namespace sol;
    const float depth = live (pid::MbDepth), up = live (pid::MbUp), down = live (pid::MbDown);
    const float gains[3] = { live (pid::MbLow), live (pid::MbMid), live (pid::MbHigh) };
    const float mid = a.getCentreY(), half = a.getHeight() * 0.5f;
    const float w = a.getWidth() / 3.0f;

    g.setColour (col::grid);
    g.fillRect (a.getX(), mid - 0.5f, a.getWidth(), 1.0f);

    for (int band = 0; band < 3; ++band)
    {
        const float x = a.getX() + w * (float) band + 5.0f, bw = w - 10.0f;
        const float centre = mid - gains[band] / 12.0f * half * 0.4f;
        const float above = juce::jmax (1.5f, depth * up * half * 0.6f), below = juce::jmax (1.5f, depth * down * half * 0.6f);
        g.setColour (c.withAlpha (0.85f));
        g.fillRoundedRectangle (x, centre - above, bw, above, 2.0f);
        g.setColour (c.withAlpha (0.35f));
        g.fillRoundedRectangle (x, centre, bw, below, 2.0f);
    }
}

// =============================================================================================
FxStrip::FxStrip (UiContext& c, int effect)
    : fx (effect), ctx (c), power (c, sol::fxOnParam (effect), {}, Toggle::Style::Power)
{
    using namespace sol;
    addAndMakeVisible (power);
    power.onValueChange = [this] { repaint(); };

    const auto knobs = [this] (int firstColumn, std::initializer_list<int> ids)
    {
        int column = firstColumn;
        for (int id : ids)
            add<Knob> (column++, 1, id);
    };

    switch (fx)
    {
        case Fx::Distortion:
            add<ChoiceBox> (0, 2, pid::DistType);
            knobs (2, { pid::DistDrive, pid::DistTone, pid::DistMix, pid::DistLevel });
            break;
        case Fx::Filter:
            add<ChoiceBox> (0, 2, pid::FxfType);
            knobs (2, { pid::FxfCutoff, pid::FxfRes, pid::FxfDrive, pid::FxfMorph, pid::FxfMix });
            break;
        case Fx::Hyper:
            knobs (0, { pid::HyperRate, pid::HyperDetune });
            add<NumBox> (2, 1, pid::HyperVoices);
            knobs (3, { pid::HyperDimension, pid::HyperMix });
            break;
        case Fx::Chorus:
            knobs (0, { pid::ChorusRate, pid::ChorusDepth, pid::ChorusDelay, pid::ChorusFb, pid::ChorusMix });
            break;
        case Fx::Flanger:
            knobs (0, { pid::FlangerRate, pid::FlangerDepth, pid::FlangerFb, pid::FlangerStereo, pid::FlangerMix });
            break;
        case Fx::Phaser:
            knobs (0, { pid::PhaserRate, pid::PhaserDepth, pid::PhaserFreq, pid::PhaserFb, pid::PhaserStereo, pid::PhaserMix });
            break;
        case Fx::Delay:
            delaySync = &add<Toggle> (0, 1, pid::DelaySync);
            delayTime = &add<Knob> (1, 1, pid::DelayTime);
            delayDivision = &add<ChoiceBox> (1, 1, pid::DelayDiv);
            add<Knob> (2, 1, pid::DelayFb);
            add<ChoiceBox> (3, 2, pid::DelayMode);
            knobs (5, { pid::DelayLowCut, pid::DelayHighCut, pid::DelayMix });
            delaySync->onValueChange = [this] { updateDelayControls(); };
            updateDelayControls();
            break;
        case Fx::Reverb:
            knobs (0, { pid::ReverbSize, pid::ReverbDecay, pid::ReverbPredelay, pid::ReverbDamp, pid::ReverbLowCut,
                        pid::ReverbHighCut, pid::ReverbMod, pid::ReverbMix });
            break;
        case Fx::Eq:
            knobs (0, { pid::EqLowFreq, pid::EqLowGain, pid::EqMidFreq, pid::EqMidGain, pid::EqMidQ, pid::EqHighFreq, pid::EqHighGain });
            break;
        case Fx::Compressor:
            knobs (0, { pid::CompThresh, pid::CompRatio, pid::CompAttack, pid::CompRelease, pid::CompMakeup, pid::CompMix });
            break;
        default:
            knobs (0, { pid::MbDepth, pid::MbTime, pid::MbUp, pid::MbDown, pid::MbLow, pid::MbMid, pid::MbHigh, pid::MbOut });
            break;
    }

    if (fx == Fx::Filter)
        viz = std::make_unique<FilterDisplay> (c, FilterIds { pid::FxfOn, pid::FxfType, pid::FxfCutoff, pid::FxfRes, pid::FxfDrive, pid::FxfMorph });
    else
        viz = std::make_unique<FxViz> (c, fx);
    addAndMakeVisible (*viz);
}

void FxStrip::updateDelayControls()
{
    if (delaySync == nullptr || delayTime == nullptr || delayDivision == nullptr)
        return;
    const bool synced = delaySync->isOn();
    delayTime->setVisible (! synced);
    delayDivision->setVisible (synced);
}

void FxStrip::resized()
{
    const int h = getHeight(), top = (h - 50) / 2;
    power.setBounds (26, (h - 18) / 2, 20, 18);
    for (auto& slot : slots)
        slot.comp->setBounds (kSlotLeft + slot.column * kSlotWidth, top, slot.span * kSlotWidth, 50);
    viz->setBounds (getWidth() - kVizWidth - 6, 5, kVizWidth, h - 10);
}

void FxStrip::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (col::panel);
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (dragging ? col::accent.withAlpha (0.6f) : col::panelEdge);
    g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);

    icon::grip (g, juce::Rectangle<float> (4.0f, 0.0f, 18.0f, b.getHeight()), dragging ? col::text : col::textFaint);
    drawText (g, juce::String (sol::fxName (fx)).toUpperCase(), juce::Rectangle<float> (52.0f, 0.0f, 120.0f, b.getHeight()),
              power.isOn() ? col::text : col::textDim, 11.0f, Weight::SemiBold, juce::Justification::centredLeft, 0.1f);
}

void FxStrip::paintOverChildren (juce::Graphics& g)
{
    if (! power.isOn())
    {
        g.setColour (col::panel.withAlpha (0.6f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().withTrimmedLeft ((float) kSlotLeft - 6.0f).reduced (1.0f), 5.0f);
    }
}

void FxStrip::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (e.x < 26 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void FxStrip::mouseDown (const juce::MouseEvent& e)
{
    dragging = e.x < 26 && ! e.mods.isPopupMenu();
    if (dragging)
    {
        toFront (false);
        repaint();
    }
}

void FxStrip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging && onDrag && getParentComponent() != nullptr)
        onDrag (fx, e.getEventRelativeTo (getParentComponent()).y);
}

void FxStrip::mouseUp (const juce::MouseEvent&)
{
    if (dragging)
    {
        dragging = false;
        repaint();
    }
}

// =============================================================================================
FxPage::FxPage (UiContext& c) : ctx (c), modBar (c)
{
    addAndMakeVisible (modBar);
    for (int fx = 0; fx < sol::Fx::Count; ++fx)
    {
        auto* strip = strips.add (new FxStrip (c, fx));
        strip->onDrag = [this] (int effect, int y) { dragStrip (effect, y); };
        addAndMakeVisible (strip);
    }
    order = c.patch().fxOrder;
    ctx.addListener (this);
}

FxPage::~FxPage()
{
    ctx.removeListener (this);
    auto& animator = juce::Desktop::getInstance().getAnimator();
    for (auto* strip : strips)
        animator.cancelAnimation (strip, false);
}

void FxPage::resized()
{
    modBar.setBounds (8, 0, getWidth() - 16, 26);
    layout (false);
}

void FxPage::layout (bool animate)
{
    auto& animator = juce::Desktop::getInstance().getAnimator();
    for (int i = 0; i < sol::Fx::Count; ++i)
    {
        auto* strip = strips[order.slot[i]];
        const juce::Rectangle<int> target (8, kStripTop + i * kStripPitch, getWidth() - 16, kStripHeight);
        if (animate && isShowing() && ! strip->getBounds().isEmpty() && strip->getBounds() != target)
            animator.animateComponent (strip, target, 1.0f, 110, false, 1.0, 1.0);
        else
        {
            animator.cancelAnimation (strip, false);
            strip->setBounds (target);
        }
    }
}

void FxPage::dragStrip (int fx, int y)
{
    const int target = juce::jlimit (0, sol::Fx::Count - 1, (y - kStripTop) / kStripPitch);
    int from = -1;
    for (int i = 0; i < sol::Fx::Count; ++i)
        if (order.slot[i] == fx) from = i;
    if (from < 0 || from == target || y < kStripTop - kStripPitch)
        return;

    const uint8_t moved = order.slot[from];
    if (from < target) for (int i = from; i < target; ++i) order.slot[i] = order.slot[i + 1];
    else               for (int i = from; i > target; --i) order.slot[i] = order.slot[i - 1];
    order.slot[target] = moved;

    ctx.proc.setFxOrder (order);
    layout (true);
}

void FxPage::patchChanged()
{
    const auto& o = ctx.patch().fxOrder;
    if (std::memcmp (o.slot, order.slot, sizeof (order.slot)) != 0)
    {
        order = o;
        layout (false);
    }
}

// =============================================================================================
// Bar that shows and sets how far a route moves its destination.
class MatrixPage::AmountBar : public juce::Component, public juce::SettableTooltipClient
{
public:
    AmountBar() { setTooltip ("Drag to set the depth. Shift for fine steps, double-click for zero."); }

    void set (float newValue, juce::Colour newColour, bool isBipolar)
    {
        if (! juce::exactlyEqual (newValue, value) || newColour != colour || isBipolar != bipolar)
        {
            value = newValue;
            colour = newColour;
            bipolar = isBipolar;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.0f, 5.0f);
        g.setColour (hover || dragging ? col::controlHi : col::control);
        g.fillRoundedRectangle (b, 4.0f);

        const float cx = b.getCentreX(), half = b.getWidth() * 0.5f - 2.0f;
        const float extent = std::abs (value) * half;
        if (extent > 0.5f)
        {
            g.setColour (colour.withAlpha (0.75f));
            const auto inner = b.reduced (2.0f, 3.0f);
            if (bipolar) g.fillRoundedRectangle (cx - extent, inner.getY(), extent * 2.0f, inner.getHeight(), 2.0f);
            else         g.fillRoundedRectangle (value < 0.0f ? cx - extent : cx, inner.getY(), extent, inner.getHeight(), 2.0f);
        }
        g.setColour (col::textFaint);
        g.fillRect (cx - 0.5f, b.getY() + 2.0f, 1.0f, b.getHeight() - 4.0f);

        const int percent = juce::roundToInt (value * 100.0f);
        drawText (g, (percent > 0 ? "+" : "") + juce::String (percent) + "%", b, col::text, 11.0f, Weight::Medium);
    }

    void mouseEnter (const juce::MouseEvent&) override   { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override    { hover = false; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        lastX = e.position.x;
        working = value;
        dragging = true;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float dx = e.position.x - lastX;
        lastX = e.position.x;
        working = juce::jlimit (-1.0f, 1.0f, working + dx / juce::jmax (40.0f, (float) getWidth() * 0.5f) * (e.mods.isShiftDown() ? 0.1f : 1.0f));
        if (onChange) onChange (std::round (working * 200.0f) / 200.0f);
    }

    void mouseUp (const juce::MouseEvent&) override       { dragging = false; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { if (onChange) onChange (0.0f); }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (std::abs (wheel.deltaY) < 1.0e-4f)
        {
            juce::Component::mouseWheelMove (e, wheel);          // let the list scroll sideways gestures through
            return;
        }
        if (! e.mods.isShiftDown())
        {
            juce::Component::mouseWheelMove (e, wheel);          // plain wheel scrolls the list
            return;
        }
        const float step = wheel.deltaY * (wheel.isReversed ? -1.0f : 1.0f) * 0.25f;
        if (onChange) onChange (juce::jlimit (-1.0f, 1.0f, std::round ((value + step) * 100.0f) / 100.0f));
    }

    std::function<void (float)> onChange;

private:
    float value = 0.0f, working = 0.0f, lastX = 0.0f;
    juce::Colour colour = col::accent;
    bool bipolar = false, hover = false, dragging = false;
};

// ---------------------------------------------------------------------------------------------
class MatrixPage::Row : public juce::Component
{
public:
    Row (MatrixPage& p, int rowIndex) : index (rowIndex), page (p)
    {
        for (auto* b : { &source, &via, &dest, &bipolar, &remove })
            addAndMakeVisible (*b);
        addAndMakeVisible (amount);

        source.drawIcon = [this] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour) { paintSourceButton (g, a, route().source, "Choose a source"); };
        via.drawIcon    = [this] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour) { paintSourceButton (g, a, route().via, "-"); };
        dest.drawIcon   = [this] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour)
        {
            const int d = route().dest;
            const bool valid = d >= 0 && d < sol::kNumParams;
            drawText (g, valid ? toJuce (sol::paramInfo (d).name) : juce::String ("Choose a destination"),
                      a.withTrimmedLeft (9.0f).withTrimmedRight (18.0f), valid ? col::text : col::textDim, 11.5f, Weight::Medium,
                      juce::Justification::centredLeft);
            icon::chevron (g, juce::Rectangle<float> (a.getRight() - 15.0f, a.getCentreY() - 4.0f, 8.0f, 8.0f), 3, col::textDim, 1.3f);
        };
        remove.filled = false;
        remove.drawIcon = [] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c) { icon::cross (g, a, c); };
        remove.setTooltip ("Remove this route");
        bipolar.setButtonText ("BIPOLAR");
        bipolar.textHeight = 9.5f;
        bipolar.weight = Weight::SemiBold;
        bipolar.setTooltip ("Swing both ways around the knob's setting, instead of one way from it");

        source.onClick = [this] { showSourceMenu (false); };
        via.onClick = [this] { showSourceMenu (true); };
        dest.onClick = [this] { showDestMenu(); };
        bipolar.onClick = [this] { change ([] (sol::ModConnection& c) { c.bipolar = ! c.bipolar; }); };
        amount.onChange = [this] (float v) { change ([v] (sol::ModConnection& c) { c.amount = v; }); };

        // removing a route rebuilds the list, so let this click finish first
        remove.onClick = [this]
        {
            juce::Component::SafePointer<MatrixPage> safePage (&page);
            const int i = index;
            juce::MessageManager::callAsync ([safePage, i]
            {
                if (safePage == nullptr) return;
                sol::ModMatrix m = safePage->ctx.patch().matrix;
                m.remove (i);
                safePage->ctx.setMatrix (m);
            });
        };

        refresh();
    }

    void resized() override
    {
        const int h = getHeight();
        source.setBounds (kColSource, 4, 176, h - 8);
        via.setBounds (kColVia, 4, 160, h - 8);
        dest.setBounds (kColDest, 4, 250, h - 8);
        amount.setBounds (kColAmount, 0, 190, h);
        bipolar.setBounds (kColBipolar, 5, 68, h - 10);
        remove.setBounds (kColRemove, 4, 24, h - 8);
    }

    void refresh()
    {
        const auto& c = route();
        amount.set (c.amount, modColour (c.source), c.bipolar);
        bipolar.lit = c.bipolar;
        repaint();
    }

    const int index;

private:
    const sol::ModConnection& route() const   { return page.ctx.patch().matrix.c[juce::jlimit (0, sol::kMaxModConnections - 1, index)]; }

    void paintSourceButton (juce::Graphics& g, juce::Rectangle<float> a, int s, const char* placeholder)
    {
        const bool valid = s > sol::ModSrc::None && s < sol::ModSrc::Count;
        if (valid)
        {
            g.setColour (modColour (s));
            g.fillEllipse (a.getX() + 9.0f, a.getCentreY() - 3.0f, 6.0f, 6.0f);
        }
        drawText (g, valid ? juce::String (sol::modSourceName (s)) : juce::String (placeholder),
                  a.withTrimmedLeft (valid ? 22.0f : 9.0f).withTrimmedRight (18.0f), valid ? col::text : col::textDim, 11.5f, Weight::Medium,
                  juce::Justification::centredLeft);
        icon::chevron (g, juce::Rectangle<float> (a.getRight() - 15.0f, a.getCentreY() - 4.0f, 8.0f, 8.0f), 3, col::textDim, 1.3f);
    }

    void change (const std::function<void (sol::ModConnection&)>& edit)
    {
        sol::ModMatrix m = page.ctx.patch().matrix;
        if (index >= m.count)
            return;

        sol::ModConnection edited = m.c[index];
        edit (edited);
        if (edited.source > sol::ModSrc::None && edited.dest >= 0)
            for (int j = 0; j < m.count; ++j)
                if (j != index && m.c[j].source == edited.source && m.c[j].dest == edited.dest)
                {
                    if (page.ctx.showMessage)
                        page.ctx.showMessage (juce::String (sol::modSourceName (edited.source)) + " already modulates "
                                              + toJuce (sol::paramInfo (edited.dest).name));
                    return;
                }

        m.c[index] = edited;
        page.ctx.setMatrix (m);
    }

    void showSourceMenu (bool forVia)
    {
        juce::PopupMenu m;
        juce::Component::SafePointer<Row> self (this);
        const int current = forVia ? route().via : route().source;

        if (forVia)
        {
            m.addItem ("Nothing", true, current == sol::ModSrc::None,
                       [self] { if (self != nullptr) self->change ([] (sol::ModConnection& c) { c.via = sol::ModSrc::None; }); });
            m.addSeparator();
        }
        for (int s = 1; s < sol::ModSrc::Count; ++s)
        {
            m.addItem (sol::modSourceName (s), true, s == current, [self, s, forVia]
            {
                if (self == nullptr) return;
                self->change ([s, forVia] (sol::ModConnection& c)
                {
                    if (forVia) { c.via = (int16_t) s; return; }
                    if (c.source == sol::ModSrc::None)
                    {
                        // a new route: start it off the way this kind of source usually works
                        c.bipolar = sol::modSourceIsBipolar (s);
                        if (juce::exactlyEqual (c.amount, 0.0f)) c.amount = c.bipolar ? 0.25f : 0.35f;
                    }
                    c.source = (int16_t) s;
                });
            });
            if (s == sol::ModSrc::Env4 || s == sol::ModSrc::Lfo4 || s == sol::ModSrc::Macro4)
                m.addSeparator();
        }
        m.showMenuAsync (menuOptions (forVia ? &via : &source).withMinimumWidth (160));
    }

    void showDestMenu()
    {
        // grouped the way the instrument is laid out
        static const char* const groupOrder[] = {
            "Osc A", "Osc B", "Osc C", "Sub", "Noise", "Filter 1", "Filter 2", "Filters", "Voice",
            "Env 1", "Env 2", "Env 3", "Env 4", "LFO 1", "LFO 2", "LFO 3", "LFO 4", nullptr,
            "Distortion", "FX Filter", "Hyper", "Chorus", "Flanger", "Phaser", "Delay", "Reverb", "EQ", "Compressor", "Multiband", nullptr,
            "Master" };

        juce::PopupMenu m;
        juce::Component::SafePointer<Row> self (this);
        const int current = route().dest;
        const auto& params = sol::paramTable();

        for (const char* group : groupOrder)
        {
            if (group == nullptr)
            {
                m.addSeparator();
                continue;
            }

            juce::PopupMenu sub;
            bool holdsCurrent = false;
            for (int id = 0; id < sol::kNumParams; ++id)
            {
                const auto& param = params[(size_t) id];
                if (! param.isModulatable() || param.group != group)
                    continue;
                holdsCurrent = holdsCurrent || id == current;
                sub.addItem (shortParamName (param), true, id == current,
                             [self, id] { if (self != nullptr) self->change ([id] (sol::ModConnection& c) { c.dest = (int16_t) id; }); });
            }
            if (sub.getNumItems() == 0)
                continue;

            juce::PopupMenu::Item item (group);
            item.subMenu = std::make_unique<juce::PopupMenu> (sub);
            item.isTicked = holdsCurrent;
            m.addItem (std::move (item));
        }
        m.showMenuAsync (menuOptions (&dest).withMinimumWidth (dest.getWidth()));
    }

    MatrixPage& page;
    FlatButton source, via, dest, bipolar, remove;
    AmountBar amount;
};

// ---------------------------------------------------------------------------------------------
MatrixPage::MatrixPage (UiContext& c)
    : ctx (c), table (c, "MODULATION MATRIX"), info (c, "PATCH"), tips (c, "TIPS"), global (c, "GLOBAL")
{
    using namespace sol;
    for (auto* p : { &table, &info, &tips })
    {
        p->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (*p);
    }
    addAndMakeVisible (global);

    global.setGrid (8, 30, 60, 50, 58);
    global.choice (0, 0, 2, pid::Oversample);
    global.toggle (0, 2, pid::LimiterOn);
    global.knob (0, 3, pid::MasterTune);
    global.num (0, 4, pid::Transpose);
    global.toggle (1, 0, pid::MpeOn);
    global.num (1, 1, pid::MpeBend);

    addButton.textHeight = 9.5f;
    addButton.weight = Weight::SemiBold;
    addButton.setTooltip ("Add a modulation route");
    addButton.onClick = [this] { addRoute(); };
    addAndMakeVisible (addButton);

    viewport.setViewedComponent (&rowHolder, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);

    for (auto* editor : { &author, &notes })
    {
        editor->setFont (uiFont (12.5f));
        editor->setIndents (7, 5);
        editor->onFocusLost = [this] { commitInfo(); };
        addAndMakeVisible (*editor);
    }
    author.setInputRestrictions (64);
    author.setTextToShowWhenEmpty ("Who made this sound", col::textFaint);
    author.onReturnKey = [this] { commitInfo(); };
    notes.setMultiLine (true, true);
    notes.setReturnKeyStartsNewLine (true);
    notes.setInputRestrictions (2000);
    notes.setTextToShowWhenEmpty ("Notes: what it is for, how to play it", col::textFaint);

    ctx.addListener (this);
    rebuild();
    patchChanged();
}

MatrixPage::~MatrixPage()
{
    cancelPendingUpdate();
    ctx.removeListener (this);
}

void MatrixPage::resized()
{
    const int h = getHeight() - 6;
    table.setBounds (8, 0, 940, h);
    addButton.setBounds (table.getRight() - 96, 4, 88, 18);
    viewport.setBounds (table.getX() + 6, 52, table.getWidth() - 12, h - 58);

    const int x = 956, w = 316;
    global.setBounds (x, 0, w, 148);
    info.setBounds (x, 156, w, 292);
    tips.setBounds (x, 456, w, h - 456);

    author.setBounds (x + 12, info.getY() + 96, w - 24, 26);
    notes.setBounds (x + 12, info.getY() + 148, w - 24, info.getHeight() - 160);
    rebuild();
}

void MatrixPage::paintOverChildren (juce::Graphics& g)
{
    // column headings
    const float hx = (float) viewport.getX(), hy = 28.0f;
    const auto heading = [&] (const char* text, int column)
    {
        drawText (g, text, juce::Rectangle<float> (hx + (float) column + 9.0f, hy, 200.0f, 22.0f), col::textFaint, 9.5f, Weight::SemiBold,
                  juce::Justification::centredLeft, 0.08f);
    };
    heading ("SOURCE", kColSource);
    heading ("SCALED BY", kColVia);
    heading ("DESTINATION", kColDest);
    heading ("AMOUNT", kColAmount);

    if (rows.isEmpty())
    {
        const auto area = viewport.getBounds().toFloat();
        drawText (g, "Nothing is being modulated yet", area.withHeight (40.0f).withCentre ({ area.getCentreX(), area.getY() + 120.0f }),
                  col::textDim, 15.0f, Weight::Medium);
        drawText (g, "Drag a modulator onto any knob, or add a route here.", area.withHeight (24.0f).withCentre ({ area.getCentreX(), area.getY() + 148.0f }),
                  col::textFaint, 12.5f);
    }

    // the patch card
    const auto card = info.getBounds().toFloat();
    const auto label = [&] (const char* text, float y)
    {
        drawText (g, text, juce::Rectangle<float> (card.getX() + 13.0f, card.getY() + y, 200.0f, 14.0f), col::textFaint, 9.5f, Weight::SemiBold,
                  juce::Justification::centredLeft, 0.08f);
    };
    label ("NAME", 30.0f);
    drawText (g, patchName, juce::Rectangle<float> (card.getX() + 13.0f, card.getY() + 44.0f, card.getWidth() - 26.0f, 20.0f), col::text, 14.0f,
              Weight::SemiBold, juce::Justification::centredLeft);
    drawText (g, patchCategory, juce::Rectangle<float> (card.getX() + 13.0f, card.getY() + 62.0f, card.getWidth() - 26.0f, 16.0f), col::textDim, 11.5f,
              Weight::Regular, juce::Justification::centredLeft);
    label ("AUTHOR", 82.0f);
    label ("NOTES", 134.0f);

    // tips
    static const char* const lines[] = {
        "Drag a modulator onto a knob to connect it.",
        "Drag the dot under a knob to set the depth.",
        "Double-click that dot to remove the connection.",
        "Right-click any control for more options.",
        "Double-click a control to reset it.",
        "Alt-click a control to type a value.",
        "Hold Shift while dragging for fine steps.",
        "Drop audio onto an oscillator to load it." };
    const auto tipCard = tips.getBounds().toFloat();
    float y = tipCard.getY() + 32.0f;
    for (const char* line : lines)
    {
        if (y + 18.0f > tipCard.getBottom() - 6.0f)
            break;
        g.setColour (col::textFaint);
        g.fillEllipse (tipCard.getX() + 14.0f, y + 6.5f, 3.0f, 3.0f);
        drawText (g, line, juce::Rectangle<float> (tipCard.getX() + 24.0f, y, tipCard.getWidth() - 34.0f, 16.0f), col::textDim, 11.5f, Weight::Regular,
                  juce::Justification::centredLeft);
        y += 21.0f;
    }
}

void MatrixPage::rebuild()
{
    const int count = ctx.patch().matrix.count;
    if (rows.size() != count)
    {
        rows.clear();
        for (int i = 0; i < count; ++i)
            rowHolder.addAndMakeVisible (rows.add (new Row (*this, i)));
    }

    const int w = juce::jmax (100, viewport.getWidth() - viewport.getScrollBarThickness());
    rowHolder.setSize (w, juce::jmax (1, count * kRowHeight));
    for (int i = 0; i < rows.size(); ++i)
        rows[i]->setBounds (0, i * kRowHeight, w, kRowHeight);
    repaint();
}

void MatrixPage::handleAsyncUpdate()
{
    rebuild();
}

void MatrixPage::patchChanged()
{
    const auto& patch = ctx.patch();
    if (patch.matrix.count != rows.size())
        triggerAsyncUpdate();               // a row may be in the middle of handling a click
    else
        for (auto* row : rows)
            row->refresh();

    if (patch.name != patchName || patch.category != patchCategory)
    {
        patchName = patch.name;
        patchCategory = patch.category;
        repaint();
    }
    if (! author.hasKeyboardFocus (true) && author.getText() != patch.author)
        author.setText (patch.author, false);
    if (! notes.hasKeyboardFocus (true) && notes.getText() != patch.notes)
        notes.setText (patch.notes, false);
}

void MatrixPage::addRoute()
{
    sol::ModMatrix m = ctx.patch().matrix;
    if (m.find (sol::ModSrc::None, -1) >= 0)
        return;                             // there is already an empty row waiting to be filled in
    if (m.add (sol::ModSrc::None, -1, 0.0f, false) < 0)
    {
        if (ctx.showMessage) ctx.showMessage ("The modulation matrix is full");
        return;
    }
    ctx.setMatrix (m);

    juce::Component::SafePointer<MatrixPage> self (this);
    juce::MessageManager::callAsync ([self] { if (self != nullptr) self->viewport.setViewPosition (0, self->rowHolder.getHeight()); });
}

void MatrixPage::commitInfo()
{
    const auto& patch = ctx.patch();
    const juce::String a = author.getText().trim(), n = notes.getText();
    if (a != patch.author && a.isNotEmpty())
        settings::setAuthor (a);                        // typed by hand: remember it for the next new sound
    if (a != patch.author || n != patch.notes)
        ctx.proc.setPatchInfo (a, n);
}

} // namespace soliton
