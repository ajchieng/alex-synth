#include "Displays.h"

namespace soliton
{

namespace
{
    float quantise (float v, float steps) noexcept   { return std::round (v * steps) / steps; }

    void fillDisplay (juce::Graphics& g, juce::Rectangle<float> b)
    {
        g.setColour (col::display);
        g.fillRoundedRectangle (b, 4.0f);
    }

    juce::Path strokePath (const juce::Path& p, float thickness)
    {
        juce::Path out;
        juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (out, p);
        return out;
    }
}

// =============================================================================================
OscDisplay::OscDisplay (UiContext& c, int oscIndex) : ctx (c), osc (oscIndex)
{
    ctx.addListener (this);
    patchChanged();
    shown = readState();
    setTooltip ("Drag to move through the sound. Drop an audio file here to load it. Double-click a wavetable to edit it.");
}

OscDisplay::~OscDisplay()
{
    ctx.removeListener (this);
}

float OscDisplay::live (int offset) const
{
    const int id = sol::oscParam (osc, offset);
    const float n = ctx.display().modNorm[id].load (std::memory_order_relaxed);
    return n >= 0.0f ? sol::paramInfo (id).toValue (n) : ctx.value (id);
}

OscDisplay::State OscDisplay::readState() const
{
    using namespace sol;
    State s;
    s.v[0] = p (OscP::On);
    s.v[1] = p (OscP::Type);
    s.v[2] = quantise (live (OscP::Pos), 600.0f);
    s.v[3] = p (OscP::WarpMode);
    s.v[4] = quantise (live (OscP::Warp), 400.0f);
    s.v[5] = p (OscP::SmpLoop);
    s.v[6] = quantise (live (OscP::SmpLoopStart), 600.0f);
    s.v[7] = quantise (live (OscP::SmpLoopEnd), 600.0f);
    s.v[8] = p (OscP::SmpReverse);
    s.v[9] = quantise (live (OscP::GrnSpray), 200.0f);
    const bool sounding = ctx.display().activeVoices.load (std::memory_order_relaxed) > 0 && s.v[0] > 0.5f;
    s.v[10] = sounding ? quantise (ctx.display().oscPos[osc].load (std::memory_order_relaxed), 600.0f) : -1.0f;
    s.v[11] = quantise (p (OscP::Pos), 600.0f);
    return s;
}

void OscDisplay::patchChanged()
{
    const auto& res = ctx.resources();
    table = res != nullptr ? res->table[osc] : nullptr;
    sample = res != nullptr ? res->sample[osc] : nullptr;
    missing = ctx.proc.missingSample (osc);
    repaint();
}

void OscDisplay::tick()
{
    const State s = readState();
    if (! (s == shown))
    {
        shown = s;
        repaint();
    }
}

void OscDisplay::buildOverview (const sol::SampleData& smp)
{
    overviewFor = &smp;
    const int columns = juce::jmax (8, (int) plot().getWidth());
    lo.assign ((size_t) columns, 0.0f);
    hi.assign ((size_t) columns, 0.0f);

    const int mip = juce::jmin (smp.numMips - 1, 3);
    const int frames = (smp.numFrames + (1 << mip) - 1) >> mip;
    if (frames < 2)
        return;

    for (int c = 0; c < columns; ++c)
    {
        const int a = (int) ((juce::int64) c * frames / columns);
        const int b = juce::jmax (a + 1, (int) ((juce::int64) (c + 1) * frames / columns));
        const int step = juce::jmax (1, (b - a) / 256);
        float mn = 1.0f, mx = -1.0f;
        for (int ch = 0; ch < smp.numChannels; ++ch)
        {
            const float* d = smp.data (ch, mip);
            for (int i = a; i < b && i < frames; i += step)
            {
                mn = juce::jmin (mn, d[i]);
                mx = juce::jmax (mx, d[i]);
            }
        }
        if (mn > mx) mn = mx = 0.0f;
        lo[(size_t) c] = juce::jlimit (-1.0f, 1.0f, mn);
        hi[(size_t) c] = juce::jlimit (-1.0f, 1.0f, mx);
    }
}

void OscDisplay::paintWavetable (juce::Graphics& g, const State& s)
{
    const auto pl = plot().withTrimmedBottom (8.0f);
    const float mid = pl.getCentreY(), amp = pl.getHeight() * 0.5f;
    const juce::Colour c = s.v[0] > 0.5f ? colour : col::textFaint;

    g.setColour (col::grid);
    g.fillRect (pl.getX(), mid - 0.5f, pl.getWidth(), 1.0f);

    if (table == nullptr)
        return;

    const int n = juce::jmax (16, (int) pl.getWidth());
    juce::Path wave;
    for (int i = 0; i <= n; ++i)
    {
        const float phase = (float) i / (float) n;
        const float v = sol::WavetableOsc::preview (*table, s.v[2], juce::roundToInt (s.v[3]), s.v[4], phase);
        const float x = pl.getX() + phase * pl.getWidth();
        const float y = mid - juce::jlimit (-1.0f, 1.0f, v) * amp * 0.94f;
        if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
    }

    juce::Path fill (wave);
    fill.lineTo (pl.getRight(), mid);
    fill.lineTo (pl.getX(), mid);
    fill.closeSubPath();
    g.setColour (c.withAlpha (0.14f));
    g.fillPath (fill);
    g.setColour (c);
    g.fillPath (strokePath (wave, 1.6f));

    // where we are in the table
    const juce::Rectangle<float> bar (pl.getX(), (float) getHeight() - 9.0f, pl.getWidth(), 3.0f);
    g.setColour (col::control);
    g.fillRoundedRectangle (bar, 1.5f);
    if (table->numFrames() > 1)
    {
        const float thumb = juce::jmax (10.0f, bar.getWidth() / (float) table->numFrames());
        const float base = bar.getX() + s.v[11] * (bar.getWidth() - thumb);
        const float now = bar.getX() + s.v[2] * (bar.getWidth() - thumb);
        g.setColour (c.withAlpha (0.35f));
        g.fillRoundedRectangle (base, bar.getY(), thumb, 3.0f, 1.5f);
        g.setColour (c);
        g.fillRoundedRectangle (now, bar.getY(), thumb, 3.0f, 1.5f);
        drawText (g, juce::String (1 + juce::roundToInt (s.v[2] * (float) (table->numFrames() - 1))) + " / " + juce::String (table->numFrames()),
                  getLocalBounds().toFloat().reduced (8.0f, 5.0f).removeFromTop (12.0f), col::textFaint, 9.5f, Weight::Medium,
                  juce::Justification::centredRight);
    }
}

void OscDisplay::paintSample (juce::Graphics& g, const State& s, bool granular)
{
    const auto pl = plot();
    const float mid = pl.getCentreY(), amp = pl.getHeight() * 0.5f;
    const bool on = s.v[0] > 0.5f;
    const juce::Colour c = on ? colour : col::textFaint;

    if (sample == nullptr)
    {
        drawText (g, missing.isNotEmpty() ? "Sample not found: " + missing : juce::String ("No sample"), pl,
                  missing.isNotEmpty() ? col::warn : col::textFaint, 11.5f, Weight::Medium);
        return;
    }

    if (overviewFor != sample.get())
        buildOverview (*sample);

    auto xOf = [&] (float v01) { return pl.getX() + juce::jlimit (0.0f, 1.0f, v01) * pl.getWidth(); };
    const bool looped = ! granular && juce::roundToInt (s.v[5]) != sol::LoopMode::OneShot;

    if (looped)
    {
        const float a = xOf (juce::jmin (s.v[6], s.v[7])), b = xOf (juce::jmax (s.v[6], s.v[7]));
        g.setColour (c.withAlpha (0.1f));
        g.fillRect (a, pl.getY(), b - a, pl.getHeight());
    }
    else if (granular)
    {
        const float half = s.v[9] * s.v[9] * 0.5f;
        const float a = xOf (s.v[2] - half), b = xOf (s.v[2] + half);
        g.setColour (c.withAlpha (0.13f));
        g.fillRect (a, pl.getY(), juce::jmax (2.0f, b - a), pl.getHeight());
    }

    g.setColour (c.withAlpha (on ? 0.8f : 0.45f));
    const int columns = (int) lo.size();
    for (int i = 0; i < columns; ++i)
    {
        const float top = mid - hi[(size_t) i] * amp, bottom = mid - lo[(size_t) i] * amp;
        g.fillRect (pl.getX() + (float) i, top, 1.0f, juce::jmax (1.0f, bottom - top));
    }

    auto marker = [&] (float v01, juce::Colour mc, bool flagRight)
    {
        const float x = xOf (v01);
        g.setColour (mc);
        g.fillRect (x - 0.5f, pl.getY(), 1.0f, pl.getHeight());
        juce::Path flag;
        flag.addTriangle (x, pl.getY(), x + (flagRight ? 6.0f : -6.0f), pl.getY(), x, pl.getY() + 6.0f);
        g.fillPath (flag);
    };

    if (looped)
    {
        marker (s.v[6], c, true);
        marker (s.v[7], c, false);
    }
    marker (granular ? s.v[2] : s.v[11], col::text, true);

    if (s.v[10] >= 0.0f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillRect (xOf (s.v[10]) - 0.5f, pl.getY(), 1.0f, pl.getHeight());
    }
}

void OscDisplay::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    fillDisplay (g, b);
    shown = readState();
    const int type = juce::roundToInt (shown.v[1]);

