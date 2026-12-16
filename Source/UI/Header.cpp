#include "Header.h"

#include "Plugin/Controllers.h"
#include "Plugin/Library.h"
#include "Plugin/Settings.h"

namespace soliton
{

namespace
{
    juce::String tildePath (const juce::File& f)
    {
        const juce::String home = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getFullPathName();
        const juce::String path = f.getFullPathName();
        return path.startsWith (home) ? "~" + path.substring (home.length()) : path;
    }

    void styleBox (juce::TextEditor& box, float fontHeight = 13.0f)
    {
        box.setFont (uiFont (fontHeight));
        box.setIndents (8, 6);
        box.setSelectAllWhenFocused (true);
    }

    juce::String oscSummary (UiContext& ctx, int osc)
    {
        using namespace sol;
        const int type = juce::roundToInt (ctx.value (oscParam (osc, OscP::Type)));
        const auto& src = ctx.patch().osc[osc];
        const juce::String reference = type == OscType::Wavetable ? src.table : src.sample;
        juce::String name = reference.fromFirstOccurrenceOf (":", false, false);
        if (reference.startsWith ("file:") && juce::File::isAbsolutePath (name))
            name = juce::File (name).getFileNameWithoutExtension();
        static const char* const kinds[] = { "Wavetable", "Sample", "Granular" };
        return juce::String (kinds[juce::jlimit (0, 2, type)]) + juce::String::fromUTF8 ("  \xc2\xb7  ") + name;
    }
}

// =============================================================================================
Header::Header (UiContext& c)
    : ctx (c), scope (c), meter (c), master (c, sol::pid::MasterVolume, "MASTER", 30.0f)
{
    tabs.underline = true;
    tabs.onSelect = [this] (int i) { if (onTab) onTab (i); };
    addAndMakeVisible (tabs);

    for (auto* b : { &previous, &next, &menu, &undo, &redo })
        b->filled = false;
    undo.drawIcon = [] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour) { icon::undo (g, a.withSizeKeepingCentre (17.0f, 17.0f), colour, false); };
    redo.drawIcon = [] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour) { icon::undo (g, a.withSizeKeepingCentre (17.0f, 17.0f), colour, true); };
    undo.onClick = [this] { ctx.undo(); };
    redo.onClick = [this] { ctx.redo(); };
    undo.setComponentID ("undo");               // (the ids are for the tools: these two have no text to find them by)
    redo.setComponentID ("redo");
    previous.drawIcon = [] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour) { icon::chevron (g, a.withSizeKeepingCentre (11.0f, 11.0f), 0, colour, 1.7f); };
    next.drawIcon     = [] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour) { icon::chevron (g, a.withSizeKeepingCentre (11.0f, 11.0f), 1, colour, 1.7f); };
    menu.drawIcon     = [] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour) { icon::dots (g, a, colour); };
    previous.setTooltip ("Previous preset");
    next.setTooltip ("Next preset");
    menu.setTooltip ("More");
    save.setTooltip ("Save this sound as a preset");
    name.setTooltip ("Browse presets");
    save.textHeight = 10.0f;
    save.weight = Weight::SemiBold;

    name.drawIcon = [this] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour)
    {
        drawText (g, presetName + (modified ? " *" : ""), a.withTrimmedLeft (26.0f).withTrimmedRight (26.0f), col::text, 13.5f, Weight::SemiBold);
        icon::chevron (g, juce::Rectangle<float> (a.getRight() - 20.0f, a.getCentreY() - 4.5f, 9.0f, 9.0f), 3, col::textDim, 1.4f);
    };

    previous.onClick = [this] { ctx.proc.stepPreset (-1); };
    next.onClick = [this] { ctx.proc.stepPreset (1); };
    name.onClick = [this] { if (onBrowse) onBrowse(); };
    save.onClick = [this] { if (onSave) onSave(); };
    menu.onClick = [this] { showMenu(); };

    for (auto* b : { &previous, &next, &name, &save, &menu, &undo, &redo })
        addAndMakeVisible (*b);
    addAndMakeVisible (scope);
    addAndMakeVisible (meter);
    addAndMakeVisible (master);

    ctx.addListener (this);
    patchChanged();
    updateHistoryButtons();
}

Header::~Header()
{
    ctx.removeListener (this);
}

void Header::resized()
{
    const int h = getHeight();
    tabs.setBounds (176, 0, 264, h);

    const int y = (h - 30) / 2;
    previous.setBounds (468, y, 26, 30);
    name.setBounds (496, y, 244, 30);
    next.setBounds (742, y, 26, 30);
    save.setBounds (776, y + 3, 54, 24);
    menu.setBounds (834, y, 30, 30);
    undo.setBounds (870, y, 28, 30);
    redo.setBounds (898, y, 28, 30);

    scope.setBounds (936, 9, 106, h - 18);
    meter.setBounds (1052, 9, 62, h - 18);
    master.setBounds (getWidth() - 62, 1, 54, 50);
}

