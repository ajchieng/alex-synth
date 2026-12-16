#include "Widgets.h"

#include "Plugin/Controllers.h"

namespace soliton
{

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;
    constexpr float kArcStart = kPi * 1.25f, kArcEnd = kPi * 2.75f;

    float arcAngle (float norm) noexcept
    {
        return kArcStart + juce::jlimit (0.0f, 1.0f, norm) * (kArcEnd - kArcStart);
    }

    juce::String amountText (float amount)
    {
        const int percent = juce::roundToInt (amount * 100.0f);
        return (percent > 0 ? "+" : "") + juce::String (percent) + "%";
    }

    constexpr float kLabelSize = 9.5f, kLabelTracking = 0.05f;
    constexpr float kBoxTop = 11.0f, kBoxHeight = 21.0f, kLabelTop = 39.0f;
}

// =============================================================================================
UiContext::UiContext (SolitonProcessor& p) : proc (p)
{
    cached = proc.patch();
    res = proc.resources();
    seenLearns = proc.learnCount();
    proc.patchChanged.addChangeListener (this);
    startTimerHz (30);
}

UiContext::~UiContext()
{
    stopTimer();
    proc.patchChanged.removeChangeListener (this);
    if (proc.learningParam() >= 0)
        proc.learnController (-1);                  // nobody is left to see it finish
}

void UiContext::refresh()
{
    cached = proc.patch();
    res = proc.resources();
    listeners.call ([] (Listener& l) { l.patchChanged(); });
}

void UiContext::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

void UiContext::timerCallback()
{
    // a controller has just been learned: say which, and what it moves now
    if (const int learns = proc.learnCount(); learns != seenLearns)
    {
        seenLearns = learns;
        const int param = proc.lastLearnedParam();
        if (showMessage && juce::isPositiveAndBelow (param, sol::kNumParams))
            showMessage ("MIDI controller " + juce::String (proc.lastLearnedController()) + " now moves " + toJuce (sol::paramInfo (param).name));
    }

    listeners.call ([] (Listener& l) { l.tick(); });
    if (++ticks % 30 == 0)
        proc.engine().collectGarbage();
}

void UiContext::beginGesture (int paramId)  { proc.param (paramId).beginChangeGesture(); }
void UiContext::endGesture (int paramId)    { proc.param (paramId).endChangeGesture(); }

void UiContext::setParam (int paramId, float realValue)
{
    auto& p = proc.param (paramId);
    p.setValueNotifyingHost (p.convertTo0to1 (realValue));
}

void UiContext::undo()
{
    const juce::String what = proc.undoName();
    if (proc.undo() && showMessage)
        showMessage ("Undo: " + what);
}

void UiContext::redo()
{
    const juce::String what = proc.redoName();
    if (proc.redo() && showMessage)
        showMessage ("Redo: " + what);
}

void UiContext::setMatrix (const sol::ModMatrix& m)
{
    cached.matrix = m;
    proc.setModMatrix (m);
    listeners.call ([] (Listener& l) { l.patchChanged(); });
}

bool UiContext::connect (int source, int dest)
{
    if (source <= sol::ModSrc::None || source >= sol::ModSrc::Count || dest < 0 || dest >= sol::kNumParams
         || ! sol::paramInfo (dest).isModulatable())
        return false;

    sol::ModMatrix m = cached.matrix;
    if (m.find (source, dest) >= 0)
        return false;

    const bool bipolar = sol::modSourceIsBipolar (source);
    if (m.add (source, dest, bipolar ? 0.25f : 0.35f, bipolar) < 0)
    {
        if (showMessage) showMessage ("The modulation matrix is full");
        return false;
    }
    setMatrix (m);
    return true;
}

void UiContext::setAmount (int source, int dest, float amount)
{
    sol::ModMatrix m = cached.matrix;
    const int i = m.find (source, dest);
    if (i < 0) return;
    m.c[i].amount = juce::jlimit (-1.0f, 1.0f, amount);
    setMatrix (m);
}

void UiContext::setBipolar (int source, int dest, bool bipolar)
{
    sol::ModMatrix m = cached.matrix;
    const int i = m.find (source, dest);
    if (i < 0) return;
    m.c[i].bipolar = bipolar;
    setMatrix (m);
}

void UiContext::setVia (int source, int dest, int via)
{
    sol::ModMatrix m = cached.matrix;
    const int i = m.find (source, dest);
    if (i < 0) return;
    m.c[i].via = (int16_t) juce::jlimit (0, sol::ModSrc::Count - 1, via);
    setMatrix (m);
}