    if (type == sol::OscType::Wavetable)
        paintWavetable (g, shown);
    else
        paintSample (g, shown, type == sol::OscType::Granular);

    if (fileOver)
    {
        g.setColour (col::display.withAlpha (0.8f));
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (colour);
        g.drawRoundedRectangle (b.reduced (1.0f), 4.0f, 1.5f);
        drawText (g, type == sol::OscType::Wavetable ? "Drop to import as a wavetable" : "Drop to load this sample", b, col::text, 12.0f, Weight::Medium);
    }
}

void OscDisplay::mouseDown (const juce::MouseEvent& e)
{
    using namespace sol;
    const int type = juce::roundToInt (p (OscP::Type));
    const auto pl = plot();
    const float x01 = juce::jlimit (0.0f, 1.0f, (e.position.x - pl.getX()) / pl.getWidth());

    dragHandle = 0;
    if (type == OscType::Sample && juce::roundToInt (p (OscP::SmpLoop)) != LoopMode::OneShot)
    {
        const float d0 = std::abs (x01 - p (OscP::Pos)), d1 = std::abs (x01 - p (OscP::SmpLoopStart)), d2 = std::abs (x01 - p (OscP::SmpLoopEnd));
        if (d1 < d0 && d1 <= d2) dragHandle = 1;
        else if (d2 < d0 && d2 < d1) dragHandle = 2;
    }

    const int offset = dragHandle == 1 ? OscP::SmpLoopStart : (dragHandle == 2 ? OscP::SmpLoopEnd : OscP::Pos);
    dragStart = p (offset);
    ctx.beginGesture (oscParam (osc, offset));
    if (type != OscType::Wavetable)
        mouseDrag (e);
}

void OscDisplay::mouseDrag (const juce::MouseEvent& e)
{
    using namespace sol;
    if (dragHandle < 0)
        return;
    const int type = juce::roundToInt (p (OscP::Type));
    const auto pl = plot();
    const int offset = dragHandle == 1 ? OscP::SmpLoopStart : (dragHandle == 2 ? OscP::SmpLoopEnd : OscP::Pos);

    float v = type == OscType::Wavetable ? dragStart + (float) e.getDistanceFromDragStartX() / pl.getWidth()
                                         : (e.position.x - pl.getX()) / pl.getWidth();
    if (dragHandle == 1) v = juce::jmin (v, p (OscP::SmpLoopEnd) - 0.005f);
    if (dragHandle == 2) v = juce::jmax (v, p (OscP::SmpLoopStart) + 0.005f);
    ctx.setParam (oscParam (osc, offset), juce::jlimit (0.0f, 1.0f, v));
}