void Header::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (col::panel);
    g.fillRect (b);
    g.setColour (col::panelEdge);
    g.fillRect (b.removeFromBottom (1.0f));

    icon::logo (g, juce::Rectangle<float> (16.0f, 15.0f, 36.0f, 22.0f), col::accent);
    drawText (g, juce::String (SOLITON_PRODUCT_NAME).toUpperCase(), juce::Rectangle<float> (60.0f, 0.0f, 112.0f, (float) getHeight()), col::text, 15.0f,
              Weight::Bold, juce::Justification::centredLeft, 0.22f);

    // what the engine is doing
    const float x = 1128.0f, w = 74.0f;
    const auto line = [&] (const char* label, const juce::String& value, float y)
    {
        drawText (g, label, juce::Rectangle<float> (x, y, w, 14.0f), col::textFaint, 9.5f, Weight::SemiBold, juce::Justification::centredLeft, 0.08f);
        drawText (g, value, juce::Rectangle<float> (x, y, w, 14.0f), col::textDim, 11.0f, Weight::Medium, juce::Justification::centredRight);
    };
    line ("VOICES", juce::String (juce::jmax (0, voices)), 12.0f);
    line ("CPU", juce::String (juce::jmax (0, cpu)) + "%", 27.0f);
}

void Header::patchChanged()
{
    presetName = ctx.patch().name;
    modified = ctx.proc.isModified();
    name.repaint();
}

void Header::tick()
{
    const int v = ctx.display().activeVoices.load (std::memory_order_relaxed);
    const int load = juce::roundToInt (ctx.proc.cpuLoad.load (std::memory_order_relaxed) * 100.0f);
    if (v != voices || load != cpu)
    {
        voices = v;
        cpu = load;
        repaint (1120, 0, 90, getHeight());
    }

    const bool m = ctx.proc.isModified();
    if (m != modified)
    {
        modified = m;
        name.repaint();
    }

    if (ctx.proc.historyVersion() != historySeen)
        updateHistoryButtons();
}

void Header::updateHistoryButtons()
{
    historySeen = ctx.proc.historyVersion();
    const juce::String back = ctx.proc.undoName(), forward = ctx.proc.redoName();
    undo.setEnabled (back.isNotEmpty());
    redo.setEnabled (forward.isNotEmpty());
    undo.setTooltip (back.isNotEmpty() ? "Undo: " + back : juce::String ("Nothing to undo"));
    redo.setTooltip (forward.isNotEmpty() ? "Redo: " + forward : juce::String ("Nothing to redo"));
    undo.repaint();
    redo.repaint();
}

