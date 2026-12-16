// Soliton engine - the complete instrument: MIDI in, stereo audio out.
// No framework dependency; the plug-in wrapper and the offline tools both drive this class.
#pragma once

#include "Arp.h"
#include "Effects.h"
#include "Voice.h"

namespace sol
{

struct Event
{
    enum Type : uint8_t { NoteOn, NoteOff, PitchBend, ChannelPressure, PolyPressure, Controller, AllNotesOff, AllSoundOff };

    int     offset = 0;         // samples from the start of the block
    Type    type = NoteOn;
    uint8_t channel = 0;        // 0..15
    uint8_t number = 0;         // note or controller number
    float   value = 0.0f;       // velocity / pressure / controller 0..1, pitch bend -1..1
};

struct Transport
{
    double bpm = 120.0;
    double ppq = 0.0;           // position in quarter notes at the start of the block
    bool   playing = false;
};

// Pitch of every key in MIDI note numbers (fractions allowed), for micro-tuning.
struct Tuning
{
    float pitch[128];
    Tuning() noexcept { for (int i = 0; i < 128; ++i) pitch[i] = (float) i; }
};

struct LfoShapes
{
    LfoShape shape[kNumLfos];
    LfoShapes() noexcept { for (auto& s : shape) s = LfoShape::triangle(); }
};

constexpr int kNumPhysicalVoices = kMaxVoices + 8;      // spare voices let stolen notes fade out instead of click
constexpr int kFxChunk = 64;                            // host samples between effect-parameter updates
constexpr int kScopeSize = 2048;

// What the user interface reads back. Written on the audio thread.
struct EngineDisplay
{
    std::atomic<int>   activeVoices { 0 };
    std::atomic<float> peakL { 0.0f }, peakR { 0.0f };          // highest output sample since the UI last took it
    std::atomic<float> limiterGain { 1.0f }, compressorDb { 0.0f };
    std::atomic<float> modNorm[kNumParams];                      // modulated position 0..1, or -1 if not modulated
    std::atomic<float> oscPos[kNumOscs];                         // playback position (sample / granular) or phase
    std::atomic<float> lfoPhase[kNumLfos], lfoValue[kNumLfos];
    std::atomic<float> envLevel[kNumEnvs];
    std::atomic<int>   envStage[kNumEnvs];                       // Envelope::Stage of the newest voice
    std::atomic<float> envPos[kNumEnvs];                         // 0..1 through that stage
    std::atomic<float> pitch { -1.0f };                          // of the newest voice, MIDI note; -1 when silent
    std::atomic<float> bpm { 120.0f };                           // tempo the engine is running at
    std::atomic<float> scope[kScopeSize];                        // recent output, mono
    std::atomic<int>   scopePos { 0 };

    EngineDisplay() noexcept
    {
        for (auto& m : modNorm) m.store (-1.0f);
        for (auto& o : oscPos) o.store (0.0f);
        for (auto& p : lfoPhase) p.store (0.0f);
        for (auto& v : lfoValue) v.store (0.5f);
        for (auto& e : envLevel) e.store (0.0f);
        for (auto& e : envStage) e.store (0);
        for (auto& e : envPos) e.store (0.0f);
        for (auto& s : scope) s.store (0.0f);
    }
};

// Hands an immutable object from a non-realtime thread to the audio thread. The audio thread
// never waits, allocates or frees: retired objects are destroyed by whichever non-realtime call
// comes next.
template <typename T>
class SharedSlot
{
public:
    ~SharedSlot() = default;

    void set (std::shared_ptr<const T> value)                // any non-realtime thread
    {
        std::shared_ptr<const T> garbageA, garbageB;
        lock();
        garbageA = std::move (retired);
        garbageB = std::move (pending);
        pending = std::move (value);
        hasPending.store (true, std::memory_order_release);
        unlock();
    }

    void collectGarbage()                                    // any non-realtime thread
    {
        std::shared_ptr<const T> garbage;
        lock();
        garbage = std::move (retired);
        unlock();
    }

    const T* get() noexcept                                  // audio thread
    {
        if (hasPending.load (std::memory_order_acquire) && ! busy.test_and_set (std::memory_order_acquire))
        {
            if (retired == nullptr)
            {
                retired = std::move (current);
                current = std::move (pending);
                hasPending.store (false, std::memory_order_release);
            }
            busy.clear (std::memory_order_release);
        }
        return current.get();
    }

private:
    void lock() noexcept   { while (busy.test_and_set (std::memory_order_acquire)) {} }
    void unlock() noexcept { busy.clear (std::memory_order_release); }

    std::shared_ptr<const T> current, pending, retired;
    std::atomic<bool> hasPending { false };
    std::atomic_flag busy = ATOMIC_FLAG_INIT;
};

// =============================================================================================
class Engine
{
public:
    Engine();

    void prepare (double sampleRate);
    void reset() noexcept;                          // silence everything (not while process() is running)

    // ---- audio thread ----
    ParamValues& params() noexcept { return target; }          // fill in before each process()
    void process (float* outL, float* outR, int numSamples, const Event* events, int numEvents,
                  const Transport& transport) noexcept;