void OscDisplay::mouseUp (const juce::MouseEvent&)
{
    using namespace sol;
    if (dragHandle < 0)
        return;
    const int offset = dragHandle == 1 ? OscP::SmpLoopStart : (dragHandle == 2 ? OscP::SmpLoopEnd : OscP::Pos);
    ctx.endGesture (oscParam (osc, offset));
    dragHandle = -1;
}

void OscDisplay::mouseDoubleClick (const juce::MouseEvent&)
{
    if (juce::roundToInt (p (sol::OscP::Type)) == sol::OscType::Wavetable && ctx.openWavetableEditor)
        ctx.openWavetableEditor (osc, false);
}

bool OscDisplay::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3;m4a;caf;w64;bwf"))
            return true;
    return false;
}

void OscDisplay::filesDropped (const juce::StringArray& files, int, int)
{
    fileOver = false;
    for (const auto& name : files)
    {
        const juce::File f (name);
        if (! f.hasFileExtension ("wav;aif;aiff;flac;ogg;mp3;m4a;caf;w64;bwf"))
            continue;
        const bool wavetable = juce::roundToInt (p (sol::OscP::Type)) == sol::OscType::Wavetable;
        const juce::String error = wavetable ? ctx.proc.importWavetable (osc, f) : ctx.proc.importSample (osc, f);
        if (error.isNotEmpty() && ctx.showMessage)
            ctx.showMessage (error);
        break;
    }
    repaint();
}

// =============================================================================================
FilterDisplay::FilterDisplay (UiContext& c, FilterIds filterIds) : ctx (c), ids (filterIds)
{
    ctx.addListener (this);
    shown = settings();
    shownOn = ctx.value (ids.on) > 0.5f;
}

FilterDisplay::~FilterDisplay()
{
    ctx.removeListener (this);
}

float FilterDisplay::live (int id) const
{
    const float n = ctx.display().modNorm[id].load (std::memory_order_relaxed);
    return n >= 0.0f ? sol::paramInfo (id).toValue (n) : ctx.value (id);
}

sol::MultiFilter::Settings FilterDisplay::settings() const
{
    sol::MultiFilter::Settings s;
    s.type = juce::roundToInt (ctx.value (ids.type));
    s.cutoff = live (ids.cutoff);
    s.res = live (ids.res);
    s.drive = live (ids.drive);
    s.morph = live (ids.morph);
    return s;
}

void FilterDisplay::tick()
{
    const auto s = settings();
    const bool on = ctx.value (ids.on) > 0.5f;
    if (s.type != shown.type || on != shownOn || std::abs (std::log (s.cutoff / shown.cutoff)) > 0.004f
         || std::abs (s.res - shown.res) > 0.003f || std::abs (s.morph - shown.morph) > 0.003f || std::abs (s.drive - shown.drive) > 0.01f)
    {
        shown = s;
        shownOn = on;
        repaint();
    }
}

void FilterDisplay::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    fillDisplay (g, b);
    const auto pl = b.reduced (1.0f, 4.0f);
    const float topDb = 18.0f, bottomDb = -36.0f;
    auto yOf = [&] (float db) { return pl.getY() + (topDb - db) / (topDb - bottomDb) * pl.getHeight(); };
    auto xOf = [&] (float hz) { return pl.getX() + std::log (hz / 20.0f) / std::log (1000.0f) * pl.getWidth(); };

    g.setColour (col::grid);
    for (float f : { 100.0f, 1000.0f, 10000.0f })
        g.fillRect (xOf (f), pl.getY(), 1.0f, pl.getHeight());
    g.fillRect (pl.getX(), yOf (0.0f), pl.getWidth(), 1.0f);

    const juce::Colour c = shownOn ? colour : col::textFaint;
    juce::Path curve;
    const int n = juce::jmax (8, (int) pl.getWidth());
    for (int i = 0; i <= n; ++i)
    {
        const float hz = 20.0f * std::pow (1000.0f, (float) i / (float) n);
        const float mag = sol::MultiFilter::magnitude (shown, hz, 48000.0f);
        const float db = 20.0f * std::log10 (juce::jmax (1.0e-5f, mag));
        const float x = pl.getX() + (float) i / (float) n * pl.getWidth();
        const float y = juce::jlimit (pl.getY() - 1.0f, b.getBottom() + 2.0f, yOf (db));
        if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
    }

    juce::Path fill (curve);
    fill.lineTo (pl.getRight(), b.getBottom() + 2.0f);
    fill.lineTo (pl.getX(), b.getBottom() + 2.0f);
    fill.closeSubPath();

    g.saveState();
    juce::Path clip;
    clip.addRoundedRectangle (b, 4.0f);
    g.reduceClipRegion (clip);
    g.setGradientFill (juce::ColourGradient (c.withAlpha (0.22f), 0.0f, pl.getY(), c.withAlpha (0.02f), 0.0f, b.getBottom(), false));
    g.fillPath (fill);
    g.setColour (c);
    g.fillPath (strokePath (curve, 1.6f));
    g.restoreState();
}

void FilterDisplay::mouseDown (const juce::MouseEvent&)
{
    dragging = true;
    startCutoffNorm = sol::paramInfo (ids.cutoff).toNorm (ctx.value (ids.cutoff));
    startRes = ctx.value (ids.res);
    ctx.beginGesture (ids.cutoff);
    ctx.beginGesture (ids.res);
}

void FilterDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;
    const float w = (float) juce::jmax (1, getWidth()), h = (float) juce::jmax (1, getHeight());
    ctx.setParam (ids.cutoff, sol::paramInfo (ids.cutoff).toValue (juce::jlimit (0.0f, 1.0f, startCutoffNorm + (float) e.getDistanceFromDragStartX() / w)));
    ctx.setParam (ids.res, juce::jlimit (0.0f, 1.0f, startRes - (float) e.getDistanceFromDragStartY() / h));
}

void FilterDisplay::mouseUp (const juce::MouseEvent&)
{
    if (dragging)
    {
        ctx.endGesture (ids.cutoff);
        ctx.endGesture (ids.res);
    }
    dragging = false;
}

// =============================================================================================
EnvDisplay::EnvDisplay (UiContext& c) : ctx (c)
{
    ctx.addListener (this);
}