void Header::showMenu()
{
    juce::PopupMenu m;
    juce::Component::SafePointer<Header> self (this);

    m.addItem ("New sound", [self] { if (self != nullptr) self->ctx.proc.initPatch(); });
    m.addItem ("Save preset...", [self] { if (self != nullptr && self->onSave) self->onSave(); });
    m.addSeparator();
    {
        const juce::String back = ctx.proc.undoName(), forward = ctx.proc.redoName();
        m.addItem (back.isNotEmpty() ? "Undo " + back : juce::String ("Undo"), back.isNotEmpty(), false, [self] { if (self != nullptr) self->ctx.undo(); });
        m.addItem (forward.isNotEmpty() ? "Redo " + forward : juce::String ("Redo"), forward.isNotEmpty(), false, [self] { if (self != nullptr) self->ctx.redo(); });
    }
    m.addSeparator();
    m.addItem ("Import preset...", [self] { if (self != nullptr) self->importPreset(); });
    m.addItem ("Export preset...", [self] { if (self != nullptr) self->exportPreset(); });
    m.addItem ("Open preset folder", []
    {
        const auto folder = Library::presetDir();
        if (folder.createDirectory().wasOk())
            folder.revealToUser();
    });
    m.addSeparator();

    juce::PopupMenu sizes;
    const float current = ctx.proc.uiScale.load();
    for (float scale : { 0.75f, 0.9f, 1.0f, 1.25f, 1.5f, 2.0f })
        sizes.addItem (juce::String (juce::roundToInt (scale * 100.0f)) + "%", true, std::abs (scale - current) < 0.03f,
                       [self, scale] { if (self != nullptr && self->onScale) self->onScale (scale); });
    m.addSubMenu ("Window size", sizes);

    // what has been taught with "Learn MIDI controller"
    {
        auto& map = ControllerMap::shared();
        juce::PopupMenu controllers;
        const int learning = ctx.proc.learningParam();
        if (learning >= 0)
        {
            controllers.addItem ("Stop learning (" + toJuce (sol::paramInfo (learning).name) + ")", [self] { if (self != nullptr) self->ctx.proc.learnController (-1); });
            controllers.addSeparator();
        }
        int assigned = 0;
        for (int number = 0; number < 128; ++number)
        {
            const int param = map.paramFor (number);
            if (! juce::isPositiveAndBelow (param, sol::kNumParams))
                continue;
            ++assigned;
            juce::PopupMenu one;
            one.addItem ("Forget", [param] { ControllerMap::shared().forget (param); });
            controllers.addSubMenu ("Controller " + juce::String (number) + " moves " + toJuce (sol::paramInfo (param).name), one);
        }
        if (assigned == 0)
            controllers.addItem ("None yet: right-click a control and choose Learn MIDI controller", false, false, [] {});
        else
        {
            controllers.addSeparator();
            controllers.addItem ("Forget all", [self]
            {
                ControllerMap::shared().forgetAll();
                if (self != nullptr && self->ctx.showMessage)
                    self->ctx.showMessage ("All MIDI controller assignments were removed");
            });
        }
        m.addSubMenu ("MIDI controllers", controllers);
    }
    m.addItem ("Stop all notes", [self] { if (self != nullptr) self->ctx.proc.panic(); });
    m.addSeparator();
    m.addItem ("User manual", [self]
    {
        const juce::File page = settings::manualPage();
        if (! (page.existsAsFile() && page.startAsProcess()) && self != nullptr && self->ctx.showMessage)
            self->ctx.showMessage ("Could not open the manual");
    });
    m.addItem ("Licences", [self]
    {
        const juce::File page = settings::licencesPage();
        if (! (page.existsAsFile() && page.startAsProcess()) && self != nullptr && self->ctx.showMessage)
            self->ctx.showMessage ("Could not open the licences");
    });
    m.addItem ("About " + juce::String (SOLITON_PRODUCT_NAME), [self] { if (self != nullptr && self->onAbout) self->onAbout(); });

    m.showMenuAsync (menuOptions (&menu));
}

void Header::importPreset()
{
    chooser = std::make_unique<juce::FileChooser> ("Import a preset", juce::File::getSpecialLocation (juce::File::userHomeDirectory),
                                                   "*" + PresetManager::fileExtension());
    juce::Component::SafePointer<Header> self (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [self] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (self == nullptr || ! file.existsAsFile())
                                  return;
                              const auto error = self->ctx.proc.loadPresetFile (file);
                              if (error.isNotEmpty() && self->ctx.showMessage)
                                  self->ctx.showMessage (error);
                          });
}

void Header::exportPreset()
{
    const auto suggestion = juce::File::getSpecialLocation (juce::File::userDesktopDirectory)
                                .getChildFile (PresetManager::legalName (ctx.patch().name) + PresetManager::fileExtension());
    chooser = std::make_unique<juce::FileChooser> ("Export this sound", suggestion, "*" + PresetManager::fileExtension());
    juce::Component::SafePointer<Header> self (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [self] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();
                              if (self == nullptr || file == juce::File())
                                  return;
                              file = file.withFileExtension (PresetManager::fileExtension());
                              const bool ok = file.replaceWithText (juce::JSON::toString (self->ctx.proc.stateToVar (false), false));
                              if (self->ctx.showMessage)
                                  self->ctx.showMessage (ok ? "Exported " + file.getFileName() : "Could not write " + file.getFullPathName());
                          });
}

// =============================================================================================
Overlay::Overlay()
{
    setWantsKeyboardFocus (true);
}

void Overlay::paint (juce::Graphics& g)
{
    g.fillAll (col::bg.withAlpha (scrim));
}

void Overlay::mouseDown (const juce::MouseEvent& e)
{
    if (! card.contains (e.getPosition()))
        close();
}

bool Overlay::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        close();
        return true;
    }
    return false;
}

void Overlay::paintCard (juce::Graphics& g, const juce::String& title) const
{
    const auto c = card.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillRoundedRectangle (c.expanded (3.0f).translated (0.0f, 5.0f), 11.0f);
    g.setColour (col::panel);
    g.fillRoundedRectangle (c, 8.0f);
    g.setColour (col::controlHi);
    g.drawRoundedRectangle (c.reduced (0.5f), 8.0f, 1.0f);
    drawText (g, title, juce::Rectangle<float> (c.getX() + 18.0f, c.getY(), 300.0f, 44.0f), col::text, 12.0f, Weight::SemiBold,
              juce::Justification::centredLeft, 0.12f);
}

