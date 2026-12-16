#include "SynthPanels.h"

#include "Plugin/Library.h"

namespace soliton
{

namespace
{
    enum : int { kWave = 1, kSample = 2, kGrain = 4 };

    constexpr const char* kAudioFiles = "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3";

    // "factory:Saw" -> "Saw", "file:/Users/me/Pad C3.wav" -> "Pad C3"
    juce::String referenceName (const juce::String& reference)
    {
        if (reference.startsWith ("file:"))
        {
            const juce::String path = reference.substring (5);
            return juce::File::isAbsolutePath (path) ? juce::File (path).getFileNameWithoutExtension() : path;
        }
        return reference.fromFirstOccurrenceOf (":", false, false);
    }

    void addSubMenu (juce::PopupMenu& menu, const juce::String& name, const juce::PopupMenu& sub, bool ticked)
    {
        juce::PopupMenu::Item item (name);
        item.subMenu = std::make_unique<juce::PopupMenu> (sub);
        item.isTicked = ticked;
        menu.addItem (std::move (item));
    }

    juce::File& lastBrowsedFolder()
    {
        static juce::File folder = juce::File::getSpecialLocation (juce::File::userMusicDirectory);
        return folder;
    }

    // A chip that can also be renamed.
    struct MacroChip : ModChip
    {
        using ModChip::ModChip;
        std::function<void()> onDoubleClick;
        void mouseDoubleClick (const juce::MouseEvent&) override   { if (onDoubleClick) onDoubleClick(); }
    };

    sol::LfoShape stairs (int count, bool up)
    {
        float levels[16];
        count = juce::jlimit (2, 16, count);
        for (int i = 0; i < count; ++i)
            levels[i] = (float) (up ? i : count - 1 - i) / (float) (count - 1);
        return sol::LfoShape::steps (count, levels);
    }

    sol::LfoShape randomSteps (int count)
    {
        float levels[16];
        count = juce::jlimit (2, 16, count);
        auto& random = juce::Random::getSystemRandom();
        for (int i = 0; i < count; ++i)
            levels[i] = std::round (random.nextFloat() * 8.0f) / 8.0f;
        return sol::LfoShape::steps (count, levels);
    }

    sol::LfoShape gate (int count)
    {
        // short notes with a quick fade, for rhythmic chopping
        sol::LfoShape s;
        count = juce::jlimit (1, 8, count);
        for (int i = 0; i < count; ++i)
        {
            const float a = (float) i / (float) count, w = 1.0f / (float) count;
            s.add (a, 1.0f);
            s.add (a + w * 0.55f, 1.0f, -0.3f);
            s.add (a + w * 0.75f, 0.0f);
            if (i == count - 1) s.add (1.0f, 0.0f);
        }
        return s;
    }

