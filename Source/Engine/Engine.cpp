#include "Engine.h"

namespace sol
{

namespace
{
    inline int toInt (float x) noexcept { return (int) std::lround (x); }
    inline bool isOn (float x) noexcept { return x > 0.5f; }
}

// ---------------------------------------------------------------------------------------------
Engine::Engine()
{
    info = paramTable().data();
    for (int i = 0; i < kNumParams; ++i)
    {
        lastTarget[i] = target.v[i];
        targetNorm[i] = baseNorm[i] = info[i].toNorm (target.v[i]);
        baseValue[i] = globalVal[i] = target.v[i];
        moving[i] = false;
        movingList[i] = 0;
    }
    for (auto& d : shownDests) d = 0;

    ctx.info = info;
    ctx.baseValue = baseValue;
    ctx.baseNorm = baseNorm;
    ctx.plan = &voicePlan;
    ctx.lfoShape = shapes.shape;
    ctx.freeLfo = freeLfo;
    ctx.tuning = tuning.pitch;
    ctx.global = &global;
    ctx.channel = channel;

    for (int l = 0; l < kNumLfos; ++l)
        freeLfo[l].trigger (0.0f, kFreeLfoSeed + (uint32_t) l * 7919u);

    prepare (48000.0);
}

void Engine::prepare (double sampleRate)
{
    sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
    maxOs = sr <= 50000.0 ? 4 : (sr <= 100000.0 ? 2 : 1);

    combSize = MultiFilter::combBufferSize ((float) (sr * maxOs));
    combMemory.assign ((size_t) kNumPhysicalVoices * 4u * (size_t) combSize, 0.0f);

    fx.prepare (sr);
    limiter.prepare ((float) sr);

    const float tick = (float) kControlBlock / (float) sr;
    ctx.tickSeconds = tick;
    ctx.ctrlSmooth = 1.0f - std::exp (-tick / 0.005f);
    smoothCoef = 1.0f - std::exp (-tick / 0.008f);
    dcCoef = std::exp (-kTwoPiF * 5.0f / (float) sr);

    os = 0;                                              // forces setOversample() on the next block
    setOversample (std::min (maxOs, 1 << clampi (toInt (target.v[pid::Oversample]), 0, 2)));
    paramsFresh = true;
    reset();
}

void Engine::setOversample (int factor) noexcept
{
    factor = clampi (factor, 1, maxOs);
    if (factor == os)
        return;
    os = factor;
    const float rate = (float) (sr * os);
    ctx.engineRate = rate;
    for (int v = 0; v < kNumPhysicalVoices; ++v)
        voices[v].prepare (rate, combMemory.empty() ? nullptr : combMemory.data() + (size_t) v * 4u * (size_t) combSize, combSize);
    for (int c = 0; c < 2; ++c) { downA[c].reset(); downB[c].reset(); }
    monoVoice = -1;
    numActive = 0;
    newest = nullptr;
}

void Engine::reset() noexcept
{
    for (auto& v : voices) v.reset();
    fx.reset();
    limiter.prepare ((float) sr);
    for (int c = 0; c < 2; ++c) { downA[c].reset(); downB[c].reset(); }
    arp.reset();
    global = ChannelState();
    for (auto& c : channel) c = ChannelState();
    modWheel = modWheelTarget = bendSmoothed = 0.0f;
    sustainDown = false;
    monoCount = 0; monoVoice = -1;
    numHeld = 0; numActive = 0; newest = nullptr;
    lastPitch = -1.0f;
    tickLeft = 0;
    masterFresh = true;
    dcIn[0] = dcIn[1] = dcOut[0] = dcOut[1] = 0.0f;

    // parameters that were still gliding arrive at once
    for (int k = 0; k < numMoving; ++k)
    {
        const int i = movingList[k];
        baseNorm[i] = targetNorm[i];
        baseValue[i] = info[i].toValue (baseNorm[i]);
        moving[i] = false;
    }
    numMoving = 0;
    for (int i = 0; i < kNumParams; ++i) globalVal[i] = baseValue[i];
    paramsFresh = true;                                  // ... and so does anything set since the last block

    // start the random sequences and the free-running LFOs over, so that a render which begins
    // with a reset comes out the same every time
    rng.seed (kEngineSeed);
    for (int l = 0; l < kNumLfos; ++l)
    {
        freeLfo[l].trigger (0.0f, kFreeLfoSeed + (uint32_t) l * 7919u);
        lockedPhase[l] = 0.0f;
    }
}

// ---------------------------------------------------------------------------------------------
void Engine::pullSharedState() noexcept
{
    ModMatrix m;
    if (matrixBox.fetch (m))
    {
        voicePlan.build (m, kModVoice);
        globalPlan.build (m, kModGlobal);
        for (int i = 0; i < numShown; ++i)
            disp.modNorm[shownDests[i]].store (-1.0f, std::memory_order_relaxed);
        numShown = 0;
        displayCountdown = 0;
    }
    shapeBox.fetch (shapes);
    orderBox.fetch (fxOrder);
    tuningBox.fetch (tuning);

    // New wavetables or samples: every sounding voice must let go of its pointers into the old
    // set before another thread may free it, so run a control tick before anything is rendered.
    const Resources* r = resources.get();
    if (r != ctx.res)
    {
        ctx.res = r;
        tickLeft = 0;
    }
}

void Engine::updateParams() noexcept
{
    for (int i = 0; i < kNumParams; ++i)
    {
        const float t = target.v[i];
        if (t == lastTarget[i] && ! paramsFresh)
            continue;
        lastTarget[i] = t;
        const float norm = info[i].toNorm (t);

        if ((info[i].flags & kSmooth) != 0 && ! paramsFresh)
        {
            targetNorm[i] = norm;
            if (! moving[i]) { moving[i] = true; movingList[numMoving++] = i; }
        }
        else
        {
            targetNorm[i] = baseNorm[i] = norm;
            baseValue[i] = info[i].toValue (norm);
        }
    }

    if (paramsFresh)
    {
        for (int i = 0; i < kNumParams; ++i) { moving[i] = false; globalVal[i] = baseValue[i]; }
        numMoving = 0;
        paramsFresh = false;
    }

    const int wanted = std::min (maxOs, 1 << clampi (toInt (baseValue[pid::Oversample]), 0, 2));
    if (wanted != os)
        setOversample (wanted);

    const int mode = toInt (baseValue[pid::VoiceMode]);
    if (mode != lastVoiceMode)
    {
        lastVoiceMode = mode;
        monoCount = 0;
        monoVoice = -1;
    }
}

// ---------------------------------------------------------------------------------------------
void Engine::beginTick() noexcept
{
    // parameter smoothing
    for (int k = 0; k < numMoving;)
    {
        const int i = movingList[k];
        const float d = targetNorm[i] - baseNorm[i];
        if (std::abs (d) < 1.0e-4f)
        {
            baseNorm[i] = targetNorm[i];
            moving[i] = false;
            movingList[k] = movingList[--numMoving];
        }
        else
        {
            baseNorm[i] += d * smoothCoef;
            ++k;
        }
        baseValue[i] = info[i].toValue (baseNorm[i]);
    }

    // controllers
    modWheel += (modWheelTarget - modWheel) * ctx.ctrlSmooth;
    bendSmoothed += (global.bend - bendSmoothed) * ctx.ctrlSmooth;

    ctx.bpm = (float) bpm;
    for (int m = 0; m < kNumMacros; ++m) ctx.macro[m] = baseValue[pid::Macro1 + m];
    ctx.modWheel = modWheel;
    ctx.globalBend = bendSmoothed;
    ctx.bendSemis = bendSmoothed * (bendSmoothed >= 0.0f ? baseValue[pid::BendUp] : baseValue[pid::BendDown]);
    ctx.mpe = isOn (baseValue[pid::MpeOn]);
    ctx.mpeBendSemis = baseValue[pid::MpeBend];

    // free-running LFOs; tempo-synced ones follow the song position while the transport runs
    const float dt = ctx.tickSeconds;
    for (int l = 0; l < kNumLfos; ++l)
    {
        const float* p = baseValue + lfoParam (l, 0);
        const int type = toInt (p[LfoP::Type]);
        if (isOn (p[LfoP::Sync]))
        {
            const double beats = divisionBeats (toInt (p[LfoP::Div]));
            if (playing)
            {
                double ph = ppq / beats + (double) p[LfoP::Phase];
                ph -= std::floor (ph);
                if ((float) ph < lockedPhase[l] - 0.5f)            // wrapped: next random step
                {
                    freeLfo[l].shA = freeLfo[l].shB;
                    freeLfo[l].shB = freeLfo[l].rng.uni();
                }
                lockedPhase[l] = (float) ph;
                freeLfo[l].phase = ph;
                freeLfo[l].advance (shapes.shape[l], type, LfoMode::Free, 0.0f, dt, 0.0f, 0.0f, p[LfoP::Smooth]);
            }
            else
                freeLfo[l].advance (shapes.shape[l], type, LfoMode::Free, (float) (bpm / (60.0 * beats)), dt, 0.0f, 0.0f, p[LfoP::Smooth]);
        }
        else
            freeLfo[l].advance (shapes.shape[l], type, LfoMode::Free, p[LfoP::Rate], dt, 0.0f, 0.0f, p[LfoP::Smooth]);
    }

    // voices
    numActive = 0;
    newest = nullptr;
    const int engineTick = kControlBlock * os;
    for (auto& v : voices)
    {
        if (! v.isActive()) continue;
        v.control (ctx, engineTick);
        ++numActive;
        if (! v.isKilling() && (newest == nullptr || v.age() > newest->age()))
            newest = &v;
    }

    // modulation of the effects and master parameters: the newest voice supplies the sources
    if (newest != nullptr)
        globalSrc = newest->sources();
    else
    {
        for (int e = 0; e < kNumEnvs; ++e) globalSrc.set (ModSrc::Env1 + e, 0.0f);
        for (int l = 0; l < kNumLfos; ++l) globalSrc.set (ModSrc::Lfo1 + l, freeLfo[l].out);
        for (int m = 0; m < kNumMacros; ++m) globalSrc.set (ModSrc::Macro1 + m, ctx.macro[m]);
        globalSrc.set (ModSrc::Velocity, 0.0f);
        globalSrc.setBipolar (ModSrc::KeyTrack, 0.0f);
        globalSrc.set (ModSrc::ModWheel, modWheel);
        globalSrc.set (ModSrc::Aftertouch, global.pressure);
        globalSrc.setBipolar (ModSrc::PitchBend, bendSmoothed);
        globalSrc.set (ModSrc::Random, 0.0f);
        globalSrc.set (ModSrc::Slide, global.slide);
    }

    std::memcpy (globalVal, baseValue, sizeof (globalVal));
    globalPlan.apply (globalSrc, baseNorm, info, globalVal);
}

// ---------------------------------------------------------------------------------------------
// Notes
// ---------------------------------------------------------------------------------------------
Voice* Engine::currentMonoVoice() noexcept
{
    if (monoVoice < 0)
        return nullptr;
    Voice& v = voices[monoVoice];
    return (v.isActive() && ! v.isKilling()) ? &v : nullptr;
}

Voice* Engine::allocateVoice() noexcept
{
    for (auto& v : voices)
        if (! v.isActive()) return &v;

    // every physical voice is busy: take the quietest one that is already fading out
    Voice* best = nullptr;
    for (auto& v : voices)
        if (v.isKilling() && (best == nullptr || v.level() < best->level())) best = &v;
    if (best == nullptr)
        for (auto& v : voices)
            if (best == nullptr || v.age() < best->age()) best = &v;
    best->reset();
    return best;
}

void Engine::noteOn (int ch, int note, float velocity) noexcept
{
    const int mode = toInt (baseValue[pid::VoiceMode]);
    const float glide = baseValue[pid::GlideTime];
    const bool glideLegatoOnly = isOn (baseValue[pid::GlideLegato]);
    const bool overlapping = numHeld > 0;
    ++numHeld;
    note = clampi (note, 0, 127);

    if (mode != VoiceMode::Poly)
    {
        // most recent key wins
        for (int i = 0; i < monoCount; ++i)
            if (monoStack[i].note == note)
            {
                for (int j = i; j < monoCount - 1; ++j) monoStack[j] = monoStack[j + 1];
                --monoCount;
                break;
            }
        if (monoCount >= 32)
        {
            for (int j = 0; j < 31; ++j) monoStack[j] = monoStack[j + 1];
            monoCount = 31;
        }
        monoStack[monoCount++] = { (uint8_t) note, (uint8_t) ch, velocity };

        if (Voice* v = currentMonoVoice())
        {
            const bool legato = overlapping && (v->isHeld() || v->isSustained());
            const bool retrigger = mode == VoiceMode::Mono || ! legato;
            v->changeNote (ctx, note, velocity, ch, retrigger, (glideLegatoOnly && ! legato) ? 0.0f : glide);
            lastPitch = tuning.pitch[note];
            return;
        }
    }
    else
    {
        const bool mpe = ctx.mpe;
        int sounding = 0;
        for (auto& v : voices)
        {
            if (! v.isActive() || v.isKilling()) continue;
            // the same key again: let the earlier note ring out rather than pile up
            if (v.note() == note && (! mpe || v.channel() == ch) && ! v.isReleased())
                v.release();
            ++sounding;
        }

        const int limit = clampi (toInt (baseValue[pid::PolyVoices]), 1, kMaxVoices);
        while (sounding >= limit)
        {
            Voice* victim = nullptr;
            for (auto& v : voices)                         // quietest released voice first
                if (v.isActive() && ! v.isKilling() && v.isReleased() && (victim == nullptr || v.level() < victim->level()))
                    victim = &v;
            if (victim == nullptr)
                for (auto& v : voices)                     // otherwise the oldest note
                    if (v.isActive() && ! v.isKilling() && (victim == nullptr || v.age() < victim->age()))
                        victim = &v;
            if (victim == nullptr) break;
            victim->kill();
            --sounding;
        }
    }

    Voice* v = allocateVoice();
    const float from = (glide > 0.0005f && lastPitch >= 0.0f && ! (glideLegatoOnly && ! overlapping)) ? lastPitch : -1.0f;
    v->start (ctx, note, velocity, ch, from, glide, rng.nextU32(), ++ageCounter);
    v->control (ctx, std::max (1, tickLeft) * os);
    lastPitch = tuning.pitch[note];
    if (mode != VoiceMode::Poly)
        monoVoice = (int) (v - voices);
}

void Engine::noteOff (int ch, int note) noexcept
{
    numHeld = std::max (0, numHeld - 1);
    const int mode = toInt (baseValue[pid::VoiceMode]);

    if (mode != VoiceMode::Poly)
    {
        for (int i = 0; i < monoCount; ++i)
            if (monoStack[i].note == note)
            {
                for (int j = i; j < monoCount - 1; ++j) monoStack[j] = monoStack[j + 1];
                --monoCount;
                break;
            }

        Voice* v = currentMonoVoice();
        if (v == nullptr || v->note() != note || v->isReleased())
            return;

        if (monoCount > 0)
        {
            const MonoKey& k = monoStack[monoCount - 1];          // fall back to the key still held
            v->changeNote (ctx, k.note, k.velocity, k.channel, false, baseValue[pid::GlideTime]);
            lastPitch = tuning.pitch[k.note];
        }
        else if (sustainDown) v->sustain();
        else                  v->release();
        return;
    }

    const bool mpe = ctx.mpe;
    for (auto& v : voices)
        if (v.isActive() && v.isHeld() && v.note() == note && (! mpe || v.channel() == ch))
        {
            if (sustainDown) v.sustain();
            else             v.release();
        }
}

void Engine::releaseAll (bool immediately) noexcept
{
    for (auto& v : voices)
    {
        if (! v.isActive()) continue;
        if (immediately) v.kill();
        else if (! v.isReleased()) v.release();
    }
    monoCount = 0;
    numHeld = 0;
}

void Engine::keyDown (int ch, int note, float velocity) noexcept
{
    if (arpOn) arp.keyDown (note, velocity, ch);
    else       noteOn (ch, note, velocity);
}

void Engine::keyUp (int ch, int note) noexcept
{
    if (arpOn) arp.keyUp (note);
    else       noteOff (ch, note);
}

void Engine::handleEvent (const Event& e) noexcept
{
    const int ch = e.channel & 15;
    const bool perNote = ctx.mpe && ch != 0;           // MPE lower zone: channel 1 is the master channel

    switch (e.type)
    {
        case Event::NoteOn:
            if (e.value > 0.0f) keyDown (ch, e.number, e.value);
            else                keyUp (ch, e.number);
            break;

        case Event::NoteOff:
            keyUp (ch, e.number);
            break;

        case Event::PitchBend:
            (perNote ? channel[ch] : global).bend = clamp (e.value, -1.0f, 1.0f);
            break;

        case Event::ChannelPressure:
            (perNote ? channel[ch] : global).pressure = clamp01 (e.value);
            break;

        case Event::PolyPressure:
            for (auto& v : voices)
                if (v.isActive() && v.note() == e.number && (! ctx.mpe || v.channel() == ch))
                    v.setPolyPressure (clamp01 (e.value));
            break;

        case Event::Controller:
            switch (e.number)
            {
                case 1:  modWheelTarget = clamp01 (e.value); break;
                case 64:
                {
                    const bool down = e.value >= 0.5f;
                    if (sustainDown && ! down)
                        for (auto& v : voices)
                            if (v.isActive() && v.isSustained()) v.release();
                    sustainDown = down;
                    break;
                }
                case 74:  (perNote ? channel[ch] : global).slide = clamp01 (e.value); break;
                case 120: { Sink s { *this }; arp.flush (s); arp.reset(); releaseAll (true); break; }
                case 123: { Sink s { *this }; arp.flush (s); arp.reset(); releaseAll (false); break; }
                default: break;
            }
            break;

        case Event::AllNotesOff: { Sink s { *this }; arp.flush (s); arp.reset(); releaseAll (false); break; }
        case Event::AllSoundOff: { Sink s { *this }; arp.flush (s); arp.reset(); releaseAll (true); break; }
    }
}

// ---------------------------------------------------------------------------------------------
// Audio
// ---------------------------------------------------------------------------------------------
void Engine::renderVoices (int chunk, int blockPos, const Event* events, int numEvents, int& ev) noexcept
{
    const int m = chunk * os;
    std::fill (mixL, mixL + m, 0.0f);
    std::fill (mixR, mixR + m, 0.0f);

    Sink sink { *this };

    const bool wantArp = isOn (baseValue[pid::ArpOn]);
    if (wantArp != arpOn)
    {
        if (wantArp) releaseAll (false);                   // held keys now belong to the arpeggiator
        else         { arp.flush (sink); arp.reset(); }
        arpOn = wantArp;
    }
    if (arpOn)
    {
        Arp::Settings s;
        s.mode = toInt (baseValue[pid::ArpMode]);
        s.octaves = toInt (baseValue[pid::ArpOctaves]);
        s.division = toInt (baseValue[pid::ArpRate]);
        s.gate = baseValue[pid::ArpGate];
        s.swing = baseValue[pid::ArpSwing];
        s.hold = isOn (baseValue[pid::ArpHold]) || sustainDown;
        arp.sync (s, bpm, sr, playing, ppq);
    }

    int done = 0;
    while (done < chunk)
    {
        if (tickLeft <= 0)
        {
            beginTick();
            tickLeft = kControlBlock;
        }

        const int now = blockPos + done;
        while (ev < numEvents && events[ev].offset <= now)
            handleEvent (events[ev++]);
        if (arpOn)
            arp.fireDue (sink);

        int len = std::min (chunk - done, tickLeft);
        if (ev < numEvents) len = std::min (len, std::max (1, events[ev].offset - now));
        if (arpOn)          len = std::min (len, arp.samplesToNextEvent());

        float* l = mixL + done * os;
        float* r = mixR + done * os;
        const int n = len * os;
        for (auto& v : voices)
            if (v.isActive()) v.render (l, r, n, tickLeft * os);

        if (arpOn) arp.advance (len);
        if (playing) ppq += (double) len * bpm / (60.0 * sr);
        tickLeft -= len;
        done += len;
    }

    // down to the host rate
    if (os == 4)
    {
        downA[0].process (mixL, mixL, chunk * 2);
        downA[1].process (mixR, mixR, chunk * 2);
    }
    if (os >= 2)
    {
        downB[0].process (mixL, chunkL, chunk);
        downB[1].process (mixR, chunkR, chunk);
    }
    else
    {
        std::copy (mixL, mixL + chunk, chunkL);
        std::copy (mixR, mixR + chunk, chunkR);
    }
}

void Engine::process (float* outL, float* outR, int numSamples, const Event* events, int numEvents,
                      const Transport& transport) noexcept
{
    ScopedNoDenormals noDenormals;

    pullSharedState();
    updateParams();

    if (resetFlag.exchange (false, std::memory_order_acq_rel))
    {
        const float wheel = modWheelTarget;              // the player's hand has not moved
        reset();
        modWheel = modWheelTarget = wheel;
    }

    if (panic.exchange (false, std::memory_order_acq_rel))
    {
        Sink s { *this };
        arp.flush (s);
        arp.reset();
        releaseAll (true);
        sustainDown = false;
    }

    bpm = clamp ((float) transport.bpm, 20.0f, 999.0f);
    playing = transport.playing;
    if (playing) ppq = transport.ppq;

    int pos = 0, ev = 0;
    while (pos < numSamples)
    {
        const int chunk = std::min (kFxChunk, numSamples - pos);
        renderVoices (chunk, pos, events, numEvents, ev);

        // FM and folded waves can sit off-centre; take the offset out before it eats head-room
        for (int i = 0; i < chunk; ++i)
        {
            const float yl = chunkL[i] - dcIn[0] + dcCoef * dcOut[0];
            const float yr = chunkR[i] - dcIn[1] + dcCoef * dcOut[1];
            dcIn[0] = chunkL[i]; dcIn[1] = chunkR[i];
            chunkL[i] = dcOut[0] = yl; chunkR[i] = dcOut[1] = yr;
        }

        fx.process (chunkL, chunkR, chunk, globalVal, fxOrder, bpm);

        // master
        const float volume = globalVal[pid::MasterVolume];
        const float gainTarget = volume <= -59.9f ? 0.0f : dbToGain (volume);
        if (masterFresh) { masterGain = gainTarget; masterFresh = false; }
        const float gainStep = (gainTarget - masterGain) / (float) chunk;
        float g = masterGain;
        for (int i = 0; i < chunk; ++i)
        {
            g += gainStep;
            chunkL[i] *= g; chunkR[i] *= g;
        }
        masterGain = gainTarget;

        if (isOn (baseValue[pid::LimiterOn]))
            limiter.process (chunkL, chunkR, chunk);

        // never let a broken number out of the plug-in
        bool bad = false;
        float pkL = 0.0f, pkR = 0.0f;
        for (int i = 0; i < chunk; ++i)
        {
            const float al = std::abs (chunkL[i]), ar = std::abs (chunkR[i]);
            if (! (al < 64.0f) || ! (ar < 64.0f)) bad = true;
            pkL = std::max (pkL, al); pkR = std::max (pkR, ar);
        }
        if (bad)
        {
            std::fill (chunkL, chunkL + chunk, 0.0f);
            std::fill (chunkR, chunkR + chunk, 0.0f);
            for (auto& v : voices) v.reset();
            fx.reset();
            limiter.prepare ((float) sr);
            for (int c = 0; c < 2; ++c) { downA[c].reset(); downB[c].reset(); }
            dcIn[0] = dcIn[1] = dcOut[0] = dcOut[1] = 0.0f;
            pkL = pkR = 0.0f;
        }

        std::copy (chunkL, chunkL + chunk, outL + pos);
        std::copy (chunkR, chunkR + chunk, outR + pos);

        if (pkL > disp.peakL.load (std::memory_order_relaxed)) disp.peakL.store (pkL, std::memory_order_relaxed);
        if (pkR > disp.peakR.load (std::memory_order_relaxed)) disp.peakR.store (pkR, std::memory_order_relaxed);
        int sp = disp.scopePos.load (std::memory_order_relaxed);
        for (int i = 0; i < chunk; ++i)
        {
            disp.scope[sp].store (0.5f * (chunkL[i] + chunkR[i]), std::memory_order_relaxed);
            sp = (sp + 1) & (kScopeSize - 1);
        }
        disp.scopePos.store (sp, std::memory_order_relaxed);

        pos += chunk;
    }

    for (; ev < numEvents; ++ev)
        handleEvent (events[ev]);

    updateDisplay (numSamples);
}

void Engine::updateDisplay (int numSamples) noexcept
{
    disp.activeVoices.store (numActive, std::memory_order_relaxed);
    disp.limiterGain.store (isOn (baseValue[pid::LimiterOn]) ? limiter.currentGain() : 1.0f, std::memory_order_relaxed);
    disp.compressorDb.store (fx.compressorReductionDb(), std::memory_order_relaxed);
    disp.bpm.store ((float) bpm, std::memory_order_relaxed);

    tail.store ((float) (FxChain::tailSeconds (globalVal, bpm) + (double) baseValue[envParam (0, EnvP::Release)]),
                std::memory_order_relaxed);

    displayCountdown -= numSamples;
    if (displayCountdown > 0)
        return;
    displayCountdown = (int) (sr / 60.0);

    float norm[kNumParams];
    numShown = 0;
    if (newest != nullptr)
    {
        voicePlan.applyNorm (newest->sources(), baseNorm, norm);
        for (int d = 0; d < voicePlan.numDests; ++d)
        {
            const int id = voicePlan.dests[d];
            disp.modNorm[id].store (norm[id], std::memory_order_relaxed);
            shownDests[numShown++] = id;
        }
        for (int o = 0; o < kNumOscs; ++o) disp.oscPos[o].store (newest->oscDisplayPos (o), std::memory_order_relaxed);
        for (int e = 0; e < kNumEnvs; ++e)
        {
            const Envelope& env = newest->envelope (e);
            disp.envLevel[e].store (env.level(), std::memory_order_relaxed);
            disp.envStage[e].store ((int) env.currentStage(), std::memory_order_relaxed);
            disp.envPos[e].store (env.stagePosition(), std::memory_order_relaxed);
        }
        disp.pitch.store (newest->pitch(), std::memory_order_relaxed);
    }
    else
    {
        for (int d = 0; d < voicePlan.numDests; ++d)
            disp.modNorm[voicePlan.dests[d]].store (-1.0f, std::memory_order_relaxed);
        for (int e = 0; e < kNumEnvs; ++e)
        {
            disp.envLevel[e].store (0.0f, std::memory_order_relaxed);
            disp.envStage[e].store (0, std::memory_order_relaxed);
        }
        disp.pitch.store (-1.0f, std::memory_order_relaxed);
    }

    globalPlan.applyNorm (globalSrc, baseNorm, norm);
    for (int d = 0; d < globalPlan.numDests; ++d)
    {
        const int id = globalPlan.dests[d];
        disp.modNorm[id].store (norm[id], std::memory_order_relaxed);
        shownDests[numShown++] = id;
    }

    for (int l = 0; l < kNumLfos; ++l)
    {
        // no playhead while nothing sounds: an idle editor then has nothing to redraw
        const bool free = toInt (baseValue[lfoParam (l, LfoP::Mode)]) == LfoMode::Free;
        disp.lfoPhase[l].store (newest == nullptr ? -1.0f : (free ? (float) freeLfo[l].phase : newest->lfoPhase (l)), std::memory_order_relaxed);
        disp.lfoValue[l].store (globalSrc.uni[ModSrc::Lfo1 + l], std::memory_order_relaxed);
    }
}

} // namespace sol
