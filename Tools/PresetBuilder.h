// The small vocabulary the factory bank is written in. Every call returns the sound, so one
// preset reads as one chained expression. Mistakes (an unknown wavetable, a value outside its
// range) stop the tool with a message instead of quietly producing a broken preset.
#pragma once

#include "FactoryPresets.h"

#include "Engine/TextureFactory.h"
#include "Engine/WavetableFactory.h"

#include <cstdlib>
#include <initializer_list>
#include <iostream>

namespace soliton::bank
{

using namespace sol;

// Modulation depths are fractions of the destination's whole range. These convert from the
// units a sound designer thinks in.
constexpr float oct (float octaves) noexcept    { return octaves * 0.100343f; }    // filter cutoff, 20 Hz .. 20 kHz
constexpr float st (float semitones) noexcept   { return semitones / 96.0f; }      // oscillator PITCH, +-48 st
constexpr float ct (float cents) noexcept       { return cents / 200.0f; }         // oscillator FINE, +-100 ct
constexpr float rateX2 = 0.075257f;                                                // LFO rate: one doubling

enum Division : int { Bars8, Bars4, Bars2, Bar1, HalfD, Half, HalfT, QuarterD, Quarter, QuarterT,
                      EighthD, Eighth, EighthT, SixteenthD, Sixteenth, SixteenthT, ThirtySecondD, ThirtySecond, ThirtySecondT, SixtyFourth };

enum : int { A = 0, B = 1, C = 2 };                                                // oscillators

// parameter ids, by module
constexpr int pos (int osc) noexcept        { return oscParam (osc, OscP::Pos); }
constexpr int pitch (int osc) noexcept      { return oscParam (osc, OscP::Coarse); }
constexpr int fine (int osc) noexcept       { return oscParam (osc, OscP::Fine); }
constexpr int level (int osc) noexcept      { return oscParam (osc, OscP::Level); }
constexpr int panOf (int osc) noexcept      { return oscParam (osc, OscP::Pan); }
constexpr int warpOf (int osc) noexcept     { return oscParam (osc, OscP::Warp); }
constexpr int xmodOf (int osc) noexcept     { return oscParam (osc, OscP::Xmod); }
constexpr int detuneOf (int osc) noexcept   { return oscParam (osc, OscP::UniDetune); }
constexpr int cut (int filter) noexcept     { return filterParam (filter, FltP::Cutoff); }
constexpr int reso (int filter) noexcept    { return filterParam (filter, FltP::Res); }
constexpr int morphOf (int filter) noexcept { return filterParam (filter, FltP::Morph); }
constexpr int driveOf (int filter) noexcept { return filterParam (filter, FltP::Drive); }
constexpr int envP (int env, int p) noexcept { return envParam (env, p); }
constexpr int lfoRate (int lfo) noexcept    { return lfoParam (lfo, LfoP::Rate); }

[[noreturn]] inline void fail (const juce::String& sound, const juce::String& what)
{
    std::cerr << "Factory bank: " << sound << ": " << what << std::endl;
    std::exit (3);
}

struct Sound
{
    FactoryPreset p;

    Sound (const char* category, const char* name, const char* notes = "")
    {
        p.patch.category = category;
        p.patch.name = name;
        p.patch.notes = notes;
        p.patch.author = "Soliton";
    }

    // ---- any parameter -------------------------------------------------------------------
    Sound& set (int id, float v)
    {
        if (id < 0 || id >= kNumParams)
            fail (p.patch.name, "no such parameter");
        const auto& info = paramInfo (id);
        if (v < info.min - 1.0e-4f || v > info.max + 1.0e-4f)
            fail (p.patch.name, juce::String (info.id) + " = " + juce::String (v) + " is outside its range");
        p.values[id] = v;
        return *this;
    }