    sol::LfoShape pump()
    {
        // the side-chain shape: ducked on the beat, back up before the next one
        sol::LfoShape s;
        s.add (0.0f, 0.0f, -0.42f);
        s.add (0.62f, 1.0f);
        s.add (1.0f, 1.0f);
        return s;
    }
}

// =============================================================================================
GridPanel::GridPanel (UiContext& c, juce::String panelTitle, int powerParam)
    : Panel (c, std::move (panelTitle), powerParam)
{
}

void GridPanel::setGrid (int left, int top, int slotWidth, int slotHeight, int rowStep)
{
    gridX = left;
    gridY = top;
    slotW = slotWidth;
    slotH = slotHeight;
    rowH = rowStep > 0 ? rowStep : slotHeight;
    resized();
}

void GridPanel::resized()
{
    Panel::resized();
    for (auto& item : items)
        item.comp->setBounds (gridX + item.column * slotW, gridY + item.row * rowH, item.span * slotW, slotH);
}

void GridPanel::showModes (int mask)
{
    for (auto& item : items)
        item.comp->setVisible (item.tag < 0 || (item.tag & mask) != 0);
}

// =============================================================================================
OscPanel::OscPanel (UiContext& c, int oscIndex)
    : GridPanel (c, "OSC " + juce::String::charToString ((juce::juce_wchar) ('A' + oscIndex)), sol::oscParam (oscIndex, sol::OscP::On)),
      osc (oscIndex),
      type (c, sol::oscParam (oscIndex, sol::OscP::Type), { "WAVE", "SAMPLE", "GRAIN" }),
      display (c, oscIndex)
{
    using namespace sol;
    const auto id = [this] (int p) { return oscParam (osc, p); };
    setGrid (8, 120, 50, 50, 51);

    // pitch, level and routing: the same for every kind of oscillator
    num (0, 0, id (OscP::Octave));
    num (0, 1, id (OscP::Semi));
    knob (0, 2, id (OscP::Fine));
    knob (0, 3, id (OscP::Coarse));
    knob (0, 4, id (OscP::Level));
    knob (0, 5, id (OscP::Pan));
    knob (0, 6, id (OscP::FilterBal));
    toggle (0, 7, id (OscP::KeyTrack), "KEY");

    num (2, 0, id (OscP::UniVoices));
    knob (2, 1, id (OscP::UniDetune));
    knob (2, 5, id (OscP::Xmod));
    choice (2, 6, 1, id (OscP::XmodMode), "MODE");
    choice (2, 7, 1, id (OscP::XmodSrc));

    // wavetable
    knob (1, 0, id (OscP::Pos), "", kWave);
    choice (1, 1, 2, id (OscP::WarpMode), "WARP MODE", kWave);
    knob (1, 3, id (OscP::Warp), "", kWave);
    knob (1, 4, id (OscP::Phase), "", kWave);
    knob (1, 5, id (OscP::PhaseRand), "", kWave);
    knob (2, 2, id (OscP::UniBlend), "", kWave | kSample);
    knob (2, 3, id (OscP::UniWidth), "", kWave | kSample);

    // sample
    knob (1, 0, id (OscP::Pos), "START", kSample);
    choice (1, 1, 2, id (OscP::SmpLoop), "", kSample);
    knob (1, 3, id (OscP::SmpLoopStart), "L START", kSample);
    knob (1, 4, id (OscP::SmpLoopEnd), "L END", kSample);
    knob (1, 5, id (OscP::SmpXfade), "", kSample);
    toggle (1, 6, id (OscP::SmpReverse), "", kSample);
    num (1, 7, id (OscP::SmpRoot), "", kSample);

    // granular
    knob (1, 0, id (OscP::Pos), "", kGrain);
    knob (1, 1, id (OscP::GrnSize), "", kGrain);
    knob (1, 2, id (OscP::GrnDensity), "", kGrain);
    knob (1, 3, id (OscP::GrnSpray), "", kGrain);
    knob (1, 4, id (OscP::GrnPitchRand), "", kGrain);
    knob (1, 5, id (OscP::GrnSpeed), "", kGrain);
    knob (1, 6, id (OscP::GrnShape), "", kGrain);
    knob (1, 7, id (OscP::GrnWidth), "", kGrain);
    knob (2, 2, id (OscP::GrnReverse), "", kGrain);
    num (2, 3, id (OscP::SmpRoot), "", kGrain);

    addAndMakeVisible (type);
    addAndMakeVisible (display);
    type.onValueChange = [this] { typeChanged(); };

    for (auto* b : { &previous, &next })
    {
        b->filled = false;
        addAndMakeVisible (*b);
    }
    previous.drawIcon = [] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour) { icon::chevron (g, a.withSizeKeepingCentre (9.0f, 9.0f), 0, colour); };
    next.drawIcon     = [] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour) { icon::chevron (g, a.withSizeKeepingCentre (9.0f, 9.0f), 1, colour); };
    previous.setTooltip ("Previous");
    next.setTooltip ("Next");
    previous.onClick = [this] { stepSource (-1); };
    next.onClick = [this] { stepSource (1); };

    source.drawIcon = [this] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour)
    {
        drawText (g, sourceName, a.withTrimmedLeft (8.0f).withTrimmedRight (18.0f),
                  sourceMissing ? col::warn : (source.isOver() ? colour : col::text.withAlpha (0.9f)), 11.5f, Weight::Medium,
                  juce::Justification::centredLeft);
        icon::chevron (g, juce::Rectangle<float> (a.getRight() - 15.0f, a.getCentreY() - 4.0f, 8.0f, 8.0f), 3, col::textDim, 1.3f);
    };
    source.onClick = [this] { showSourceMenu(); };
    addAndMakeVisible (source);

    edit.textHeight = 8.5f;
    edit.weight = Weight::SemiBold;
    edit.setTooltip ("Draw and reshape this wavetable");
    edit.onClick = [this] { if (ctx.openWavetableEditor) ctx.openWavetableEditor (osc, false); };
    addAndMakeVisible (edit);

    ctx.addListener (this);
    typeChanged();
}

OscPanel::~OscPanel()
{
    ctx.removeListener (this);
}

bool OscPanel::isWavetable() const
{
    return juce::roundToInt (type.value()) == sol::OscType::Wavetable;
}

void OscPanel::resized()
{
    GridPanel::resized();
    const int w = getWidth();
    const int tabsX = titleRight();
    type.setBounds (tabsX, 4, 132, 18);
    next.setBounds (w - 26, 4, 18, 18);
    previous.setBounds (w - 45, 4, 18, 18);
    source.setBounds (tabsX + 140, 3, w - 49 - (tabsX + 140), 20);
    display.setBounds (8, 28, w - 16, 88);
    edit.setBounds (13, 33, 36, 15);
}

