// Factory bank, part 2: Pad, Strings, Bells, Texture, Vocal.
#include "PresetBuilder.h"

namespace soliton::bank
{

namespace M = sol::ModSrc;
namespace FT = sol::FilterType;

void addSpaceSounds (Bank& b)
{
    // =========================================================================================
    // Pad
    // =========================================================================================
    b.add ("Pad", "Warm Analog", "A soft, slowly breathing analogue pad. M1 cutoff, M2 detune, M3 chorus, M4 space.")
        .wave (A, "Analog Saw", 0.8f).unison (A, 2, 0.2f)
        .wave (B, "Analog Saw", 0.8f, 0.7f).tune (B, 0, 0, -8.0f)
        .wave (C, "Basic Shapes", 0.25f, 0.5f).tune (C, -1)
        .filter (0, FT::LP24, 700.0f, 0.12f, 0.1f, 0.35f)
        .env (1, 1.2f, 2.0f, 0.6f, 1.5f).mod (M::Env2, cut (0), oct (1.8f))
        .lfoHz (0, LfoShape::sine(), 0.12f, LfoMode::Free).mod (M::Lfo1, cut (0), oct (0.4f))
        .env (0, 0.5f, 1.0f, 0.9f, 1.8f)
        .chorus (0.4f, 0.4f, 0.5f).reverb (0.3f, 3.5f, 0.7f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (3.0f))
        .macro (1, "DETUNE").mod (M::Macro2, detuneOf (A), 0.3f).mod (M::Macro2, fine (B), -ct (14.0f))
        .macro (2, "CHORUS").mod (M::Macro3, pid::ChorusDepth, 0.4f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Pad", "Evolving Tables", "Two wavetables drifting at different speeds, so it never quite repeats. The mod wheel pushes the scan. M1 scan, M2 dark, M3 echo, M4 space.")
        .wave (A, "Harmonic Sweep", 0.3f).unison (A, 3, 0.18f)
        .wave (B, "Spectral Tilt", 0.4f, 0.6f).tune (B, -1).unison (B, 2, 0.15f)
        .lfoHz (0, LfoShape::sine(), 0.07f, LfoMode::Free).mod (M::Lfo1, pos (A), 0.28f)
        .lfoHz (1, LfoShape::triangle(), 0.045f, LfoMode::Free).mod (M::Lfo2, pos (B), 0.3f)
        .mod (M::ModWheel, pos (A), 0.3f)
        .filter (0, FT::LP12, 6000.0f, 0.1f, 0.0f, 0.3f)
        .env (0, 0.9f, 1.0f, 1.0f, 2.5f)
        .chorus (0.3f).delay (Quarter, 0.35f, 0.15f).reverb (0.38f, 5.0f, 0.8f)
        .macro (0, "SCAN").mod (M::Macro1, pos (A), 0.3f).mod (M::Macro1, pos (B), 0.25f)
        .macro (1, "DARK").mod (M::Macro2, cut (0), -oct (3.0f))
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Pad", "Velvet", "A sampled warm pad with a quiet layer of saws for definition. M1 saws, M2 tone, M3 space.")
        .sample (A, "Warm Pad")
        .wave (B, "Analog Saw", 0.6f, 0.35f).unison (B, 3, 0.2f)
        .filter (0, FT::LP12, 1800.0f, 0.08f, 0.0f, 0.3f)
        .env (0, 0.7f, 1.0f, 1.0f, 2.0f)
        .chorus (0.3f).reverb (0.32f, 4.0f, 0.75f)
        .macro (0, "SAWS").mod (M::Macro1, level (B), 0.4f)
        .macro (1, "TONE").mod (M::Macro2, cut (0), oct (2.5f))
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Pad", "Glass Cathedral", "Glassy sustained tones in a very large room. M1 glass, M2 echo, M3 space.")
        .sample (A, "Glass Pad")
        .wave (B, "Glass", 0.4f, 0.4f).tune (B, 1)
        .lfoHz (0, LfoShape::sine(), 0.1f, LfoMode::Free).mod (M::Lfo1, pos (B), 0.3f)
        .env (0, 0.6f, 1.0f, 1.0f, 3.0f)
        .delay (QuarterD, 0.4f, 0.18f).reverb (0.45f, 7.0f, 0.9f, 0.35f)
        .macro (0, "GLASS").mod (M::Macro1, level (B), 0.35f)
        .macro (1, "ECHO").mod (M::Macro2, pid::DelayMix, 0.3f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Pad", "Shimmer Rise", "A pad whose high sparkle blooms a few seconds into each chord. M1 sparkle, M2 width, M3 space.")
        .sample (A, "Shimmer")
        .wave (B, "Shimmer", 0.2f, 0.5f)
        .env (1, 2.5f, 2.0f, 1.0f, 2.0f).mod (M::Env2, pos (B), 0.7f)
        .env (0, 1.0f, 1.0f, 1.0f, 3.5f)
        .hyper (0.25f, 0.3f, 4, 0.5f).reverb (0.5f, 9.0f, 0.95f, 0.3f)
        .macro (0, "SPARKLE").mod (M::Macro1, level (B), 0.2f).mod (M::Macro1, pid::ReverbHighCut, 0.2f)
        .macro (1, "WIDTH").mod (M::Macro2, pid::HyperMix, 0.4f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbDecay, 0.2f);

    b.add ("Pad", "Deep Space", "A dark, slowly turning drone pad for the low end of a film score. M1 opens it, M2 phaser, M3 space.")
        .sample (A, "Deep Drone")
        .wave (B, "Sine", 0.0f, 0.5f).tune (B, -1)
        .wave (C, "Fractal", 0.3f, 0.3f).unison (C, 2, 0.1f)
        .filter (0, FT::LP24, 600.0f, 0.2f, 0.0f, 0.2f)
        .lfoHz (0, LfoShape::sine(), 0.05f, LfoMode::Free).mod (M::Lfo1, cut (0), oct (1.0f)).mod (M::Lfo1, pos (C), 0.3f)
        .env (0, 1.5f, 1.0f, 1.0f, 4.0f)
        .phaser (0.3f, 0.08f, 0.6f, 500.0f).reverb (0.5f, 10.0f, 1.0f, 0.6f)
        .macro (0, "OPEN").mod (M::Macro1, cut (0), oct (3.0f))
        .macro (1, "PHASER").mod (M::Macro2, pid::PhaserMix, 0.4f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.3f);

    b.add ("Pad", "PWM Ensemble", "Two pulse waves with slowly moving widths: the classic string-machine pad. M1 cutoff, M2 pulse depth, M3 chorus, M4 space.")
        .wave (A, "Pulse Width", 0.3f)
        .wave (B, "Pulse Width", 0.4f, 0.75f).tune (B, 0, 0, 10.0f)
        .sub (SubShape::Triangle, -1, 0.4f)
        .lfoHz (0, LfoShape::triangle(), 0.35f, LfoMode::Free).mod (M::Lfo1, pos (A), 0.25f)
        .lfoHz (1, LfoShape::triangle(), 0.27f, LfoMode::Free).mod (M::Lfo2, pos (B), 0.25f)
        .filter (0, FT::LP24, 2200.0f, 0.1f, 0.0f, 0.3f)
        .env (0, 0.35f, 1.0f, 0.9f, 1.2f)
        .chorus (0.5f, 0.5f, 0.6f).reverb (0.28f, 3.0f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (2.5f))
        .macro (1, "PULSE").mod (M::Macro2, pos (A), 0.25f).mod (M::Macro2, pos (B), 0.2f)
        .macro (2, "CHORUS").mod (M::Macro3, pid::ChorusDepth, 0.4f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Pad", "Slow Sweep", "Unison saws under a filter that opens and closes over four bars. M1 cutoff, M2 resonance, M3 phaser, M4 space.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 5, 0.28f)
        .wave (B, "Basic Shapes", 0.5f, 0.6f).tune (B, 1).unison (B, 3, 0.25f)
        .filter (0, FT::LP24, 900.0f, 0.3f, 0.15f, 0.2f)
        .lfo (0, LfoShape::sine(), Bars4, LfoMode::Free).mod (M::Lfo1, cut (0), oct (2.2f))
        .env (0, 0.4f, 1.0f, 1.0f, 1.6f)
        .phaser (0.35f, 0.12f, 0.6f, 700.0f, 0.5f).reverb (0.3f, 3.5f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (2.5f))
        .macro (1, "RESONANCE").mod (M::Macro2, reso (0), 0.4f)
        .macro (2, "PHASER").mod (M::Macro3, pid::PhaserMix, 0.4f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Pad", "Granular Cloud", "A cloud of grains drifting through a glass pad. M1 position, M2 scatter, M3 grain size, M4 space.")
        .grain (A, "Glass Pad", 0.35f, 0.22f, 32.0f).cloud (A, 0.45f, 0.05f, 0.12f, 1.0f)
        .wave (B, "Sine", 0.0f, 0.4f)
        .lfoHz (0, LfoShape::sine(), 0.06f, LfoMode::Free).mod (M::Lfo1, pos (A), 0.25f)
        .env (0, 0.8f, 1.0f, 1.0f, 3.0f)
        .reverb (0.45f, 7.0f, 0.9f)
        .macro (0, "POSITION").mod (M::Macro1, pos (A), 0.4f)
        .macro (1, "SCATTER").mod (M::Macro2, oscParam (A, OscP::GrnSpray), 0.5f)
        .macro (2, "SIZE").mod (M::Macro3, oscParam (A, OscP::GrnSize), 0.3f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Pad", "Cold Steel", "Bowed metal with a ring-modulated edge: tense and cinematic. M1 edge, M2 flanger, M3 space.")
        .sample (A, "Bowed Metal")
        .wave (B, "Ring Metal", 0.2f, 0.3f).tune (B, 1)
        .filter (0, FT::LP12, 3500.0f, 0.2f)
        .lfoHz (0, LfoShape::triangle(), 0.07f, LfoMode::Free).mod (M::Lfo1, pos (B), 0.15f)
        .env (0, 1.0f, 1.0f, 1.0f, 3.0f)
        .flanger (0.25f, 0.1f, 0.5f, 0.4f).reverb (0.45f, 6.0f, 0.85f)
        .macro (0, "EDGE").mod (M::Macro1, level (B), 0.4f).mod (M::Macro1, pos (B), 0.3f)
        .macro (1, "FLANGER").mod (M::Macro2, pid::FlangerMix, 0.4f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Pad", "Lush Saws", "The big, wide supersaw pad. M1 cutoff, M2 detune, M3 width, M4 space.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 7, 0.3f, 0.75f, 1.0f)
        .wave (B, "Basic Shapes", 0.5f, 0.65f).tune (B, 1).unison (B, 5, 0.34f, 0.75f, 1.0f)
        .sub (SubShape::Sine, -1, 0.45f)
        .filter (0, FT::LP12, 2200.0f, 0.08f, 0.0f, 0.3f)
        .env (1, 0.8f, 1.5f, 0.7f, 1.5f).mod (M::Env2, cut (0), oct (1.2f))
        .env (0, 0.35f, 1.0f, 1.0f, 1.4f)
        .voices (10)
        .hyper (0.3f, 0.3f, 4, 0.4f).reverb (0.32f, 3.6f, 0.75f).eq (0.0f, 0.0f, 2.5f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (2.5f))
        .macro (1, "DETUNE").mod (M::Macro2, detuneOf (A), 0.3f).mod (M::Macro2, detuneOf (B), 0.3f)
        .macro (2, "WIDTH").mod (M::Macro3, pid::HyperDimension, 0.5f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Pad", "Wood Wind", "A hollow reed ensemble with a flute an octave above. Vibrato fades in. M1 flute, M2 tone, M3 space.")
        .sample (A, "Hollow Reed")
        .wave (B, "Flute", 0.5f, 0.45f).tune (B, 1)
        .filter (0, FT::LP12, 3000.0f, 0.1f)
        .env (0, 0.4f, 1.0f, 1.0f, 1.4f)
        .chorus (0.25f).reverb (0.3f, 3.0f)
        .macro (0, "FLUTE").mod (M::Macro1, level (B), 0.35f)
        .macro (1, "TONE").mod (M::Macro2, cut (0), oct (2.0f))
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f)
        .autoVibrato (6.0f, 4.6f, 0.8f, 1.0f);

    b.add ("Pad", "Cathedral Organ", "A pipe organ heard from the back of the nave. M1 mixtures, M2 pedal, M3 space.")
        .sample (A, "Organ Hall")
        .wave (B, "Organ", 0.75f, 0.3f)
        .wave (C, "Organ", 0.2f, 0.4f).tune (C, -1)
        .env (0, 0.15f, 1.0f, 1.0f, 1.2f)
        .velocity (0.1f)
        .reverb (0.42f, 6.0f, 0.95f, 0.4f)
        .macro (0, "MIXTURES").mod (M::Macro1, level (B), 0.45f)
        .macro (1, "PEDAL").mod (M::Macro2, level (C), 0.4f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Pad", "Dusty Memory", "A lo-fi pad on worn tape, with crackle. M1 wobble, M2 crackle, M3 tone, M4 space.")
        .wave (A, "Electric Piano", 0.15f).unison (A, 2, 0.16f)
        .wave (B, "Analog Saw", 0.45f, 0.45f).tune (B, 0, 0, -6.0f)
        .sample (C, "Vinyl", 0.35f).fixedPitch (C).toFilter2 (C)
        .lfoHz (0, LfoShape::sine(), 0.6f, LfoMode::Free)
        .mod (M::Lfo1, fine (A), ct (18.0f), M::Macro1).mod (M::Lfo1, fine (B), ct (18.0f), M::Macro1)
        .lfoHz (1, LfoShape::sine(), 7.0f, LfoMode::Free).mod (M::Lfo2, fine (A), ct (2.0f)).mod (M::Lfo2, fine (B), ct (2.0f))
        .filter (0, FT::LP12, 1900.0f, 0.1f, 0.25f, 0.3f)
        .env (0, 0.25f, 1.5f, 0.8f, 1.6f)
        .dist (DistType::Tape, 0.35f, 0.7f, 0.6f).chorus (0.2f).reverb (0.28f, 2.8f)
        .macro (0, "WOBBLE", 0.5f)
        .macro (1, "CRACKLE").mod (M::Macro2, level (C), 0.4f)
        .macro (2, "TONE").mod (M::Macro3, cut (0), oct (2.0f))
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Pad", "Liquid", "Phasing and comb-filtered wavetables that swirl like water. M1 swirl, M2 flanger, M3 dark, M4 space.")
        .wave (A, "Phaser Sweep", 0.3f).unison (A, 3, 0.2f)
        .wave (B, "Comb Sweep", 0.4f, 0.5f).tune (B, -1)
        .lfoHz (0, LfoShape::sine(), 0.09f, LfoMode::Free).mod (M::Lfo1, pos (A), 0.3f)
        .lfoHz (1, LfoShape::sine(), 0.06f, LfoMode::Free).mod (M::Lfo2, pos (B), 0.35f)
        .filter (0, FT::LP12, 7000.0f, 0.1f)
        .env (0, 0.6f, 1.0f, 1.0f, 2.2f)
        .flanger (0.3f, 0.07f, 0.6f, 0.45f).reverb (0.36f, 4.5f, 0.8f)
        .macro (0, "SWIRL").mod (M::Macro1, lfoRate (0), rateX2 * 3.0f).mod (M::Macro1, lfoRate (1), rateX2 * 3.0f)
        .macro (1, "FLANGER").mod (M::Macro2, pid::FlangerMix, 0.4f)
        .macro (2, "DARK").mod (M::Macro3, cut (0), -oct (3.5f))
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Pad", "Aurora", "An airy pad where every note of a chord settles on a different overtone. M1 overtone, M2 air, M3 echo, M4 space.")
        .wave (A, "Overtones", 0.1f)
        .wave (B, "Sine", 0.0f, 0.5f)
        .sample (C, "Air", 0.4f)
        .lfoHz (0, LfoShape::triangle(), 0.05f, LfoMode::Free).mod (M::Lfo1, pos (A), 0.12f)
        .mod (M::Random, pos (A), 0.2f)
        .env (0, 1.2f, 1.0f, 1.0f, 3.5f)
        .delay (Quarter, 0.45f, 0.2f).reverb (0.5f, 8.0f, 0.9f, 0.3f)
        .macro (0, "OVERTONE").mod (M::Macro1, pos (A), 0.3f)
        .macro (1, "AIR").mod (M::Macro2, level (C), 0.4f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbDecay, 0.2f);

    b.add ("Pad", "Dark Matter", "A low, brooding pad with brown noise in it. M1 opens it, M2 noise, M3 space.")
        .wave (A, "Resonant Saw", 0.3f).tune (A, -1).unison (A, 3, 0.22f)
        .wave (B, "Spectral Tilt", 0.15f, 0.6f)
        .noise (NoiseType::Brown, 0.25f, -0.3f)
        .filter (0, FT::LP24, 380.0f, 0.25f, 0.2f, 0.2f)
        .lfoHz (0, LfoShape::sine(), 0.08f, LfoMode::Free).mod (M::Lfo1, cut (0), oct (0.9f)).mod (M::Lfo1, pos (A), 0.2f)
        .env (0, 1.4f, 1.0f, 1.0f, 3.0f)
        .reverb (0.42f, 8.0f, 0.95f, 0.7f)
        .macro (0, "OPEN").mod (M::Macro1, cut (0), oct (3.0f))
        .macro (1, "NOISE").mod (M::Macro2, pid::NoiseLevel, 0.4f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    // =========================================================================================
    // Strings
    // =========================================================================================
    b.add ("Strings", "Analog Strings", "A sampled string machine with its ensemble chorus. M1 slower attack, M2 tone, M3 ensemble, M4 hall.")
        .sample (A, "Analog Strings")
        .filter (0, FT::LP12, 5000.0f, 0.05f, 0.0f, 0.3f)
        .env (0, 0.25f, 1.0f, 1.0f, 0.9f)
        .chorus (0.35f, 0.5f, 0.5f).reverb (0.25f, 2.6f)
        .macro (0, "ATTACK").mod (M::Macro1, envP (0, EnvP::Attack), 0.25f)
        .macro (1, "TONE").mod (M::Macro2, cut (0), -oct (3.0f))
        .macro (2, "ENSEMBLE").mod (M::Macro3, pid::ChorusDepth, 0.4f)
        .macro (3, "HALL").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Strings", "Solina", "Saws through a thick triple chorus: the seventies string ensemble. M1 tone, M2 ensemble, M3 phaser, M4 hall.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 3, 0.2f)
        .wave (B, "Basic Shapes", 0.5f, 0.7f).tune (B, 1).unison (B, 3, 0.2f)
        .filter (0, FT::HP12, 220.0f, 0.05f).filter (1, FT::LP12, 3800.0f, 0.08f)
        .env (0, 0.18f, 1.0f, 1.0f, 0.7f)
        .hyper (0.35f, 0.25f, 5, 0.6f, 0.5f).chorus (0.6f, 0.7f, 0.7f, 10.0f, 0.15f)
        .phaser (0.0f, 0.3f, 0.6f, 900.0f, 0.4f).reverb (0.22f, 2.4f)
        .macro (0, "TONE").mod (M::Macro1, cut (1), oct (1.5f))
        .macro (1, "ENSEMBLE").mod (M::Macro2, pid::HyperMix, 0.4f)
        .macro (2, "PHASER").mod (M::Macro3, pid::PhaserMix, 0.5f)
        .macro (3, "HALL").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Strings", "Slow Bow", "A string section that eases into each chord, with vibrato arriving late. M1 slower bow, M2 tone, M3 hall.")
        .wave (A, "Strings", 0.4f).unison (A, 4, 0.2f, 0.8f, 1.0f)
        .wave (B, "Strings", 0.6f, 0.6f).tune (B, -1).unison (B, 2, 0.15f)
        .filter (0, FT::LP12, 2600.0f, 0.05f, 0.0f, 0.4f)
        .env (1, 1.2f, 1.5f, 0.7f, 1.0f).mod (M::Env2, cut (0), oct (1.0f))
        .env (0, 0.9f, 1.0f, 1.0f, 1.2f)
        .reverb (0.3f, 3.0f, 0.75f)
        .macro (0, "BOW").mod (M::Macro1, envP (0, EnvP::Attack), 0.2f)
        .macro (1, "TONE").mod (M::Macro2, cut (0), oct (1.5f)).mod (M::Macro2, pos (A), 0.4f)
        .macro (2, "HALL").mod (M::Macro3, pid::ReverbMix, 0.4f)
        .autoVibrato (7.0f, 5.2f, 0.7f, 1.2f);

    b.add ("Strings", "Pizzicato", "Short plucked strings. Play harder for a brighter pluck. M1 length, M2 tone, M3 hall.")
        .wave (A, "Strings", 0.5f)
        .wave (B, "Pluck Decay", 0.3f, 0.6f)
        .filter (0, FT::LP12, 900.0f, 0.1f, 0.0f, 0.5f)
        .env (1, 0.001f, 0.12f, 0.0f, 0.12f).mod (M::Env2, cut (0), oct (3.0f))
        .mod (M::Velocity, cut (0), oct (1.0f))
        .env (0, 0.001f, 0.32f, 0.0f, 0.25f)
        .reverb (0.26f, 1.8f, 0.6f)
        .macro (0, "LENGTH").mod (M::Macro1, envP (0, EnvP::Decay), 0.2f)
        .macro (1, "TONE").mod (M::Macro2, cut (0), oct (2.0f))
        .macro (2, "HALL").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Strings", "Cinema Strings", "A full section over three octaves in a scoring stage. The mod wheel adds brightness for swells. M1 high strings, M2 low strings, M3 hall.")
        .sample (A, "Analog Strings")
        .wave (B, "Strings", 0.5f, 0.55f).tune (B, 1).unison (B, 4, 0.22f, 0.8f, 1.0f)
        .wave (C, "Strings", 0.3f, 0.5f).tune (C, -1).unison (C, 2, 0.15f)
        .filter (0, FT::LP12, 3200.0f, 0.05f, 0.0f, 0.3f)
        .mod (M::ModWheel, cut (0), oct (1.5f))
        .env (0, 0.45f, 1.0f, 1.0f, 1.4f)
        .voices (10)
        .reverb (0.38f, 4.2f, 0.85f, 0.45f).eq (1.5f, 0.0f, 2.0f)
        .macro (0, "HIGHS").mod (M::Macro1, level (B), 0.3f)
        .macro (1, "LOWS").mod (M::Macro2, level (C), 0.35f)
        .macro (2, "HALL").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Strings", "Tremolo Strings", "Strings played with a fast, nervous bow. M1 tremolo depth, M2 tremolo speed, M3 hall.")
        .wave (A, "Strings", 0.55f).unison (A, 4, 0.2f)
        .sample (B, "Analog Strings", 0.6f)
        .lfoHz (0, LfoShape::triangle(), 11.0f, LfoMode::Trigger).lfoSmooth (0, 0.05f)
        .modUni (M::Lfo1, pid::AmpLevel, -0.55f, M::Macro1)
        .filter (0, FT::LP12, 4200.0f, 0.05f)
        .env (0, 0.08f, 1.0f, 1.0f, 0.5f)
        .reverb (0.3f, 2.8f)
        .macro (0, "TREMOLO", 0.8f)
        .macro (1, "SPEED").mod (M::Macro2, lfoRate (0), rateX2)
        .macro (2, "HALL").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Strings", "Solo Bow", "A single bowed string for melodies. Overlap notes to slide; vibrato fades in. M1 tone, M2 bow noise, M3 hall.")
        .wave (A, "Strings", 0.6f)
        .noise (NoiseType::Pink, 0.08f, 0.4f)
        .filter (0, FT::LP12, 3000.0f, 0.1f, 0.0f, 0.5f)
        .mod (M::Velocity, cut (0), oct (1.0f))
        .env (0, 0.09f, 0.4f, 0.9f, 0.3f)
        .mono (0.07f)
        .reverb (0.28f, 2.6f)
        .macro (0, "TONE").mod (M::Macro1, cut (0), oct (1.5f)).mod (M::Macro1, pos (A), 0.3f)
        .macro (1, "BOW NOISE").mod (M::Macro2, pid::NoiseLevel, 0.3f)
        .macro (2, "HALL").mod (M::Macro3, pid::ReverbMix, 0.4f)
        .autoVibrato (16.0f, 5.6f, 0.3f, 0.6f).wheelVibrato (25.0f);

    // =========================================================================================
    // Bells
    // =========================================================================================
    b.add ("Bells", "FM Bell", "A clear FM bell: bright when struck, pure as it rings. Play harder for more clang. M1 clang, M2 chorus, M3 space.")
        .wave (A, "Sine").phase (A, 0.0f, 0.0f)
        .wave (B, "Sine", 0.0f, 0.0f).tune (B, 1, 10, -31.0f)
        .xmod (A, XmodMode::FM, XmodSrc::OscB, 0.1f)
        .env (1, 0.001f, 1.6f, 0.0f, 1.6f).mod (M::Env2, xmodOf (A), 0.32f)
        .mod (M::Velocity, xmodOf (A), 0.12f)
        .env (0, 0.001f, 3.5f, 0.0f, 2.5f).envShape (0, 0.0f, -0.4f, -0.4f)
        .chorus (0.2f).reverb (0.32f, 3.5f, 0.8f)
        .macro (0, "CLANG").mod (M::Macro1, xmodOf (A), 0.25f)
        .macro (1, "CHORUS").mod (M::Macro2, pid::ChorusMix, 0.4f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Bells", "Glass Bells", "Glass struck with a soft mallet, with a high sine singing on top. M1 glass, M2 echo, M3 space.")
        .wave (A, "Glass", 0.55f)
        .sample (B, "Glass Hit", 0.55f)
        .wave (C, "Sine", 0.0f, 0.35f).tune (C, 2)
        .mod (M::Velocity, pos (A), 0.2f)
        .env (0, 0.001f, 2.6f, 0.0f, 2.0f)
        .delay (EighthD, 0.3f, 0.15f).reverb (0.36f, 4.0f, 0.85f)
        .macro (0, "GLASS").mod (M::Macro1, pos (A), -0.5f)
        .macro (1, "ECHO").mod (M::Macro2, pid::DelayMix, 0.3f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Bells", "Tubular", "A large church bell, rich at the strike and long in the ring. M1 strike, M2 space.")
        .sample (A, "Bell")
        .wave (B, "Bell Tones", 0.5f, 0.5f)
        .env (1, 0.001f, 2.0f, 0.0f, 2.0f).mod (M::Env2, pos (B), 0.4f)
        .env (0, 0.001f, 5.0f, 0.0f, 3.0f)
        .reverb (0.34f, 4.5f, 0.9f)
        .macro (0, "STRIKE").mod (M::Macro1, pos (B), 0.3f).mod (M::Macro1, level (B), 0.2f)
        .macro (1, "SPACE").mod (M::Macro2, pid::ReverbMix, 0.4f);

    b.add ("Bells", "Crystal", "Thin, ring-modulated chimes with a long echo. M1 metal, M2 echo, M3 space.")
        .wave (A, "Ring Metal", 0.35f)
        .wave (B, "Sine", 0.0f, 0.5f).tune (B, 1)
        .env (1, 0.001f, 0.4f, 0.0f, 0.4f).mod (M::Env2, pos (A), 0.3f)
        .filter (0, FT::HP12, 300.0f, 0.05f)
        .env (0, 0.001f, 1.8f, 0.0f, 1.5f)
        .delay (Eighth, 0.4f, 0.22f).reverb (0.4f, 5.0f, 0.9f, 0.3f)
        .macro (0, "METAL").mod (M::Macro1, pos (A), 0.4f)
        .macro (1, "ECHO").mod (M::Macro2, pid::DelayMix, 0.3f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Bells", "Celesta", "A small, sweet keyboard bell. Play harder for more sparkle. M1 body, M2 room.")
        .sample (A, "Music Box")
        .wave (B, "Basic Shapes", 0.2f, 0.5f)
        .filter (0, FT::LP12, 5000.0f, 0.05f, 0.0f, 0.5f)
        .mod (M::Velocity, cut (0), oct (1.0f))
        .env (0, 0.001f, 1.6f, 0.0f, 0.9f)
        .reverb (0.26f, 2.4f)
        .macro (0, "BODY").mod (M::Macro1, level (B), 0.35f)
        .macro (1, "ROOM").mod (M::Macro2, pid::ReverbMix, 0.4f);

    b.add ("Bells", "Gamelan", "Bronze gongs and metallophones: no two strikes are tuned quite alike. M1 clang, M2 bronze, M3 room.")
        .wave (A, "Bell Tones", 0.75f)
        .wave (B, "Sine", 0.0f, 0.0f).tune (B, 1, 4, 37.0f)
        .xmod (A, XmodMode::FM, XmodSrc::OscB, 0.12f)
        .env (1, 0.001f, 0.6f, 0.0f, 0.6f).mod (M::Env2, xmodOf (A), 0.2f)
        .modBi (M::Random, fine (A), ct (8.0f))
        .env (0, 0.001f, 2.2f, 0.0f, 1.6f)
        .reverb (0.3f, 3.0f, 0.7f)
        .macro (0, "CLANG").mod (M::Macro1, xmodOf (A), 0.25f)
        .macro (1, "BRONZE").mod (M::Macro2, pos (A), -0.5f)
        .macro (2, "ROOM").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Bells", "Vibes", "A vibraphone with its motor running. Play harder for more ring. M1 motor depth, M2 motor speed, M3 room.")
        .wave (A, "Sine")
        .wave (B, "Glass", 0.0f, 0.4f)
        .mod (M::Velocity, level (B), 0.3f)
        .env (0, 0.001f, 3.0f, 0.0f, 1.2f)
        .lfoHz (0, LfoShape::sine(), 5.0f, LfoMode::Free).modUni (M::Lfo1, pid::AmpLevel, -0.4f, M::Macro1)
        .reverb (0.24f, 2.4f)
        .macro (0, "MOTOR", 0.6f)
        .macro (1, "SPEED").mod (M::Macro2, lfoRate (0), rateX2)
        .macro (2, "ROOM").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Bells", "Ice Bells", "Tiny bells in a frozen cave; each note lands on its own overtone. M1 overtone, M2 echo, M3 space.")
        .wave (A, "Overtones", 0.3f)
        .wave (B, "Overtones", 0.55f, 0.6f).tune (B, 1)
        .mod (M::Random, pos (A), 0.25f).mod (M::Velocity, pos (B), 0.2f)
        .env (0, 0.001f, 1.2f, 0.0f, 1.2f)
        .delay (Eighth, 0.5f, 0.3f).reverb (0.42f, 6.0f, 0.9f, 0.25f)
        .macro (0, "OVERTONE").mod (M::Macro1, pos (A), 0.3f)
        .macro (1, "ECHO").mod (M::Macro2, pid::DelayFb, 0.3f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Bells", "Chime Garden", "Glass chimes scattered across the stereo field, in triplet echoes. M1 scatter, M2 echo, M3 space.")
        .sample (A, "Glass Hit")
        .wave (B, "Bell Tones", 0.3f, 0.4f).tune (B, 1)
        .modBi (M::Random, pid::VoicePan, 0.9f, M::Macro1)
        .env (0, 0.001f, 3.0f, 0.0f, 2.0f)
        .delay (EighthT, 0.55f, 0.3f).reverb (0.45f, 6.0f, 0.9f)
        .macro (0, "SCATTER", 0.8f)
        .macro (1, "ECHO").mod (M::Macro2, pid::DelayMix, 0.3f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    // =========================================================================================
    // Texture
    // =========================================================================================
    b.add ("Texture", "Ocean Drift", "Surf rolling under a slow harmonic drone. M1 waves, M2 drone, M3 space.")
        .sample (A, "Ocean").fixedPitch (A)
        .wave (B, "Sine Octaves", 0.3f, 0.5f).unison (B, 2, 0.12f)
        .lfoHz (0, LfoShape::sine(), 0.07f, LfoMode::Free).mod (M::Lfo1, pos (B), 0.25f)
        .env (0, 1.5f, 1.0f, 1.0f, 4.0f)
        .reverb (0.4f, 6.0f, 0.9f)
        .macro (0, "WAVES").mod (M::Macro1, level (A), -0.5f)
        .macro (1, "DRONE").mod (M::Macro2, level (B), 0.4f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Texture", "Rain Room", "Rain on the window and a piano dissolving into grains. M1 rain, M2 grains, M3 echo, M4 space.")
        .sample (A, "Rain", 0.7f).fixedPitch (A)
        .grain (B, "Felt Piano", 0.15f, 0.3f, 6.0f, 0.7f).cloud (B, 0.3f, 0.0f, 0.0f, 1.0f)
        .env (0, 0.8f, 1.0f, 1.0f, 3.0f)
        .delay (QuarterD, 0.5f, 0.25f).reverb (0.45f, 6.0f, 0.9f)
        .macro (0, "RAIN").mod (M::Macro1, level (A), -0.6f)
        .macro (1, "GRAINS").mod (M::Macro2, oscParam (B, OscP::GrnDensity), 0.3f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Texture", "Wind Tunnel", "Wind whistling through a resonant pipe, over a low hum. M1 whistle, M2 gusts, M3 hum, M4 space.")
        .sample (A, "Wind").fixedPitch (A)
        .wave (B, "Resonant Saw", 0.2f, 0.4f).tune (B, -2).unison (B, 2, 0.1f).toFilter2 (B)
        .filter (0, FT::BP12, 700.0f, 0.55f, 0.0f, 0.5f)
        .lfoHz (0, LfoShape::sine(), 0.25f, LfoMode::Free).lfoRandom (0, true).mod (M::Lfo1, cut (0), oct (1.5f))
        .env (0, 1.2f, 1.0f, 1.0f, 3.0f)
        .reverb (0.4f, 7.0f, 0.95f, 0.5f)
        .macro (0, "WHISTLE").mod (M::Macro1, reso (0), 0.35f)
        .macro (1, "GUSTS").mod (M::Macro2, lfoRate (0), rateX2 * 2.0f)
        .macro (2, "HUM").mod (M::Macro3, level (B), 0.4f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Texture", "Frozen Piano", "One moment of a piano note, held still and smeared into a pad. M1 moves the moment, M2 grain size, M3 scatter, M4 space.")
        .grain (A, "Felt Piano", 0.08f, 0.35f, 22.0f).cloud (A, 0.12f, 0.0f, 0.02f, 0.9f)
        .lfoHz (0, LfoShape::sine(), 0.05f, LfoMode::Free).mod (M::Lfo1, pos (A), 0.04f)
        .env (0, 0.5f, 1.0f, 1.0f, 4.0f)
        .reverb (0.5f, 9.0f, 0.95f, 0.4f)
        .macro (0, "POSITION").mod (M::Macro1, pos (A), 0.5f)
        .macro (1, "SIZE").mod (M::Macro2, oscParam (A, OscP::GrnSize), 0.25f)
        .macro (2, "SCATTER").mod (M::Macro3, oscParam (A, OscP::GrnSpray), 0.5f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbDecay, 0.2f);

    b.add ("Texture", "Granular Voices", "Two choirs taken apart into grains, some of them backwards. M1 position, M2 scatter, M3 reverse, M4 space.")
        .grain (A, "Vocal Mist", 0.4f, 0.18f, 35.0f).cloud (A, 0.5f, 0.03f, 0.2f, 1.0f, 0.3f)
        .grain (B, "Choir Ooh", 0.3f, 0.3f, 14.0f, 0.5f).tune (B, 1).cloud (B, 0.4f, 0.0f, 0.1f, 1.0f)
        .env (0, 1.0f, 1.0f, 1.0f, 3.5f)
        .reverb (0.45f, 7.0f, 0.9f)
        .macro (0, "POSITION").mod (M::Macro1, pos (A), 0.4f).mod (M::Macro1, pos (B), 0.4f)
        .macro (1, "SCATTER").mod (M::Macro2, oscParam (A, OscP::GrnSpray), 0.4f)
        .macro (2, "REVERSE").mod (M::Macro3, oscParam (A, OscP::GrnReverse), 0.7f).mod (M::Macro3, oscParam (B, OscP::GrnReverse), 1.0f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Texture", "Metal Fog", "Slow, half-reversed grains of bowed metal in a huge space. M1 pitch drift, M2 edge, M3 flanger, M4 space.")
        .grain (A, "Bowed Metal", 0.5f, 0.4f, 12.0f).cloud (A, 0.6f, 0.08f, -0.1f, 1.0f, 0.5f)
        .wave (B, "Ring Metal", 0.15f, 0.25f).tune (B, -1)
        .filter (0, FT::LP12, 4000.0f, 0.1f)
        .env (0, 1.5f, 1.0f, 1.0f, 4.0f)
        .flanger (0.25f, 0.05f, 0.7f, 0.5f).reverb (0.5f, 10.0f, 1.0f, 0.5f)
        .macro (0, "DRIFT").mod (M::Macro1, oscParam (A, OscP::GrnPitchRand), 0.3f)
        .macro (1, "EDGE").mod (M::Macro2, level (B), 0.4f)
        .macro (2, "FLANGER").mod (M::Macro3, pid::FlangerMix, 0.4f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.3f);

    b.add ("Texture", "Abyss", "A very low drone that shifts slowly, for tension that never resolves. M1 opens it, M2 movement, M3 space.")
        .sample (A, "Deep Drone")
        .wave (B, "Fractal", 0.2f, 0.4f).tune (B, -2)
        .wave (C, "Sine", 0.0f, 0.5f).tune (C, -2)
        .lfoHz (0, LfoShape::sine(), 0.04f, LfoMode::Free).mod (M::Lfo1, pos (B), 0.4f)
        .lfoHz (1, LfoShape::triangle(), 0.03f, LfoMode::Free).mod (M::Lfo2, cut (0), oct (1.2f))
        .filter (0, FT::LP24, 900.0f, 0.2f)
        .env (0, 2.0f, 1.0f, 1.0f, 5.0f)
        .reverb (0.45f, 12.0f, 1.0f, 0.7f)
        .macro (0, "OPEN").mod (M::Macro1, cut (0), oct (3.0f))
        .macro (1, "MOVEMENT").mod (M::Macro2, lfoRate (0), rateX2 * 3.0f).mod (M::Macro2, lfoRate (1), rateX2 * 3.0f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.3f);

    b.add ("Texture", "Air Choir", "Breath and a distant granular choir. M1 breath, M2 choir position, M3 space.")
        .sample (A, "Air", 0.5f)
        .grain (B, "Choir Ooh", 0.35f, 0.25f, 24.0f).cloud (B, 0.35f, 0.0f, 0.1f, 1.0f)
        .filter (0, FT::HP12, 250.0f, 0.05f)
        .env (0, 1.2f, 1.0f, 1.0f, 3.5f)
        .reverb (0.5f, 8.0f, 0.9f, 0.3f)
        .macro (0, "BREATH").mod (M::Macro1, level (A), 0.35f)
        .macro (1, "POSITION").mod (M::Macro2, pos (B), 0.5f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbDecay, 0.2f);

    b.add ("Texture", "Dust Cloud", "Sparse plucked grains that sparkle and echo around the note you hold. M1 density, M2 scatter, M3 echo, M4 space.")
        .grain (A, "Kalimba", 0.05f, 0.09f, 14.0f).cloud (A, 0.15f, 0.0f, 0.0f, 1.0f)
        .grain (B, "Glass Hit", 0.02f, 0.12f, 6.0f, 0.6f).tune (B, 1).cloud (B, 0.1f, 0.0f, 0.0f, 1.0f)
        .env (0, 0.3f, 1.0f, 1.0f, 3.0f)
        .delay (EighthT, 0.55f, 0.3f).reverb (0.45f, 6.0f, 0.9f)
        .macro (0, "DENSITY").mod (M::Macro1, oscParam (A, OscP::GrnDensity), 0.3f).mod (M::Macro1, oscParam (B, OscP::GrnDensity), 0.3f)
        .macro (1, "SCATTER").mod (M::Macro2, oscParam (A, OscP::GrnSpray), 0.5f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayFb, 0.3f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Texture", "Old Radio", "An organ playing on a worn record, heard through a small speaker. M1 warble, M2 crackle, M3 fidelity.")
        .sample (A, "Vinyl").fixedPitch (A)
        .wave (B, "Organ", 0.5f, 0.5f)
        .lfoHz (0, LfoShape::sine(), 0.5f, LfoMode::Free).mod (M::Lfo1, fine (B), ct (24.0f), M::Macro1)
        .filter (0, FT::BP12, 1400.0f, 0.25f)
        .env (0, 0.3f, 1.0f, 1.0f, 1.0f)
        .dist (DistType::Tape, 0.5f, 0.8f, 0.5f).reverb (0.2f, 1.5f, 0.4f)
        .macro (0, "WARBLE", 0.5f)
        .macro (1, "CRACKLE").mod (M::Macro2, level (A), -0.6f)
        .macro (2, "FIDELITY").mod (M::Macro3, reso (0), -0.25f).mod (M::Macro3, filterParam (0, FltP::Mix), -0.7f);

    // =========================================================================================
    // Vocal
    // =========================================================================================
    b.add ("Vocal", "Choir Aah", "A mixed choir singing an open vowel. Vibrato fades in. M1 brightness, M2 chorus, M3 space.")
        .sample (A, "Choir Aah")
        .wave (B, "Choir", 0.9f, 0.35f).unison (B, 3, 0.18f)
        .env (0, 0.3f, 1.0f, 1.0f, 1.0f)
        .chorus (0.25f).reverb (0.38f, 4.5f, 0.85f)
        .macro (0, "BRIGHT").mod (M::Macro1, level (B), 0.35f)
        .macro (1, "CHORUS").mod (M::Macro2, pid::ChorusMix, 0.4f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f)
        .autoVibrato (5.0f, 5.0f, 0.8f, 1.0f);

    b.add ("Vocal", "Choir Ooh", "A soft, closed-vowel choir for quiet moments. M1 opens the vowel, M2 tone, M3 space.")
        .sample (A, "Choir Ooh")
        .wave (B, "Choir", 0.1f, 0.35f).unison (B, 3, 0.16f)
        .filter (0, FT::LP12, 2800.0f, 0.05f)
        .env (0, 0.4f, 1.0f, 1.0f, 1.2f)
        .reverb (0.4f, 5.0f, 0.9f)
        .macro (0, "VOWEL").mod (M::Macro1, pos (B), 0.8f)
        .macro (1, "TONE").mod (M::Macro2, cut (0), oct (2.0f))
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Vocal", "Vowel Morph", "A voice-like wavetable that cycles through A-E-I-O-U every two bars. The mod wheel steers the vowel. M1 vowel, M2 chorus, M3 space.")
        .wave (A, "Vowels", 0.5f).unison (A, 3, 0.16f)
        .lfo (0, LfoShape::triangle(), Bars2, LfoMode::Free).mod (M::Lfo1, pos (A), 0.45f)
        .mod (M::ModWheel, pos (A), 0.4f)
        .env (0, 0.2f, 1.0f, 1.0f, 0.8f)
        .chorus (0.3f).reverb (0.3f, 3.0f)
        .macro (0, "VOWEL").mod (M::Macro1, pos (A), -0.4f)
        .macro (1, "CHORUS").mod (M::Macro2, pid::ChorusMix, 0.4f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Vocal", "Formant Pad", "Saws sung through a vowel filter that drifts between vowels. The mod wheel picks the vowel. M1 vowel, M2 throat size, M3 space.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 5, 0.26f)
        .wave (B, "Basic Shapes", 0.5f, 0.6f).tune (B, -1)
        .filter (0, FT::Formant, 1000.0f, 0.5f).morph (0, 0.2f)
        .lfoHz (0, LfoShape::sine(), 0.12f, LfoMode::Free).mod (M::Lfo1, morphOf (0), 0.2f)
        .mod (M::ModWheel, morphOf (0), 0.6f)
        .env (0, 0.35f, 1.0f, 1.0f, 1.2f)
        .reverb (0.32f, 3.5f)
        .macro (0, "VOWEL").mod (M::Macro1, morphOf (0), 0.6f)
        .macro (1, "THROAT").mod (M::Macro2, cut (0), -oct (1.0f))
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Vocal", "Vocal Mist", "Wordless voices and breath, dissolving into echo. M1 breath, M2 echo, M3 space.")
        .sample (A, "Vocal Mist")
        .sample (B, "Air", 0.35f)
        .env (0, 0.8f, 1.0f, 1.0f, 2.5f)
        .delay (Quarter, 0.4f, 0.2f).reverb (0.45f, 7.0f, 0.9f)
        .macro (0, "BREATH").mod (M::Macro1, level (B), 0.4f)
        .macro (1, "ECHO").mod (M::Macro2, pid::DelayMix, 0.3f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    {
        static const float speech[8] = { 0.1f, 0.7f, 0.35f, 0.9f, 0.2f, 0.55f, 1.0f, 0.4f };
        b.add ("Vocal", "Robot Voice", "A vocoder-like voice stepping through eight syllables per half bar. M1 talk speed, M2 slur, M3 crush.")
            .wave (A, "Vocoder Bands", 0.0f, 1.0f).unison (A, 2, 0.08f)
            .lfo (0, LfoShape::steps (8, speech), Half, LfoMode::Trigger).lfoSmooth (0, 0.15f).modUni (M::Lfo1, pos (A), 0.9f)
            .env (0, 0.005f, 0.3f, 1.0f, 0.12f)
            .mono (0.0f)
            .dist (DistType::Bitcrush, 0.2f, 0.0f).delay (Eighth, 0.25f, 0.12f)
            .macro (0, "TALK RATE").mod (M::Macro1, lfoRate (0), rateX2)
            .macro (1, "SLUR").mod (M::Macro2, lfoParam (0, LfoP::Smooth), 0.5f)
            .macro (2, "CRUSH").mod (M::Macro3, pid::DistMix, 0.7f);
    }

    b.add ("Vocal", "Yai Bass", "A bass that says \"yai\" on every note. M1 mouth, M2 word length, M3 drive.")
        .wave (A, "Talk Box", 0.0f).tune (A, -1)
        .wave (B, "Basic Shapes", 0.5f, 0.5f).tune (B, -1)
        .sub (SubShape::Sine, -1, 0.6f, true)
        .filter (0, FT::Formant, 900.0f, 0.45f).morph (0, 0.0f)
        .env (1, 0.12f, 0.35f, 0.3f, 0.2f).mod (M::Env2, pos (A), 0.7f).mod (M::Env2, morphOf (0), 0.5f)
        .env (0, 0.004f, 0.5f, 0.9f, 0.12f)
        .mono (0.05f)
        .dist (DistType::Tube, 0.4f, 0.7f)
        .macro (0, "MOUTH").mod (M::Macro1, morphOf (0), 0.4f)
        .macro (1, "WORD").mod (M::Macro2, envP (1, EnvP::Attack), 0.2f).mod (M::Macro2, envP (1, EnvP::Decay), 0.2f)
        .macro (2, "DRIVE").mod (M::Macro3, pid::DistDrive, 0.5f);

    b.add ("Vocal", "Monks", "Low male voices chanting in a stone hall. Vibrato arrives slowly. M1 vowel, M2 tone, M3 space.")
        .wave (A, "Choir", 0.3f).tune (A, -1).unison (A, 4, 0.2f)
        .wave (B, "Formant Sweep", 0.15f, 0.5f).tune (B, -1)
        .filter (0, FT::LP12, 1400.0f, 0.1f)
        .lfoHz (0, LfoShape::sine(), 0.1f, LfoMode::Free).mod (M::Lfo1, pos (A), 0.2f)
        .env (0, 0.5f, 1.0f, 1.0f, 1.5f)
        .reverb (0.45f, 7.0f, 0.95f, 0.5f)
        .macro (0, "VOWEL").mod (M::Macro1, pos (A), 0.5f).mod (M::Macro1, pos (B), 0.3f)
        .macro (1, "TONE").mod (M::Macro2, cut (0), oct (2.0f))
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f)
        .autoVibrato (5.0f, 4.6f, 1.0f, 1.5f);
}

} // namespace soliton::bank
