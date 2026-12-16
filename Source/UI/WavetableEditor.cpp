#include "WavetableEditor.h"

#include "Plugin/Library.h"

namespace soliton
{

namespace
{
    constexpr int kN = TableDraft::kFrameSize;
    constexpr int kBars = TableDraft::kNumBars;
    constexpr int kDrawSteps = 32;                          // the grid that Shift draws on
    constexpr int kMaxSteps = 60, kMaxStepFrames = 4096;    // how far back the editor's own undo goes
    constexpr juce::uint32 kPreviewEveryMs = 60;            // how often, at most, the oscillator is given the drawing to play
    const juce::Identifier kListeningIsCurrent ("listeningIsCurrent");

    // The bars run from -60 dB at the bottom to +3 dB at the top (the fundamental of a square
    // wave at full level is a little over 0 dB). The bottom itself means "none at all".
    constexpr float kBarFloorDb = -60.0f, kBarTopDb = 3.0f;

    float barHeight (float level) noexcept
    {
        if (level <= 1.0e-4f)
            return 0.0f;
        const float db = 20.0f * std::log10 (level);
        return juce::jlimit (0.0f, 1.0f, (db - kBarFloorDb) / (kBarTopDb - kBarFloorDb));
    }

    float barLevel (float height) noexcept
    {
        if (height <= 0.02f)
            return 0.0f;
        return std::pow (10.0f, (kBarFloorDb + juce::jlimit (0.0f, 1.0f, height) * (kBarTopDb - kBarFloorDb)) / 20.0f);
    }

    juce::Path strokeOf (const juce::Path& p, float thickness)
    {
        juce::Path out;
        juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (out, p);
        return out;
    }

    void styleButton (FlatButton& b)
    {
        b.textHeight = 9.5f;
        b.weight = Weight::SemiBold;
    }
}

// =============================================================================================
// The frame that is being edited, as a line that can be drawn on.
class WavetableEditor::WaveView : public juce::Component
{
public:
    explicit WaveView (WavetableEditor& e) : owner (e)
    {
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
    }

    juce::Rectangle<float> plot() const   { return getLocalBounds().toFloat().reduced (10.0f, 10.0f); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (col::display);
        g.fillRoundedRectangle (b, 4.0f);

        const auto pl = plot();
        const float mid = pl.getCentreY(), amp = pl.getHeight() * 0.5f;

        g.setColour (col::grid);
        for (int i = 1; i < 8; ++i)
            g.fillRect (pl.getX() + pl.getWidth() * (float) i / 8.0f - 0.5f, pl.getY(), 1.0f, pl.getHeight());
        for (float level : { -1.0f, -0.5f, 0.5f, 1.0f })
            g.fillRect (pl.getX(), mid - level * amp - 0.5f, pl.getWidth(), 1.0f);
        g.setColour (col::controlHi);
        g.fillRect (pl.getX(), mid - 0.5f, pl.getWidth(), 1.0f);

        const float* x = owner.draft.frame (owner.frame);
        juce::Path line;
        for (int n = 0; n <= kN; ++n)                       // one sample past the end: the cycle closing on itself
        {
            const float px = pl.getX() + pl.getWidth() * (float) n / (float) kN;
            const float py = mid - juce::jlimit (-1.0f, 1.0f, x[n % kN]) * amp;
            if (n == 0) line.startNewSubPath (px, py); else line.lineTo (px, py);
        }

        juce::Path fill (line);
        fill.lineTo (pl.getRight(), mid);
        fill.lineTo (pl.getX(), mid);
        fill.closeSubPath();
        g.setColour (col::accent.withAlpha (0.13f));
        g.fillPath (fill);
        g.setColour (col::accent);
        g.fillPath (strokeOf (line, 1.7f));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        owner.beginStroke();
        last = toWave (e.position);
        const float half = 0.5f / juce::jmax (1.0f, plot().getWidth());
        stroke ({ last.x - half, last.y }, { last.x + half, last.y }, e.mods.isShiftDown());
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto now = toWave (e.position);
        stroke (last, now, e.mods.isShiftDown());
        last = now;
    }

private:
    juce::Point<float> toWave (juce::Point<float> p) const
    {
        const auto pl = plot();
        return { juce::jlimit (0.0f, 1.0f, (p.x - pl.getX()) / pl.getWidth()),
                 juce::jlimit (-1.0f, 1.0f, (pl.getCentreY() - p.y) / (pl.getHeight() * 0.5f)) };
    }