    // ---- any thread ----
    void setModMatrix (const ModMatrix& m) noexcept  { matrixBox.post (m); }
    void setLfoShapes (const LfoShapes& s) noexcept  { shapeBox.post (s); }
    void setFxOrder (const FxOrder& o) noexcept      { if (o.isValid()) orderBox.post (o); }
    void setTuning (const Tuning& t) noexcept        { tuningBox.post (t); }
    void setResources (std::shared_ptr<const Resources> r) { resources.set (std::move (r)); }
    void collectGarbage()                            { resources.collectGarbage(); }
    void requestPanic() noexcept                     { panic.store (true, std::memory_order_release); }     // stop all notes
    void requestReset() noexcept                     { resetFlag.store (true, std::memory_order_release); } // ... and clear every tail

    const EngineDisplay& display() const noexcept    { return disp; }
    EngineDisplay& display() noexcept                { return disp; }
    double sampleRate() const noexcept               { return sr; }
    double tailSeconds() const noexcept              { return (double) tail.load (std::memory_order_relaxed); }

private:
    struct Sink
    {
        Engine& e;
        void noteOn (int ch, int note, float velocity) noexcept { e.noteOn (ch, note, velocity); }
        void noteOff (int ch, int note) noexcept                { e.noteOff (ch, note); }
    };

    void pullSharedState() noexcept;
    void updateParams() noexcept;
    void setOversample (int factor) noexcept;
    void beginTick() noexcept;
    void renderVoices (int chunk, int blockPos, const Event* events, int numEvents, int& eventIndex) noexcept;
    void handleEvent (const Event& e) noexcept;
    void keyDown (int channel, int note, float velocity) noexcept;
    void keyUp (int channel, int note) noexcept;
    void noteOn (int channel, int note, float velocity) noexcept;
    void noteOff (int channel, int note) noexcept;
    void releaseAll (bool immediately) noexcept;
    Voice* currentMonoVoice() noexcept;
    Voice* allocateVoice() noexcept;
    void updateDisplay (int numSamples) noexcept;

    double sr = 48000.0;
    int    os = 0;                                   // oversampling factor in use (0 = not set up yet)
    int    maxOs = 4;
    const ParamInfo* info = nullptr;

    // parameters
    ParamValues target;
    float lastTarget[kNumParams], targetNorm[kNumParams], baseNorm[kNumParams], baseValue[kNumParams], globalVal[kNumParams];
    bool  moving[kNumParams];
    int   movingList[kNumParams];
    int   numMoving = 0;
    bool  paramsFresh = true;
    float smoothCoef = 0.05f;

    // state shared with other threads
    Mailbox<ModMatrix> matrixBox;
    Mailbox<LfoShapes> shapeBox;
    Mailbox<FxOrder>   orderBox;
    Mailbox<Tuning>    tuningBox;
    SharedSlot<Resources> resources;
    std::atomic<bool>  panic { false }, resetFlag { false };
    std::atomic<float> tail { 0.0f };

    ModPlan   voicePlan, globalPlan;
    LfoShapes shapes;
    FxOrder   fxOrder;
    Tuning    tuning;

    // voices
    Voice voices[kNumPhysicalVoices];
    std::vector<float> combMemory;
    int   combSize = 0;
    VoiceContext ctx;
    ChannelState global, channel[16];
    LfoState freeLfo[kNumLfos];
    float lockedPhase[kNumLfos] {};
    ModSources globalSrc;
    float modWheel = 0.0f, modWheelTarget = 0.0f, bendSmoothed = 0.0f;
    bool  sustainDown = false;
    uint64_t ageCounter = 0;
    static constexpr uint32_t kEngineSeed = 0x2545f491u, kFreeLfoSeed = 0x1234u;
    Rng   rng { kEngineSeed };
    float lastPitch = -1.0f;
    int   numHeld = 0;
    int   numActive = 0;
    Voice* newest = nullptr;

    struct MonoKey { uint8_t note, channel; float velocity; };
    MonoKey monoStack[32];
    int   monoCount = 0;
    int   monoVoice = -1;
    int   lastVoiceMode = 0;

    Arp   arp;
    bool  arpOn = false;

    // timing
    int    tickLeft = 0;
    double ppq = 0.0, bpm = 120.0;
    bool   playing = false;

    // audio
    float mixL[kFxChunk * kMaxOversample], mixR[kFxChunk * kMaxOversample];
    float chunkL[kFxChunk], chunkR[kFxChunk];
    HalfbandDown downA[2], downB[2];
    FxChain   fx;
    LimiterFx limiter;
    float masterGain = 1.0f;
    bool  masterFresh = true;
    float dcIn[2] {}, dcOut[2] {}, dcCoef = 0.9993f;       // 5 Hz high-pass on the voice mix

    // display
    EngineDisplay disp;
    int displayCountdown = 0;
    int shownDests[2 * kMaxModConnections];
    int numShown = 0;
};

} // namespace sol
