// Factory bank, part 1: Templates, Bass, Lead, Pluck, Keys, Brass.
#include "PresetBuilder.h"

namespace soliton::bank
{

namespace M = sol::ModSrc;
namespace FT = sol::FilterType;

void addSynthSounds (Bank& b)
{
    // =========================================================================================
    // Templates
    // =========================================================================================
    b.add ("Templates", "Init", "A plain sine wave with everything else switched off. The starting point for a new sound.");

    b.add ("Templates", "Basic Saw", "One saw wave through the low-pass filter. M1 opens the filter.")
        .wave (A, "Basic Shapes", 0.5f)
        .filter (0, FT::LP24, 400.0f, 0.15f)
        .macro (0, "CUTOFF", 0.6f).mod (M::Macro1, cut (0), oct (5.5f));

    b.add ("Templates", "Basic Sampler", "A sampled piano with nothing added. Pick another sample from the menu above the display.")
        .sample (A, "Felt Piano")
        .env (0, 0.001f, 1.5f, 1.0f, 0.35f);

    b.add ("Templates", "Basic Granular", "A granular cloud made from a choir. M1 moves through the sample, M2 scatters the grains.")
        .grain (A, "Choir Aah", 0.3f, 0.14f, 28.0f, 1.0f).cloud (A, 0.25f, 0.0f, 0.15f, 0.8f)
        .env (0, 0.25f, 0.6f, 1.0f, 0.9f)
        .reverb (0.25f, 3.0f)
        .macro (0, "POSITION").mod (M::Macro1, pos (A), 0.6f)
        .macro (1, "SPRAY").mod (M::Macro2, oscParam (A, OscP::GrnSpray), 0.6f);

    b.add ("Templates", "Basic FM", "Two sine waves: oscillator B bends the phase of oscillator A. M1 sets how much, M2 retunes the modulator.")
        .wave (A, "Sine").wave (B, "Sine", 0.0f, 0.0f)
        .xmod (A, XmodMode::FM, XmodSrc::OscB, 0.15f)
        .env (1, 0.001f, 0.5f, 0.2f, 0.3f).mod (M::Env2, xmodOf (A), 0.3f)
        .macro (0, "INDEX").mod (M::Macro1, xmodOf (A), 0.4f)
        .macro (1, "RATIO").mod (M::Macro2, pitch (B), st (24.0f));

    // =========================================================================================
    // Bass
    // =========================================================================================
    b.add ("Bass", "Sub Pressure", "A pure sub with a little saturation. M1 adds harmonics so it reads on small speakers, M2 adds drive.")
        .wave (A, "Sub Bass", 0.15f).phase (A, 0.0f, 0.0f)
        .env (0, 0.003f, 0.5f, 0.9f, 0.14f)
        .mono (0.05f)
        .dist (DistType::Tube, 0.2f, 0.6f)
        .macro (0, "HARMONICS").mod (M::Macro1, pos (A), 0.6f)
        .macro (1, "DRIVE").mod (M::Macro2, pid::DistDrive, 0.5f);

    b.add ("Bass", "Reese Engine", "Dark, slowly beating detuned saws. M1 opens the filter, M2 widens the detune, M3 adds a phaser.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 3, 0.32f, 0.8f, 0.6f)
        .wave (B, "Basic Shapes", 0.5f, 0.7f).tune (B, 0, 0, -12.0f).unison (B, 3, 0.36f, 0.8f, 0.6f)
        .sub (SubShape::Sine, 0, 0.6f)
        .filter (0, FT::LP24, 420.0f, 0.2f, 0.3f, 0.3f)
        .lfoHz (0, LfoShape::sine(), 0.18f, LfoMode::Free).mod (M::Lfo1, cut (0), oct (0.7f))
        .env (0, 0.004f, 0.6f, 1.0f, 0.18f)
        .mono (0.06f)
        .dist (DistType::SoftClip, 0.3f, 0.7f)
        .phaser (0.0f, 0.15f, 0.7f, 600.0f, 0.5f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (3.5f))
        .macro (1, "DETUNE").mod (M::Macro2, detuneOf (A), 0.3f).mod (M::Macro2, detuneOf (B), 0.3f)
        .macro (2, "PHASER").mod (M::Macro3, pid::PhaserMix, 0.5f);

    b.add ("Bass", "Acid Line", "Squelchy ladder-filter bass. Overlap notes to slide, hit hard for accents. M1 cutoff, M2 resonance, M3 decay, M4 saw to square.")
        .wave (A, "Basic Shapes", 0.5f).phase (A, 0.0f, 0.0f)
        .filter (0, FT::LadderLP24, 260.0f, 0.72f, 0.35f, 0.3f)
        .env (0, 0.002f, 0.35f, 0.6f, 0.08f)
        .env (1, 0.001f, 0.22f, 0.0f, 0.15f).mod (M::Env2, cut (0), oct (3.6f))
        .mod (M::Velocity, cut (0), oct (1.5f))
        .mono (0.07f)
        .dist (DistType::Tube, 0.4f, 0.8f)
        .delay (EighthD, 0.3f, 0.14f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (3.0f))
        .macro (1, "RESONANCE").mod (M::Macro2, reso (0), 0.2f)
        .macro (2, "DECAY").mod (M::Macro3, envP (1, EnvP::Decay), 0.25f)
        .macro (3, "SQUARE").mod (M::Macro4, pos (A), 0.25f);

    b.add ("Bass", "Wobble Bass", "Tempo-locked wobble. M1 doubles the wobble speed, M2 sets its depth, M3 drives it.")
        .wave (A, "Wobble", 0.2f).phase (A, 0.0f, 0.0f)
        .wave (B, "Basic Shapes", 0.5f, 0.6f).unison (B, 3, 0.25f)
        .sub (SubShape::Sine, 0, 0.7f, true)
        .filter (0, FT::LP24, 180.0f, 0.35f, 0.4f)
        .lfo (0, LfoShape::triangle(), Eighth, LfoMode::Trigger)
        .modUni (M::Lfo1, cut (0), oct (5.0f), M::Macro2).modUni (M::Lfo1, pos (A), 0.6f)
        .env (0, 0.003f, 0.5f, 1.0f, 0.12f)
        .mono (0.04f)
        .dist (DistType::Tube, 0.45f, 0.8f)
        .comp (-18.0f, 4.0f, 3.0f)
        .macro (0, "RATE").mod (M::Macro1, lfoRate (0), rateX2)
        .macro (1, "DEPTH", 0.8f)
        .macro (2, "DRIVE").mod (M::Macro3, pid::DistDrive, 0.4f);

    b.add ("Bass", "Growl Machine", "A talking mid-range bass over a clean sub. The mod wheel and M1 move the growl, M2 adds bite, M3 squashes it.")
        .wave (A, "Growl", 0.3f).unison (A, 2, 0.12f)
        .wave (B, "Neuro", 0.25f, 0.6f)
        .sub (SubShape::Sine, 0, 0.7f, true)
        .filter (0, FT::LP24, 2400.0f, 0.3f, 0.5f)
        .lfo (0, LfoShape::sawDown(), Eighth, LfoMode::Trigger).modUni (M::Lfo1, pos (A), 0.35f)
        .mod (M::ModWheel, pos (A), 0.5f)
        .env (0, 0.003f, 0.5f, 1.0f, 0.1f)
        .mono (0.03f)
        .dist (DistType::Tube, 0.5f, 0.8f)
        .multiband (0.5f)
        .macro (0, "GROWL").mod (M::Macro1, pos (B), 0.6f)
        .macro (1, "BITE").mod (M::Macro2, cut (0), oct (1.5f)).mod (M::Macro2, reso (0), 0.3f)
        .macro (2, "SQUASH").mod (M::Macro3, pid::MbDepth, 0.5f);

    b.add ("Bass", "Neuro Stab", "A hard digital bass with a moving notch. M1 morphs the wavetable, M2 speeds up the notch, M3 drives it.")
        .wave (A, "Neuro", 0.1f).phase (A, 0.0f, 0.0f)
        .wave (B, "Neuro", 0.4f, 0.55f).tune (B, 1)
        .sub (SubShape::Sine, 0, 0.75f, true)
        .filter (0, FT::Notch, 900.0f, 0.5f).filter (1, FT::LP24, 5200.0f, 0.1f, 0.3f)
        .env (1, 0.001f, 0.3f, 0.0f, 0.2f).mod (M::Env2, pos (A), 0.55f)
        .lfo (0, LfoShape::triangle(), Quarter, LfoMode::Trigger).mod (M::Lfo1, cut (0), oct (2.0f))
        .env (0, 0.002f, 0.5f, 1.0f, 0.09f)
        .mono (0.03f)
        .dist (DistType::Tube, 0.5f, 0.9f)
        .multiband (0.6f)
        .macro (0, "MORPH").mod (M::Macro1, pos (B), 0.5f)
        .macro (1, "NOTCH RATE").mod (M::Macro2, lfoRate (0), rateX2 * 2.0f)
        .macro (2, "DRIVE").mod (M::Macro3, pid::DistDrive, 0.4f);

    b.add ("Bass", "FM Bass", "The classic rubbery FM bass. Play harder for more bite. M1 adds bite, M2 retunes the modulator.")
        .wave (A, "Sine").phase (A, 0.0f, 0.0f)
        .wave (B, "Sine", 0.0f, 0.0f)
        .xmod (A, XmodMode::FM, XmodSrc::OscB, 0.12f)
        .env (1, 0.001f, 0.28f, 0.1f, 0.2f).mod (M::Env2, xmodOf (A), 0.4f)
        .mod (M::Velocity, xmodOf (A), 0.15f)
        .env (0, 0.002f, 0.8f, 0.5f, 0.12f)
        .mono (0.0f)
        .macro (0, "BITE").mod (M::Macro1, xmodOf (A), 0.3f)
        .macro (1, "RATIO").mod (M::Macro2, pitch (B), st (12.0f));

    b.add ("Bass", "Rubber Band", "A round, plucked square-wave bass. M1 opens the filter, M2 lengthens the pluck.")
        .wave (A, "Basic Shapes", 0.75f)
        .wave (B, "Basic Shapes", 0.5f, 0.55f).tune (B, 0, 0, 7.0f)
        .filter (0, FT::LadderLP24, 150.0f, 0.3f, 0.2f, 0.4f)
        .env (1, 0.001f, 0.32f, 0.1f, 0.2f).mod (M::Env2, cut (0), oct (4.2f))
        .env (0, 0.002f, 0.7f, 0.6f, 0.12f)
        .mono (0.0f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (3.0f))
        .macro (1, "PLUCK").mod (M::Macro2, envP (1, EnvP::Decay), 0.25f);

    b.add ("Bass", "Fat Mini", "Three oscillators into a ladder filter, in the classic style. M1 cutoff, M2 emphasis, M3 filter drive.")
        .wave (A, "Analog Saw", 0.85f)
        .wave (B, "Analog Saw", 0.85f, 0.75f).tune (B, 0, 0, 9.0f)
        .wave (C, "Analog Square", 0.8f, 0.7f).tune (C, -1, 0, -6.0f)
        .filter (0, FT::LadderLP24, 320.0f, 0.25f, 0.45f, 0.35f)
        .env (1, 0.002f, 0.45f, 0.25f, 0.25f).mod (M::Env2, cut (0), oct (3.0f))
        .env (0, 0.003f, 0.5f, 0.9f, 0.15f)
        .mono (0.04f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (3.5f))
        .macro (1, "EMPHASIS").mod (M::Macro2, reso (0), 0.35f)
        .macro (2, "DRIVE").mod (M::Macro3, driveOf (0), 0.5f);

    b.add ("Bass", "808 Long", "A sub kick-bass with a pitch drop at the front. M1 sets how long it rings, M2 adds distortion.")
        .wave (A, "Sine").phase (A, 0.0f, 0.0f)
        .env (0, 0.001f, 1.4f, 0.0f, 0.3f).envShape (0, 0.0f, -0.3f, -0.45f)
        .env (1, 0.0005f, 0.07f, 0.0f, 0.05f).mod (M::Env2, pitch (A), st (18.0f))
        .mono (0.0f, false)
        .dist (DistType::SoftClip, 0.35f)
        .macro (0, "DECAY").mod (M::Macro1, envP (0, EnvP::Decay), 0.15f)
        .macro (1, "DRIVE").mod (M::Macro2, pid::DistDrive, 0.5f);

    b.add ("Bass", "Finger Bass", "A soft electric-style bass that mellows as each note rings. M1 brightens it.")
        .wave (A, "Pluck Decay", 0.6f).phase (A, 0.0f, 0.0f)
        .wave (B, "Sine", 0.0f, 0.6f)
        .filter (0, FT::LP12, 900.0f, 0.1f, 0.0f, 0.5f)
        .env (1, 0.001f, 0.25f, 0.2f, 0.2f).mod (M::Env2, cut (0), oct (2.0f)).mod (M::Env2, pos (A), -0.45f)
        .mod (M::Velocity, cut (0), oct (1.2f))
        .env (0, 0.002f, 0.9f, 0.55f, 0.14f)
        .voices (8)
        .macro (0, "TONE").mod (M::Macro1, cut (0), oct (2.0f));

    b.add ("Bass", "Hollow Body", "A hollow, woody bass for deep and garage house. M1 changes how hollow it is, M2 opens the filter.")
        .wave (A, "Hollow Saw", 0.4f)
        .wave (B, "Basic Shapes", 0.75f, 0.5f)
        .filter (0, FT::LP24, 500.0f, 0.2f, 0.15f, 0.4f)
        .env (1, 0.001f, 0.18f, 0.2f, 0.15f).mod (M::Env2, cut (0), oct (2.5f))
        .env (0, 0.002f, 0.3f, 0.75f, 0.1f)
        .mono (0.0f)
        .macro (0, "HOLLOW").mod (M::Macro1, pos (A), 0.5f)
        .macro (1, "CUTOFF").mod (M::Macro2, cut (0), oct (3.0f));

    b.add ("Bass", "Console Bass", "A chip-style pulse bass. M1 narrows the pulse, M2 crushes it.")
        .wave (A, "Pulse Width", 0.3f).phase (A, 0.0f, 0.0f)
        .lfoHz (0, LfoShape::triangle(), 0.8f, LfoMode::Free).mod (M::Lfo1, pos (A), 0.1f)
        .env (0, 0.001f, 0.3f, 0.8f, 0.06f)
        .mono (0.0f, false)
        .dist (DistType::Bitcrush, 0.3f, 0.0f)
        .macro (0, "PULSE").mod (M::Macro1, pos (A), 0.5f)
        .macro (1, "CRUSH").mod (M::Macro2, pid::DistMix, 0.8f);

    b.add ("Bass", "Garage Donk", "A short, hollow FM organ bass. M1 makes the knock harder, M2 lengthens it.")
        .wave (A, "FM 2-1", 0.12f).phase (A, 0.0f, 0.0f)
        .sub (SubShape::Sine, 0, 0.6f)
        .env (1, 0.001f, 0.14f, 0.0f, 0.1f).mod (M::Env2, pos (A), 0.4f)
        .env (0, 0.001f, 0.35f, 0.4f, 0.08f)
        .mono (0.0f)
        .comp (-16.0f, 3.0f, 2.0f)
        .macro (0, "KNOCK").mod (M::Macro1, pos (A), 0.3f)
        .macro (1, "LENGTH").mod (M::Macro2, envP (1, EnvP::Decay), 0.2f);

    b.add ("Bass", "Dirt Saw", "An aggressive, folded saw bass. M1 opens the filter, M2 folds harder, M3 squashes it.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 5, 0.3f, 0.8f, 0.7f)
        .sub (SubShape::Sine, 0, 0.65f, true)
        .filter (0, FT::LP24, 1200.0f, 0.2f, 0.4f, 0.3f)
        .env (1, 0.001f, 0.3f, 0.3f, 0.2f).mod (M::Env2, cut (0), oct (2.0f))
        .env (0, 0.002f, 0.5f, 1.0f, 0.1f)
        .mono (0.03f)
        .dist (DistType::Fold, 0.45f, 0.7f, 0.7f)
        .multiband (0.4f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (2.5f))
        .macro (1, "FOLD").mod (M::Macro2, pid::DistDrive, 0.45f)
        .macro (2, "SQUASH").mod (M::Macro3, pid::MbDepth, 0.5f);

    b.add ("Bass", "Sync Bite", "A hard-sync bass that snarls at the start of each note. M1 raises the sync, M2 lengthens the snarl.")
        .wave (A, "Sync Saw", 0.1f).phase (A, 0.0f, 0.0f)
        .sub (SubShape::Sine, 0, 0.65f)
        .filter (0, FT::LP12, 3200.0f, 0.1f, 0.2f, 0.3f)
        .env (1, 0.001f, 0.2f, 0.1f, 0.15f).mod (M::Env2, pos (A), 0.45f)
        .env (0, 0.002f, 0.4f, 0.9f, 0.1f)
        .mono (0.03f)
        .dist (DistType::SoftClip, 0.3f, 0.6f)
        .macro (0, "SYNC").mod (M::Macro1, pos (A), 0.4f)
        .macro (1, "SNARL").mod (M::Macro2, envP (1, EnvP::Decay), 0.25f);

    // =========================================================================================
    // Lead
    // =========================================================================================
    b.add ("Lead", "Super Lead", "Wide stacked saws for anthem riffs and chords. M1 filter, M2 detune, M3 delay, M4 reverb. Mod wheel adds vibrato.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 7, 0.32f, 0.75f, 1.0f)
        .wave (B, "Basic Shapes", 0.5f, 0.6f).tune (B, 1).unison (B, 5, 0.36f, 0.75f, 1.0f)
        .sub (SubShape::Triangle, 0, 0.4f)
        .filter (0, FT::LP12, 700.0f, 0.1f, 0.0f, 0.3f)
        .env (1, 0.001f, 0.35f, 0.0f, 0.3f).mod (M::Env2, cut (0), oct (1.2f))
        .env (0, 0.004f, 0.5f, 0.85f, 0.25f)
        .voices (8)
        .delay (EighthD, 0.32f, 0.2f).reverb (0.22f, 2.2f)
        .macro (0, "FILTER", 0.7f).mod (M::Macro1, cut (0), oct (5.0f))
        .macro (1, "DETUNE").mod (M::Macro2, detuneOf (A), 0.3f).mod (M::Macro2, detuneOf (B), 0.3f)
        .macro (2, "DELAY").mod (M::Macro3, pid::DelayMix, 0.3f)
        .macro (3, "REVERB").mod (M::Macro4, pid::ReverbMix, 0.4f)
        .wheelVibrato();

    b.add ("Lead", "Mono Glide", "The classic gliding mono lead. Overlap notes to slide; vibrato fades in on held notes. M1 cutoff, M2 resonance, M3 drive, M4 echo.")
        .wave (A, "Analog Saw", 0.9f)
        .wave (B, "Analog Square", 0.8f, 0.65f).tune (B, 0, 0, 8.0f)
        .filter (0, FT::LadderLP24, 1400.0f, 0.3f, 0.3f, 0.5f)
        .env (1, 0.002f, 0.5f, 0.35f, 0.3f).mod (M::Env2, cut (0), oct (2.2f))
        .env (0, 0.003f, 0.4f, 0.9f, 0.18f)
        .mono (0.09f)
        .delay (Eighth, 0.3f, 0.16f).reverb (0.14f, 1.6f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (3.0f))
        .macro (1, "RESONANCE").mod (M::Macro2, reso (0), 0.35f)
        .macro (2, "DRIVE").mod (M::Macro3, driveOf (0), 0.5f)
        .macro (3, "ECHO").mod (M::Macro4, pid::DelayMix, 0.3f)
        .autoVibrato (12.0f, 5.4f, 0.35f, 0.5f).wheelVibrato (30.0f, 5.8f);

    b.add ("Lead", "Sync Sweep", "A hard-sync lead that sweeps down as each note sounds. The mod wheel holds the sweep open. M1 sync, M2 sweep time, M3 drive, M4 echo.")
        .wave (A, "Sync Saw", 0.12f).unison (A, 2, 0.1f)
        .env (1, 0.001f, 0.7f, 0.25f, 0.3f).envShape (1, 0.0f, -0.3f, -0.45f).mod (M::Env2, pos (A), 0.5f)
        .mod (M::ModWheel, pos (A), 0.35f)
        .filter (0, FT::LP12, 9000.0f, 0.1f, 0.2f, 0.3f)
        .env (0, 0.002f, 0.4f, 0.9f, 0.15f)
        .mono (0.05f)
        .dist (DistType::Tube, 0.3f, 0.5f).delay (EighthD, 0.3f, 0.18f).reverb (0.12f, 1.5f)
        .macro (0, "SYNC").mod (M::Macro1, pos (A), 0.3f)
        .macro (1, "SWEEP").mod (M::Macro2, envP (1, EnvP::Decay), 0.25f)
        .macro (2, "DRIVE").mod (M::Macro3, pid::DistDrive, 0.5f)
        .macro (3, "ECHO").mod (M::Macro4, pid::DelayMix, 0.3f);

    b.add ("Lead", "Screamer", "An overdriven, resonant ladder lead. The mod wheel opens the filter. M1 cutoff, M2 scream, M3 dirt, M4 echo.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 3, 0.2f)
        .wave (B, "Basic Shapes", 0.75f, 0.5f).tune (B, -1)
        .filter (0, FT::LadderLP24, 900.0f, 0.62f, 0.7f, 0.6f)
        .env (1, 0.004f, 0.9f, 0.5f, 0.3f).mod (M::Env2, cut (0), oct (2.4f))
        .mod (M::ModWheel, cut (0), oct (1.8f))
        .env (0, 0.003f, 0.4f, 0.9f, 0.2f)
        .mono (0.07f)
        .dist (DistType::Tube, 0.55f, 0.85f, 0.7f).delay (Quarter, 0.35f, 0.2f).reverb (0.15f, 2.0f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (2.0f))
        .macro (1, "SCREAM").mod (M::Macro2, reso (0), 0.25f)
        .macro (2, "DIRT").mod (M::Macro3, pid::DistDrive, 0.4f)
        .macro (3, "ECHO").mod (M::Macro4, pid::DelayMix, 0.3f)
        .autoVibrato (14.0f, 5.8f, 0.4f, 0.4f);

    b.add ("Lead", "Whistler", "A breathy whistle that always glides between notes. M1 adds breath, M2 adds space.")
        .wave (A, "Sine").phase (A, 0.0f, 0.0f).tune (A, 1).toFilter2 (A)
        .noise (NoiseType::Pink, 0.2f, 0.4f)
        .filter (0, FT::BP12, 1800.0f, 0.35f, 0.0f, 1.0f)
        .env (0, 0.06f, 0.3f, 0.9f, 0.25f)
        .mono (0.12f, true, false)
        .delay (Quarter, 0.25f, 0.12f).reverb (0.3f, 2.8f)
        .macro (0, "BREATH").mod (M::Macro1, pid::NoiseLevel, 0.4f)
        .macro (1, "SPACE").mod (M::Macro2, pid::ReverbMix, 0.4f)
        .autoVibrato (18.0f, 5.2f, 0.25f, 0.6f).wheelVibrato (35.0f, 5.5f);

    b.add ("Lead", "Hoover Drive", "The rave hoover: wide pulse-width stacks that scoop up into each note. M1 width, M2 chorus, M3 drive.")
        .wave (A, "Pulse Width", 0.35f).unison (A, 5, 0.5f, 0.8f, 1.0f)
        .wave (B, "Basic Shapes", 0.5f, 0.7f).tune (B, -1).unison (B, 3, 0.45f)
        .wave (C, "Basic Shapes", 0.5f, 0.5f).tune (C, 1).unison (C, 3, 0.4f)
        .lfoHz (0, LfoShape::triangle(), 3.2f, LfoMode::Free).mod (M::Lfo1, pos (A), 0.25f)
        .env (1, 0.001f, 0.12f, 0.0f, 0.2f)
        .mod (M::Env2, pitch (A), -st (5.0f)).mod (M::Env2, pitch (B), -st (5.0f)).mod (M::Env2, pitch (C), -st (5.0f))
        .filter (0, FT::LP12, 7500.0f, 0.15f, 0.3f)
        .env (0, 0.005f, 0.4f, 0.9f, 0.2f)
        .mono (0.08f, true, false)
        .dist (DistType::SoftClip, 0.35f, 0.6f).chorus (0.5f, 0.8f, 0.6f).reverb (0.2f, 1.8f)
        .macro (0, "WIDTH").mod (M::Macro1, detuneOf (A), 0.3f)
        .macro (1, "CHORUS").mod (M::Macro2, pid::ChorusDepth, 0.4f)
        .macro (2, "DRIVE").mod (M::Macro3, pid::DistDrive, 0.5f);

    b.add ("Lead", "Chip Lead", "A game-console pulse lead. M1 changes the pulse width, M2 adds an octave trill, M3 crushes it. Mod wheel adds vibrato.")
        .wave (A, "Pulse Width", 0.53f).phase (A, 0.0f, 0.0f)
        .env (0, 0.001f, 0.2f, 0.8f, 0.05f)
        .mono (0.0f, false)
        .lfoHz (0, LfoShape::square(), 14.0f, LfoMode::Trigger).modUni (M::Lfo1, pitch (A), st (12.0f), M::Macro2)
        .dist (DistType::Bitcrush, 0.25f, 0.0f)
        .delay (Eighth, 0.25f, 0.15f)
        .macro (0, "PULSE").mod (M::Macro1, pos (A), -0.45f)
        .macro (1, "TRILL")
        .macro (2, "CRUSH").mod (M::Macro3, pid::DistMix, 0.8f)
        .wheelVibrato (30.0f, 6.5f);

    b.add ("Lead", "Glass Lead", "A bright, bell-like digital lead with a long tail. M1 brightens it, M2 echo, M3 space.")
        .wave (A, "FM 3-1", 0.22f)
        .wave (B, "Sine", 0.0f, 0.55f).tune (B, 1)
        .env (1, 0.001f, 0.6f, 0.2f, 0.4f).mod (M::Env2, pos (A), 0.25f)
        .filter (0, FT::LP12, 8000.0f, 0.1f, 0.0f, 0.4f)
        .env (0, 0.002f, 0.8f, 0.7f, 0.4f)
        .voices (6)
        .chorus (0.35f).delay (EighthD, 0.35f, 0.22f).reverb (0.25f, 2.6f)
        .macro (0, "BRIGHT").mod (M::Macro1, pos (A), 0.3f)
        .macro (1, "ECHO").mod (M::Macro2, pid::DelayMix, 0.3f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f)
        .wheelVibrato();

    b.add ("Lead", "Talk Lead", "A vowel lead that talks by itself; the mod wheel takes over the mouth. M1 vowel, M2 talk speed, M3 drive.")
        .wave (A, "Talk Box", 0.3f).unison (A, 2, 0.12f)
        .lfo (0, LfoShape::sine(), Half, LfoMode::Trigger).mod (M::Lfo1, pos (A), 0.25f)
        .mod (M::ModWheel, pos (A), 0.5f)
        .filter (0, FT::LP12, 6000.0f, 0.1f, 0.2f, 0.3f)
        .env (0, 0.004f, 0.4f, 0.9f, 0.15f)
        .mono (0.08f)
        .dist (DistType::Tube, 0.3f, 0.5f).delay (Eighth, 0.28f, 0.15f).reverb (0.14f, 1.6f)
        .macro (0, "VOWEL").mod (M::Macro1, pos (A), 0.4f)
        .macro (1, "TALK RATE").mod (M::Macro2, lfoRate (0), rateX2 * 2.0f)
        .macro (2, "DRIVE").mod (M::Macro3, pid::DistDrive, 0.5f);

    b.add ("Lead", "Soft Pulse", "A mellow, rounded square lead that also plays chords. M1 cutoff, M2 chorus, M3 echo, M4 space.")
        .wave (A, "Analog Square", 0.6f)
        .wave (B, "Basic Shapes", 0.25f, 0.5f).tune (B, 1, 0, 5.0f)
        .filter (0, FT::LP24, 1800.0f, 0.18f, 0.0f, 0.5f)
        .env (1, 0.01f, 0.6f, 0.4f, 0.4f).mod (M::Env2, cut (0), oct (1.5f))
        .env (0, 0.012f, 0.5f, 0.85f, 0.3f)
        .voices (8)
        .chorus (0.3f, 0.5f, 0.5f).delay (Quarter, 0.3f, 0.16f).reverb (0.22f, 2.2f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (2.5f))
        .macro (1, "CHORUS").mod (M::Macro2, pid::ChorusMix, 0.4f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f)
        .wheelVibrato();

    b.add ("Lead", "Fifth Stack", "Saws stacked a fifth apart for big single-finger riffs. M1 cutoff, M2 drive, M3 echo.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 3, 0.22f)
        .wave (B, "Basic Shapes", 0.5f, 0.7f).tune (B, 0, 7).unison (B, 3, 0.22f)
        .sub (SubShape::Square, -1, 0.45f)
        .filter (0, FT::LP24, 1100.0f, 0.22f, 0.3f, 0.4f)
        .env (1, 0.001f, 0.4f, 0.3f, 0.3f).mod (M::Env2, cut (0), oct (2.6f))
        .env (0, 0.003f, 0.4f, 0.9f, 0.15f)
        .mono (0.04f)
        .dist (DistType::SoftClip, 0.3f, 0.6f).delay (EighthD, 0.3f, 0.16f).reverb (0.14f, 1.5f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (2.5f))
        .macro (1, "DRIVE").mod (M::Macro2, pid::DistDrive, 0.5f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f)
        .wheelVibrato();

    b.add ("Lead", "Theremin", "A pure, singing tone that slides between every note. Bend range is an octave. M1 tone, M2 space.")
        .wave (A, "Basic Shapes", 0.08f).phase (A, 0.0f, 0.0f)
        .env (0, 0.08f, 0.3f, 1.0f, 0.3f)
        .mono (0.22f, true, false)
        .bend (12)
        .reverb (0.35f, 3.2f)
        .macro (0, "TONE").mod (M::Macro1, pos (A), 0.3f)
        .macro (1, "SPACE").mod (M::Macro2, pid::ReverbMix, 0.4f)
        .autoVibrato (25.0f, 5.6f, 0.15f, 0.5f).wheelVibrato (30.0f, 6.0f);

    b.add ("Lead", "Shredder", "A high-gain lead in the spirit of a distorted guitar. M1 gain, M2 tone, M3 echo. Mod wheel adds wide vibrato.")
        .wave (A, "Resonant Saw", 0.62f)
        .wave (B, "Basic Shapes", 0.5f, 0.6f).tune (B, 0, 0, -9.0f)
        .filter (0, FT::LP24, 2600.0f, 0.2f, 0.5f, 0.5f)
        .env (0, 0.003f, 0.5f, 0.9f, 0.2f)
        .mono (0.05f)
        .dist (DistType::Tube, 0.6f, 1.0f, 0.55f).fxFilter (FT::LP12, 3200.0f, 0.1f)
        .delay (Quarter, 0.32f, 0.18f).reverb (0.15f, 1.8f)
        .macro (0, "GAIN").mod (M::Macro1, pid::DistDrive, 0.4f)
        .macro (1, "TONE").mod (M::Macro2, pid::FxfCutoff, oct (1.5f))
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f)
        .autoVibrato (10.0f, 5.6f, 0.5f, 0.5f).wheelVibrato (40.0f, 6.0f);

    // =========================================================================================
    // Pluck
    // =========================================================================================
    b.add ("Pluck", "Classic Pluck", "The all-purpose synth pluck. Play harder for a brighter attack. M1 cutoff, M2 decay, M3 echo, M4 space.")
        .wave (A, "Basic Shapes", 0.5f)
        .wave (B, "Basic Shapes", 0.75f, 0.55f).tune (B, 0, 0, 6.0f)
        .filter (0, FT::LP24, 320.0f, 0.2f, 0.0f, 0.5f)
        .env (1, 0.001f, 0.28f, 0.0f, 0.28f).mod (M::Env2, cut (0), oct (5.0f))
        .mod (M::Velocity, cut (0), oct (1.0f))
        .env (0, 0.001f, 0.6f, 0.0f, 0.4f)
        .delay (EighthD, 0.35f, 0.22f).reverb (0.2f, 1.8f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (3.0f))
        .macro (1, "DECAY").mod (M::Macro2, envP (1, EnvP::Decay), 0.2f).mod (M::Macro2, envP (0, EnvP::Decay), 0.2f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Pluck", "Trance Pluck", "Wide unison saws with a short, bright pluck and a long echo tail. M1 cutoff, M2 decay, M3 echo, M4 space.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 5, 0.3f, 0.75f, 1.0f)
        .wave (B, "Basic Shapes", 0.5f, 0.6f).tune (B, 1).unison (B, 3, 0.3f)
        .filter (0, FT::LP24, 380.0f, 0.18f, 0.0f, 0.5f)
        .env (1, 0.001f, 0.22f, 0.05f, 0.3f).mod (M::Env2, cut (0), oct (5.5f))
        .env (0, 0.001f, 0.5f, 0.25f, 0.45f)
        .delay (EighthD, 0.42f, 0.28f).reverb (0.28f, 2.6f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (3.0f))
        .macro (1, "DECAY").mod (M::Macro2, envP (1, EnvP::Decay), 0.25f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayFb, 0.3f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Pluck", "String Theory", "A wavetable pluck whose overtones die away like a real string. M1 damps it, M2 chorus, M3 space.")
        .wave (A, "Pluck Decay", 0.85f).phase (A, 0.0f, 0.0f)
        .env (1, 0.0f, 0.9f, 0.0f, 0.5f).envShape (1, 0.0f, -0.5f, -0.45f).mod (M::Env2, pos (A), -0.85f)
        .env (0, 0.001f, 1.6f, 0.0f, 0.5f)
        .voices (12)
        .chorus (0.25f).reverb (0.22f, 2.0f)
        .macro (0, "DAMP").mod (M::Macro1, envP (1, EnvP::Decay), -0.2f)
        .macro (1, "CHORUS").mod (M::Macro2, pid::ChorusMix, 0.4f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Pluck", "Kalimba Dream", "A thumb piano with a sine an octave above and a wash of echo. M1 adds the octave, M2 echo, M3 space.")
        .sample (A, "Kalimba")
        .wave (B, "Sine", 0.0f, 0.3f).tune (B, 1)
        .env (0, 0.001f, 1.2f, 0.0f, 0.6f)
        .delay (EighthD, 0.4f, 0.25f).reverb (0.3f, 3.0f)
        .macro (0, "OCTAVE").mod (M::Macro1, level (B), 0.4f)
        .macro (1, "ECHO").mod (M::Macro2, pid::DelayMix, 0.3f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Pluck", "Glass Pluck", "A struck-glass pluck with a shimmering tail. M1 changes the glass, M2 echo, M3 space.")
        .wave (A, "Glass", 0.35f)
        .sample (B, "Glass Hit", 0.6f)
        .env (1, 0.001f, 0.5f, 0.0f, 0.4f).mod (M::Env2, pos (A), 0.4f)
        .env (0, 0.001f, 1.4f, 0.0f, 0.8f)
        .chorus (0.3f).delay (Quarter, 0.35f, 0.2f).reverb (0.32f, 3.2f)
        .macro (0, "GLASS").mod (M::Macro1, pos (A), 0.3f)
        .macro (1, "ECHO").mod (M::Macro2, pid::DelayMix, 0.3f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Pluck", "Sync Pluck", "A hard-sync pluck with a vocal, zippy attack. M1 sync depth, M2 decay, M3 echo.")
        .wave (A, "Sync Saw", 0.05f).unison (A, 3, 0.18f)
        .env (1, 0.001f, 0.25f, 0.0f, 0.25f).mod (M::Env2, pos (A), 0.55f).mod (M::Env2, cut (0), oct (2.0f))
        .filter (0, FT::LP12, 2400.0f, 0.15f, 0.1f, 0.5f)
        .env (0, 0.001f, 0.45f, 0.0f, 0.35f)
        .delay (EighthD, 0.35f, 0.2f).reverb (0.18f, 1.8f)
        .macro (0, "SYNC").mod (M::Macro1, pos (A), 0.3f)
        .macro (1, "DECAY").mod (M::Macro2, envP (1, EnvP::Decay), 0.25f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f);

    b.add ("Pluck", "Digi Pluck", "A glassy FM pluck. Play harder for more edge. M1 edge, M2 decay, M3 echo, M4 space.")
        .wave (A, "Sine")
        .wave (B, "Sine", 0.0f, 0.0f).tune (B, 1, 7)
        .wave (C, "Sine", 0.0f, 0.4f).tune (C, 1)
        .xmod (A, XmodMode::FM, XmodSrc::OscB, 0.05f)
        .env (1, 0.001f, 0.18f, 0.0f, 0.2f).mod (M::Env2, xmodOf (A), 0.45f)
        .mod (M::Velocity, xmodOf (A), 0.15f)
        .env (0, 0.001f, 0.7f, 0.0f, 0.4f)
        .chorus (0.3f).delay (EighthD, 0.38f, 0.24f).reverb (0.24f, 2.4f)
        .macro (0, "EDGE").mod (M::Macro1, xmodOf (A), 0.25f)
        .macro (1, "DECAY").mod (M::Macro2, envP (1, EnvP::Decay), 0.25f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Pluck", "Nylon", "A plucked nylon string. Play harder for a brighter pick. M1 tone, M2 room. Mod wheel adds vibrato.")
        .sample (A, "Plucked String")
        .filter (0, FT::LP12, 2600.0f, 0.1f, 0.0f, 0.6f)
        .mod (M::Velocity, cut (0), oct (1.8f))
        .env (0, 0.001f, 2.5f, 0.0f, 0.5f)
        .reverb (0.2f, 1.6f, 0.4f)
        .macro (0, "TONE").mod (M::Macro1, cut (0), oct (2.0f))
        .macro (1, "ROOM").mod (M::Macro2, pid::ReverbMix, 0.4f)
        .wheelVibrato (18.0f, 5.5f);

    b.add ("Pluck", "Soft Mallet", "A marimba with a soft triangle underneath. M1 tone, M2 tremolo, M3 room.")
        .sample (A, "Marimba")
        .wave (B, "Basic Shapes", 0.25f, 0.5f)
        .filter (0, FT::LP12, 3000.0f, 0.1f, 0.0f, 0.5f)
        .mod (M::Velocity, cut (0), oct (1.5f))
        .env (0, 0.001f, 0.9f, 0.0f, 0.5f)
        .lfoHz (0, LfoShape::sine(), 4.5f, LfoMode::Free).modUni (M::Lfo1, pid::AmpLevel, -0.35f, M::Macro2)
        .reverb (0.26f, 2.2f)
        .macro (0, "TONE").mod (M::Macro1, cut (0), oct (2.0f))
        .macro (1, "TREMOLO")
        .macro (2, "ROOM").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Pluck", "Bit Pluck", "A crunchy low-resolution pluck that cleans up as it rings. M1 keeps it crushed, M2 echo.")
        .wave (A, "Bit Crush", 0.1f).phase (A, 0.0f, 0.0f)
        .env (1, 0.001f, 0.2f, 0.0f, 0.2f).mod (M::Env2, pos (A), 0.7f)
        .env (0, 0.001f, 0.35f, 0.0f, 0.25f)
        .delay (Sixteenth, 0.45f, 0.3f).reverb (0.15f, 1.2f)
        .macro (0, "CRUSH").mod (M::Macro1, pos (A), 0.5f)
        .macro (1, "ECHO").mod (M::Macro2, pid::DelayFb, 0.3f);

    b.add ("Pluck", "Karplus String", "A physically modelled string: a burst of noise ringing in a tuned comb filter. M1 damps the string, M2 changes the pick, M3 room.")
        .off (A)
        .noise (NoiseType::White, 0.0f, -0.3f)
        .env (1, 0.0f, 0.012f, 0.0f, 0.012f).envShape (1, 0.0f, 0.0f, 0.0f).modUni (M::Env2, pid::NoiseLevel, 1.0f)
        .filter (0, FT::CombPlus, 261.63f, 0.992f, 0.0f, 1.0f).morph (0, 0.12f)
        .filter (1, FT::LP12, 6000.0f, 0.05f, 0.1f, 0.5f).gain (1, 12.0f)         // a short burst barely fills the comb
        .mod (M::Velocity, morphOf (0), -0.1f)
        .env (0, 0.0005f, 6.0f, 0.0f, 0.6f).envShape (0, 0.0f, -0.2f, -0.45f)
        .voices (10)
        .reverb (0.18f, 1.8f)
        .macro (0, "DAMP").mod (M::Macro1, morphOf (0), 0.5f)
        .macro (1, "PICK").mod (M::Macro2, pid::NoiseColor, -0.7f)
        .macro (2, "ROOM").mod (M::Macro3, pid::ReverbMix, 0.4f);

    // =========================================================================================
    // Keys
    // =========================================================================================
    b.add ("Keys", "Tine Piano", "An electric piano that barks when you dig in. M1 bark, M2 tremolo, M3 chorus, M4 room.")
        .wave (A, "Electric Piano", 0.25f).phase (A, 0.0f, 0.0f)
        .env (1, 0.001f, 0.5f, 0.0f, 0.3f).mod (M::Env2, pos (A), 0.3f)
        .mod (M::Velocity, pos (A), 0.3f)
        .env (0, 0.001f, 2.8f, 0.0f, 0.35f).envShape (0, 0.0f, -0.35f, -0.45f)
        .velocity (0.7f)
        .lfoHz (0, LfoShape::sine(), 4.2f, LfoMode::Free).modBi (M::Lfo1, pid::VoicePan, 0.6f, M::Macro2)
        .chorus (0.0f, 0.5f, 0.4f).reverb (0.16f, 1.6f)
        .macro (0, "BARK").mod (M::Macro1, pos (A), 0.3f)
        .macro (1, "TREMOLO", 0.4f)
        .macro (2, "CHORUS", 0.5f).mod (M::Macro3, pid::ChorusMix, 0.6f)
        .macro (3, "ROOM").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Keys", "FM Tines", "The glassy digital electric piano of the eighties. Play harder for more tine. M1 tine, M2 chorus, M3 room.")
        .wave (A, "Sine").phase (A, 0.0f, 0.0f)
        .wave (B, "Sine", 0.0f, 0.0f).tune (B, 3, 9, 69.0f)
        .wave (C, "FM 1-1", 0.1f, 0.6f)
        .xmod (A, XmodMode::FM, XmodSrc::OscB, 0.02f)
        .env (1, 0.001f, 0.12f, 0.0f, 0.1f).mod (M::Env2, xmodOf (A), 0.16f)
        .mod (M::Velocity, xmodOf (A), 0.12f).mod (M::Velocity, pos (C), 0.12f)
        .env (0, 0.001f, 3.0f, 0.0f, 0.4f)
        .velocity (0.65f)
        .chorus (0.35f, 0.45f, 0.4f).reverb (0.18f, 1.8f)
        .macro (0, "TINE").mod (M::Macro1, xmodOf (A), 0.15f)
        .macro (1, "CHORUS").mod (M::Macro2, pid::ChorusMix, 0.4f)
        .macro (2, "ROOM").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Keys", "Felt Piano", "A soft, close felt piano that opens up when you play harder. M1 tone, M2 tape wobble, M3 space.")
        .sample (A, "Felt Piano")
        .filter (0, FT::LP12, 2200.0f, 0.05f, 0.0f, 0.6f)
        .mod (M::Velocity, cut (0), oct (2.0f))
        .env (0, 0.001f, 4.0f, 0.0f, 0.45f)
        .velocity (0.75f)
        .chorus (0.0f, 0.35f, 0.6f, 12.0f).reverb (0.24f, 2.4f, 0.55f, 0.6f)
        .macro (0, "TONE").mod (M::Macro1, cut (0), oct (2.0f))
        .macro (1, "TAPE").mod (M::Macro2, pid::ChorusMix, 0.45f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Keys", "Drawbar Organ", "A tonewheel organ with a percussive third harmonic. M1 switches the rotary speaker to fast, M2 pulls out more drawbars, M3 percussion, M4 drive.")
        .wave (A, "Organ", 0.4f).phase (A, 0.0f, 0.0f)
        .wave (B, "Sine", 0.0f, 0.0f).tune (B, 1, 7)
        .env (1, 0.0f, 0.18f, 0.0f, 0.1f).modUni (M::Env2, level (B), 0.7f, M::Macro3)
        .env (0, 0.003f, 0.1f, 1.0f, 0.05f)
        .velocity (0.0f)
        .dist (DistType::Tube, 0.15f, 0.5f).chorus (0.5f, 0.8f, 0.35f, 6.0f).reverb (0.14f, 1.4f)
        .macro (0, "ROTARY").mod (M::Macro1, pid::ChorusRate, 0.337f)
        .macro (1, "DRAWBARS").mod (M::Macro2, pos (A), 0.5f)
        .macro (2, "PERC", 0.6f)
        .macro (3, "DRIVE").mod (M::Macro4, pid::DistDrive, 0.5f);

    b.add ("Keys", "Clavinet", "A funky, nasal clav. Play harder for more quack. M1 wah, M2 phaser, M3 mute.")
        .wave (A, "Pulse Width", 0.7f).phase (A, 0.0f, 0.0f)
        .filter (0, FT::BP12, 900.0f, 0.3f, 0.3f, 0.7f)
        .env (1, 0.001f, 0.25f, 0.1f, 0.1f).mod (M::Env2, cut (0), oct (2.2f))
        .mod (M::Velocity, cut (0), oct (1.2f))
        .env (0, 0.001f, 1.2f, 0.0f, 0.07f)
        .velocity (0.6f)
        .dist (DistType::Tube, 0.25f, 0.5f).phaser (0.0f, 0.5f, 0.7f, 900.0f, 0.5f)
        .macro (0, "WAH").mod (M::Macro1, cut (0), oct (2.5f))
        .macro (1, "PHASER").mod (M::Macro2, pid::PhaserMix, 0.5f)
        .macro (2, "MUTE").mod (M::Macro3, envP (0, EnvP::Decay), -0.25f);

    b.add ("Keys", "Music Box", "A small wind-up music box with a gentle echo. M1 echo, M2 space.")
        .sample (A, "Music Box")
        .env (0, 0.001f, 3.0f, 0.0f, 0.8f)
        .delay (Eighth, 0.3f, 0.15f).reverb (0.3f, 2.8f)
        .macro (0, "ECHO").mod (M::Macro1, pid::DelayMix, 0.3f)
        .macro (1, "SPACE").mod (M::Macro2, pid::ReverbMix, 0.4f);

    b.add ("Keys", "Reed Keys", "A reed electric piano with its tremolo switched on. M1 tremolo depth, M2 bite, M3 drive, M4 room.")
        .wave (A, "Reed", 0.35f)
        .wave (B, "Electric Piano", 0.3f, 0.6f)
        .env (1, 0.001f, 0.35f, 0.0f, 0.2f).mod (M::Env2, pos (B), 0.35f)
        .mod (M::Velocity, pos (B), 0.25f)
        .filter (0, FT::LP12, 2800.0f, 0.1f, 0.2f, 0.5f)
        .mod (M::Velocity, cut (0), oct (1.3f))
        .env (0, 0.001f, 2.0f, 0.0f, 0.25f)
        .velocity (0.65f)
        .lfoHz (0, LfoShape::sine(), 5.6f, LfoMode::Free).modUni (M::Lfo1, pid::AmpLevel, -0.45f, M::Macro1)
        .dist (DistType::Tube, 0.3f, 0.6f).reverb (0.14f, 1.4f)
        .macro (0, "TREMOLO", 0.5f)
        .macro (1, "BITE").mod (M::Macro2, pos (A), 0.5f)
        .macro (2, "DRIVE").mod (M::Macro3, pid::DistDrive, 0.5f)
        .macro (3, "ROOM").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Keys", "Digital Keys", "A bright digital piano with a glassy bell on the attack. M1 bell, M2 chorus, M3 space.")
        .wave (A, "FM 1-1", 0.08f)
        .wave (B, "Glass", 0.3f, 0.0f).tune (B, 1)
        .env (1, 0.001f, 0.4f, 0.0f, 0.3f).mod (M::Env2, pos (A), 0.2f)
        .mod (M::Velocity, pos (A), 0.2f)
        .env (2, 0.001f, 0.5f, 0.0f, 0.4f).modUni (M::Env3, level (B), 0.5f)
        .env (0, 0.001f, 2.5f, 0.2f, 0.5f)
        .velocity (0.65f)
        .chorus (0.45f, 0.4f, 0.5f).reverb (0.22f, 2.2f)
        .macro (0, "BELL").mod (M::Macro1, level (B), 0.3f)
        .macro (1, "CHORUS").mod (M::Macro2, pid::ChorusDepth, 0.4f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Keys", "Dream Keys", "A felt piano with a warm pad that swells in underneath held notes. M1 pad level, M2 echo, M3 space.")
        .sample (A, "Felt Piano")
        .sample (B, "Warm Pad", 0.0f)
        .env (1, 1.5f, 1.0f, 1.0f, 1.5f).modUni (M::Env2, level (B), 0.55f)
        .env (0, 0.001f, 4.0f, 0.6f, 1.5f)
        .chorus (0.3f).delay (Quarter, 0.3f, 0.15f).reverb (0.35f, 4.0f, 0.75f)
        .macro (0, "PAD").mod (M::Macro1, level (B), 0.3f)
        .macro (1, "ECHO").mod (M::Macro2, pid::DelayMix, 0.3f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Keys", "Harpsichord", "A bright plucked keyboard that ignores how hard you play, like the real thing. M1 adds the upper register, M2 room.")
        .wave (A, "Pluck Decay", 0.5f).phase (A, 0.0f, 0.0f)
        .wave (B, "Pulse Width", 0.85f, 0.4f).tune (B, 1)
        .env (1, 0.0f, 1.2f, 0.0f, 0.3f).mod (M::Env2, pos (A), -0.45f)
        .filter (0, FT::HP12, 180.0f, 0.1f)
        .env (0, 0.001f, 1.8f, 0.0f, 0.12f)
        .velocity (0.1f)
        .reverb (0.2f, 1.8f)
        .macro (0, "REGISTER").mod (M::Macro1, level (B), 0.4f)
        .macro (1, "ROOM").mod (M::Macro2, pid::ReverbMix, 0.4f);

    b.add ("Keys", "House Organ", "The percussive organ of classic house records. M1 knock, M2 drawbars, M3 room.")
        .wave (A, "Organ", 0.3f).phase (A, 0.0f, 0.0f)
        .wave (B, "FM 2-1", 0.15f, 0.5f).phase (B, 0.0f, 0.0f)
        .env (1, 0.001f, 0.12f, 0.0f, 0.1f).mod (M::Env2, pos (B), 0.3f)
        .filter (0, FT::LP12, 3500.0f, 0.1f, 0.15f, 0.3f)
        .env (0, 0.001f, 0.4f, 0.75f, 0.06f)
        .velocity (0.25f)
        .comp (-16.0f, 4.0f, 2.0f).reverb (0.12f, 1.0f, 0.35f)
        .macro (0, "KNOCK").mod (M::Macro1, pos (B), 0.3f)
        .macro (1, "DRAWBARS").mod (M::Macro2, pos (A), 0.5f)
        .macro (2, "ROOM").mod (M::Macro3, pid::ReverbMix, 0.4f);

    // =========================================================================================
    // Brass
    // =========================================================================================
    b.add ("Brass", "Poly Brass", "The classic analogue synth brass. Aftertouch and velocity brighten it. M1 bright, M2 slower attack, M3 chorus, M4 room.")
        .wave (A, "Analog Saw", 0.95f)
        .wave (B, "Analog Saw", 0.95f, 0.75f).tune (B, 0, 0, 9.0f)
        .filter (0, FT::LP24, 420.0f, 0.12f, 0.15f, 0.45f)
        .env (1, 0.07f, 0.6f, 0.55f, 0.3f).mod (M::Env2, cut (0), oct (3.2f))
        .mod (M::Velocity, cut (0), oct (0.8f)).mod (M::Aftertouch, cut (0), oct (1.0f))
        .env (0, 0.03f, 0.4f, 0.9f, 0.22f)
        .chorus (0.25f, 0.5f, 0.4f).reverb (0.16f, 1.6f)
        .macro (0, "BRIGHT").mod (M::Macro1, cut (0), oct (2.0f))
        .macro (1, "ATTACK").mod (M::Macro2, envP (1, EnvP::Attack), 0.15f).mod (M::Macro2, envP (0, EnvP::Attack), 0.12f)
        .macro (2, "CHORUS").mod (M::Macro3, pid::ChorusMix, 0.4f)
        .macro (3, "ROOM").mod (M::Macro4, pid::ReverbMix, 0.4f)
        .wheelVibrato (18.0f, 5.4f);

    b.add ("Brass", "Brass Section", "A sampled brass ensemble reinforced with a brass wavetable. Play harder for more blare. M1 bright, M2 room.")
        .sample (A, "Brass Ensemble")
        .wave (B, "Brass", 0.45f, 0.55f).unison (B, 2, 0.15f)
        .filter (0, FT::LP12, 1500.0f, 0.1f, 0.0f, 0.4f)
        .env (1, 0.06f, 0.5f, 0.5f, 0.3f).mod (M::Env2, cut (0), oct (2.0f))
        .mod (M::Velocity, cut (0), oct (1.0f))
        .env (0, 0.04f, 0.4f, 0.9f, 0.25f)
        .reverb (0.2f, 1.9f)
        .macro (0, "BRIGHT").mod (M::Macro1, cut (0), oct (2.0f)).mod (M::Macro1, pos (B), 0.3f)
        .macro (1, "ROOM").mod (M::Macro2, pid::ReverbMix, 0.4f)
        .wheelVibrato (16.0f, 5.2f);

    b.add ("Brass", "Soft Horns", "Warm, distant horns with a slow breath of an attack. M1 bright, M2 hall.")
        .wave (A, "Brass", 0.18f)
        .wave (B, "Flute", 0.4f, 0.4f)
        .filter (0, FT::LP12, 900.0f, 0.08f, 0.0f, 0.5f)
        .env (1, 0.25f, 0.8f, 0.6f, 0.4f).mod (M::Env2, cut (0), oct (1.4f)).mod (M::Env2, pos (A), 0.2f)
        .env (0, 0.12f, 0.5f, 0.9f, 0.4f)
        .reverb (0.3f, 2.8f, 0.7f)
        .macro (0, "BRIGHT").mod (M::Macro1, cut (0), oct (2.0f))
        .macro (1, "HALL").mod (M::Macro2, pid::ReverbMix, 0.4f)
        .autoVibrato (7.0f, 4.8f, 0.6f, 0.8f);

    b.add ("Brass", "Power Stab", "A short, punchy brass stab for chords. M1 bright, M2 longer, M3 room.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 4, 0.25f)
        .wave (B, "Brass", 0.7f, 0.7f)
        .filter (0, FT::LP24, 500.0f, 0.15f, 0.3f, 0.4f)
        .env (1, 0.005f, 0.22f, 0.15f, 0.2f).mod (M::Env2, cut (0), oct (4.0f))
        .env (0, 0.002f, 0.35f, 0.5f, 0.15f)
        .comp (-18.0f, 4.0f, 3.0f).reverb (0.18f, 1.2f, 0.4f)
        .macro (0, "BRIGHT").mod (M::Macro1, cut (0), oct (2.0f))
        .macro (1, "LENGTH").mod (M::Macro2, envP (1, EnvP::Decay), 0.25f)
        .macro (2, "ROOM").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Brass", "Fanfare", "Bright trumpets whose tone opens with each note. Play harder for more brilliance. M1 brilliance, M2 hall.")
        .wave (A, "Brass", 0.3f).unison (A, 2, 0.14f)
        .wave (B, "Brass", 0.3f, 0.6f).tune (B, -1)
        .env (1, 0.05f, 0.4f, 0.6f, 0.25f).mod (M::Env2, pos (A), 0.45f).mod (M::Env2, pos (B), 0.35f)
        .mod (M::Velocity, pos (A), 0.2f)
        .env (0, 0.03f, 0.3f, 0.95f, 0.2f)
        .reverb (0.26f, 2.4f, 0.7f)
        .macro (0, "BRILLIANCE").mod (M::Macro1, pos (A), 0.25f).mod (M::Macro1, pos (B), 0.25f)
        .macro (1, "HALL").mod (M::Macro2, pid::ReverbMix, 0.4f)
        .wheelVibrato (16.0f, 5.2f);

    b.add ("Brass", "Swell Brass", "Brass that grows from nothing into a wall. Hold the chord. M1 swell time, M2 bright, M3 hall.")
        .wave (A, "Analog Saw", 0.9f).unison (A, 3, 0.2f)
        .wave (B, "Brass", 0.4f, 0.6f)
        .filter (0, FT::LP24, 260.0f, 0.1f, 0.2f, 0.4f)
        .env (1, 1.4f, 0.8f, 0.8f, 0.6f).envShape (1, 0.3f, -0.45f, -0.45f).mod (M::Env2, cut (0), oct (4.2f))
        .env (0, 0.5f, 0.5f, 1.0f, 0.6f)
        .reverb (0.3f, 3.0f, 0.75f)
        .macro (0, "SWELL").mod (M::Macro1, envP (1, EnvP::Attack), 0.2f)
        .macro (1, "BRIGHT").mod (M::Macro2, cut (0), oct (1.5f))
        .macro (2, "HALL").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Brass", "Big 80s Brass", "Wide, chorused stadium brass. M1 bright, M2 chorus, M3 echo, M4 room.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 3, 0.24f)
        .wave (B, "Basic Shapes", 0.5f, 0.7f).tune (B, -1).unison (B, 2, 0.2f)
        .filter (0, FT::LadderLP24, 600.0f, 0.15f, 0.3f, 0.4f)
        .env (1, 0.04f, 0.5f, 0.5f, 0.3f).mod (M::Env2, cut (0), oct (3.2f))
        .env (0, 0.01f, 0.4f, 0.9f, 0.25f)
        .chorus (0.45f, 0.6f, 0.5f).delay (Eighth, 0.2f, 0.1f).reverb (0.22f, 2.0f)
        .macro (0, "BRIGHT").mod (M::Macro1, cut (0), oct (2.0f))
        .macro (1, "CHORUS").mod (M::Macro2, pid::ChorusDepth, 0.4f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f)
        .macro (3, "ROOM").mod (M::Macro4, pid::ReverbMix, 0.4f);
}

} // namespace soliton::bank
