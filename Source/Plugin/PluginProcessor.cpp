#include "PluginProcessor.h"
#include "Controllers.h"
#include "Library.h"
#include "Settings.h"

#include <optional>

namespace soliton
{

namespace
{
    const char kStateMagic[4] = { 'S', 'L', 'T', 'N' };
    constexpr int kStateVersion = 1;

    // One host parameter from one row of the engine's parameter table.
    std::unique_ptr<juce::RangedAudioParameter> makeParameter (const sol::ParamInfo& info)
    {
        const sol::ParamInfo* pi = &info;                    // the table lives as long as the process
        const juce::ParameterID id { toJuce (info.id), 1 };
        const juce::String name = toJuce (info.name);
        const bool automatable = (info.flags & sol::kAuto) != 0;

        auto text  = [pi] (float v)                { return toJuce (pi->format (v)); };
        auto value = [pi] (const juce::String& s)  { float v = pi->def; pi->parse (s.toStdString(), v); return v; };

        switch (info.type)
        {
            case sol::PType::Float:
            {
                juce::NormalisableRange<float> range (info.min, info.max,
                    [pi] (float, float, float n) { return pi->toValue (n); },
                    [pi] (float, float, float v) { return pi->toNorm (v); },
                    [pi] (float, float, float v) { return juce::jlimit (pi->min, pi->max, v); });

                return std::make_unique<juce::AudioParameterFloat> (id, name, range, info.def,
                    juce::AudioParameterFloatAttributes()
                        .withStringFromValueFunction ([text] (float v, int) { return text (v); })
                        .withValueFromStringFunction (value)
                        .withAutomatable (automatable));
            }

            case sol::PType::Int:
                return std::make_unique<juce::AudioParameterInt> (id, name, juce::roundToInt (info.min), juce::roundToInt (info.max),
                    juce::roundToInt (info.def),
                    juce::AudioParameterIntAttributes()
                        .withStringFromValueFunction ([text] (int v, int) { return text ((float) v); })
                        .withValueFromStringFunction ([value] (const juce::String& s) { return juce::roundToInt (value (s)); })
                        .withAutomatable (automatable));

            case sol::PType::Choice:
            {
                juce::StringArray choices;
                for (const auto& c : info.choices) choices.add (toJuce (c));
                return std::make_unique<juce::AudioParameterChoice> (id, name, choices, juce::roundToInt (info.def),
                    juce::AudioParameterChoiceAttributes().withAutomatable (automatable));
            }

            case sol::PType::Bool:
                return std::make_unique<juce::AudioParameterBool> (id, name, info.def > 0.5f,
                    juce::AudioParameterBoolAttributes()
                        .withStringFromValueFunction ([] (bool on, int) { return juce::String (on ? "On" : "Off"); })
                        .withValueFromStringFunction ([value] (const juce::String& s) { return value (s) > 0.5f; })
                        .withAutomatable (automatable));
        }
        return {};
    }

    // Imported wavetables that no oscillator uses any more are dropped (each one is megabytes).
    void pruneUserTables (Patch& p)
    {
        for (auto it = p.userTables.begin(); it != p.userTables.end();)
        {
            bool used = false;
            for (const auto& o : p.osc) used = used || o.table == "user:" + it->first;
            it = used ? std::next (it) : p.userTables.erase (it);
        }
    }

    bool onMessageThread()
    {
        auto* mm = juce::MessageManager::getInstanceWithoutCreating();
        return mm != nullptr && mm->isThisTheMessageThread();
    }

    // Whether going from one patch to the other needs the wavetables and samples looked up again.
    bool sameSources (const Patch& a, const Patch& b)
    {
        for (int o = 0; o < sol::kNumOscs; ++o)
            if (a.osc[o].table != b.osc[o].table || a.osc[o].sample != b.osc[o].sample)
                return false;
        return a.userTables == b.userTables;
    }

    // "Osc A", as the parameters are named
    juce::String oscName (int osc)
    {
        return "Osc " + juce::String::charToString ((juce::juce_wchar) ('A' + osc));
    }

    constexpr juce::uint32 kLearnTimeoutMs = 30000;        // learning gives up when no controller moves for this long
    constexpr juce::uint32 kControllerRestMs = 400;        // a controller that has been still this long has finished its move
}

// Flags the patch as edited when any parameter moves. May be called on the audio thread.
struct SolitonProcessor::ParamWatcher : public juce::AudioProcessorParameter::Listener
{
    explicit ParamWatcher (SolitonProcessor& p) : owner (p)
    {
        for (auto* prm : owner.params) prm->addListener (this);
    }

    ~ParamWatcher() override
    {
        for (auto* prm : owner.params) prm->removeListener (this);
    }

    void parameterValueChanged (int, float) override
    {
        if (! owner.loading.load (std::memory_order_relaxed))
            owner.modified.store (true, std::memory_order_relaxed);
    }

    void parameterGestureChanged (int index, bool starting) override   { owner.gestureChanged (index, starting); }

    SolitonProcessor& owner;
};

// Thirty times a second on the message thread: passes on what the MIDI controllers did.
struct SolitonProcessor::ControllerTimer : public juce::Timer
{
    explicit ControllerTimer (SolitonProcessor& p) : owner (p)   { startTimerHz (30); }
    ~ControllerTimer() override                                  { stopTimer(); }
    void timerCallback() override                                { owner.serviceControllers(); }

    SolitonProcessor& owner;
};

// Collects everything one action changes into a single undo step. Made right after stateLock
// has been taken; an action that calls another one that has its own scope is still one step.
struct SolitonProcessor::EditScope
{
    EditScope (SolitonProcessor& p, const juce::String& name, const juce::String& key, bool isLoad = false) : owner (p)
    {
        owner.beginEdit (name, key, isLoad);
    }