// =============================================================================================
struct PresetBrowser::List : public juce::ListBox, public juce::ListBoxModel
{
    List() : juce::ListBox ({}, this)
    {
        setRowHeight (28);
        setOutlineThickness (0);
        setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    }

    int getNumRows() override   { return count ? count() : 0; }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        if (paintRow && row >= 0 && row < getNumRows())
            paintRow (row, g, width, height, selected);
    }

    void selectedRowsChanged (int row) override
    {
        if (quiet || row < 0)
            return;
        changedByThisClick = true;
        if (onSelect) onSelect (row);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent&) override
    {
        // clicking the row that is already selected loads it again
        if (! changedByThisClick && onSelect)
            onSelect (row);
        changedByThisClick = false;
    }

    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override   { if (onDoubleClick) onDoubleClick (row); }
    void returnKeyPressed (int row) override                                    { if (onDoubleClick) onDoubleClick (row); }

    void selectQuietly (int row)
    {
        quiet = true;
        if (row >= 0) selectRow (row); else deselectAllRows();
        quiet = false;
    }

    std::function<int()> count;
    std::function<void (int, juce::Graphics&, int, int, bool)> paintRow;
    std::function<void (int)> onSelect, onDoubleClick;
    bool quiet = false, changedByThisClick = false;
};

PresetBrowser::PresetBrowser (UiContext& c) : ctx (c)
{
    scrim = 0.86f;
    categoryList = std::make_unique<List>();
    presetList = std::make_unique<List>();

    categoryList->count = [this] { return categories.size(); };
    categoryList->paintRow = [this] (int row, juce::Graphics& g, int w, int h, bool selected)
    {
        const juce::Rectangle<float> r (2.0f, 1.0f, (float) w - 4.0f, (float) h - 2.0f);
        if (selected)
        {
            g.setColour (col::accent.withAlpha (0.16f));
            g.fillRoundedRectangle (r, 4.0f);
        }
        drawText (g, categories[row], r.withTrimmedLeft (10.0f).withTrimmedRight (40.0f), selected ? col::text : col::textDim, 13.0f,
                  selected ? Weight::Medium : Weight::Regular, juce::Justification::centredLeft);
        drawText (g, juce::String (counts[row]), r.withTrimmedRight (10.0f), col::textFaint, 11.0f, Weight::Regular, juce::Justification::centredRight);
    };
    categoryList->onSelect = [this] (int row)
    {
        category = row;
        applyFilter();
    };

    presetList->count = [this] { return shownPresets.size(); };
    presetList->paintRow = [this] (int row, juce::Graphics& g, int w, int h, bool selected)
    {
        const auto& all = ctx.proc.presets.presets();
        const int index = shownPresets[row];
        if (! juce::isPositiveAndBelow (index, all.size()))
            return;
        const auto& p = all.getReference (index);

        const juce::Rectangle<float> r (2.0f, 1.0f, (float) w - 4.0f, (float) h - 2.0f);
        if (selected)
        {
            g.setColour (col::accent.withAlpha (0.16f));
            g.fillRoundedRectangle (r, 4.0f);
        }
        drawText (g, p.name, r.withTrimmedLeft (10.0f).withTrimmedRight (190.0f), selected ? col::text : col::text.withAlpha (0.82f), 13.0f,
                  selected ? Weight::Medium : Weight::Regular, juce::Justification::centredLeft);

        float right = r.getRight() - 10.0f;
        if (! p.factory)
        {
            const juce::Rectangle<float> tag (right - 36.0f, r.getCentreY() - 8.0f, 36.0f, 16.0f);
            g.setColour (col::good.withAlpha (0.16f));
            g.fillRoundedRectangle (tag, 3.0f);
            drawText (g, "USER", tag, col::good, 8.5f, Weight::SemiBold, juce::Justification::centred, 0.08f);
            right -= 44.0f;
        }
        drawText (g, p.category.toUpperCase(), juce::Rectangle<float> (right - 130.0f, r.getY(), 130.0f, r.getHeight()), col::textFaint, 9.5f,
                  Weight::SemiBold, juce::Justification::centredRight, 0.08f);
    };
    presetList->onSelect = [this] (int row)
    {
        if (! juce::isPositiveAndBelow (row, shownPresets.size()))
            return;
        const auto error = ctx.proc.loadPreset (shownPresets[row]);
        if (error.isNotEmpty() && ctx.showMessage)
            ctx.showMessage (error);
    };
    presetList->onDoubleClick = [this] (int) { close(); };

    addAndMakeVisible (*categoryList);
    addAndMakeVisible (*presetList);

    styleBox (search);
    search.setTextToShowWhenEmpty ("Search", col::textFaint);
    search.onTextChange = [this] { applyFilter(); };
    search.onEscapeKey = [this] { if (search.isEmpty()) close(); else search.setText ({}, true); };
    search.onReturnKey = [this] { presetList->grabKeyboardFocus(); };
    addAndMakeVisible (search);

    closeButton.filled = false;
    closeButton.drawIcon = [] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour) { icon::cross (g, a, colour, 1.7f); };
    closeButton.setTooltip ("Close");
    closeButton.onClick = [this] { close(); };
    saveButton.onClick = [this] { if (onSave) onSave(); };
    revealButton.onClick = [this]
    {
        const int i = ctx.proc.currentPresetIndex();
        const auto& all = ctx.proc.presets.presets();
        if (juce::isPositiveAndBelow (i, all.size()) && ! all.getReference (i).factory)
            all.getReference (i).file.revealToUser();
    };
    deleteButton.onClick = [this]
    {
        const int i = ctx.proc.currentPresetIndex();
        const auto& all = ctx.proc.presets.presets();
        if (! juce::isPositiveAndBelow (i, all.size()) || all.getReference (i).factory)
            return;

        if (! confirmingDelete)
        {
            confirmingDelete = true;
            deleteButton.setButtonText ("REALLY DELETE?");
            deleteButton.lit = true;
            deleteButton.repaint();
            return;
        }

        const PresetInfo doomed = all.getReference (i);
        const bool ok = ctx.proc.presets.remove (doomed);
        if (ctx.showMessage)
            ctx.showMessage (ok ? "Moved \"" + doomed.name + "\" to the Trash" : "Could not delete \"" + doomed.name + "\"");
        refresh();
    };
    deleteButton.litColour = col::warn;

    for (auto* b : { &closeButton, &saveButton, &deleteButton, &revealButton })
    {
        b->textHeight = 9.5f;
        b->weight = Weight::SemiBold;
        addAndMakeVisible (*b);
    }

    ctx.addListener (this);
}