void OscPanel::typeChanged()
{
    const int t = juce::jlimit (0, 2, juce::roundToInt (type.value()));
    showModes (1 << t);
    edit.setVisible (t == sol::OscType::Wavetable);
    patchChanged();
}

void OscPanel::patchChanged()
{
    const auto& src = ctx.patch().osc[osc];
    const bool wavetable = isWavetable();
    const juce::String name = referenceName (wavetable ? src.table : src.sample);
    const bool gone = ! wavetable && ctx.proc.missingSample (osc).isNotEmpty();

    if (name != sourceName || gone != sourceMissing)
    {
        sourceName = name;
        sourceMissing = gone;
        source.repaint();
    }
    source.setTooltip (gone ? "The file for this sample was not found: " + name
                            : (wavetable ? "Choose a wavetable" : "Choose a sample"));
}

void OscPanel::report (const juce::String& error)
{
    if (error.isNotEmpty() && ctx.showMessage)
        ctx.showMessage (error);
}

void OscPanel::loadTable (const juce::String& reference)    { report (ctx.proc.setOscTable (osc, reference)); }
void OscPanel::loadSample (const juce::String& reference)   { report (ctx.proc.setOscSample (osc, reference, true)); }

void OscPanel::importTableFile (const juce::File& file)
{
    // keep a copy in the user's wavetable folder, so it is in the menu next time
    const auto folder = Library::wavetableDir();
    if (! file.isAChildOf (folder) && folder.createDirectory().wasOk())
    {
        const auto copy = folder.getChildFile (file.getFileName());
        if (! copy.exists())
            file.copyFileTo (copy);
    }
    report (ctx.proc.importWavetable (osc, file));
}

void OscPanel::stepSource (int delta)
{
    const auto& src = ctx.patch().osc[osc];
    if (isWavetable())
    {
        const int n = sol::numFactoryTables();
        int i = src.table.startsWith ("factory:") ? sol::findFactoryTable (src.table.substring (8).toStdString()) : -1;
        i = i < 0 ? (delta > 0 ? 0 : n - 1) : (i + delta + n) % n;
        loadTable ("factory:" + juce::String (sol::factoryTableInfo (i).name));
    }
    else
    {
        const int n = sol::numFactorySamples();
        int i = src.sample.startsWith ("factory:") ? sol::findFactorySample (src.sample.substring (8).toStdString()) : -1;
        i = i < 0 ? (delta > 0 ? 0 : n - 1) : (i + delta + n) % n;
        loadSample ("factory:" + juce::String (sol::factorySampleInfo (i).name));
    }
}