    ~EditScope()   { owner.endEdit(); }

    SolitonProcessor& owner;
    JUCE_DECLARE_NON_COPYABLE (EditScope)
};

// =============================================================================================
juce::AudioProcessorValueTreeState::ParameterLayout SolitonProcessor::createLayout()
{
    // Grouped for hosts that show parameters as a tree. Hosts identify a parameter by its id, so
    // the order here can change between versions without breaking saved automation.
    std::vector<std::pair<std::string, std::unique_ptr<juce::AudioProcessorParameterGroup>>> groups;

    for (const auto& info : sol::paramTable())
    {
        juce::AudioProcessorParameterGroup* group = nullptr;
        for (auto& g : groups)
            if (g.first == info.group) { group = g.second.get(); break; }

        if (group == nullptr)
        {
            const juce::String name = toJuce (info.group);
            groups.emplace_back (info.group, std::make_unique<juce::AudioProcessorParameterGroup> (
                                                 name.toLowerCase().replaceCharacter (' ', '_'), name, " | "));
            group = groups.back().second.get();
        }
        group->addChild (makeParameter (info));
    }

    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (auto& g : groups) layout.add (std::move (g.second));
    return layout;
}

SolitonProcessor::SolitonProcessor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SolitonParameters", createLayout()),
      synth (std::make_unique<sol::Engine>())
{
    const auto& table = sol::paramTable();
    params.resize ((size_t) sol::kNumParams);
    raw.resize ((size_t) sol::kNumParams);
    for (int i = 0; i < sol::kNumParams; ++i)
    {
        const juce::String id = toJuce (table[(size_t) i].id);
        params[(size_t) i] = apvts.getParameter (id);
        raw[(size_t) i] = apvts.getRawParameterValue (id);
        jassert (params[(size_t) i] != nullptr && raw[(size_t) i] != nullptr);
    }

    idOfIndex.assign ((size_t) getParameters().size(), -1);
    for (int i = 0; i < sol::kNumParams; ++i)
    {
        const int index = params[(size_t) i]->getParameterIndex();
        if (juce::isPositiveAndBelow (index, (int) idOfIndex.size()))
            idOfIndex[(size_t) index] = i;
    }

    const auto n = (size_t) sol::kNumParams;
    gestureStart.assign (n, 0.0f);
    gestureOpen.assign (n, 0);
    gestureWasModified.assign (n, 0);
    gestureEpoch.assign (n, 0);

    controllerValues = std::make_unique<ControllerValue[]> (n);
    heldIds.reserve (n);
    heldValue.assign (n, 0.0f);
    isHeld.assign (n, 0);
    controllerOpen.reserve (n);
    controllerIsOpen.assign (n, 0);
    controllerTouched.assign (n, 0);
    ControllerMap::shared();                        // reads the settings file now, not on the audio thread

    events.resize ((size_t) kMaxEvents);
    watcher = std::make_unique<ParamWatcher> (*this);
    uiScale.store (settings::windowScale());        // a saved session brings its own

    currentResources = resolveResources (current, missing);
    sendPatchToEngine();
    controllerTimer = std::make_unique<ControllerTimer> (*this);
}

SolitonProcessor::~SolitonProcessor()
{
    controllerTimer.reset();
    if (onMessageThread())
        closeControllerGestures (true);
    watcher.reset();
}

// =============================================================================================
void SolitonProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synth->prepare (sampleRate);
    scratchSize = juce::jmax (1024, samplesPerBlock);
    scratch.assign ((size_t) scratchSize * 2, 0.0f);
    loadSmoothed = 0.0;
    cpuLoad.store (0.0f);
    sendPatchToEngine();
}

void SolitonProcessor::releaseResources()
{
    synth->requestReset();
}

void SolitonProcessor::reset()
{
    synth->requestReset();
}

bool SolitonProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

double SolitonProcessor::getTailLengthSeconds() const
{
    return synth->tailSeconds();
}

void SolitonProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const auto startTicks = juce::Time::getHighResolutionTicks();
    const int n = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    keyboardState.processNextMidiBuffer (midi, 0, n, true);       // adds notes clicked on the on-screen keyboard

    // ---- parameters ----
    auto& target = synth->params();
    for (int i = 0; i < sol::kNumParams; ++i)
        target.v[i] = raw[(size_t) i]->load (std::memory_order_relaxed);

    // What a MIDI controller has just set stays set until the parameter itself has caught up
    // (that happens on the message thread, a moment later).
    for (size_t k = 0; k < heldIds.size();)
    {
        const int id = heldIds[k];
        const auto& c = controllerValues[(size_t) id];
        if (c.taken.load (std::memory_order_acquire) == c.posted.load (std::memory_order_relaxed))
        {
            isHeld[(size_t) id] = 0;
            heldIds[k] = heldIds.back();
            heldIds.pop_back();
        }
        else
        {
            target.v[id] = heldValue[(size_t) id];
            ++k;
        }
    }
    const bool mpe = target.v[sol::pid::MpeOn] > 0.5f;

    // ---- MIDI ----
    int numEvents = 0;
    auto push = [&] (int offset, sol::Event::Type type, int channel, int number, float v, bool essential)
    {
        // when a flood of controller data fills the list, there is still room to stop notes
        if (numEvents >= (essential ? kMaxEvents : kMaxEvents - 512))
            return;
        auto& e = events[(size_t) numEvents++];
        e.offset = juce::jlimit (0, juce::jmax (0, n - 1), offset);
        e.type = type;
        e.channel = (uint8_t) juce::jlimit (0, 15, channel);
        e.number = (uint8_t) juce::jlimit (0, 127, number);
        e.value = v;
    };

    for (const auto meta : midi)
    {
        if (meta.numBytes > 3)                                    // system exclusive: nothing for us
            continue;
        const auto msg = meta.getMessage();
        const int ch = msg.getChannel() - 1, at = meta.samplePosition;

        if (msg.isNoteOn())                 push (at, sol::Event::NoteOn, ch, msg.getNoteNumber(), msg.getFloatVelocity(), false);
        else if (msg.isNoteOff())           push (at, sol::Event::NoteOff, ch, msg.getNoteNumber(), msg.getFloatVelocity(), true);
        else if (msg.isPitchWheel())
        {
            const int w = msg.getPitchWheelValue() - 8192;
            push (at, sol::Event::PitchBend, ch, 0, w >= 0 ? (float) w / 8191.0f : (float) w / 8192.0f, false);
        }
        else if (msg.isChannelPressure())   push (at, sol::Event::ChannelPressure, ch, 0, (float) msg.getChannelPressureValue() / 127.0f, false);
        else if (msg.isAftertouch())        push (at, sol::Event::PolyPressure, ch, msg.getNoteNumber(), (float) msg.getAfterTouchValue() / 127.0f, false);
        else if (msg.isController())
        {
            const int cc = msg.getControllerNumber();
            const float v = (float) msg.getControllerValue() / 127.0f;
            if (! controllerMoved (cc, v, target, mpe))               // a learned controller moves its parameter and nothing else
                push (at, sol::Event::Controller, ch, cc, v, cc == 64 || cc == 120 || cc == 123);
        }
    }
    midi.clear();

    // ---- transport ----
    sol::Transport transport;
    if (auto* head = getPlayHead())
    {
        if (const auto position = head->getPosition())
        {
            if (const auto bpm = position->getBpm(); bpm.hasValue() && *bpm > 1.0) lastBpm = *bpm;
            if (const auto ppq = position->getPpqPosition(); ppq.hasValue())
            {
                transport.ppq = *ppq;
                transport.playing = position->getIsPlaying();
            }
        }
    }
    transport.bpm = lastBpm;

    // ---- audio ----
    // Stereo renders straight into the host's buffer. Mono (or no output at all) renders into
    // our own buffers a piece at a time and is folded down.
    const bool direct = numChannels >= 2;
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    int pos = 0, ev = 0;

    while (pos < n)
    {
        const int len = direct ? n - pos : juce::jmin (n - pos, scratchSize);
        if (len <= 0)
            break;                                                // not prepared

        int evEnd = ev;
        while (evEnd < numEvents && events[(size_t) evEnd].offset < pos + len)
            events[(size_t) evEnd++].offset -= pos;

        float* l = direct ? buffer.getWritePointer (0) + pos : scratch.data();
        float* r = direct ? buffer.getWritePointer (1) + pos : scratch.data() + scratchSize;
        synth->process (l, r, len, events.data() + ev, evEnd - ev, transport);

        if (! direct && numChannels == 1)
        {
            float* out = buffer.getWritePointer (0) + pos;
            for (int i = 0; i < len; ++i) out[i] = 0.5f * (l[i] + r[i]);
        }

        if (transport.playing)
            transport.ppq += (double) len * transport.bpm / (60.0 * sr);
        pos += len;
        ev = evEnd;
    }

    if (pos < n)
        buffer.clear (pos, n - pos);
    for (int c = 2; c < numChannels; ++c)
        buffer.clear (c, 0, n);

    // ---- CPU meter ----
    if (n > 0)
    {
        const double seconds = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - startTicks);
        const double load = seconds * sr / (double) n;
        loadSmoothed += (load - loadSmoothed) * (load > loadSmoothed ? 0.3 : 0.02);
        cpuLoad.store ((float) loadSmoothed, std::memory_order_relaxed);
    }
}

void SolitonProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);
    midi.clear();
    buffer.clear();
    synth->requestPanic();                                        // nothing is left hanging when the bypass ends
    cpuLoad.store (0.0f, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* SolitonProcessor::createEditor()
{
    return createSolitonEditor (*this);
}

// =============================================================================================
// Parameters and patch
// =============================================================================================
void SolitonProcessor::setValue (int id, float realValue)
{
    auto& p = param (id);
    const float norm = p.convertTo0to1 (realValue);
    if (std::abs (norm - p.getValue()) < 1.0e-7f)
        return;
    p.beginChangeGesture();
    p.setValueNotifyingHost (norm);
    p.endChangeGesture();
}

Patch SolitonProcessor::patch() const
{
    const juce::ScopedLock sl (patchLock);
    return current;
}

juce::String SolitonProcessor::currentPatchName() const
{
    const juce::ScopedLock sl (patchLock);
    return current.name;
}

std::shared_ptr<const sol::Resources> SolitonProcessor::resources() const
{
    const juce::ScopedLock sl (patchLock);
    return currentResources;
}

juce::String SolitonProcessor::missingSample (int osc) const
{
    const juce::ScopedLock sl (patchLock);
    return missing[juce::jlimit (0, sol::kNumOscs - 1, osc)];
}

void SolitonProcessor::markModified()
{
    modified.store (true);
    patchChanged.sendChangeMessage();
    if (onMessageThread())
        updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true));
}

void SolitonProcessor::sendPatchToEngine()
{
    const juce::ScopedLock state (stateLock);
    sol::ModMatrix matrix;
    sol::LfoShapes shapes;
    sol::FxOrder order;
    std::shared_ptr<const sol::Resources> res;
    {
        const juce::ScopedLock sl (patchLock);
        matrix = current.matrix;
        shapes = current.lfos;
        order = current.fxOrder;
        res = currentResources;
    }
    synth->setModMatrix (matrix);
    synth->setLfoShapes (shapes);
    synth->setFxOrder (order);
    synth->setResources (withPreview (std::move (res)));
}