    void stroke (juce::Point<float> a, juce::Point<float> b, bool steps)
    {
        if (steps)
        {
            // every step the pen passed over, at the height it had there
            const float span = std::abs (b.x - a.x);
            const int count = 1 + (int) std::ceil (span * (float) kDrawSteps * 2.0f);
            for (int i = 0; i <= count; ++i)
            {
                const float t = (float) i / (float) count;
                const float y = std::round ((a.y + (b.y - a.y) * t) * 8.0f) / 8.0f;
                owner.draft.drawStep (owner.frame, a.x + (b.x - a.x) * t, y, kDrawSteps);
            }
        }
        else
            owner.draft.draw (owner.frame, a.x, a.y, b.x, b.y);
        owner.strokeChanged();
    }

    WavetableEditor& owner;
    juce::Point<float> last;
};

// =============================================================================================
// The first 64 harmonics of that frame as bars that can be dragged.
class WavetableEditor::BarView : public juce::Component
{
public:
    explicit BarView (WavetableEditor& e) : owner (e) {}

    juce::Rectangle<float> plot() const   { return getLocalBounds().toFloat().reduced (10.0f, 8.0f).withTrimmedBottom (12.0f); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (col::display);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);

        const auto pl = plot();
        const float slot = pl.getWidth() / (float) kBars;

        g.setColour (col::grid);
        for (float db : { 0.0f, -20.0f, -40.0f })
            g.fillRect (pl.getX(), pl.getBottom() - pl.getHeight() * (db - kBarFloorDb) / (kBarTopDb - kBarFloorDb) - 0.5f, pl.getWidth(), 1.0f);

        float levels[kBars];
        owner.draft.harmonics (owner.frame, levels);
        for (int i = 0; i < kBars; ++i)
        {
            const float h = barHeight (levels[i]) * pl.getHeight();
            const float x = pl.getX() + slot * (float) i;
            g.setColour (col::control);
            g.fillRect (x + 1.5f, pl.getBottom() - 1.5f, slot - 3.0f, 1.5f);
            if (h > 0.5f)
            {
                g.setColour (i == hover ? col::accent.brighter (0.25f) : col::accent.withAlpha (0.85f));
                g.fillRoundedRectangle (x + 1.5f, pl.getBottom() - h, slot - 3.0f, h, 1.5f);
            }
        }

        for (int number : { 1, 8, 16, 24, 32, 40, 48, 56, 64 })
            drawText (g, juce::String (number), juce::Rectangle<float> (pl.getX() + slot * ((float) number - 1.0f) - 10.0f, pl.getBottom() + 2.0f, slot + 20.0f, 11.0f),
                      col::textFaint, 8.5f, Weight::Medium);
    }

    void mouseMove (const juce::MouseEvent& e) override     { setHover (barAt (e.position.x)); }
    void mouseExit (const juce::MouseEvent&) override       { setHover (-1); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        owner.beginStroke();
        lastBar = barAt (e.position.x);
        lastHeight = heightAt (e.position.y);
        set (lastBar, lastBar, lastHeight, lastHeight);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const int bar = barAt (e.position.x);
        const float height = heightAt (e.position.y);
        set (lastBar, bar, lastHeight, height);
        lastBar = bar;
        lastHeight = height;
        setHover (bar);
    }

private:
    int barAt (float x) const
    {
        const auto pl = plot();
        return juce::jlimit (0, kBars - 1, (int) std::floor ((x - pl.getX()) / pl.getWidth() * (float) kBars));
    }

    float heightAt (float y) const
    {
        const auto pl = plot();
        return juce::jlimit (0.0f, 1.0f, (pl.getBottom() - y) / pl.getHeight());
    }

    // every bar between the last position of the mouse and this one, so that a quick sweep misses none
    void set (int fromBar, int toBar, float fromHeight, float toHeight)
    {
        const int step = toBar >= fromBar ? 1 : -1, count = std::abs (toBar - fromBar);
        for (int i = 0; i <= count; ++i)
        {
            const float t = count > 0 ? (float) i / (float) count : 1.0f;
            owner.draft.setHarmonic (owner.frame, fromBar + i * step + 1, barLevel (fromHeight + (toHeight - fromHeight) * t));
        }
        owner.strokeChanged();
    }

