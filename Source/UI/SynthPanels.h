// Soliton - the panels of the SYNTH page.
#pragma once

#include "Displays.h"

namespace soliton
{

// A panel whose controls sit on a regular grid.
class GridPanel : public Panel
{
public:
    GridPanel (UiContext&, juce::String title, int powerParam = -1);

    void setGrid (int left, int top, int slotWidth, int slotHeight, int rowStep = 0);
    void resized() override;

    // tag: -1 for controls that are always there, otherwise a bit mask of the modes they belong to.
    template <typename T, typename... Args>
    T& add (int tag, int row, int column, int span, Args&&... args)
    {
        auto c = std::make_unique<T> (ctx, std::forward<Args> (args)...);
        T& ref = *c;
        addAndMakeVisible (ref);
        items.push_back ({ std::move (c), tag, row, column, span });
        return ref;
    }

    Knob&      knob (int row, int column, int param, const char* label = "", int tag = -1)       { return add<Knob> (tag, row, column, 1, param, juce::String (label)); }
    NumBox&    num (int row, int column, int param, const char* label = "", int tag = -1)        { return add<NumBox> (tag, row, column, 1, param, juce::String (label)); }
    ChoiceBox& choice (int row, int column, int span, int param, const char* label = "", int tag = -1) { return add<ChoiceBox> (tag, row, column, span, param, juce::String (label)); }
    Toggle&    toggle (int row, int column, int param, const char* text = "", int tag = -1)      { return add<Toggle> (tag, row, column, 1, param, juce::String (text)); }

    void showModes (int mask);              // shows the tagged controls whose mask includes any of these bits

protected:
    struct Item { std::unique_ptr<juce::Component> comp; int tag, row, column, span; };
    std::vector<Item> items;
    int gridX = 8, gridY = kTitleHeight, slotW = 50, slotH = 50, rowH = 50;
};

// ---------------------------------------------------------------------------------------------
class OscPanel : public GridPanel, private UiContext::Listener
{
public:
    OscPanel (UiContext&, int osc);
    ~OscPanel() override;
    void resized() override;

private:
    void patchChanged() override;
    void typeChanged();
    void showSourceMenu();
    void stepSource (int delta);
    void chooseFile (bool wavetable);
    void loadTable (const juce::String& reference);
    void loadSample (const juce::String& reference);
    void importTableFile (const juce::File&);
    void report (const juce::String& error);
    bool isWavetable() const;

    const int osc;
    ChoiceTabs type;
    FlatButton previous, next, source, edit { "EDIT" };
    OscDisplay display;
    juce::String sourceName;
    bool sourceMissing = false;
    std::unique_ptr<juce::FileChooser> chooser;
};

class FilterPanel : public GridPanel
{
public:
    FilterPanel (UiContext&, int filter);
    void resized() override;

private:
    void typeChanged();

    ChoiceBox type;
    FilterDisplay display;
    Knob* morph = nullptr;
};

class EnvPanel : public Panel
{
public:
    explicit EnvPanel (UiContext&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void select (int index);

private:
    juce::OwnedArray<ModChip> tabs;
    juce::OwnedArray<Knob> knobs;           // kNumEnvs x 6
    EnvDisplay display;
    int selected = 0;
};

class LfoPanel : public Panel
{
public:
    explicit LfoPanel (UiContext&);
    void resized() override;
    void select (int index);

private:
    struct Set
    {
        std::unique_ptr<ChoiceBox> type, division, mode;
        std::unique_ptr<Toggle> sync;
        std::unique_ptr<Knob> rate, phase, delay, fade, smooth;
    };

    void updateVisibility();
    void showShapeMenu();

    juce::OwnedArray<ModChip> tabs;
    Set sets[sol::kNumLfos];
    LfoEditor editor;
    FlatButton shapes { "SHAPES" };
    int selected = 0;
};

class MacroPanel : public Panel, private UiContext::Listener
{
public:
    explicit MacroPanel (UiContext&);
    ~MacroPanel() override;
    void resized() override;

private:
    void patchChanged() override;
    void beginRename (int macro);
    void endRename (bool keep);

    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<ModChip> chips;
    std::unique_ptr<juce::TextEditor> editor;
    int renaming = -1;
    bool closing = false;
};

// Every modulation source as a chip that can be dragged onto a knob.
class ModBar : public juce::Component
{
public:
    explicit ModBar (UiContext&);
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void (int source)> onSourceClicked;

private:
    juce::OwnedArray<ModChip> chips;
    int chipsLeft = 0;
};

// ---------------------------------------------------------------------------------------------
class SynthPage : public juce::Component
{
public:
    explicit SynthPage (UiContext&);
    void resized() override;

private:
    std::unique_ptr<OscPanel> oscs[sol::kNumOscs];
    std::unique_ptr<GridPanel> sub, noise, amp, arp;
    std::unique_ptr<FilterPanel> filters[sol::kNumFilters];
    ModBar modBar;
    EnvPanel envs;
    LfoPanel lfos;
    MacroPanel macros;
};

// Voice settings and the on-screen keyboard along the bottom of the window.
class KeyboardStrip : public juce::Component
{
public:
    explicit KeyboardStrip (UiContext&);
    void resized() override;

private:
    GridPanel voice;
    juce::MidiKeyboardComponent keyboard;
};

} // namespace soliton