void SolitonProcessor::setModMatrix (const sol::ModMatrix& m)
{
    const juce::ScopedLock state (stateLock);
    const EditScope scope (*this, "Modulation", "matrix");
    {
        const juce::ScopedLock sl (patchLock);
        current.matrix = m;
    }
    synth->setModMatrix (m);
    markModified();
}

void SolitonProcessor::setLfoShape (int lfo, const sol::LfoShape& shape)
{
    if (! juce::isPositiveAndBelow (lfo, sol::kNumLfos) || shape.numPoints < 2)
        return;
    const juce::ScopedLock state (stateLock);
    const EditScope scope (*this, "LFO " + juce::String (lfo + 1) + " Shape", "lfo" + juce::String (lfo));
    sol::LfoShapes shapes;
    {
        const juce::ScopedLock sl (patchLock);
        current.lfos.shape[lfo] = shape;
        shapes = current.lfos;
    }
    synth->setLfoShapes (shapes);
    markModified();
}

void SolitonProcessor::setFxOrder (const sol::FxOrder& order)
{
    if (! order.isValid())
        return;
    const juce::ScopedLock state (stateLock);
    const EditScope scope (*this, "Effect Order", "fx");
    {
        const juce::ScopedLock sl (patchLock);
        current.fxOrder = order;
    }
    synth->setFxOrder (order);
    markModified();
}

void SolitonProcessor::setMacroName (int macro, const juce::String& name)
{
    if (! juce::isPositiveAndBelow (macro, sol::kNumMacros))
        return;
    const juce::ScopedLock state (stateLock);
    const EditScope scope (*this, "Macro " + juce::String (macro + 1) + " Name", "macroName" + juce::String (macro));
    {
        const juce::ScopedLock sl (patchLock);
        const juce::String clean = name.trim().substring (0, 24);
        current.macroName[macro] = clean.isEmpty() ? "MACRO " + juce::String (macro + 1) : clean;
    }
    markModified();
}

void SolitonProcessor::setPatchInfo (const juce::String& author, const juce::String& notes)
{
    const juce::ScopedLock state (stateLock);
    const EditScope scope (*this, "Author and Notes", "info");
    {
        const juce::ScopedLock sl (patchLock);
        current.author = author;
        current.notes = notes;
    }
    markModified();
}

// ---------------------------------------------------------------------------------------------
std::shared_ptr<const sol::Resources> SolitonProcessor::resolveResources (const Patch& p, juce::String* missingOut) const
{
    auto& library = Library::instance();
    auto res = std::make_shared<sol::Resources>();

    for (int o = 0; o < sol::kNumOscs; ++o)
    {
        // wavetable: one that came with the patch, or one of ours; never nothing
        sol::WavetablePtr table;
        const juce::String& t = p.osc[o].table;
        if (t.startsWith ("user:"))
        {
            const auto it = p.userTables.find (t.substring (5));
            if (it != p.userTables.end()) table = it->second;
        }
        else if (t.startsWith ("factory:"))
            table = library.factoryTable (t.substring (8));
        if (table == nullptr)
            table = library.factoryTable ("Basic Shapes");
        res->table[o] = table;

        // sample: a file that has gone missing leaves the oscillator silent, and the editor says why
        sol::SamplePtr sample;
        juce::String problem;
        const juce::String& s = p.osc[o].sample;
        if (s.startsWith ("file:"))
        {
            const juce::String path = s.substring (5);
            juce::String error;
            if (juce::File::isAbsolutePath (path))
                sample = library.sampleFromFile (juce::File (path), error);
            if (sample == nullptr)
                problem = path.fromLastOccurrenceOf ("/", false, false).fromLastOccurrenceOf ("\\", false, false);
        }
        else if (s.startsWith ("factory:"))
            sample = library.factorySample (s.substring (8));
        if (sample == nullptr && problem.isEmpty())
            sample = library.factorySample ("Analog Strings");
        res->sample[o] = sample;

        if (missingOut != nullptr)
            missingOut[o] = problem;
    }
    return res;
}

juce::String SolitonProcessor::setOscTable (int osc, const juce::String& reference)
{
    if (! juce::isPositiveAndBelow (osc, sol::kNumOscs))
        return "No such oscillator.";

    const juce::ScopedLock state (stateLock);
    const EditScope scope (*this, oscName (osc) + " Wavetable", "table" + juce::String (osc));
    Patch p = patch();

    const bool known = reference.startsWith ("user:")    ? p.userTables.count (reference.substring (5)) > 0
                     : reference.startsWith ("factory:") ? sol::findFactoryTable (reference.substring (8).toStdString()) >= 0
                                                         : false;
    if (! known)
        return "Wavetable not found: " + reference.fromFirstOccurrenceOf (":", false, false);

    p.osc[osc].table = reference;
    pruneUserTables (p);
    juce::String problems[sol::kNumOscs];
    auto res = resolveResources (p, problems);
    {
        const juce::ScopedLock sl (patchLock);
        current.osc[osc].table = reference;
        current.userTables = p.userTables;
        currentResources = res;
    }
    synth->setResources (withPreview (std::move (res)));
    markModified();
    return {};
}

juce::String SolitonProcessor::importWavetable (int osc, const juce::File& file)
{
    if (! juce::isPositiveAndBelow (osc, sol::kNumOscs))
        return "No such oscillator.";

    juce::String error;
    auto table = Library::instance().tableFromFile (file, error);
    if (table == nullptr)
        return error.isEmpty() ? "Could not read " + file.getFileName() : error;

    juce::String name = file.getFileNameWithoutExtension().trim().substring (0, 48);
    if (name.isEmpty()) name = "Imported";

    return applyUserTable (osc, name, std::move (table));
}