    void setHover (int bar)
    {
        if (bar != hover)
        {
            hover = bar;
            repaint();
        }
    }

    WavetableEditor& owner;
    int hover = -1, lastBar = 0;
    float lastHeight = 0.0f;
};

// =============================================================================================
// Every frame of the table, small, in a row. Click one to edit it.
class WavetableEditor::FrameStrip : public juce::Component
{
public:
    explicit FrameStrip (WavetableEditor& e) : owner (e) {}

    static constexpr int kThumb = 66, kGap = 6;

    void paint (juce::Graphics& g) override
    {
        const int count = owner.draft.numFrames();
        for (int f = juce::jmax (0, scroll / (kThumb + kGap)); f < count; ++f)
        {
            const auto r = thumb (f).toFloat();
            if (r.getX() > (float) getWidth())
                break;

            const bool selected = f == owner.frame;
            g.setColour (col::display);
            g.fillRoundedRectangle (r, 4.0f);

            const auto pl = r.reduced (5.0f, 7.0f).withTrimmedBottom (9.0f);
            const float* x = owner.draft.frame (f);
            juce::Path line;
            const int points = 48;
            for (int i = 0; i <= points; ++i)
            {
                const float px = pl.getX() + pl.getWidth() * (float) i / (float) points;
                const float py = pl.getCentreY() - juce::jlimit (-1.0f, 1.0f, x[(i * kN / points) % kN]) * pl.getHeight() * 0.5f;
                if (i == 0) line.startNewSubPath (px, py); else line.lineTo (px, py);
            }
            g.setColour (selected ? col::accent : col::textDim);
            g.fillPath (strokeOf (line, 1.2f));

            drawText (g, juce::String (f + 1), r.reduced (6.0f, 3.0f).removeFromBottom (11.0f), selected ? col::text : col::textFaint, 9.0f,
                      Weight::SemiBold, juce::Justification::centredLeft);
            g.setColour (selected ? col::accent : col::panelEdge);
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, selected ? 1.5f : 1.0f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int f = (e.x + scroll) / (kThumb + kGap);
        if (juce::isPositiveAndBelow (f, owner.draft.numFrames()) && thumb (f).contains (e.getPosition()))
            owner.selectFrame (f);
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        const float delta = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
        setScroll (scroll - juce::roundToInt (delta * 300.0f));
    }

    void resized() override   { setScroll (scroll); }

    // keeps the frame in view (after a selection, or when frames were added or taken away)
    void show (int f)
    {
        repaint();
        if (getWidth() <= 0)
            return;                                         // not laid out yet
        const int left = f * (kThumb + kGap);
        int wanted = scroll;
        if (left < scroll)                              wanted = left;
        else if (left + kThumb > scroll + getWidth())   wanted = left + kThumb - getWidth();
        setScroll (wanted);
    }

private:
    juce::Rectangle<int> thumb (int f) const   { return { f * (kThumb + kGap) - scroll, 0, kThumb, getHeight() }; }

    void setScroll (int wanted)
    {
        const int most = juce::jmax (0, owner.draft.numFrames() * (kThumb + kGap) - kGap - getWidth());
        wanted = juce::jlimit (0, most, wanted);
        if (wanted != scroll)
        {
            scroll = wanted;
            repaint();
        }
    }

    WavetableEditor& owner;
    int scroll = 0;
};

// =============================================================================================
// Builds the table that is being listened to, away from the message thread: a big table takes a
// moment to build, and the drawing should not stutter while it does. One at a time; the editor
// asks again when this one is done.
class WavetableEditor::Builder : private juce::Thread
{
public:
    Builder() : juce::Thread ("Soliton wavetable preview") {}
    ~Builder() override   { stopThread (10000); }

    bool busy() const
    {
        const juce::ScopedLock sl (lock);
        return waiting != nullptr || working;
    }

    // onlyFrame < 0: the whole table
    void post (const TableDraft& table, int onlyFrame, const juce::String& name)
    {
        {
            const juce::ScopedLock sl (lock);
            waiting = std::make_unique<Request> (Request { table, onlyFrame, name });
        }
        if (! isThreadRunning())
            startThread();
        notify();
    }