PresetBrowser::~PresetBrowser()
{
    ctx.removeListener (this);
}

void PresetBrowser::visibilityChanged()
{
    if (isVisible())
    {
        refresh();
        presetList->grabKeyboardFocus();
    }
}

void PresetBrowser::resized()
{
    card = getLocalBounds().reduced (8);
    const int x = card.getX(), y = card.getY(), w = card.getWidth(), h = card.getHeight();
    closeButton.setBounds (card.getRight() - 38, y + 10, 26, 26);
    search.setBounds (x + 244, y + 9, 360, 28);
    categoryList->setBounds (x + 10, y + 50, 224, h - 60);
    presetList->setBounds (x + 242, y + 50, w - 242 - 344, h - 60);

    const int dx = card.getRight() - 332, by = card.getBottom() - 40;
    saveButton.setBounds (dx, by, 100, 26);
    deleteButton.setBounds (dx + 106, by, 118, 26);
    revealButton.setBounds (dx + 230, by, 90, 26);
}

void PresetBrowser::paint (juce::Graphics& g)
{
    Overlay::paint (g);
    paintCard (g, "PRESETS");

    // column separators
    g.setColour (col::panelEdge);
    g.fillRect (categoryList->getRight() + 3, card.getY() + 50, 1, card.getHeight() - 60);
    g.fillRect (presetList->getRight() + 5, card.getY() + 50, 1, card.getHeight() - 60);

    if (shownPresets.isEmpty())
        drawText (g, "No presets match", presetList->getBounds().toFloat().withHeight (120.0f), col::textFaint, 13.0f);

    // details of the sound that is loaded
    const auto& patch = ctx.patch();
    juce::Rectangle<float> d ((float) card.getRight() - 332.0f, (float) card.getY() + 54.0f, 320.0f, (float) card.getHeight() - 110.0f);
    const auto label = [&] (const juce::String& text)
    {
        drawText (g, text, d.removeFromTop (14.0f), col::textFaint, 9.5f, Weight::SemiBold, juce::Justification::centredLeft, 0.08f);
        d.removeFromTop (3.0f);
    };

    drawText (g, patch.name + (ctx.proc.isModified() ? " *" : ""), d.removeFromTop (26.0f), col::text, 19.0f, Weight::SemiBold, juce::Justification::centredLeft);
    drawText (g, patch.category.toUpperCase() + (patch.author.isNotEmpty() ? juce::String::fromUTF8 ("   \xc2\xb7   ") + patch.author : juce::String()), d.removeFromTop (18.0f),
              col::textDim, 10.5f, Weight::Medium, juce::Justification::centredLeft, 0.06f);
    d.removeFromTop (16.0f);

    label ("SOURCES");
    for (int o = 0; o < sol::kNumOscs; ++o)
    {
        if (ctx.value (sol::oscParam (o, sol::OscP::On)) < 0.5f)
            continue;
        auto row = d.removeFromTop (19.0f);
        drawText (g, "OSC " + juce::String::charToString ((juce::juce_wchar) ('A' + o)), row.removeFromLeft (52.0f), col::textDim, 10.0f, Weight::SemiBold,
                  juce::Justification::centredLeft, 0.06f);
        drawText (g, oscSummary (ctx, o), row, col::text.withAlpha (0.85f), 12.0f, Weight::Regular, juce::Justification::centredLeft);
    }
    juce::StringArray extras;
    if (ctx.value (sol::pid::SubOn) > 0.5f) extras.add ("Sub");
    if (ctx.value (sol::pid::NoiseOn) > 0.5f) extras.add ("Noise");
    if (! extras.isEmpty())
    {
        auto row = d.removeFromTop (19.0f);
        drawText (g, "PLUS", row.removeFromLeft (52.0f), col::textDim, 10.0f, Weight::SemiBold, juce::Justification::centredLeft, 0.06f);
        drawText (g, extras.joinIntoString (", "), row, col::text.withAlpha (0.85f), 12.0f, Weight::Regular, juce::Justification::centredLeft);
    }
    d.removeFromTop (14.0f);

    label ("EFFECTS");
    juce::StringArray effects;
    for (int i = 0; i < sol::Fx::Count; ++i)
    {
        const int fx = patch.fxOrder.slot[i];
        if (ctx.value (sol::fxOnParam (fx)) > 0.5f)
            effects.add (sol::fxName (fx));
    }
    g.setColour (col::text.withAlpha (0.85f));
    g.setFont (uiFont (12.0f));
    g.drawFittedText (effects.isEmpty() ? juce::String ("None") : effects.joinIntoString (", "), d.removeFromTop (34.0f).toNearestInt(),
                      juce::Justification::topLeft, 2, 1.0f);
    d.removeFromTop (12.0f);

    label ("MODULATION");
    drawText (g, juce::String (patch.matrix.count) + (patch.matrix.count == 1 ? " route" : " routes"), d.removeFromTop (19.0f), col::text.withAlpha (0.85f),
              12.0f, Weight::Regular, juce::Justification::centredLeft);
    d.removeFromTop (14.0f);

    if (patch.notes.isNotEmpty() && d.getHeight() > 40.0f)
    {
        label ("NOTES");
        g.setColour (col::textDim);
        g.setFont (uiFont (12.0f));
        g.drawFittedText (patch.notes, d.toNearestInt(), juce::Justification::topLeft, juce::jmax (1, (int) (d.getHeight() / 16.0f)), 1.0f);
    }
}

