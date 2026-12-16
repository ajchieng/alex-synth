// Soliton - the plug-in processor: connects the host (parameters, MIDI, transport, saved state)
// to the engine, and owns the patch and the preset list.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "Engine/Engine.h"
#include "History.h"
#include "Patch.h"
#include "PresetManager.h"

namespace soliton
{

inline juce::String toJuce (const std::string& s)   { return juce::String::fromUTF8 (s.data(), (int) s.size()); }

class SolitonProcessor : public juce::AudioProcessor
{
public:
    SolitonProcessor();
    ~SolitonProcessor() override;

    // ---- juce::AudioProcessor ----
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                         { return true; }

    const juce::String getName() const override             { return SOLITON_PRODUCT_NAME; }
    bool acceptsMidi() const override                       { return true; }
    bool producesMidi() const override                      { return false; }
    bool isMidiEffect() const override                      { return false; }
    bool supportsMPE() const override                       { return true; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override                           { return 1; }
    int getCurrentProgram() override                        { return 0; }
    void setCurrentProgram (int) override                   {}
    const juce::String getProgramName (int) override        { return currentPatchName(); }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- parameters ----
    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter& param (int id) noexcept     { return *params[(size_t) id]; }
    float value (int id) const noexcept                     { return raw[(size_t) id]->load (std::memory_order_relaxed); }
    void setValue (int id, float realValue);                 // one complete host gesture; message thread

    // ---- patch ----
    // Reading is safe from any thread except the audio thread; changes come from the message thread.
    Patch patch() const;
    juce::String currentPatchName() const;
    bool isModified() const noexcept                         { return modified.load (std::memory_order_relaxed); }

    void setModMatrix (const sol::ModMatrix& m);
    void setLfoShape (int lfo, const sol::LfoShape& shape);
    void setFxOrder (const sol::FxOrder& order);
    void setMacroName (int macro, const juce::String& name);
    void setPatchInfo (const juce::String& author, const juce::String& notes);

    // reference: "factory:<name>", "user:<name>" (tables) or "file:<path>" (samples).
    // All return an error message, or an empty string on success.
    juce::String setOscTable (int osc, const juce::String& reference);
    juce::String setOscSample (int osc, const juce::String& reference, bool adoptRootAndLoop);
    juce::String importWavetable (int osc, const juce::File& file);
    juce::String importSample (int osc, const juce::File& file);

    // For the wavetable editor. applyUserTable keeps the table inside the patch under that name
    // and gives it to the oscillator. previewTable only lets the oscillator play a table while
    // it is being drawn: nothing in the patch changes, and an empty pointer ends it.
    juce::String applyUserTable (int osc, const juce::String& name, sol::WavetablePtr table);
    void previewTable (int osc, sol::WavetablePtr table);
    sol::WavetablePtr previewedTable (int osc) const;        // what that oscillator is being given to play instead, if anything

    std::shared_ptr<const sol::Resources> resources() const;
    juce::String missingSample (int osc) const;              // non-empty if the patch's sample file was not found

    // ---- presets ----
    PresetManager presets;
    int  currentPresetIndex() const;                         // -1 if the patch is not in the preset list
    juce::String loadPreset (int index);                     // returns an error message, or empty
    void stepPreset (int direction);
    void initPatch();
    juce::String saveUserPreset (const juce::String& name, const juce::String& category, const juce::String& author);
    juce::String loadPresetFile (const juce::File& file);

    // Fires (asynchronously, on the message thread) whenever the patch changes.
    juce::ChangeBroadcaster patchChanged;

    // ---- undo and redo (message thread) ----
    // Covers what is done on the plug-in's own panel or from a learned controller: parameters,
    // modulation, LFO shapes, effect order, names, wavetables, samples and loading presets.
    // Automation played by the host is not part of it. A session being restored empties it.
    bool canUndo() const;
    bool canRedo() const;
    juce::String undoName() const;                           // what the next undo takes back; empty if nothing
    juce::String redoName() const;
    bool undo();
    bool redo();
    void endUndoGroup();                                     // the next change starts a new step
    void holdUndoGroup (bool mouseIsDown);                   // one press of the mouse is one step
    int  historyVersion() const noexcept                     { return historyChanges.load (std::memory_order_relaxed); }

    // ---- MIDI learn ----
    // The assignments themselves are in ControllerMap (shared by every instance).
    void learnController (int paramId);                      // the next controller that moves gets it; -1 cancels
    int  learningParam() const noexcept                      { return learnTarget.load (std::memory_order_relaxed); }
    int  learnCount() const noexcept                         { return learnEvents.load (std::memory_order_relaxed); }   // goes up with every assignment made here
    int  lastLearnedController() const noexcept              { return learnedCc.load (std::memory_order_relaxed); }
    int  lastLearnedParam() const noexcept                   { return learnedParam.load (std::memory_order_relaxed); }

    // Hands what the controllers did on the audio thread on to the parameters (and so to the
    // host and the panel). A timer calls this thirty times a second; the tests call it directly.
    void serviceControllers();

    // ---- for the editor and the tools ----
    sol::Engine& engine() noexcept                           { return *synth; }
    juce::MidiKeyboardState keyboardState;
    void panic()                                             { synth->requestPanic(); }
    std::atomic<float> uiScale { 1.0f };
    std::atomic<int>   uiTab { 0 };
    std::atomic<float> cpuLoad { 0.0f };

    // The whole sound as JSON (the preset format); with the session extras when asked.
    juce::var stateToVar (bool forSession) const;
    juce::String applyState (const juce::var& data, bool isPreset);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::shared_ptr<const sol::Resources> resolveResources (const Patch& p, juce::String* missingOut) const;
    std::shared_ptr<const sol::Resources> withPreview (std::shared_ptr<const sol::Resources> res) const;
    void sendPatchToEngine();
    void markModified();

    // undo
    struct EditScope;
    void beginEdit (const juce::String& name, const juce::String& key, bool isLoad);
    void endEdit();
    void addEdit (Edit&& edit);
    void noteParamChange (int id, float before, float after);
    void clearHistory();
    void restore (const Edit& edit, bool back);
    void gestureChanged (int parameterIndex, bool starting);

    // controllers
    bool controllerMoved (int controller, float value01, sol::ParamValues& target, bool mpe) noexcept;
    void closeControllerGestures (bool all);
    float valueForState (int id) const noexcept;

    std::unique_ptr<sol::Engine> synth;
    std::vector<juce::RangedAudioParameter*> params;
    std::vector<std::atomic<float>*> raw;

    juce::CriticalSection stateLock;                // held for the whole of any change to the patch
    mutable juce::CriticalSection patchLock;        // held briefly, to read or swap the members below
    Patch current;
    bool userPreset = false;                        // the patch came from the user's folder, not from the factory bank
    std::shared_ptr<const sol::Resources> currentResources;
    juce::String missing[sol::kNumOscs];
    std::atomic<bool> modified { false };
    std::atomic<bool> loading { false };

    int previewOsc = 0;                             // the wavetable being drawn in the editor, if any (stateLock)
    sol::WavetablePtr previewing;

    struct ParamWatcher;
    std::unique_ptr<ParamWatcher> watcher;
    std::vector<int> idOfIndex;                     // the host's parameter index -> our parameter id

    // ---- undo ----
    mutable juce::CriticalSection historyLock;
    EditHistory history;
    std::atomic<int> historyChanges { 0 };
    std::atomic<bool> restoring { false };          // an undo or redo is being put back: nothing is recorded
    std::atomic<bool> editActive { false };         // a change is being collected into pendingEdit (message thread)
    int  editDepth = 0;                             // (stateLock)
    bool clearAfterEdit = false;
    Edit pendingEdit;
    std::atomic<int> stateEpoch { 0 };              // goes up whenever a whole sound is put in place
    std::vector<float> gestureStart;                // parameter values when their gestures began (message thread)
    std::vector<char>  gestureOpen, gestureWasModified;
    std::vector<int>   gestureEpoch;
    bool controllerGesture = false;                 // the gesture being opened or closed belongs to a MIDI controller

    // ---- MIDI learn ----
    struct ControllerValue
    {
        std::atomic<float> norm { 0.0f };           // where the controller put the parameter, 0..1
        std::atomic<juce::uint32> posted { 0 }, taken { 0 };
    };
    std::unique_ptr<ControllerValue[]> controllerValues;       // one per parameter
    std::atomic<bool> controllersDirty { false };
    std::atomic<int> learnTarget { -1 }, heardController { -1 };
    std::atomic<int> learnEvents { 0 }, learnedCc { -1 }, learnedParam { -1 };
    juce::uint32 learnStarted = 0;

    // audio thread: parameters a controller has moved and the host has not been told about yet
    std::vector<int> heldIds;
    std::vector<float> heldValue;
    std::vector<char> isHeld;

    // message thread: the gestures opened for controllers
    std::vector<int> controllerOpen;
    std::vector<char> controllerIsOpen;
    std::vector<juce::uint32> controllerTouched;

    struct ControllerTimer;
    std::unique_ptr<ControllerTimer> controllerTimer;

    static constexpr int kMaxEvents = 4096;
    std::vector<sol::Event> events;
    std::vector<float> scratch;
    int scratchSize = 0;
    double lastBpm = 120.0;
    double loadSmoothed = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SolitonProcessor)
};

// Defined by the user interface (Source/UI).
juce::AudioProcessorEditor* createSolitonEditor (SolitonProcessor&);

} // namespace soliton
