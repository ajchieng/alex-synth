#include "PluginEditor.h"
#include "Plugin/Settings.h"

namespace soliton
{

// Everything in the window. Laid out at kEditorWidth x kEditorHeight; the editor scales it.
class SolitonEditor::Content : public juce::Component,
                               public juce::DragAndDropContainer,
                               public juce::FileDragAndDropTarget
{
public:
    Content (SolitonProcessor& p, SolitonEditor& e)
        : ctx (p), editor (e), header (ctx), synth (ctx), fx (ctx), matrix (ctx), keys (ctx), browser (ctx), saveDialog (ctx)
    {
        setComponentID ("solitonRoot");
        setOpaque (true);

        addAndMakeVisible (header);
        addAndMakeVisible (synth);
        addChildComponent (fx);
        addChildComponent (matrix);
        addAndMakeVisible (keys);
        addChildComponent (browser);
        addChildComponent (saveDialog);
        addChildComponent (about);
        addChildComponent (toast);

        ctx.showMessage = [this] (const juce::String& message) { toast.show (message); };
        ctx.openWavetableEditor = [this] (int osc, bool startBlank) { showWavetableEditor (osc, startBlank); };

        // one press of the mouse, anywhere in the window, is one step for undo
        addMouseListener (this, true);

        header.onTab = [this] (int i) { showTab (i); };
        header.onBrowse = [this] { showBrowser (! browser.isVisible()); };
        header.onSave = [this] { showSaveDialog (true); };
        header.onAbout = [this] { about.setVisible (true); about.toFront (true); about.grabKeyboardFocus(); };
        header.onScale = [this] (float scale)
        {
            editor.setSize (juce::roundToInt ((float) kEditorWidth * scale), juce::roundToInt ((float) kEditorHeight * scale));
            settings::setWindowScale (scale);           // a size picked from the menu is how new windows open from now on
        };

        browser.onClose = [this] { showBrowser (false); };
        browser.onSave = [this] { showSaveDialog (true); };
        saveDialog.onClose = [this] { showSaveDialog (false); };
        about.onClose = [this] { about.setVisible (false); };

        setSize (kEditorWidth, kEditorHeight);
        showTab (juce::jlimit (0, 2, p.uiTab.load()));
    }

    ~Content() override
    {
        if (keySource != nullptr)
            keySource->removeKeyListener (&keys_);
    }

    void mouseDown (const juce::MouseEvent&) override   { ctx.proc.holdUndoGroup (true); }
    void mouseUp (const juce::MouseEvent&) override     { ctx.proc.holdUndoGroup (false); }

    // As its own application there is no host to do the undoing, so the usual keys work on the
    // whole window. In a host they are the host's.
    void parentHierarchyChanged() override
    {
        if (ctx.proc.wrapperType != juce::AudioProcessor::wrapperType_Standalone)
            return;
        auto* top = getTopLevelComponent();
        if (top == this || top == keySource.getComponent())
            return;
        if (keySource != nullptr)
            keySource->removeKeyListener (&keys_);
        keySource = top;
        if (top != nullptr)
            top->addKeyListener (&keys_);
    }

    // keys that get as far as the window while the wavetable editor is open are meant for it
    // (the on-screen keyboard takes the focus when it is clicked)
    bool keyPressed (const juce::KeyPress& key) override
    {
        return tableEditor != nullptr && tableEditor->isVisible() && tableEditor->keyPressed (key);
    }

    bool handleKey (const juce::KeyPress& key)
    {
        if (tableEditor != nullptr && tableEditor->isVisible())
            return tableEditor->keyPressed (key);

        if (key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0))
        {
            ctx.undo();
            return true;
        }
        if (key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)
             || key == juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0))
        {
            ctx.redo();
            return true;
        }
        if (key == juce::KeyPress::escapeKey && ctx.proc.learningParam() >= 0)
        {
            ctx.proc.learnController (-1);
            return true;
        }
        return false;
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::bg);
    }

    void resized() override
    {
        const int w = getWidth(), h = getHeight();
        header.setBounds (0, 0, w, 52);
        const juce::Rectangle<int> page (0, 60, w, 684);
        synth.setBounds (page);
        fx.setBounds (page);
        matrix.setBounds (page);
        keys.setBounds (8, 752, w - 16, 72);
        browser.setBounds (0, 52, w, h - 52);
        saveDialog.setBounds (getLocalBounds());
        about.setBounds (getLocalBounds());
        if (tableEditor != nullptr)
            tableEditor->setBounds (0, 0, w, 748);          // the keyboard stays free, to try the wavetable out
    }

    void showTab (int index)
    {
        index = juce::jlimit (0, 2, index);
        synth.setVisible (index == 0);
        fx.setVisible (index == 1);
        matrix.setVisible (index == 2);
        header.setTab (index);
        ctx.proc.uiTab.store (index);
        if (browser.isVisible())
            showBrowser (false);
    }

    void showBrowser (bool open)
    {
        browser.setVisible (open);
        header.setBrowserOpen (open);
        if (open)
            browser.toFront (true);
    }

    void showSaveDialog (bool open)
    {
        saveDialog.setVisible (open);
        if (open)
            saveDialog.toFront (false);
        else if (browser.isVisible())
            browser.toFront (true);
    }

    void showWavetableEditor (int osc, bool startBlank)
    {
        if (browser.isVisible())
            showBrowser (false);
        closeWavetableEditor();

        tableEditor = std::make_unique<WavetableEditor> (ctx, osc, startBlank);
        tableEditor->onClose = [this] { closeWavetableEditor(); };
        tableEditor->setBounds (0, 0, getWidth(), 748);
        addAndMakeVisible (*tableEditor);
        toast.toFront (false);
        tableEditor->grabKeyboardFocus();
    }

    // The editor asks to be closed from inside one of its own buttons, so it is put aside and
    // deleted a moment later.
    void closeWavetableEditor()
    {
        if (tableEditor == nullptr)
            return;
        tableEditor->setVisible (false);
        closedEditors.push_back (std::move (tableEditor));
        juce::Component::SafePointer<Content> self (this);
        juce::MessageManager::callAsync ([self] { if (self != nullptr) self->closedEditors.clear(); });
    }

    // a modulation source was dropped (or let go of): stop highlighting the places it could go
    void dragOperationEnded (const juce::DragAndDropTarget::SourceDetails&) override
    {
        ctx.draggedSource = 0;
    }

    // presets can be dropped anywhere on the window
    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        return files.size() == 1 && files[0].endsWithIgnoreCase (PresetManager::fileExtension());
    }

    void filesDropped (const juce::StringArray& files, int, int) override
    {
        if (files.isEmpty())
            return;
        const auto error = ctx.proc.loadPresetFile (juce::File (files[0]));
        if (error.isNotEmpty())
            toast.show (error);
    }