EnvDisplay::~EnvDisplay()
{
    ctx.removeListener (this);
}

void EnvDisplay::setEnvelope (int index)
{
    env = juce::jlimit (0, sol::kNumEnvs - 1, index);
    hover = drag = -1;
    liveX = -1.0f;
    repaint();
}

EnvDisplay::Geo EnvDisplay::geo() const
{
    using namespace sol;
    const auto a = getLocalBounds().toFloat().reduced (10.0f, 9.0f);
    Geo q;
    q.width = a.getWidth();
    q.top = a.getY();
    q.bottom = a.getBottom();
    q.x0 = a.getX();
    q.xDelay = q.x0 + 0.10f * q.width * pn (EnvP::Delay);
    q.xAttack = q.xDelay + 0.20f * q.width * pn (EnvP::Attack);
    q.xHold = q.xAttack + 0.10f * q.width * pn (EnvP::Hold);
    q.xDecay = q.xHold + 0.22f * q.width * pn (EnvP::Decay);
    q.xSustain = q.xDecay + 0.14f * q.width;
    q.xRelease = q.xSustain + 0.24f * q.width * pn (EnvP::Release);
    q.sustain = pv (EnvP::Sustain);
    q.ac = pv (EnvP::AtkCurve);
    q.dc = pv (EnvP::DecCurve);
    q.rc = pv (EnvP::RelCurve);
    return q;
}

juce::Point<float> EnvDisplay::handlePos (const Geo& q, int handle) const
{
    const float h = q.bottom - q.top;
    auto shape = [] (float t, float c) { return sol::Envelope::shape (t, c); };
    switch (handle)
    {
        case Attack:        return { q.xAttack, q.top };
        case Decay:         return { q.xDecay, q.bottom - q.sustain * h };
        case Release:       return { q.xRelease, q.bottom };
        case AttackCurve:   return { 0.5f * (q.xDelay + q.xAttack), q.bottom - shape (0.5f, q.ac) * h };
        case DecayCurve:    return { 0.5f * (q.xHold + q.xDecay), q.bottom - (1.0f + (q.sustain - 1.0f) * shape (0.5f, q.dc)) * h };
        case ReleaseCurve:  return { 0.5f * (q.xSustain + q.xRelease), q.bottom - q.sustain * (1.0f - shape (0.5f, q.rc)) * h };
        default: break;
    }
    return {};
}

int EnvDisplay::handleAt (juce::Point<float> p) const
{
    const Geo q = geo();
    int best = -1;
    float bestDistance = 10.0f;
    for (int h = Attack; h <= ReleaseCurve; ++h)
    {
        // a curve handle on a segment of no length has nothing to bend
        if (h == AttackCurve && q.xAttack - q.xDelay < 6.0f) continue;
        if (h == DecayCurve && (q.xDecay - q.xHold < 6.0f || q.sustain > 0.98f)) continue;
        if (h == ReleaseCurve && (q.xRelease - q.xSustain < 6.0f || q.sustain < 0.02f)) continue;
        const float d = p.getDistanceFrom (handlePos (q, h)) + (h >= AttackCurve ? 2.0f : 0.0f);
        if (d < bestDistance) { bestDistance = d; best = h; }
    }
    return best;
}

void EnvDisplay::tick()
{
    bool changed = false;
    for (int i = 0; i < sol::EnvP::Count; ++i)
    {
        const float v = pv (i);
        if (! juce::exactlyEqual (v, shownValues[i])) { shownValues[i] = v; changed = true; }
    }

    const auto& d = ctx.display();
    const int stage = d.envStage[env].load (std::memory_order_relaxed);
    const float pos = juce::jlimit (0.0f, 1.0f, d.envPos[env].load (std::memory_order_relaxed));
    float x = -1.0f, y = 0.0f;
    if (stage != sol::Envelope::Idle && d.activeVoices.load (std::memory_order_relaxed) > 0)
    {
        const Geo q = geo();
        switch (stage)
        {
            case sol::Envelope::Delay:   x = q.x0 + pos * (q.xDelay - q.x0); break;
            case sol::Envelope::Attack:  x = q.xDelay + pos * (q.xAttack - q.xDelay); break;
            case sol::Envelope::Hold:    x = q.xAttack + pos * (q.xHold - q.xAttack); break;
            case sol::Envelope::Decay:   x = q.xHold + pos * (q.xDecay - q.xHold); break;
            case sol::Envelope::Sustain: x = 0.5f * (q.xDecay + q.xSustain); break;
            default:                     x = q.xSustain + pos * (q.xRelease - q.xSustain); break;
        }
        y = q.bottom - juce::jlimit (0.0f, 1.0f, d.envLevel[env].load (std::memory_order_relaxed)) * (q.bottom - q.top);
    }

    if (std::abs (x - liveX) > 0.4f || std::abs (y - liveY) > 0.4f)
    {
        liveX = x;
        liveY = y;
        changed = true;
    }

    if (changed)
        repaint();
}

