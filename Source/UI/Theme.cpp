#include "Theme.h"

#include "SolitonAssets.h"

namespace soliton
{

namespace
{
    struct Typefaces
    {
        Typefaces()
        {
            face[0] = juce::Typeface::createSystemTypefaceFor (SolitonAssets::InterRegular_ttf, (size_t) SolitonAssets::InterRegular_ttfSize);
            face[1] = juce::Typeface::createSystemTypefaceFor (SolitonAssets::InterMedium_ttf, (size_t) SolitonAssets::InterMedium_ttfSize);
            face[2] = juce::Typeface::createSystemTypefaceFor (SolitonAssets::InterSemiBold_ttf, (size_t) SolitonAssets::InterSemiBold_ttfSize);
            face[3] = juce::Typeface::createSystemTypefaceFor (SolitonAssets::InterBold_ttf, (size_t) SolitonAssets::InterBold_ttfSize);
        }

        juce::Typeface::Ptr face[4];
    };

    juce::Path strokeOf (const juce::Path& p, float thickness)
    {
        juce::Path out;
        juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (out, p);
        return out;
    }
}

struct SolitonLookAndFeel::Fonts
{
    juce::SharedResourcePointer<Typefaces> faces;
};

juce::Font uiFont (float height, Weight weight, float tracking)
{
    const juce::SharedResourcePointer<Typefaces> faces;
    return juce::Font (juce::FontOptions (faces->face[(int) weight]).withHeight (height).withKerningFactor (tracking));
}

juce::Colour modColour (int s)
{
    static const juce::uint32 colours[sol::ModSrc::Count] = {
        0xff8d96a8,
        0xffffb020, 0xffff8a3c, 0xffff5d5d, 0xfff062a8,         // envelopes: warm
        0xffa78bfa, 0xff7c8cff, 0xff4ea8ff, 0xff35c9e0,         // LFOs: violet to cyan
        0xff3ddc84, 0xff9bd94a, 0xffe6d24a, 0xff2dd4bf,         // macros: greens
        0xffd4b483, 0xffb9a6e0, 0xff9db9e0, 0xffe0a3bd, 0xff9fd8c2, 0xffcfd487, 0xffb4bccb };   // performance sources: pastels
    return juce::Colour (colours[juce::jlimit (0, sol::ModSrc::Count - 1, s)]);
}

juce::String modShortName (int s)
{
    static const char* const names[sol::ModSrc::Count] = {
        "-", "ENV 1", "ENV 2", "ENV 3", "ENV 4", "LFO 1", "LFO 2", "LFO 3", "LFO 4",
        "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4",
        "VELOCITY", "KEY TRACK", "MOD WHEEL", "AFTERTOUCH", "PITCH BEND", "RANDOM", "SLIDE" };
    return names[juce::jlimit (0, sol::ModSrc::Count - 1, s)];
}

void drawText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Colour colour,
               float height, Weight weight, juce::Justification just, float tracking)
{
    if (text.isEmpty() || area.getWidth() < 2.0f)
        return;
    g.setColour (colour);
    g.setFont (uiFont (height, weight, tracking));
    g.drawText (text, area, just, true);
}

void drawFitted (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Colour colour,
                 float height, Weight weight, juce::Justification just)
{
    if (text.isEmpty() || area.getWidth() < 2.0f)
        return;
    g.setColour (colour);
    g.setFont (uiFont (height, weight));
    g.drawFittedText (text, area.getSmallestIntegerContainer(), just, 1, 0.7f);
}