void UiContext::disconnect (int source, int dest)
{
    sol::ModMatrix m = cached.matrix;
    const int i = m.find (source, dest);
    if (i < 0) return;
    m.remove (i);
    setMatrix (m);
}

// =============================================================================================
ParamControl::ParamControl (UiContext& c, int paramId, juce::String labelOverride)
    : ctx (c),
      id (paramId),
      info (sol::paramInfo (paramId)),
      param (c.proc.param (paramId)),
      label (labelOverride.isNotEmpty() ? labelOverride : toJuce (info.label)),
      attachment (param, [this] (float v)
                  {
                      current = v;
                      valueChanged();
                      repaint();
                      if (onValueChange) onValueChange();
                  })
{
    current = c.proc.value (paramId);
    attachment.sendInitialUpdate();
    ctx.addListener (this);
}

ParamControl::~ParamControl()
{
    ctx.removeListener (this);
    closing = true;
    entry.reset();
}

void ParamControl::setValueNow (float realValue)
{
    attachment.setValueAsCompleteGesture (juce::jlimit (info.min, info.max, realValue));
}

void ParamControl::beginEdit()
{
    if (! editing)
    {
        editing = true;
        attachment.beginGesture();
    }
}

void ParamControl::setNormDuringEdit (float norm01)
{
    if (editing)
        attachment.setValueAsPartOfGesture (info.toValue (norm01));
}

void ParamControl::endEdit()
{
    if (editing)
    {
        attachment.endGesture();
        editing = false;
    }
}

void ParamControl::tick()
{
    const bool now = ctx.proc.learningParam() == id;
    if (now != learning)
    {
        learning = now;
        repaint();
    }
}

void ParamControl::paintOverChildren (juce::Graphics& g)
{
    if (! learning)
        return;
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (col::learn.withAlpha (0.13f));
    g.fillRoundedRectangle (b, 5.0f);
    g.setColour (col::learn);
    g.drawRoundedRectangle (b, 5.0f, 1.4f);
}

juce::String ParamControl::describe() const
{
    const int controller = ControllerMap::shared().controllerFor (id);
    return toJuce (info.name) + (controller >= 0 ? juce::String::fromUTF8 ("   \xc2\xb7   MIDI controller ") + juce::String (controller) : juce::String());
}

void ParamControl::addBasicMenuItems (juce::PopupMenu& m)
{
    juce::Component::SafePointer<ParamControl> self (this);
    m.addSectionHeader (toJuce (info.name));
    m.addItem ("Reset to " + toJuce (info.format (info.def)), [self] { if (self != nullptr) self->resetToDefault(); });
    if (info.type == sol::PType::Float || info.type == sol::PType::Int)
        m.addItem ("Enter value...", [self] { if (self != nullptr) self->startTextEntry(); });

    // a knob, fader or button on a MIDI controller for this parameter
    m.addSeparator();
    const int controller = ControllerMap::shared().controllerFor (id);
    if (ctx.proc.learningParam() == id)
        m.addItem ("Stop learning", [self] { if (self != nullptr) self->ctx.proc.learnController (-1); });
    else
        m.addItem (controller >= 0 ? "Learn a different MIDI controller" : "Learn MIDI controller", [self]
        {
            if (self == nullptr) return;
            self->ctx.proc.learnController (self->id);
            if (self->ctx.showMessage)
                self->ctx.showMessage ("Move a knob or fader on your MIDI controller");
        });
    if (controller >= 0)
        m.addItem ("Forget MIDI controller " + juce::String (controller), [self, controller]
        {
            if (self == nullptr) return;
            ControllerMap::shared().forget (self->id);
            if (self->ctx.showMessage)
                self->ctx.showMessage ("MIDI controller " + juce::String (controller) + " no longer moves " + toJuce (self->info.name));
        });

    // the host's own entries for this parameter (automation, controller assignment ...), where it offers any
    if (auto* editor = findParentComponentOfClass<juce::AudioProcessorEditor>())
        if (auto* host = editor->getHostContext())
            if (auto hostMenu = host->getContextMenuForParameter (&param))
            {
                const auto sub = hostMenu->getEquivalentPopupMenu();
                if (sub.getNumItems() > 0)
                {
                    m.addSeparator();
                    m.addSubMenu ("Host", sub);
                }
            }
}

