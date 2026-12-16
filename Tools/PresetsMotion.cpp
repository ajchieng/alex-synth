// Factory bank, part 3: Arp, Sequence, FX, Drums.
#include "PresetBuilder.h"

namespace soliton::bank
{

namespace M = sol::ModSrc;
namespace FT = sol::FilterType;

void addMotionSounds (Bank& b)
{
    // =========================================================================================
    // Arp - hold a chord
    // =========================================================================================
    b.add ("Arp", "Arp Classic", "Hold a chord: a bright pluck runs up two octaves in sixteenths. M1 cutoff, M2 decay, M3 echo, M4 space.")
        .wave (A, "Basic Shapes", 0.5f)
        .wave (B, "Basic Shapes", 0.75f, 0.5f).tune (B, 0, 0, 7.0f)
        .filter (0, FT::LP24, 500.0f, 0.25f, 0.1f, 0.4f)
        .env (1, 0.001f, 0.16f, 0.0f, 0.16f).mod (M::Env2, cut (0), oct (4.2f))
        .env (0, 0.001f, 0.3f, 0.3f, 0.15f)
        .arp (ArpMode::Up, Sixteenth, 0.5f, 2)
        .delay (EighthD, 0.4f, 0.25f).reverb (0.18f, 1.8f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (3.0f))
        .macro (1, "DECAY").mod (M::Macro2, envP (1, EnvP::Decay), 0.25f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Arp", "Octave Runner", "Hold one note or a fifth: a square bass line bounces over three octaves. M1 cutoff, M2 resonance, M3 drive.")
        .wave (A, "Analog Square", 0.7f)
        .sub (SubShape::Sine, -1, 0.5f)
        .filter (0, FT::LadderLP24, 300.0f, 0.4f, 0.3f, 0.3f)
        .env (1, 0.001f, 0.12f, 0.0f, 0.1f).mod (M::Env2, cut (0), oct (4.5f))
        .env (0, 0.001f, 0.2f, 0.4f, 0.08f)
        .arp (ArpMode::Up, Sixteenth, 0.45f, 3)
        .dist (DistType::Tube, 0.3f, 0.6f).delay (Eighth, 0.3f, 0.15f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (3.0f))
        .macro (1, "RESONANCE").mod (M::Macro2, reso (0), 0.3f)
        .macro (2, "DRIVE").mod (M::Macro3, pid::DistDrive, 0.5f);

    b.add ("Arp", "Bubble Random", "Hold a chord: FM blips in random order, scattered left and right. M1 blip, M2 edge, M3 echo, M4 space.")
        .wave (A, "Sine", 0.0f, 1.0f)
        .wave (B, "Sine", 0.0f, 0.0f).tune (B, 1)
        .xmod (A, XmodMode::FM, XmodSrc::OscB, 0.05f)
        .env (1, 0.001f, 0.1f, 0.0f, 0.1f).mod (M::Env2, xmodOf (A), 0.35f)
        .env (2, 0.001f, 0.05f, 0.0f, 0.05f).mod (M::Env3, pitch (A), st (7.0f), M::Macro1)
        .modBi (M::Random, pid::VoicePan, 0.7f)
        .env (0, 0.001f, 0.25f, 0.0f, 0.2f)
        .arp (ArpMode::Random, Sixteenth, 0.4f, 3)
        .delay (EighthT, 0.45f, 0.3f).reverb (0.3f, 2.8f)
        .macro (0, "BLIP", 0.6f)
        .macro (1, "EDGE").mod (M::Macro2, xmodOf (A), 0.25f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayFb, 0.3f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Arp", "Pulse Rain", "Hold a chord: short pulses fall down three octaves into a long ping-pong echo. M1 pulse width, M2 length, M3 echo, M4 space.")
        .wave (A, "Pulse Width", 0.5f)
        .wave (B, "Pulse Width", 0.2f, 0.5f).tune (B, 1)
        .lfo (0, LfoShape::triangle(), Bars2, LfoMode::Free).mod (M::Lfo1, pos (A), 0.3f)
        .filter (0, FT::LP12, 5000.0f, 0.1f, 0.0f, 0.3f)
        .env (0, 0.001f, 0.12f, 0.0f, 0.1f)
        .arp (ArpMode::Down, Sixteenth, 0.3f, 3)
        .delay (EighthD, 0.55f, 0.35f).reverb (0.25f, 2.5f)
        .macro (0, "PULSE").mod (M::Macro1, pos (B), 0.6f)
        .macro (1, "LENGTH").mod (M::Macro2, envP (0, EnvP::Decay), 0.25f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayFb, 0.25f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Arp", "Glass Steps", "Hold a chord: glass bells walk up and back down in eighths. M1 glass, M2 echo, M3 space.")
        .wave (A, "Glass", 0.5f)
        .sample (B, "Glass Hit", 0.5f)
        .env (0, 0.001f, 0.8f, 0.0f, 0.8f)
        .arp (ArpMode::UpDown, Eighth, 0.6f, 2)
        .delay (Quarter, 0.4f, 0.25f).reverb (0.38f, 4.0f, 0.85f)
        .macro (0, "GLASS").mod (M::Macro1, pos (A), -0.5f)
        .macro (1, "ECHO").mod (M::Macro2, pid::DelayMix, 0.3f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Arp", "Acid Arp", "Hold a few notes: they repeat in the order you played them, with swing, through a squelching wavetable. M1 squelch, M2 decay, M3 drive, M4 echo.")
        .wave (A, "Acid", 0.2f).phase (A, 0.0f, 0.0f)
        .env (1, 0.001f, 0.14f, 0.0f, 0.1f).mod (M::Env2, pos (A), 0.6f)
        .mod (M::Velocity, pos (A), 0.15f)
        .lfo (0, LfoShape::sine(), Bars4, LfoMode::Free).mod (M::Lfo1, pos (A), 0.12f)
        .env (0, 0.001f, 0.2f, 0.5f, 0.05f)
        .mono (0.03f)
        .arp (ArpMode::Played, Sixteenth, 0.55f, 1, 0.2f)
        .dist (DistType::Tube, 0.45f, 0.8f).delay (EighthD, 0.35f, 0.18f)
        .macro (0, "SQUELCH").mod (M::Macro1, pos (A), 0.25f)
        .macro (1, "DECAY").mod (M::Macro2, envP (1, EnvP::Decay), 0.25f)
        .macro (2, "DRIVE").mod (M::Macro3, pid::DistDrive, 0.4f)
        .macro (3, "ECHO").mod (M::Macro4, pid::DelayMix, 0.3f);

    b.add ("Arp", "Dream Sequence", "Hold a chord: soft electric-piano notes rise and fall in triplets over a pad. M1 pad, M2 echo, M3 space.")
        .wave (A, "Electric Piano", 0.2f)
        .wave (B, "Sine", 0.0f, 0.4f).tune (B, 1)
        .sample (C, "Warm Pad", 0.35f)
        .env (0, 0.003f, 0.5f, 0.2f, 0.6f)
        .arp (ArpMode::UpDown, EighthT, 0.7f, 2)
        .chorus (0.35f).delay (Quarter, 0.45f, 0.28f).reverb (0.4f, 4.5f, 0.85f)
        .macro (0, "PAD").mod (M::Macro1, level (C), 0.4f)
        .macro (1, "ECHO").mod (M::Macro2, pid::DelayMix, 0.3f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Arp", "Chord Pulse", "Hold a chord: the whole chord stabs in eighths. M1 cutoff, M2 length, M3 echo, M4 space.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 3, 0.22f)
        .wave (B, "Basic Shapes", 0.75f, 0.5f).tune (B, -1)
        .filter (0, FT::LP24, 400.0f, 0.2f, 0.2f, 0.3f)
        .env (1, 0.001f, 0.18f, 0.0f, 0.15f).mod (M::Env2, cut (0), oct (4.5f))
        .env (0, 0.001f, 0.25f, 0.2f, 0.12f)
        .arp (ArpMode::Chord, Eighth, 0.45f, 1)
        .comp (-18.0f, 4.0f, 3.0f).delay (EighthD, 0.3f, 0.18f).reverb (0.2f, 1.8f)
        .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (3.0f))
        .macro (1, "LENGTH").mod (M::Macro2, envP (1, EnvP::Decay), 0.25f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    b.add ("Arp", "Dotted Motion", "Hold a chord: a dotted-sixteenth pattern that shifts against the beat. M1 edge, M2 echo, M3 space.")
        .wave (A, "FM 2-1", 0.15f, 1.0f)
        .wave (B, "Basic Shapes", 0.25f, 0.65f).tune (B, -1)
        .env (1, 0.001f, 0.2f, 0.0f, 0.2f).mod (M::Env2, pos (A), 0.3f)
        .env (0, 0.001f, 0.35f, 0.1f, 0.25f)
        .arp (ArpMode::Up, SixteenthD, 0.6f, 2)
        .delay (Eighth, 0.5f, 0.3f).reverb (0.3f, 3.0f)
        .macro (0, "EDGE").mod (M::Macro1, pos (A), 0.3f)
        .macro (1, "ECHO").mod (M::Macro2, pid::DelayFb, 0.3f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    // =========================================================================================
    // Sequence - rhythm from the LFOs
    // =========================================================================================
    {
        static const float steps[8] = { 1.0f, 0.3f, 0.6f, 0.15f, 0.8f, 0.4f, 0.55f, 0.1f };
        b.add ("Sequence", "Step Filter", "Hold a chord: the filter jumps through eight steps every half bar. Redraw LFO 1 to change the pattern. M1 depth, M2 resonance, M3 echo, M4 space.")
            .wave (A, "Basic Shapes", 0.5f).unison (A, 5, 0.25f)
            .wave (B, "Basic Shapes", 0.75f, 0.5f).tune (B, -1)
            .filter (0, FT::LP24, 250.0f, 0.35f, 0.2f, 0.2f)
            .lfo (0, LfoShape::steps (8, steps), Half, LfoMode::Free).lfoSmooth (0, 0.08f)
            .modUni (M::Lfo1, cut (0), oct (5.0f), M::Macro1)
            .env (0, 0.01f, 1.0f, 1.0f, 0.4f)
            .delay (EighthD, 0.35f, 0.2f).reverb (0.22f, 2.2f)
            .macro (0, "DEPTH", 0.9f)
            .macro (1, "RESONANCE").mod (M::Macro2, reso (0), 0.35f)
            .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f)
            .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);
    }

    {
        static const float gate[16] = { 1, 0, 1, 1,  0, 1, 1, 0,  1, 0, 1, 0,  1, 1, 0, 1 };
        b.add ("Sequence", "Trance Gate", "Hold a chord: a sixteen-step gate chops the pad once per bar. Redraw LFO 1 for your own rhythm. M1 cutoff, M2 softer edges, M3 echo, M4 space.")
            .wave (A, "Basic Shapes", 0.5f).unison (A, 7, 0.3f, 0.75f, 1.0f)
            .wave (B, "Basic Shapes", 0.5f, 0.6f).tune (B, 1).unison (B, 3, 0.28f)
            .filter (0, FT::LP12, 2200.0f, 0.1f, 0.0f, 0.3f)
            .lfo (0, LfoShape::steps (16, gate), Bar1, LfoMode::Free).lfoSmooth (0, 0.1f)
            .amp (0.0f).modUni (M::Lfo1, pid::AmpLevel, 1.0f)
            .env (0, 0.01f, 1.0f, 1.0f, 0.5f)
            .voices (8)
            .delay (EighthD, 0.4f, 0.25f).reverb (0.3f, 3.0f)
            .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (2.5f))
            .macro (1, "SOFTEN").mod (M::Macro2, lfoParam (0, LfoP::Smooth), 0.4f)
            .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f)
            .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);
    }

    {
        static const float frames[8] = { 0.0f, 0.45f, 0.2f, 0.8f, 0.35f, 1.0f, 0.6f, 0.15f };
        b.add ("Sequence", "Wave Stepper", "Hold a note: the oscillator jumps to a different waveform on every sixteenth. M1 depth, M2 glide between steps, M3 echo.")
            .wave (A, "Digital Chaos", 0.0f).unison (A, 2, 0.1f)
            .wave (B, "Sine", 0.0f, 0.5f).tune (B, -1)
            .lfo (0, LfoShape::steps (8, frames), Half, LfoMode::Free).lfoSmooth (0, 0.05f)
            .modUni (M::Lfo1, pos (A), 1.0f, M::Macro1)
            .filter (0, FT::LP12, 6000.0f, 0.1f)
            .env (0, 0.005f, 1.0f, 1.0f, 0.3f)
            .delay (Eighth, 0.35f, 0.2f).reverb (0.2f, 2.0f)
            .macro (0, "DEPTH", 1.0f)
            .macro (1, "GLIDE").mod (M::Macro2, lfoParam (0, LfoP::Smooth), 0.5f)
            .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f);
    }