juce::String SolitonProcessor::applyUserTable (int osc, const juce::String& name, sol::WavetablePtr table)
{
    if (! juce::isPositiveAndBelow (osc, sol::kNumOscs))
        return "No such oscillator.";
    if (table == nullptr)
        return "There is no wavetable to use.";

    juce::String clean = name.trim().substring (0, 48).trim();
    if (clean.isEmpty()) clean = "My Wavetable";

    const juce::ScopedLock state (stateLock);
    const EditScope scope (*this, oscName (osc) + " Wavetable", "table" + juce::String (osc));
    {
        // every oscillator that plays a table of this name gets the new one
        const juce::ScopedLock sl (patchLock);
        current.userTables[clean] = std::move (table);
    }
    return setOscTable (osc, "user:" + clean);
}

void SolitonProcessor::previewTable (int osc, sol::WavetablePtr table)
{
    if (! juce::isPositiveAndBelow (osc, sol::kNumOscs))
        return;

    const juce::ScopedLock state (stateLock);
    if (table == nullptr && previewing == nullptr)
        return;
    previewOsc = osc;
    previewing = std::move (table);
    synth->setResources (withPreview (resources()));
}

sol::WavetablePtr SolitonProcessor::previewedTable (int osc) const
{
    const juce::ScopedLock state (stateLock);
    return osc == previewOsc ? previewing : nullptr;
}

std::shared_ptr<const sol::Resources> SolitonProcessor::withPreview (std::shared_ptr<const sol::Resources> res) const
{
    if (previewing == nullptr || res == nullptr)
        return res;
    auto copy = std::make_shared<sol::Resources> (*res);
    copy->table[previewOsc] = previewing;
    return copy;
}

juce::String SolitonProcessor::setOscSample (int osc, const juce::String& reference, bool adoptRootAndLoop)
{
    if (! juce::isPositiveAndBelow (osc, sol::kNumOscs))
        return "No such oscillator.";

    const juce::ScopedLock state (stateLock);
    const EditScope scope (*this, oscName (osc) + " Sample", "sample" + juce::String (osc));
    Patch p = patch();
    p.osc[osc].sample = reference;

    juce::String problems[sol::kNumOscs];
    auto res = resolveResources (p, problems);
    const sol::SamplePtr sample = res->sample[osc];
    if (sample == nullptr || problems[osc].isNotEmpty()
         || (reference.startsWith ("factory:") && sol::findFactorySample (reference.substring (8).toStdString()) < 0))
        return "Could not load " + (problems[osc].isNotEmpty() ? problems[osc] : reference.fromFirstOccurrenceOf (":", false, false));

    {
        const juce::ScopedLock sl (patchLock);
        current.osc[osc].sample = reference;
        currentResources = res;
        for (int o = 0; o < sol::kNumOscs; ++o) missing[o] = problems[o];
    }
    synth->setResources (withPreview (std::move (res)));

    if (adoptRootAndLoop)
    {
        // play the new sample the way it was made to be played
        setValue (sol::oscParam (osc, sol::OscP::SmpRoot), sample->rootNote);
        setValue (sol::oscParam (osc, sol::OscP::SmpLoop), (float) (sample->loopable ? sol::LoopMode::Forward : sol::LoopMode::OneShot));
        setValue (sol::oscParam (osc, sol::OscP::SmpLoopStart), 0.0f);
        setValue (sol::oscParam (osc, sol::OscP::SmpLoopEnd), 1.0f);
    }
    markModified();
    return {};
}

juce::String SolitonProcessor::importSample (int osc, const juce::File& file)
{
    juce::String error;
    if (Library::instance().sampleFromFile (file, error) == nullptr)
        return error.isEmpty() ? "Could not read " + file.getFileName() : error;
    return setOscSample (osc, "file:" + file.getFullPathName(), true);
}

// =============================================================================================
// State and presets
// =============================================================================================
juce::var SolitonProcessor::stateToVar (bool forSession) const
{
    float values[sol::kNumParams];
    for (int i = 0; i < sol::kNumParams; ++i)
        values[i] = valueForState (i);

    juce::var root;
    {
        const juce::ScopedLock sl (patchLock);
        root = current.toVar (values);
    }

    if (forSession)
    {
        auto* session = new juce::DynamicObject();
        session->setProperty ("modified", modified.load());
        {
            const juce::ScopedLock sl (patchLock);
            session->setProperty ("userPreset", userPreset);
        }
        session->setProperty ("uiScale", (double) uiScale.load());
        session->setProperty ("uiTab", uiTab.load());
        root.getDynamicObject()->setProperty ("session", juce::var (session));
    }
    return root;
}

juce::String SolitonProcessor::applyState (const juce::var& data, bool isPreset)
{
    Patch p;
    float values[sol::kNumParams];
    juce::String error;
    if (! Patch::fromVar (data, p, values, error))
        return error;

    // Find the wavetables and samples first (that can take a moment), so the switch itself is quick.
    juce::String problems[sol::kNumOscs];
    pruneUserTables (p);
    auto res = resolveResources (p, problems);

    const juce::ScopedLock state (stateLock);
    std::optional<EditScope> scope;
    if (isPreset)
        scope.emplace (*this, "Load", "load", true);    // a session coming back is not a step to undo

    const bool recording = editActive.load();
    float before[sol::kNumParams];
    for (int i = 0; i < sol::kNumParams; ++i)
        before[i] = value (i);

    loading.store (true);
    ++stateEpoch;
    previewing = nullptr;
    synth->requestPanic();                              // notes of the old sound do not morph into the new one
    {
        const juce::ScopedLock sl (patchLock);
        current = std::move (p);
        currentResources = std::move (res);
        for (int o = 0; o < sol::kNumOscs; ++o) missing[o] = problems[o];
    }
    sendPatchToEngine();

    for (int i = 0; i < sol::kNumParams; ++i)
    {
        // MPE is about the controller in front of you, not about the sound: a preset leaves it
        // alone, a saved session brings it back
        if (isPreset && (i == sol::pid::MpeOn || i == sol::pid::MpeBend))
            continue;

        auto& prm = param (i);
        const float norm = prm.convertTo0to1 (values[i]);
        if (! juce::exactlyEqual (norm, prm.getValue()))
            prm.setValueNotifyingHost (norm);
    }

    bool wasModified = false, fromUserFolder = false;
    if (! isPreset)
    {
        const juce::var session = data["session"];
        if (session.isObject())
        {
            wasModified = (bool) session.getProperty ("modified", false);
            fromUserFolder = (bool) session.getProperty ("userPreset", false);
            uiScale.store (juce::jlimit (0.5f, 3.0f, (float) (double) session.getProperty ("uiScale", 1.0)));
            uiTab.store (juce::jlimit (0, 2, (int) session.getProperty ("uiTab", 0)));
        }
    }

    {
        const juce::ScopedLock sl (patchLock);
        userPreset = fromUserFolder;                    // loadPreset and the like correct this for what they loaded
    }
    modified.store (wasModified);
    loading.store (false);

    if (recording)
        for (int i = 0; i < sol::kNumParams; ++i)
            if (const float now = value (i); ! juce::exactlyEqual (before[i], now))
                noteParamChange (i, before[i], now);
    if (! isPreset)
        clearHistory();

    patchChanged.sendChangeMessage();
    return {};
}

void SolitonProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const juce::String json = juce::JSON::toString (stateToVar (true), true);

    destData.reset();
    juce::MemoryOutputStream out (destData, false);
    out.write (kStateMagic, sizeof (kStateMagic));
    out.writeInt (kStateVersion);
    {
        juce::GZIPCompressorOutputStream zip (out, 6);
        zip.write (json.toRawUTF8(), json.getNumBytesAsUTF8());
    }
    out.flush();
}

void SolitonProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    juce::String json;
    const auto* bytes = static_cast<const char*> (data);

    if (sizeInBytes > 8 && std::memcmp (bytes, kStateMagic, sizeof (kStateMagic)) == 0)
    {
        juce::MemoryInputStream in (bytes + 8, (size_t) sizeInBytes - 8, false);
        juce::GZIPDecompressorInputStream unzip (in);
        json = unzip.readEntireStreamAsString();
    }
    else
        json = juce::String::fromUTF8 (bytes, sizeInBytes);          // a preset file, as plain text

    juce::var parsed;
    if (juce::JSON::parse (json, parsed).wasOk())
        applyState (parsed, false);
}

// ---------------------------------------------------------------------------------------------
int SolitonProcessor::currentPresetIndex() const
{
    const juce::ScopedLock sl (patchLock);
    return presets.indexOf (current.name, current.category, userPreset);
}

juce::String SolitonProcessor::loadPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, presets.presets().size()))
        return "No such preset.";

    const PresetInfo info = presets.presets().getReference (index);
    juce::String error;
    const juce::var data = presets.load (info, error);
    if (error.isNotEmpty())
        return error;

    const juce::ScopedLock state (stateLock);
    const EditScope scope (*this, "Load", "load", true);
    error = applyState (data, true);
    if (error.isEmpty())
    {
        // the name and category shown in the browser win over whatever the file says inside
        const juce::ScopedLock sl (patchLock);
        current.name = info.name;
        current.category = info.category;
        userPreset = ! info.factory;
    }
    return error;
}

void SolitonProcessor::stepPreset (int direction)
{
    const int n = presets.presets().size();
    if (n == 0)
        return;
    int i = currentPresetIndex();
    i = i < 0 ? (direction > 0 ? 0 : n - 1) : (i + (direction > 0 ? 1 : n - 1)) % n;
    loadPreset (i);
}

void SolitonProcessor::initPatch()
{
    const Patch init;
    const sol::ParamValues defaults;
    applyState (init.toVar (defaults.v), true);
}

// =============================================================================================
// Undo and redo
// =============================================================================================
void SolitonProcessor::beginEdit (const juce::String& name, const juce::String& key, bool isLoad)
{
    // the caller holds stateLock
    if (editDepth++ > 0)
        return;

    const bool here = onMessageThread();
    clearAfterEdit = isLoad && ! here;                  // a sound switched from another thread is not a step to go back through
    if (! here || restoring.load())
        return;

    pendingEdit = Edit();
    pendingEdit.name = name;
    pendingEdit.key = key;
    pendingEdit.isLoad = isLoad;
    {
        const juce::ScopedLock sl (patchLock);
        pendingEdit.patchBefore = current;
        pendingEdit.userBefore = userPreset;
    }
    pendingEdit.modifiedBefore = modified.load();
    editActive.store (true);
}

void SolitonProcessor::endEdit()
{
    if (--editDepth > 0)
        return;

    if (! editActive.exchange (false))
    {
        if (std::exchange (clearAfterEdit, false))
            clearHistory();
        return;
    }

    Edit e = std::move (pendingEdit);
    pendingEdit = Edit();
    {
        const juce::ScopedLock sl (patchLock);
        e.patchAfter = current;
        e.userAfter = userPreset;
    }
    e.modifiedAfter = modified.load();

    const bool patchMoved = ! e.patchBefore.sameAs (e.patchAfter);
    if (! patchMoved && e.params.empty() && e.userBefore == e.userAfter)
        return;                                         // nothing happened (the action failed, or changed nothing)

    e.hasPatch = e.isLoad || patchMoved;
    if (e.isLoad)
        e.name = "Load " + e.patchAfter.name;
    if (! e.hasPatch)
        e.patchBefore = e.patchAfter = Patch();
    addEdit (std::move (e));
}

void SolitonProcessor::noteParamChange (int id, float before, float after)
{
    for (auto& c : pendingEdit.params)
        if (c.id == id)
        {
            c.after = after;
            return;
        }
    pendingEdit.params.push_back ({ id, before, after });
}