void ParamControl::startTextEntry()
{
    auto* root = uiRoot (this);
    if (root == nullptr || entry != nullptr)
        return;

    closing = false;
    entry = std::make_unique<juce::TextEditor>();
    entry->setFont (uiFont (12.5f));
    entry->setJustification (juce::Justification::centred);
    entry->setIndents (2, 2);
    entry->setText (valueText(), false);
    entry->setSelectAllWhenFocused (true);

    const auto place = root->getLocalArea (this, getLocalBounds());
    entry->setBounds (juce::Rectangle<int> (juce::jmax (78, place.getWidth()), 22).withCentre ({ place.getCentreX(), place.getBottom() - 8 })
                          .constrainedWithin (root->getLocalBounds()));
    root->addAndMakeVisible (*entry);
    entry->grabKeyboardFocus();

    entry->onReturnKey = [this]
    {
        float v = current;
        if (info.parse (entry->getText().toStdString(), v))
            setValueNow (v);
        closeTextEntry();
    };
    entry->onEscapeKey = [this] { closeTextEntry(); };
    entry->onFocusLost = [this] { closeTextEntry(); };
}

void ParamControl::closeTextEntry()
{
    if (closing || entry == nullptr)
        return;
    closing = true;
    entry->setVisible (false);
    juce::Component::SafePointer<ParamControl> self (this);
    juce::MessageManager::callAsync ([self]
    {
        if (self != nullptr)
        {
            self->entry.reset();
            self->closing = false;
        }
    });
}

// =============================================================================================
Knob::Knob (UiContext& c, int paramId, juce::String labelText, float knobDiameter)
    : ParamControl (c, paramId, std::move (labelText)),
      diameter (knobDiameter),
      bipolarParam (info.min < 0.0f && info.max > 0.0f)
{
    patchChanged();
}

juce::Point<float> Knob::centre() const
{
    return { (float) getWidth() * 0.5f, 6.0f + diameter * 0.5f };
}

juce::Point<float> Knob::handleCentre (int index) const
{
    const int count = juce::jmin (4, (int) routes.size());
    const auto c = centre();
    return { c.x + ((float) index - (float) (count - 1) * 0.5f) * 9.0f, c.y + diameter * 0.5f - 1.5f };
}

int Knob::handleAt (juce::Point<float> p) const
{
    const int count = juce::jmin (4, (int) routes.size());
    for (int i = 0; i < count; ++i)
        if (p.getDistanceFrom (handleCentre (i)) <= 5.0f)
            return i;
    return -1;
}

juce::String Knob::getTooltip()
{
    if (hoverHandle >= 0 && hoverHandle < (int) routes.size())
    {
        const auto& r = routes[(size_t) hoverHandle];
        return juce::String (sol::modSourceName (r.source)) + " to " + toJuce (info.name) + ": " + amountText (r.amount)
             + "  (drag to change, double-click to remove)";
    }
    return describe();
}

void Knob::patchChanged()
{
    std::vector<Route> found;
    const auto& m = ctx.patch().matrix;
    for (int i = 0; i < m.count; ++i)
        if (m.c[i].dest == id && m.c[i].source > sol::ModSrc::None)
            found.push_back ({ m.c[i].source, m.c[i].via, m.c[i].amount, m.c[i].bipolar });

    bool same = found.size() == routes.size();
    for (size_t i = 0; same && i < found.size(); ++i)
        same = found[i].source == routes[i].source && found[i].via == routes[i].via
            && juce::exactlyEqual (found[i].amount, routes[i].amount) && found[i].bipolar == routes[i].bipolar;

    if (! same)
    {
        routes = std::move (found);
        if (hoverHandle >= (int) routes.size()) hoverHandle = -1;
        repaint();
    }
}

void Knob::tick()
{
    ParamControl::tick();

    const bool hint = ctx.draggedSource != 0 && info.isModulatable();
    if (hint != dropHint)
    {
        dropHint = hint;
        if (! hint) dropHover = false;
        repaint();
    }

    if (routes.empty())
    {
        if (liveNorm >= 0.0f) { liveNorm = -1.0f; repaint(); }
        return;
    }

    const float v = ctx.display().modNorm[id].load (std::memory_order_relaxed);
    if (std::abs (v - liveNorm) > 0.003f)
    {
        liveNorm = v;
        repaint();
    }
}

