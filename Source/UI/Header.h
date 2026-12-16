// Soliton - the bar across the top of the window, and the panels that open over the editor:
// the preset browser, the save dialog and the about box.
#pragma once

#include "Displays.h"

namespace soliton
{

class Header : public juce::Component, private UiContext::Listener
{
public:
    explicit Header (UiContext&);
    ~Header() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void setTab (int index)                 { tabs.setSelected (index); }
    void setBrowserOpen (bool open)         { name.lit = open; name.repaint(); }

    std::function<void (int)> onTab;
    std::function<void()> onBrowse, onSave, onAbout;
    std::function<void (float)> onScale;    // the user picked a window size

private:
    void patchChanged() override;
    void tick() override;
    void showMenu();
    void importPreset();
    void exportPreset();
    void updateHistoryButtons();

    UiContext& ctx;
    Segmented tabs { { "SYNTH", "EFFECTS", "MATRIX" } };
    FlatButton previous, next, name, save { "SAVE" }, menu, undo, redo;
    Scope scope;
    Meter meter;
    Knob master;
    juce::String presetName;
    bool modified = false;
    int voices = -1, cpu = -1, historySeen = -1;
    std::unique_ptr<juce::FileChooser> chooser;
};

// ---------------------------------------------------------------------------------------------
// Base for the panels that open over the editor: dims what is behind, closes on Escape or on a
// click outside the card.
class Overlay : public juce::Component
{
public:
    Overlay();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    std::function<void()> onClose;
    void close()                            { if (onClose) onClose(); }

protected:
    void paintCard (juce::Graphics&, const juce::String& title) const;
    juce::Rectangle<int> card;              // set in resized()
    float scrim = 0.7f;
};

class PresetBrowser : public Overlay, private UiContext::Listener
{
public:
    explicit PresetBrowser (UiContext&);
    ~PresetBrowser() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

    std::function<void()> onSave;

private:
    struct List;

    void patchChanged() override;
    void refresh();                         // read the preset folder again
    void applyFilter();
    void syncSelection();
    void updateButtons();

    UiContext& ctx;
    juce::StringArray categories;           // [0] is "All"
    juce::Array<int> counts;
    juce::Array<int> shownPresets;          // indices into the preset list
    int category = 0;
    bool confirmingDelete = false;
    std::unique_ptr<List> categoryList, presetList;
    juce::TextEditor search;
    FlatButton closeButton, saveButton { "SAVE AS..." }, deleteButton { "DELETE" }, revealButton { "SHOW FILE" };
};

class SaveDialog : public Overlay
{
public:
    explicit SaveDialog (UiContext&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

private:
    void commit();
    void updateNote();

    UiContext& ctx;
    juce::TextEditor nameBox, categoryBox, authorBox;
    FlatButton categories, cancel { "CANCEL" }, ok { "SAVE" };
    juce::String note, prefilledAuthor;
    bool noteIsError = false;
};

class AboutBox : public Overlay
{
public:
    AboutBox();
    void paint (juce::Graphics&) override;
    void resized() override;
};

// A line of text that appears briefly at the bottom of the window.
class Toast : public juce::Component, private juce::Timer
{
public:
    Toast();
    void show (const juce::String& message);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    juce::String text;
};

} // namespace soliton
