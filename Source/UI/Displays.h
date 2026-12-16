// Soliton - the editor's displays: what the oscillators, filters, envelopes and LFOs are doing.
#pragma once

#include "Widgets.h"

namespace soliton
{

// The oscillator's source: the wavetable at its current position (warp included), or the
// sample with its start point, loop and play position. Audio files can be dropped onto it.
class OscDisplay : public juce::Component, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient,
                   private UiContext::Listener
{
public:
    OscDisplay (UiContext&, int osc);
    ~OscDisplay() override;

    void paint (juce::Graphics&) override;
    void resized() override                                         { overviewFor = nullptr; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override  { fileOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override              { fileOver = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

    juce::Colour colour = col::accent;

private:
    struct State
    {
        float v[12] {};
        bool operator== (const State& o) const noexcept { for (int i = 0; i < 12; ++i) if (! juce::exactlyEqual (v[i], o.v[i])) return false; return true; }
    };

    void patchChanged() override;
    void tick() override;
    State readState() const;
    float p (int offset) const               { return ctx.value (sol::oscParam (osc, offset)); }
    float live (int offset) const;           // modulated value where there is modulation
    juce::Rectangle<float> plot() const      { return getLocalBounds().toFloat().reduced (9.0f, 7.0f); }
    void buildOverview (const sol::SampleData&);
    void paintWavetable (juce::Graphics&, const State&);
    void paintSample (juce::Graphics&, const State&, bool granular);

    UiContext& ctx;
    const int osc;
    State shown;
    sol::WavetablePtr table;
    sol::SamplePtr sample;
    juce::String missing;
    const sol::SampleData* overviewFor = nullptr;
    std::vector<float> lo, hi;
    int dragHandle = -1;                     // 0 start / position, 1 loop start, 2 loop end
    float dragStart = 0.0f;
    bool fileOver = false;
};

// ---------------------------------------------------------------------------------------------
struct FilterIds { int on, type, cutoff, res, drive, morph; };

// Magnitude response. Drag: left-right for cutoff, up-down for resonance.
class FilterDisplay : public juce::Component, private UiContext::Listener
{
public:
    FilterDisplay (UiContext&, FilterIds);
    ~FilterDisplay() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    juce::Colour colour = col::accent;

private:
    void tick() override;
    sol::MultiFilter::Settings settings() const;
    float live (int id) const;

    UiContext& ctx;
    const FilterIds ids;
    sol::MultiFilter::Settings shown;
    bool shownOn = true, dragging = false;
    float startCutoffNorm = 0.0f, startRes = 0.0f;
};

// ---------------------------------------------------------------------------------------------
// Envelope shape with handles: drag the corners for the times and the sustain level, the
// small handles between them for the curves.
class EnvDisplay : public juce::Component, private UiContext::Listener
{
public:
    explicit EnvDisplay (UiContext&);
    ~EnvDisplay() override;

    void setEnvelope (int index);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override    { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    struct Geo { float x0, xDelay, xAttack, xHold, xDecay, xSustain, xRelease, top, bottom, width, sustain, ac, dc, rc; };
    enum Handle { None = -1, Attack, Decay, Release, AttackCurve, DecayCurve, ReleaseCurve };

    void tick() override;
    Geo geo() const;
    float pv (int offset) const              { return ctx.value (sol::envParam (env, offset)); }
    float pn (int offset) const              { return sol::paramInfo (sol::envParam (env, offset)).toNorm (pv (offset)); }
    juce::Point<float> handlePos (const Geo&, int handle) const;
    int handleAt (juce::Point<float>) const;

    UiContext& ctx;
    int env = 0, hover = -1, drag = -1;
    float shownValues[sol::EnvP::Count] {}, liveX = -1.0f, liveY = 0.0f;
    float startA = 0.0f, startB = 0.0f;
    juce::Point<float> downAt;
};

// ---------------------------------------------------------------------------------------------
// Draw-your-own LFO shape. Drag points; drag a line to bend it; double-click to add or remove
// a point; hold shift to snap to the grid.
class LfoEditor : public juce::Component, public juce::SettableTooltipClient, private UiContext::Listener
{
public:
    explicit LfoEditor (UiContext&);
    ~LfoEditor() override;

    void setLfo (int index);
    void setShape (const sol::LfoShape&);                // replace the whole shape (presets)
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override    { hoverPoint = hoverSegment = -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void patchChanged() override;
    void tick() override;
    juce::Rectangle<float> plot() const      { return getLocalBounds().toFloat().reduced (8.0f, 7.0f); }
    juce::Point<float> toScreen (float x, float y) const;
    int pointAt (juce::Point<float>) const;
    int segmentAt (juce::Point<float>) const;
    void commit();

    UiContext& ctx;
    int lfo = 0;
    sol::LfoShape shape;
    int hoverPoint = -1, hoverSegment = -1, dragPoint = -1, dragSegment = -1;
    float startCurve = 0.0f, livePhase = -1.0f;
    int shownType = 0;
    juce::Point<float> downAt;
};

// ---------------------------------------------------------------------------------------------
// Output waveform, triggered on a rising zero crossing so it stands still.
class Scope : public juce::Component, private UiContext::Listener
{
public:
    explicit Scope (UiContext&);
    ~Scope() override;
    void paint (juce::Graphics&) override;

private:
    void tick() override;
    UiContext& ctx;
    std::vector<float> points;
    bool silent = true;
};

// Stereo peak meter with a gain-reduction mark for the limiter.
class Meter : public juce::Component, private UiContext::Listener
{
public:
    explicit Meter (UiContext&);
    ~Meter() override;
    void paint (juce::Graphics&) override;

private:
    void tick() override;
    UiContext& ctx;
    float level[2] {}, hold[2] {}, reduction = 0.0f;
    int holdTicks[2] {};
};

} // namespace soliton