void Knob::paint (juce::Graphics& g)
{
    const auto c = centre();
    const float r = diameter * 0.5f, arcR = r - 1.5f;
    const float n = norm();
    const juce::PathStrokeType stroke (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    juce::Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, kArcStart, kArcEnd, true);
    g.setColour (col::control);
    g.strokePath (track, stroke);

    const float from = bipolarParam ? arcAngle (info.toNorm (0.0f)) : kArcStart, to = arcAngle (n);
    if (std::abs (to - from) > 0.012f)
    {
        juce::Path v;
        v.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::jmin (from, to), juce::jmax (from, to), true);
        g.setColour (colour);
        g.strokePath (v, stroke);
    }

    const float capR = r - 5.5f;
    g.setColour (hover || dragging ? col::controlHi : col::cap);
    g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
    const float sn = std::sin (to), cs = -std::cos (to);
    g.setColour (col::text);
    g.drawLine (c.x + sn * capR * 0.3f, c.y + cs * capR * 0.3f, c.x + sn * (capR - 1.5f), c.y + cs * (capR - 1.5f), 1.7f);

    // modulation: one arc per route, from the knob's setting to as far as the route can push it
    for (size_t i = 0; i < routes.size(); ++i)
    {
        const auto& rt = routes[i];
        const float lo = rt.bipolar ? n - std::abs (rt.amount) : juce::jmin (n, n + rt.amount);
        const float hi = rt.bipolar ? n + std::abs (rt.amount) : juce::jmax (n, n + rt.amount);
        const float aLo = arcAngle (lo), aHi = arcAngle (hi);
        if (aHi - aLo < 0.01f) continue;
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r + 2.5f, r + 2.5f, 0.0f, aLo, aHi, true);
        const bool emphasised = (int) i == hoverHandle || rt.source == dragSource;
        g.setColour (modColour (rt.source).withAlpha (emphasised ? 1.0f : 0.8f));
        g.strokePath (arc, juce::PathStrokeType (emphasised ? 2.4f : 1.8f));
    }

    if (liveNorm >= 0.0f && ! routes.empty())
    {
        const float a = arcAngle (liveNorm);
        g.setColour (juce::Colours::white);
        g.fillEllipse (c.x + std::sin (a) * arcR - 2.2f, c.y - std::cos (a) * arcR - 2.2f, 4.4f, 4.4f);
    }

    if (dropHover || dropHint)
    {
        g.setColour (modColour (ctx.draggedSource).withAlpha (dropHover ? 0.95f : 0.3f));
        g.drawEllipse (c.x - r - 4.5f, c.y - r - 4.5f, diameter + 9.0f, diameter + 9.0f, dropHover ? 1.8f : 1.0f);
    }

    const int handles = juce::jmin (4, (int) routes.size());
    for (int i = 0; i < handles; ++i)
    {
        const auto p = handleCentre (i);
        const float hr = (i == hoverHandle || routes[(size_t) i].source == dragSource) ? 4.2f : 3.1f;
        g.setColour (col::panel);
        g.fillEllipse (p.x - hr - 1.0f, p.y - hr - 1.0f, hr * 2.0f + 2.0f, hr * 2.0f + 2.0f);
        g.setColour (modColour (routes[(size_t) i].source));
        g.fillEllipse (p.x - hr, p.y - hr, hr * 2.0f, hr * 2.0f);
    }

    if (showLabel)
    {
        const auto area = getLocalBounds().toFloat().withTop (c.y + r + 3.0f);
        int shown = dragSource != 0 ? -1 : hoverHandle;
        if (dragSource != 0)
            for (size_t i = 0; i < routes.size(); ++i)
                if (routes[i].source == dragSource) shown = (int) i;

        if (shown >= 0 && shown < (int) routes.size())
            drawFitted (g, amountText (routes[(size_t) shown].amount), area, modColour (routes[(size_t) shown].source), 10.5f, Weight::SemiBold);
        else if (hover || dragging)
            drawFitted (g, valueText(), area, col::text, 10.5f, Weight::Medium);
        else
            drawText (g, label, area, col::textDim, kLabelSize, Weight::Medium, juce::Justification::centred, kLabelTracking);
    }
}

void Knob::mouseEnter (const juce::MouseEvent&)   { hover = true; repaint(); }

void Knob::mouseExit (const juce::MouseEvent&)
{
    hover = false;
    hoverHandle = -1;
    repaint();
}

void Knob::mouseMove (const juce::MouseEvent& e)
{
    const int h = handleAt (e.position);
    if (h != hoverHandle)
    {
        hoverHandle = h;
        repaint();
    }
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showMenu();
        return;
    }

    lastY = e.position.y;
    const int h = handleAt (e.position);
    if (h >= 0)
    {
        dragSource = routes[(size_t) h].source;
        handleAmount = routes[(size_t) h].amount;
        return;
    }

    if (e.mods.isCommandDown())
    {
        resetToDefault();
        return;
    }

    if (e.mods.isAltDown())
    {
        startTextEntry();
        return;
    }

    beginEdit();
    dragNorm = norm();
    dragging = true;
    repaint();
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    const float dy = lastY - e.position.y;
    lastY = e.position.y;
    const float scale = e.mods.isShiftDown() ? 0.0006f : 0.0055f;

    if (dragSource != 0)
    {
        handleAmount = juce::jlimit (-1.0f, 1.0f, handleAmount + dy * scale * 1.5f);
        ctx.setAmount (dragSource, id, std::round (handleAmount * 200.0f) / 200.0f);
        return;
    }

    if (dragging)
    {
        dragNorm = juce::jlimit (0.0f, 1.0f, dragNorm + dy * scale);
        setNormDuringEdit (dragNorm);
    }
}