    Sound& o (int osc, int param, float v)      { return set (oscParam (osc, param), v); }
    Sound& f (int filter, int param, float v)   { return set (filterParam (filter, param), v); }
    Sound& e (int env, int param, float v)      { return set (envParam (env, param), v); }
    Sound& l (int lfo, int param, float v)      { return set (lfoParam (lfo, param), v); }

    // ---- sources -------------------------------------------------------------------------
    Sound& wave (int osc, const char* table, float position = 0.0f, float lvl = 0.8f)
    {
        if (findFactoryTable (table) < 0)
            fail (p.patch.name, juce::String ("no wavetable called ") + table);
        p.patch.osc[osc].table = juce::String ("factory:") + table;
        return o (osc, OscP::On, 1.0f).o (osc, OscP::Type, OscType::Wavetable).o (osc, OscP::Pos, position).o (osc, OscP::Level, lvl);
    }

    Sound& sample (int osc, const char* name, float lvl = 0.8f, float start = 0.0f)
    {
        useSample (osc, name);
        return o (osc, OscP::On, 1.0f).o (osc, OscP::Type, OscType::Sample).o (osc, OscP::Pos, start).o (osc, OscP::Level, lvl);
    }

    Sound& grain (int osc, const char* name, float position, float sizeSeconds, float perSecond, float lvl = 0.8f)
    {
        useSample (osc, name);
        return o (osc, OscP::On, 1.0f).o (osc, OscP::Type, OscType::Granular).o (osc, OscP::Pos, position).o (osc, OscP::Level, lvl)
              .o (osc, OscP::GrnSize, sizeSeconds).o (osc, OscP::GrnDensity, perSecond);
    }

    // spray: position scatter; pitchRandom: 0..1 (1 = an octave either way); scan: playback speed through the sample
    Sound& cloud (int osc, float spray, float pitchRandom = 0.0f, float scan = 0.0f, float width = 0.8f, float reverse = 0.0f, float shape = 0.5f)
    {
        return o (osc, OscP::GrnSpray, spray).o (osc, OscP::GrnPitchRand, pitchRandom).o (osc, OscP::GrnSpeed, scan)
              .o (osc, OscP::GrnWidth, width).o (osc, OscP::GrnReverse, reverse).o (osc, OscP::GrnShape, shape);
    }

    Sound& off (int osc)                                                { return o (osc, OscP::On, 0.0f); }
    Sound& tune (int osc, int octave, int semi = 0, float cents = 0.0f)  { return o (osc, OscP::Octave, (float) octave).o (osc, OscP::Semi, (float) semi).o (osc, OscP::Fine, cents); }
    Sound& pan (int osc, float where)                                   { return o (osc, OscP::Pan, where); }
    Sound& toFilter2 (int osc, float balance = 1.0f)                    { return o (osc, OscP::FilterBal, balance); }
    Sound& fixedPitch (int osc)                                         { return o (osc, OscP::KeyTrack, 0.0f); }
    Sound& warp (int osc, int mode, float amount)                       { return o (osc, OscP::WarpMode, (float) mode).o (osc, OscP::Warp, amount); }
    Sound& loop (int osc, int mode, float start = 0.0f, float end = 1.0f, float xfade = 0.1f)
    {
        return o (osc, OscP::SmpLoop, (float) mode).o (osc, OscP::SmpLoopStart, start).o (osc, OscP::SmpLoopEnd, end).o (osc, OscP::SmpXfade, xfade);
    }

    // start: 0..1 of a cycle; random: how much of the start phase is left to chance (0 = every note identical)
    Sound& phase (int osc, float start, float random)                   { return o (osc, OscP::Phase, start).o (osc, OscP::PhaseRand, random); }

    Sound& unison (int osc, int voices, float detune, float blend = 0.7f, float width = 0.9f)
    {
        return o (osc, OscP::UniVoices, (float) voices).o (osc, OscP::UniDetune, detune).o (osc, OscP::UniBlend, blend).o (osc, OscP::UniWidth, width);
    }