void PresetBrowser::patchChanged()
{
    if (! isVisible())
        return;
    syncSelection();
    updateButtons();
    repaint();
}

void PresetBrowser::refresh()
{
    ctx.proc.presets.rescan();
    const auto& all = ctx.proc.presets.presets();

    const juce::String previous = juce::isPositiveAndBelow (category, categories.size()) ? categories[category] : juce::String();
    categories.clear();
    counts.clear();
    categories.add ("All");
    counts.add (all.size());
    for (const auto& name : ctx.proc.presets.categories())
    {
        int n = 0;
        for (const auto& p : all)
            if (p.category == name) ++n;
        categories.add (name);
        counts.add (n);
    }
    category = juce::jmax (0, categories.indexOf (previous));

    categoryList->updateContent();
    categoryList->selectQuietly (category);
    applyFilter();
    updateButtons();
}

void PresetBrowser::applyFilter()
{
    const auto& all = ctx.proc.presets.presets();
    const juce::String wanted = juce::isPositiveAndBelow (category, categories.size()) && category > 0 ? categories[category] : juce::String();
    const juce::String text = search.getText().trim();

    shownPresets.clearQuick();
    for (int i = 0; i < all.size(); ++i)
    {
        const auto& p = all.getReference (i);
        if (wanted.isNotEmpty() && p.category != wanted)
            continue;
        if (text.isNotEmpty() && ! (p.name.containsIgnoreCase (text) || p.category.containsIgnoreCase (text) || p.author.containsIgnoreCase (text)))
            continue;
        shownPresets.add (i);
    }

    presetList->updateContent();
    presetList->repaint();
    syncSelection();
    repaint();
}