    // true (once) when a table has been finished since the last call
    bool take (sol::WavetablePtr& out)
    {
        const juce::ScopedLock sl (lock);
        if (built == nullptr)
            return false;
        out = std::move (built);
        built = nullptr;
        return true;
    }

private:
    struct Request { TableDraft draft; int onlyFrame = -1; juce::String name; };

    void run() override
    {
        while (! threadShouldExit())
        {
            std::unique_ptr<Request> request;
            {
                const juce::ScopedLock sl (lock);
                request = std::move (waiting);
                working = request != nullptr;
            }
            if (request == nullptr)
            {
                wait (-1);
                continue;
            }

            sol::WavetablePtr table = request->onlyFrame >= 0 ? request->draft.buildFrame (request->onlyFrame, request->name)
                                                               : request->draft.build (request->name);
            const juce::ScopedLock sl (lock);
            built = std::move (table);
            working = false;
        }
    }

    juce::CriticalSection lock;
    std::unique_ptr<Request> waiting;
    sol::WavetablePtr built;
    bool working = false;
};

// =============================================================================================
WavetableEditor::WavetableEditor (UiContext& c, int oscIndex, bool startBlank)
    : ctx (c), osc (juce::jlimit (0, sol::kNumOscs - 1, oscIndex))
{
    scrim = 0.8f;
    tableAtOpen = ctx.patch().osc[osc].table;
    builder = std::make_unique<Builder>();
    addMouseListener (this, true);              // a click anywhere but in the name box takes the keyboard back from it

    // what to start from, and what to call it
    juce::String name;
    const auto resources = ctx.resources();
    const sol::WavetablePtr current = resources != nullptr ? resources->table[osc] : nullptr;
    if (startBlank || current == nullptr)
    {
        name = "My Wavetable";
        for (int n = 2; ctx.patch().userTables.count (name) > 0 && n < 100; ++n)
            name = "My Wavetable " + juce::String (n);
    }
    else
    {
        draft = TableDraft (*current);
        const juce::String shown = tableAtOpen.fromFirstOccurrenceOf (":", false, false);
        name = tableAtOpen.startsWith ("user:") ? shown : shown + " (edited)";

        // open on the frame the oscillator is set to
        const float position = ctx.value (sol::oscParam (osc, sol::OscP::Pos));
        frame = juce::jlimit (0, draft.numFrames() - 1, juce::roundToInt (position * (float) (draft.numFrames() - 1)));
    }
    original = draft;

    wave = std::make_unique<WaveView> (*this);
    bars = std::make_unique<BarView> (*this);
    strip = std::make_unique<FrameStrip> (*this);
    addAndMakeVisible (*wave);
    addAndMakeVisible (*bars);
    addAndMakeVisible (*strip);

    // names for the tools to find the parts by
    getProperties().set (kListeningIsCurrent, false);
    setComponentID ("wavetableEditor");
    wave->setComponentID ("wavetableWave");
    bars->setComponentID ("wavetableBars");
    strip->setComponentID ("wavetableFrames");
    nameBox.setComponentID ("wavetableName");
    hear.setComponentID ("wavetableHear");
    undoButton.setComponentID ("wavetableUndo");
    redoButton.setComponentID ("wavetableRedo");
    closeButton.setComponentID ("wavetableClose");

    nameBox.setFont (uiFont (13.0f));
    nameBox.setIndents (8, 6);
    nameBox.setSelectAllWhenFocused (true);
    nameBox.setInputRestrictions (48);
    nameBox.setText (name.substring (0, 48), false);
    nameBox.setTextToShowWhenEmpty ("Name", col::textFaint);
    nameBox.onReturnKey = [this] { grabKeyboardFocus(); };
    nameBox.onEscapeKey = [this] { grabKeyboardFocus(); };
    nameBox.onTextChange = [this]
    {
        confirmingReplace = false;
        saveButton.setButtonText ("SAVE AS FILE");
        saveButton.lit = false;
        saveButton.repaint();
    };
    addAndMakeVisible (nameBox);

    hear.onSelect = [this] (int) { listenAgain(); };
    addAndMakeVisible (hear);

    for (auto* b : { &undoButton, &redoButton, &closeButton, &earlier, &later })
        b->filled = false;
    undoButton.drawIcon  = [] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour) { icon::undo (g, a.withSizeKeepingCentre (17.0f, 17.0f), colour, false); };
    redoButton.drawIcon  = [] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour) { icon::undo (g, a.withSizeKeepingCentre (17.0f, 17.0f), colour, true); };
    closeButton.drawIcon = [] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour) { icon::cross (g, a, colour, 1.7f); };
    earlier.drawIcon     = [] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour) { icon::chevron (g, a.withSizeKeepingCentre (10.0f, 10.0f), 0, colour, 1.6f); };
    later.drawIcon       = [] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour) { icon::chevron (g, a.withSizeKeepingCentre (10.0f, 10.0f), 1, colour, 1.6f); };
    earlier.filled = later.filled = true;
    undoButton.setTooltip ("Undo the last change to the wavetable");
    redoButton.setTooltip ("Redo");
    closeButton.setTooltip ("Close without applying");
    earlier.setTooltip ("Move this frame earlier in the table");
    later.setTooltip ("Move this frame later in the table");
    undoButton.onClick = [this] { stepBack(); };
    redoButton.onClick = [this] { stepForward(); };
    closeButton.onClick = [this] { cancel(); };

    static const char* const shapeNames[6] = { "SINE", "TRIANGLE", "SAW", "SQUARE", "PULSE", "CLEAR" };
    static const sol::wave::Shape shapes[6] = { sol::wave::Shape::Sine, sol::wave::Shape::Triangle, sol::wave::Shape::Saw,
                                                sol::wave::Shape::Square, sol::wave::Shape::Pulse, sol::wave::Shape::Silence };
    for (int i = 0; i < 6; ++i)
    {
        shapeButtons[i].setButtonText (shapeNames[i]);
        shapeButtons[i].onClick = [this, i] { change ([this, i] { draft.setShape (frame, shapes[i]); }); };
        styleButton (shapeButtons[i]);
        addAndMakeVisible (shapeButtons[i]);
    }
    shapeButtons[5].setTooltip ("Empty this frame");

    static const char* const frameNames[4] = { "NORMALIZE", "SMOOTH", "INVERT", "REVERSE" };
    static const char* const frameTips[4] = { "Bring this frame to full level and centre it", "Take some of the edge off this frame",
                                              "Turn this frame upside down", "Play this frame backwards" };
    for (int i = 0; i < 4; ++i)
    {
        frameButtons[i].setButtonText (frameNames[i]);
        frameButtons[i].setTooltip (frameTips[i]);
        frameButtons[i].onClick = [this, i]
        {
            change ([this, i]
            {
                if (i == 0)       draft.normalise (frame);
                else if (i == 1)  draft.smooth (frame);
                else if (i == 2)  draft.invert (frame);
                else              draft.reverse (frame);
            });
        };
        styleButton (frameButtons[i]);
        addAndMakeVisible (frameButtons[i]);
    }

    duplicate.setTooltip ("Add a copy of this frame after it");
    remove.setTooltip ("Take this frame out of the table");
    morph.setTooltip ("Spread the frames over more (or fewer) frames, filling in between them");
    duplicate.onClick = [this]
    {
        if (draft.numFrames() >= TableDraft::kMaxFrames)
        {
            if (ctx.showMessage) ctx.showMessage ("A wavetable has at most " + juce::String (TableDraft::kMaxFrames) + " frames");
            return;
        }
        change ([this] { if (draft.duplicateFrame (frame)) ++frame; });
    };
    remove.onClick  = [this] { change ([this] { if (draft.removeFrame (frame)) frame = juce::jmin (frame, draft.numFrames() - 1); }); };
    earlier.onClick = [this] { if (frame > 0) change ([this] { if (draft.moveFrame (frame, frame - 1)) --frame; }); };
    later.onClick   = [this] { if (frame < draft.numFrames() - 1) change ([this] { if (draft.moveFrame (frame, frame + 1)) ++frame; }); };
    morph.onClick   = [this] { showMorphMenu(); };

    saveButton.setTooltip ("Write this wavetable to your wavetable folder, for use in other sounds");
    applyButton.setTooltip ("Give this wavetable to the oscillator");
    saveButton.onClick = [this] { saveFile(); };
    cancelButton.onClick = [this] { cancel(); };
    applyButton.onClick = [this] { apply(); };
    applyButton.lit = true;
    cancelButton.litColour = col::warn;

    for (auto* b : { &duplicate, &remove, &morph, &saveButton, &cancelButton, &applyButton })
        styleButton (*b);
    for (auto* b : { &undoButton, &redoButton, &closeButton, &duplicate, &remove, &earlier, &later, &morph, &saveButton, &cancelButton, &applyButton })
        addAndMakeVisible (*b);

    ctx.addListener (this);
    refresh();
}