    Sound& xmod (int osc, int mode, int source, float amount)
    {
        return o (osc, OscP::XmodMode, (float) mode).o (osc, OscP::XmodSrc, (float) source).o (osc, OscP::Xmod, amount);
    }

    Sound& sub (int shape, int octave, float lvl, bool direct = false)
    {
        return set (pid::SubOn, 1.0f).set (pid::SubShape, (float) shape).set (pid::SubOctave, (float) octave)
              .set (pid::SubLevel, lvl).set (pid::SubDirect, direct ? 1.0f : 0.0f);
    }

    Sound& noise (int type, float lvl, float color = 0.0f, bool direct = false, float width = 1.0f)
    {
        return set (pid::NoiseOn, 1.0f).set (pid::NoiseType, (float) type).set (pid::NoiseLevel, lvl)
              .set (pid::NoiseColor, color).set (pid::NoiseDirect, direct ? 1.0f : 0.0f).set (pid::NoiseWidth, width);
    }

    // ---- filters -------------------------------------------------------------------------
    Sound& filter (int index, int type, float cutoffHz, float res = 0.15f, float drv = 0.0f, float keytrack = 0.0f)
    {
        return f (index, FltP::On, 1.0f).f (index, FltP::Type, (float) type).f (index, FltP::Cutoff, cutoffHz)
              .f (index, FltP::Res, res).f (index, FltP::Drive, drv).f (index, FltP::KeyTrack, keytrack);
    }

    Sound& morph (int index, float m)           { return f (index, FltP::Morph, m); }
    Sound& gain (int index, float db)           { return f (index, FltP::Level, db); }      // filter output level
    Sound& parallel()                           { return set (pid::FilterRouting, 0.0f); }

    // ---- envelopes (seconds) -------------------------------------------------------------
    Sound& env (int index, float attack, float decay, float sustain, float release)
    {
        return e (index, EnvP::Attack, attack).e (index, EnvP::Decay, decay).e (index, EnvP::Sustain, sustain).e (index, EnvP::Release, release);
    }

    // negative: fast at first (analogue); positive: slow at first
    Sound& envShape (int index, float attackCurve, float decayCurve, float releaseCurve)
    {
        return e (index, EnvP::AtkCurve, attackCurve).e (index, EnvP::DecCurve, decayCurve).e (index, EnvP::RelCurve, releaseCurve);
    }

    // ---- LFOs ----------------------------------------------------------------------------
    Sound& lfo (int index, const LfoShape& shape, int division, int mode = LfoMode::Trigger)        // locked to the tempo
    {
        p.patch.lfos.shape[index] = shape;
        return l (index, LfoP::Type, LfoType::Shape).l (index, LfoP::Sync, 1.0f).l (index, LfoP::Div, (float) division).l (index, LfoP::Mode, (float) mode);
    }

    Sound& lfoHz (int index, const LfoShape& shape, float hz, int mode = LfoMode::Trigger)
    {
        p.patch.lfos.shape[index] = shape;
        return l (index, LfoP::Type, LfoType::Shape).l (index, LfoP::Sync, 0.0f).l (index, LfoP::Rate, hz).l (index, LfoP::Mode, (float) mode);
    }

    Sound& lfoRandom (int index, bool smooth)   { return l (index, LfoP::Type, smooth ? (float) LfoType::SmoothRandom : (float) LfoType::SampleHold); }
    Sound& lfoFade (int index, float delay, float fadeIn) { return l (index, LfoP::Delay, delay).l (index, LfoP::Fade, fadeIn); }
    Sound& lfoSmooth (int index, float amount)  { return l (index, LfoP::Smooth, amount); }
    Sound& lfoPhase (int index, float start)    { return l (index, LfoP::Phase, start); }