private:
    UiContext ctx;
    SolitonEditor& editor;
    Header header;
    SynthPage synth;
    FxPage fx;
    MatrixPage matrix;
    KeyboardStrip keys;
    PresetBrowser browser;
    SaveDialog saveDialog;
    AboutBox about;
    Toast toast;
    std::unique_ptr<WavetableEditor> tableEditor;
    std::vector<std::unique_ptr<WavetableEditor>> closedEditors;

    struct Keys : public juce::KeyListener
    {
        explicit Keys (Content& c) : owner (c) {}
        bool keyPressed (const juce::KeyPress& key, juce::Component*) override   { return owner.handleKey (key); }
        Content& owner;
    };
    Keys keys_ { *this };
    juce::Component::SafePointer<juce::Component> keySource;
};

// =============================================================================================
SolitonEditor::SolitonEditor (SolitonProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
    content = std::make_unique<Content> (p, *this);
    addAndMakeVisible (*content);
    tooltips = std::make_unique<juce::TooltipWindow> (content.get(), 700);

    setWantsKeyboardFocus (false);
    setResizable (true, true);
    setResizeLimits (juce::roundToInt (kEditorWidth * 0.7f), juce::roundToInt (kEditorHeight * 0.7f), kEditorWidth * 2, kEditorHeight * 2);
    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio ((double) kEditorWidth / (double) kEditorHeight);

    const float scale = juce::jlimit (0.7f, 2.0f, p.uiScale.load());
    setSize (juce::roundToInt ((float) kEditorWidth * scale), juce::roundToInt ((float) kEditorHeight * scale));
}

SolitonEditor::~SolitonEditor()
{
    tooltips.reset();
    content.reset();
    setLookAndFeel (nullptr);
}

void SolitonEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
}

void SolitonEditor::resized()
{
    if (content == nullptr)
        return;
    const float scale = juce::jmax (0.1f, (float) getWidth() / (float) kEditorWidth);
    content->setTransform (juce::AffineTransform::scale (scale));
    content->setBounds (0, 0, kEditorWidth, kEditorHeight);
    proc.uiScale.store (scale);
}

void SolitonEditor::showTab (int index)         { content->showTab (index); }
void SolitonEditor::showBrowser (bool open)     { content->showBrowser (open); }
void SolitonEditor::showSaveDialog (bool open)  { content->showSaveDialog (open); }
void SolitonEditor::showWavetableEditor (int osc, bool startBlank)   { content->showWavetableEditor (osc, startBlank); }

juce::AudioProcessorEditor* createSolitonEditor (SolitonProcessor& p)
{
    return new SolitonEditor (p);
}

} // namespace soliton