void EnvDisplay::paint (juce::Graphics& g)
{
    fillDisplay (g, getLocalBounds().toFloat());
    const Geo q = geo();
    const float h = q.bottom - q.top;
    const juce::Colour c = modColour (sol::ModSrc::Env1 + env);
    auto shape = [] (float t, float curve) { return sol::Envelope::shape (t, curve); };

    g.setColour (col::grid);
    g.fillRect (q.x0, q.bottom, q.width, 1.0f);

    juce::Path path;
    path.startNewSubPath (q.x0, q.bottom);
    path.lineTo (q.xDelay, q.bottom);
    const int steps = 20;
    for (int i = 1; i <= steps; ++i)
    {
        const float t = (float) i / (float) steps;
        path.lineTo (q.xDelay + t * (q.xAttack - q.xDelay), q.bottom - shape (t, q.ac) * h);
    }
    path.lineTo (q.xHold, q.top);
    for (int i = 1; i <= steps; ++i)
    {
        const float t = (float) i / (float) steps;
        path.lineTo (q.xHold + t * (q.xDecay - q.xHold), q.bottom - (1.0f + (q.sustain - 1.0f) * shape (t, q.dc)) * h);
    }
    path.lineTo (q.xSustain, q.bottom - q.sustain * h);
    for (int i = 1; i <= steps; ++i)
    {
        const float t = (float) i / (float) steps;
        path.lineTo (q.xSustain + t * (q.xRelease - q.xSustain), q.bottom - q.sustain * (1.0f - shape (t, q.rc)) * h);
    }

    juce::Path fill (path);
    fill.lineTo (q.xRelease, q.bottom);
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (c.withAlpha (0.2f), 0.0f, q.top, c.withAlpha (0.03f), 0.0f, q.bottom, false));
    g.fillPath (fill);
    g.setColour (c);
    g.fillPath (strokePath (path, 1.7f));

    // the note-off point
    g.setColour (col::textFaint.withAlpha (0.5f));
    for (float y = q.top; y < q.bottom; y += 5.0f)
        g.fillRect (q.xSustain - 0.5f, y, 1.0f, 2.5f);

    for (int hnd = Attack; hnd <= ReleaseCurve; ++hnd)
    {
        if (hnd == AttackCurve && q.xAttack - q.xDelay < 6.0f) continue;
        if (hnd == DecayCurve && (q.xDecay - q.xHold < 6.0f || q.sustain > 0.98f)) continue;
        if (hnd == ReleaseCurve && (q.xRelease - q.xSustain < 6.0f || q.sustain < 0.02f)) continue;
        const auto p = handlePos (q, hnd);
        const bool active = hnd == hover || hnd == drag;
        if (hnd >= AttackCurve)
        {
            const float r = active ? 3.6f : 2.6f;
            g.setColour (col::display);
            g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
            g.setColour (c.withAlpha (active ? 1.0f : 0.7f));
            g.drawEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f, 1.3f);
        }
        else
        {
            const float r = active ? 5.0f : 3.8f;
            g.setColour (col::display);
            g.fillEllipse (p.x - r - 1.5f, p.y - r - 1.5f, r * 2.0f + 3.0f, r * 2.0f + 3.0f);
            g.setColour (active ? col::text : c);
            g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
        }
    }

    if (liveX >= 0.0f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.fillEllipse (liveX - 6.0f, liveY - 6.0f, 12.0f, 12.0f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (liveX - 2.6f, liveY - 2.6f, 5.2f, 5.2f);
    }

    const int shownHandle = drag >= 0 ? drag : hover;
    if (shownHandle >= 0)
    {
        using namespace sol;
        static const int which[6] = { EnvP::Attack, EnvP::Decay, EnvP::Release, EnvP::AtkCurve, EnvP::DecCurve, EnvP::RelCurve };
        const auto& info = paramInfo (envParam (env, which[shownHandle]));
        juce::String text = toJuce (info.name).fromFirstOccurrenceOf (" ", false, false).fromFirstOccurrenceOf (" ", false, false)
                          + "  " + toJuce (info.format (pv (which[shownHandle])));
        if (shownHandle == Decay)
            text += "   Sustain  " + toJuce (paramInfo (envParam (env, EnvP::Sustain)).format (pv (EnvP::Sustain)));
        drawText (g, text, getLocalBounds().toFloat().reduced (9.0f, 5.0f).removeFromTop (13.0f), col::textDim, 10.5f, Weight::Medium,
                  juce::Justification::centredRight);
    }
}

void EnvDisplay::mouseMove (const juce::MouseEvent& e)
{
    const int h = handleAt (e.position);
    if (h != hover)
    {
        hover = h;
        repaint();
    }
}

void EnvDisplay::mouseDown (const juce::MouseEvent& e)
{
    using namespace sol;
    drag = handleAt (e.position);
    downAt = e.position;
    switch (drag)
    {
        case Attack:       startA = pn (EnvP::Attack);   ctx.beginGesture (envParam (env, EnvP::Attack)); break;
        case Decay:        startA = pn (EnvP::Decay);    startB = pv (EnvP::Sustain);
                           ctx.beginGesture (envParam (env, EnvP::Decay)); ctx.beginGesture (envParam (env, EnvP::Sustain)); break;
        case Release:      startA = pn (EnvP::Release);  ctx.beginGesture (envParam (env, EnvP::Release)); break;
        case AttackCurve:  startA = pv (EnvP::AtkCurve); ctx.beginGesture (envParam (env, EnvP::AtkCurve)); break;
        case DecayCurve:   startA = pv (EnvP::DecCurve); ctx.beginGesture (envParam (env, EnvP::DecCurve)); break;
        case ReleaseCurve: startA = pv (EnvP::RelCurve); ctx.beginGesture (envParam (env, EnvP::RelCurve)); break;
        default: break;
    }
    repaint();
}

void EnvDisplay::mouseDrag (const juce::MouseEvent& e)
{
    using namespace sol;
    if (drag < 0)
        return;
    const Geo q = geo();
    const float dx = e.position.x - downAt.x, dy = e.position.y - downAt.y, h = juce::jmax (1.0f, q.bottom - q.top);
    auto setNorm = [&] (int offset, float n)
    {
        const int id = envParam (env, offset);
        ctx.setParam (id, paramInfo (id).toValue (juce::jlimit (0.0f, 1.0f, n)));
    };
    auto setValue = [&] (int offset, float v, float lo, float hi) { ctx.setParam (envParam (env, offset), juce::jlimit (lo, hi, v)); };

    switch (drag)
    {
        case Attack:       setNorm (EnvP::Attack, startA + dx / (0.20f * q.width)); break;
        case Decay:        setNorm (EnvP::Decay, startA + dx / (0.22f * q.width));
                           setValue (EnvP::Sustain, startB - dy / h, 0.0f, 1.0f); break;
        case Release:      setNorm (EnvP::Release, startA + dx / (0.24f * q.width)); break;
        case AttackCurve:  setValue (EnvP::AtkCurve, startA + dy / 45.0f, -1.0f, 1.0f); break;
        case DecayCurve:   setValue (EnvP::DecCurve, startA - dy / 45.0f, -1.0f, 1.0f); break;
        case ReleaseCurve: setValue (EnvP::RelCurve, startA - dy / 45.0f, -1.0f, 1.0f); break;
        default: break;
    }
}