void Knob::mouseUp (const juce::MouseEvent&)
{
    if (dragging)
        endEdit();
    dragging = false;
    dragSource = 0;
    repaint();
}

void Knob::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    const int h = handleAt (e.position);
    if (h >= 0)
        ctx.disconnect (routes[(size_t) h].source, id);
    else
        resetToDefault();
}

void Knob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (dragging || std::abs (wheel.deltaY) < 1.0e-4f)
        return;
    const float step = wheel.deltaY * (wheel.isReversed ? -1.0f : 1.0f) * (e.mods.isShiftDown() ? 0.02f : 0.12f);
    setValueNow (info.toValue (juce::jlimit (0.0f, 1.0f, norm() + step)));
}

bool Knob::isInterestedInDragSource (const SourceDetails& d)
{
    return info.isModulatable() && ModChip::sourceFromDescription (d.description) != 0;
}

void Knob::itemDragEnter (const SourceDetails&)   { dropHover = true; repaint(); }
void Knob::itemDragExit (const SourceDetails&)    { dropHover = false; repaint(); }

void Knob::itemDropped (const SourceDetails& d)
{
    dropHover = false;
    const int source = ModChip::sourceFromDescription (d.description);
    if (source != 0 && ! ctx.connect (source, id) && ctx.showMessage)
        ctx.showMessage (juce::String (sol::modSourceName (source)) + " already modulates " + toJuce (info.name));
    repaint();
}

void Knob::showMenu()
{
    juce::PopupMenu m;
    addBasicMenuItems (m);
    juce::Component::SafePointer<Knob> self (this);
    const int dest = id;

    if (info.isModulatable())
    {
        m.addSeparator();
        juce::PopupMenu add;
        for (int s = 1; s < sol::ModSrc::Count; ++s)
        {
            bool exists = false;
            for (const auto& rt : routes) exists = exists || rt.source == s;
            add.addItem (sol::modSourceName (s), ! exists, false, [self, s, dest] { if (self != nullptr) self->ctx.connect (s, dest); });
            if (s == sol::ModSrc::Env4 || s == sol::ModSrc::Lfo4 || s == sol::ModSrc::Macro4) add.addSeparator();
        }
        m.addSubMenu ("Add modulation", add);

        for (const auto& rt : routes)
        {
            const int s = rt.source;
            const bool bipolar = rt.bipolar;
            juce::PopupMenu sub, via;
            sub.addItem ("Bipolar", true, bipolar, [self, s, dest, bipolar] { if (self != nullptr) self->ctx.setBipolar (s, dest, ! bipolar); });
            via.addItem ("Nothing", true, rt.via == sol::ModSrc::None, [self, s, dest] { if (self != nullptr) self->ctx.setVia (s, dest, 0); });
            via.addSeparator();
            for (int v = 1; v < sol::ModSrc::Count; ++v)
                if (v != s)
                    via.addItem (sol::modSourceName (v), true, rt.via == v, [self, s, dest, v] { if (self != nullptr) self->ctx.setVia (s, dest, v); });
            sub.addSubMenu ("Scaled by", via);
            sub.addItem ("Remove", [self, s, dest] { if (self != nullptr) self->ctx.disconnect (s, dest); });
            m.addSubMenu (juce::String (sol::modSourceName (s)) + "   " + amountText (rt.amount), sub);
        }
    }

    m.showMenuAsync (menuOptions (this));
}

// =============================================================================================
NumBox::NumBox (UiContext& c, int paramId, juce::String labelText)
    : ParamControl (c, paramId, std::move (labelText))
{
}

void NumBox::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float w = juce::jmin (b.getWidth() - 6.0f, 48.0f);
    const juce::Rectangle<float> box (b.getCentreX() - w * 0.5f, kBoxTop, w, kBoxHeight);
    g.setColour (hover || dragging ? col::controlHi : col::control);
    g.fillRoundedRectangle (box, 4.0f);
    drawFitted (g, valueText(), box.reduced (3.0f, 0.0f), col::text, 11.5f, Weight::Medium);
    drawText (g, label, b.withTop (kLabelTop), col::textDim, kLabelSize, Weight::Medium, juce::Justification::centred, kLabelTracking);
}