    // ---- modulation ----------------------------------------------------------------------
    // LFOs, key tracking and pitch bend swing both ways around the knob; everything else pushes one way.
    Sound& mod (int source, int dest, float amount, int via = ModSrc::None)
    {
        return route (source, dest, amount, modSourceIsBipolar (source), via);
    }

    Sound& modUni (int source, int dest, float amount, int via = ModSrc::None)  { return route (source, dest, amount, false, via); }
    Sound& modBi (int source, int dest, float amount, int via = ModSrc::None)   { return route (source, dest, amount, true, via); }

    Sound& macro (int index, const char* name, float value = 0.0f)
    {
        p.patch.macroName[index] = name;
        return set (pid::Macro1 + index, value);
    }

    // Mod wheel vibrato on every oscillator that is switched on. Uses LFO 4.
    Sound& wheelVibrato (float cents = 22.0f, float hz = 5.6f)
    {
        lfoHz (3, LfoShape::sine(), hz, LfoMode::Trigger);
        for (int osc = 0; osc < kNumOscs; ++osc)
            if (p.values[oscParam (osc, OscP::On)] >= 0.5f)
                mod (ModSrc::Lfo4, fine (osc), ct (cents), ModSrc::ModWheel);
        return *this;
    }

    // Vibrato that fades in by itself after `delay` seconds. Uses LFO 3.
    Sound& autoVibrato (float cents, float hz, float delay, float fadeIn)
    {
        lfoHz (2, LfoShape::sine(), hz, LfoMode::Trigger).lfoFade (2, delay, fadeIn);
        for (int osc = 0; osc < kNumOscs; ++osc)
            if (p.values[oscParam (osc, OscP::On)] >= 0.5f)
                mod (ModSrc::Lfo3, fine (osc), ct (cents));
        return *this;
    }

    // ---- voice ---------------------------------------------------------------------------
    Sound& mono (float glideSeconds = 0.0f, bool legato = true, bool glideOnlyWhenLegato = true)
    {
        return set (pid::VoiceMode, legato ? (float) VoiceMode::Legato : (float) VoiceMode::Mono)
              .set (pid::GlideTime, glideSeconds).set (pid::GlideLegato, glideOnlyWhenLegato ? 1.0f : 0.0f);
    }

    Sound& voices (int count)                   { return set (pid::PolyVoices, (float) count); }
    Sound& glide (float seconds, bool onlyLegato = false) { return set (pid::GlideTime, seconds).set (pid::GlideLegato, onlyLegato ? 1.0f : 0.0f); }
    Sound& velocity (float sensitivity)         { return set (pid::VelSens, sensitivity); }
    Sound& bend (int semitones)                 { return set (pid::BendUp, (float) semitones).set (pid::BendDown, (float) semitones); }
    Sound& amp (float lvl)                      { return set (pid::AmpLevel, lvl); }

    Sound& arp (int mode, int division, float gate = 0.5f, int octaves = 1, float swing = 0.0f)
    {
        return set (pid::ArpOn, 1.0f).set (pid::ArpMode, (float) mode).set (pid::ArpRate, (float) division)
              .set (pid::ArpGate, gate).set (pid::ArpOctaves, (float) octaves).set (pid::ArpSwing, swing);
    }

    // ---- effects -------------------------------------------------------------------------
    Sound& dist (int type, float drv, float mix = 1.0f, float tone = 1.0f, float levelDb = 0.0f)
    {
        return set (pid::DistOn, 1.0f).set (pid::DistType, (float) type).set (pid::DistDrive, drv).set (pid::DistMix, mix)
              .set (pid::DistTone, tone).set (pid::DistLevel, levelDb);
    }

    Sound& fxFilter (int type, float cutoffHz, float res = 0.15f, float mix = 1.0f, float morphAmount = 0.0f, float drv = 0.0f)
    {
        return set (pid::FxfOn, 1.0f).set (pid::FxfType, (float) type).set (pid::FxfCutoff, cutoffHz).set (pid::FxfRes, res)
              .set (pid::FxfMix, mix).set (pid::FxfMorph, morphAmount).set (pid::FxfDrive, drv);
    }