void SolitonProcessor::addEdit (Edit&& edit)
{
    {
        const juce::ScopedLock sl (historyLock);
        history.add (std::move (edit));
    }
    ++historyChanges;
}

void SolitonProcessor::clearHistory()
{
    {
        const juce::ScopedLock sl (historyLock);
        history.clear();
    }
    ++historyChanges;
}

// A gesture is one move of a control on the panel, or of a learned controller: press, turn,
// let go. Whatever it changed is one step, recorded when it ends.
void SolitonProcessor::gestureChanged (int parameterIndex, bool starting)
{
    if (! onMessageThread() || ! juce::isPositiveAndBelow (parameterIndex, (int) idOfIndex.size()))
        return;
    const int id = idOfIndex[(size_t) parameterIndex];
    if (id < 0)
        return;
    const auto at = (size_t) id;

    if (starting)
    {
        gestureStart[at] = value (id);
        gestureWasModified[at] = modified.load() ? 1 : 0;
        gestureEpoch[at] = stateEpoch.load();
        gestureOpen[at] = 1;
        return;
    }

    if (! std::exchange (gestureOpen[at], (char) 0))
        return;

    const float before = gestureStart[at], after = value (id);
    if (juce::exactlyEqual (before, after) || restoring.load() || loading.load()
         || gestureEpoch[at] != stateEpoch.load())      // the whole sound changed underneath: not this control's doing
        return;

    if (editActive.load())
    {
        noteParamChange (id, before, after);            // part of a larger change that is being collected
        return;
    }

    Edit e;
    e.name = toJuce (sol::paramInfo (id).name);
    e.key = "p" + juce::String (id);
    e.params.push_back ({ id, before, after });
    e.modifiedBefore = gestureWasModified[at] != 0;
    e.modifiedAfter = modified.load();
    e.sticky = controllerGesture;
    addEdit (std::move (e));
}

bool SolitonProcessor::canUndo() const      { const juce::ScopedLock sl (historyLock); return history.canUndo(); }
bool SolitonProcessor::canRedo() const      { const juce::ScopedLock sl (historyLock); return history.canRedo(); }
juce::String SolitonProcessor::undoName() const   { const juce::ScopedLock sl (historyLock); return history.undoName(); }
juce::String SolitonProcessor::redoName() const   { const juce::ScopedLock sl (historyLock); return history.redoName(); }

void SolitonProcessor::endUndoGroup()
{
    const juce::ScopedLock sl (historyLock);
    history.endGroup();
}

void SolitonProcessor::holdUndoGroup (bool mouseIsDown)
{
    const juce::ScopedLock sl (historyLock);
    history.hold (mouseIsDown);
}

bool SolitonProcessor::undo()
{
    if (! onMessageThread())
        return false;
    closeControllerGestures (true);             // a controller that has only just moved is the newest step
    Edit e;
    {
        const juce::ScopedLock sl (historyLock);
        if (! history.takeUndo (e))
            return false;
    }
    restore (e, true);
    ++historyChanges;
    return true;
}

bool SolitonProcessor::redo()
{
    if (! onMessageThread())
        return false;
    closeControllerGestures (true);             // (and, being a new change, leaves nothing to redo)
    Edit e;
    {
        const juce::ScopedLock sl (historyLock);
        if (! history.takeRedo (e))
            return false;
    }
    restore (e, false);
    ++historyChanges;
    return true;
}

void SolitonProcessor::restore (const Edit& e, bool back)
{
    const juce::ScopedLock state (stateLock);
    restoring.store (true);
    ++stateEpoch;

    if (e.hasPatch)
    {
        const Patch was = patch();
        Patch p = was;
        if (e.isLoad)
            p = back ? e.patchBefore : e.patchAfter;    // the whole sound, name and all
        else
            Patch::applyDifference (back ? e.patchAfter : e.patchBefore, back ? e.patchBefore : e.patchAfter, p);

        const bool lookUp = e.isLoad || ! sameSources (was, p);
        juce::String problems[sol::kNumOscs];
        std::shared_ptr<const sol::Resources> res;
        if (lookUp)
            res = resolveResources (p, problems);

        if (e.isLoad)
        {
            previewing = nullptr;
            synth->requestPanic();
        }
        {
            const juce::ScopedLock sl (patchLock);
            current = std::move (p);
            if (lookUp)
            {
                currentResources = std::move (res);
                for (int o = 0; o < sol::kNumOscs; ++o) missing[o] = problems[o];
            }
            if (e.isLoad)
                userPreset = back ? e.userBefore : e.userAfter;
        }
        sendPatchToEngine();
    }

    loading.store (e.isLoad);
    for (const auto& c : e.params)
    {
        const float v = back ? c.before : c.after;
        if (e.isLoad)
        {
            // a whole sound comes back the way a preset arrives
            auto& prm = param (c.id);
            const float norm = prm.convertTo0to1 (v);
            if (! juce::exactlyEqual (norm, prm.getValue()))
                prm.setValueNotifyingHost (norm);
        }
        else
            setValue (c.id, v);
    }
    loading.store (false);

    modified.store (back ? e.modifiedBefore : e.modifiedAfter);
    restoring.store (false);
    patchChanged.sendChangeMessage();
    updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true));
}

// =============================================================================================
// MIDI controllers
// =============================================================================================
void SolitonProcessor::learnController (int paramId)
{
    heardController.store (-1);
    learnStarted = juce::Time::getMillisecondCounter();
    learnTarget.store (juce::isPositiveAndBelow (paramId, sol::kNumParams) ? paramId : -1);
}