void NumBox::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        addBasicMenuItems (m);
        m.showMenuAsync (menuOptions (this));
        return;
    }
    if (e.mods.isCommandDown())
    {
        resetToDefault();
        return;
    }
    if (e.mods.isAltDown())
    {
        startTextEntry();
        return;
    }
    startValue = current;
    dragging = true;
    beginEdit();
    repaint();
}

void NumBox::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;
    const float steps = std::round ((float) -e.getDistanceFromDragStartY() / 7.0f);
    setNormDuringEdit (info.toNorm (juce::jlimit (info.min, info.max, startValue + steps)));
}

void NumBox::mouseUp (const juce::MouseEvent&)
{
    if (dragging)
        endEdit();
    dragging = false;
    repaint();
}

void NumBox::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        resetToDefault();
}

void NumBox::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    wheelAccum += wheel.deltaY * (wheel.isReversed ? -1.0f : 1.0f) * 8.0f;
    const int steps = (int) wheelAccum;
    if (steps != 0)
    {
        wheelAccum -= (float) steps;
        setValueNow (juce::jlimit (info.min, info.max, current + (float) steps));
    }
}

// =============================================================================================
ChoiceBox::ChoiceBox (UiContext& c, int paramId, juce::String labelText)
    : ParamControl (c, paramId, std::move (labelText))
{
}

void ChoiceBox::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto box = compact ? b.withSizeKeepingCentre (b.getWidth(), juce::jmin (b.getHeight(), kBoxHeight))
                             : juce::Rectangle<float> (3.0f, kBoxTop, b.getWidth() - 6.0f, kBoxHeight);
    g.setColour (hover ? col::controlHi : col::control);
    g.fillRoundedRectangle (box, 4.0f);

    if (box.getWidth() >= 64.0f)
    {
        drawFitted (g, valueText(), box.withTrimmedLeft (8.0f).withTrimmedRight (18.0f), col::text, 11.5f, Weight::Medium,
                    juce::Justification::centredLeft);
        icon::chevron (g, juce::Rectangle<float> (box.getRight() - 16.0f, box.getCentreY() - 4.0f, 8.0f, 8.0f), 3, col::textDim, 1.3f);
    }
    else
        drawFitted (g, valueText(), box.reduced (3.0f, 0.0f), col::text, 11.0f, Weight::Medium);

    if (! compact)
        drawText (g, label, b.withTop (kLabelTop), col::textDim, kLabelSize, Weight::Medium, juce::Justification::centred, kLabelTracking);
}

void ChoiceBox::mouseDown (const juce::MouseEvent& e)
{
    juce::PopupMenu m;
    if (e.mods.isPopupMenu())
    {
        addBasicMenuItems (m);
        m.showMenuAsync (menuOptions (this));
        return;
    }

    const int selected = juce::roundToInt (current);
    for (int i = 0; i < (int) info.choices.size(); ++i)
        m.addItem (i + 1, toJuce (info.choices[(size_t) i]), true, i == selected);

    juce::Component::SafePointer<ChoiceBox> self (this);
    m.showMenuAsync (menuOptions (this).withMinimumWidth (getWidth()),
                     [self] (int result) { if (self != nullptr && result > 0) self->setValueNow ((float) (result - 1)); });
}

void ChoiceBox::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    wheelAccum += wheel.deltaY * (wheel.isReversed ? -1.0f : 1.0f) * 6.0f;
    const int steps = (int) wheelAccum;
    if (steps != 0)
    {
        wheelAccum -= (float) steps;
        setValueNow (juce::jlimit (info.min, info.max, current - (float) steps));
    }
}

// =============================================================================================
Toggle::Toggle (UiContext& c, int paramId, juce::String text, Style s)
    : ParamControl (c, paramId, std::move (text)), style (s)
{
}

void Toggle::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const bool on = isOn();

    if (style == Style::Power)
    {
        icon::power (g, b.withSizeKeepingCentre (15.0f, 15.0f), on ? colour : (hover ? col::textDim : col::textFaint));
        return;
    }

    const float w = juce::jmin (b.getWidth() - 6.0f, 64.0f);
    const auto box = b.getHeight() >= 46.0f ? juce::Rectangle<float> (b.getCentreX() - w * 0.5f, kBoxTop, w, kBoxHeight)
                                            : b.withSizeKeepingCentre (b.getWidth(), juce::jmin (b.getHeight(), kBoxHeight));
    g.setColour (on ? colour.withAlpha (0.22f) : (hover ? col::controlHi : col::control));
    g.fillRoundedRectangle (box, 4.0f);
    if (on)
    {
        g.setColour (colour.withAlpha (0.7f));
        g.drawRoundedRectangle (box.reduced (0.5f), 4.0f, 1.0f);
    }
    drawText (g, label, box.reduced (2.0f, 0.0f), on ? colour.brighter (0.25f) : col::textDim, kLabelSize, Weight::SemiBold,
              juce::Justification::centred, kLabelTracking);
}