void EnvDisplay::mouseUp (const juce::MouseEvent&)
{
    using namespace sol;
    switch (drag)
    {
        case Attack:       ctx.endGesture (envParam (env, EnvP::Attack)); break;
        case Decay:        ctx.endGesture (envParam (env, EnvP::Decay)); ctx.endGesture (envParam (env, EnvP::Sustain)); break;
        case Release:      ctx.endGesture (envParam (env, EnvP::Release)); break;
        case AttackCurve:  ctx.endGesture (envParam (env, EnvP::AtkCurve)); break;
        case DecayCurve:   ctx.endGesture (envParam (env, EnvP::DecCurve)); break;
        case ReleaseCurve: ctx.endGesture (envParam (env, EnvP::RelCurve)); break;
        default: break;
    }
    drag = -1;
    repaint();
}

void EnvDisplay::mouseDoubleClick (const juce::MouseEvent& e)
{
    using namespace sol;
    const int h = handleAt (e.position);
    const int offset = h == AttackCurve ? EnvP::AtkCurve : (h == DecayCurve ? EnvP::DecCurve : (h == ReleaseCurve ? EnvP::RelCurve : -1));
    if (offset >= 0)
        ctx.proc.setValue (envParam (env, offset), 0.0f);          // straight line
}

// =============================================================================================
LfoEditor::LfoEditor (UiContext& c) : ctx (c)
{
    ctx.addListener (this);
    shape = ctx.patch().lfos.shape[0];
    setTooltip ("Drag points to draw the shape. Drag a line to bend it. Double-click to add or remove a point. Shift snaps to the grid.");
}

LfoEditor::~LfoEditor()
{
    ctx.removeListener (this);
}

void LfoEditor::setLfo (int index)
{
    lfo = juce::jlimit (0, sol::kNumLfos - 1, index);
    dragPoint = dragSegment = hoverPoint = hoverSegment = -1;
    shape = ctx.patch().lfos.shape[lfo];
    shownType = juce::roundToInt (ctx.value (sol::lfoParam (lfo, sol::LfoP::Type)));
    repaint();
}

void LfoEditor::setShape (const sol::LfoShape& s)
{
    shape = s;
    commit();
}

void LfoEditor::patchChanged()
{
    if (dragPoint < 0 && dragSegment < 0)
    {
        shape = ctx.patch().lfos.shape[lfo];
        repaint();
    }
}

void LfoEditor::commit()
{
    ctx.proc.setLfoShape (lfo, shape);
    repaint();
}

void LfoEditor::tick()
{
    const int type = juce::roundToInt (ctx.value (sol::lfoParam (lfo, sol::LfoP::Type)));
    const float phase = ctx.display().lfoPhase[lfo].load (std::memory_order_relaxed);
    if (type != shownType || std::abs (phase - livePhase) > 0.002f)
    {
        shownType = type;
        livePhase = phase;
        repaint();
    }
}

juce::Point<float> LfoEditor::toScreen (float x, float y) const
{
    const auto pl = plot();
    return { pl.getX() + x * pl.getWidth(), pl.getBottom() - y * pl.getHeight() };
}

int LfoEditor::pointAt (juce::Point<float> p) const
{
    int best = -1;
    float bestDistance = 9.0f;
    for (int i = 0; i < shape.numPoints; ++i)
    {
        const float d = p.getDistanceFrom (toScreen (shape.x[i], shape.y[i]));
        if (d < bestDistance) { bestDistance = d; best = i; }
    }
    return best;
}

int LfoEditor::segmentAt (juce::Point<float> p) const
{
    const auto pl = plot();
    const float x = (p.x - pl.getX()) / pl.getWidth();
    if (x < 0.0f || x > 1.0f)
        return -1;
    for (int i = 0; i < shape.numPoints - 1; ++i)
        if (x >= shape.x[i] && x <= shape.x[i + 1] && shape.x[i + 1] - shape.x[i] > 0.004f)
            return std::abs (toScreen (x, shape.eval (x)).y - p.y) < 12.0f ? i : -1;
    return -1;
}