void PresetBrowser::syncSelection()
{
    const int row = shownPresets.indexOf (ctx.proc.currentPresetIndex());
    presetList->selectQuietly (row);
    if (row >= 0)
        presetList->scrollToEnsureRowIsOnscreen (row);
}

void PresetBrowser::updateButtons()
{
    const int i = ctx.proc.currentPresetIndex();
    const auto& all = ctx.proc.presets.presets();
    const bool user = juce::isPositiveAndBelow (i, all.size()) && ! all.getReference (i).factory;
    confirmingDelete = false;
    deleteButton.setButtonText ("DELETE");
    deleteButton.lit = false;
    deleteButton.setEnabled (user);
    revealButton.setEnabled (user);
    deleteButton.repaint();
}

// =============================================================================================
SaveDialog::SaveDialog (UiContext& c) : ctx (c)
{
    for (auto* box : { &nameBox, &categoryBox, &authorBox })
    {
        styleBox (*box);
        box->setInputRestrictions (64);
        box->onReturnKey = [this] { commit(); };
        box->onEscapeKey = [this] { close(); };
        box->onTextChange = [this] { updateNote(); };
        addAndMakeVisible (*box);
    }
    nameBox.setTextToShowWhenEmpty ("Name", col::textFaint);
    categoryBox.setTextToShowWhenEmpty ("User", col::textFaint);
    authorBox.setTextToShowWhenEmpty ("Your name", col::textFaint);

    categories.filled = false;
    categories.drawIcon = [] (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour colour) { icon::chevron (g, a.withSizeKeepingCentre (9.0f, 9.0f), 3, colour, 1.4f); };
    categories.setTooltip ("Pick a category");
    categories.onClick = [this]
    {
        juce::StringArray names { "Bass", "Lead", "Pad", "Pluck", "Keys", "Strings", "Brass", "Bells", "Arp", "Sequence", "Texture", "FX", "Vocal", "Drums", "User" };
        for (const auto& existing : ctx.proc.presets.categories())
            names.addIfNotAlreadyThere (existing);
        names.removeString ("Templates");

        juce::PopupMenu m;
        juce::Component::SafePointer<SaveDialog> self (this);
        for (const auto& n : names)
            m.addItem (n, true, n == categoryBox.getText(), [self, n] { if (self != nullptr) { self->categoryBox.setText (n, true); self->updateNote(); } });
        m.showMenuAsync (menuOptions (&categories));
    };
    addAndMakeVisible (categories);

    ok.lit = true;
    for (auto* b : { &cancel, &ok })
    {
        b->textHeight = 10.0f;
        b->weight = Weight::SemiBold;
        addAndMakeVisible (*b);
    }
    cancel.onClick = [this] { close(); };
    ok.onClick = [this] { commit(); };
}

void SaveDialog::visibilityChanged()
{
    if (! isVisible())
        return;
    const auto& patch = ctx.patch();
    nameBox.setText (patch.name == "Init" ? juce::String() : patch.name, false);
    categoryBox.setText (patch.category == "Templates" ? juce::String ("User") : patch.category, false);
    // a sound that has no author yet gets the name typed here last time
    prefilledAuthor = patch.author.isNotEmpty() ? patch.author : settings::author();
    authorBox.setText (prefilledAuthor, false);
    noteIsError = false;
    updateNote();
    nameBox.grabKeyboardFocus();
}

void SaveDialog::resized()
{
    card = juce::Rectangle<int> (460, 286).withCentre ({ getWidth() / 2, getHeight() / 2 - 40 });
    const int x = card.getX() + 112, w = card.getWidth() - 132;
    nameBox.setBounds (x, card.getY() + 54, w, 30);
    categoryBox.setBounds (x, card.getY() + 94, w - 34, 30);
    categories.setBounds (x + w - 30, card.getY() + 94, 30, 30);
    authorBox.setBounds (x, card.getY() + 134, w, 30);
    ok.setBounds (card.getRight() - 116, card.getBottom() - 46, 96, 28);
    cancel.setBounds (card.getRight() - 218, card.getBottom() - 46, 96, 28);
}

void SaveDialog::paint (juce::Graphics& g)
{
    Overlay::paint (g);
    paintCard (g, "SAVE PRESET");

    const auto label = [&] (const char* text, const juce::TextEditor& box)
    {
        drawText (g, text, juce::Rectangle<float> ((float) card.getX() + 20.0f, (float) box.getY(), 90.0f, (float) box.getHeight()), col::textDim, 9.5f,
                  Weight::SemiBold, juce::Justification::centredLeft, 0.08f);
    };
    label ("NAME", nameBox);
    label ("CATEGORY", categoryBox);
    label ("AUTHOR", authorBox);

    g.setColour (noteIsError ? col::warn : col::textFaint);
    g.setFont (uiFont (11.5f));
    g.drawFittedText (note, card.getX() + 20, card.getY() + 174, card.getWidth() - 40, 46, juce::Justification::topLeft, 3, 0.9f);
}