void Toggle::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        addBasicMenuItems (m);
        m.showMenuAsync (menuOptions (this));
        return;
    }
    setValueNow (isOn() ? 0.0f : 1.0f);
}

// =============================================================================================
Segmented::Segmented (juce::StringArray names) : options (std::move (names))
{
}

void Segmented::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const int n = juce::jmax (1, options.size());
    const float w = b.getWidth() / (float) n;

    if (! underline)
    {
        g.setColour (col::control.withAlpha (0.55f));
        g.fillRoundedRectangle (b, 4.0f);
    }

    for (int i = 0; i < options.size(); ++i)
    {
        const juce::Rectangle<float> seg (b.getX() + w * (float) i, b.getY(), w, b.getHeight());
        const bool on = i == selected;
        if (underline)
        {
            drawText (g, options[i], seg, on ? col::text : (i == hoverIndex ? col::text.withAlpha (0.8f) : col::textDim), 12.0f,
                      Weight::SemiBold, juce::Justification::centred, 0.1f);
            if (on)
            {
                g.setColour (colour);
                g.fillRoundedRectangle (seg.getCentreX() - 14.0f, seg.getBottom() - 3.0f, 28.0f, 2.5f, 1.2f);
            }
        }
        else
        {
            if (on)
            {
                g.setColour (col::controlHi);
                g.fillRoundedRectangle (seg.reduced (1.5f), 3.0f);
            }
            drawText (g, options[i], seg, on ? col::text : (i == hoverIndex ? col::text.withAlpha (0.8f) : col::textDim), 10.0f,
                      Weight::SemiBold, juce::Justification::centred, 0.05f);
        }
    }
}

void Segmented::mouseMove (const juce::MouseEvent& e)
{
    const int i = juce::jlimit (0, juce::jmax (0, options.size() - 1), (int) (e.position.x / juce::jmax (1.0f, (float) getWidth()) * (float) options.size()));
    if (i != hoverIndex)
    {
        hoverIndex = i;
        repaint();
    }
}

void Segmented::mouseDown (const juce::MouseEvent& e)
{
    if (options.isEmpty())
        return;
    const int i = juce::jlimit (0, options.size() - 1, (int) (e.position.x / juce::jmax (1.0f, (float) getWidth()) * (float) options.size()));
    setSelected (i);
    if (onSelect) onSelect (i);
}

ChoiceTabs::ChoiceTabs (UiContext& c, int paramId, juce::StringArray shortNames)
    : ParamControl (c, paramId), tabs (std::move (shortNames))
{
    addAndMakeVisible (tabs);
    tabs.setSelected (juce::roundToInt (current));
    tabs.onSelect = [this] (int i) { setValueNow ((float) i); };
}

// =============================================================================================
FlatButton::FlatButton (const juce::String& text) : juce::Button (text)
{
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);
}

void FlatButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat();
    if (lit)
    {
        g.setColour (litColour.withAlpha (0.2f));
        g.fillRoundedRectangle (b, 4.0f);
    }
    else if (filled)
    {
        g.setColour (down ? col::controlHi.brighter (0.1f) : (highlighted ? col::controlHi : col::control));
        g.fillRoundedRectangle (b, 4.0f);
    }
    else if (highlighted)
    {
        g.setColour (col::control.withAlpha (0.7f));
        g.fillRoundedRectangle (b, 4.0f);
    }

    const juce::Colour c = ! isEnabled() ? col::textFaint : (lit ? litColour.brighter (0.2f) : (highlighted ? col::text : col::textDim));
    if (drawIcon)
        drawIcon (g, b, c);
    else
        drawText (g, getButtonText(), b.reduced (6.0f, 0.0f), c, textHeight, weight, justification);
}

