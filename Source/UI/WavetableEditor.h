// Soliton - the wavetable editor: draw the frames of a wavetable, shape them by their harmonics,
// add, remove and reorder frames, and hear the oscillator play the result while you work.
// It opens over the editor and leaves the on-screen keyboard free. Nothing in the sound changes
// until APPLY is pressed.
#pragma once

#include "Header.h"
#include "Plugin/TableDraft.h"

namespace soliton
{

class WavetableEditor : public Overlay, private UiContext::Listener
{
public:
    // startBlank: begin with a single sine instead of the oscillator's own table.
    WavetableEditor (UiContext&, int osc, bool startBlank);
    ~WavetableEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;      // a click beside the card does not close this one
    bool keyPressed (const juce::KeyPress&) override;
    void visibilityChanged() override;

private:
    class WaveView;
    class BarView;
    class FrameStrip;
    class Builder;
    struct Step { TableDraft draft; int frame = 0; };

    void patchChanged() override;
    void tick() override;

    // every change to the draft goes through one of these
    template <typename Fn> void change (Fn&& fn);           // a whole operation: one step back
    void beginStroke();                                     // the pen goes down ...
    void strokeChanged();                                   // ... and moves
    void selectFrame (int index);
    void stepBack();
    void stepForward();
    void remember (Step&& before);
    void refresh();
    void listenAgain();

    void apply();
    void saveFile();
    void cancel();
    void showMorphMenu();
    bool isDirty() const                                    { return draft != original; }
    juce::String tableName() const;

    UiContext& ctx;
    const int osc;
    juce::String tableAtOpen;                               // what the oscillator was playing when this opened
    TableDraft draft, original;
    int frame = 0;
    std::vector<Step> undoSteps, redoSteps;
    std::unique_ptr<Step> strokeStart;                      // the draft as it was when the pen went down, until the pen changes it

    bool previewDirty = true, confirmingDiscard = false, confirmingReplace = false;
    juce::uint32 lastPreview = 0;
    std::unique_ptr<Builder> builder;

    std::unique_ptr<WaveView> wave;
    std::unique_ptr<BarView> bars;
    std::unique_ptr<FrameStrip> strip;
    juce::TextEditor nameBox;
    Segmented hear { { "THIS FRAME", "WHOLE TABLE" } };
    FlatButton undoButton, redoButton, closeButton;
    FlatButton shapeButtons[6], frameButtons[4];
    FlatButton duplicate { "DUPLICATE" }, remove { "DELETE" }, earlier, later, morph { "MORPH" };
    FlatButton saveButton { "SAVE AS FILE" }, cancelButton { "CANCEL" }, applyButton { "APPLY" };
};

} // namespace soliton