    Sound& hyper (float mix = 0.4f, float detune = 0.3f, int count = 4, float dimension = 0.0f, float rate = 0.4f)
    {
        return set (pid::HyperOn, 1.0f).set (pid::HyperMix, mix).set (pid::HyperDetune, detune).set (pid::HyperVoices, (float) count)
              .set (pid::HyperDimension, dimension).set (pid::HyperRate, rate);
    }

    Sound& chorus (float mix = 0.5f, float rateHz = 0.6f, float depth = 0.5f, float delayMs = 8.0f, float feedback = 0.1f)
    {
        return set (pid::ChorusOn, 1.0f).set (pid::ChorusMix, mix).set (pid::ChorusRate, rateHz).set (pid::ChorusDepth, depth)
              .set (pid::ChorusDelay, delayMs).set (pid::ChorusFb, feedback);
    }

    Sound& flanger (float mix = 0.5f, float rateHz = 0.25f, float depth = 0.6f, float feedback = 0.5f, float stereo = 0.5f)
    {
        return set (pid::FlangerOn, 1.0f).set (pid::FlangerMix, mix).set (pid::FlangerRate, rateHz).set (pid::FlangerDepth, depth)
              .set (pid::FlangerFb, feedback).set (pid::FlangerStereo, stereo);
    }

    Sound& phaser (float mix = 0.5f, float rateHz = 0.4f, float depth = 0.6f, float freqHz = 800.0f, float feedback = 0.4f, float stereo = 0.5f)
    {
        return set (pid::PhaserOn, 1.0f).set (pid::PhaserMix, mix).set (pid::PhaserRate, rateHz).set (pid::PhaserDepth, depth)
              .set (pid::PhaserFreq, freqHz).set (pid::PhaserFb, feedback).set (pid::PhaserStereo, stereo);
    }

    Sound& delay (int division, float feedback, float mix, int mode = DelayMode::PingPong)
    {
        return set (pid::DelayOn, 1.0f).set (pid::DelaySync, 1.0f).set (pid::DelayDiv, (float) division).set (pid::DelayFb, feedback)
              .set (pid::DelayMix, mix).set (pid::DelayMode, (float) mode);
    }

    Sound& delayMs (float ms, float feedback, float mix, int mode = DelayMode::Stereo)
    {
        return set (pid::DelayOn, 1.0f).set (pid::DelaySync, 0.0f).set (pid::DelayTime, ms).set (pid::DelayFb, feedback)
              .set (pid::DelayMix, mix).set (pid::DelayMode, (float) mode);
    }

    Sound& delayTone (float lowCutHz, float highCutHz)  { return set (pid::DelayLowCut, lowCutHz).set (pid::DelayHighCut, highCutHz); }

    Sound& reverb (float mix, float decaySeconds, float size = 0.6f, float damping = 0.5f)
    {
        return set (pid::ReverbOn, 1.0f).set (pid::ReverbMix, mix).set (pid::ReverbDecay, decaySeconds).set (pid::ReverbSize, size)
              .set (pid::ReverbDamp, damping);
    }

    Sound& reverbTone (float lowCutHz, float highCutHz, float predelayMs = 10.0f, float modulation = 0.3f)
    {
        return set (pid::ReverbLowCut, lowCutHz).set (pid::ReverbHighCut, highCutHz).set (pid::ReverbPredelay, predelayMs).set (pid::ReverbMod, modulation);
    }

    Sound& eq (float lowDb, float midDb, float highDb, float midHz = 1000.0f, float lowHz = 120.0f, float highHz = 6000.0f, float midQ = 1.0f)
    {
        return set (pid::EqOn, 1.0f).set (pid::EqLowGain, lowDb).set (pid::EqMidGain, midDb).set (pid::EqHighGain, highDb)
              .set (pid::EqMidFreq, midHz).set (pid::EqLowFreq, lowHz).set (pid::EqHighFreq, highHz).set (pid::EqMidQ, midQ);
    }