void OscPanel::showSourceMenu()
{
    juce::PopupMenu m;
    juce::Component::SafePointer<OscPanel> self (this);
    const auto src = ctx.patch().osc[osc];
    const bool wavetable = isWavetable();

    // the built-in library, by category
    juce::StringArray categories;
    const int count = wavetable ? sol::numFactoryTables() : sol::numFactorySamples();
    const auto entryName = [wavetable] (int i) { return juce::String (wavetable ? sol::factoryTableInfo (i).name : sol::factorySampleInfo (i).name); };
    const auto entryCategory = [wavetable] (int i) { return juce::String (wavetable ? sol::factoryTableInfo (i).category : sol::factorySampleInfo (i).category); };
    for (int i = 0; i < count; ++i)
        categories.addIfNotAlreadyThere (entryCategory (i));

    const juce::String current = wavetable ? src.table : src.sample;
    for (const auto& category : categories)
    {
        juce::PopupMenu sub;
        bool holdsCurrent = false;
        for (int i = 0; i < count; ++i)
        {
            if (entryCategory (i) != category)
                continue;
            const juce::String reference = "factory:" + entryName (i);
            const bool ticked = reference == current;
            holdsCurrent = holdsCurrent || ticked;
            sub.addItem (entryName (i), true, ticked, [self, reference, wavetable]
            {
                if (self == nullptr) return;
                if (wavetable) self->loadTable (reference); else self->loadSample (reference);
            });
        }
        addSubMenu (m, category, sub, holdsCurrent);
    }

    // the user's own
    juce::PopupMenu user;
    bool userHoldsCurrent = false;
    if (wavetable)
    {
        for (const auto& entry : ctx.patch().userTables)
        {
            const juce::String reference = "user:" + entry.first;
            const bool ticked = reference == current;
            userHoldsCurrent = userHoldsCurrent || ticked;
            user.addItem (entry.first, true, ticked, [self, reference] { if (self != nullptr) self->loadTable (reference); });
        }
    }

    auto files = (wavetable ? Library::wavetableDir() : Library::sampleDir()).findChildFiles (juce::File::findFiles, true, kAudioFiles);
    files.sort();
    int listed = 0;
    for (const auto& file : files)
    {
        if (++listed > 300)
            break;
        if (wavetable)
        {
            if (ctx.patch().userTables.count (file.getFileNameWithoutExtension()) > 0)
                continue;
            user.addItem (file.getFileNameWithoutExtension(), [self, file] { if (self != nullptr) self->report (self->ctx.proc.importWavetable (self->osc, file)); });
        }
        else
        {
            const bool ticked = current == "file:" + file.getFullPathName();
            userHoldsCurrent = userHoldsCurrent || ticked;
            user.addItem (file.getFileNameWithoutExtension(), true, ticked,
                          [self, file] { if (self != nullptr) self->report (self->ctx.proc.importSample (self->osc, file)); });
        }
    }
    if (user.getNumItems() == 0)
        user.addItem (wavetable ? "No wavetables of your own yet" : "No samples of your own yet", false, false, [] {});

    m.addSeparator();
    addSubMenu (m, "User", user, userHoldsCurrent);
    m.addSeparator();
    if (wavetable)
    {
        m.addItem ("Edit this wavetable...", [self] { if (self != nullptr && self->ctx.openWavetableEditor) self->ctx.openWavetableEditor (self->osc, false); });
        m.addItem ("Draw a new wavetable...", [self] { if (self != nullptr && self->ctx.openWavetableEditor) self->ctx.openWavetableEditor (self->osc, true); });
    }
    m.addItem (wavetable ? "Import wavetable..." : "Load sample...", [self, wavetable] { if (self != nullptr) self->chooseFile (wavetable); });
    m.addItem (wavetable ? "Open wavetable folder" : "Open sample folder", [wavetable]
    {
        const auto folder = wavetable ? Library::wavetableDir() : Library::sampleDir();
        if (folder.createDirectory().wasOk())
            folder.revealToUser();
    });

    m.showMenuAsync (menuOptions (&source).withMinimumWidth (source.getWidth()));
}

void OscPanel::chooseFile (bool wavetable)
{
    chooser = std::make_unique<juce::FileChooser> (wavetable ? "Import a wavetable" : "Load a sample", lastBrowsedFolder(),
                                                   Library::instance().audioFileWildcard());
    juce::Component::SafePointer<OscPanel> self (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [self, wavetable] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (self == nullptr || ! file.existsAsFile())
                                  return;
                              lastBrowsedFolder() = file.getParentDirectory();
                              if (wavetable) self->importTableFile (file);
                              else           self->report (self->ctx.proc.importSample (self->osc, file));
                          });
}

// =============================================================================================
FilterPanel::FilterPanel (UiContext& c, int f)
    : GridPanel (c, "FILTER " + juce::String (f + 1), sol::filterParam (f, sol::FltP::On)),
      type (c, sol::filterParam (f, sol::FltP::Type)),
      display (c, FilterIds { sol::filterParam (f, sol::FltP::On), sol::filterParam (f, sol::FltP::Type), sol::filterParam (f, sol::FltP::Cutoff),
                              sol::filterParam (f, sol::FltP::Res), sol::filterParam (f, sol::FltP::Drive), sol::filterParam (f, sol::FltP::Morph) })
{
    using namespace sol;
    setGrid (8, 106, 44, 50);
    knob (0, 0, filterParam (f, FltP::Cutoff));
    knob (0, 1, filterParam (f, FltP::Res));
    knob (0, 2, filterParam (f, FltP::Drive));
    morph = &knob (0, 3, filterParam (f, FltP::Morph));
    knob (0, 4, filterParam (f, FltP::KeyTrack));
    knob (0, 5, filterParam (f, FltP::Mix));
    knob (0, 6, filterParam (f, FltP::Level));
    knob (0, 7, filterParam (f, FltP::Pan));

    type.compact = true;
    type.onValueChange = [this] { typeChanged(); };
    addAndMakeVisible (type);
    addAndMakeVisible (display);
    typeChanged();
}

void FilterPanel::resized()
{
    GridPanel::resized();
    type.setBounds (getWidth() - 140, 3, 132, 20);
    display.setBounds (8, 28, getWidth() - 16, 74);
}

void FilterPanel::typeChanged()
{
    // the morph control only does something for some of the types
    if (morph != nullptr)
        morph->setAlpha (sol::MultiFilter::usesMorph (juce::roundToInt (type.value())) ? 1.0f : 0.35f);
}