    {
        static const float notes[8] = { 0.0f, 0.0f, 1.0f, 0.0f, 7.0f / 12.0f, 0.0f, 10.0f / 12.0f, 1.0f };
        b.add ("Sequence", "Pitch Pattern", "Hold one key: LFO 1 plays an eight-note riff from it and LFO 2 plucks the filter on every step. M1 cutoff, M2 pluck depth, M3 echo.")
            .wave (A, "Basic Shapes", 0.5f)
            .wave (B, "Basic Shapes", 0.75f, 0.5f)
            .lfo (0, LfoShape::steps (8, notes), Half, LfoMode::Trigger)
            .modUni (M::Lfo1, pitch (A), st (12.0f)).modUni (M::Lfo1, pitch (B), st (12.0f))
            .lfo (1, LfoShape::pulseDecay(), Sixteenth, LfoMode::Trigger).modUni (M::Lfo2, cut (0), oct (3.5f), M::Macro2)
            .filter (0, FT::LP24, 350.0f, 0.3f, 0.2f, 0.3f)
            .env (0, 0.002f, 1.0f, 1.0f, 0.15f)
            .mono (0.0f)
            .delay (EighthD, 0.35f, 0.2f).reverb (0.15f, 1.6f)
            .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (3.0f))
            .macro (1, "PLUCK", 0.9f)
            .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f);
    }

    {
        LfoShape pump;
        pump.add (0.0f, 0.0f, -0.45f);
        pump.add (0.7f, 1.0f);
        pump.add (1.0f, 1.0f);
        b.add ("Sequence", "Sidechain Pump", "Hold a chord: the pad ducks on every beat as if a kick drum were pushing it down. M1 pump depth, M2 cutoff, M3 space.")
            .wave (A, "Basic Shapes", 0.5f).unison (A, 7, 0.3f, 0.75f, 1.0f)
            .wave (B, "Basic Shapes", 0.5f, 0.6f).tune (B, 1).unison (B, 3, 0.26f)
            .sub (SubShape::Sine, -1, 0.5f)
            .filter (0, FT::LP12, 1400.0f, 0.1f, 0.0f, 0.3f)
            .lfo (0, pump, Quarter, LfoMode::Free)
            .amp (1.0f).modUni (M::Lfo1, pid::AmpLevel, 0.85f, M::Macro1).modUni (M::Macro1, pid::AmpLevel, -0.85f)
            .env (0, 0.05f, 1.0f, 1.0f, 0.6f)
            .voices (8)
            .reverb (0.25f, 2.5f)
            .macro (0, "PUMP", 1.0f)
            .macro (1, "CUTOFF").mod (M::Macro2, cut (0), oct (3.0f))
            .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);
    }

    b.add ("Sequence", "Poly Motion", "Hold a chord: three LFOs at different lengths move the filter, the wavetable and the panning against each other. M1 filter depth, M2 resonance, M3 echo, M4 space.")
        .wave (A, "Harmonic Comb", 0.2f).unison (A, 3, 0.15f)
        .wave (B, "Comb Sweep", 0.3f, 0.6f).tune (B, -1)
        .filter (0, FT::LP24, 400.0f, 0.25f, 0.1f, 0.2f)
        .lfo (0, LfoShape::sawDown(), EighthD, LfoMode::Free).modUni (M::Lfo1, cut (0), oct (3.5f), M::Macro1)
        .lfo (1, LfoShape::triangle(), Bar1, LfoMode::Free).mod (M::Lfo2, pos (A), 0.3f)
        .lfo (2, LfoShape::sine(), Quarter, LfoMode::Free).mod (M::Lfo3, pid::VoicePan, 0.5f)
        .env (0, 0.02f, 1.0f, 1.0f, 0.5f)
        .delay (Eighth, 0.4f, 0.22f).reverb (0.28f, 2.8f)
        .macro (0, "DEPTH", 0.85f)
        .macro (1, "RESONANCE").mod (M::Macro2, reso (0), 0.35f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    {
        static const float walk[8] = { 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 3.0f / 12.0f, 0.0f, 10.0f / 12.0f };
        b.add ("Sequence", "Robot Walk", "Hold one low key: a stepping bass riff with a filter pluck on every sixteenth. M1 cutoff, M2 resonance, M3 drive.")
            .wave (A, "Analog Square", 0.6f)
            .wave (B, "Analog Saw", 0.8f, 0.6f).tune (B, 0, 0, 7.0f)
            .lfo (0, LfoShape::steps (8, walk), Half, LfoMode::Trigger)
            .modUni (M::Lfo1, pitch (A), st (12.0f)).modUni (M::Lfo1, pitch (B), st (12.0f))
            .lfo (1, LfoShape::pulseDecay(), Sixteenth, LfoMode::Trigger).modUni (M::Lfo2, cut (0), oct (3.2f))
            .filter (0, FT::LadderLP24, 220.0f, 0.45f, 0.4f, 0.3f)
            .env (0, 0.002f, 1.0f, 1.0f, 0.1f)
            .mono (0.02f)
            .dist (DistType::Tube, 0.35f, 0.7f)
            .macro (0, "CUTOFF").mod (M::Macro1, cut (0), oct (2.5f))
            .macro (1, "RESONANCE").mod (M::Macro2, reso (0), 0.25f)
            .macro (2, "DRIVE").mod (M::Macro3, pid::DistDrive, 0.5f);
    }

    b.add ("Sequence", "Sample Hold Filter", "Hold a chord: the resonant filter lands on a new random pitch every sixteenth, as on early computer music. M1 depth, M2 resonance, M3 echo, M4 space.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 3, 0.2f)
        .filter (0, FT::LP24, 400.0f, 0.6f, 0.1f)
        .lfo (0, LfoShape::triangle(), Sixteenth, LfoMode::Free).lfoRandom (0, false)
        .modUni (M::Lfo1, cut (0), oct (5.0f), M::Macro1)
        .env (0, 0.01f, 1.0f, 1.0f, 0.3f)
        .delay (Eighth, 0.4f, 0.25f).reverb (0.2f, 2.0f)
        .macro (0, "DEPTH", 0.9f)
        .macro (1, "RESONANCE").mod (M::Macro2, reso (0), 0.25f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f)
        .macro (3, "SPACE").mod (M::Macro4, pid::ReverbMix, 0.4f);

    // =========================================================================================
    // FX
    // =========================================================================================
    b.add ("FX", "Riser", "Hold a key for four seconds of rising tension: pitch climbs two octaves, the filter opens and a tremolo speeds up. M1 longer, M2 noise, M3 space.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 7, 0.4f, 0.8f, 1.0f)
        .noise (NoiseType::White, 0.5f, 0.2f)
        .filter (0, FT::LP24, 300.0f, 0.3f, 0.1f)
        .env (1, 4.0f, 0.1f, 1.0f, 0.1f).envShape (1, 0.25f, 0.0f, 0.0f)
        .mod (M::Env2, pitch (A), st (24.0f)).mod (M::Env2, cut (0), oct (5.5f))
        .lfoHz (0, LfoShape::square(), 4.0f, LfoMode::Trigger).lfoSmooth (0, 0.06f)
        .mod (M::Env2, lfoRate (0), rateX2 * 2.0f).modUni (M::Lfo1, pid::AmpLevel, -0.35f)
        .env (0, 2.5f, 0.1f, 1.0f, 0.08f).envShape (0, 0.3f, 0.0f, 0.0f)
        .mono (0.0f, false)
        .reverb (0.3f, 3.0f)
        .macro (0, "LENGTH").mod (M::Macro1, envP (1, EnvP::Attack), 0.15f).mod (M::Macro1, envP (0, EnvP::Attack), 0.15f)
        .macro (1, "NOISE").mod (M::Macro2, pid::NoiseLevel, 0.4f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("FX", "Downlifter", "Hit a key: a bright burst falls two octaves and closes down over four seconds. M1 longer, M2 noise, M3 space.")
        .wave (A, "Basic Shapes", 0.5f).unison (A, 7, 0.4f, 0.8f, 1.0f)
        .noise (NoiseType::White, 0.6f, 0.3f)
        .filter (0, FT::LP24, 150.0f, 0.3f)
        .env (1, 0.001f, 4.0f, 0.0f, 1.0f).envShape (1, 0.0f, -0.2f, -0.45f)
        .mod (M::Env2, pitch (A), st (24.0f)).mod (M::Env2, cut (0), oct (6.5f))
        .env (0, 0.005f, 4.5f, 0.0f, 1.0f).envShape (0, 0.0f, -0.15f, -0.45f)
        .mono (0.0f, false)
        .reverb (0.35f, 4.0f, 0.8f)
        .macro (0, "LENGTH").mod (M::Macro1, envP (1, EnvP::Decay), 0.15f).mod (M::Macro1, envP (0, EnvP::Decay), 0.15f)
        .macro (1, "NOISE").mod (M::Macro2, pid::NoiseLevel, 0.3f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("FX", "Impact", "A cinematic hit: a deep boom, a burst of noise and metal, and a very long reverb tail. M1 boom, M2 metal, M3 tail.")
        .wave (A, "Sine").tune (A, -2).phase (A, 0.0f, 0.0f)
        .wave (B, "Ring Metal", 0.6f, 0.0f).tune (B, -1)
        .noise (NoiseType::White, 0.0f, -0.3f)
        .env (1, 0.0005f, 0.25f, 0.0f, 0.2f).mod (M::Env2, pitch (A), st (30.0f))
        .env (2, 0.0005f, 0.5f, 0.0f, 0.5f).modUni (M::Env3, pid::NoiseLevel, 0.8f).modUni (M::Env3, level (B), 0.5f)
        .env (0, 0.0005f, 3.5f, 0.0f, 3.0f).envShape (0, 0.0f, -0.5f, -0.45f)
        .mono (0.0f, false)
        .dist (DistType::Tube, 0.5f, 0.8f).reverb (0.5f, 8.0f, 1.0f, 0.5f).comp (-20.0f, 4.0f, 4.0f)
        .macro (0, "BOOM").mod (M::Macro1, envP (1, EnvP::Decay), 0.2f)
        .macro (1, "METAL").mod (M::Macro2, pos (B), 0.4f)
        .macro (2, "TAIL").mod (M::Macro3, pid::ReverbDecay, 0.2f);

    b.add ("FX", "Laser Zap", "A science-fiction laser. Higher keys fire shorter, brighter shots. M1 zap length, M2 echo.")
        .wave (A, "Sync Sine", 0.3f, 1.0f).phase (A, 0.0f, 0.0f)
        .env (1, 0.0005f, 0.18f, 0.0f, 0.15f).envShape (1, 0.0f, -0.5f, -0.45f)
        .mod (M::Env2, pitch (A), st (40.0f)).mod (M::Env2, pos (A), 0.4f)
        .env (0, 0.0005f, 0.3f, 0.0f, 0.2f)
        .mono (0.0f, false)
        .delay (Sixteenth, 0.5f, 0.3f).reverb (0.2f, 1.5f)
        .macro (0, "LENGTH").mod (M::Macro1, envP (1, EnvP::Decay), 0.25f).mod (M::Macro1, envP (0, EnvP::Decay), 0.2f)
        .macro (1, "ECHO").mod (M::Macro2, pid::DelayFb, 0.3f);

    b.add ("FX", "Alarm", "A two-tone siren for as long as you hold the key. M1 speed, M2 wider interval, M3 distortion.")
        .wave (A, "Basic Shapes", 0.75f)
        .wave (B, "Basic Shapes", 0.5f, 0.5f)
        .lfoHz (0, LfoShape::square(), 2.2f, LfoMode::Trigger).lfoSmooth (0, 0.04f)
        .modUni (M::Lfo1, pitch (A), st (5.0f)).modUni (M::Lfo1, pitch (B), st (5.0f))
        .modUni (M::Macro2, pitch (A), st (7.0f), M::Lfo1).modUni (M::Macro2, pitch (B), st (7.0f), M::Lfo1)
        .filter (0, FT::BP12, 1500.0f, 0.3f)
        .env (0, 0.005f, 1.0f, 1.0f, 0.1f)
        .mono (0.0f)
        .dist (DistType::HardClip, 0.4f, 0.7f).reverb (0.2f, 1.5f)
        .macro (0, "SPEED").mod (M::Macro1, lfoRate (0), rateX2 * 2.0f)
        .macro (1, "INTERVAL")
        .macro (2, "DISTORT").mod (M::Macro3, pid::DistDrive, 0.5f);

    b.add ("FX", "Noise Sweep", "Filtered noise sweeping up and down over two bars; the mod wheel pushes it higher. M1 resonance, M2 phaser, M3 space.")
        .off (A)
        .noise (NoiseType::White, 0.8f, 0.0f)
        .filter (0, FT::BP24, 300.0f, 0.55f)
        .lfo (0, LfoShape::triangle(), Bars2, LfoMode::Trigger).modUni (M::Lfo1, cut (0), oct (5.5f))
        .mod (M::ModWheel, cut (0), oct (3.0f))
        .env (0, 0.3f, 1.0f, 1.0f, 0.8f)
        .phaser (0.0f, 0.2f, 0.7f, 1200.0f, 0.6f).delay (Eighth, 0.3f, 0.15f).reverb (0.3f, 3.0f)
        .macro (0, "RESONANCE").mod (M::Macro1, reso (0), 0.35f)
        .macro (1, "PHASER").mod (M::Macro2, pid::PhaserMix, 0.6f)
        .macro (2, "SPACE").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("FX", "Data Stream", "A computer thinking out loud: fast random blips over two octaves. M1 speed, M2 focus, M3 crush.")
        .wave (A, "Basic Shapes", 0.75f).phase (A, 0.0f, 0.0f).tune (A, 1)
        .lfoHz (0, LfoShape::triangle(), 14.0f, LfoMode::Trigger).lfoRandom (0, false)
        .modUni (M::Lfo1, pitch (A), st (24.0f))
        .filter (0, FT::BP12, 2500.0f, 0.3f)
        .env (0, 0.001f, 1.0f, 1.0f, 0.05f)
        .mono (0.0f)
        .dist (DistType::Bitcrush, 0.3f, 0.0f).delay (Sixteenth, 0.4f, 0.25f).reverb (0.15f, 1.2f)
        .macro (0, "SPEED").mod (M::Macro1, lfoRate (0), rateX2 * 2.0f)
        .macro (1, "FOCUS").mod (M::Macro2, cut (0), oct (1.5f)).mod (M::Macro2, reso (0), 0.4f)
        .macro (2, "CRUSH").mod (M::Macro3, pid::DistMix, 0.8f);

    b.add ("FX", "Sub Drop", "A sine that dives into the sub range, for the bar before the drop. M1 longer, M2 distortion.")
        .wave (A, "Sine").phase (A, 0.0f, 0.0f).tune (A, -1)
        .env (1, 0.001f, 2.2f, 0.0f, 0.5f).envShape (1, 0.0f, -0.25f, -0.45f).mod (M::Env2, pitch (A), st (30.0f))
        .env (0, 0.001f, 2.6f, 0.0f, 0.5f).envShape (0, 0.0f, 0.2f, -0.45f)
        .mono (0.0f, false)
        .dist (DistType::SoftClip, 0.3f, 0.8f)
        .macro (0, "LENGTH").mod (M::Macro1, envP (1, EnvP::Decay), 0.15f).mod (M::Macro1, envP (0, EnvP::Decay), 0.15f)
        .macro (1, "DISTORT").mod (M::Macro2, pid::DistDrive, 0.5f);

    b.add ("FX", "Radio Static", "Crackle and drifting interference between stations. M1 tuning, M2 dropouts, M3 crush.")
        .off (A)
        .wave (B, "Noise Wave", 0.3f, 0.4f).fixedPitch (B).tune (B, 1)
        .noise (NoiseType::Crackle, 0.8f, 0.2f)
        .filter (0, FT::BP12, 1800.0f, 0.45f).gain (0, 9.0f)
        .lfoHz (0, LfoShape::triangle(), 3.0f, LfoMode::Free).lfoRandom (0, true).mod (M::Lfo1, cut (0), oct (1.5f)).mod (M::Lfo1, pos (B), 0.3f)
        .lfoHz (1, LfoShape::triangle(), 9.0f, LfoMode::Free).lfoRandom (1, false).modUni (M::Lfo2, pid::AmpLevel, -0.6f, M::Macro2)
        .env (0, 0.01f, 1.0f, 1.0f, 0.1f)
        .dist (DistType::Downsample, 0.4f, 0.0f)
        .macro (0, "TUNING").mod (M::Macro1, cut (0), oct (2.0f))
        .macro (1, "DROPOUTS", 0.6f)
        .macro (2, "CRUSH").mod (M::Macro3, pid::DistMix, 0.8f);

    b.add ("FX", "UFO", "A hovering saucer: a ring-modulated tone whose wobble speeds up and slows down. M1 wobble speed, M2 phaser, M3 echo.")
        .wave (A, "Sine", 0.0f, 1.0f)
        .wave (B, "Sine", 0.0f, 0.0f).tune (B, 0, 7)
        .xmod (A, XmodMode::RM, XmodSrc::OscB, 0.8f)
        .lfoHz (0, LfoShape::sine(), 6.0f, LfoMode::Trigger).mod (M::Lfo1, pitch (A), st (5.0f))
        .lfoHz (1, LfoShape::triangle(), 0.2f, LfoMode::Trigger).mod (M::Lfo2, lfoRate (0), rateX2 * 2.0f).mod (M::Lfo2, pitch (B), st (12.0f))
        .env (0, 0.4f, 1.0f, 1.0f, 1.5f)
        .mono (0.3f, true, false)
        .phaser (0.4f, 0.3f, 0.7f, 900.0f, 0.6f).delay (Quarter, 0.45f, 0.3f).reverb (0.35f, 4.0f)
        .macro (0, "WOBBLE").mod (M::Macro1, lfoRate (0), rateX2 * 2.0f)
        .macro (1, "PHASER").mod (M::Macro2, pid::PhaserFb, 0.25f)
        .macro (2, "ECHO").mod (M::Macro3, pid::DelayMix, 0.3f);

    // =========================================================================================
    // Drums - tuned for the keys around C1
    // =========================================================================================
    b.add ("Drums", "Kick 808", "A long, round sub kick. It sounds an octave below the key you play, so it can be tuned to the song. M1 decay, M2 click, M3 drive.")
        .wave (A, "Sine").phase (A, 0.0f, 0.0f).tune (A, -1)
        .env (1, 0.0f, 0.09f, 0.0f, 0.05f).envShape (1, 0.0f, -0.5f, -0.45f).mod (M::Env2, pitch (A), st (30.0f))
        .env (0, 0.0005f, 0.9f, 0.0f, 0.3f).envShape (0, 0.0f, -0.25f, -0.45f)
        .mono (0.0f, false).velocity (0.4f)
        .dist (DistType::SoftClip, 0.3f)
        .macro (0, "DECAY").mod (M::Macro1, envP (0, EnvP::Decay), 0.2f)
        .macro (1, "CLICK").mod (M::Macro2, envP (1, EnvP::Decay), 0.15f)
        .macro (2, "DRIVE").mod (M::Macro3, pid::DistDrive, 0.5f);

    b.add ("Drums", "Kick Punch", "A short, hard kick with a click on the front. M1 decay, M2 click, M3 drive.")
        .wave (A, "Basic Shapes", 0.1f).phase (A, 0.0f, 0.0f).tune (A, -1, 7)
        .noise (NoiseType::White, 0.0f, 0.3f)
        .env (1, 0.0f, 0.045f, 0.0f, 0.04f).envShape (1, 0.0f, -0.55f, -0.45f).mod (M::Env2, pitch (A), st (40.0f))
        .env (2, 0.0f, 0.012f, 0.0f, 0.012f).modUni (M::Env3, pid::NoiseLevel, 0.55f, M::Macro2)
        .env (0, 0.0005f, 0.32f, 0.0f, 0.15f).envShape (0, 0.0f, -0.3f, -0.45f)
        .mono (0.0f, false).velocity (0.4f)
        .dist (DistType::Tube, 0.45f).comp (-14.0f, 4.0f, 2.0f, 15.0f, 80.0f)
        .macro (0, "DECAY").mod (M::Macro1, envP (0, EnvP::Decay), 0.15f)
        .macro (1, "CLICK", 0.7f)
        .macro (2, "DRIVE").mod (M::Macro3, pid::DistDrive, 0.4f);

    b.add ("Drums", "Snare Tight", "A dry, cracking snare: a short tuned body under a burst of noise. M1 snares, M2 body, M3 decay, M4 room.")
        .wave (A, "Basic Shapes", 0.25f, 0.0f).phase (A, 0.0f, 0.0f).tune (A, 1, 7)
        .noise (NoiseType::White, 0.75f, -0.25f)
        .env (1, 0.0f, 0.05f, 0.0f, 0.05f).mod (M::Env2, pitch (A), st (10.0f))
        .env (2, 0.0f, 0.11f, 0.0f, 0.1f).modUni (M::Env3, level (A), 0.85f)
        .filter (0, FT::HP12, 180.0f, 0.1f)
        .env (0, 0.0005f, 0.2f, 0.0f, 0.12f).envShape (0, 0.0f, -0.3f, -0.45f)
        .mono (0.0f, false).velocity (0.6f)
        .dist (DistType::SoftClip, 0.3f, 0.7f).reverb (0.12f, 0.6f, 0.25f)
        .macro (0, "SNARES").mod (M::Macro1, pid::NoiseColor, 0.5f)
        .macro (1, "BODY").mod (M::Macro2, envP (2, EnvP::Decay), 0.15f)
        .macro (2, "DECAY").mod (M::Macro3, envP (0, EnvP::Decay), 0.15f)
        .macro (3, "ROOM").mod (M::Macro4, pid::ReverbMix, 0.4f);

    {
        LfoShape clap;
        clap.add (0.000f, 1.0f, -0.6f);  clap.add (0.045f, 0.05f);
        clap.add (0.045f, 1.0f, -0.6f);  clap.add (0.090f, 0.05f);
        clap.add (0.090f, 1.0f, -0.6f);  clap.add (0.140f, 0.10f);
        clap.add (0.140f, 1.0f, -0.55f); clap.add (1.000f, 0.0f);
        b.add ("Drums", "Clap", "Three quick bursts and a tail, like several pairs of hands. The shape is LFO 1: redraw it to change the flam. M1 tail length, M2 tone, M3 room.")
            .off (A)
            .noise (NoiseType::White, 0.85f, 0.15f)
            .filter (0, FT::BP12, 1300.0f, 0.35f).filter (1, FT::HP12, 500.0f, 0.1f).gain (1, 9.0f)
            .lfoHz (0, clap, 3.3f, LfoMode::OneShot)
            .amp (0.0f).modUni (M::Lfo1, pid::AmpLevel, 1.0f)
            .env (0, 0.0f, 0.5f, 1.0f, 0.3f)
            .mono (0.0f, false).velocity (0.5f)
            .reverb (0.2f, 0.9f, 0.3f)
            .macro (0, "TAIL").mod (M::Macro1, lfoRate (0), -rateX2)
            .macro (1, "TONE").mod (M::Macro2, cut (0), oct (1.0f))
            .macro (2, "ROOM").mod (M::Macro3, pid::ReverbMix, 0.4f);
    }

    b.add ("Drums", "Hat Closed", "A tight metallic hi-hat. Its pitch is fixed, so every key plays the same hat. M1 decay, M2 tone, M3 metal.")
        .wave (A, "Ring Metal", 0.85f, 0.6f).fixedPitch (A).tune (A, 3, 3)
        .wave (B, "Ring Metal", 0.6f, 0.5f).fixedPitch (B).tune (B, 3, -2, 40.0f)
        .noise (NoiseType::White, 0.7f, 0.6f)
        .filter (0, FT::HP24, 5500.0f, 0.1f).gain (0, 6.0f).filter (1, FT::LP12, 11000.0f, 0.1f)
        .env (0, 0.0003f, 0.05f, 0.0f, 0.04f).envShape (0, 0.0f, -0.3f, -0.45f)
        .mono (0.0f, false).velocity (0.7f)
        .macro (0, "DECAY").mod (M::Macro1, envP (0, EnvP::Decay), 0.25f)
        .macro (1, "TONE").mod (M::Macro2, cut (0), -oct (1.5f))
        .macro (2, "METAL").mod (M::Macro3, level (A), 0.3f).mod (M::Macro3, level (B), 0.3f);

    b.add ("Drums", "Hat Open", "An open hi-hat that rings until you let go of the key. M1 decay, M2 tone, M3 metal.")
        .wave (A, "Ring Metal", 0.85f, 0.6f).fixedPitch (A).tune (A, 3, 3)
        .wave (B, "Ring Metal", 0.6f, 0.5f).fixedPitch (B).tune (B, 3, -2, 40.0f)
        .noise (NoiseType::White, 0.7f, 0.6f)
        .filter (0, FT::HP24, 5000.0f, 0.1f).gain (0, 6.0f).filter (1, FT::LP12, 11000.0f, 0.1f)
        .env (0, 0.0005f, 0.45f, 0.0f, 0.08f).envShape (0, 0.0f, -0.25f, -0.45f)
        .mono (0.0f, false).velocity (0.7f)
        .macro (0, "DECAY").mod (M::Macro1, envP (0, EnvP::Decay), 0.2f)
        .macro (1, "TONE").mod (M::Macro2, cut (0), -oct (1.5f))
        .macro (2, "METAL").mod (M::Macro3, level (A), 0.3f).mod (M::Macro3, level (B), 0.3f);

    b.add ("Drums", "Tom", "A tuned tom: play different keys for a whole set. M1 decay, M2 pitch drop, M3 room.")
        .wave (A, "Basic Shapes", 0.12f, 1.0f).phase (A, 0.0f, 0.0f).tune (A, 1)
        .noise (NoiseType::White, 0.0f, -0.2f)
        .env (1, 0.0f, 0.12f, 0.0f, 0.1f).envShape (1, 0.0f, -0.4f, -0.45f).mod (M::Env2, pitch (A), st (12.0f))
        .env (2, 0.0f, 0.03f, 0.0f, 0.03f).modUni (M::Env3, pid::NoiseLevel, 0.4f)
        .env (0, 0.0005f, 0.45f, 0.0f, 0.25f)
        .voices (4).velocity (0.6f)
        .dist (DistType::Tube, 0.25f, 0.6f).reverb (0.14f, 0.9f, 0.3f)
        .macro (0, "DECAY").mod (M::Macro1, envP (0, EnvP::Decay), 0.15f)
        .macro (1, "DROP").mod (M::Macro2, envP (1, EnvP::Decay), 0.2f)
        .macro (2, "ROOM").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Drums", "Wood Block", "A short, hollow knock. M1 decay, M2 pitch, M3 room.")
        .wave (A, "Basic Shapes", 0.2f, 1.0f).phase (A, 0.0f, 0.0f).tune (A, 3)
        .env (1, 0.0f, 0.01f, 0.0f, 0.01f).mod (M::Env2, pitch (A), st (6.0f))
        .filter (0, FT::BP12, 1400.0f, 0.4f, 0.0f, 0.5f)
        .env (0, 0.0003f, 0.07f, 0.0f, 0.05f).envShape (0, 0.0f, -0.4f, -0.45f)
        .voices (4).velocity (0.6f)
        .reverb (0.12f, 0.7f, 0.3f)
        .macro (0, "DECAY").mod (M::Macro1, envP (0, EnvP::Decay), 0.2f)
        .macro (1, "PITCH").mod (M::Macro2, pitch (A), st (12.0f))
        .macro (2, "ROOM").mod (M::Macro3, pid::ReverbMix, 0.4f);

    b.add ("Drums", "Cowbell", "Two detuned squares through a band-pass: the drum-machine cowbell. M1 decay, M2 tone, M3 drive.")
        .wave (A, "Basic Shapes", 0.75f).phase (A, 0.0f, 0.0f).tune (A, 3, 0, 55.0f)
        .wave (B, "Basic Shapes", 0.75f, 0.8f).phase (B, 0.0f, 0.0f).tune (B, 3, 7, 35.0f)
        .filter (0, FT::BP12, 2640.0f, 0.3f, 0.2f)
        .env (0, 0.0003f, 0.35f, 0.0f, 0.1f).envShape (0, 0.0f, -0.55f, -0.45f)
        .voices (4).velocity (0.5f)
        .dist (DistType::SoftClip, 0.3f, 0.6f)
        .macro (0, "DECAY").mod (M::Macro1, envP (0, EnvP::Decay), 0.2f)
        .macro (1, "TONE").mod (M::Macro2, cut (0), oct (1.0f))
        .macro (2, "DRIVE").mod (M::Macro3, pid::DistDrive, 0.5f);

    b.add ("Drums", "Zap", "An electronic tom that dives through four octaves. M1 dive time, M2 decay, M3 fold.")
        .wave (A, "Sine", 0.0f, 1.0f).phase (A, 0.0f, 0.0f).tune (A, 1)
        .env (1, 0.0f, 0.1f, 0.0f, 0.1f).envShape (1, 0.0f, -0.6f, -0.45f).mod (M::Env2, pitch (A), st (44.0f))
        .env (0, 0.0003f, 0.22f, 0.0f, 0.1f)
        .mono (0.0f, false).velocity (0.3f)
        .dist (DistType::Fold, 0.3f, 0.0f)
        .macro (0, "DIVE").mod (M::Macro1, envP (1, EnvP::Decay), 0.2f)
        .macro (1, "DECAY").mod (M::Macro2, envP (0, EnvP::Decay), 0.2f)
        .macro (2, "FOLD").mod (M::Macro3, pid::DistMix, 0.8f);

    b.add ("Drums", "Crash", "A washy cymbal made of noise and ringing metal. M1 decay, M2 tone, M3 room.")
        .wave (A, "Ring Metal", 0.9f, 0.6f).fixedPitch (A).tune (A, 3, 1)
        .wave (B, "Ring Metal", 0.7f, 0.5f).fixedPitch (B).tune (B, 2, 8, 27.0f)
        .noise (NoiseType::White, 0.85f, 0.5f)
        .filter (0, FT::HP12, 4000.0f, 0.1f).filter (1, FT::LP12, 13000.0f, 0.05f)
        .env (0, 0.0005f, 1.8f, 0.0f, 1.2f).envShape (0, 0.0f, -0.35f, -0.45f)
        .voices (4).velocity (0.6f)
        .reverb (0.2f, 1.8f, 0.5f)
        .macro (0, "DECAY").mod (M::Macro1, envP (0, EnvP::Decay), 0.15f)
        .macro (1, "TONE").mod (M::Macro2, cut (0), -oct (1.5f))
        .macro (2, "ROOM").mod (M::Macro3, pid::ReverbMix, 0.4f);
}

} // namespace soliton::bank
