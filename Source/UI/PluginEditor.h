// Soliton - the plug-in window.
#pragma once

#include "Header.h"
#include "Pages.h"
#include "WavetableEditor.h"

namespace soliton
{

class SolitonEditor : public juce::AudioProcessorEditor
{
public:
    explicit SolitonEditor (SolitonProcessor&);
    ~SolitonEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // For the tools: show a page (0 synth, 1 effects, 2 matrix) or one of the overlays.
    void showTab (int index);
    void showBrowser (bool open);
    void showSaveDialog (bool open);
    void showWavetableEditor (int osc, bool startBlank);

private:
    class Content;

    SolitonProcessor& proc;
    SolitonLookAndFeel look;
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tooltips;
};

} // namespace soliton