WavetableEditor::~WavetableEditor()
{
    ctx.removeListener (this);
    builder.reset();                            // (waits for a table that is being built)
    ctx.proc.previewTable (osc, {});            // the oscillator goes back to its own table (the new one, if it was applied)
}

void WavetableEditor::visibilityChanged()
{
    if (isVisible())
        grabKeyboardFocus();
}

juce::String WavetableEditor::tableName() const
{
    const juce::String typed = nameBox.getText().trim();
    return typed.isEmpty() ? juce::String ("My Wavetable") : typed;
}

// ---------------------------------------------------------------------------------------------
void WavetableEditor::resized()
{
    card = getLocalBounds().reduced (8);
    const int x = card.getX() + 18, y = card.getY(), w = card.getWidth() - 36, right = card.getRight() - 18;

    // title row
    nameBox.setBounds (x + 318, y + 9, 250, 28);
    hear.setBounds (x + 628, y + 11, 196, 24);
    closeButton.setBounds (card.getRight() - 38, y + 10, 26, 26);
    redoButton.setBounds (card.getRight() - 76, y + 8, 28, 30);
    undoButton.setBounds (card.getRight() - 104, y + 8, 28, 30);

    // tools
    int bx = x + 54;
    for (auto& b : shapeButtons)
    {
        b.setBounds (bx, y + 52, 74, 24);
        bx += 78;
    }
    bx += 70;
    for (auto& b : frameButtons)
    {
        b.setBounds (bx, y + 52, 86, 24);
        bx += 90;
    }

    wave->setBounds (x, y + 86, w, 300);
    bars->setBounds (x, y + 410, w, 130);

    // frames
    duplicate.setBounds (x + 150, y + 550, 92, 24);
    remove.setBounds (x + 246, y + 550, 74, 24);
    earlier.setBounds (x + 332, y + 550, 28, 24);
    later.setBounds (x + 362, y + 550, 28, 24);
    morph.setBounds (x + 402, y + 550, 74, 24);
    strip->setBounds (x, y + 580, w, 88);

    applyButton.setBounds (right - 104, y + 686, 104, 28);
    cancelButton.setBounds (right - 214, y + 686, 104, 28);
    saveButton.setBounds (right - 354, y + 686, 132, 28);
    strip->show (frame);
}