// ---------------------------------------------------------------------------------------------
namespace icon
{
    void chevron (juce::Graphics& g, juce::Rectangle<float> a, int direction, juce::Colour c, float thickness)
    {
        const auto r = a.withSizeKeepingCentre (juce::jmin (a.getWidth(), a.getHeight()), juce::jmin (a.getWidth(), a.getHeight()));
        const float cx = r.getCentreX(), cy = r.getCentreY(), s = r.getWidth() * 0.5f;
        juce::Path p;
        switch (direction)
        {
            case 0:  p.startNewSubPath (cx + s * 0.3f, cy - s * 0.6f); p.lineTo (cx - s * 0.3f, cy); p.lineTo (cx + s * 0.3f, cy + s * 0.6f); break;
            case 1:  p.startNewSubPath (cx - s * 0.3f, cy - s * 0.6f); p.lineTo (cx + s * 0.3f, cy); p.lineTo (cx - s * 0.3f, cy + s * 0.6f); break;
            case 2:  p.startNewSubPath (cx - s * 0.6f, cy + s * 0.3f); p.lineTo (cx, cy - s * 0.3f); p.lineTo (cx + s * 0.6f, cy + s * 0.3f); break;
            default: p.startNewSubPath (cx - s * 0.6f, cy - s * 0.3f); p.lineTo (cx, cy + s * 0.3f); p.lineTo (cx + s * 0.6f, cy - s * 0.3f); break;
        }
        g.setColour (c);
        g.fillPath (strokeOf (p, thickness));
    }

    void power (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c)
    {
        const float s = juce::jmin (a.getWidth(), a.getHeight());
        const float cx = a.getCentreX(), cy = a.getCentreY(), r = s * 0.36f;
        juce::Path p;
        p.addCentredArc (cx, cy + s * 0.04f, r, r, 0.0f, 0.62f, juce::MathConstants<float>::twoPi - 0.62f, true);
        p.startNewSubPath (cx, cy - s * 0.42f);
        p.lineTo (cx, cy - s * 0.02f);
        g.setColour (c);
        g.fillPath (strokeOf (p, juce::jmax (1.4f, s * 0.11f)));
    }

    void grip (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c)
    {
        g.setColour (c);
        const float d = 2.0f, sx = 5.0f, sy = 5.0f;
        const float x0 = a.getCentreX() - sx * 0.5f - d * 0.5f, y0 = a.getCentreY() - sy - d * 0.5f;
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 2; ++column)
                g.fillEllipse (x0 + (float) column * sx, y0 + (float) row * sy, d, d);
    }

    void cross (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c, float thickness)
    {
        const float s = juce::jmin (a.getWidth(), a.getHeight()) * 0.28f;
        const float cx = a.getCentreX(), cy = a.getCentreY();
        juce::Path p;
        p.startNewSubPath (cx - s, cy - s); p.lineTo (cx + s, cy + s);
        p.startNewSubPath (cx + s, cy - s); p.lineTo (cx - s, cy + s);
        g.setColour (c);
        g.fillPath (strokeOf (p, thickness));
    }

    void plus (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c, float thickness)
    {
        const float s = juce::jmin (a.getWidth(), a.getHeight()) * 0.32f;
        const float cx = a.getCentreX(), cy = a.getCentreY();
        juce::Path p;
        p.startNewSubPath (cx - s, cy); p.lineTo (cx + s, cy);
        p.startNewSubPath (cx, cy - s); p.lineTo (cx, cy + s);
        g.setColour (c);
        g.fillPath (strokeOf (p, thickness));
    }

    // An arrow that turns back on itself; mirrored for redo.
    void undo (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c, bool redo)
    {
        const float s = juce::jmin (a.getWidth(), a.getHeight());
        const float cx = a.getCentreX(), cy = a.getCentreY() + s * 0.05f, r = s * 0.27f;
        const float from = -0.42f * juce::MathConstants<float>::pi, to = 0.80f * juce::MathConstants<float>::pi;

        juce::Path p;
        p.addCentredArc (cx, cy, r, r, 0.0f, from, to, true);

        // the head sits at the start of the arc and points on round the circle, against the clock
        const juce::Point<float> tip (cx + r * std::sin (from), cy - r * std::cos (from));
        const float back = from + juce::MathConstants<float>::halfPi;          // direction of travel along the arc, as an angle from 12 o'clock
        const float length = s * 0.2f;
        for (float spread : { -0.75f, 0.75f })
        {
            const float angle = back + spread;
            p.startNewSubPath (tip);
            p.lineTo (tip.x + length * std::sin (angle), tip.y - length * std::cos (angle));
        }

        if (redo)
            p.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f, a.getCentreX(), a.getCentreY()));
        g.setColour (c);
        g.fillPath (strokeOf (p, juce::jmax (1.5f, s * 0.085f)));
    }

    void dots (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c)
    {
        g.setColour (c);
        const float d = 3.0f;
        for (int i = -1; i <= 1; ++i)
            g.fillEllipse (a.getCentreX() + (float) i * 6.0f - d * 0.5f, a.getCentreY() - d * 0.5f, d, d);
    }

    // The mark: a single solitary wave, sech^2 (x).
    void logo (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c)
    {
        juce::Path p;
        const int steps = 48;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = (float) i / (float) steps;
            const float x = (t - 0.5f) * 7.0f;
            const float sech = 1.0f / std::cosh (x);
            const float px = a.getX() + t * a.getWidth();
            const float py = a.getBottom() - 1.5f - sech * sech * (a.getHeight() - 3.0f);
            if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
        }
        g.setColour (c);
        g.fillPath (strokeOf (p, 2.2f));
    }
}

