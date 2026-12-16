// Soliton - the editor's building blocks: parameter controls, buttons, chips and panels.
#pragma once

#include "Plugin/PluginProcessor.h"
#include "Theme.h"

namespace soliton
{

// =============================================================================================
// Shared by every part of the editor: a cached copy of the patch, the refresh timer, and the
// edits that widgets make to the modulation matrix.
// =============================================================================================
class UiContext : private juce::ChangeListener, private juce::Timer
{
public:
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void patchChanged() {}
        virtual void tick() {}                  // about 30 times a second
    };

    explicit UiContext (SolitonProcessor&);
    ~UiContext() override;

    SolitonProcessor& proc;

    const Patch& patch() const noexcept                         { return cached; }
    const sol::EngineDisplay& display() const noexcept          { return proc.engine().display(); }
    const std::shared_ptr<const sol::Resources>& resources() const noexcept { return res; }
    float value (int paramId) const noexcept                    { return proc.value (paramId); }

    void addListener (Listener* l)                              { listeners.add (l); }
    void removeListener (Listener* l)                           { listeners.remove (l); }
    void refresh();                                             // re-read the patch and tell everyone

    // parameter gestures for controls that are not a single widget (display handles)
    void beginGesture (int paramId);
    void setParam (int paramId, float realValue);
    void endGesture (int paramId);

    // modulation
    bool connect (int source, int dest);                        // false if it already existed or there is no room
    void setAmount (int source, int dest, float amount);
    void setBipolar (int source, int dest, bool bipolar);
    void setVia (int source, int dest, int via);
    void disconnect (int source, int dest);
    void setMatrix (const sol::ModMatrix& m);

    // undo and redo, with a brief note saying what it was (the change may be on another page)
    void undo();
    void redo();

    int draggedSource = 0;                                      // a mod source chip is being dragged: targets light up
    std::function<void (const juce::String&)> showMessage;      // brief note at the bottom of the window
    std::function<void (int osc, bool startBlank)> openWavetableEditor;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    Patch cached;
    std::shared_ptr<const sol::Resources> res;
    juce::ListenerList<Listener> listeners;
    int ticks = 0, seenLearns = 0;
};

// =============================================================================================
// A control bound to one parameter.
// =============================================================================================
class ParamControl : public juce::Component, public juce::TooltipClient, protected UiContext::Listener
{
public:
    ParamControl (UiContext&, int paramId, juce::String labelOverride = {});
    ~ParamControl() override;

    int   paramId() const noexcept      { return id; }
    float value() const noexcept        { return current; }                 // real value
    float norm() const noexcept         { return info.toNorm (current); }
    juce::String valueText() const      { return toJuce (info.format (current)); }
    juce::String getTooltip() override  { return describe(); }
    void paintOverChildren (juce::Graphics&) override;                      // the frame of a control that is learning

    void setValueNow (float realValue);                                     // one complete gesture
    void resetToDefault()               { setValueNow (info.def); }
    std::function<void()> onValueChange;

protected:
    void beginEdit();
    void setNormDuringEdit (float norm01);
    void endEdit();
    void addBasicMenuItems (juce::PopupMenu&);                              // reset, enter value, MIDI learn, host menu
    void startTextEntry();
    virtual void valueChanged() {}
    void tick() override;                                                   // subclasses that override it call this one too
    juce::String describe() const;                                          // the name, and the MIDI controller if it has one

    UiContext& ctx;
    const int id;
    const sol::ParamInfo& info;
    juce::RangedAudioParameter& param;
    juce::String label;
    float current = 0.0f;

private:
    void closeTextEntry();

    bool editing = false, closing = false, learning = false;
    std::unique_ptr<juce::TextEditor> entry;
    juce::ParameterAttachment attachment;
};

// ---------------------------------------------------------------------------------------------
// Rotary control for continuous parameters. Accepts modulation sources dropped onto it and
// shows each route as a coloured arc with a small depth handle underneath.
class Knob : public ParamControl, public juce::DragAndDropTarget
{
public:
    Knob (UiContext&, int paramId, juce::String label = {}, float diameter = 30.0f);

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::String getTooltip() override;

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

    juce::Colour colour = col::accent;
    bool showLabel = true;

private:
    struct Route { int source = 0, via = 0; float amount = 0.0f; bool bipolar = false; };