void SaveDialog::updateNote()
{
    const juce::String name = PresetManager::legalName (nameBox.getText());
    const juce::String category = PresetManager::legalName (categoryBox.getText().isEmpty() ? juce::String ("User") : categoryBox.getText());
    const juce::File folder = Library::presetDir().getChildFile (category);

    noteIsError = false;
    if (name.isEmpty())
        note = "Presets are saved in " + tildePath (Library::presetDir());
    else if (folder.getChildFile (name + PresetManager::fileExtension()).existsAsFile())
        note = "A preset with this name is already there. Saving will replace it.";
    else
        note = "Will be saved as " + tildePath (folder.getChildFile (name + PresetManager::fileExtension()));
    repaint();
}

void SaveDialog::commit()
{
    const juce::String error = ctx.proc.saveUserPreset (nameBox.getText(), categoryBox.getText(), authorBox.getText());
    if (error.isNotEmpty())
    {
        note = error;
        noteIsError = true;
        repaint();
        return;
    }
    const juce::String typed = authorBox.getText().trim();
    if (typed.isNotEmpty() && typed != prefilledAuthor)
        settings::setAuthor (typed);
    if (ctx.showMessage)
        ctx.showMessage ("Saved \"" + ctx.proc.currentPatchName() + "\"");
    close();
}

// =============================================================================================
AboutBox::AboutBox() = default;

void AboutBox::resized()
{
    card = juce::Rectangle<int> (480, 318).withCentre ({ getWidth() / 2, getHeight() / 2 - 30 });
}

void AboutBox::paint (juce::Graphics& g)
{
    Overlay::paint (g);
    paintCard (g, {});

    auto c = card.toFloat().reduced (28.0f, 24.0f);
    icon::logo (g, c.removeFromTop (40.0f).withWidth (64.0f), col::accent);
    c.removeFromTop (10.0f);
    drawText (g, juce::String (SOLITON_PRODUCT_NAME).toUpperCase(), c.removeFromTop (30.0f), col::text, 24.0f, Weight::Bold, juce::Justification::centredLeft, 0.22f);
    drawText (g, juce::String::fromUTF8 ("Version " SOLITON_VERSION_STRING "   \xc2\xb7   " SOLITON_COMPANY_NAME), c.removeFromTop (20.0f), col::textDim, 12.0f, Weight::Medium,
              juce::Justification::centredLeft);
    c.removeFromTop (16.0f);

    static const char* const lines[] = {
        "Wavetable, sample and granular synthesizer.",
        "Three oscillators, two filters, four envelopes, four drawable LFOs,",
        "drag-and-drop modulation and eleven effects.",
        "",
        "Built with JUCE. Typeface: Inter by Rasmus Andersson, used under the",
        "SIL Open Font License. CLAP support through clap-juce-extensions.",
        "Their licences are under Licences in the menu at the top." };
    for (const char* line : lines)
        drawText (g, line, c.removeFromTop (18.0f), col::textDim, 12.0f, Weight::Regular, juce::Justification::centredLeft);

    drawText (g, "Click anywhere to close", card.toFloat().removeFromBottom (34.0f).reduced (28.0f, 0.0f), col::textFaint, 10.5f, Weight::Regular,
              juce::Justification::centredLeft);
}

// =============================================================================================
Toast::Toast()
{
    setInterceptsMouseClicks (false, false);
}

void Toast::show (const juce::String& message)
{
    auto* parent = getParentComponent();
    if (parent == nullptr || message.isEmpty())
        return;

    juce::Desktop::getInstance().getAnimator().cancelAnimation (this, false);
    text = message;
    const int w = juce::jmin (parent->getWidth() - 80, juce::roundToInt (juce::GlyphArrangement::getStringWidth (uiFont (13.0f, Weight::Medium), text)) + 44);
    setBounds ((parent->getWidth() - w) / 2, parent->getHeight() - 132, w, 36);
    setAlpha (1.0f);
    setVisible (true);
    toFront (false);
    repaint();
    startTimer (2800);
}

void Toast::timerCallback()
{
    stopTimer();
    juce::Desktop::getInstance().getAnimator().fadeOut (this, 400);
}

void Toast::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (col::menu);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (col::accent.withAlpha (0.6f));
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);
    drawText (g, text, b.reduced (14.0f, 0.0f), col::text, 13.0f, Weight::Medium);
}

} // namespace soliton