void WavetableEditor::paint (juce::Graphics& g)
{
    Overlay::paint (g);
    paintCard (g, juce::String ("WAVETABLE EDITOR") + juce::String::fromUTF8 ("   \xc2\xb7   ") + "OSC " + juce::String::charToString ((juce::juce_wchar) ('A' + osc)));

    const float x = (float) card.getX() + 18.0f, y = (float) card.getY();
    const auto label = [&] (const juce::String& text, float lx, float ly, float lw = 120.0f)
    {
        drawText (g, text, juce::Rectangle<float> (lx, ly, lw, 24.0f), col::textDim, 9.5f, Weight::SemiBold, juce::Justification::centredLeft, 0.08f);
    };

    label ("NAME", x + 276.0f, y + 11.0f);
    label ("HEAR", x + 588.0f, y + 11.0f);
    label ("SHAPE", x, y + 52.0f);
    label ("FRAME", (float) frameButtons[0].getX() - 52.0f, y + 52.0f);
    label ("HARMONICS", x, y + 388.0f);
    label ("FRAMES   " + juce::String (frame + 1) + " / " + juce::String (draft.numFrames()), x, y + 550.0f, 146.0f);

    drawText (g, "Drag a bar to set the level of that harmonic", juce::Rectangle<float> ((float) card.getRight() - 418.0f, y + 388.0f, 400.0f, 24.0f),
              col::textFaint, 10.5f, Weight::Regular, juce::Justification::centredRight);
    drawText (g, "Draw in the waveform with the mouse. Hold Shift to draw in steps. Play the keyboard below to listen.",
              juce::Rectangle<float> (x, y + 686.0f, 640.0f, 28.0f), col::textFaint, 11.0f, Weight::Regular, juce::Justification::centredLeft);
}

