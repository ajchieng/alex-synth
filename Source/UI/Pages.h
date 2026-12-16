// Soliton - the EFFECTS and MATRIX pages.
#pragma once

#include "SynthPanels.h"

namespace soliton
{

// A small picture of what an effect is doing, drawn from its settings.
class FxViz : public juce::Component, private UiContext::Listener
{
public:
    FxViz (UiContext&, int fx);
    ~FxViz() override;
    void paint (juce::Graphics&) override;

private:
    void tick() override;
    float live (int paramId) const;                      // modulated value where there is modulation
    void computeWave();

    void paintDistortion (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    void paintHyper (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    void paintSweep (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    void paintDelay (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    void paintReverb (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    void paintEq (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    void paintCompressor (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    void paintMultiband (juce::Graphics&, juce::Rectangle<float>, juce::Colour);

    UiContext& ctx;
    const int fx;
    int firstParam = 0, lastParam = 0;
    std::vector<float> shown;
    float meter = 0.0f;
    std::unique_ptr<sol::DistortionFx> shaper;
    std::vector<float> wave;
};

// One effect: grip, power, name, controls, picture.
class FxStrip : public juce::Component
{
public:
    FxStrip (UiContext&, int fx);

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    const int fx;
    std::function<void (int fx, int yInParent)> onDrag;

private:
    struct Slot { std::unique_ptr<juce::Component> comp; int column, span; };

    template <typename T, typename... Args>
    T& add (int column, int span, Args&&... args)
    {
        auto c = std::make_unique<T> (ctx, std::forward<Args> (args)...);
        T& ref = *c;
        addAndMakeVisible (ref);
        slots.push_back ({ std::move (c), column, span });
        return ref;
    }

    void updateDelayControls();

    UiContext& ctx;
    Toggle power;
    std::vector<Slot> slots;
    std::unique_ptr<juce::Component> viz;
    Toggle* delaySync = nullptr;
    Knob* delayTime = nullptr;
    ChoiceBox* delayDivision = nullptr;
    bool dragging = false;
};

class FxPage : public juce::Component, private UiContext::Listener
{
public:
    explicit FxPage (UiContext&);
    ~FxPage() override;
    void resized() override;

private:
    void patchChanged() override;
    void layout (bool animate);
    void dragStrip (int fx, int y);

    UiContext& ctx;
    ModBar modBar;
    juce::OwnedArray<FxStrip> strips;       // indexed by effect
    sol::FxOrder order;
};

// ---------------------------------------------------------------------------------------------
class MatrixPage : public juce::Component, private UiContext::Listener, private juce::AsyncUpdater
{
public:
    explicit MatrixPage (UiContext&);
    ~MatrixPage() override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    class Row;
    class AmountBar;

    void patchChanged() override;
    void handleAsyncUpdate() override;
    void rebuild();
    void addRoute();
    void commitInfo();

    UiContext& ctx;
    Panel table, info, tips;
    GridPanel global;
    FlatButton addButton { "ADD ROUTE" };
    juce::Viewport viewport;
    juce::Component rowHolder;
    juce::OwnedArray<Row> rows;
    juce::TextEditor author, notes;
    juce::String patchName, patchCategory;
};

} // namespace soliton