// =============================================================================================
ModChip::ModChip (UiContext& c, int modSource, juce::String chipText)
    : source (modSource), ctx (c), text (chipText.isNotEmpty() ? chipText : modShortName (modSource))
{
    setTooltip ("Drag onto a knob to modulate it with " + juce::String (sol::modSourceName (modSource)));
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

int ModChip::sourceFromDescription (const juce::var& description)
{
    const juce::String s = description.toString();
    if (! s.startsWith ("mod:"))
        return 0;
    const int source = s.substring (4).getIntValue();
    return source > sol::ModSrc::None && source < sol::ModSrc::Count ? source : 0;
}

float ModChip::idealWidth() const
{
    return juce::GlyphArrangement::getStringWidth (uiFont (9.5f, Weight::SemiBold, 0.05f), text) + 25.0f;
}

void ModChip::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const juce::Colour c = modColour (source);

    if (tabLook)
    {
        if (selected)
        {
            g.setColour (col::control);
            g.fillRoundedRectangle (b.reduced (0.0f, 2.0f), 4.0f);
        }
        const float tw = juce::GlyphArrangement::getStringWidth (uiFont (10.5f, Weight::SemiBold, 0.06f), text);
        const float x = b.getCentreX() - (tw + 10.0f) * 0.5f;
        g.setColour (c.withAlpha (selected || hover ? 1.0f : 0.6f));
        g.fillEllipse (x, b.getCentreY() - 2.5f, 5.0f, 5.0f);
        drawText (g, text, juce::Rectangle<float> (x + 10.0f, b.getY(), tw + 4.0f, b.getHeight()),
                  selected ? col::text : (hover ? col::text.withAlpha (0.85f) : col::textDim), 10.5f, Weight::SemiBold,
                  juce::Justification::centredLeft, 0.06f);
        return;
    }

    g.setColour (hover ? col::controlHi : col::control);
    g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
    g.setColour (c);
    g.fillEllipse (b.getX() + 7.0f, b.getCentreY() - 3.0f, 6.0f, 6.0f);
    drawText (g, text, b.withTrimmedLeft (17.0f).withTrimmedRight (5.0f), hover ? col::text : col::text.withAlpha (0.82f), 9.5f,
              Weight::SemiBold, juce::Justification::centredLeft, 0.05f);
}

void ModChip::mouseDown (const juce::MouseEvent&)
{
    dragStarted = false;
}

void ModChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || e.getDistanceFromDragStart() < 4)
        return;

    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        dragStarted = true;
        ctx.draggedSource = source;
        container->startDragging ("mod:" + juce::String (source), this,
                                  juce::ScaledImage (createComponentSnapshot (getLocalBounds(), true, 2.0f), 2.0), false, nullptr, &e.source);
    }
}

void ModChip::mouseUp (const juce::MouseEvent&)
{
    ctx.draggedSource = 0;
    if (! dragStarted && onClick)
        onClick();
    dragStarted = false;
}

// =============================================================================================
Panel::Panel (UiContext& c, juce::String panelTitle, int powerParam)
    : ctx (c), title (std::move (panelTitle))
{
    if (powerParam >= 0)
    {
        power = std::make_unique<Toggle> (c, powerParam, juce::String(), Toggle::Style::Power);
        power->onValueChange = [this] { repaint(); };
        addAndMakeVisible (*power);
    }
}

int Panel::titleRight() const
{
    const float w = juce::GlyphArrangement::getStringWidth (uiFont (11.0f, Weight::SemiBold, 0.1f), title);
    return (power != nullptr ? 30 : 12) + juce::roundToInt (w) + 10;
}

void Panel::resized()
{
    if (power != nullptr)
        power->setBounds (7, 4, 20, 18);
}

void Panel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (col::panel);
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (col::panelEdge);
    g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, 1.0f);

    const bool on = power == nullptr || power->isOn();
    drawText (g, title, juce::Rectangle<float> (power != nullptr ? 30.0f : 12.0f, 0.0f, 220.0f, (float) kTitleHeight),
              on ? col::text : col::textDim, 11.0f, Weight::SemiBold, juce::Justification::centredLeft, 0.1f);
}

void Panel::paintOverChildren (juce::Graphics& g)
{
    if (power != nullptr && ! power->isOn())
    {
        g.setColour (col::panel.withAlpha (0.6f));
        g.fillRoundedRectangle (body().toFloat().reduced (1.0f), 5.0f);
    }
}

juce::Rectangle<int> Panel::cell (juce::Rectangle<int> row, int index, int count, int span)
{
    const float w = (float) row.getWidth() / (float) juce::jmax (1, count);
    const int x0 = row.getX() + juce::roundToInt (w * (float) index);
    const int x1 = row.getX() + juce::roundToInt (w * (float) (index + span));
    return { x0, row.getY(), x1 - x0, row.getHeight() };
}

} // namespace soliton