// Audio thread. True if the controller has been dealt with here and the engine should not see it.
bool SolitonProcessor::controllerMoved (int controller, float value01, sol::ParamValues& target, bool mpe) noexcept
{
    if (! ControllerMap::canLearn (controller) || (mpe && controller == 74))    // 74 is the slide of an MPE controller
        return false;

    if (learnTarget.load (std::memory_order_relaxed) >= 0)
    {
        heardController.store (controller, std::memory_order_relaxed);         // the message thread makes the assignment
        return true;
    }

    const int id = ControllerMap::shared().paramFor (controller);
    if (id < 0 || id >= sol::kNumParams)
        return false;

    const float real = sol::paramInfo (id).toValue (value01);
    const auto at = (size_t) id;
    target.v[id] = real;                                 // heard at once ...
    heldValue[at] = real;
    if (! isHeld[at])
    {
        isHeld[at] = 1;
        heldIds.push_back (id);
    }

    auto& c = controllerValues[at];                      // ... and passed on to the parameter, the host and the panel
    c.norm.store (value01, std::memory_order_relaxed);
    c.posted.fetch_add (1, std::memory_order_release);
    controllersDirty.store (true, std::memory_order_release);
    return true;
}

void SolitonProcessor::serviceControllers()
{
    if (! onMessageThread())
        return;
    const juce::uint32 now = juce::Time::getMillisecondCounter();

    // learning: the first controller that moves is the one
    if (const int target = learnTarget.load(); target >= 0)
    {
        const int heard = heardController.exchange (-1);
        if (heard >= 0)
        {
            ControllerMap::shared().assign (heard, target);
            learnedCc.store (heard);
            learnedParam.store (target);
            learnTarget.store (-1);
            ++learnEvents;
        }
        else if (now - learnStarted > kLearnTimeoutMs)
            learnTarget.store (-1);
    }

    if (controllersDirty.exchange (false))
    {
        for (int id = 0; id < sol::kNumParams; ++id)
        {
            const auto at = (size_t) id;
            auto& c = controllerValues[at];
            const juce::uint32 seq = c.posted.load (std::memory_order_acquire);
            if (seq == c.taken.load (std::memory_order_relaxed))
                continue;

            auto& prm = param (id);
            const float norm = prm.convertTo0to1 (sol::paramInfo (id).toValue (c.norm.load (std::memory_order_relaxed)));

            if (! controllerIsOpen[at])
            {
                // one gesture for the whole move, so a host that is recording automation writes it properly
                controllerGesture = true;
                prm.beginChangeGesture();
                controllerGesture = false;
                controllerIsOpen[at] = 1;
                controllerOpen.push_back (id);
            }
            if (! juce::exactlyEqual (norm, prm.getValue()))
                prm.setValueNotifyingHost (norm);
            controllerTouched[at] = now;
            c.taken.store (seq, std::memory_order_release);
        }
    }

    closeControllerGestures (false);
}

void SolitonProcessor::closeControllerGestures (bool all)
{
    const juce::uint32 now = juce::Time::getMillisecondCounter();
    for (size_t k = 0; k < controllerOpen.size();)
    {
        const int id = controllerOpen[k];
        const auto at = (size_t) id;
        if (all || now - controllerTouched[at] >= kControllerRestMs)
        {
            controllerGesture = true;
            param (id).endChangeGesture();
            controllerGesture = false;
            controllerIsOpen[at] = 0;
            controllerOpen[k] = controllerOpen.back();
            controllerOpen.pop_back();
        }
        else
            ++k;
    }
}

// A value a controller has set that has not reached its parameter yet is still part of the sound.
float SolitonProcessor::valueForState (int id) const noexcept
{
    const auto& c = controllerValues[(size_t) id];
    if (c.posted.load (std::memory_order_acquire) != c.taken.load (std::memory_order_relaxed))
        return sol::paramInfo (id).toValue (c.norm.load (std::memory_order_relaxed));
    return value (id);
}

juce::String SolitonProcessor::saveUserPreset (const juce::String& name, const juce::String& category, const juce::String& author)
{
    const juce::String cleanName = PresetManager::legalName (name);
    const juce::String cleanCategory = PresetManager::legalName (category.isEmpty() ? juce::String ("User") : category);
    if (cleanName.isEmpty())
        return "Please give the preset a name.";

    const juce::ScopedLock state (stateLock);
    {
        const juce::ScopedLock sl (patchLock);
        current.name = cleanName;
        current.category = cleanCategory.isEmpty() ? juce::String ("User") : cleanCategory;
        current.author = author.trim();
    }

    juce::String error;
    presets.save (cleanName, cleanCategory, stateToVar (false), error);
    if (error.isEmpty())
    {
        {
            const juce::ScopedLock sl (patchLock);
            userPreset = true;
        }
        modified.store (false);
        {
            const juce::ScopedLock sl (historyLock);
            history.markSaved();
        }
        ++historyChanges;
        patchChanged.sendChangeMessage();
    }
    return error;
}

juce::String SolitonProcessor::loadPresetFile (const juce::File& file)
{
    if (! file.existsAsFile())
        return "File not found: " + file.getFileName();

    juce::var parsed;
    if (juce::JSON::parse (file.loadFileAsString(), parsed).failed())
        return file.getFileName() + " is not a Soliton preset.";

    const juce::ScopedLock state (stateLock);
    const EditScope scope (*this, "Load", "load", true);
    const juce::String error = applyState (parsed, true);
    if (error.isEmpty())
    {
        // a file from the preset folder is that preset; any other file is a sound that has not been saved here yet
        const juce::File folder = Library::presetDir();
        const bool inFolder = file.isAChildOf (folder);
        const juce::ScopedLock sl (patchLock);
        current.name = file.getFileNameWithoutExtension();
        if (inFolder)
            current.category = file.getParentDirectory() == folder ? juce::String ("User") : file.getParentDirectory().getFileName();
        userPreset = inFolder;
    }
    return error;
}

} // namespace soliton

// =============================================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new soliton::SolitonProcessor();
}