void LfoEditor::paint (juce::Graphics& g)
{
    fillDisplay (g, getLocalBounds().toFloat());
    const auto pl = plot();
    const juce::Colour c = modColour (sol::ModSrc::Lfo1 + lfo);

    for (int i = 0; i <= 8; ++i)
    {
        g.setColour (i % 2 == 0 ? col::grid.brighter (0.12f) : col::grid);
        g.fillRect (pl.getX() + pl.getWidth() * (float) i / 8.0f - 0.5f, pl.getY(), 1.0f, pl.getHeight());
    }
    g.setColour (col::grid);
    for (int i = 0; i <= 4; ++i)
        g.fillRect (pl.getX(), pl.getY() + pl.getHeight() * (float) i / 4.0f - 0.5f, pl.getWidth(), 1.0f);

    if (shownType != sol::LfoType::Shape)
    {
        // random types have no shape to draw: show what they do
        juce::Path path;
        juce::Random random (shownType == sol::LfoType::SampleHold ? 11 : 23);
        float previous = random.nextFloat();
        for (int i = 0; i < 8; ++i)
        {
            const float next = random.nextFloat();
            const float xa = (float) i / 8.0f, xb = (float) (i + 1) / 8.0f;
            if (shownType == sol::LfoType::SampleHold)
            {
                const auto a = toScreen (xa, previous), b = toScreen (xb, previous);
                if (i == 0) path.startNewSubPath (a); else path.lineTo (a);
                path.lineTo (b);
            }
            else
            {
                for (int k = 0; k <= 10; ++k)
                {
                    const float t = (float) k / 10.0f, s = t * t * (3.0f - 2.0f * t);
                    const auto pt = toScreen (xa + (xb - xa) * t, previous + (next - previous) * s);
                    if (i == 0 && k == 0) path.startNewSubPath (pt); else path.lineTo (pt);
                }
            }
            previous = next;
        }
        g.setColour (c.withAlpha (0.75f));
        g.fillPath (strokePath (path, 1.6f));
        drawText (g, shownType == sol::LfoType::SampleHold ? "RANDOM STEPS" : "RANDOM GLIDE", pl.reduced (4.0f, 2.0f).removeFromTop (12.0f),
                  col::textFaint, 9.5f, Weight::SemiBold, juce::Justification::centredLeft, 0.08f);
        if (livePhase >= 0.0f)
        {
            const float value = ctx.display().lfoValue[lfo].load (std::memory_order_relaxed);
            const auto dot = toScreen (juce::jlimit (0.0f, 1.0f, livePhase), juce::jlimit (0.0f, 1.0f, value));
            g.setColour (juce::Colours::white);
            g.fillEllipse (dot.x - 2.6f, dot.y - 2.6f, 5.2f, 5.2f);
        }
        return;
    }

    if (shape.numPoints < 2)
        return;

    juce::Path path;
    for (int i = 0; i < shape.numPoints - 1; ++i)
    {
        const auto a = toScreen (shape.x[i], shape.y[i]);
        if (i == 0) path.startNewSubPath (a); else path.lineTo (a);
        const float w = shape.x[i + 1] - shape.x[i];
        if (std::abs (shape.curve[i]) > 0.002f && w > 1.0e-4f)
            for (int k = 1; k < 16; ++k)
            {
                const float t = (float) k / 16.0f;
                path.lineTo (toScreen (shape.x[i] + w * t, shape.y[i] + (shape.y[i + 1] - shape.y[i]) * sol::LfoShape::curveMap (t, shape.curve[i])));
            }
    }
    path.lineTo (toScreen (shape.x[shape.numPoints - 1], shape.y[shape.numPoints - 1]));

    juce::Path fill (path);
    fill.lineTo (toScreen (shape.x[shape.numPoints - 1], 0.0f));
    fill.lineTo (toScreen (shape.x[0], 0.0f));
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (c.withAlpha (0.2f), 0.0f, pl.getY(), c.withAlpha (0.03f), 0.0f, pl.getBottom(), false));
    g.fillPath (fill);
    g.setColour (c);
    g.fillPath (strokePath (path, 1.7f));

    if (livePhase >= 0.0f)
    {
        const auto top = toScreen (livePhase, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.fillRect (top.x - 0.5f, pl.getY(), 1.0f, pl.getHeight());
        const auto dot = toScreen (livePhase, shape.eval (livePhase));
        g.setColour (juce::Colours::white);
        g.fillEllipse (dot.x - 2.6f, dot.y - 2.6f, 5.2f, 5.2f);
    }

    for (int i = 0; i < shape.numPoints; ++i)
    {
        const auto p = toScreen (shape.x[i], shape.y[i]);
        const bool active = i == hoverPoint || i == dragPoint;
        const float r = active ? 4.6f : 3.2f;
        g.setColour (col::display);
        g.fillEllipse (p.x - r - 1.5f, p.y - r - 1.5f, r * 2.0f + 3.0f, r * 2.0f + 3.0f);
        g.setColour (active ? col::text : c);
        g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
    }
}

void LfoEditor::mouseMove (const juce::MouseEvent& e)
{
    const int point = pointAt (e.position);
    const int segment = point < 0 ? segmentAt (e.position) : -1;
    if (point != hoverPoint || segment != hoverSegment)
    {
        hoverPoint = point;
        hoverSegment = segment;
        setMouseCursor (point >= 0 ? juce::MouseCursor::PointingHandCursor
                                   : (segment >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor));
        repaint();
    }
}

void LfoEditor::mouseDown (const juce::MouseEvent& e)
{
    if (shownType != sol::LfoType::Shape)
        return;
    downAt = e.position;
    dragPoint = pointAt (e.position);
    dragSegment = dragPoint < 0 ? segmentAt (e.position) : -1;
    if (dragSegment >= 0)
        startCurve = shape.curve[dragSegment];
}

void LfoEditor::mouseDrag (const juce::MouseEvent& e)
{
    const auto pl = plot();
    if (dragPoint >= 0 && dragPoint < shape.numPoints)
    {
        float x = (e.position.x - pl.getX()) / pl.getWidth();
        float y = (pl.getBottom() - e.position.y) / pl.getHeight();
        if (e.mods.isShiftDown())
        {
            x = std::round (x * 16.0f) / 16.0f;
            y = std::round (y * 8.0f) / 8.0f;
        }
        const int i = dragPoint;
        if (i == 0) x = 0.0f;
        else if (i == shape.numPoints - 1) x = 1.0f;
        else x = juce::jlimit (shape.x[i - 1], shape.x[i + 1], x);
        shape.x[i] = juce::jlimit (0.0f, 1.0f, x);
        shape.y[i] = juce::jlimit (0.0f, 1.0f, y);
        commit();
    }
    else if (dragSegment >= 0 && dragSegment < shape.numPoints - 1)
    {
        const int i = dragSegment;
        const float direction = shape.y[i + 1] >= shape.y[i] ? 1.0f : -1.0f;
        shape.curve[i] = juce::jlimit (-1.0f, 1.0f, startCurve + (e.position.y - downAt.y) / 60.0f * direction);
        commit();
    }
}

void LfoEditor::mouseUp (const juce::MouseEvent&)
{
    dragPoint = dragSegment = -1;
    repaint();
}

void LfoEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (shownType != sol::LfoType::Shape)
        return;

    const int i = pointAt (e.position);
    if (i > 0 && i < shape.numPoints - 1)
    {
        for (int k = i; k < shape.numPoints - 1; ++k)
        {
            shape.x[k] = shape.x[k + 1];
            shape.y[k] = shape.y[k + 1];
            shape.curve[k] = shape.curve[k + 1];
        }
        --shape.numPoints;
        commit();
    }
    else if (i < 0 && shape.numPoints < sol::kMaxLfoPoints && shape.numPoints >= 2)
    {
        const auto pl = plot();
        const float x = juce::jlimit (0.0f, 1.0f, (e.position.x - pl.getX()) / pl.getWidth());
        const float y = juce::jlimit (0.0f, 1.0f, (pl.getBottom() - e.position.y) / pl.getHeight());
        int at = 1;
        while (at < shape.numPoints - 1 && shape.x[at] < x) ++at;
        for (int k = shape.numPoints; k > at; --k)
        {
            shape.x[k] = shape.x[k - 1];
            shape.y[k] = shape.y[k - 1];
            shape.curve[k] = shape.curve[k - 1];
        }
        shape.x[at] = x;
        shape.y[at] = y;
        shape.curve[at] = 0.0f;
        ++shape.numPoints;
        commit();
    }
}