    void patchChanged() override;
    void tick() override;
    void showMenu();
    int  handleAt (juce::Point<float>) const;
    juce::Point<float> handleCentre (int index) const;
    juce::Point<float> centre() const;

    const float diameter;
    const bool bipolarParam;
    std::vector<Route> routes;
    float liveNorm = -1.0f, lastY = 0.0f, dragNorm = 0.0f, handleAmount = 0.0f;
    int   hoverHandle = -1, dragSource = 0;
    bool  hover = false, dragging = false, dropHover = false, dropHint = false;
};

// Number box for stepped parameters (octave, voices, root note): drag up and down.
class NumBox : public ParamControl
{
public:
    NumBox (UiContext&, int paramId, juce::String label = {});
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override   { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override    { hover = false; repaint(); }

private:
    float startValue = 0.0f, wheelAccum = 0.0f;
    bool hover = false, dragging = false;
};

// Drop-down for choice parameters.
class ChoiceBox : public ParamControl
{
public:
    ChoiceBox (UiContext&, int paramId, juce::String label = {});
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override   { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override    { hover = false; repaint(); }

    bool compact = false;               // no label underneath: the box fills the height

private:
    float wheelAccum = 0.0f;
    bool hover = false;
};

// Switch. Pill: lit text. Power: the section on / off symbol.
class Toggle : public ParamControl
{
public:
    enum class Style { Pill, Power };
    Toggle (UiContext&, int paramId, juce::String text = {}, Style style = Style::Pill);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override   { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override    { hover = false; repaint(); }
    bool isOn() const noexcept                           { return current > 0.5f; }

    juce::Colour colour = col::accent;

private:
    const Style style;
    bool hover = false;
};

// A row of mutually exclusive options.
class Segmented : public juce::Component
{
public:
    explicit Segmented (juce::StringArray options);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override    { hoverIndex = -1; repaint(); }
    void setSelected (int index)                         { if (index != selected) { selected = index; repaint(); } }
    int  getSelected() const noexcept                    { return selected; }

    std::function<void (int)> onSelect;
    juce::Colour colour = col::accent;
    bool underline = false;             // tab look: text with a line under the selection

private:
    juce::StringArray options;
    int selected = 0, hoverIndex = -1;
};

// Segmented bound to a choice parameter.
class ChoiceTabs : public ParamControl
{
public:
    ChoiceTabs (UiContext&, int paramId, juce::StringArray shortNames);
    void resized() override                              { tabs.setBounds (getLocalBounds()); }
    Segmented tabs;

private:
    void valueChanged() override                         { tabs.setSelected (juce::roundToInt (current)); }
};

// Plain button with text or a drawn icon.
class FlatButton : public juce::Button
{
public:
    explicit FlatButton (const juce::String& text = {});
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

    std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> drawIcon;
    juce::Justification justification = juce::Justification::centred;
    float textHeight = 12.0f;
    Weight weight = Weight::Medium;
    bool filled = true, lit = false;
    juce::Colour litColour = col::accent;
};

// A modulation source that can be dragged onto any knob. Also used as the tabs of the
// envelope and LFO panels.
class ModChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModChip (UiContext&, int source, juce::String text = {});
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override   { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override    { hover = false; repaint(); }

    static int sourceFromDescription (const juce::var& description);     // 0 if it is not a mod source
    void setText (const juce::String& newText)           { if (text != newText) { text = newText; repaint(); } }
    const juce::String& getText() const noexcept         { return text; }
    float idealWidth() const;                             // of the pill look

    std::function<void()> onClick;
    bool selected = false, tabLook = false;
    const int source;

private:
    UiContext& ctx;
    juce::String text;
    bool hover = false, dragStarted = false;
};

// Card with a title and an optional power switch.
class Panel : public juce::Component
{
public:
    Panel (UiContext&, juce::String title, int powerParam = -1);

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    static constexpr int kTitleHeight = 26;
    juce::Rectangle<int> body() const       { return getLocalBounds().withTrimmedTop (kTitleHeight); }
    int titleRight() const;                 // x where the title text ends

    // Column `index` of `count` equal columns across `row`, optionally spanning several.
    static juce::Rectangle<int> cell (juce::Rectangle<int> row, int index, int count, int span = 1);

protected:
    UiContext& ctx;
    juce::String title;
    std::unique_ptr<Toggle> power;
};

} // namespace soliton