// =============================================================================================
EnvPanel::EnvPanel (UiContext& c) : Panel (c, {}), display (c)
{
    using namespace sol;
    static const int stages[6] = { EnvP::Delay, EnvP::Attack, EnvP::Hold, EnvP::Decay, EnvP::Sustain, EnvP::Release };

    for (int e = 0; e < kNumEnvs; ++e)
    {
        auto* chip = tabs.add (new ModChip (c, ModSrc::Env1 + e));
        chip->tabLook = true;
        chip->setTooltip ("Click to edit Env " + juce::String (e + 1) + ". Drag onto a knob to modulate it.");
        chip->onClick = [this, e] { select (e); };
        addAndMakeVisible (chip);

        for (int stage : stages)
        {
            auto* k = knobs.add (new Knob (c, envParam (e, stage)));
            k->colour = modColour (ModSrc::Env1 + e);
            addChildComponent (k);
        }
    }

    addAndMakeVisible (display);
    select (0);
}

void EnvPanel::select (int index)
{
    selected = juce::jlimit (0, sol::kNumEnvs - 1, index);
    for (int e = 0; e < tabs.size(); ++e)
    {
        tabs[e]->selected = e == selected;
        tabs[e]->repaint();
    }
    for (int i = 0; i < knobs.size(); ++i)
        knobs[i]->setVisible (i / 6 == selected);
    display.setEnvelope (selected);
    repaint();
}

void EnvPanel::paint (juce::Graphics& g)
{
    Panel::paint (g);
    drawText (g, selected == 0 ? "AMP ENVELOPE" : "MOD ENVELOPE",
              juce::Rectangle<float> (0.0f, 0.0f, (float) getWidth() - 12.0f, (float) kTitleHeight), col::textFaint, 9.5f, Weight::SemiBold,
              juce::Justification::centredRight, 0.08f);
}