// ---------------------------------------------------------------------------------------------
juce::Component* uiRoot (juce::Component* c)
{
    for (auto* p = c; p != nullptr; p = p->getParentComponent())
        if (p->getComponentID() == "solitonRoot")
            return p;
    return c != nullptr ? c->getTopLevelComponent() : nullptr;
}

juce::PopupMenu::Options menuOptions (juce::Component* target)
{
    auto options = juce::PopupMenu::Options().withTargetComponent (target).withMaximumNumColumns (3);
    if (auto* root = uiRoot (target))
        options = options.withParentComponent (root);
    return options;
}

// =============================================================================================
SolitonLookAndFeel::SolitonLookAndFeel()
    : fonts (std::make_unique<Fonts>())
{
    setDefaultSansSerifTypeface (fonts->faces->face[0]);

    setColour (juce::PopupMenu::backgroundColourId, col::menu);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::headerTextColourId, col::textFaint);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::accent.withAlpha (0.2f));
    setColour (juce::PopupMenu::highlightedTextColourId, col::text);

    setColour (juce::TextEditor::backgroundColourId, col::display);
    setColour (juce::TextEditor::textColourId, col::text);
    setColour (juce::TextEditor::highlightColourId, col::accent.withAlpha (0.35f));
    setColour (juce::TextEditor::highlightedTextColourId, col::text);
    setColour (juce::TextEditor::outlineColourId, col::panelEdge);
    setColour (juce::TextEditor::focusedOutlineColourId, col::accent);
    setColour (juce::CaretComponent::caretColourId, col::accent);

    setColour (juce::ScrollBar::thumbColourId, col::controlHi);
    setColour (juce::ScrollBar::trackColourId, juce::Colours::transparentBlack);
    setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, col::text);
    setColour (juce::TooltipWindow::backgroundColourId, col::menu);
    setColour (juce::TooltipWindow::textColourId, col::text);
    setColour (juce::TooltipWindow::outlineColourId, col::controlHi);

    // the on-screen keyboard
    setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffd9dde6));
    setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff14171c));
    setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff0c0e12));
    setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, col::accent.withAlpha (0.25f));
    setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, col::accent.withAlpha (0.85f));
    setColour (juce::MidiKeyboardComponent::textLabelColourId, juce::Colour (0xff6c7485));
    setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, col::panel);
    setColour (juce::MidiKeyboardComponent::upDownButtonArrowColourId, col::textDim);
}

SolitonLookAndFeel::~SolitonLookAndFeel() = default;

juce::Typeface::Ptr SolitonLookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        return fonts->faces->face[f.isBold() ? 2 : 0];
    return juce::LookAndFeel_V4::getTypefaceForFont (f);
}

juce::Font SolitonLookAndFeel::getPopupMenuFont()
{
    return uiFont (13.0f);
}

void SolitonLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (col::menu);
    g.setColour (col::controlHi);
    g.drawRect (0, 0, width, height, 1);
}

void SolitonLookAndFeel::getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int, int& idealWidth, int& idealHeight)
{
    if (isSeparator)
    {
        idealWidth = 50;
        idealHeight = 9;
        return;
    }
    idealHeight = 22;
    idealWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (getPopupMenuFont(), text)) + 52;
}

void SolitonLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                            const juce::String& shortcutKeyText, const juce::Drawable*, const juce::Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour (col::controlHi.withAlpha (0.6f));
        g.fillRect (area.reduced (8, 0).withSizeKeepingCentre (area.getWidth() - 16, 1));
        return;
    }

    const auto r = area.toFloat().reduced (4.0f, 0.5f);
    if (isHighlighted && isActive)
    {
        g.setColour (col::accent.withAlpha (0.2f));
        g.fillRoundedRectangle (r, 3.0f);
    }

    if (isTicked)
    {
        g.setColour (col::accent);
        g.fillEllipse (r.getX() + 7.0f, r.getCentreY() - 2.5f, 5.0f, 5.0f);
    }

    const juce::Colour c = textColour != nullptr ? *textColour : (isActive ? col::text : col::textFaint);
    drawText (g, text, r.withTrimmedLeft (20.0f).withTrimmedRight (18.0f), c, 13.0f, Weight::Regular, juce::Justification::centredLeft);

    if (shortcutKeyText.isNotEmpty())
        drawText (g, shortcutKeyText, r.withTrimmedRight (8.0f), col::textFaint, 12.0f, Weight::Regular, juce::Justification::centredRight);

    if (hasSubMenu)
        icon::chevron (g, juce::Rectangle<float> (r.getRight() - 16.0f, r.getCentreY() - 5.0f, 10.0f, 10.0f), 1, col::textDim, 1.3f);
}

void SolitonLookAndFeel::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& sectionName)
{
    drawText (g, sectionName.toUpperCase(), area.toFloat().withTrimmedLeft (12.0f), col::textFaint, 10.5f, Weight::SemiBold,
              juce::Justification::centredLeft, 0.08f);
}

juce::Rectangle<int> SolitonLookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea)
{
    const int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (uiFont (12.5f), tipText)) + 18;
    const int h = 24;
    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 16,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 8) : screenPos.y + 18, w, h)
               .constrainedWithin (parentArea);
}

void SolitonLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
    g.setColour (col::menu);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (col::controlHi);
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
    drawText (g, text, r, col::text, 12.5f);
}

void SolitonLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height, bool isVertical,
                                        int thumbStart, int thumbSize, bool isMouseOver, bool isMouseDown)
{
    if (thumbSize <= 0)
        return;
    const auto r = isVertical ? juce::Rectangle<float> ((float) x + 3.0f, (float) thumbStart, (float) width - 6.0f, (float) thumbSize)
                              : juce::Rectangle<float> ((float) thumbStart, (float) y + 3.0f, (float) thumbSize, (float) height - 6.0f);
    g.setColour (isMouseDown ? col::textFaint : (isMouseOver ? col::controlHi.brighter (0.2f) : col::controlHi));
    g.fillRoundedRectangle (r, 2.0f);
}

void SolitonLookAndFeel::drawCornerResizer (juce::Graphics& g, int width, int height, bool isMouseOver, bool isMouseDragging)
{
    // three dots along the diagonal
    g.setColour (isMouseOver || isMouseDragging ? col::textDim : col::textFaint.withAlpha (0.7f));
    const float w = (float) width, h = (float) height;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j <= i; ++j)
            g.fillEllipse (w - 4.5f - (float) j * 4.0f, h - 4.5f - (float) (i - j) * 4.0f, 1.8f, 1.8f);
}

void SolitonLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor& e)
{
    g.setColour (e.findColour (juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle (0.0f, 0.0f, (float) width, (float) height, 4.0f);
}

void SolitonLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& e)
{
    const bool focused = e.hasKeyboardFocus (true) && ! e.isReadOnly();
    g.setColour (e.findColour (focused ? juce::TextEditor::focusedOutlineColourId : juce::TextEditor::outlineColourId));
    g.drawRoundedRectangle (0.5f, 0.5f, (float) width - 1.0f, (float) height - 1.0f, 4.0f, 1.0f);
}

} // namespace soliton