// =============================================================================================
Scope::Scope (UiContext& c) : ctx (c)
{
    ctx.addListener (this);
    points.assign (256, 0.0f);
}

Scope::~Scope()
{
    ctx.removeListener (this);
}

void Scope::tick()
{
    const auto& d = ctx.display();
    constexpr int size = sol::kScopeSize, window = size / 2;
    float buffer[sol::kScopeSize];
    const int writePos = d.scopePos.load (std::memory_order_relaxed);
    float peak = 0.0f;
    for (int i = 0; i < size; ++i)
    {
        buffer[i] = d.scope[(size_t) ((writePos + i) & (size - 1))].load (std::memory_order_relaxed);
        peak = juce::jmax (peak, std::abs (buffer[i]));
    }

    if (peak < 1.0e-4f)
    {
        if (! silent)
        {
            silent = true;
            std::fill (points.begin(), points.end(), 0.0f);
            repaint();
        }
        return;
    }

    silent = false;
    int start = 0;
    for (int i = 1; i < window; ++i)
        if (buffer[i - 1] <= 0.0f && buffer[i] > 0.0f) { start = i; break; }

    // two values per column (lowest and highest), so fast waveforms keep their outline
    const int columns = (int) points.size() / 2, per = window / columns;
    for (int cIndex = 0; cIndex < columns; ++cIndex)
    {
        float mn = 1.0f, mx = -1.0f;
        for (int k = 0; k < per; ++k)
        {
            const float v = buffer[start + cIndex * per + k];
            mn = juce::jmin (mn, v);
            mx = juce::jmax (mx, v);
        }
        points[(size_t) (2 * cIndex)] = mn;
        points[(size_t) (2 * cIndex + 1)] = mx;
    }
    repaint();
}

void Scope::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    fillDisplay (g, b);
    const auto pl = b.reduced (5.0f, 4.0f);
    const float mid = pl.getCentreY(), amp = pl.getHeight() * 0.5f;
    const int columns = (int) points.size() / 2;

    juce::Path path;
    for (int i = 0; i < columns; ++i)
    {
        const float x = pl.getX() + pl.getWidth() * (float) i / (float) (columns - 1);
        const float lowY = mid - juce::jlimit (-1.0f, 1.0f, points[(size_t) (2 * i)]) * amp;
        const float highY = mid - juce::jlimit (-1.0f, 1.0f, points[(size_t) (2 * i + 1)]) * amp;
        if (i == 0) path.startNewSubPath (x, lowY); else path.lineTo (x, i % 2 == 0 ? lowY : highY);
        path.lineTo (x, i % 2 == 0 ? highY : lowY);
    }
    g.setColour (silent ? col::textFaint.withAlpha (0.6f) : col::accent);
    g.fillPath (strokePath (path, 1.3f));
}

// =============================================================================================
Meter::Meter (UiContext& c) : ctx (c)
{
    ctx.addListener (this);
}

Meter::~Meter()
{
    ctx.removeListener (this);
}

void Meter::tick()
{
    auto& d = ctx.proc.engine().display();
    const float peaks[2] = { d.peakL.exchange (0.0f, std::memory_order_relaxed), d.peakR.exchange (0.0f, std::memory_order_relaxed) };
    bool changed = false;
    for (int c = 0; c < 2; ++c)
    {
        const float next = juce::jmax (peaks[c], level[c] * 0.84f);
        if (std::abs (next - level[c]) > 1.0e-4f) changed = true;
        level[c] = next < 1.0e-5f ? 0.0f : next;
        if (peaks[c] >= hold[c]) { hold[c] = peaks[c]; holdTicks[c] = 45; }
        else if (--holdTicks[c] < 0) { hold[c] *= 0.9f; if (hold[c] > 1.0e-4f) changed = true; else hold[c] = 0.0f; }
    }
    const float gr = juce::jlimit (0.0f, 24.0f, -20.0f * std::log10 (juce::jmax (0.05f, d.limiterGain.load (std::memory_order_relaxed))));
    if (std::abs (gr - reduction) > 0.05f) { reduction = gr; changed = true; }
    if (changed)
        repaint();
}

void Meter::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    auto xOf = [&] (float gain)
    {
        const float db = 20.0f * std::log10 (juce::jmax (1.0e-4f, gain));
        return juce::jlimit (0.0f, 1.0f, (db + 54.0f) / 54.0f) * b.getWidth();
    };

    const float barH = 4.0f, gap = 3.0f, top = b.getCentreY() - barH - gap * 0.5f - 2.0f;
    for (int c = 0; c < 2; ++c)
    {
        const juce::Rectangle<float> bar (b.getX(), top + (float) c * (barH + gap), b.getWidth(), barH);
        g.setColour (col::control);
        g.fillRoundedRectangle (bar, 2.0f);
        const float w = xOf (level[c]);
        if (w > 1.0f)
        {
            g.setColour (level[c] > 0.966f ? col::warn : col::accent);
            g.fillRoundedRectangle (bar.withWidth (w), 2.0f);
        }
        if (hold[c] > 1.0e-3f)
        {
            g.setColour (col::text.withAlpha (0.8f));
            g.fillRect (juce::jmin (b.getRight() - 1.5f, b.getX() + xOf (hold[c])), bar.getY(), 1.5f, barH);
        }
    }

    // limiter gain reduction: grows from the right
    const juce::Rectangle<float> gr (b.getX(), top + 2.0f * (barH + gap), b.getWidth(), 2.0f);
    if (reduction > 0.1f)
    {
        const float w = juce::jlimit (0.0f, 1.0f, reduction / 12.0f) * b.getWidth();
        g.setColour (col::warn.withAlpha (0.9f));
        g.fillRoundedRectangle (gr.withLeft (gr.getRight() - w), 1.0f);
    }
}

} // namespace soliton