// Every press inside the editor comes past here (it listens to its own children). A click beside
// the card does not close this one: closing by accident would throw the drawing away.
void WavetableEditor::mouseDown (const juce::MouseEvent& e)
{
    // Command-Z belongs to the name while the name is being typed, and to the drawing after that
    if (e.eventComponent != &nameBox && ! nameBox.isParentOf (e.eventComponent))
        grabKeyboardFocus();
}

bool WavetableEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        cancel();
        return true;
    }
    if (key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0))
    {
        stepBack();
        return true;
    }
    if (key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)
         || key == juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0))
    {
        stepForward();
        return true;
    }
    if (key == juce::KeyPress::leftKey || key == juce::KeyPress::rightKey)
    {
        selectFrame (frame + (key == juce::KeyPress::leftKey ? -1 : 1));
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------
void WavetableEditor::remember (Step&& before)
{
    undoSteps.push_back (std::move (before));
    redoSteps.clear();

    int frames = 0;
    for (const auto& s : undoSteps) frames += s.draft.numFrames();
    while (undoSteps.size() > 1 && ((int) undoSteps.size() > kMaxSteps || frames > kMaxStepFrames))
    {
        frames -= undoSteps.front().draft.numFrames();
        undoSteps.erase (undoSteps.begin());
    }
}

// One that changes nothing leaves no step, and takes nothing away from what can be redone.
template <typename Fn>
void WavetableEditor::change (Fn&& fn)
{
    strokeStart.reset();
    Step before { draft, frame };
    fn();
    if (! (before.draft == draft && before.frame == frame))
        remember (std::move (before));
    refresh();
}

void WavetableEditor::beginStroke()
{
    strokeStart = std::make_unique<Step> (Step { draft, frame });
}

void WavetableEditor::strokeChanged()
{
    if (strokeStart != nullptr && ! (strokeStart->draft == draft))
    {
        remember (std::move (*strokeStart));        // the whole stroke is one step
        strokeStart.reset();
    }
    listenAgain();
    if (confirmingDiscard)
    {
        confirmingDiscard = false;
        cancelButton.setButtonText ("CANCEL");
        cancelButton.lit = false;
        cancelButton.repaint();
    }
    wave->repaint();
    bars->repaint();
    strip->repaint();
    undoButton.setEnabled (! undoSteps.empty());
    redoButton.setEnabled (! redoSteps.empty());
}

void WavetableEditor::selectFrame (int index)
{
    index = juce::jlimit (0, draft.numFrames() - 1, index);
    if (index == frame)
        return;
    frame = index;
    refresh();
}

void WavetableEditor::stepBack()
{
    strokeStart.reset();
    if (undoSteps.empty())
        return;
    redoSteps.push_back ({ draft, frame });
    draft = std::move (undoSteps.back().draft);
    frame = undoSteps.back().frame;
    undoSteps.pop_back();
    refresh();
}

void WavetableEditor::stepForward()
{
    strokeStart.reset();
    if (redoSteps.empty())
        return;
    undoSteps.push_back ({ draft, frame });
    draft = std::move (redoSteps.back().draft);
    frame = redoSteps.back().frame;
    redoSteps.pop_back();
    refresh();
}

// Everything on screen that depends on the draft or on the selected frame.
void WavetableEditor::refresh()
{
    frame = juce::jlimit (0, draft.numFrames() - 1, frame);
    listenAgain();

    confirmingDiscard = confirmingReplace = false;
    cancelButton.setButtonText ("CANCEL");
    cancelButton.lit = false;
    saveButton.setButtonText ("SAVE AS FILE");
    saveButton.lit = false;

    undoButton.setEnabled (! undoSteps.empty());
    redoButton.setEnabled (! redoSteps.empty());
    remove.setEnabled (draft.numFrames() > 1);
    earlier.setEnabled (frame > 0);
    later.setEnabled (frame < draft.numFrames() - 1);
    duplicate.setEnabled (draft.numFrames() < TableDraft::kMaxFrames);

    strip->show (frame);
    repaint();
}

// ---------------------------------------------------------------------------------------------
// The oscillator plays the drawing: built in the background, a little while after each change.
void WavetableEditor::tick()
{
    if (! isVisible())
        return;                                 // applied or cancelled, and about to go

    sol::WavetablePtr table;
    if (builder->take (table))
    {
        ctx.proc.previewTable (osc, std::move (table));
        if (! previewDirty && ! builder->busy())
            getProperties().set (kListeningIsCurrent, true);
    }

    const juce::uint32 now = juce::Time::getMillisecondCounter();
    if (previewDirty && ! builder->busy() && now - lastPreview >= kPreviewEveryMs)
    {
        builder->post (draft, hear.getSelected() == 0 ? frame : -1, tableName());
        lastPreview = now;
        previewDirty = false;
    }
}

void WavetableEditor::patchChanged()
{
    // the sound was changed from somewhere else (a preset, an undo): this drawing no longer belongs to it
    if (ctx.patch().osc[osc].table != tableAtOpen)
    {
        if (ctx.showMessage && isDirty())
            ctx.showMessage ("The wavetable editor was closed because the sound changed");
        close();
        return;
    }
    listenAgain();                              // (a sound that was loaded underneath stops the listening: start it again)
}

// The drawing has changed, or what should be heard of it: the oscillator is given it again at the
// next tick. The property is for the tools, which wait for what is heard to catch up.
void WavetableEditor::listenAgain()
{
    previewDirty = true;
    getProperties().set (kListeningIsCurrent, false);
}

void WavetableEditor::apply()
{
    const juce::String name = tableName();
    const juce::String error = ctx.proc.applyUserTable (osc, name, draft.build (name));
    if (error.isNotEmpty())
    {
        if (ctx.showMessage) ctx.showMessage (error);
        return;
    }
    tableAtOpen = ctx.proc.patch().osc[osc].table;          // the change it has just made is not a reason to close it again
    if (ctx.showMessage)
        ctx.showMessage ("Osc " + juce::String::charToString ((juce::juce_wchar) ('A' + osc)) + " now plays \"" + name + "\"");
    close();
}

void WavetableEditor::saveFile()
{
    const juce::String legal = juce::File::createLegalFileName (tableName()).trim();
    if (legal.isEmpty())
    {
        if (ctx.showMessage) ctx.showMessage ("Give the wavetable a name first");
        return;
    }

    const juce::File file = Library::wavetableDir().getChildFile (legal + ".wav");
    if (file.existsAsFile() && ! confirmingReplace)
    {
        confirmingReplace = true;
        saveButton.setButtonText ("REPLACE FILE?");
        saveButton.lit = true;
        saveButton.repaint();
        return;
    }

    const juce::String error = draft.writeWav (file);
    confirmingReplace = false;
    saveButton.setButtonText ("SAVE AS FILE");
    saveButton.lit = false;
    saveButton.repaint();
    if (ctx.showMessage)
        ctx.showMessage (error.isNotEmpty() ? error : "Saved " + file.getFileName() + " in your wavetable folder");
}

void WavetableEditor::cancel()
{
    if (isDirty() && ! confirmingDiscard)
    {
        confirmingDiscard = true;
        cancelButton.setButtonText ("DISCARD?");
        cancelButton.lit = true;
        cancelButton.repaint();
        return;
    }
    close();
}

void WavetableEditor::showMorphMenu()
{
    juce::PopupMenu m;
    juce::Component::SafePointer<WavetableEditor> self (this);
    const int now = draft.numFrames();

    for (const bool spectral : { false, true })
    {
        m.addSectionHeader (spectral ? "Blend the harmonics" : "Crossfade");
        for (int count : { 8, 16, 32, 64, 128, 256 })
            m.addItem (juce::String (count) + " frames", count != now, false, [self, count, spectral]
            {
                if (self != nullptr)
                    self->change ([&] { const int was = self->draft.numFrames(); if (self->draft.morph (count, spectral)) self->frame = self->frame * (count - 1) / juce::jmax (1, was - 1); });
            });
    }
    m.showMenuAsync (menuOptions (&morph));
}

} // namespace soliton