void EnvPanel::resized()
{
    Panel::resized();
    for (int e = 0; e < tabs.size(); ++e)
        tabs[e]->setBounds (6 + e * 62, 2, 60, 22);

    display.setBounds (8, 28, getWidth() - 16, 112);
    const juce::Rectangle<int> row (8, 144, getWidth() - 16, 50);
    for (int i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (cell (row, i % 6, 6));
}

// =============================================================================================
LfoPanel::LfoPanel (UiContext& c) : Panel (c, {}), editor (c)
{
    using namespace sol;
    for (int l = 0; l < kNumLfos; ++l)
    {
        auto* chip = tabs.add (new ModChip (c, ModSrc::Lfo1 + l));
        chip->tabLook = true;
        chip->setTooltip ("Click to edit LFO " + juce::String (l + 1) + ". Drag onto a knob to modulate it.");
        chip->onClick = [this, l] { select (l); };
        addAndMakeVisible (chip);

        auto& s = sets[l];
        s.type     = std::make_unique<ChoiceBox> (c, lfoParam (l, LfoP::Type));
        s.sync     = std::make_unique<Toggle> (c, lfoParam (l, LfoP::Sync));
        s.rate     = std::make_unique<Knob> (c, lfoParam (l, LfoP::Rate));
        s.division = std::make_unique<ChoiceBox> (c, lfoParam (l, LfoP::Div));
        s.mode     = std::make_unique<ChoiceBox> (c, lfoParam (l, LfoP::Mode));
        s.phase    = std::make_unique<Knob> (c, lfoParam (l, LfoP::Phase));
        s.delay    = std::make_unique<Knob> (c, lfoParam (l, LfoP::Delay));
        s.fade     = std::make_unique<Knob> (c, lfoParam (l, LfoP::Fade));
        s.smooth   = std::make_unique<Knob> (c, lfoParam (l, LfoP::Smooth));

        const juce::Colour colour = modColour (ModSrc::Lfo1 + l);
        for (auto* k : { s.rate.get(), s.phase.get(), s.delay.get(), s.fade.get(), s.smooth.get() })
        {
            k->colour = colour;
            addChildComponent (k);
        }
        s.sync->colour = colour;
        for (juce::Component* comp : { (juce::Component*) s.type.get(), (juce::Component*) s.sync.get(),
                                       (juce::Component*) s.division.get(), (juce::Component*) s.mode.get() })
            addChildComponent (comp);

        s.sync->onValueChange = [this] { updateVisibility(); };
        s.type->onValueChange = [this] { updateVisibility(); };
    }

    shapes.textHeight = 9.5f;
    shapes.weight = Weight::SemiBold;
    shapes.setTooltip ("Replace the shape with a ready-made one");
    shapes.onClick = [this] { showShapeMenu(); };
    addAndMakeVisible (shapes);
    addAndMakeVisible (editor);
    select (0);
}

void LfoPanel::select (int index)
{
    selected = juce::jlimit (0, sol::kNumLfos - 1, index);
    for (int l = 0; l < tabs.size(); ++l)
    {
        tabs[l]->selected = l == selected;
        tabs[l]->repaint();
    }
    editor.setLfo (selected);
    updateVisibility();
}

void LfoPanel::updateVisibility()
{
    for (int l = 0; l < sol::kNumLfos; ++l)
    {
        auto& s = sets[l];
        if (s.smooth == nullptr)
            continue;                       // still being built
        const bool shown = l == selected;
        const bool synced = s.sync->isOn();
        s.type->setVisible (shown);
        s.sync->setVisible (shown);
        s.mode->setVisible (shown);
        s.phase->setVisible (shown);
        s.delay->setVisible (shown);
        s.fade->setVisible (shown);
        s.smooth->setVisible (shown);
        s.rate->setVisible (shown && ! synced);
        s.division->setVisible (shown && synced);
    }

    if (sets[selected].type != nullptr)
        shapes.setEnabled (juce::roundToInt (sets[selected].type->value()) == sol::LfoType::Shape);
}

void LfoPanel::resized()
{
    Panel::resized();
    for (int l = 0; l < tabs.size(); ++l)
        tabs[l]->setBounds (6 + l * 62, 2, 60, 22);

    shapes.setBounds (getWidth() - 72, 4, 64, 18);
    editor.setBounds (8, 28, getWidth() - 16, 112);

    const juce::Rectangle<int> row (9, 144, getWidth() - 18, 50);
    for (auto& s : sets)
    {
        s.type->setBounds (cell (row, 0, 10, 2));
        s.sync->setBounds (cell (row, 2, 10));
        s.rate->setBounds (cell (row, 3, 10));
        s.division->setBounds (cell (row, 3, 10));
        s.mode->setBounds (cell (row, 4, 10, 2));
        s.phase->setBounds (cell (row, 6, 10));
        s.delay->setBounds (cell (row, 7, 10));
        s.fade->setBounds (cell (row, 8, 10));
        s.smooth->setBounds (cell (row, 9, 10));
    }
}

void LfoPanel::showShapeMenu()
{
    juce::PopupMenu m;
    juce::Component::SafePointer<LfoPanel> self (this);
    const auto add = [&m, self] (const char* name, const sol::LfoShape& shape)
    {
        m.addItem (name, [self, shape] { if (self != nullptr) self->editor.setShape (shape); });
    };

    m.addSectionHeader ("Waves");
    add ("Sine", sol::LfoShape::sine());
    add ("Triangle", sol::LfoShape::triangle());
    add ("Ramp up", sol::LfoShape::sawUp());
    add ("Ramp down", sol::LfoShape::sawDown());
    add ("Square", sol::LfoShape::square());
    m.addSectionHeader ("Curves");
    add ("Decay", sol::LfoShape::pulseDecay());
    add ("Swell", sol::LfoShape::attackSwell());
    add ("Pump", pump());
    m.addSectionHeader ("Steps");
    add ("Stairs up, 4", stairs (4, true));
    add ("Stairs up, 8", stairs (8, true));
    add ("Stairs down, 8", stairs (8, false));
    add ("Random, 8", randomSteps (8));
    add ("Random, 16", randomSteps (16));
    add ("Gate, 4", gate (4));
    add ("Gate, 8", gate (8));

    m.showMenuAsync (menuOptions (&shapes));
}

// =============================================================================================
MacroPanel::MacroPanel (UiContext& c) : Panel (c, "MACROS")
{
    for (int i = 0; i < sol::kNumMacros; ++i)
    {
        auto* k = knobs.add (new Knob (c, sol::pid::Macro1 + i, " ", 36.0f));
        k->colour = modColour (sol::ModSrc::Macro1 + i);
        addAndMakeVisible (k);

        auto* chip = new MacroChip (c, sol::ModSrc::Macro1 + i, c.patch().macroName[i].toUpperCase());
        chip->setTooltip ("Drag onto a knob to control it with this macro. Double-click to rename.");
        chip->onDoubleClick = [this, i] { beginRename (i); };
        chips.add (chip);
        addAndMakeVisible (chip);
    }
    ctx.addListener (this);
}

MacroPanel::~MacroPanel()
{
    ctx.removeListener (this);
    closing = true;
    editor.reset();
}

void MacroPanel::patchChanged()
{
    for (int i = 0; i < chips.size(); ++i)
        chips[i]->setText (ctx.patch().macroName[i].toUpperCase());
}

void MacroPanel::resized()
{
    Panel::resized();
    const int cellW = (getWidth() - 12) / 2;
    for (int i = 0; i < knobs.size(); ++i)
    {
        const int x = 6 + (i % 2) * cellW, y = 28 + (i / 2) * 82;
        knobs[i]->setBounds (x + (cellW - 64) / 2, y, 64, 58);
        chips[i]->setBounds (x + 3, y + 58, cellW - 6, 18);
    }
}

void MacroPanel::beginRename (int macro)
{
    if (editor != nullptr || ! juce::isPositiveAndBelow (macro, chips.size()))
        return;

    renaming = macro;
    closing = false;
    editor = std::make_unique<juce::TextEditor>();
    editor->setFont (uiFont (11.0f));
    editor->setJustification (juce::Justification::centred);
    editor->setIndents (2, 2);
    editor->setInputRestrictions (24);
    editor->setText (ctx.patch().macroName[macro], false);
    editor->setSelectAllWhenFocused (true);
    editor->setBounds (chips[macro]->getBounds().expanded (2, 2));
    addAndMakeVisible (*editor);
    editor->grabKeyboardFocus();
    editor->onReturnKey = [this] { endRename (true); };
    editor->onEscapeKey = [this] { endRename (false); };
    editor->onFocusLost = [this] { endRename (true); };
}

void MacroPanel::endRename (bool keep)
{
    if (closing || editor == nullptr)
        return;

    closing = true;
    const juce::String text = editor->getText().trim();
    const int macro = renaming;
    editor->setVisible (false);
    if (keep && macro >= 0 && text.isNotEmpty())
        ctx.proc.setMacroName (macro, text);

    juce::Component::SafePointer<MacroPanel> self (this);
    juce::MessageManager::callAsync ([self]
    {
        if (self != nullptr)
        {
            self->editor.reset();
            self->closing = false;
            self->renaming = -1;
        }
    });
}

// =============================================================================================
ModBar::ModBar (UiContext& c)
{
    static const char* const names[sol::ModSrc::Count] = {
        "", "ENV 1", "ENV 2", "ENV 3", "ENV 4", "LFO 1", "LFO 2", "LFO 3", "LFO 4",
        "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4",
        "VELOCITY", "KEY", "WHEEL", "AFTERTOUCH", "BEND", "RANDOM", "SLIDE" };

    for (int s = 1; s < sol::ModSrc::Count; ++s)
    {
        auto* chip = chips.add (new ModChip (c, s, names[s]));
        chip->onClick = [this, s] { if (onSourceClicked) onSourceClicked (s); };
        addAndMakeVisible (chip);
    }
}

void ModBar::paint (juce::Graphics& g)
{
    drawText (g, "MODULATORS", juce::Rectangle<float> (4.0f, 0.0f, (float) chipsLeft, (float) getHeight()), col::textFaint, 9.5f,
              Weight::SemiBold, juce::Justification::centredLeft, 0.08f);
}

void ModBar::resized()
{
    const float labelWidth = juce::GlyphArrangement::getStringWidth (uiFont (9.5f, Weight::SemiBold, 0.08f), "MODULATORS") + 18.0f;
    const float gap = 5.0f, groupGap = 13.0f;
    const int n = chips.size();

    float natural = 0.0f;
    for (auto* chip : chips)
        natural += chip->idealWidth();

    // spread the chips across the bar; squeeze them a little if they would not fit
    const float spare = (float) getWidth() - labelWidth - natural - gap * (float) (n - 1) - (groupGap - gap) * 3.0f;
    const float extra = juce::jlimit (-7.0f, 16.0f, spare / (float) juce::jmax (1, n));

    float x = labelWidth;
    for (auto* chip : chips)
    {
        const float w = chip->idealWidth() + extra;
        chip->setBounds (juce::roundToInt (x), 3, juce::roundToInt (w), getHeight() - 6);
        const bool endOfGroup = chip->source == sol::ModSrc::Env4 || chip->source == sol::ModSrc::Lfo4 || chip->source == sol::ModSrc::Macro4;
        x += w + (endOfGroup ? groupGap : gap);
    }
    chipsLeft = juce::roundToInt (labelWidth);
}

// =============================================================================================
SynthPage::SynthPage (UiContext& c) : modBar (c), envs (c), lfos (c), macros (c)
{
    using namespace sol;

    for (int o = 0; o < kNumOscs; ++o)
    {
        oscs[o] = std::make_unique<OscPanel> (c, o);
        addAndMakeVisible (*oscs[o]);
    }
    for (int f = 0; f < kNumFilters; ++f)
    {
        filters[f] = std::make_unique<FilterPanel> (c, f);
        addAndMakeVisible (*filters[f]);
    }

    sub = std::make_unique<GridPanel> (c, "SUB", pid::SubOn);
    sub->setGrid (8, Panel::kTitleHeight, 52, 50);
    sub->choice (0, 0, 2, pid::SubShape);
    sub->num (0, 2, pid::SubOctave);
    sub->knob (0, 3, pid::SubLevel);
    sub->knob (0, 4, pid::SubPan);
    sub->knob (0, 5, pid::SubFilterBal);
    sub->toggle (0, 6, pid::SubDirect);

    noise = std::make_unique<GridPanel> (c, "NOISE", pid::NoiseOn);
    noise->setGrid (10, Panel::kTitleHeight, 45, 50);
    noise->choice (0, 0, 2, pid::NoiseType);
    noise->knob (0, 2, pid::NoiseLevel);
    noise->knob (0, 3, pid::NoisePan);
    noise->knob (0, 4, pid::NoiseColor);
    noise->knob (0, 5, pid::NoiseWidth);
    noise->knob (0, 6, pid::NoiseFilterBal);
    noise->toggle (0, 7, pid::NoiseDirect);

    amp = std::make_unique<GridPanel> (c, "AMP");
    amp->setGrid (8, 30, 54, 50, 64);
    amp->knob (0, 0, pid::AmpLevel);
    amp->knob (0, 1, pid::VoicePan);
    amp->knob (1, 0, pid::VelSens);
    amp->knob (1, 1, pid::FilterRouting, "PAR / SER");

    arp = std::make_unique<GridPanel> (c, "ARP", pid::ArpOn);
    arp->setGrid (8, 34, 53, 50, 72);
    arp->choice (0, 0, 2, pid::ArpMode);
    arp->choice (0, 2, 2, pid::ArpRate);
    arp->num (1, 0, pid::ArpOctaves);
    arp->knob (1, 1, pid::ArpGate);
    arp->knob (1, 2, pid::ArpSwing);
    arp->toggle (1, 3, pid::ArpHold);

    for (auto* p : { sub.get(), noise.get(), amp.get(), arp.get() })
        addAndMakeVisible (p);

    addAndMakeVisible (modBar);
    addAndMakeVisible (envs);
    addAndMakeVisible (lfos);
    addAndMakeVisible (macros);

    modBar.onSourceClicked = [this] (int source)
    {
        if (source >= ModSrc::Env1 && source <= ModSrc::Env4) envs.select (source - ModSrc::Env1);
        if (source >= ModSrc::Lfo1 && source <= ModSrc::Lfo4) lfos.select (source - ModSrc::Lfo1);
    };
}

void SynthPage::resized()
{
    const int m = 8;
    int y = 0;
    for (int o = 0; o < sol::kNumOscs; ++o)
        oscs[o]->setBounds (m + o * 424, y, 416, 278);

    y += 286;
    sub->setBounds (m, y, 380, 76);
    noise->setBounds (m, y + 84, 380, 76);
    filters[0]->setBounds (396, y, 368, 160);
    filters[1]->setBounds (772, y, 368, 160);
    amp->setBounds (1148, y, 124, 160);

    y += 168;
    modBar.setBounds (m, y, 1264, 26);

    y += 34;
    envs.setBounds (m, y, 384, 196);
    lfos.setBounds (400, y, 448, 196);
    macros.setBounds (856, y, 180, 196);
    arp->setBounds (1044, y, 228, 196);
}

// =============================================================================================
KeyboardStrip::KeyboardStrip (UiContext& c)
    : voice (c, {}),
      keyboard (c.proc.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    using namespace sol;
    voice.setGrid (8, 11, 47, 50);
    voice.choice (0, 0, 2, pid::VoiceMode);
    voice.num (0, 2, pid::PolyVoices);
    voice.knob (0, 3, pid::GlideTime);
    voice.toggle (0, 4, pid::GlideLegato);
    voice.num (0, 5, pid::BendDown, "BEND -");
    voice.num (0, 6, pid::BendUp, "BEND +");
    addAndMakeVisible (voice);

    keyboard.setAvailableRange (24, 108);
    keyboard.setOctaveForMiddleC (3);
    keyboard.clearKeyMappings();
    keyboard.setScrollButtonsVisible (false);
    keyboard.setVelocity (0.8f, true);
    keyboard.setWantsKeyboardFocus (false);
    keyboard.setMouseClickGrabsKeyboardFocus (false);
    addAndMakeVisible (keyboard);
}

void KeyboardStrip::resized()
{
    auto b = getLocalBounds();
    voice.setBounds (b.removeFromLeft (345));
    b.removeFromLeft (8);
    keyboard.setBounds (b);
    keyboard.setKeyWidth ((float) b.getWidth() / 50.0f);        // 50 white keys from C1 to C8
    keyboard.setBlackNoteLengthProportion (0.62f);
}

} // namespace soliton
