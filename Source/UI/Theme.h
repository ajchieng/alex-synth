// Soliton - colours, fonts, icons and the look of the standard JUCE widgets.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "Engine/Modulation.h"

namespace soliton
{

// The editor is laid out at this size and scaled as a whole.
constexpr int kEditorWidth = 1280, kEditorHeight = 832;

namespace col
{
    inline const juce::Colour bg         { 0xff0c0e12 };
    inline const juce::Colour panel      { 0xff15181e };
    inline const juce::Colour panelEdge  { 0xff20242d };
    inline const juce::Colour display    { 0xff0e1116 };     // inside scopes, curves and editors
    inline const juce::Colour control    { 0xff272c37 };     // knob tracks, boxes
    inline const juce::Colour controlHi  { 0xff343b49 };
    inline const juce::Colour cap        { 0xff2c323e };     // knob centre
    inline const juce::Colour grid       { 0xff1b1f27 };
    inline const juce::Colour text       { 0xffe9ecf2 };
    inline const juce::Colour textDim    { 0xff8d96a8 };
    inline const juce::Colour textFaint  { 0xff5a6273 };
    inline const juce::Colour accent     { 0xff4cc2ff };
    inline const juce::Colour warn       { 0xffff6b6b };
    inline const juce::Colour good       { 0xff3ddc84 };
    inline const juce::Colour learn      { 0xffffd84d };     // a control that is waiting for a MIDI controller
    inline const juce::Colour menu       { 0xff1b1f27 };
}

enum class Weight { Regular, Medium, SemiBold, Bold };

juce::Font uiFont (float height, Weight weight = Weight::Regular, float tracking = 0.0f);

juce::Colour modColour (int modSource);             // the colour that identifies a modulation source
juce::String modShortName (int modSource);          // "ENV 1", "LFO 2", "VELOCITY" ...

// Text helper: one line, fitted to the box.
void drawText (juce::Graphics&, const juce::String& text, juce::Rectangle<float> area, juce::Colour colour,
               float height, Weight weight = Weight::Regular, juce::Justification just = juce::Justification::centred,
               float tracking = 0.0f);

// The same, but squeezed horizontally rather than cut short when it does not fit (for values).
void drawFitted (juce::Graphics&, const juce::String& text, juce::Rectangle<float> area, juce::Colour colour,
                 float height, Weight weight = Weight::Regular, juce::Justification just = juce::Justification::centred);

// Small icons, drawn to fill `area`.
namespace icon
{
    void chevron (juce::Graphics&, juce::Rectangle<float> area, int direction, juce::Colour, float thickness = 1.5f);  // 0 left, 1 right, 2 up, 3 down
    void power (juce::Graphics&, juce::Rectangle<float> area, juce::Colour);
    void grip (juce::Graphics&, juce::Rectangle<float> area, juce::Colour);
    void cross (juce::Graphics&, juce::Rectangle<float> area, juce::Colour, float thickness = 1.5f);
    void dots (juce::Graphics&, juce::Rectangle<float> area, juce::Colour);
    void plus (juce::Graphics&, juce::Rectangle<float> area, juce::Colour, float thickness = 1.5f);
    void undo (juce::Graphics&, juce::Rectangle<float> area, juce::Colour, bool redo = false);
    void logo (juce::Graphics&, juce::Rectangle<float> area, juce::Colour);
}

// Parent for pop-up menus and overlays: the editor's scaled content component.
juce::Component* uiRoot (juce::Component* anyChild);
juce::PopupMenu::Options menuOptions (juce::Component* target);

class SolitonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SolitonLookAndFeel();
    ~SolitonLookAndFeel() override;

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour) override;
    void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>& area, const juce::String& sectionName) override;
    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                    int& idealWidth, int& idealHeight) override;
    int getPopupMenuBorderSize() override { return 5; }

    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;

    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool isScrollbarVertical,
                        int thumbStartPosition, int thumbSize, bool isMouseOver, bool isMouseDown) override;
    int getDefaultScrollbarWidth() override { return 10; }

    void drawCornerResizer (juce::Graphics&, int width, int height, bool isMouseOver, bool isMouseDragging) override;

    void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;

private:
    struct Fonts;
    std::unique_ptr<Fonts> fonts;       // keeps the embedded typefaces loaded while an editor is open
};

} // namespace soliton