    Sound& comp (float thresholdDb, float ratio, float makeupDb = 0.0f, float attackMs = 10.0f, float releaseMs = 120.0f, float mix = 1.0f)
    {
        return set (pid::CompOn, 1.0f).set (pid::CompThresh, thresholdDb).set (pid::CompRatio, ratio).set (pid::CompMakeup, makeupDb)
              .set (pid::CompAttack, attackMs).set (pid::CompRelease, releaseMs).set (pid::CompMix, mix);
    }

    Sound& multiband (float depth, float outDb = 0.0f, float time = 0.5f, float lowDb = 0.0f, float midDb = 0.0f, float highDb = 0.0f)
    {
        return set (pid::MbOn, 1.0f).set (pid::MbDepth, depth).set (pid::MbOut, outDb).set (pid::MbTime, time)
              .set (pid::MbLow, lowDb).set (pid::MbMid, midDb).set (pid::MbHigh, highDb);
    }

    // The effects named here run first, in this order; the rest keep their usual order after them.
    Sound& fxFirst (std::initializer_list<int> first)
    {
        FxOrder order;
        int n = 0;
        bool used[Fx::Count] {};
        for (int fx : first)
        {
            if (fx < 0 || fx >= Fx::Count || used[fx])
                fail (p.patch.name, "bad effect order");
            order.slot[n++] = (uint8_t) fx;
            used[fx] = true;
        }
        for (int fx = 0; fx < Fx::Count; ++fx)
            if (! used[fx])
                order.slot[n++] = (uint8_t) fx;
        p.patch.fxOrder = order;
        return *this;
    }

private:
    void useSample (int osc, const char* name)
    {
        const int index = findFactorySample (name);
        if (index < 0)
            fail (p.patch.name, juce::String ("no sample called ") + name);
        const auto& info = factorySampleInfo (index);
        p.patch.osc[osc].sample = juce::String ("factory:") + name;
        o (osc, OscP::SmpRoot, info.rootNote);
        o (osc, OscP::SmpLoop, info.loopable ? (float) LoopMode::Forward : (float) LoopMode::OneShot);
    }

    Sound& route (int source, int dest, float amount, bool bipolar, int via)
    {
        if (source <= ModSrc::None || source >= ModSrc::Count || dest < 0 || dest >= kNumParams)
            fail (p.patch.name, "bad modulation route");
        if (! paramInfo (dest).isModulatable())
            fail (p.patch.name, juce::String (paramInfo (dest).id) + " cannot be modulated");
        if (amount < -1.0f || amount > 1.0f)
            fail (p.patch.name, juce::String ("modulation depth out of range for ") + paramInfo (dest).id);
        if (p.patch.matrix.find (source, dest) >= 0)
            fail (p.patch.name, juce::String (modSourceName (source)) + " -> " + paramInfo (dest).id + " is routed twice");
        if (p.patch.matrix.add (source, dest, amount, bipolar, via) < 0)
            fail (p.patch.name, "too many modulation routes");
        return *this;
    }
};

struct Bank
{
    std::vector<Sound> sounds;

    Sound& add (const char* category, const char* name, const char* notes = "")
    {
        sounds.emplace_back (category, name, notes);
        return sounds.back();
    }
};

// One function per group of categories (PresetsSynth.cpp, PresetsSpace.cpp, PresetsMotion.cpp).
void addSynthSounds (Bank&);        // Templates, Bass, Lead, Pluck, Keys, Brass
void addSpaceSounds (Bank&);        // Pad, Strings, Bells, Texture, Vocal
void addMotionSounds (Bank&);       // Arp, Sequence, FX, Drums

} // namespace soliton::bank
